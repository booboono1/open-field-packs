# EG as a shape of the unit's value LFO: the investigation

Read from the owner's own OS 1.7.3 image (`1.7.3+0`, SHA-256 `d134eb1a…`, all 74 of open-field's places matching) on 2026-12-07, with open-field's `ldr_dump_records.py`, `bfin_sweep.py`, `bfin_callers.py`, `ldrmem.py` and `place_sum.py`. Nothing was run on a unit or in the emulator for this. Addresses are OS 1.7.3's. No firmware bytes or listings are in this file.

## What the value LFO is

- **Its kind:** 1 in the firmware's numbering (`content/op1_factory.json`, `lfo_types`: tremolo 0, value 1, random 2, element 3, midi 4, velocity 5). The `lfo` pack of open-field-packs mapped the object model (`lfo/build_i_lfo4.cpp`, its table `KIND`). For value:
  - built by `0x8d50d2c0`;
  - its object is 3 words: the class pointer, a phase word at +4, and a half-word at +8;
  - its classes (method tables) are `0x840ae384` (a voice), `0x840ae3bc` (the effect side) and `0x840ae3a0` (a drum voice);
  - it keeps 3 words outside its objects at `0x08026a14`: the oscillator that all voices share when the LFO runs free.
- **Its methods:** slot [2] of each class is the apply, `int apply(self, const u32* words, int cls)` at `0x8d50d4c8`, shared by every class. It moves the destination's value for the class being played: 0 the engine of a voice, 1 its envelope, 2 the effect, 3 to 5 the drum's. It answers 1 when it moved something. Slot [3] is the note-on, `0x8d50d2ce`: unless the LFO runs free, it starts the voice's phase from zero. Slots [0] and [1] are destructors.
- **The eight words** (the sound's `lfo_params`, each in the upper half of its word, at `0x119037e0 + 32 × slot` for the synth and `0x11903ae0 + 32 × slot` for the drum):
  - word 0 is the speed;
  - word 1 is the amount;
  - word 2 holds the destination in its top 4 bits and the free-running flag at bit 27;
  - word 4 holds the shape in its top 3 bits.
- **The oscillator:** `int osc(u32* state, const u32* words)` at `0x8d50d3fa`, on the audio thread. It turns the speed into a phase step (through `0x8d50d3b8`), advances the phase in `state`, and makes the shape from it:
  - 0: a sine, from a table;
  - 1: a square;
  - 2 and 3: the two saws.

  It scales the shape by the amount and answers the value in the low half of R0. Its two callers both use the low half only. A shape of 4 to 7 is not handled: the answer is then whatever was left in R0.
- **Its two callers**, both inside the value LFO's apply and nowhere else:
  - `0x8d50d566`, on a voice's own phase (`self + 4`);
  - `0x8d50d578`, on the shared free-running oscillator.
- **After the oscillator,** the apply picks the destination's handler from a table of six at `0x840ae474` (destination 6 is none). The handlers write into the unit's own parameter scratch, which is the same path the value LFO uses for every parameter it can reach: the unit's engines, the envelope, the effect, and so on.

## The way in

- **One patch:** a `jump` with a trampoline at the oscillator's entry, `0x8d50d3fa`. `place_sum.py` reports:
  - its 8 bytes end on an instruction boundary;
  - a trampoline copies the 8 bytes, with a room of 16 bytes;
  - its sum is `0x44941d50`.

  Only the value LFO reaches this function, so nothing else changes. No other pack or the base patches near it (checked against open-field's profiles, open-field-packs and this repository).
- **Our function** takes the same two arguments. It finds the sound from the `words` pointer (the synth's or the drum's block, slot = offset / 32, a shift). When that sound's value LFO is set to adsr, it answers the amount × the envelope (0 to 1) in the low half. Otherwise, and for any other `words` (the `lfo` pack's extra LFOs), it calls the trampoline: the stock oscillator, unchanged.
- **The envelope's clock** (as first planned; the pack now steps the envelopes in the oscillator's hook on the processor's cycle counter instead, to take none of the base's stage budget): a level 6 sound stage at the `instrument` point, called once a block for the synth and once for the drum. It steps that instrument's envelope (`adsr_env.h`, as now), and the oscillator hook only reads the level. The notes come from level 5's notes heard, as now: one envelope per instrument, retriggered by every note.
- **Saving:** the sound keeps the unit's own value LFO with a stock shape (0 to 3) in its file, and the pack keeps "this sound's value LFO is adsr" plus the four settings in its own member (`adsr_env`). Without the pack, or on stock firmware, the sound plays its ordinary value LFO. A shape of 4 is never written, because stock would play whatever was left in R0.
- **The page:** the unit's value LFO page stays the unit's own (screen 32 in op1emu; the firmware answers it through `lfo_screen_of`, `0x8fc275e4`). The pack's input function takes shift + blue (SHAPE) on that page: past the last stock shape it switches the sound to adsr, and back it returns the shape that was there. The pack paints an ADSR shape mark over the shape's icon while adsr is on, and a click of blue opens the ADSR page (the base's blank page, pushed with `op1f_page_show`, as now).

## Not known yet

- What the unit's own value page does with a knob click (blue's especially), and whether shift + blue really steps word 4's top bits 0 to 3 and stops there. Both are to be watched in op1emu before choosing the gestures.
- The value page's ENVELOPE box: which word it is and what it does. It may change what the amount does over a note.
- Whether the instrument stage is called in blocks where the instrument plays nothing. If not, the envelope's release would have to step on the next block it is called.
- Per-voice envelopes. The note-on is per voice (class slot [3]), but there is no per-voice note-off among the methods, so v1 stays one envelope per instrument.

## Poly (added the same day)

- **Each voice's LFO object** is in a table of pointers: `0x84a03c90 + 4 × voice` for the synth's 6 voices, `0x84a03ca8 + 4 × voice` for the drum's 8. For a voice, the apply hands the oscillator the voice's object + 4 as its phase. For the effect side it hands its own object, which is in neither table, and for a FREE LFO `0x08026a14`.
- **The per-voice note-on.** The instrument calls the value LFO's note-on (class slot [3], `0x8d50d2ce`) for a voice right after giving it a note, through `0x8d504496` (synth) and `0x8d50441a` (drum). The `lfo` pack patches those call sites, so this pack takes the method-table words instead: `0x840ae390` (synth voice class) and `0x840ae3ac` (drum voice class), in `word` form. Each sum is `0x106905be`.
- **The voice's note.** The synth's voice allocation (around `0x8f007968`) picks a voice and calls the LFO note-on in the same call as the note's dispatch, after level 5's notes heard has seen the note. So the note heard last on the instrument is the voice's note, and a voice is gated while that note is held.
- **Tried in op1emu:** two notes started at different times, each with its own envelope, the first released while the second held.
