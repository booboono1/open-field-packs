#!/usr/bin/env python3
"""Write adsr_tables.h: the envelope's numbers for each knob position, worked out here so that the unit divides nothing.

  python3 -I gen_tables.py > adsr_tables.h

A time knob (attack, decay, release) runs 0 to 100 and gives 1 ms at 0 to 10 s at 100, a tenfold every 25 steps.
The envelope's level is held in 2^24ths (ONE). It steps once a tick: 2^19 cycles of the processor, which runs at
400 MHz (a block of 64 frames at 44,100 a second is about 580,000 of its cycles), so 1.31 ms.

  ADSR_TIME[t]    the time as the page writes it: "1.0ms", "250ms", "1.2s", "10s"
  ADSR_RISE[t]    the attack: what the level climbs each tick, so that 0 to ONE takes the time (at least 1)
  ADSR_FALL[t]    the decay and the release: the share of the way left that the level falls each tick, in 2^24ths,
                  so that it is 99% of the way there after the time; below ONE - 255, so that
                  (gap >> 12) * (fall >> 4) stays inside 32 bits
  ADSR_LEVEL[s]   the sustain, 0 to 100 percent, as a level
  ADSR_SHARE[m]   an amount of 0 to 100 percent as a share in 2^16ths, at most 65535

Standard library only.
"""
import math

ONE = 1 << 24
TICK_S = 2 ** 19 / 400e6
KNOB = 101


def ms_of(t):
    return 10000.0 ** (t / 100.0)


def time_text(m):
    if m < 9.95:
        return "%.1fms" % m
    if m < 999.5:
        return "%dms" % round(m)
    if m < 9950:
        return "%.1fs" % (m / 1000.0)
    return "%ds" % round(m / 1000.0)


def main():
    ms = [ms_of(t) for t in range(KNOB)]
    rise = [max(1, min(ONE, round(ONE * TICK_S * 1000.0 / m))) for m in ms]
    fall = []
    for m in ms:
        blocks = m / 1000.0 / TICK_S
        tau = blocks / math.log(100.0)                      # 99% of the way after the time
        fall.append(max(256, min(ONE - 256, round(ONE * (1.0 - math.exp(-1.0 / tau))))))
    level = [round(ONE * s / 100.0) for s in range(KNOB)]
    share = [min(65535, round(65536 * a / 100.0)) for a in range(KNOB)]

    def row(name, kind, values, per=8):
        lines = ["static const %s %s[%d] = {" % (kind, name, len(values))]
        for i in range(0, len(values), per):
            lines.append("    " + ", ".join("%du" % v for v in values[i:i + per]) + ",")
        lines.append("};")
        return "\n".join(lines)

    print("// Made by gen_tables.py: do not edit. The envelope's numbers for each knob position, 0 to 100.")
    print("#ifndef ADSR_TABLES_H")
    print("#define ADSR_TABLES_H")
    print()
    print("static const char ADSR_TIME[%d][8] = {" % KNOB)
    for i in range(0, KNOB, 8):
        print("    " + ", ".join('"%s"' % time_text(m) for m in ms[i:i + 8]) + ",")
    print("};")
    print(row("ADSR_RISE", "unsigned", rise))
    print(row("ADSR_FALL", "unsigned", fall))
    print(row("ADSR_LEVEL", "unsigned", level))
    print(row("ADSR_SHARE", "unsigned", share))
    print()
    print("#endif")


main()
