# insert: four effect slots on each tape track

The pull request to open-field that changes `catalog/packs/insert.json` (a copy is beside this file). Since version 17 the entry follows this repository's `main` (`"follow": "main"`: no commit, SHA-256, size, places or level; the picture by path), so a new version needs no pull request: push `insert.pack` with a higher version and its notes in `insert/changes.json` to `main`, then run `python3.12 -I tools/catalog_check.py --fetch` in open-field. A pull request is still needed to change `needs`, `folders`, `firmware`, `repository`, `path` or `follow`; run `catalog_check.py --files <folder with insert.pack>` before opening one.

---

insert puts a chain of four effects on each tape track (1 to 4, and 5 to 8 with 8 tracks 18 or later): the unit's own effects (built and run as fx train builds its wagons, MIT, credited), other packs' effects through the rack, and a low-pass and a level of its own. The chain page opens with a help tap in tape mode, and each slot's effect page opens from it. Source: https://github.com/booboono1/open-field-packs/tree/main/insert (manual, README, notes).

This brings the entry from version 16 to 17.

**The entry now follows `main`** of booboono1/open-field-packs instead of a pinned commit (no commit, SHA-256, size, places or level; the picture by path), so insert's next versions reach the page without a pull request here. `main` holds only builds tested on the unit; work happens on other branches. Version 17 is on `main` now (`be11aa8`), so nothing changes for owners today.

**Four slots, one knob a slot.** Each knob works its own slot: turn for the amount, press and turn to pick, click for its page, shift + click to bypass, hold for solo, shift + press and turn to move it in the chain. Shift + turn red is the chain's amount; shift + hold ochre sets every amount to full, grey prints (twice), red switches the chain. The controls are one table in the source (`CONTROLS`), and the page's hints are made from it. Tapes from insert 16 and older load into slots A and B.

**The page** draws the chain as a line from IN to OUT, a node a slot under its knob, in the unit's own letters (`op1f_text_set` placeholders in insert's own picture); the nodes and the wire are picture shapes moved with `op1f_move`. With 8 tracks first.

**Budget from the unit's room.** With base 77 (`op1f_sound_free`, named weak) insert keeps its playing slots inside the room the unit has, the PERFS page's FREE: readings only while its slots play steadily (two of the base's measures), with insert's own most over the same seconds; with the tape stopped, the room read before any play less a reserve for what play adds, learned on the unit at each playing reading; nothing is let go while stopped, so a tape's chains play as kept. On an older base, 145,000 cycles as before.

**32 places.** With base 81 (`op1f_rack_places`, named weak) other packs' effects can fill all 32 slots; on an older base 8. `OP1F_TOO_LARGE` past 7 (four other packs hold the places) keeps insert to 8, and `op1f_rack_run`'s `OP1F_NOT_HERE` for a ready effect (switched off by the base for its cost) shows SWITCHED OFF on the slot.

**Firmware changes:** none new. The same 8 places as version 16 (the tape mixer's entry, five hooks in the effect page's update, the synth's and drum's "effect on" getters); the print calls the firmware's chunk read and write, snapshot, undo and clip store as before.

**Tested** on an OP-1 Field (1.7.3), base 77 (release 0.51), 8 tracks 21, fx train and about 60 other packs, version 17's builds: the chain page and its gestures, picks before and while playing, solo, bypass, the chain on and off, amounts to full; a version 3 tape read into A and B; the budget's readings over minutes of play (steady between readings, reserve learned at 22K to 78K), no slot let go at a start; the page and list's frame cost. In open-field's emulator, base 81 and 8 tracks 21: all 32 slots holding other packs' effects (rack places 0 to 31, all ready), kept and read back; chains switched on while playing past the room, the slots past it let go; a print through four slots with a pack effect at rack place 8, a tail joined, undo and redo; base 77 holding to 8 places. On the unit with base 79 (release 0.52), the build before the release's last two fixes: veffgraindelay 5 (which now declares wagons) opened its own page from a slot, its shift settings kept per slot; juneaux (no wagons) showed insert's four-value page; a 4-slot print on track 2 (phone, laundromat, juneaux, fazer): 255 chunks, none held at full scale, the tail joined, about 6.5 minutes; undo and redo after it. The last two fixes (a kept-text log line at most every 2 s a slot; the learned reserve never under 20,000) were checked in the emulator only. Then on base 81 (release 0.53) with the release build: 12 pack effects on tracks 1 to 3 at rack places 0 to 11, every one ready, smash and veffgraindelay with their own pages, a kept-text line every 2 s while turning a shift knob. Not tested: a fifth host pack past 7, an effect switched off by the base.

Version 16 was tested as follows:

**Tested** on an OP-1 Field (1.7.3), base 63 (release 0.42), 8 tracks 21, fx train and about 60 other packs, version 16: prints on tracks 1 to 8 with the unit's effects and other packs' effects (two in one chain), delay tails joined onto clips, undo and redo after several prints with the undo history full, cancel by a key, the refusals (pan, volume, mute); the tape's maps checked sound after every print by a logging pack; the budget with bypassed slots and chains off, and after a heavy effect was taken off. In open-field's emulator: printed against live at -130 dB of the signal on tracks 1 and 5. The hint under grey was added after the unit tests and checked in the emulator only. Not tested: two separate tail runs in one print, a pack effect switched off by the base mid-print (the print stops and undoes), moving a joined clip.

Version 15 was tested as follows:

**Tested** on an OP-1 Field (1.7.3) with 8 tracks 18, fx train 28 and about 60 other packs:

- base 58 (release 0.39), the main build before it with the same `op1f_rack_page_show`, and the released base 56: other packs' own pages (flamingo, smash, footage, laundromat, orbit) and, on base 56, insert's four-value page in their place
- the ten unit effects and their pages, T1 to T4 and tape + T1 to T4, the mode keys, kept settings across tape switches and restarts
- heavy sessions up to 93 % audio load: insert at most about 150,000 cycles, no exception, the valve never acting where insert was not behind

In open-field's emulator: timed soaks of random use with `--hazards` (none in insert), every valve action inside a stretch the firmware itself reported late. `catalog_check.py --files` passes on open-field main.
