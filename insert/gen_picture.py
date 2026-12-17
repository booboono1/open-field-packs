#!/usr/bin/env python3
"""Write insert.svg.make: the picture of insert's own page, made on the unit from the header and closing tag of the
unit's tempo screen around a picture of ours (format 2, open-field docs/base.md "Level 1: pictures").
  python3 -I insert/gen_picture.py
What it holds, in drawing order (later lies over earlier):
  - a black ground;
  - four highlight bars of the list (one a knob's colour), hidden until the list shows one;
  - the chain page's signal line, all hidden until the chain page shows them, each drawn about (0, 0) for insert to
    move (and a disc to scale, op1f_move): first a slot's node as it is when it does not work on the sound (R<s>
    the ring, D<s> the disc, dark), then the wire at LINE_Y, not moved (wg grey with the chain on, wd dark with it off), so that the wire
    runs over those, then a working slot's node (r<s> the ring, filled black so the wire stops at it, d<s> the disc,
    in its knob's colour). A disc is drawn 64 pixels round: insert scales it to its amount;
  - the text placeholders, pools by size and colour: t<z><c><n>, z the size's digit (SIZES), c the colour's letter,
    n 0 to the pool's count - 1. The base turns a placeholder into a text in the unit's own letters at its first use
    (op1f_text_set): its stroke colour is the text's colour, and the placeholder's height its size (the letters are
    laid out for it; a matrix moves a text but does not scale its letters, emulator 2026-12-10). Each sits at the top
    left (0, 0): insert moves it (op1f_move) where a text goes;
  - the print's panel, hidden until a print is armed or runs;
  - the panel's own pools, u<z><c><n>, over the panel.
insert.cpp's POOL_* counts and PANEL_* names must match what this writes.
"""
import os

HERE = os.path.dirname(os.path.abspath(__file__))
HEAD = (371, "c 0 0 371")              # tempo.svg's header, as open-field's examples take it
TAIL = (7, "c 0 43989 7")              # its closing tag
FROM = "from tempo.svg 43996 eb050950"

# colour letter, stroke, count: (the page's pools), (the panel's pools)
COLOURS = [("l", "#CDD0C2"), ("g", "#A2A4A6"), ("d", "#373D42"), ("b", "#3C6087"), ("o", "#8A653C"), ("r", "#E52817")]
# the sizes: the placeholder's height and its stroke, for the base font's scale 1 to 4 (small words, names, the chain's
# amount, the track numbers)
SIZES = [(10, 1.0), (15, 1.3), (22, 1.6), (30, 2.0)]
# a pool's count, by size then colour l g d b o r (insert.cpp's POOL_COUNT holds the same)
POOLS = [[4, 10, 14, 4, 4, 6], [8, 10, 8, 2, 2, 2], [3, 2, 8, 1, 1, 1], [1, 0, 8, 0, 0, 0]]
PANEL_POOLS = [[2, 2, 2, 0, 0, 2], [1, 0, 0, 0, 0, 0], [0, 0, 0, 0, 0, 0], [0, 0, 0, 0, 0, 0]]
HIGHLIGHT = ["#3C6087", "#8A653C", "#A2A4A6", "#E52817"]
DARK, WIRE = "#373D42", "#A2A4A6"
LINE_Y = 104                               # the wire's middle (insert.cpp LINE_Y)
RING_R, RING_W, DISC_R = 20.5, 3, 64       # the ring 22 pixels out at its edge, 3 wide; the disc scaled from 64 (insert.cpp)
PANEL = (0, 48, 480, 168, "#1E2226")   # all under the track numbers: the cards and hints show nowhere around it


def placeholder(name, stroke, size):
    height, weight = SIZES[size]
    return '<g id="%s"><path fill="none" stroke="%s" stroke-width="%s" stroke-linecap="square" d="M0,%dV0"/></g>\n' % (name, stroke, weight, height)


def main():
    body = '<rect fill="#000000" width="480" height="224"/>\n'
    for k, c in enumerate(HIGHLIGHT):
        body += '<g id="hl%d"><rect fill="%s" x="0" y="0" width="180" height="20"/></g>\n' % (k, c)
    for k in range(4):
        body += '<g id="R%d"><circle cx="0" cy="0" r="%s" fill="none" stroke="%s" stroke-width="%d"/></g>\n' % (k, RING_R, DARK, RING_W)
        body += '<g id="D%d"><circle cx="0" cy="0" r="%d" fill="%s"/></g>\n' % (k, DISC_R, DARK)
    body += '<g id="wg"><rect fill="%s" x="6" y="%d" width="468" height="2"/></g>\n' % (WIRE, LINE_Y - 1)   # where it stays
    body += '<g id="wd"><rect fill="%s" x="6" y="%d" width="468" height="2"/></g>\n' % (DARK, LINE_Y - 1)
    for k, c in enumerate(HIGHLIGHT):
        body += '<g id="r%d"><circle cx="0" cy="0" r="%s" fill="#000000" stroke="%s" stroke-width="%d"/></g>\n' % (k, RING_R, c, RING_W)
        body += '<g id="d%d"><circle cx="0" cy="0" r="%d" fill="%s"/></g>\n' % (k, DISC_R, c)
    for z in range(len(SIZES)):
        for c, (letter, stroke) in enumerate(COLOURS):
            for n in range(POOLS[z][c]):
                body += placeholder("t%d%s%d" % (z, letter, n), stroke, z)
    x, y, w, h, c = PANEL
    body += '<g id="panel"><rect fill="%s" x="%d" y="%d" width="%d" height="%d"/></g>\n' % (c, x, y, w, h)
    for z in range(len(SIZES)):
        for c, (letter, stroke) in enumerate(COLOURS):
            for n in range(PANEL_POOLS[z][c]):
                body += placeholder("u%d%s%d" % (z, letter, n), stroke, z)
    data = body.encode("ascii")
    size = HEAD[0] + len(data) + TAIL[0]
    out = "op1f picture 2\nsize %d\n%s\n%s\na %d\n" % (size, FROM, HEAD[1], len(data))
    with open(os.path.join(HERE, "insert.svg.make"), "wb") as f:
        f.write(out.encode("ascii") + data + ("\n%s\n" % TAIL[1]).encode("ascii"))
    print("insert.svg.make: %d bytes of ours, %d placeholders, the picture %d bytes" %
          (len(data), sum(map(sum, POOLS)) + sum(map(sum, PANEL_POOLS)), size))


if __name__ == "__main__":
    main()
