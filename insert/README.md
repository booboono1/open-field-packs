# insert

A chain of four effect slots on each of the OP-1 Field's tape tracks 1 to 4 (and 5 to 8 with Faust's 8 tracks 18), as an [open-field](https://github.com/LaP0573/open-field) pack for OS 1.7.3. A slot holds one of the unit's own effects, another pack's effect, or one of insert's own (low-pass, level). Version 17.

How to use it, for owners: [manual.md](manual.md). What changed: [changes.json](changes.json).

## Needs

- open-field with a base of level 8 or later, firmware 1.7.3. Every newer interface is named weak, so an older base runs insert without it:
  - base 58: other packs' effects that declare wagons show their own pages (`op1f_rack_page_show`), else insert's four-value page;
  - base 77: the budget is the unit's own free room (`op1f_sound_free`), else a fixed 145,000 cycles;
  - base 81: other packs' effects in all 32 slots (`op1f_rack_places`), else 8.
- Tested on bases 77, 79 and 81 (releases 0.51 to 0.53) on the unit, and on bases 77 and 81 in the emulator.
- For spring and mother: fx train on the unit (see below).
- Nothing else. 8 tracks, fx train and other packs may be installed beside it.

## How it works

**The hook.** One jump at the entry of the tape mixer, `0x8f01f4e0`, which the tape driver calls once per 64-sample block. 8 tracks patches the driver's call at `0x11a0829a` and calls the same function, so both run. At that point:

- Stock has written each track's own output (`0x8f01e3ec(t)`: 64 left words, then 64 right, after the track's level and pan).
- The stereo sums are at `0x119027a0` and `0x119028a0`.

A track's chain works on a copy of its output:

1. Slot A, mixed by its amount.
2. Slots B, C and D in turn, each on the one before, mixed by its own amount.
3. The chain's amount, against the dry output.

A bypassed slot, and every slot but the soloed one while a slot is soloed, passes the sound.

The difference goes into the sums (`sum += wet - dry`). Near full scale, the sums are made again exactly. The tracks' own outputs are only read.

**The unit's own effects** are built and run as fx train builds its wagons:

- The type's constructor into insert's own memory, its init, then its `process` on the audio thread.
- State a type keeps outside its object is pointed at the slot's own region around each call, and put back after: delay's and cwo's table entry, nitro's three words, spring's and mother's region words, and the effects' meter table.
- Grid, spring and mother do about twice their work in their first 16 blocks after they are built. So they run those blocks on silence before they are heard, while the tape stands.

**Their pages are the unit's own,** shown in tape mode:

- Insert's function goes in the tape controller's screen word.
- Five 8-byte hooks in the page's update (`insert.s`, `profile.json`) point its reads of a sound's words, type and meters at the slot's own.
- A knob turn moves the slot's words, by the effect's own knob rows.

**Spring and mother** compute their state's address from an immediate. fx train replaces those three loads with stubs that read two words of its own, and insert sets those words around its own call, as fx train does for a wagon.

- fx train does not export the words, so insert finds them through fx train's patch: the absolute call at `0x8d517dfe` to the spring stub, then each stub's `P4.H`/`P4.L`, checked instruction by instruction.
- If anything does not match, or fx train is not there, spring and mother are not offered.
- It reads only. A request to export the words is in [requests-for-faust.md](requests-for-faust.md).

**Other packs' effects** (`INSERT_PACKS` 1) run through the base's rack (level 8):

