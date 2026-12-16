| DELAY+: the stock delay's sites. GPL-2.0-or-later. JohanStache + Claude.
        .text
| jsr from 0x40071faa (replaces pea 0x8000ea70, the delay's input): dp_pre gets a pointer to the settings
| pointer pushed just before, and returns the input to push.
        .globl  dp_dlpre
dp_dlpre:
        move.l  %sp@+,%a0
        move.l  %a0,DLRET
        pea     %sp@
        jsr     dp_pre
        addq.l  #4,%sp
        move.l  %d0,%sp@-
        move.l  DLRET,%a0
        jmp     %a0@
        .data
        .align  4
DLRET:  .long   0

        .text
| jsr from 0x40071fbc (replaces move.l #160,%macsr), just after the delay has run: the loop's new input
| (*0x8000e250) and the wet output (0x8000e670) are ready, the loop's input not yet written to the line
        .globl  dp_dlpost
dp_dlpost:
        lea     %sp@(-16),%sp
        movem.l %d0-%d1/%a0-%a1,%sp@
        jsr     dp_post
        movem.l %sp@,%d0-%d1/%a0-%a1
        lea     %sp@(16),%sp
        move.l  #160,%macsr
        rts

| jsr from 0x400748c8 (replaces cmpi.l #384000,%d0), where the stock has worked out the delay's length in
| samples from TIME and the tempo. dp_time returns the target to use, already in range; Z set makes the
| stock's bls skip its own clamp.
        .globl  dp_tstub
dp_tstub:
        lea     %sp@(-12),%sp
        movem.l %d1/%a0-%a1,%sp@
        move.l  %d0,%sp@-
        jsr     dp_time
        addq.l  #4,%sp
        movem.l %sp@,%d1/%a0-%a1
        lea     %sp@(12),%sp
        cmp.l   %d0,%d0
        rts

| jsr from 0x400d56e8 (replaces ori.l #0x10001,%d0), in the live-play trig: the track-flag word is in d0
| (sign-extended). Bits 14 and 15 hold DELAY+'s settings and 0-6 LOOP and RESO (tracks 15-16), so they never become trig flags.
        .globl  dp_lpm
dp_lpm:
        andi.l  #0x3f80,%d0
        ori.l   #0x10001,%d0
        rts

| DIFF's two all-passes over one run of one channel, on the EMAC (fractional, saturating).
| void ap_run(int *x, int *p, int *q, int m, int g, int g2): x steps 8 bytes (one channel of the stereo block),
| p and q are the two rings (no wrap inside a run), m >= 1 samples; g and g2 are Q31.
|   w1 = x + g*d1, y1 = d1 - g*w1;  w2 = y1 + g2*d2, y = d2 - g2*w2
| Every accumulator used is read with movclr, so all are left clear, as the stock code expects.
        .text
        .globl  ap_run
ap_run:
        lea     %sp@(-28),%sp
        movem.l %d2-%d7/%a2,%sp@
        move.l  %macsr,%d5
        move.l  #0xa0,%macsr
        movea.l %sp@(32),%a0
        movea.l %sp@(36),%a1
        movea.l %sp@(40),%a2
        move.l  %sp@(44),%d4
        move.l  %sp@(48),%d6
        move.l  %sp@(52),%d7
1:      move.l  %a0@,%d0
        move.l  %a1@,%d1
        move.l  %d0,%acc0
        mac.l   %d6,%d1,%acc0
        move.l  %d1,%acc1
        movclr.l %acc0,%d2
        move.l  %d2,%a1@+
        msac.l  %d6,%d2,%acc1
        move.l  %a2@,%d3
        movclr.l %acc1,%d0
        move.l  %d0,%acc0
        mac.l   %d7,%d3,%acc0
        move.l  %d3,%acc1
        movclr.l %acc0,%d2
        move.l  %d2,%a2@+
        msac.l  %d7,%d2,%acc1
        movclr.l %acc1,%d0
        move.l  %d0,%a0@
        addq.l  #8,%a0
        subq.l  #1,%d4
        bne.s   1b
        move.l  %d5,%macsr
        movem.l %sp@,%d2-%d7/%a2
        lea     %sp@(28),%sp
        rts

| RESO's state-variable filter over one channel of a block, on the EMAC (fractional, saturating), in place.
| void rs_run(int *x, int *st, int n, int f, int q, int k, int kstep): x steps 8 bytes (one channel), st holds
| lp and bp; f, q and k are Q31, k moves by kstep each sample (on and off across a block).
|   lp += f*bp;  hp = x - q*bp - lp;  bp += f*hp;  x = x + k*bp
| The accumulators saturate, so the state can not run away; all are left clear (movclr), as the stock expects.
        .globl  rs_run
rs_run:
        lea     %sp@(-36),%sp
        movem.l %d2-%d7/%a2-%a4,%sp@
        move.l  %macsr,%a4
        move.l  #0xa0,%macsr
        movea.l %sp@(40),%a0
        movea.l %sp@(44),%a1
        move.l  %sp@(48),%d4
        move.l  %sp@(52),%d5
        move.l  %sp@(56),%d6
        move.l  %sp@(60),%d7
        movea.l %sp@(64),%a2
        move.l  %a1@,%d0
        move.l  %a1@(4),%d1
        move.l  #0x7fffffff,%d3
1:      move.l  %a0@,%d2
        move.l  %d0,%acc0
        mac.l   %d5,%d1,%acc0
        move.l  %d2,%acc1
        msac.l  %d6,%d1,%acc1
        movclr.l %acc0,%d0
        msac.l  %d3,%d0,%acc1
        movclr.l %acc1,%a3
        move.l  %d1,%acc0
        mac.l   %d5,%a3,%acc0
        movclr.l %acc0,%d1
        move.l  %d2,%acc1
        mac.l   %d7,%d1,%acc1
        movclr.l %acc1,%d2
        move.l  %d2,%a0@
        addq.l  #8,%a0
        add.l   %a2,%d7
        subq.l  #1,%d4
        bne.s   1b
        move.l  %d0,%a1@
        move.l  %d1,%a1@(4)
        move.l  %a4,%macsr
        movem.l %sp@,%d2-%d7/%a2-%a4
        lea     %sp@(36),%sp
        rts

| AGE's warm curve and hiss over the 32 stereo pairs going into the line (0.16): the same arithmetic as the C it
| replaces, sample for sample. void ag_run(int *b, int *par): par = { 1664525, 1013904223, hg, k, kn, xp, yp, xn, yn,
| h, r }; r (the hiss's random state) is written back. hg < 4096: track 15 is fading out and the hiss with it.
|   WARM(x) = x >= xp ? yp : x >= 0 ? x - (((x>>16)^2 >> 8) * k) * 2 : x <= -xn ? -yn : x + (((x>>16)^2 >> 8) * kn) * 2
        .macro  WARM
        tst.l   %d0
        blt.s   2f
        cmp.l   %d6,%d0
        blt.s   1f
        move.l  %a2,%d0
        bra.s   3f
1:      move.l  %d0,%d1
        swap    %d1
        muls.w  %d1,%d1
        asr.l   #8,%d1
        muls.l  %d4,%d1
        add.l   %d1,%d1
        sub.l   %d1,%d0
        bra.s   3f
2:      move.l  %d0,%d1
        add.l   %d7,%d1
        bgt.s   4f
        move.l  %a3,%d0
        neg.l   %d0
        bra.s   3f
4:      move.l  %d0,%d1
        swap    %d1
        muls.w  %d1,%d1
        asr.l   #8,%d1
        muls.l  %d5,%d1
        add.l   %d1,%d1
        add.l   %d1,%d0
3:
        .endm
        .macro  AGPAIR scale
        muls.l  %a4@,%d2
        add.l   %a4@(4),%d2
        move.l  %a0@,%d0
        WARM
        move.l  %d2,%d1
        asr.l   %d3,%d1
        .if \scale
        asr.l   #8,%d1
        asr.l   #4,%d1
        muls.l  %a4@(8),%d1
        .endif
        add.l   %d1,%d0
        move.l  %d0,%a0@+
        move.l  %a0@,%d0
        WARM
        move.l  %d2,%d1
        swap    %d1
        clr.w   %d1
        asr.l   %d3,%d1
        .if \scale
        asr.l   #8,%d1
        asr.l   #4,%d1
        muls.l  %a4@(8),%d1
        .endif
        add.l   %d1,%d0
        move.l  %d0,%a0@+
        .endm
        .text
        .globl  ag_run
ag_run:
        lea     %sp@(-40),%sp
        movem.l %d2-%d7/%a2-%a5,%sp@
        movea.l %sp@(44),%a0
        movea.l %sp@(48),%a4
        lea     %a0@(256),%a1
        move.l  %a4@(12),%d4
        move.l  %a4@(16),%d5
        move.l  %a4@(20),%d6
        movea.l %a4@(24),%a2
        move.l  %a4@(28),%d7
        movea.l %a4@(32),%a3
        move.l  %a4@(36),%d3
        move.l  %a4@(40),%d2
        move.l  %a4@(8),%d0
        cmpi.l  #4096,%d0
        blt     20f
10:     AGPAIR  0
        cmpa.l  %a1,%a0
        blt     10b
        bra     30f
20:     AGPAIR  1
        cmpa.l  %a1,%a0
        blt     20b
30:     move.l  %d2,%a4@(40)
        movem.l %sp@,%d2-%d7/%a2-%a5
        lea     %sp@(40),%sp
        rts
