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
| void rs_run(int *x, int *st, int n, int f, int q, int k, int kstep, int g, int gstep, int *pk): x steps 8 bytes
| (one channel), st holds lp and bp; f, q and k are Q31, k moves by kstep each sample (on and off across a block).
|   lp += f*bp;  hp = x - q*bp - lp;  bp += f*hp;  y = x + k*bp;  *pk = max(*pk, |y|);  x = y*g  (g Q31, += gstep)
| 0.24: the level hold's gain and its peak ride along in the same loop (they were two more passes in C).
| The accumulators saturate, so the state can not run away; all are left clear (movclr), as the stock expects.
        .globl  rs_run
rs_run:
        lea     %sp@(-44),%sp
        movem.l %d2-%d7/%a2-%a6,%sp@
        move.l  %macsr,%a4
        move.l  #0xa0,%macsr
        movea.l %sp@(48),%a0
        movea.l %sp@(52),%a1
        move.l  %sp@(56),%d4
        move.l  %sp@(60),%d5
        move.l  %sp@(64),%d6
        move.l  %sp@(68),%d7
        movea.l %sp@(72),%a2
        movea.l %sp@(76),%a6
        movea.l %sp@(84),%a5
        movea.l %a5@,%a5
        move.l  %a1@,%d0
        move.l  %a1@(4),%d1
        lsl.l   #3,%d4
        lea     %a0@(0,%d4:l),%a1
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
        move.l  %d2,%d4
        bpl.s   2f
        neg.l   %d4
2:      cmp.l   %a5,%d4
        ble.s   3f
        movea.l %d4,%a5
3:      mac.l   %d2,%a6,%acc0
        movclr.l %acc0,%d2
        move.l  %d2,%a0@
        addq.l  #8,%a0
        add.l   %a2,%d7
        adda.l  %sp@(80),%a6
        cmpa.l  %a1,%a0
        blt.s   1b
        movea.l %sp@(52),%a1
        move.l  %d0,%a1@
        move.l  %d1,%a1@(4)
        movea.l %sp@(84),%a0
        move.l  %a5,%a0@
        move.l  %a4,%macsr
        movem.l %sp@,%d2-%d7/%a2-%a6
        lea     %sp@(44),%sp
        rts

| AGE over the 32 stereo pairs going into the line (0.26). void ag_run(int *b, int *par): par = { 1664525, 1013904223,
| hg, K, Kn, xp, yp, xn, yn, h, r, drop, dg, dstep, nl, hiss, (end), (macsr) }. Per sample: the warm curve, then the
| hiss, then the dropout's sag (when drop is set: (x >> 12) * dg, dg += dstep a pair). The hiss is one value a pair,
| the same in both channels: a one-pole low pass at ~2 kHz, twice the level to make up, scaled by hg (it follows the
| echoes, and track 15's mute); off (hiss 0) when it would be under -90 dBFS. One random number feeds two pairs (its
| top bits, then the bits under those). r, dg and the low pass state are written back.
|   WARM(x) = x >= xp ? yp : x >= 0 ? x - k x^2 / 2^39 : x <= -xn ? -yn : x + kn x^2 / 2^39
| on the EMAC (fractional, saturating): x^2 >> 31, then times K = k << 22 (Kn = kn << 22), taken twice. 0.25 and before
| did it as (((x>>16)^2 >> 8) * k) * 2 on the integer unit: the same curve, the rounding a few LSBs apart.
| Below 16 << 16 (and above -15 << 16) the curve changes x by less than one LSB of 0.25's: those skip it.
| Registers: d0 x, d1 temp, d2 r, d3 h+11, d4 K, d5 hg, d6 the hiss (low passed), d7 Kn, a0 b, a1 xn, a2 yp, a3 yn,
| a4 par, a5 dg, a6 xp
        .macro  WARM
        tst.l   %d0
        blt.s   2f
        cmpi.l  #0x100000,%d0
        blt.s   3f
        cmp.l   %a6,%d0
        blt.s   1f
        move.l  %a2,%d0
        bra.s   3f
1:      move.l  %d0,%acc0
        mac.l   %d0,%d0,%acc1
        movclr.l %acc1,%d1
        msac.l  %d1,%d4,%acc0
        msac.l  %d1,%d4,%acc0
        movclr.l %acc0,%d0
        bra.s   3f
2:      cmpi.l  #-0xf0000,%d0
        bge.s   3f
        move.l  %a1,%d1
        add.l   %d0,%d1
        bgt.s   4f
        move.l  %a3,%d0
        neg.l   %d0
        bra.s   3f
4:      move.l  %d0,%acc0
        mac.l   %d0,%d0,%acc1
        movclr.l %acc1,%d1
        mac.l   %d1,%d7,%acc0
        mac.l   %d1,%d7,%acc0
        movclr.l %acc0,%d0
3:
        .endm
        .macro  AGCH hiss,drop
        .if \hiss
        add.l   %d6,%d0
        .endif
        .if \drop
        asr.l   #8,%d0
        asr.l   #4,%d0
        move.l  %a5,%d1
        muls.l  %d1,%d0
        .endif
        move.l  %d0,%a0@+
        .endm
        .macro  HISS lo
        move.l  %d2,%d1
        .if \lo
        lsl.l   #8,%d1
        lsl.l   #2,%d1
        .endif
        asr.l   %d3,%d1
        muls.l  %d5,%d1
        sub.l   %d6,%d1
        asr.l   #2,%d1
        add.l   %d1,%d6
        .endm
        .macro  AGPAIR hiss,drop,lo
        .if \hiss
        HISS    \lo
        .endif
        move.l  %a0@,%d0
        WARM
        AGCH    \hiss,\drop
        move.l  %a0@,%d0
        WARM
        AGCH    \hiss,\drop
        .if \drop
        adda.l  %a4@(52),%a5
        .endif
        .endm
        .macro  AGLOOP hiss,drop