- `op1f_rack_ready` at insert's rack places (a slot's place), from the frame function each frame: 0 to 7, or 0 to 31 from base 81 (`op1f_rack_places`). If four other packs already hold the base's places past 7, the base answers `OP1F_TOO_LARGE` there; insert then keeps to 8, and the slots past them show NO PLACE.
- `op1f_rack_run` with their values (`OP1F_RACK_VALUES`), from the audio hook. When it answers `OP1F_NOT_HERE` for a ready effect, the base has switched it off for its cost (base 76's guard): the slot shows SWITCHED OFF and passes the sound until a run succeeds again.

An effect that declares wagons shows its own page from its slot: while that page is wanted, the frame function calls `op1f_rack_page_show(card, rack place, words)` every frame (base 58), and stops calling on help, a mode key or a track change. Its settings beyond the four values (`OP1F_KEEP_HOSTED`, at most 44 bytes) are read with `op1f_rack_kept` and handed back with `op1f_rack_place` before `op1f_rack_ready`; insert keeps them with the tape under `insert_kept`. Other effects, and every effect on a base without `op1f_rack_page_show`, show insert's page of the four values.

**The budget.** A slot costs:

- a unit effect: its measured most
- another pack's effect: its declared `cycles`
- low-pass and level: their own
- every slot: plus 5,000 for insert's copy and mix

Only slots that play count (chain on, amounts above zero, not bypassed, heard). From base 77 the limit is the unit's own room, `op1f_sound_free()` (per mille of a block under the base's guard line, measured every four seconds; the settings' PERFS page shows it as FREE):

- **Playing:** a reading is taken only when the base has measured anew, while insert's slots work and after both their cost and that have been steady for 8.5 s (two measures). The limit is what insert ran at its most since the last reading (never more than declared) plus the free room. Slots past it, in place order, show OVER BUDGET and pass the sound.
- **Stopped:** the stopped free room, read before anything of insert has played since the start (after play the base's figure stays low for a while), less a reserve for what play adds. The reserve starts at 80,000 cycles and is learned at each playing reading: the stopped room less what insert ran and the free room then, never less than 20,000. Nothing is let go while stopped, so a tape's chains play as kept; picks keep to the limit.
- **No reading yet** (the first seconds after the start): picks keep to 145,000, the page shows `/ ?`.
- **During a print** and for 9 s after it, no reading is taken: the print's own work is load the base measures.
- On a base before 77: a fixed 145,000 cycles, as before.

The limit is never more than 400,000. The valve stays as before: blocks late by more than 3 blocks in all fade the costliest slot still playing until a knob is turned.

**Kept with the tape:** `insert_fx`, version 4: the eight tracks' chain amount and on, then only the places that hold an effect, each as its place, type, amount and bypass, then what its kind needs (insert's own: its two values; a unit's effect: its words 0 to 3; another pack's effect: words 0 to 3 and a 16-bit sum of its name). So 32 places stay inside the base's 2,048 bytes for one value. A unit's effect's words are held to what its page can set when a tape is read. A pack effect is found by its number while the name matches, else by name. Versions 1 to 3 (two slots a track) are read into slots A and B. Other packs' effects' own settings are kept under `insert_kept`, by place.

**The page** is insert's picture (`insert.svg.make`, made by `gen_picture.py`): a black ground, pools of text placeholders by size and colour that the base turns into texts in the unit's own letters (`op1f_text_set`), the list's highlight bars, the signal line's shapes (rings, discs and the wire, moved and scaled with `op1f_move` only when they change) and the print's panel. Each text's width is measured once, when it changes.

## Tracks 5 to 8

From 8 tracks 18 on, 8 tracks keeps each of tracks 5 to 8's share of the sums (`op1f_ext_share`, `op1f_ext_share_blocks`, `op1f_ext_share_at`; insert declares them weak). A share is after the track's strip and the tape level, like the firmware's outputs of tracks 1 to 4, so insert treats the eight tracks alike: `sum += wet - share`, or near full scale the exact rebuild in 8 tracks' own order (tracks 1 to 4 added one by one, saturating; then 8 tracks' sum of 5 to 8, from 0, track 5 first, added once). A share is this block's only when its block number equals 8 tracks' count; otherwise the track added nothing and its dry output is silence. Without 8 tracks, insert offers tracks 1 to 4 and keeps chains on 5 to 8 as they are.

Eight tracks have 32 slots: a pack's effect takes a free rack place and keeps it while it holds one; with none free (8 places on a base before 81) it shows NO PLACE. Delay, cwo, spring and mother share a pool of eight 512 KiB regions (4 MB, as before): the budget lets about five of them play at once.

## Adding an effect of insert's own

1. Write a header like `fx_level.h` with a `run`. What it may do is said in `fx.h`.
2. Add a line at the end of `EFFECTS` in `insert.cpp`, because a tape keeps an effect by its number.
3. Add it to `LIST` and to `cost_of`.

## Build

From the top of this repository:

    python3.12 -I build.py --open-field ~/open-field --make insert

The finished pack is at the top, `insert.pack`.

## Tested

Version 17, on the author's OP-1 Field (firmware 1.7.3, base 77, 8 tracks 21, fx train and about 60 other packs): the chain page and its gestures, picks before and while playing, solo, bypass, the chain on and off, all amounts to full; tapes of version 3 read into slots A and B; the budget's readings over minutes of play, with the limit steady between them and the learned reserve; the frame cost of the page and the list.

In open-field's emulator (`op1emu`), base 81 and 8 tracks 21: all 32 slots holding other packs' effects (rack places 0 to 31, all ready), kept and read back; chains on while playing, past the room, letting the slots past it go; a print through four slots with a pack effect at rack place 8, a delay's tail joined, undo and redo; picks with the tape stopped after a start.

On the unit with base 79 (release 0.52): veffgraindelay 5 (wagons) opened its own page from a slot, its shift settings kept per slot; juneaux (no wagons) showed insert's four-value page; a 4-slot print with two pack effects (255 chunks, none held at full scale, the tail joined), undo and redo.

On base 81 (release 0.53): 12 pack effects at rack places 0 to 11, every one ready; the kept-text log every 2 s.

Not tested: a fifth host pack asking past 7 (`OP1F_TOO_LARGE`); the base switching an effect off (SWITCHED OFF). The kept-text log's limit and the reserve's floor were checked in the emulator only.

Earlier versions (16 and before): prints on all eight tracks, the unit's ten effects and their pages, several packs' effects with their values, kept settings across tape switches, timed soaks with the emulator's hazard checks (none in insert).

## Credits

The unit's own effects are built, run and kept apart as Faust's fx train does it, in [open-field-packs](https://github.com/LaP0573/open-field-packs) (MIT): the constructor table, terminal's construction, the mother region's constructor, the state each type keeps outside its object, and the spring and mother region words. Thank you.

MIT licence: [LICENSE](../LICENSE).
