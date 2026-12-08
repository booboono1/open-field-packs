/* Made for OS 1.7.3. The pack `eg`: entered by the jump the loader writes at 0x8d50d3fa, the entry of the value LFO's
 * oscillator, which the value LFO's apply calls on the audio thread with R0 (the phase it advances) and R1 (the LFO's
 * eight words), and whose answer the caller takes from R0's low half. The stub asks adsr_osc (eg.cpp) with the same
 * two arguments, keeping them and RETS around the call. An answer with its top bit set is ours: its low half goes back
 * to the caller at once. Otherwise the firmware's oscillator runs through the room as if nothing had happened. At a
 * function's entry only R0, R1 and RETS are live; P1 carries the jump (the displaced instructions write it first), and
 * R2 and CC are free (a call may change them). While no sound is on adsr (adsr_on_mask is 0) the stub goes straight to
 * the room: the firmware's oscillator, with no call of ours.
 */
.text
.align 2
.global op1f_adsr_osc_entry
.type op1f_adsr_osc_entry, STT_FUNC
op1f_adsr_osc_entry:
    P1.H = adsr_on_mask;
    P1.L = adsr_on_mask;
    R2 = [P1];
    CC = R2 == 0;
    IF CC JUMP .Lstock_now;            /* no sound on adsr: the firmware's, at once */
    [--SP] = RETS;
    [--SP] = R0;
    [--SP] = R1;
    SP += -12;                          /* the argument space of the call */
    CALL adsr_osc;
    SP += 12;
    CC = R0 < 0;
    IF !CC JUMP .Lstock;
    R1 = [SP++];
    R1 = [SP++];                        /* R0 is the answer: the saved one is dropped */
    RETS = [SP++];
    RTS;
.Lstock:
    R1 = [SP++];
    R0 = [SP++];
    RETS = [SP++];
    P1.H = op1f_adsr_osc_room;
    P1.L = op1f_adsr_osc_room;
    JUMP (P1);                          /* the displaced instructions, then 0x8d50d402 */
.Lstock_now:
    P1.H = op1f_adsr_osc_room;
    P1.L = op1f_adsr_osc_room;
    JUMP (P1);
.size op1f_adsr_osc_entry, .-op1f_adsr_osc_entry

/* The room: the eight bytes the loader copies from the running firmware and the eight of the jump back. */
.section .bss
.balign 4
.global op1f_adsr_osc_room
.type op1f_adsr_osc_room, STT_OBJECT
op1f_adsr_osc_room:
    .space 16
.size op1f_adsr_osc_room, .-op1f_adsr_osc_room
