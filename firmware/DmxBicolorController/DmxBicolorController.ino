// ---------------------------------------------------------------------------
// DmxBicolorController
//
// A two-knob DMX controller for bi-colour LED panels, built on an Arduino
// Uno/Nano and a MAX485 transceiver. One knob sets brightness, the other
// sets colour temperature -- the controls a panel would have had, if it had
// shipped with a control panel at all.
//
// Wiring and background: see README.md and docs/wiring.md.
// Tunable settings:     see config.h. This file should not need editing.
//
// SPDX-License-Identifier: MIT
// ---------------------------------------------------------------------------

#include <DmxSimple.h>

#include "config.h"
#include "gamma_table.h"

// ---------------------------------------------------------------------------
// Filtered analog input
//
// Each knob gets oversampling (to beat down ADC noise), an exponential
// moving average (to smooth what is left), and a deadband (to stop the
// output dithering between two adjacent values when a knob sits on a
// boundary). Together these are the difference between a rock-steady
// picture and a panel that shimmers on camera.
// ---------------------------------------------------------------------------

struct FilteredInput {
  uint8_t  pin;
  bool     invert;
  uint32_t emaAccumulator;  // filtered value, scaled up by (1 << EMA_SHIFT)
  uint16_t heldValue;       // post-deadband output, 0..1023
};

FilteredInput intensityInput = {PIN_POT_INTENSITY, INVERT_INTENSITY, 0, 0};
FilteredInput cctInput       = {PIN_POT_CCT, INVERT_CCT, 0, 0};

uint32_t lastUpdateMs = 0;
uint32_t lastDebugMs  = 0;

// Read one knob, averaged over ADC_OVERSAMPLE conversions.
//
// The first conversion after switching the ADC multiplexer to a new pin can
// carry charge from the previously selected channel, so it is read and
// discarded before the samples that count.
static uint16_t sampleRaw(const FilteredInput &input) {
  analogRead(input.pin);

  uint32_t total = 0;
  for (uint8_t i = 0; i < ADC_OVERSAMPLE; i++) {
    total += analogRead(input.pin);
  }

  uint16_t value = static_cast<uint16_t>(total / ADC_OVERSAMPLE);
  return input.invert ? (1023u - value) : value;
}

// Load a filter with its current reading, so the lamp does not fade up from
// zero every time the controller is powered on or reset.
static void primeInput(FilteredInput &input) {
  const uint16_t raw = sampleRaw(input);
  input.emaAccumulator = static_cast<uint32_t>(raw) << EMA_SHIFT;
  input.heldValue = raw;
}

// Advance the filter by one sample and return the current 0..1023 value.
static uint16_t updateInput(FilteredInput &input) {
  const uint16_t raw = sampleRaw(input);

  // Integer exponential moving average. Keeping the accumulator scaled by
  // 2^EMA_SHIFT preserves the fractional part between iterations, which is
  // what stops the filter from stalling on small changes.
  //
  // The order matters: decay first, then add the new sample. Doing it the
  // other way round settles at (2^K - 1)/2^K of the true value, which at
  // EMA_SHIFT = 3 means the knob would top out at 87% instead of 100%.
  input.emaAccumulator -= (input.emaAccumulator >> EMA_SHIFT);
  input.emaAccumulator += raw;
  const uint16_t smoothed =
      static_cast<uint16_t>(input.emaAccumulator >> EMA_SHIFT);

  // Deadband: ignore movement smaller than the noise floor.
  const uint16_t delta = (smoothed > input.heldValue)
                             ? (smoothed - input.heldValue)
                             : (input.heldValue - smoothed);
  if (delta >= DEADBAND_COUNTS) {
    input.heldValue = smoothed;
  }

  // Snap to the endpoints. Pots rarely reach their mechanical extremes
  // electrically, and "fully off" and "fully on" both need to be reachable
  // without the user having to fight the knob.
  if (input.heldValue < DEADBAND_COUNTS) {
    input.heldValue = 0;
  } else if (input.heldValue > 1023u - DEADBAND_COUNTS) {
    input.heldValue = 1023u;
  }

  return input.heldValue;
}

// Convert a 10-bit knob reading to the 8-bit DMX domain.
//
// The multiply is done in 32-bit arithmetic on purpose: 1023 * 255 = 260865,
// which overflows the 16-bit int that this platform uses by default.
static uint8_t toDmxRange(uint16_t tenBitValue) {
  return static_cast<uint8_t>((static_cast<uint32_t>(tenBitValue) * 255u) /
                              1023u);
}

