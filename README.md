# DELAY+ 0.31 for Digitakt MK1 (OS 1.54)

By JohanStache + Claude. GPL-2.0-or-later.

DELAY+ is the Digitakt's own delay with a second page of settings. It runs the stock delay code, with the stock line and its DMA. DELAY+ changes only what that code is given: the line's length, the input, and the feedback, filter and VOL values for one block at a time. It also works on the block going back into the line (RESO, AGE, LOFI).

With every page-2 setting at its default, the delay is the stock one, sample for sample.

DELAY+ runs alongside VERB+ (0.11 or newer for the FX track on track 16). Each mod has its own second page, and they keep their settings in different bits.

## Screenshots

| | |
|---|---|
| ![Delay page 1](docs/page1.png) | ![Delay page 1, TIME on the grid](docs/page1_grid.png) |
| The stock delay page (FUNC+FLTR) | FUNC+TIME: TIME on the note grid |
| ![Delay page 2](docs/page2.png) | ![Delay page 2, FREEZE on](docs/page2_freeze.png) |
| Page 2: RIGHT or FUNC+FLTR again | YES: FREEZE |
| ![Track 15 FLTR](docs/track15_fltr.png) | ![Track 15 AMP](docs/track15_amp.png) |
| Track 15, FLTR: the performance page, with RESO's peak and the HPF/LPF box | Track 15, AMP: the rest |
| ![Track 15 LFO](docs/track15_lfo.png) | ![Track 15 TRIG 2/2](docs/track15_trig2_throw.png) |
| Track 15, LFO: DEST picks the delay's parameter | TRIG 2/2 (MUTE+): ring-out and INPUT THROW |

## Flashing

Send one of these the usual way:

| File | What's in it | The unit shows |
|---|---|---|
| `build/Digitakt_OS1.54_delayplus0.31_muteplus0.5_seqevents0.1_digihealth1.2.syx` | core 4.4, seq-events 0.1, DELAY+ 0.31, MUTE+ 0.5, digihealth 1.2 | **DPLY** |
| `build/Digitakt_OS1.54_verbplus0.30_delayplus0.31_muteplus0.5_digihealth1.2.syx` | the same plus VERB+ 0.30 | **VDQ4** |

