# insert

Two effect slots on each of the tape's tracks 1 to 4 (and 5 to 8 with **8 tracks**), one after the other, like an insert chain in a mixer. A slot holds one of the unit's own effects (delay, grid, punch, phone, nitro, cwo, terminal, spring, mother, fazer) one of the effects other packs add to the unit (flamingo, smash, footage and the like), or one of insert's own (low-pass, level). The effects work on the tape as it plays.

## Open the chain page

In tape mode, tap **help** (press it briefly). The chain page of the selected track opens. Tap help again to close it. Holding help still shows the unit's own help, as before.

**T1** to **T4** pick the track, as ever. With 8 tracks, hold **tape** and press **T1** to **T4** for tracks 5 to 8, as 8 tracks has it. The page follows the track you pick.

## The chain page

The page shows the track's two slots: **A** on the left, then **B**. The sound goes through A, then through B. Top right is the chain's amount. Beside the track numbers, a mark shows where a chain plays. With 8 tracks the page shows all eight numbers.

- **blue**: slot A's amount. Turn it. With **shift**, it moves in finer steps.
- **ochre**: slot B's amount, the same.
- **red**: the chain's amount, for both slots together.
- **click blue** or **click ochre** (press and let go without turning): open that slot's effect page.
- **shift + click blue** or **ochre**: bypass that slot, or bring it back. A bypassed slot shows BYPASS and passes the sound.
- **click grey**: swap A and B.
- **shift + click grey**: print the track's chain into its audio (press it twice; see "Print a track").
- **click red**: switch the whole chain off or on.
- **shift + click red**: both amounts and the chain's back to full.

## Pick an effect

Press **blue** (for slot A) or **ochre** (for slot B) and turn it a little: the list comes up. Let go of the knob; the list stays open. Turn the same knob to move, one effect a step, and **click** it to pick the effect it stands on. **help**, a click of another knob or a change of track closes the list with nothing changed.

OFF is at the top, then the unit's own effects (marked UNIT), then other packs' effects (PACK), then insert's own (INSERT). The list steps over the effects you cannot pick now: greyed with OVER BUDGET (they would take insert past what it may spend, see "The budget") or NO PLACE (see "What to know").

## An effect's own page

Click the slot's knob (blue or ochre) to open its effect page. Tap **help** to go back to the chain.

- **The unit's own effects:** their own page, as on a sound. The four knobs set the effect for this track's slot, not for your sounds.
- **Low-pass:** blue is the cutoff, ochre the resonance.
- **Level:** blue is the level.
- **Other packs' effects:** with base 58 or later, an effect made to be shown by another pack opens its own page here (flamingo's pond, for instance), its knobs working as on T3, shift layer too. Other packs' effects (lint, chroma, syrup and the veff effects, for instance), and all of them on an older base, show insert's page of their four values.

T1 to T4 (and tape + T1 to T4 for 5 to 8) move to the same slot of another track.

## Print a track

A print puts the track's chain into the track's own audio on the tape, so the track sounds the same with the chain switched off.

1. Stop the tape. On the chain page of the track, press **shift + click grey**. The page asks PRINT TRACK n?
2. Press **shift + click grey** again within 4 seconds. The print starts. The page shows how far it is (CHUNK a OF b).
3. When it is done the page says PRINTED and the chain is off: its sound is now in the tape.

- **Any other key** while it prints stops it. The tape goes back exactly as it was and the chain stays on.
- **tape + undo** (the tape key held, then the key under undo) brings the old audio back, and turns the chain on again. **tape + redo** prints it again.
- An effect that rings on (a delay, a reverb) is printed until it has died away. The clip on the tape screen grows to hold it.
- Other packs' effects are printed too.
- Tracks 5 to 8 need **8 tracks** version 21 or later.

A print is refused, with the reason on the page, when the tape moves, the disk mode is open, the chain is off or empty, the track's pan is not in the middle, the track is muted or turned very low, the track holds nothing, or the tape has too little room left. Set the pan to the middle and the level up for the print, then set them back: the mixer applies them to the printed track as it did before.

Undo of a print lasts until the unit restarts or you load another tape, as the unit's own undo does.

## The budget

The processor is shared with the unit and every other pack. So insert keeps all its slots together, on all the tracks, under about a quarter of it. The chain page shows what they cost now, top centre: COST 67K / 145K, for example. It turns red as it nears the limit.

Only slots that play count: a bypassed slot, a slot at amount 0 and every slot of a chain that is off cost nothing. The processor does not run them either.

An effect that would go past the limit is greyed out in the list and cannot be picked. A tape whose chains cost more than the limit plays what fits, in order (track 1 A, 1 B, 2 A and so on). The rest show OVER BUDGET and pass the sound. Nothing is lost: free some room, and they play again.

Taking a bypass off or switching a chain on uses the room that is left. If there is not enough, that slot shows OVER BUDGET and passes the sound; the slots already playing go on. Bypass or take off something else, and it plays.

## Kept with the tape

Every slot, value, amount and bypass is kept with the tape, and an other pack's effect's own settings beyond its four values (a shift layer, for instance). They come back when you load it again.

## What to know

- Tracks 5 to 8 need **8 tracks** version 18 or later. Without it, insert shows tracks 1 to 4, and any chains on 5 to 8 stay kept with the tape.
- Other packs' effects: at most 8 slots in all can hold one (the base's places for insert); past that the list shows NO PLACE. An effect whose pack is not on the unit shows PACK: NOT READY and passes the sound.
- **Spring** and **mother** need **fx train** on the unit. Without it they are greyed out.
- **Fazer** is offered only while your unit has it unlocked.
- When the tape plays, the tape screen shows FX and a box for each track whose chain plays (with 8 tracks, two rows: 1 to 4 on top, 5 to 8 below).
- If the processor falls behind, insert fades out its costliest slot still playing (marked OVERLOAD), then the next if the unit is still behind. Turn any knob on the chain page to bring them back.
- The budget counts only insert. A heavy synth sound with heavy effects of its own can still make the unit crackle while insert's slots play: take an effect off (in insert or on the sound) if it does.