// ---------------------------------------------------------------------------

void setup() {
  if (DEBUG_SERIAL) {
    Serial.begin(DEBUG_BAUD_RATE);
  }

  // Put the RS-485 transceiver into transmit mode and leave it there.
  //
  // This is worth being explicit about, because getting it wrong is a
  // classic and confusing failure: DmxSimple transmits continuously from a
  // timer interrupt, so there is never a moment when the driver may be
  // disabled. Toggling DE around each write -- the instinct you bring from
  // half-duplex request/response protocols like Modbus -- chops holes in
  // the middle of DMX frames. The fixture then sees a stream of corrupt
  // packets and responds by flickering, freezing on an old value, or
  // ignoring the controller entirely.
  //
  // A DMX controller is a talker, not a listener. DE stays high.
  if (RS485_USE_DIRECTION_PIN) {
    pinMode(PIN_RS485_DE, OUTPUT);
    digitalWrite(PIN_RS485_DE, HIGH);
  }

  // Limit the frame to the channels actually in use. A full 512-channel
  // frame takes about 23 ms; two channels take well under a millisecond,
  // so the fixture sees updates far more often and responds crisply.
  DmxSimple.usePin(PIN_DMX_TX);
  DmxSimple.maxChannel(DMX_START_ADDRESS + 1);

  primeInput(intensityInput);
  primeInput(cctInput);
}

void loop() {
  const uint32_t now = millis();

  // Non-blocking timing. The original version of this project used delay()
  // here, which capped the knobs at roughly 16 updates per second and made
  // them feel laggy for no benefit -- the DMX output is driven by an
  // interrupt and needs no help from the main loop.
  if (now - lastUpdateMs < UPDATE_INTERVAL_MS) {
    return;
  }
  lastUpdateMs = now;

  const uint16_t intensityRaw = updateInput(intensityInput);
  const uint16_t cctRaw       = updateInput(cctInput);

  const uint8_t cct = toDmxRange(cctRaw);

  uint8_t intensity = toDmxRange(intensityRaw);
  if (USE_GAMMA_CURVE) {
    intensity = applyGamma(intensity);
  }

  uint8_t channelA;
  uint8_t channelB;

#if OUTPUT_MODE == MODE_INTENSITY_CCT
  channelA = intensity;
  channelB = cct;
#elif OUTPUT_MODE == MODE_WARM_COOL
  // Constant-sum crossfade: warm + cool always equals the requested
  // intensity, so turning the colour knob shifts the mix without changing
  // total output.
  //
  // Note the explicit uint16_t cast. Both operands peak at 255, and
  // 255 * 255 = 65025 -- which does not fit in the signed 16-bit int that
  // this platform uses by default (max 32767). Without the cast, signed
  // overflow is formally undefined behaviour, and in practice the product
  // wraps negative for any combination whose product exceeds 32767.
  //
  // Being honest about the severity: on avr-gcc the wraparound and the
  // subsequent truncation to uint8_t very nearly cancel out, so the visible
  // error is at most one DMX step across 407 of the 65536 input
  // combinations. You would not notice it on a light. It is fixed here
  // anyway, because undefined behaviour that happens to be benign under
  // today's compiler is not a thing worth keeping.
  channelA = static_cast<uint8_t>(
      (static_cast<uint16_t>(intensity) * (255u - cct)) / 255u);  // warm
  channelB = static_cast<uint8_t>(
      (static_cast<uint16_t>(intensity) * cct) / 255u);  // cool
#else
#error "OUTPUT_MODE in config.h must be MODE_INTENSITY_CCT or MODE_WARM_COOL"
#endif

  DmxSimple.write(DMX_START_ADDRESS, channelA);
  DmxSimple.write(DMX_START_ADDRESS + 1, channelB);

  if (DEBUG_SERIAL && (now - lastDebugMs >= DEBUG_INTERVAL_MS)) {
    lastDebugMs = now;
    Serial.print(F("int="));
    Serial.print(intensity);
    Serial.print(F("  cct="));
    Serial.print(cct);
    Serial.print(F("  -> ch"));
    Serial.print(DMX_START_ADDRESS);
    Serial.print('=');
    Serial.print(channelA);
    Serial.print(F("  ch"));
    Serial.print(DMX_START_ADDRESS + 1);
    Serial.print('=');
    Serial.println(channelB);
  }
}