The mod itself is `elemods/delayplus-dt-0.31.elemod`. VERB+ lives in [verbplus-dt](https://github.com/JohanStache/verbplus-dt). MUTE+ ([muteplus-dt](https://github.com/JohanStache/muteplus-dt), its elemod is also in `elemods/`) is optional: it sets how track 15 rings out when muted. It needs core 4.3 or newer and seq-events (PUMP follows the sequencer through it).

### Changes

- **0.31:** the presets move from FUNC+H to a knob of their own, D on page 2 (TYPE). The name shows while you browse and the preset loads when the knob rests, as on VERB+; before, every step loaded at once. FUNC+D is STOCK. FREEZE leaves that knob: it stays on YES (page 2 and track 15's pages) and on track 15's AMP D. H is LOOP only. STOCK now matches a new project's delay page (X off, WID 64) and switches RESO and LOOP off.
- **0.30:** RESO no longer runs away. Its +9 dB a repeat was more than FDBK took off from about FDBK 23 up, so the echoes at its pitch grew to the ceiling (about −14 dBFS) and stayed there. The boost now follows FDBK and LOOP together: full below about FDBK 19, then turned down so the band loses at least 1.4 dB a repeat, or as much as the delay itself where FDBK is above 54. At FDBK 64 and up (or LOOP past its tick) it can still build, as the delay does without RESO. The rest of the echoes come back a little quieter with RESO on (up to 4.5 dB a repeat).
- **0.29:** fix: a new project starts at the stock delay again. Before, the new project's empty dials on track 15 were taken for knob turns and written into the settings, which left LPF at 0 (silence) and scrambled page 2. The same could happen when loading a project made without the mod. A project already saved that way stays as it was saved: set the knobs back, or make a new one.
- **0.28:** LOFI's range is 24 kHz down to 4 kHz (was 800 Hz), in 15 finer steps: 24, 20, 18, 16, 14, 12, 11, 10, 9, 8, 7, 6, 5.3, 4.8, 4 kHz. Below 4 kHz the aliasing fed back hard enough to lift the repeats' level (this note first gave figures for FDBK 127; they were taken at FDBK 32). Measured again at FDBK 57: hits and short sounds stay within about 1 dB of LOFI OFF at 4 kHz; a long held note can build up more at some pitches. DUST and DRIFT keep their rates (4.8 and 8 kHz). Kits saved with LOFI on land on a higher rate than before: the knob's positions now spread over the new range.
- **0.27:** a CPU guard, for the freeze where the screen and keys stop while the delay plays on. That happens when the audio render takes all the CPU and the UI task never gets its turn; the UI's 30 Hz tick then stops reaching DELAY+. With no tick for 250 ms, AGE and RESO step aside (about 4,700 cycles a block between them) and come back after a second of normal ticks. In the emulator, holding the tick off: 6,100 → 1,850 cycles a block within 0.4 s, back to 6,040 a second after the ticks return. While the UI ticks normally the guard does nothing. It can also step in for a moment if the UI is busy for longer than 250 ms (a long save or load, say): AGE and RESO drop out for about a second then. Also: one peak of the delay's output a block, shared by RESO, AGE, LIM and LOOP (four scans before), LIM's square root from a table (the same numbers), and the lock loop skipped when no lock plays (stopped, it used to clear 16 slots every block). RESO PUMP LOFI AGE LIM LOOP all on: ~7,490 → ~7,060 cycles a block; stopped with nothing on, DELAY+ and VERB+ together went from ~250 a block to almost nothing. LOOP's output is still the same as 0.26 sample for sample, and the defaults are still the stock delay; RESO, AGE and LIM now see a peak taken over every other frame instead of every 4th, a hair higher at most.
- **0.26:** LOOP and AGE lighter again. LOOP: no copy of the wet each block (it reads the firmware's buffer, which still holds it), and the gain and the sum run on the EMAC, with no gain ramp when the level isn't moving: ~2,590 → ~2,000 cycles a block, the same output as 0.25 sample for sample. AGE: the warm curve runs on the EMAC (the same curve; it differs from 0.25's by rounding, at most −90 dB of full scale), one random number feeds two frames of hiss, and the hiss is left out when it would be under about −90 dBFS: ~3,040 → ~2,550. Everything on (RESO PUMP LOFI AGE LIM LOOP): ~8,640 → ~7,490 (0.23 with DIFF: ~11,960).
- **0.25:** FREEZE gets a knob where DIFF was: D on page 2 (FRZ) and D on track 15's AMP page (FREEZE). Turn up for on, down for off; it is the same switch as YES, so the box, the FREEZE tag and YES always agree. On the AMP page it locks per step and records in live rec (a lock ON or OFF), so a pattern can freeze and unfreeze the delay by itself. LFO DEST has FREEZE in DIFF's old place: the LFO swings it around the knob or the lock, on above the middle. Locks recorded on AMP D with 0.23's DIFF now play as FREEZE (on from 64 up).
- **0.24:** lighter on the CPU, for the freeze some units showed with a lot running. With RESO, PUMP, LOFI, AGE, LIM and LOOP all on, the mod's own code went from ~12,000 to ~8,700 cycles a block (emulator, a loud tone, FDBK 127; 0.23 with DIFF on as well). DIFF is gone: page 2's D and track 15's AMP D are empty, LFO DEST skips it, and the presets that used it now leave it out; old kits load as before, their DIFF ignored. LOOP's way back runs in assembly (~3,760 → ~2,590), with the same output as 0.23 sample for sample. RESO's level hold and its peak ride inside the filter's own loop (~2,850 → ~2,200); the hold now reacts one block later (0.7 ms). AGE's hiss lives in the echoes: its level follows the delay's output (full with repeats at −12 dBFS or louder, down to 1/8 in the gaps), darkened by a ~2 kHz low pass, one hiss for both channels; the dropouts and the curve share one pass, and samples under −66 dBFS skip the curve (it leaves them as they are anyway). AGE costs about the same as before (~3,040, was ~2,780) for the extra.
- **0.23:** LFO: The LFO page of track 15 (its LFO page) moves the delay's own parameters. SPD, MULT, FADE, WAVE, PHAS, MODE and DEPTH work as on the stock LFO: a cycle takes 2048 / (SPD x MULT) steps at the tempo (the dotted MULTs at 120 BPM); WAVE TRI SINE SQR SAW EXP RMP RND; MODE FREE, TRIG (restarts at PHAS on each of the track's trigs), HOLD, ONE (one cycle) and HALF; FADE negative fades in, positive fades out after a trig. DEST lists the delay's parameters (TIME RESO LOFI AGE HPF LPF LIMIT LOOP FDBK PUMP RATE FREEZE WIDTH REV VOL; FREEZE was DIFF until 0.23) and takes them without a confirm. DEPTH 63 swings the parameter half its range each way around its knob or its lock. Every LFO knob locks and live-records as usual. DEST is kept in the low byte of the firmware's own DEST value, which the firmware reads as none, so the stock MIDI LFO stays idle.
- **0.22:** THROW: with MUTE+ 0.4's INPUT set to THROW (TRIG 2/2 of track 15), the delay's input opens only on track 15's trigs, for each trig's LEN (its own, or the track's; INF stays open), with ~5 ms fades. Trig conditions and probability decide as usual; the mute still closes it; MUTE+'s ring-out type decides the tail each time it closes.
- **0.21:** RESO's box on track 15's FLTR page draws a resonant peak under the value, moving from left (200 Hz) to right (4 kHz) with RESO; OFF is a flat line.
- **0.20:** track 15's MIDI pages get a performance layout: FLTR is TIME RESO LOFI AGE / HPF+LPF (one filter box, drawn like the stock delay page's) LIMIT LOOP, AMP is FDBK PUMP RATE DIFF / X WIDTH REV VOL. Automation recorded with 0.7–0.19 plays on different settings now; record it again.
- **0.19:** LIM can't be turned off by accident: a turn stops at its lowest level (−24 dB), and FUNC+turn switches it off and back on at the level it had. Turning it while off switches it on. YES on track 15's MIDI pages (FLTR and AMP) switches FREEZE, with a FREEZE tag in the title bar.
- **0.18:** track 15's FLTR page (CC Value) looks like its AMP page: a box per knob with the value, a bar and the name, instead of the dials. Its knobs turn the delay's own values directly, a step a detent and faster on a fast turn; X switches with one detent (up on, down off); TIME follows the note grid when it is on, and FUNC+TIME switches the grid as on the delay page.
- **0.17:** track 15's AMP page (CC Select) turns like page 2: each knob steps its setting directly (a step every few detents, faster on a fast turn) instead of through the firmware's slow CC-number knob. FUNC+turn puts a setting back to stock there too; H is always LOOP.
- **0.16:** RESO rings at LOOP's −14 dBFS ceiling (−12 to −14 dBFS in the emulator). AGE's curve and hiss run in assembly: the same output sample for sample, about 1 % less CPU (the arithmetic itself is the cost, not the C).
- **0.15:** RESO runs on the EMAC (about 44 % less CPU with it on) and holds its ringing near LOOP's −14 dBFS ceiling (−11 to −13 dBFS in the emulator, was −7 to −8.5). The CC Select page keeps the names shown while you turn.
- **0.14:** track 15's two pages are laid out like the delay's pages: CC Value = page 1, CC Select = page 2. Automation recorded with 0.7–0.13 plays on different settings now; record it again.
- **0.13:** a second automation page: track 15's AMP page (CC Select) automates RESO, LOOP, DIFF, X, WIDTH, LPF, REV and VOL.
- **0.12:** MUTE+'s mute types for track 15: RING, SHORT, LAST and KILL (see "Muting"). AGE's hiss mutes with track 15.
- **0.11:** TIME always moves as a tape motor (TAPE); GLID is gone. Knob A is RESO, a resonant band in the loop. Knob H is LOOP, the delay's output sent back into its own input; the presets moved to FUNC+H. NO leaves the delay page.
- **0.10:** track 15's CC VAL knobs are always switched on (no FUNC+knob needed).
- **0.9:** track 15's CC Value dials follow the delay's settings, and turning them sets the delay.
- **0.8:** muting track 15 cuts the delay's input; the echoes ring out.
- **0.7:** the FX track. Track 15 records and plays back the delay's knobs, and its CC Value page shows their names (see below).
- **0.6:** LIM has a soft knee, makes room for new input, and recovers slowly. A held loop now sits steady at its ceiling instead of wobbling about it.
- **0.5:** page 2 redraws only when something on it changes. It used to redraw the whole screen every frame, which read 22 % CPU in digihealth with page 2 open; it now reads the same as the stock pages (9–10 % in the emulator). DIFF's inner loop runs in assembly on the EMAC (the chip's multiply-accumulate unit): the same sound, about a third cheaper.
- **0.4:** knob F is AGE: hiss, drift, a warm curve, loss and dropouts in the loop, on one knob. The presets set it too.
- **0.3.1:** LIM's range is now −30 to −10 dBFS (it was −24 to −3). Near the top, a held loop went through the stock's hard clipping on every trip and turned harsh and digital.
- **0.3:** WOW and its RATE are gone for now. DUCK is replaced by PUMP, with its own RATE, synced like VERB+'s. Knob F is empty.
- **0.2:** knob G is LIM, a ceiling for the feedback that also darkens the loop as it builds.
- **0.1.1:** the grid moved to page 1 only (FUNC+turn TIME).

The settings layout changed in 0.3, so page-2 settings saved with 0.1 or 0.2 will read differently.

## How the stock delay works (OS 1.54, traced for this mod)

- It is one stereo line of 524,288 frames (10.9 s) in SDRAM, written and read by DMA.
- Each audio block (32 frames), it reads two heads: last block's length and this block's. It crossfades between them, so a change of length bends the pitch instead of clicking.
- The read goes through a soft clipper, then the HPF and LPF, and back in through FDBK (crossed over when X is on). WIDTH pans the input.
- **The filters and the clipper are already inside the feedback loop** in stock, so each repeat is filtered again.
- TIME sets the length to (TIME+1)/32 of a beat. It glides there with a one-pole (about 0.17 s), and stock caps it at 8 s.
- **FDBK 64 is unity:** each repeat changes by 20·log10(FDBK/64) dB. FDBK 32 is −6 dB a repeat. FDBK 127 is +6 dB, the stock's runaway into its clipper. Measured in digiemu.
- The firmware rewrites its working copy of the delay's settings from its own smoother every block. That is why DELAY+ can lower FDBK, LPF or VOL for one block without the knobs ever changing.

## Page 1: the stock delay page (FUNC+FLTR), plus a note grid

- **FUNC+turn TIME** switches between the stock TIME and the grid. It switches once per FUNC press; release FUNC to switch again.
- On the grid, TIME steps through 1/64, 1/32T, 1/32, 1/16T, 1/32D, 1/16, 1/8T, 1/16D, 1/8, 1/4T, 1/8D, 1/4, 1/2T, 1/4D and 1/2, two detents a step. The dial shows the note value, with a bar above it.
- The stock TIME already covers straight and dotted values. The grid adds the triplets, and clean steps.
- Switching the grid back on returns to the note value you last used. Switching it off gives back the stock TIME exactly as it was. The presets set the grid too.

## Page 2: RIGHT, or FUNC+FLTR again (LEFT or FUNC+FLTR go back to page 1; NO leaves the delay page)

| Knob | Setting | Range | Default |
|---|---|---|---|
| A | RESO | a resonant band in the loop: OFF, 200 Hz to 4 kHz. Each repeat gets a boost at that frequency (+9 dB at low FDBK, less as FDBK goes up), so the echoes narrow to its pitch and ring on at it. See below. | OFF |
| B | PUMP | how far the delay's level dips on each beat. It comes back up over the beat, like sidechain compression. 100 % is silent on the beat. | OFF |
| C | RATE | the beat PUMP follows: 1/16, 1/8T, 1/8, 1/4T, 1/4, 1/2, 1BAR (3 detents per step) | 1/4 |
| D | TYPE | presets that set B, C, E, F, the grid, and page 1's TIME, X, WID, FDBK, HPF and LPF in one turn (3 detents per step). The name shows while you browse; the preset loads about 0.4 s after the knob rests. FUNC+turn = STOCK. USER when page 2 matches none. | STOCK |
| E | LOFI | the loop's sample rate: OFF, 24 kHz down to 4 kHz (800 Hz until 0.27). No filter, so it aliases on purpose, and each repeat comes back grittier. | OFF |
| F | AGE | an older, analog echo, on one knob: hiss, drift, a warm curve, loss and dropouts all rise together. See below. | OFF |
| G | LIM | a ceiling for the feedback: OFF, or −30 to −10 dBFS (the wet's peak). See below. | OFF |
| H | LOOP | the delay's own output sent back into its input, like a mixer send turned back on itself. Full level at the tick (75 %); past it the loop builds, darkens and holds. See below. | OFF |
| YES | FREEZE | shuts out the input and holds the loop at its level | off |

- **FUNC+turn** resets a knob to its default.
- **Fast turns** move 2x on the 16-step knobs. A and C (short lists) take three detents a step; the 16-step knobs take two.
- **TIME moves as a tape motor, always:** when TIME changes (the knob, a lock, the tempo), the length bends to the new one along a smooth S-curve, about a second for a big move. It follows the TIME knob itself, not the firmware's smoothed copy. Once there, the stock delay runs on its own again, so a TIME that stays put is the stock delay, sample for sample.

### LOOP

LOOP sends the delay's output back into its input, beside FDBK's own loop. On the way back it passes a low cut (~120 Hz), a level hold at a ceiling (LIM's, or −14 dBFS), and a low pass that closes from open to about 1 kHz as the level nears the ceiling.

| LOOP | What it does (emulator, FDBK 0, a tone burst) |
|---|---|
| OFF | nothing: the stock delay |
| up to the tick (75 %) | more and longer repeats; at the tick each trip comes back at full level (about −1 dB a half second, very long) |
| past the tick | the loop gains up to +3 dB a trip: it builds, darkens and holds at the ceiling (−13 to −12 dBFS in the emulator); pulled back under the tick, it dies away |

### RESO

RESO is a state-variable filter (Q 4) on the block going into the line, its band added back on top: a bell of up to +9 dB, not a band-pass, so the echoes stay full. Each repeat goes through it once more. Since 0.30 the bell is turned down as FDBK and LOOP go up, so the ring dies away unless the delay itself would build: FDBK at 64 or more, or LOOP past its tick, makes it whistle for the dub siren. When it rings past the ceiling (LIM's, or −14 dBFS), the boost backs off and the band's level is held at that ceiling, so it sits with LOOP in the mix (−12 to −14 dBFS in the emulator). Since 0.15 the filter runs on the EMAC; since 0.24 the hold runs inside it too, a block behind (0.7 ms). FUNC+turn sets it to OFF.

### PUMP

PUMP scales the delay's VOL by a sidechain-like curve: down on each beat of RATE, back up over the beat. The firmware applies VOL itself, so the only cost is the curve.

- It is locked to the sequencer: track 1's steps place it in the bar (1/16 per step), so it lands on the beat while playing. When stopped, it keeps running at the tempo.
- The VOL knob still sets the level, and PUMP dips below it.
- PUMP only moves the delay's output level. The echoes in the loop keep going underneath, and the delay's send to the reverb (REV) isn't pumped.

### AGE

AGE turns several small things up together, from clean at 0 to a worn tape echo at 100 %:

- **Warm curve.** Each repeat passes a soft curve, x − k·x|x|, with less on the negative side than the positive. Because it's lopsided, it adds even harmonics as well as odd ones, the way tape and transistors do; the stock clipper only adds odd ones. Pushed hard, the curve flattens into a soft clipper. It compounds: each repeat is a little thicker than the last.
- **Loss.** The stock LPF in the loop comes down by up to 30 (2 per step), so each repeat is a little darker. The HPF is kept at 6 or more, which clears the DC the lopsided curve makes. Both are the stock filters, moved for one block at a time, so they cost nothing per sample.
- **Hiss.** Quiet, dark noise (low passed at ~2 kHz) is added to what goes back into the line, so it builds with the repeats like tape hiss, a little more each generation. Since 0.24 it lives in the echoes: its level follows the delay's output, full while repeats play at −12 dBFS or louder and down to 1/8 (−18 dB) in the gaps, so it rises and fades with the tail instead of sitting on top. In the emulator the gaps sit about 13 dB under 0.23's steady hiss bed.
- **Drift.** The delay time wanders slowly and at random, never repeating, like a tired motor or a BBD's clock: a new aim every ~0.75 s, glided to. It reaches up to ±72 samples, a few cents at that speed.
- **Dropouts**, from 40 % up. Now and then the repeat going into the line sags by up to 6 dB for 10–30 ms, with soft edges: every ~6 s at 40 %, every ~2 s at 100 %.

AGE leaves FREEZE alone: a frozen loop isn't aged further.

### LIM: FDBK past 64 without the runaway

In stock, every FDBK step above 64 adds gain on each repeat (127 is +6 dB). The loop then climbs until the clipper stops it, near full scale. LIM puts a ceiling on that. FDBK past 64 still swells and self-oscillates, but it eases up to the ceiling and hangs there.

- **A soft knee, block by block.** LIM follows the wet's level as it is now (its peak, with a ~10 ms release). It sets each block's FDBK to at most 64 × √(ceiling/level), and never more than the knob. Each part of the loop therefore closes half the distance (in dB) to the ceiling on every trip: it eases in and doesn't overshoot. From 12 dB under the ceiling down, the knob is never held back.
- **Room for new input.** LIM also watches the delay's input (instant up, ~170 ms down). New material's echo comes back about 12 dB louder than it went in (the stock read path's gain, measured), so the old loop's ceiling is lowered by that much while you play, by 6 dB at most. The old loop gives way to the new one instead of stacking under it.
- **A slow recovery.** The cap on FDBK comes down at once but goes back up over about three trips, so a loop that has been pulled back doesn't surge when the pressure goes. After a loud hit, the loop dips and swells back up to the ceiling.
- **Darker as it builds.** From 6 dB under the ceiling up to the ceiling (measured over the last trip), the LPF comes down by up to 40, never below 16. The runaway loses its bite as it nears the top, like a tape echo.
- All of this only changes the firmware's working copy for one block at a time. The FDBK and LPF knobs keep their values, and LIM OFF is the stock delay.
- LIM limits the feedback, not the input. Something loud you send in still comes back once at its own level; it's the repeats after that LIM brings down.
- The presets don't touch LIM, so it stays as a safety while you browse them.
- **Why the ceiling stops at −10 dBFS.** One pass through the stock read path (its soft clipper and the gain after it) puts out −32 dB of harmonics at a wet level of −7 dBFS and −25 dB at −2.5 dBFS. From about −1 dBFS up it clips hard at 0 dBFS. A held loop goes through that on every trip, so a ceiling near the top piles the clipping up into a harsh, digital crunch.
- A loop held at −10 dBFS still has overtones: its strongest is 14 dB under the tone, against 5 dB for the stock runaway at −2.5 dBFS. That is the loop self-oscillating through a clipper, the dub-siren sound. A lower ceiling is cleaner.

### FREEZE

FREEZE shuts out the input and opens the filters (HPF 0, LPF 127). It sets FDBK to unity (64).

The stock's soft clipper still takes a little off loud repeats (about −0.2 dB a repeat at −22 dBFS), so a plain unity loop would fade. FREEZE therefore measures the wet's mean level over the first trip round the loop. From then on it trims FDBK by up to ±0.34 dB a repeat to keep the loop at that level.

In digiemu, a noise loop at 1/8 held within about ±0.3 dB over 6 s. Turning FREEZE off gives the stock FDBK and filters back at once.

## The FX track: track 15 automates the delay

Track 15 is the delay's automation track. There is nothing to set up: it is linked when the firmware boots, and VERB+ does the same for the reverb on track 16.

**Recording:** press REC+PLAY (live rec), open the delay pages and turn the knobs. Each move records a lock on track 15's current step, just as the firmware records locks on any other track. Recording stops with REC as usual.

| Track 15 knob | CC Value page (FLTR): performance | CC Select page (AMP) |
|---|---|---|
| A | TIME | FDBK |
| B | RESO | PUMP |
| C | LOFI | RATE |
| D | AGE | FREEZE (up on, down off; locks and live rec; DIFF until 0.23) |
| E | HPF (one filter box with F) | X (ping-pong) |
| F | LPF | WIDTH |
| G | LIMIT | REV (the send to the reverb) |
| H | LOOP | VOL |

Since 0.20 the MIDI pages have their own layout for playing: FLTR holds what you reach for live, AMP the rest. Both are drawn as boxes with the value and a bar, and the names below. HPF and LPF share one box drawn like the stock delay page's filter: the HPF corner moves in from the left, the LPF corner sits past it, and the slopes and dotted lines follow as you turn. RESO's box shows a resonant peak at its pitch (since 0.21). Every knob turns the delay directly (a step a detent, faster on a fast turn), RESO in Hz, RATE as a note value, LIMIT in dB and so on. X switches with one detent (up on, down off); TIME follows the note grid when it is on, and FUNC+TIME switches the grid. YES on either page switches FREEZE. TYPE (the presets) is left out.

These knobs are the firmware's own CC VAL and CC SELECT parameters, so they lock, record in live rec and copy with the track like any other. Because CC SELECT drives the delay here, track 15 can no longer choose which CC numbers it sends.

While you turn a knob, the firmware shows its value under it for a moment, then the name comes back.

**Playback:** a lock holds from its step until track 15's next trig. A trig without that lock gives the knob back. So does stopping the sequencer, after about 2 s. The track is an ordinary MIDI track, so its length and scale (FUNC+PAGE), copy, paste, clear and per-step editing all work the stock way. You can also draw locks by hand: hold a step and turn the knob.

**The dials follow the delay:** track 15's knobs on the CC Value page always sit where the delay's settings are, so you can see them from there. It works both ways: turning a knob on that page changes the delay too, and the delay page shows it. The dials show the knob settings, not locks that are playing. The CC Value numbers run 0–127, so a setting with a few steps (RATE, for example) lands on its nearest step. The knobs are always switched on, so there is no need to press FUNC+knob to activate them.

**Muting:** mute track 15 (FUNC+trig) and nothing new goes into the delay: the input, LOOP's return and AGE's hiss all fade out over about 5 ms. How the rest goes is MUTE+'s type for track 15 (TRIG, then TRIG again, on track 15; MUTE+ also has FADE and CUT for tracks 1–8):

| Type | When track 15 is muted (emulator, FDBK 58, a tone) |
|---|---|
| RING | the echoes ring out by themselves (the default, and the only type without MUTE+) |
| SHORT | the echoes fade away over TIME (1/4, 1/2, 1 bar or 2 bars at the tempo): gone in 0.5 s at 1/4 and 120 BPM |
| LAST | nothing goes round any more: one more repeat, then silence |
| KILL | the delay's output goes silent within about 5 ms and the line is emptied |

Unmute and it all comes back over 8 blocks (~5 ms). The automation keeps playing while the track is muted.

Track 15's MIDI channel is off by default, so nothing is sent out. If you set a channel, the values go out as CCs too.

## Presets (page 2, knob D, TYPE)

A preset sets page 2 (except LIM) and also page 1's TIME, X, WID, FDBK, HPF and LPF. Page 1's dials move as if you had turned them, and the values are saved with the kit like any edit. REV and VOL are never touched, so the delay's level and its send to the reverb stay where they were.

Feedback is given in dB per repeat (FDBK 64 = 0 dB).

| Preset | Page 2 | Page 1 (TIME / X / WID / FDBK / HPF / LPF) |
|---|---|---|
| STOCK | all defaults, RESO and LOOP off | 23 (1/8D) / OFF / 64 / 32 (−6 dB) / 32 / 96 (a new project's delay page) |
| DUB | TAPE, AGE 40 %, grid 1/8D | 23 / ON / 127 / 51 (−2 dB) / 40 / 68 |
| SPACE | TAPE, AGE 60 %, grid 1/8 (a space echo) | 15 / OFF / 64 / 48 (−2.5 dB) / 30 / 60 |
| WASH | AGE 20 %, grid 1/4 | 31 / ON / 127 / 57 (−1 dB) / 30 / 80 |
| DUST | TAPE, LOFI 4.8 kHz, AGE 80 %, grid 1/8D | 23 / ON / 96 / 48 (−2.5 dB) / 40 / 64 |
| SLAP | JUMP, AGE 27 %, from TIME (3, about 1/32), one repeat | 3 / OFF / 64 / 0 / 20 / 100 |
| TRIPS | grid 1/8T, ping-pong | 15 / ON / 127 / 40 (−4 dB) / 32 / 90 |
| PUMPED | PUMP 67 % on the quarters, grid 1/8D | 23 / ON / 127 / 45 (−3 dB) / 32 / 90 |
| TIDE | TAPE, PUMP 87 % on the half notes, AGE 33 %, grid 1/4 | 31 / ON / 127 / 54 (−1.5 dB) / 32 / 72 |
| DRIFT | TAPE, LOFI 8 kHz, AGE 67 %, grid 1/4D | 47 / ON / 127 / 54 (−1.5 dB) / 40 / 72 |

- TIME always moves as TAPE now, so the presets' glide setting no longer applies (SLAP's JUMP slides too).
- The preset loads when the knob has rested for about 0.4 s, so browsing past others doesn't touch the sound.
- STOCK also switches RESO and LOOP off; the others leave them as they are. No preset touches LIM.
- D shows a preset's name while page 2 matches it (for STOCK, RESO and LOOP must be off too). Changing page-1 knobs doesn't switch it to USER.
- The preset values are first guesses from measurements, not by ear. They need tuning on the unit.

## Settings in the pattern

Settings are saved in the pattern, in bits 14 and 15 of the track-flag word (+0x382) of all 16 tracks: 27 of the 32 bits are used (AGE sits in bits 29–31 and 5; GLID's bits 0–1 are spare now). LOOP and RESO, 7 bits each, sit in the low bits of tracks 15 and 16's words: LOOP in bits 0–3 of 15 and 0–2 of 16, RESO in 4–6 of 15 and 3–6 of 16. MUTE+'s types sit in bits 8, 11, 12 and 13 of tracks 15 and 16.

- The firmware uses only bits 7, 9 and 10 of that word. VERB+ uses 8 and 11–13. None of your other mods touch 14 or 15.
- `dp_lpm` (at 0x400d56e8) keeps only the firmware's bits (7, 9 and 10) when a trig is played live, so the settings never become trig flags. This works with or without VERB+'s own live-play stub, which sits on a different instruction.
- Clearing a track (the firmware sets its flags back to 0x0680) resets the two DELAY+ bits that track holds.

## CPU

These figures are cycles per audio block, statically estimated in digiemu with the cftiming tables, the same way as for VERB+.

- The stock delay itself (its loop, its DMA set-up and its time code) is about 2,890.
- The render's period is 166,685, so 1,000 cycles is 0.6 % of the audio budget.

| Setting | Added | vs the stock delay | of the render's period |
|---|---|---|---|
| everything at default | ~220 | +8 % | 0.1 % |
| GRID or TAPE | ~370 | +13 % | 0.2 % |
| PUMP | ~490 | +17 % | 0.3 % |
| LIM (loop playing) | ~740 | +26 % | 0.4 % |
| FREEZE | ~600 | +21 % | 0.4 % |
| LOFI | ~740 | +26 % | 0.4 % |
| RESO | ~2,160 (0.14: ~3,930) | +75 % | 1.3 % |
| AGE (100 %, loop playing) | ~2,340 | +81 % | 1.4 % |
| everything on | ~5,000–5,200 (0.4: ~6,230) | +175 % | 3.1 % |

Page 2 itself costs nothing extra on the UI side since 0.5: digihealth's CPU reads the same with it open as on the stock pages.

AGE's cost is its curve and hiss, worked on every sample; its loss and DC trap move the stock filters instead and cost nothing. DIFF (until 0.23) was two all-passes on both channels at the full rate; since 0.5 they ran on the EMAC, the way the stock delay's own loop does. One all-pass would cost about half, but it sounded sparse in the tests: 8 taps 5 ms apart on the first repeat, a flam rather than a smear.

Use digihealth's CPU page on hardware for the real numbers.

### 0.24 against 0.23 (the mod's own code only, cycles a block, a loud 220 Hz tone, FDBK 127)

| Setting | 0.23 | 0.24 |
|---|---|---|
| nothing on | 55 | 29 |
| RESO | 2,852 | 2,204 |
| LOOP | 3,759 | 2,585 (0.26: 2,002; identical output) |
| AGE | 2,781 | 3,042 (0.26: 2,554; hiss in the echoes, low passed) |
| DIFF | 1,746 | gone |
| RESO PUMP LOFI AGE LIM LOOP | 10,319 | 8,692 (0.26: 7,487) |
| the same plus DIFF (0.23) | 11,963 | — |

## Limits

- LOOP, RESO and the mute types use bits of the flag words that the firmware leaves alone in every test so far. Check on the unit that they survive saving and reloading a pattern. Another mod that uses those bits would clash.
- The FX track uses tracks 15 and 16. Notes and CCs on them still work, but their CC VAL knobs drive the FX. It can't be combined with midi-loopback 1.6 on the same unit, which relabels the CC SELECT page.
- The line is 524,288 frames, so the longest delay is 516,096 samples (10.75 s); stock stops at 8 s. The grid's 1/2 at 30 BPM is 4 s.
- FREEZE's level hold follows the mean level. A loop with a lot of high end still loses a little brightness over time, through the clipper and the stock filters at their extremes.
- DELAY+ can't be combined with DUBTAKT, which replaces the stock delay.

## Emulator tests (digiemu, the build with core 4.4, seq-events 0.1 and digihealth 1.2)

| Test | Result |
|---|---|
| Defaults vs stock | a noise burst through both gives the **identical** wet output, sample for sample, over 2,250 blocks |
| Firmware check (`--check`, against stock 1.54; 0.1) | build passes; its one boot warning also happens on stock |
| GRID at 98 BPM | every note value lands exactly: 1/64 = 1,836, 1/8T = 9,795, 1/8 = 14,693, 1/8D = 22,040, 1/4 = 29,387, 1/2 = 58,775 samples |
| TAPE 1/8 → 1/4 | S-curve, peak 22 samples a block, settled after 1.3 s |
| JUMP 1/4 → 1/8 with a tone | the wet falls 0.40 → 0.19 → 0.10 → 0.00, moves, then 0.13 → 0.15 → 0.42: no hard edge |
| Back to stock from TAPE | the glide is handed back where it is, then lands on the stock length |
| PUMP 100 % at 1/4, 98 BPM | the output dips every ~612 ms (one beat); at 1/8 every ~300 ms; the delay's VOL swings 110 → 1 |
| FDBK calibration | open filters: FDBK 32 −6.0 dB, 48 −2.5, 60 −0.6, 64 0.0, 72 +1.0 dB a repeat |
| LIM with FDBK 78 (+1.8 dB a repeat), a tone burst at 1/16 (0.2) | ceiling −12 dB: the peak holds at −12 to −13 dBFS, FDBK settles near 68, LPF 96 → 61; ceiling −24 dB: −23 to −25 dBFS; OFF: runs away to −2.6 dBFS as stock |
| One echo of a 440 Hz tone, rising level (0.3.1) | wet −12.6 dBFS: −38 dB of harmonics; −7.2: −32 dB; −2.5: −25 dB; from about −1 dBFS up it pins at 0 dBFS |
| LIM 0.3.1, a loop filled with a tone, FDBK 78 | ceiling −10 dB: holds at about −10.5 dBFS, strongest overtone −14 dB; ceiling −19 dB: about −19 dBFS; OFF: −2.1 dBFS, strongest overtone −5 dB |
| LIM 0.6 against 0.5, FDBK 78, a tone filling a 1/16 loop, then −12 dBFS into the delay for 0.5 s | ceiling −19: 0.6 holds at −19.5 dBFS steady (0.5: −18.4 to −21); during the fill the loop gives way to −25 and eases back; after the loud input 0.6 dips to −31.6 and is back at the ceiling in ~1.6 s, never above it (0.5: −35). Ceiling −10: holds at about −11 dBFS; after the loud input dips to −20 and is back in ~1.2 s. The loud input's own first echo comes back at −2 dBFS in both versions |
| FREEZE at 1/8, the input still playing | input shut out; level held within ±0.3 dB over 6 s; off: back to the stock feedback |
| AGE on one echo of a 440 Hz tone (FDBK 32) | 2nd harmonic: none in stock, −46 dB at 40 %, −38 dB at 100 %, growing a little each repeat; no DC builds up |
| AGE 100 %, nothing playing | hiss about −69 dBFS on the wet; the time wanders 7,283–7,399 samples around 7,346 (1/16) |
| Live-play trig with all DELAY+ bits set | the trig's flags come out 0x10281: bits 14/15 cleared |
| UI | page 2 opens with RIGHT and FUNC+FLTR; every knob steps; YES toggles FREEZE; presets load page 2 and the kit's page 1 (the dials move) once D rests; FUNC+D gives STOCK back; FUNC+turn TIME toggles the grid and the TIME dial shows the note |
| Page 2 open (0.5, with VERB+ 0.9.1) | digihealth CPU: main page 10 %, DELAY+ page 2 9 %, playing 10 %, VERB+ page 2 playing 9 % (0.4: 22 % with DELAY+ page 2 open); knob turns update the page; the page stays whole while the sequencer plays |
| With VERB+ 0.7.3 (0.1) | both page 2s work; editing DELAY+ leaves VERB+'s bits and the firmware's bits unchanged |

Not yet tested on hardware.
