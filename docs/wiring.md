# Wiring

## Overview

```
                      +5V
                       |
        .--------------+--------------.
        |                             |
     [ POT 1 ]                     [ POT 2 ]
     10k lin                       10k lin
   intensity                        colour
        |                             |
        +---> A0                A1 <--+
        |                             |
       GND                           GND


   ARDUINO UNO / NANO                  MAX485 MODULE                XLR-3
  +-------------------+             +----------------+           +--------+
  |                   |             |                |           |        |
  |  A0  <------------+ pot 1 wiper |                |           |        |
  |  A1  <------------+ pot 2 wiper |                |           |        |
  |                   |             |                |           |        |
  |  D3  ------------------------>  | DI             |           |        |
  |  D2  ------------------------>  | DE             |    .----> | pin 3  |  Data +
  |                   |         .-> | RE             |    |      |        |
  |                   |         |   |              A +----'      |        |
  |  5V  ------------------------------> VCC        |            |        |
  |                   |         |   |              B +----.      |        |
  |  GND ------------------------------> GND        |     '----> | pin 2  |  Data -
  |                   |         |   |                |           |        |
  +-------------------+         |   +----------------+    .----> | pin 1  |  Shield / GND
                                |                         |      |        |
              D2 also drives RE +                        GND     +--------+
```

**DE and RE are tied together** and both driven from D2. The firmware holds
that pin high permanently — see [Why DE stays high](#why-de-stays-high).

## Bill of materials

| Qty | Part | Notes |
|----:|------|-------|
| 1 | Arduino Uno or Nano | Any ATmega328P board. A Nano fits a small enclosure better. |
| 1 | MAX485 breakout module | The common blue 4-pin-header board. SN75176 or ISL3178 work identically. |
| 2 | 10 kΩ linear potentiometer | **Linear (B) taper, not logarithmic (A).** The firmware applies its own dimming curve; a log pot on top of that makes the bottom of the range unusable. |
| 1 | 3-pin XLR chassis connector, male | Male on the output of a controller — DMX convention is that the source has pins. |
| 1 | 120 Ω resistor | Termination, if this is the last device on the line. |
| 2 | Knobs | Whatever fits the pot shaft, 6 mm D-shaft is typical. |
| 1 | Enclosure | — |

## XLR-3 pinout

| Pin | Signal |
|----:|--------|
| 1 | Shield / signal common |
| 2 | Data − (cold) |
| 3 | Data + (hot) |

Note that pin 2 is *negative*. Getting 2 and 3 backwards is the single most
common DMX wiring mistake, and the symptom is simply that nothing happens —
no smoke, no damage, just a dead line. If your fixture ignores the
controller entirely, swap A and B before you suspect anything else.

Some older fixtures, notably a lot of vintage Martin gear, use pin 2 hot and
pin 3 cold. If you own one of those you already know.

## Termination

If the panel is the only fixture on the cable, fit a 120 Ω resistor across
pins 2 and 3 at the far end. On a short run in a quiet room you will
probably get away without it. On a long cable, or anywhere near a dimmer
rack or a wireless mic receiver, the reflections off an unterminated line
turn into exactly the kind of intermittent flicker that costs an hour to
diagnose. It is a two-cent part; fit it.

## Why DE stays high

The MAX485 is a half-duplex transceiver: the `DE` pin enables the
transmitter, `RE` enables the receiver. Tying them together means the chip
is always in exactly one of the two states.

Coming from a request/response protocol like Modbus, the instinct is to
raise `DE`, send a message, drop `DE`, and listen for a reply. That instinct
is wrong here, and it is worth understanding why rather than just copying
the fix.

DMX512 is a one-way broadcast. There is no reply, and there is no idle
period — the controller retransmits the entire frame continuously, forever,
typically 40 or so times per second. `DmxSimple` implements this in a timer
interrupt that runs independently of `loop()`. The moment `usePin()` is
called, that interrupt starts pushing bits out of the pin and never stops.

So if `loop()` drops `DE` low for 40 ms, the transmitter is disabled *while
the interrupt is still transmitting*. The result is not "no data" — it is
frames cut off partway through. A receiver seeing a truncated frame will
discard it and hold its last valid value, or fall back to whatever its
failure behaviour is. Intermittently, mid-frame, several times a second.

`DE` goes high once in `setup()` and stays there.

If your MAX485 module has `DE`/`RE` bridged to VCC with a solder jumper —
several of the cheap ones do — then D2 is not connected to anything and you
should set `RS485_USE_DIRECTION_PIN` to `false` in `config.h`. The pin is
then free for other use.

## Grounding and isolation

This design connects the Arduino's ground to the DMX shield. That is fine
for a bench setup or a single panel on a short cable.

It is *not* what a commercial DMX controller does. Proper designs isolate
the DMX side with an optocoupler and an isolated DC-DC converter, because on
a real stage the lighting fixture and the desk may be on different phases,
and the ground potential difference between them can be tens of volts. That
difference will find its way through your RS-485 transceiver, and it is not
a gentle process.

If this controller ever leaves your desk and goes somewhere with a proper
lighting rig, add isolation first — or at minimum, treat the transceiver as
a consumable and keep a spare.
