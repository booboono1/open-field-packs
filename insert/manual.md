# insert

Four effect slots on each of the tape's tracks 1 to 4 (and 5 to 8 with **8 tracks**), one after the other, like an insert chain in a mixer. A slot holds one of the unit's own effects (delay, grid, punch, phone, nitro, cwo, terminal, spring, mother, fazer), one of the effects other packs add to the unit (flamingo, smash, footage and the like), or one of insert's own (low-pass, level). The effects work on the tape as it plays, and a print puts a track's chain into its audio for good.

## Open the chain page

In tape mode, tap **help** (press it briefly). The chain page of the selected track opens. Tap help again to close it. Holding help still shows the unit's own help, as before.

**T1** to **T4** pick the track, as ever. With 8 tracks, hold **tape** and press **T1** to **T4** for tracks 5 to 8, as 8 tracks has it. The page follows the track you pick.

## The chain page

The page draws the track's chain as a line from IN to OUT, with a round node for each slot: **A** (blue), **B** (ochre), **C** (grey) and **D** (red), each under its own knob. The sound goes through A, then B, then C, then D. Above a node is its effect's name, below it the slot's letter and amount. The disc inside a node grows with the amount.

A node in its knob's colour works on the sound, and the line stops at it. A dark node lets the sound run straight through: an empty slot, a bypassed one, a slot left out by a solo, or one that does not fit the budget. The reason shows under the node (BYPASS, SOLO, OVER BUDGET, NO PLACE, SWITCHED OFF).

Top right is the chain's amount, or OFF. Top centre is the budget (see "The budget"). Beside the track numbers on the tape screen, a mark shows where a chain plays.

Each knob works its own slot:

- **turn**: the slot's amount.
- **press and turn**: open the effect list for the slot (see "Pick an effect").
- **click** (press and let go without turning): open the slot's effect page.
- **shift + click**: bypass the slot, or bring it back.
- **hold** (about a second): hear that slot alone (solo); hold it again for the whole chain.
- **shift + press and turn**: move the slot a place left or right in the chain.

With **shift**, some knobs also work the whole chain:

- **shift + turn red**: the chain's amount, for all four slots together.
- **shift + hold ochre**: every amount back to full.
- **shift + hold grey**: print the track's chain into its audio (twice; see "Print a track").
- **shift + hold red**: switch the whole chain off or on.

The page's foot lists these: hold **shift** to see the shift ones.

## Pick an effect

Press a slot's knob and turn it a little: the list comes up. Let go of the knob; the list stays open. Turn the same knob to move, one effect a step, and **click** it to pick the effect it stands on. **help**, a click of another knob or a change of track closes the list with nothing changed.

OFF is at the top, then the unit's own effects (marked UNIT), then other packs' effects (PACK), then insert's own (INSERT). The list steps over the effects you cannot pick now: greyed with OVER BUDGET (they would take the unit past what it can run, see "The budget") or NO PLACE (see "What to know").

## An effect's own page

Click the slot's knob to open its effect page. Tap **help** to go back to the chain.

- **The unit's own effects:** their own page, as on a sound. The four knobs set the effect for this track's slot, not for your sounds.
- **Low-pass:** blue is the cutoff, ochre the resonance.
- **Level:** blue is the level.
- **Other packs' effects:** an effect made to ride fx train's wagons (its pack says so) opens its own page here (flamingo's pond, for instance), its knobs working as on T3, shift layer too. Other packs' effects show insert's page of their four values, until their makers add that.

T1 to T4 (and tape + T1 to T4 for 5 to 8) move to the same slot of another track.

## Print a track

A print puts the track's chain into the track's own audio on the tape, so the track sounds the same with the chain switched off. It is the way to use a heavy chain: the print takes its time, so a chain too heavy to play live prints all the same.

1. Stop the tape. On the chain page of the track, hold **shift** and hold **grey** for about a second. The page asks PRINT TRACK n?
2. Do it again within 4 seconds. The print starts. The page shows how far it is (CHUNK a OF b).
3. When it is done the page says PRINTED and the chain is off: its sound is now in the tape.

- **Any other key** while it prints stops it. The tape goes back exactly as it was and the chain stays on.
- **tape + undo** (the tape key held, then the key under undo) brings the old audio back, and turns the chain on again. **tape + redo** prints it again.
- An effect that rings on (a delay, a reverb) is printed until it has died away. The clip on the tape screen grows to hold it.
- Other packs' effects are printed too.
- Tracks 5 to 8 need **8 tracks** version 21 or later.

A print is refused, with the reason on the page, when the tape moves, the disk mode is open, the chain is off or empty, the track's pan is not in the middle, the track is muted or turned very low, the track holds nothing, or the tape has too little room left. Set the pan to the middle and the level up for the print, then set them back: the mixer applies them to the printed track as it did before.

Undo of a print lasts until the unit restarts or you load another tape, as the unit's own undo does.

## The budget

The processor is shared with the unit and every other pack. With base 77 or later, insert asks the base how much room the unit has (the FREE figure of the settings' PERFS page) and keeps its slots inside it. The chain page shows what insert's slots cost and the room they have, top centre: COST 98K / 290K, for example. It turns red as it nears the limit. Right after the unit starts it shows "/ ?" for a moment, until the base has measured.

- **While the tape plays,** insert reads the room every few seconds, once the chains have played steadily for a few seconds.
- **While the tape is stopped,** the room keeps back what playing adds (the tape's own play and what wakes with it): insert learns how much that is on your unit each time the tape plays.
- On a base older than 77, insert keeps itself under 145K, as before.

Only slots that play count: a bypassed slot, a slot at amount 0 and every slot of a chain that is off cost nothing. The processor does not run them either.

An effect that would go past the limit is greyed out in the list and cannot be picked. A tape's chains always play as they were kept when you load it; if the tape then plays and the unit has less room than they need, the slots past it, in order (track 1 A, 1 B, 1 C, 1 D, 2 A and so on), show OVER BUDGET and pass the sound. Nothing is lost: free some room, and they play again. Taking a bypass off or switching a chain on uses the room that is left in the same way.

Heavy chains are best printed (see "Print a track"): playing many heavy effects live makes the screen slower, even when the sound keeps up.

## Kept with the tape

Every slot, value, amount and bypass is kept with the tape, and an other pack's effect's own settings beyond its four values (a shift layer, for instance). They come back when you load it again. Tapes saved by insert 16 or older load with their two slots as A and B.

## What to know

- Tracks 5 to 8 need **8 tracks** version 18 or later. Without it, insert shows tracks 1 to 4, and any chains on 5 to 8 stay kept with the tape.
- Other packs' effects: with base 81 or later all 32 slots can hold one; on an older base, 8 slots in all. Past that, or when four other packs already hold the base's extra places, the list shows NO PLACE. An effect whose pack is not on the unit shows NOT READY and passes the sound.
- When the unit runs out of time, the base switches off its heaviest effect and names it on the settings' PERFS page. A slot whose effect it switched off shows SWITCHED OFF and passes the sound until the base runs it again.
- **Spring** and **mother** need **fx train** on the unit. Without it they are greyed out.
- **Fazer** is offered only while your unit has it unlocked.
- When the tape plays, the tape screen shows FX and a box for each track whose chain plays (with 8 tracks, two rows: 1 to 4 on top, 5 to 8 below).
- If the processor falls behind, insert fades out its costliest slot still playing (marked OVERLOAD), then the next if the unit is still behind. Turn any knob on the chain page to bring them back.