1001:   muls.l  %a4@,%d2
        add.l   %a4@(4),%d2
        AGPAIR  \hiss,\drop,0
        AGPAIR  \hiss,\drop,1
        cmpa.l  %a4@(64),%a0
        blt     1001b
        .endm
        .text
        .globl  ag_run
ag_run:
        lea     %sp@(-44),%sp
        movem.l %d2-%d7/%a2-%a6,%sp@
        movea.l %sp@(48),%a0
        movea.l %sp@(52),%a4
        move.l  %macsr,%d0
        move.l  %d0,%a4@(68)
        move.l  #0xa0,%macsr
        lea     %a0@(256),%a1
        move.l  %a1,%a4@(64)
        move.l  %a4@(12),%d4
        move.l  %a4@(16),%d7
        move.l  %a4@(8),%d5
        movea.l %a4@(20),%a6
        movea.l %a4@(24),%a2
        movea.l %a4@(28),%a1
        movea.l %a4@(32),%a3
        move.l  %a4@(36),%d3
        moveq   #11,%d0
        add.l   %d0,%d3
        move.l  %a4@(40),%d2
        movea.l %a4@(48),%a5
        move.l  %a4@(56),%d6
        tst.l   %a4@(60)
        beq     40f
        tst.l   %a4@(44)
        bne     20f
        AGLOOP  1,0
        bra     30f
20:     AGLOOP  1,1
        bra     30f
40:     tst.l   %a4@(44)
        bne     50f
        AGLOOP  0,0
        bra     30f
50:     AGLOOP  0,1
30:     move.l  %d2,%a4@(40)
        move.l  %a5,%a4@(48)
        move.l  %d6,%a4@(56)
        move.l  %a4@(68),%d0
        move.l  %d0,%macsr
        movem.l %sp@,%d2-%d7/%a2-%a6
        lea     %sp@(44),%sp
        rts

| LOOP's way back (0.26): void lp_run(int *lw, int *in, int *out, int *st, int a, int g0, int gstep). lw is the
| delay's wet from the last block (still in the firmware's buffer when this runs: no copy). st = { hpL, hpR, lpL, lpR }.
| Per pair g0 += gstep (skipped when gstep is 0), then per channel:
|   x = lw >> 10; hp += (x - hp) >> 6; x -= hp; lp += ((x - lp) * a) >> 8; out = in + lp * (g0 >> 5), saturated
| a = 256 (the low pass open, most of the time): lp = x exactly. The gain and the sum run on the EMAC (integer,
| saturating): the same numbers as 0.25 except a clipped negative sample, 0x80000000 there instead of 0x80000001.
| Registers: d0 d1 temp, d2 d3 hp, d4 d5 lp, d6 a, d7 g0, a0 lw, a1 in, a2 out, a3 g0>>5, a4 end, a5 gstep
        .macro  LPCH hp,lp,filt
        move.l  %a0@+,%d0
        asr.l   #8,%d0
        asr.l   #2,%d0
        move.l  %d0,%d1
        sub.l   \hp,%d1
        asr.l   #6,%d1
        add.l   %d1,\hp
        sub.l   \hp,%d0
        .if \filt
        sub.l   \lp,%d0
        muls.l  %d6,%d0
        asr.l   #8,%d0
        add.l   %d0,\lp
        .else
        move.l  %d0,\lp
        .endif
        move.l  %a1@+,%d1
        move.l  %d1,%acc0
        mac.l   \lp,%a3,%acc0
        movclr.l %acc0,%d1
        move.l  %d1,%a2@+
        .endm
        .macro  LPLOOP filt,ramp
1001:
        .if \ramp
        add.l   %a5,%d7
        move.l  %d7,%d0
        asr.l   #5,%d0
        movea.l %d0,%a3
        .endif
        LPCH    %d2,%d4,\filt
        LPCH    %d3,%d5,\filt
        cmpa.l  %a4,%a0
        blt     1001b
        .endm
        .text
        .globl  lp_run
lp_run:
        lea     %sp@(-48),%sp
        movem.l %d2-%d7/%a2-%a5,%sp@(4)
        move.l  %macsr,%d0
        move.l  %d0,%sp@(44)
        move.l  #0x80,%macsr
        movea.l %sp@(52),%a0
        movea.l %sp@(56),%a1
        movea.l %sp@(60),%a2
        movea.l %sp@(64),%a3
        move.l  %sp@(68),%d6
        move.l  %sp@(72),%d7
        movea.l %sp@(76),%a5
        move.l  %a3@,%d2
        move.l  %a3@(4),%d3
        move.l  %a3@(8),%d4
        move.l  %a3@(12),%d5
        lea     %a0@(256),%a4
        move.l  %d7,%d0
        asr.l   #5,%d0
        movea.l %d0,%a3
        cmpi.l  #256,%d6
        beq     20f
        move.l  %a5,%d0
        beq     15f
        LPLOOP  1,1
        bra     30f
15:     LPLOOP  1,0
        bra     30f
20:     move.l  %a5,%d0
        beq     25f
        LPLOOP  0,1
        bra     30f
25:     LPLOOP  0,0
30:     movea.l %sp@(64),%a3
        move.l  %d2,%a3@
        move.l  %d3,%a3@(4)
        move.l  %d4,%a3@(8)
        move.l  %d5,%a3@(12)
        move.l  %sp@(44),%d0
        move.l  %d0,%macsr
        movem.l %sp@(4),%d2-%d7/%a2-%a5
        lea     %sp@(48),%sp
        rts
