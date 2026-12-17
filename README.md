# open-field packs

Packs for the OP-1 Field, for [open-field](https://github.com/LaP0573/open-field) on OS 1.7.3.

- **insert:** four effect slots on each tape track, with the unit's own effects and other packs', and a print that puts a track's chain into its audio.
- **zooq:** a four-band EQ in the unit's lists of effects, with animals that move with the sound.
- **EG:** an ADSR envelope generator as one more shape of the unit's value LFO, poly or mono.

Unofficial: not affiliated with Teenage Engineering. Nothing of the firmware is in this repository.

| Pack | What it is | Where it shows | Version | File |
| --- | --- | --- | --- | --- |
| [insert](#insert) | Four effect slots on each tape track: the unit's own effects, other packs' effects, a low-pass and a level; prints a track's chain into its audio | tape mode, a tap of help | 17 | [`insert.pack`](insert.pack) |
| [zooq](#zooq) | A four-band parametric EQ, one band on each knob | the effect lists of a synth, a drum or the master | 14 | [`zooq.pack`](zooq.pack) |
| [EG](#eg) | An ADSR envelope generator, poly or mono, as a shape of the value LFO | a synth or drum sound's value LFO page (T4) | 1 | [`eg.pack`](eg.pack) |

## insert

[![insert's chain page with 8 tracks: delay, beignet from another pack, phone and low-pass on track 1](pictures/insert.png)](pictures/insert.png)

A chain of four effects on each of tape tracks 1 to 4, like an insert chain in a mixer. The sound of the track goes through slot A, B, C, then D, drawn as a line from IN to OUT with a node for each slot under its knob. A slot holds one of the unit's own effects (delay, grid, punch, phone, nitro, cwo, terminal, spring, mother, fazer), another pack's effect (with its own page when it is made for fx train's wagons), or insert's own low-pass or level. With 8 tracks, tracks 5 to 8 too. In tape mode, tap **help** for the chain page of the selected track. **T1** to **T4** pick the track.

Each knob works its own slot (blue A, ochre B, grey C, red D):

|  | Every knob, its own slot |
| --- | --- |
| Turn | the slot's amount |
| Press and turn | open the list (turn, then click the same knob to pick) |
| Click | the slot's effect page |
| Shift + click | bypass the slot |
| Hold (1 s) | the slot alone (solo); again for the whole chain |
| Shift + press and turn | move the slot left or right |

|  | Blue | Ochre | Grey | Red |
| --- | --- | --- | --- | --- |
| Shift + turn | | | | the chain's amount |
| Shift + hold | | every amount back to full | print the track (twice to start) | the chain off or on |

[![The list on slot B: other packs' effects (PACK), then insert's own](pictures/insert-list.png)](pictures/insert-list.png)

- **An effect page:** the unit's own effects show their own page, as on a sound. Their four knobs set the track's slot, not your sounds. Other packs' effects made for fx train's wagons show their own page; the rest show their four values. Low-pass and level get a page of their own (below). A tap of help goes back to the chain.
- **Print:** with the tape stopped, shift + hold grey asks PRINT TRACK n?, and a second shift + hold grey within 4 seconds prints the track's chain into its own audio, effects of other packs and tails included; the chain goes off. Tape + undo brings the old audio and the chain back. Any other key stops a print and puts the tape back. This is the way to use a chain too heavy to play live.
- **The budget:** with base 77 or later, insert keeps the slots that play inside the room the unit has (the FREE figure of the settings' PERFS page), learning what play adds on your unit; on an older base, under about a quarter of the processor. A bypassed slot or a chain that is off costs nothing. An effect that would go past it is greyed out in the list.
- **Other packs' effects:** in all 32 slots with base 81 or later (8 before). A slot whose effect the base switches off for its cost shows SWITCHED OFF.
- **Kept with the tape:** every slot, value and setting, including other packs' effects' settings beyond their four knobs. Tapes from insert 16 load into slots A and B.
- **Needs:** spring and mother need fx train on the unit. Fazer is offered while your unit has it unlocked. Tracks 5 to 8 need 8 tracks 18 or later (hold tape and press T1 to T4).

[![Insert's page for low-pass](pictures/insert-lowpass.png)](pictures/insert-lowpass.png)

More: the [manual](insert/manual.md), the [notes for developers](insert/README.md), [what's new](insert/changes.json).

## zooq

[![zooq's page while the sound plays](pictures/zooq.png)](pictures/zooq.png)

A four-band parametric EQ. It shows as `zooq` in the unit's lists of effects, on a synth sound, a drum sound or the master. Its page (T3) has a corner for each band, with its type and frequency, and an animal for each band that moves with what the band does to the sound.

|  | Blue | Ochre | Grey | Red |
| --- | --- | --- | --- | --- |
| Band | low shelf, high-pass 6 to 36 dB/oct, or notch; 30 to 494 Hz | bell, notch, band-pass or low shelf; 80 Hz to 12.2 kHz | bell, notch, band-pass or high shelf; 80 Hz to 12.2 kHz | high shelf, low-pass 6 to 36 dB/oct, or notch; 2 to 15.8 kHz |
| Turn | the frequency (faster turns go further) | the same | the same | the same |
| Shift + turn | the gain, -12 to +12 dB | the same | the same | the same |
| Press and turn | the Q | the same | the same | the same |
| Click | the next band type | the same | the same | the same |
| Hold half a second | the band off or on | the same | the same | the same |
| Shift + click | the band back to its first settings | the same | the same | the same |

[![zooq's page with the low shelf's gain shown](pictures/zooq-gain.png)](pictures/zooq-gain.png)

Each band's type, gain, Q and on/off are kept with the sound, or with the master. Still being tested on the author's unit. More: [zooq's notes](zooq/README.md).

## EG

[![EG's ADSR page in poly, two notes held: one bar for each voice](pictures/eg.png)](pictures/eg.png)

An ADSR envelope generator as one more shape of the unit's own **value** LFO. On the value LFO's page (T4), click blue to step through the shapes: after the unit's last one comes the **envelope**. The value LFO then sends the envelope, times its amount, to its destination and parameter, so it reaches everything the value LFO does: the unit's engines, its envelope, the effect.

|  | Blue | Ochre | Grey | Red |
| --- | --- | --- | --- | --- |
| Value LFO page, on the envelope | click: the next shape; shift + click: the ADSR page | the amount | the destination | the parameter |
| ADSR page: turn | attack, 1 ms to 10 s | decay | sustain, 0 to 100% | release |
| ADSR page: click | back to the value LFO page (T4 too) | | | the mode: poly, mono retrig, mono legato |

- **Poly:** each voice has its own envelope, started by its note and released when that note ends. **Mono retrig:** one envelope for the sound, started again from zero by every note. **Mono legato:** started only by a note played while no other is held.
- Each sound keeps its settings with it. Its file keeps one of the unit's own shapes, so without the pack it plays that one.
- It changes three places of the firmware in memory at each start (the value LFO's oscillator and its note-on), checked against OS 1.7.3.

Tested on a unit with open-field 0.41 (base 62): poly and both monos, synth and drum sounds, settings kept with the sound. More: [EG's notes](eg/README.md).

## Pictures

The pictures are each pack's own page at twice its size. Insert's and EG's come from open-field's emulator; zooq's from its page tests (`zooq/tests_page.cpp --preview`). The unit's own effect pages are not shown: they are the firmware's.

## Install

On the [open-field install page](https://lap0573.github.io/open-field/), connect the unit, press **+** in the packs section and pick the `.pack` file. Send the change, then press **T1** on the unit to confirm.

On Windows or Linux you can also copy the `.pack` file into the unit's `packs` folder in disk mode, then leave disk mode and restart.

If a pack ever acts up, hold **help** while switching on: the unit starts without packs, and you can take the pack away.

## Build

Each pack's folder holds its source and its `recipe.json`. The finished packs are at the top. Build with an open-field checkout:

    python3.12 -I build.py --open-field ~/open-field --make insert
    python3.12 -I build.py --open-field ~/open-field zooq

`--make` writes the tables and cards again from `profile.json` and `recipe.json`.

## About

Packs for the OP-1 Field, for open-field on OS 1.7.3. Unofficial: not affiliated with Teenage Engineering. MIT licence ([LICENSE](LICENSE)). insert builds the unit's own effects as Faust's fx train does (MIT), with thanks.
