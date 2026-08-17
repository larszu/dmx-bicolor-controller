// ---------------------------------------------------------------------------
// config.h -- everything you are likely to change lives here.
//
// The main sketch should not need editing for normal use. Adjust the values
// below to match your wiring and your fixture, then flash.
// ---------------------------------------------------------------------------

#pragma once

#include <Arduino.h>

// ===========================================================================
// 1. Pin assignment
// ===========================================================================

// Potentiometer wipers. Each pot is wired as a voltage divider:
// one outer leg to 5V, the other outer leg to GND, wiper to this pin.
const uint8_t PIN_POT_INTENSITY = A0;  // brightness knob
const uint8_t PIN_POT_CCT       = A1;  // colour temperature knob

// DMX data output. This pin feeds the DI input of the RS-485 transceiver.
//
// IMPORTANT: DmxSimple bit-bangs the DMX signal from a Timer2 interrupt.
// That means:
//   * pins 3 and 11 lose their analogWrite() PWM capability,
//   * tone() cannot be used at the same time,
//   * long interrupt-disabled sections elsewhere will corrupt the frame.
const uint8_t PIN_DMX_TX = 3;

// RS-485 driver enable. Tie the transceiver's DE and RE pins together and
// run them to this pin. See RS485_USE_DIRECTION_PIN below.
const uint8_t PIN_RS485_DE = 2;

// Set to false if your transceiver board has DE/RE hard-wired to VCC (many
// cheap MAX485 breakouts ship with a solder jumper for exactly this). In
// that case PIN_RS485_DE is ignored entirely and stays free for other use.
const bool RS485_USE_DIRECTION_PIN = true;

// ===========================================================================
// 2. DMX addressing
// ===========================================================================

// The fixture's DMX start address, i.e. the number you dial in on its
// display or DIP switches. The controller writes two consecutive channels
// starting here.
const uint16_t DMX_START_ADDRESS = 1;

// How the two channels are interpreted.
//
//   MODE_INTENSITY_CCT
//     channel N   = master intensity (0 = off, 255 = full)
//     channel N+1 = colour temperature (0 = one extreme, 255 = the other)
//     Use this when the fixture does its own warm/cool mixing. This is the
//     most common layout on modern bi-colour panels.
//
//   MODE_WARM_COOL
//     channel N   = warm white emitter level
//     channel N+1 = cool white emitter level
//     Use this when the fixture exposes both emitters directly and expects
//     you to do the mixing. The firmware then crossfades the two so their
//     sum always equals the requested intensity.
//
// If you are not sure which one your fixture uses, try MODE_INTENSITY_CCT
// first. The symptom of picking the wrong one is unmistakable: the colour
// knob will change brightness instead of colour, or vice versa.
#define MODE_INTENSITY_CCT 0
#define MODE_WARM_COOL     1

#define OUTPUT_MODE MODE_INTENSITY_CCT

// ===========================================================================
// 3. Knob behaviour
// ===========================================================================

// Flip these if a knob runs backwards. Easier than resoldering the pot.
const bool INVERT_INTENSITY = false;
const bool INVERT_CCT       = false;

// Perceptual dimming curve. When true, the intensity knob is passed through
// the gamma table so that its travel feels proportional to perceived
// brightness rather than to raw LED current. Turn this off only if your
// fixture already applies its own dimming curve internally -- applying two
// curves in series makes the bottom of the range unusably compressed.
const bool USE_GAMMA_CURVE = true;

// The colour temperature knob is intentionally NOT gamma corrected. Gamma
// models brightness perception; colour mix position is a linear crossfade
// and applying a curve to it would just make the knob feel lopsided.

// ===========================================================================
// 4. Noise filtering
// ===========================================================================

// The ATmega's ADC is noisy by a few least-significant bits, and cheap
// panel pots add their own jitter. Untreated, this shows up as visible
// flicker -- most obviously at low intensity, where a single DMX step is a
// large relative change.

// Number of consecutive ADC reads averaged per sample. Each read costs
// about 110 microseconds. Averaging 4 reads cuts random noise roughly in
// half and still leaves plenty of time budget.
const uint8_t ADC_OVERSAMPLE = 4;

// Exponential moving average strength, expressed as a bit shift. The time
// constant is (1 << EMA_SHIFT) samples, so at the default 10 ms update rate
// EMA_SHIFT = 2 gives about 40 ms.
//
// 2 was chosen by simulation rather than by feel: with ADC_OVERSAMPLE = 4,
// a simulated +/-3 count ADC jitter already collapses to a completely
// stable 8-bit output, so a heavier filter buys no extra steadiness and
// only adds lag. Raise it to 3 or 4 if your particular pots are dirty and
// you see the value twitching; expect the knob to start feeling like it is
// dragging behind your hand somewhere around 4.
// Useful range: 2 to 5.
const uint8_t EMA_SHIFT = 2;

// Deadband in raw 10-bit ADC counts. The held value only moves once the
// filtered reading has drifted at least this far, which stops the last
// digit from oscillating when a knob sits between two steps. Keep this
// small; too large and the knob develops a sticky, notchy feel.
const uint16_t DEADBAND_COUNTS = 2;

// How often the knobs are sampled and the DMX values recalculated, in
// milliseconds. This is NOT the DMX refresh rate -- DmxSimple retransmits
// the frame continuously in the background regardless. 10 ms (100 Hz) is
// far faster than any hand can turn a knob.
const uint16_t UPDATE_INTERVAL_MS = 10;

// ===========================================================================
// 5. Debugging
// ===========================================================================

// Set to true to print knob and output values to the serial monitor.
//
// Leave this off in normal operation. Serial transmission competes with the
// DMX timer interrupt for CPU time, and at high print rates it can cause
// visible frame corruption on long cable runs.
const bool DEBUG_SERIAL = false;

const uint32_t DEBUG_BAUD_RATE   = 115200;
const uint16_t DEBUG_INTERVAL_MS = 250;
