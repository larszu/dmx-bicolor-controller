#!/usr/bin/env python3
"""
Generate the gamma correction lookup table used by the firmware.

Why this exists
---------------
DMX values map linearly to LED current, but human brightness perception is
roughly logarithmic. A linear fader feels wrong: the bottom third of travel
does almost nothing visible, and the top third barely changes. Applying a
power curve (gamma) makes the knob feel proportional to what your eye sees.

The table maps an 8-bit linear input (the raw knob position) to an 8-bit
DMX output. Two properties are enforced deliberately:

  * f(0) == 0        -- knob fully closed means the fixture is truly dark.
  * f(x) >= 1 for x >= 1
                     -- without this, a gamma of 2.2 rounds the first ~15
                        input steps down to zero, creating a dead zone at
                        the bottom of the knob. Clamping to 1 keeps the
                        lowest usable dimmer step reachable.

Usage
-----
    python3 tools/generate_gamma_table.py > firmware/DmxBicolorController/gamma_table.h

Change GAMMA below to taste. 2.2 matches the sRGB/video convention and is a
good default for white LED panels. Lower values (1.8) feel snappier at the
bottom; higher values (2.6) give finer control in the low range, which is
useful for close-up interview lighting.
"""

GAMMA = 2.2
STEPS = 256
MAX_OUT = 255


def build_table(gamma: float, steps: int, max_out: int) -> list[int]:
    table = []
    for i in range(steps):
        if i == 0:
            table.append(0)
            continue
        value = round(((i / (steps - 1)) ** gamma) * max_out)
        table.append(max(1, min(max_out, value)))
    return table


def emit(table: list[int], gamma: float) -> str:
    lines = [
        "// ---------------------------------------------------------------------------",
        "// gamma_table.h -- GENERATED FILE, DO NOT EDIT BY HAND",
        "//",
        "// Regenerate with (run from the repository root):",
        "//",
        "//   python3 tools/generate_gamma_table.py"
        " >firmware/DmxBicolorController/gamma_table.h",
        "//",
        f"// gamma = {gamma}",
        "// ---------------------------------------------------------------------------",
        "",
        "#pragma once",
        "",
        "#include <Arduino.h>",
        "#include <avr/pgmspace.h>",
        "",
        "// Stored in flash (PROGMEM) rather than SRAM. An ATmega328P has only 2 KB of",
        "// SRAM; spending 256 bytes of it on a constant table would be wasteful.",
        "const uint8_t GAMMA_TABLE[256] PROGMEM = {",
    ]

    for row_start in range(0, len(table), 12):
        row = table[row_start:row_start + 12]
        lines.append("  " + ", ".join(f"{v:3d}" for v in row) + ",")

    lines.append("};")
    lines.append("")
    lines.append("// Apply the perceptual dimming curve to a linear 0-255 value.")
    lines.append("inline uint8_t applyGamma(uint8_t linearValue) {")
    lines.append("  return pgm_read_byte(&GAMMA_TABLE[linearValue]);")
    lines.append("}")
    lines.append("")
    return "\n".join(lines)


if __name__ == "__main__":
    print(emit(build_table(GAMMA, STEPS, MAX_OUT), GAMMA), end="")
