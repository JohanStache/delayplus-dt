/* DELAY+: the Digitakt mk1's own delay, opened up. GPL-2.0-or-later. JohanStache + Claude.

   The stock delay (OS 1.54, 0x40073654) is one stereo line of 524,288 frames in SDRAM, written and read by DMA.
   Each audio block (32 frames) it reads two heads, the last block's length and this one's, and crossfades
   between them, so a change of length bends the pitch instead of clicking. The read passes a soft clipper, the
   HPF and LPF, and goes back in with FDBK (crossed over with X); WIDTH pans the input. The filters and the
   clipper are already inside the loop. The length is TIME as (TIME+1)/32 of a beat, gliding (one-pole, ~0.17 s).

   DELAY+ changes what that code is given, not how it runs: the same code, the same DMA.
   Page 1 is the stock delay page (FUNC+FLTR). FUNC+turn TIME switches TIME to a note grid with triplets
   (1/64 .. 1/2, dotted and triplets); the presets set it too.
   Page 2 (RIGHT, or FUNC+FLTR again; LEFT or FUNC+FLTR go back, NO leaves the delay for the track page you came from):
     A GLIDE  how a new length is reached: STOK (stock), TAPE (a motor's slow, smooth bend), JUMP (no bend:
              the wet dips for ~3 ms and comes back at the new length)
     B PUMP   the wet's level dips on each beat of RATE and comes back over it, like sidechain compression
     C RATE   the beat PUMP follows: 1/16 1/8T 1/8 1/4T 1/4 1/2 1BAR, locked to the sequencer (track 1's steps)
     D TYPE   presets for B..F and page 1's TIME X WID FDBK HPF LPF, loaded when the knob rests (0.31; FREEZE until
              0.30: it stays on YES and on track 15's AMP D); USER when page 2 matches none; FUNC+turn: STOCK
     E LOFI   the loop's sample rate, OFF, 24 kHz .. 4 kHz: each repeat comes back grittier
     F AGE    one knob for an older, analog echo: hiss in the loop, a slow random drift of the time, a warm
              asymmetric curve on each repeat (even harmonics, a soft clipper when pushed), a loss of top end per
              repeat, and now and then a dropout
     G LIM    a ceiling for the feedback: FDBK past 64 swells up to it and hangs there. A soft knee (each trip closes
              half the distance), room for new input (the old loop gives way), a slow recovery (~3 trips); from 6 dB
              under it the LPF closes, darker as it builds
     YES      FREEZE: the input is shut out, the loop holds what it has
   With everything at its default, the delay is exactly the stock one.

   Settings are kept in the pattern, in bits 14 and 15 of the track-flag words of tracks 1-16 (the firmware uses
   bits 7, 9 and 10; VERB+ keeps its settings in 8 and 11-13). dp_lpm keeps them out of live-played trigs. */
#include "font.h"
#include "dp_tab.h"
typedef unsigned char u8; typedef unsigned short u16;
#define FB    (*(u8**)0x40610a44)
#define PATP  (*(u8**)0x4199ec38)
#define TEMPO (*(volatile int*)0x4020df10)                 /* BPM x 120 */
#define KITP  (*(u8**)0x800019ac)                          /* the active kit; its FX block is at +0x530, the delay at +34 */
#define FX_APPLY ((void(*)(void*))0x40076c9e)               /* what the firmware calls after an FX edit */

/* the stock delay's working values (SRAM), as traced in OS 1.54 */
#define DL_SMOOTH (*(volatile int*)0x8000e660)     /* the glide's state: length x 32 */
#define DL_LINEIN (*(int**)0x8000e250)              /* the block going into the line: input (panned) + feedback */
#define DL_WET    ((int*)0x8000e670)                /* the wet output, 32 stereo frames */
#define DL_IN     ((int*)0x8000ea70)                /* the delay's input (the send bus) */
#define MAXLEN    516096                            /* the line is 524,288 frames */
#define MINLEN    96

/* ---------------- settings in the pattern ---------------- */
enum { S_GLIDE, S_PUMP, S_PRATE, S_DIFF, S_LOFI, S_GRID, S_AGE, S_LIM, S_N };
static const u8 SB[S_N]={2,4,3,4,4,4,4,4};                   /* bits per setting */
static const u8 SO[S_N]={0,16,2,8,12,20,29,25};            /* where each starts (FREEZE is bit 24; AGE is 29-31 then 5; 6-7 spare) */
static const u8 SD[S_N]={0,0,4,0,0,0,0,0};                   /* defaults: all stock (RATE 1/4) */
static const u8 SMAX[S_N]={0,15,6,15,15,15,15,15};   /* GLIDE is TAPE always now (0.11): its bits are spare */
static const char *SN[S_N]={"GLID","PUMP","RATE","DIFF","LOFI","GRID","AGE","LIM"};
static const signed char KS[8]={-4,S_PUMP,S_PRATE,-1,S_LOFI,S_AGE,S_LIM,-3};   /* page 2's knobs A..H (-1 TYPE, -2 empty, -3 LOOP, -4 RESO) */
#define B_FRZ 24
static volatile u16* flg(int t){ u8*p=PATP; return p? (volatile u16*)(p+911*t+0x382) : 0; }
static int bit(int k){ volatile u16*f=flg(k>>1); return f? (*f>>(14+(k&1)))&1 : 0; }
static void sbit(int k,int v){ volatile u16*f=flg(k>>1); if(!f) return; int b=14+(k&1); *f=(*f&~(1<<b))|((v&1)<<b); }
static int bpos(int i,int b){ int p=SO[i]+b; return p>31? p-27 : p; }   /* AGE's 4th bit wraps to bit 5 */
static int sget(int i){ int v=0; for(int b=0;b<SB[i];b++) v|=bit(bpos(i,b))<<b; v^=SD[i]; return v>SMAX[i]? SMAX[i] : v; }
static void sset(int i,int v){ if(v<0) v=0; if(v>SMAX[i]) v=SMAX[i]; v^=SD[i]; for(int b=0;b<SB[i];b++) sbit(bpos(i,b),(v>>b)&1); }

/* LOOP (0.11) is kept apart from the rest, 7 bits in the low bits of tracks 15 and 16's flag words (bits 0-3 of 15, 0-2
   of 16; the firmware uses 7, 9 and 10 only, and dp_lpm keeps 0-3 out of live-played trigs) */
static int lget(void){ volatile u16*a=flg(14), *b=flg(15); if(!a||!b) return 0; return (*a&15)|((*b&7)<<4); }
static void lset(int v){ volatile u16*a=flg(14), *b=flg(15); if(!a||!b) return; if(v<0) v=0; if(v>127) v=127;
  *a=(*a&~15)|(v&15); *b=(*b&~7)|((v>>4)&7); }
static int loopv;                                                 /* LOOP now, read with the settings */
/* RESO (0.11), 7 bits more: bits 4-6 of track 15, 3-6 of track 16 */
static int cget(void){ volatile u16*a=flg(14), *b=flg(15); if(!a||!b) return 0; return ((*a>>4)&7)|(((*b>>3)&15)<<3); }
static void cset(int v){ volatile u16*a=flg(14), *b=flg(15); if(!a||!b) return; if(v<0) v=0; if(v>127) v=127;
  *a=(*a&~0x70)|((v&7)<<4); *b=(*b&~0x78)|(((v>>3)&15)<<3); }
static int colv;

/* ---------------- the audio ---------------- */
static int S[S_N], frz, isdef;
static void mread(void);
static void reload(void){                                        /* the settings, read from the 16 flag words at once */
  u8*p=PATP; unsigned w=0; if(!p) return;
  for(int t=0;t<16;t++){ unsigned f=*(volatile u16*)(p+911*t+0x382); w|=((f>>14)&3)<<(t*2); }
  isdef=1;
  for(int i=0;i<S_N;i++){ int v= i==S_AGE? (int)((w>>29)|(((w>>5)&1)<<3)) : (int)((w>>SO[i])&((1u<<SB[i])-1));
    v^=SD[i]; if(v>SMAX[i]) v=SMAX[i]; S[i]=v; }
  frz=(w>>B_FRZ)&1; loopv=lget(); colv=cget(); mread();
  if(colv||loopv||S[S_GLIDE]||S[S_PUMP]||S[S_GRID]||S[S_LOFI]||S[S_AGE]||S[S_LIM]||frz) isdef=0; }

/* GRID: 1/64 1/32T 1/32 1/16T 1/32D 1/16 1/8T 1/16D 1/8 1/4T 1/8D 1/4 1/2T 1/4D 1/2, in 48ths of a beat */
static const u8 GRID48[16]={0,3,4,6,8,9,12,16,18,24,32,36,48,64,72,96};
static int stocklen(int v8){ int t=TEMPO; if(t<2400) t=2400;           /* the stock's own formula, from TIME (8.8) */
  return (int)((((unsigned)(v8+256)*48000u)>>10)*900u/(unsigned)t); }
static int gridlen(int g){ int t=TEMPO; if(t<2400) t=2400; return (int)(7200000u/(unsigned)t*GRID48[g] + (7200000u%(unsigned)t)*GRID48[g]/(unsigned)t); }

static int ours, cur, vel, jg=4096, jph, jlen, dcnt, daim, doff; static unsigned rs=12345;       /* cur: the length we're at, Q8 samples; vel: TAPE's speed */
/* PUMP, as in VERB+: the delay's VOL follows a sidechain-like curve locked to the sequencer: down on each beat of
   RATE, back up over it. The firmware applies VOL itself, so the only cost here is the curve. Track 1's step reads
   place it in the bar (seq-events); between them, and when stopped, it runs on from the tempo. */
static volatile int pstep=-1; static int pdg=4096;           /* pdg: the wet's gain last block (JUMP) */
static unsigned ppos; static int pg=4096;
static const unsigned PPER[7]={65536,87381,131072,174763,262144,524288,1048576};   /* the RATE, in 16ths (Q16) */
static const char *PRN[7]={"1/16","1/8T","1/8","1/4T","1/4","1/2","1BAR"};
/* ---------------- the FX track: track 15 automates the delay ----------------
   Track 15 (a MIDI track) holds the delay's automation as ordinary locks on its 8 CC VAL knobs, so the stock OS
   saves, copies and clears them like any lock, and the track has its own length, scale, conditions and LFO-free
   steps. Its slots are fixed: TIME FDBK HPF (page 1) and PUMP RATE LOFI AGE LIM (page 2). In live rec, turning one
   of those on the delay pages records a lock on track 15 through the firmware's own live-rec routine (it places
   the lock trig on track 15's current step). Playing, a lock holds from its step until track 15's next trig; a
   trig without that lock, or the sequencer stopping, hands the knob back. Traced in OS 1.54:
     0x40015ae8(seq, track, param, value)  live rec's "record a lock", a no-op unless recording; seq = *0x421fab90
     CC VAL 1-8 are params 148-155, lock slots 25-32; the locks are at pattern + 0x38F0 + track*6965 +
     (step*54 + slot)*2 (0xFFFF: none); a step's trig word (pattern + track*911 + step*2) has bit 0 for a trig */
#define ACTTRK (*(volatile unsigned*)0x4197c6b4)                  /* core's fw_active_track, 0-15 */
static int ccson, ccvon, vacc[9], lfoon, dacc;                                /* track 15's AMP / FLTR page is showing (ccs_draw, ccv_draw) */
#define FXT       14                                      /* track 15 */
#define SEQOBJ    (*(void**)0x421fab90)
#define REC_LOCK  ((void(*)(void*,int,int,int))0x40015ae8)
/* 16 slots: CC VAL 1-8 (the FLTR page, params 148-155, lock slots 25-32) and CC SELECT 1-8 (the AMP page, params
   156-163, lock slots 33-40). The performance layout (0.20): FLTR is TIME RESO LOFI AGE / HPF+LPF (one filter
   box) LIMIT LOOP, AMP is FDBK PUMP RATE FREEZE / X WIDTH REV VOL. Each drives a page-1 value (K_PAR: its offset in the
   delay's settings), a page-2 setting (K_SET), RESO or LOOP. */
enum { A_TIME, A_RESO, A_LOFI, A_AGE, A_HPF, A_LPF, A_LIM, A_LOOP, A_FDBK, A_PUMP, A_RATE, A_FRZ, A_X, A_WID, A_REV, A_VOL, A_N };
enum { K_PAR, K_SET, K_RESO, K_LOOP, K_FRZ };   /* K_FRZ (0.25): FREEZE, its dial resting at 64 */
static const u8 AK[A_N]={K_PAR,K_RESO,K_SET,K_SET,K_PAR,K_PAR,K_SET,K_LOOP, K_PAR,K_SET,K_SET,K_FRZ,K_PAR,K_PAR,K_PAR,K_PAR};
static const u8 AA[A_N]={0,0,S_LOFI,S_AGE,8,10,S_LIM,0, 6,S_PUMP,S_PRATE,0,2,4,12,14};
static const u8 P2A[8]={A_RESO,A_PUMP,A_RATE,A_FRZ,A_LOFI,A_AGE,A_LIM,A_LOOP};   /* the delay's page 2, knob by knob */
static volatile int aut[A_N]={-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1};   /* the slot's lock playing now (8.8, 0..127), or -1 */
static int apid(int k){ return k<8? 148+k : 156+(k-8); }   /* CC VAL 1-8, CC SELECT 1-8 */
static volatile int aidle, anyaut;   /* anyaut (0.27): some slot has a lock playing */                                 /* blocks since track 15's last step */
static int aenc(int v,int max){ return ((v*127+max/2)/max)<<8; }
static int adec(int v8,int max){ int v=((v8>>8)*max+63)/127; return v>max? max : v; }
static int lk(u8*p,int st,int k){ u8*a=p+0x38F0+FXT*6965+(st*54+25+k)*2; return (a[0]<<8)|a[1]; }
/* the LFO page (0.23): its DEST list, the delay's parameters (X, a switch, is left out) */
#define LFO_KIT 0x83c                                             /* track 15's LFO page in the kit */
#define LFO_ND  16
static const u8 LD[LFO_ND]={0,A_TIME,A_RESO,A_LOFI,A_AGE,A_HPF,A_LPF,A_LIM,A_LOOP,A_FDBK,A_PUMP,A_RATE,A_FRZ,A_WID,A_REV,A_VOL};   /* 12: DIFF until 0.23, FREEZE since 0.25 */
static const char *const LDN[LFO_ND]={"---","TIME","RESO","LOFI","AGE","HPF","LPF","LIMIT","LOOP","FDBK","PUMP","RATE","FREEZE","WIDTH","REV","VOL"};
static int lfoT=-1;                                               /* TIME moved by the LFO (8.8), for dp_time; -1 none */
#include "lfo.h"
void dp_gen(int track,int step,int first,unsigned*trig){ (void)trig;
  if(track==0&&first) pstep=step;
  if(track==FXT&&first){ u8*p=PATP; if(!p) return; aidle=0; step&=63;
    int trg=p[FXT*911+step*2+1]&1;
    int any=0; for(int k=0;k<A_N;k++){ int v=lk(p,step,k); if(v!=0xffff) aut[k]=v>0x7f00? 0x7f00 : v; else if(trg) aut[k]=-1; if(aut[k]>=0) any=1; }
    anyaut=any; lfo_lockrow(p,step,trg); } }
/* FREEZE's level hold. The stock's soft clipper takes a little off loud repeats (-0.2 dB at -22 dBFS), so a
   frozen loop at unity would still fade. The wet's mean level over the first trip round the loop after FREEZE is
   the reference; from then on lev follows it over about one trip, and FDBK is trimmed by up to +-0.34 dB a
   repeat to keep it there. */
static int lev, ref, fst, fcnt, fn, fadj, fint, curlen=22000; static unsigned facc;
static int wenv, wcur, wprev, wcnt;                                /* LIM: the wet's peak over the last trip round the loop */
static int ienv, bpk, lcap=0x7f00, limi; /* LIM: the input's peak, the wet's level now; the FDBK cap */ /* limi: the ceiling in use, LIM's or the automatic one */
static int zero[64];
#include "fxm.h"
#include "mtype.h"
/* a trig on the FX track fires: THROW opens the input for its LEN (0.22) */
void dp_fnotes(int track,int step,signed char*notes){ if(track!=FXT) return; lfo_trig=1; if(notes[0]>=0) thr_fire(step); }   /* and the LFO's trig (0.23) */

/* jsr from 0x40071faa, just before the stock delay runs. slot points at its settings (the firmware's smoothed
   working copy, 8.8: TIME +0, X +2, WIDTH +4, FDBK +6, HPF +8, LPF +10, REV +12, VOL +14). Returns its input. */
/* LOOP (0.11): the delay's own output sent back into its input, like a send fader on a mixer turned back on itself, a
   loop of its own beside FDBK. On the way back: a low cut (~120 Hz), a level-hold at the ceiling (LIM's, or -14 dBFS),
   and a low pass that comes down from open to ~1 kHz as the level nears it. So pushed past unity it builds, darkens and
   holds instead of clipping; pulled back, it dies away. 96 is unity (FDBK at 0), 127 is +3 dB a trip. */
#define LOOPUREF 16384
static const u16 LOOPG[128]={0,518,537,557,578,599,621,644,668,693,719,745,773,801,831,862,894,927,961,997,1034,1072,1112,1153,1196,1240,1286,1333,1383,1434,1487,1542,1599,1658,1720,1783,1849,1918,1989,2063,2139,2218,2300,2385,2474,2565,2660,2759,2861,2967,3077,3191,3309,3431,3558,3690,3827,3969,4115,4268,4426,4590,4760,4936,5119,5308,5505,5709,5920,6139,6366,6602,6847,7100,7363,7636,7918,8211,8515,8831,9158,9497,9848,10213,10591,10983,11390,11812,12249,12703,13173,13661,14166,14691,15235,15799,16384,16568,16753,16941,17131,17323,17517,17713,17911,18112,18315,18520,18728,18938,19150,19364,19581,19801,20022,20247,20474,20703,20935,21169,21407,21646,21889,22134,22382,22633,22887,23143};   /* LOOP's gain, Q15: 1 = -30 dB .. 96 = unity .. 127 = +3 dB */
static int rfb;                                                    /* the loop's gain this block, FDBK units (dp_pre) */
static int lst[4], lenv, lg;
static int wpk, wpkv;                                           /* the wet's peak, every other frame (0.27): from dp_post, for all four */                             /* last block's wet; filter states (hp L R, lp L R); level; gain now */
void lp_run(int*lw,int*in,int*out,int*st,int a,int g0,int gstep);   /* dp.s (0.24) */
static int lbuf[64];
static int *loopmix(int *in){
  int L=loopv; if(mtyp&&mmuted()) L=0;                            /* SHORT LAST KILL: LOOP goes too */
  if(frz||(!L&&!lg)){ if(lenv|lg|lst[0]|lst[2]){ lenv=lg=0; lst[0]=lst[1]=lst[2]=lst[3]=0; } return in; }
  int *lw=DL_WET;                                                 /* last block's wet, still in the buffer (0.26: no copy) */
  int C= S[S_LIM]? LIMC[S[S_LIM]] : LIMC[12];
  int pk=wpk;                                                     /* last block's, taken in dp_post (0.27) */
  if(!wpkv){ pk=0; for(int i=0;i<64;i+=4){ int x=lw[i]; if(x<0) x=-x; if(x>pk) pk=x; x=lw[i+1]; if(x<0) x=-x; if(x>pk) pk=x; } }
  if(pk>lenv) lenv=pk; else lenv-=lenv>>7;                       /* instant up, ~90 ms down */
  int g= L? LOOPG[L] : 0;                                        /* Q15; off: down to 0 over a block */
  if(lenv>C){ int gr=C/((lenv>>15)+1); if(gr<32768) g=(int)(((unsigned)g*(unsigned)gr)>>15); }   /* hold at the ceiling */
  int q=(lenv>>8)/((C>>16)+1)*2-256; if(q<0) q=0; if(q>256) q=256;      /* 0 at -6 dB under it, 256 at it */
  int a=256-((q*225)>>8);                                         /* the low pass, Q8: open .. ~1 kHz */
  int g0=lg, st=(g-g0)>>5; lg=g;
  lp_run(lw,in,lbuf,lst,a,g0,st);                                /* low cut, low pass, the gain, saturated (dp.s) */
  return lbuf; }
int dp_pre(u8 **slot){
  static int cnt; u8 *par=*slot;
  if(!(cnt++&7)) reload();
  /* the FX track's locks: page-2 settings over the pattern's, page-1 knobs over the firmware's working copy */
  if(aidle<=3000 && ++aidle>3000){ for(int k=0;k<A_N;k++) aut[k]=-1; anyaut=0; }   /* stopped (~2 s without a step): the knobs, once */
  if(anyaut){ int any=0;
    for(int k=0;k<A_N;k++){ int v=aut[k]; if(v<0) continue; any=1;
      switch(AK[k]){
      case K_PAR: par[AA[k]]=v>>8; par[AA[k]+1]=v&255; break;
      case K_SET: { int i=AA[k]; S[i]=adec(v,SMAX[i]); } break;
      case K_RESO: colv=v>>8; break;
      case K_LOOP: loopv=v>>8; break;
      case K_FRZ: frz= v>=0x4000; if(frz) isdef=0; break; } }
    if(any && (S[S_PUMP]||S[S_LOFI]||S[S_AGE]||S[S_LIM]||colv||loopv||aut[A_TIME]>=0)) isdef=0; }
  /* the LFO page (0.23): its output added to DEST's value, the knob's or the lock playing */
  { int o=lfo_block(); lfoT=-1;
    if(o){ int a=LD[lfo_dest()]; u8*k=KITP; isdef=0;
      switch(AK[a]){
      case K_PAR: { int b= aut[a]>=0? aut[a] : k? *(u16*)(k+0x530+34+AA[a]) : 0, v=lfo_mv(b,o,0,0x7f00);
        if(a==A_TIME) lfoT=v; else { par[AA[a]]=v>>8; par[AA[a]+1]=v&255; } } break;
      case K_SET: { int i=AA[a], b= aut[a]>=0? adec(aut[a],SMAX[i]) : sget(i); S[i]=lfo_mv(b,o,0,SMAX[i]); } break;
      case K_RESO: { int b= aut[a]>=0? aut[a]>>8 : cget(); colv=lfo_mv(b,o,0,127); } break;
      case K_LOOP: { int b= aut[a]>=0? aut[a]>>8 : lget(); loopv=lfo_mv(b,o,0,127); } break;
      case K_FRZ: { int b= aut[a]>=0? aut[a]>>8 : bit(B_FRZ)? 127 : 0; frz= lfo_mv(b,o,0,127)>=64; } break; } } }
  limi=S[S_LIM];
  /* PUMP: scale the delay's VOL (par +14, the smoothed copy the firmware is about to use) by the curve */
  { int sp=pstep;
    if(S[S_PUMP]){ int t=TEMPO; if(t<2400) t=2400;
      if(sp>=0){ pstep=-1; ppos=(unsigned)(sp&63)<<16; }
      else { ppos+=((unsigned)t*3181u)>>17; ppos&=(64u<<16)-1; }      /* a block (32 frames) of a 16th, Q16 */
      unsigned P=PPER[S[S_PRATE]], rem=ppos%P, x=(rem<<8)/(P>>8);    /* 0 .. 1 across the beat, Q16 */
      unsigned y=65536-(x>65536?65536:x), c=(y*(y>>4))>>16;          /* (1-x)^2, Q12 */
      int g=4096-(int)(((unsigned)(S[S_PUMP]*273)*c)>>12);           /* 15 = silent on the beat */
      if(g<pg-1024) g=pg-1024;                                       /* the drop over ~3 ms: no click */
      pg=g; unsigned v=((unsigned)par[14]<<8)|par[15]; v=(v*(unsigned)g)>>12; par[14]=v>>8; par[15]=v&255; }
    else { pg=4096; if(sp>=0) pstep=-1; } }
  if(S[S_AGE]){                                                  /* AGE's loss: the stock LPF in the loop comes down, and */
    int hp=(par[8]<<8)|par[9], lp=(par[10]<<8)|par[11];          /* its HPF stays at 6 or more, the DC trap for the warm curve */
    if(hp<0x600){ lp-=0x600-hp; hp=0x600; if(lp<0) lp=0; }        /* (the LPF is set above the HPF: keep its cutoff) */
    int room=lp-(16<<8), cut=AGECUT[S[S_AGE]]<<8; if(cut>room) cut=room; if(cut>0) lp-=cut;
    par[8]=hp>>8; par[9]=hp&255; par[10]=lp>>8; par[11]=lp&255; }
  if(frz){                                                       /* FREEZE: no input, the filters open, FDBK at unity (64 is */
    int fb=0x4000+fadj;                                          /* 0 dB a repeat, 127 is +6 dB) give or take the level hold */
    par[6]=fb>>8; par[7]=fb&255; par[8]=0; par[9]=0; par[10]=0x7f; par[11]=0;
    return (int)zero; }
  fst=0;
  int *in0=fxm_in(DL_IN);                                       /* track 15 muted: no new input */
  if(limi){ int c=LIMC[limi], u=(par[6]<<8)|par[7];        /* the ceiling (the wet's peak), FDBK 8.8 */
    /* 1. room for new input: the input's peak (instant up, ~170 ms down). Its echo comes back ~12 dB louder (the
       stock read path's gain, measured), so the old loop's ceiling drops by that much, to half of it at most */
    { int *in=in0, pk=0;
      for(int i=0;i<64;i+=8){ int x=in[i]; if(x<0) x=-x; if(x>pk) pk=x; x=in[i+1]; if(x<0) x=-x; if(x>pk) pk=x; }
      if(pk>ienv) ienv=pk; else ienv-=ienv>>8; }
    int nin= ienv>(c>>2)? c : ienv<<2, cl=c-nin; if(cl<(c>>1)) cl=c>>1;        /* the old loop gives way 6 dB at most */
    /* 2. a soft knee, block by block: the wet's level now (its peak, ~10 ms release) sets this block's FDBK to at
       most 64 x sqrt(ceiling/level), so each part of the loop closes half the distance (in dB) to the ceiling a trip:
       it eases in, never overshoots, and from 12 dB under the ceiling down the knob is never held back */
    int cap=0x7f00;
    if(bpk>0){ unsigned R=(unsigned)cl/(unsigned)((bpk>>8)+1); if(R>1024) R=1024;      /* ceiling/level, Q8, at most 4 */
      cap=LIMSQ[R]; }                                            /* isqrt(R<<8)<<6, capped at 0x7f00: a table (0.27) */
    /* 3. a slow recovery: down at once, back up over about three trips */
    if(cap<lcap) lcap=cap;
    else { int n=curlen>>5; if(n<16) n=16; int st=(cap-lcap)/(3*n); if(st<1) st=1; lcap+=st; if(lcap>cap) lcap=cap; }
    if(lcap<u){ par[6]=lcap>>8; par[7]=lcap&255; }
    /* darker as it builds: from 6 dB under the ceiling to the ceiling, LPF comes down by up to 40 */
    if(wenv>0){ int q=(wenv>>8)/((c>>17)+1)-256; if(q>256) q=256;  /* 0 at -6 dB, 256 at the ceiling, Q8 */
      if(q>0){ int l=(par[10]<<8)|par[11], room=l-(16<<8); if(room>(40<<8)) room=40<<8;
        if(room>0){ l-=(room*q)>>8; par[10]=l>>8; par[11]=l&255; } } } }
  else { lcap=0x7f00; ienv=0; }
  if(colv){ rfb=par[6]+((LOOPG[loopv]*647)>>16); if(rfb>255) rfb=255; }   /* for RESO: LOOP's gain is unity at 6,480 */
  return (int)loopmix(in0);
}

/* jsr from 0x400748c8: T is the stock's length target in samples. Returns the target the stock goes on with. */
int dp_time(int T){
  /* TIME moves as a tape motor always (0.11): while T stays put the stock runs as it is; when T moves (TIME, its lock,
     the tempo), DELAY+ takes the glide over, bends to the new length and hands it back once there */
  static int lastT=-1; int chg= lastT>=0 && T!=lastT; lastT=T;
  int need= S[S_GRID]||S[S_AGE]||lfoT>=0;
  if(!ours && !need && !chg){ T= T>384000? 384000 : T; curlen=T; return T; }   /* stock */
  if(!ours){ cur=DL_SMOOTH<<3; vel=0; ours=1; }
  int tgt;
  if(S[S_GRID]) tgt=gridlen(S[S_GRID]);
  else { u8*k=KITP; int a= lfoT>=0? lfoT : aut[A_TIME]; tgt= a>=0? stocklen(a) : k? stocklen(*(u16*)(k+0x530+34)) : T; }   /* the knob itself (or its lock), not its smoothed copy */
  if(tgt>MAXLEN) tgt=MAXLEN; if(tgt<MINLEN) tgt=MINLEN;
  int t8=tgt<<8;
  { int d=t8-cur;                                                 /* TAPE: a critically damped motor (w = 1/256 a block): an S-curve, ~0.9 s */
    vel+=(d>>16)-(vel>>7); if(vel>6144) vel=6144; if(vel<-6144) vel=-6144;   /* at most 24 samples a block */
    cur+=vel; if((d<256&&d>-256)&&(vel<64&&vel>-64)){ cur=t8; vel=0; } }
  jph=0; jg=4096; jlen=cur;
  if(!need && !vel && cur==t8 && tgt==(T>384000? 384000 : T)){   /* there, and it is where the stock is going: give it back */
    DL_SMOOTH=cur>>3; ours=0; curlen=tgt; return tgt; }
  int len=cur;
  if(S[S_AGE]){                                                   /* AGE's drift: a new random aim every ~0.75 s, glided to */
    if(++dcnt>=1125){ dcnt=0; rs=rs*1664525u+1013904223u; daim=(((int)(rs>>16)-32768)*AGEDR[S[S_AGE]])>>15; }
    doff+=(daim-doff)>>9; len+=doff; }
  else doff=daim=0;
  len=(len+128)>>8; if(len>MAXLEN) len=MAXLEN; if(len<MINLEN) len=MINLEN;
  curlen=len;
  DL_SMOOTH=0;                                                    /* the stock's glide then lands on len exactly */
  return len<<8;
}

/* jsr from 0x40071fbc, just after the stock delay: AGE, RESO and LOFI on what goes into the line, DUCK on the wet */
static unsigned lacc; static int hl_, hr_;
/* AGE on the block going into the line: the warm curve, the hiss, and the dropouts, all in one pass (ag_run, dp.s).
   The loss and the DC trap are the stock filters in the loop, moved in dp_pre: nothing to run here for them.
   0.24: the hiss lives in the echoes. Its level follows the delay's own output (peak, instant up, ~90 ms down): full
   with a repeat at -12 dBFS or louder, down to 1/8 in the gaps, so it rides with the repeats and fades with the tail
   instead of sitting on top as a steady bed; a one-pole low pass darkens it towards tape. One hiss for both channels:
   half the work, and X and the repeats spread it. Going in with every repeat,
   it builds up a little more on each generation, as copies of copies do. */
static int dog=4096, dotgt=4096, dolen, henv, hnl; static unsigned hs=99991;
void ag_run(int *b,int *par);
static void age(int *b,int a){
  int k=AGEK[a], kn=(k*154)>>8, xp=AGEXP[a], yp=AGEYP[a], xn=AGEXN[a], yn=AGEYN[a], h=AGEHS[a];
  { int pk=wpk;                                                   /* the echoes' level */
    if(pk>henv) henv=pk; else henv-=henv>>7; }
  int e=henv>>15; if(e>4096) e=4096;
  int hg=(fxm_g*(512+((e*7)>>3)))>>12;                            /* 1/8 .. 1, and track 15's mute (fxm_g) */
  /* dropouts: now and then a repeat sags up to 6 dB for 10-30 ms, in and out over ~1.3 ms (decided on last block's noise) */
  unsigned r=hs;
  if(dolen>0){ if(--dolen==0) dotgt=4096; }
  else if(AGEDO[a] && (int)((r>>8)&0xffff)<AGEDO[a]){ dotgt=2048+(int)((r>>3)&2047); dolen=15+(int)((r>>12)&31); }
  int drop=0, g1=dog, s32=0;
  if(dog!=4096||dotgt!=4096){ int st=(dotgt-dog)>>1; if(st>2048) st=2048; if(st<-2048) st=-2048;
    g1=dog+st; s32=(g1-dog)>>5; drop=1; }
  int hiss= (hg<<(20-h)) >= 65536;                                /* the hiss under ~-90 dBFS: left out (0.26) */
  int K= k>=512? 0x7fffffff : k<<22, Kn= kn<<22;                  /* the curve's k for the EMAC (0.26) */
  int par[18]={1664525,1013904223,hg,K,Kn,xp,yp,xn,yn,h,(int)hs, drop,dog,s32,hnl,hiss,0,0};
  ag_run(b,par); hs=(unsigned)par[10]; hnl=par[14];   /* curve, hiss, sag: assembly */
  dog=g1; }
/* RESO (0.11): a resonant band in the loop, on the block going into the line, so each repeat goes through it once
   more: the echoes narrow to its pitch as they fade, and with FDBK or LOOP up they ring and whistle at it. A
   state-variable filter (Chamberlin), Q 4, its band added back on top (+9 dB at the centre): a bell, not a band-pass,
   so the echoes stay full. 1 .. 127: 200 Hz .. 4 kHz, even to the ear.
   0.30: +9 dB is for low feedback only. Past FDBK 19 it is brought down (RESG, RESK) so the band loses 1.4 dB a trip
   or more, or as much as the loop itself where FDBK or LOOP is higher: the ring dies away unless the delay would not. Off, the line is the stock's. When it rings
   past the ceiling (LIM's, or -14 dBFS), what goes round is brought down to it and the boost backs off, so it holds
   there like LOOP instead of clipping. The filter runs on the EMAC (rs_run, dp.s; 0.15). */
static const u16 RESOF[128]={0,107,110,112,115,118,121,124,127,130,133,136,139,143,146,150,153,157,161,164,168,173,177,181,185,190,194,199,204,209,214,219,224,229,235,241,246,252,258,265,271,278,284,291,298,305,313,320,328,336,344,352,360,369,378,387,396,406,416,426,436,446,457,468,479,491,503,515,527,540,553,566,580,593,608,622,637,653,668,684,701,718,735,752,770,789,808,827,847,867,888,909,931,953,976,1000,1024,1048,1073,1099,1125,1152,1180,1208,1237,1266,1296,1327,1359,1391,1424,1458,1493,1528,1565,1602,1640,1679,1719,1759,1801,1844,1887,1932,1977,2024,2072,2120};   /* 2 sin(pi f/48k), Q12 */
static const u16 RESOHZ[128]={0,200,205,210,215,220,225,231,236,242,248,254,260,266,272,279,286,293,300,307,314,322,330,337,346,354,362,371,380,389,399,408,418,428,438,449,460,471,482,494,506,518,530,543,556,569,583,597,611,626,641,657,672,689,705,722,740,757,776,794,813,833,853,873,894,916,938,961,984,1007,1032,1056,1082,1108,1134,1162,1190,1218,1248,1278,1308,1340,1372,1405,1439,1474,1509,1545,1583,1621,1660,1700,1740,1782,1825,1869,1914,1960,2007,2056,2105,2156,2208,2261,2315,2371,2428,2486,2546,2607,2670,2734,2800,2867,2936,3007,3079,3154,3229,3307,3387,3468,3552,3637,3725,3814,3906,4000};
#define RQ 1024                                                   /* 1/Q, Q12: Q 4 */
#define RK 1843                                                   /* the band back on top, Q12: (2.8-1)/Q, +9 dB */
static int rst[4], rf, rk, renv, benv, rgr=32768;                        /* lp,bp left; lp,bp right; f; k; level; the hold */
void rs_run(int *x,int *st,int n,int f,int q,int k,int kstep,int g,int gstep,int *pk);    /* dp.s: the filter on the EMAC */
static void reso(int *b){
  int ft= colv? RESOF[colv] : rf, kt= colv? RESK[rfb] : 0, gt= colv? RESG[rfb] : 32768, C= S[S_LIM]? LIMC[S[S_LIM]] : LIMC[12];
  if(colv){ int pk=wpk;                                           /* ringing: the boost backs off at the ceiling */
    if(pk>renv) renv=pk; else renv-=renv>>7;
    if(renv>C){ kt-=(RK*4*((renv>>16)-(C>>16)))/((C>>16)+1); if(kt<0) kt=0; } }
  else renv=benv=0;
  if(!colv && !rk && rgr==32768){ if(rst[0]|rst[1]|rst[2]|rst[3]) rst[0]=rst[1]=rst[2]=rst[3]=0; rf=0; return; }
  if(!rf) rf=ft; rf+=(ft-rf)>>3;                                   /* the frequency glides: no zipper */
  int k0=rk, st=(kt-k0)>>5; rk=kt;                                 /* on and off over a block */
  if(colv){ int Cb=C/32*15;                                       /* what goes round is held at the ceiling: the line comes */
    if(benv>Cb){ int gr=Cb/((benv>>15)+1); if(gr<gt) gt=gr; } }  /* back ~4.5 dB louder, 2 dB under that lands on it */
  int G0= rgr>=32768? 0x7fffffff : rgr<<16, G1= gt>=32768? 0x7fffffff : gt<<16; rgr=gt;
  if(k0||kt||colv||G0!=0x7fffffff||G1!=0x7fffffff){ int pk=0;     /* the filter, the hold's gain and its peak, one pass */
    rs_run(b,rst,32,rf<<19,RQ<<19,k0<<19,st<<19,G0,(G1-G0)>>5,&pk); rs_run(b+1,rst+2,32,rf<<19,RQ<<19,k0<<19,st<<19,G0,(G1-G0)>>5,&pk);
    if(colv){ if(pk>benv) benv=pk; else benv-=benv>>7; } }       /* peaks ~90 ms back, for the next block's gain (0.7 ms on) */
  else rst[0]=rst[1]=rst[2]=rst[3]=0; }
/* The CPU guard (0.27). The screen and the keys run in the UI task, which gets the CPU only when the audio render
   leaves it some. If the render ever takes it all (the unit "frozen", the delay still playing), the UI's 30 Hz tick
   stops coming. Counted in audio blocks (1,500 a second): with no tick for 250 ms, AGE and RESO step aside (the two
   heaviest extras, ~4,700 cycles a block together) so the UI gets its turn back; they return after a second of
   ticks as usual. LOOP, LIM, PUMP and the rest keep going. Nothing changes while the UI ticks as it should. */
static volatile int starve, guard, gcool;
static void gstep(void){
  int n=++starve;
  if(n>375){ guard=1; gcool=1500; }                               /* 250 ms without a UI tick */
  else if(guard && n<100 && --gcool<=0) guard=0; }                /* back after ~1 s of ticks */
void dp_post(void){
  int *b=DL_LINEIN;
  gstep();
  wpkv= !frz && (colv||S[S_AGE]||limi||loopv||lg);                /* one peak of the wet for RESO, AGE, LIM and LOOP (0.27) */
  if(wpkv){ int *o=DL_WET, pk=0;
    for(int i=0;i<64;i+=4){ int x=o[i]; if(x<0) x=-x; if(x>pk) pk=x; x=o[i+1]; if(x<0) x=-x; if(x>pk) pk=x; }
    wpk=pk; }
  if(S[S_AGE]&&!frz&&!guard) age(b,S[S_AGE]);
  if(!frz){ if(!guard) reso(b); else { rk=0; rgr=32768; rst[0]=rst[1]=rst[2]=rst[3]=0; rf=0; renv=benv=0; } }
  if(S[S_LOFI]){ unsigned inc=LOFIINC[S[S_LOFI]];
    for(int i=0;i<64;i+=2){ lacc+=inc; if(lacc>=65536){ lacc-=65536; hl_=b[i]; hr_=b[i+1]; } b[i]=hl_; b[i+1]=hr_; } }
  if(limi&&!frz){ int pk=wpk;
    int n=curlen>>5; if(n<16) n=16;                              /* blocks in one trip round the loop */
    if(pk>wcur) wcur=pk; if(++wcnt>=n){ wprev=wcur; wcur=0; wcnt=0; }
    if(pk>bpk) bpk=pk; else bpk-=bpk>>4;                           /* the level now: ~10 ms release */
    wenv= wcur>wprev? wcur : wprev; }                            /* the peak over the last trip or so */
  else { wenv=wcur=wprev=wcnt=bpk=0; }
  if(frz){ int *o=DL_WET, a=0;
    for(int i=0;i<64;i+=8){ int x=o[i]; a+= (x<0? -x : x)>>8; x=o[i+1]; a+= (x<0? -x : x)>>8; }   /* every 4th frame, Q23 */
    int sh=4, n=curlen>>5; while(sh<10 && (1<<sh)<n) sh++;      /* about one trip round the loop */
    if(fst==0){ fst=1; fcnt=n<16? 16 : n; fn=fcnt; facc=0; fadj=0; fint=0; }
    if(fst==1){ facc+=(unsigned)a>>10;                           /* the first trip: its exact mean */
      if(--fcnt<=0){ ref=lev=(int)(facc/(unsigned)fn)<<10; fst=2; } }
    else { lev+=(a-lev)>>sh;                                     /* then hold it: proportional + integral */
      int e=(ref-lev)/((ref>>8)+1); if(e>256) e=256; if(e<-256) e=-256;   /* the error, 1/256ths of ref */
      fint+=(e<<8)>>(sh-3); if(fint>(640<<8)) fint=640<<8; if(fint<-(640<<8)) fint=-(640<<8);
      fadj=e*32+(fint>>8); if(fadj>640) fadj=640; if(fadj<-640) fadj=-640; } }
  int g=jg;
  if(g!=4096||pdg!=4096){ int *o=DL_WET, g0=pdg, st=(g-g0)>>5;  /* a ramp across the block: no zipper */
    for(int i=0;i<64;i+=2){ o[i]=(o[i]>>12)*g0; o[i+1]=(o[i+1]>>12)*g0; g0+=st; } }
  pdg=g;
  { int e0; mstep(&e0); mramp(DL_WET,e0,menv); mramp(b,e0,menv);   /* MUTE+'s SHORT and KILL: the output and the loop */
    int lt= mmuted()&&mtyp==MT_LAST? 0 : 16384; mramp(b,mlast,lt); mlast=lt; }   /* LAST: nothing goes round */
}

/* ---------------- drawing ---------------- */
static u8 *fb=(u8*)1;
static void px(int x,int y){ if((unsigned)x<128&&(unsigned)y<64){ y=63-y; ((unsigned*)fb)[x*2+(y>>5)] |= 0x80000000u>>(y&31);} }
static void pxi(int x,int y){ if((unsigned)x<128&&(unsigned)y<64){ y=63-y; ((unsigned*)fb)[x*2+(y>>5)] ^= 0x80000000u>>(y&31);} }
static void pxc(int x,int y){ if((unsigned)x<128&&(unsigned)y<64){ y=63-y; ((unsigned*)fb)[x*2+(y>>5)] &= ~(0x80000000u>>(y&31)); } }
static void hl(int x0,int x1,int y){ for(int x=x0;x<=x1;x++) px(x,y); }
static void vl(int x,int y0,int y1){ if(y0>y1){int t=y0;y0=y1;y1=t;} for(int y=y0;y<=y1;y++) px(x,y); }
static void rect(int x0,int y0,int x1,int y1){ hl(x0,x1,y0); hl(x0,x1,y1); vl(x0,y0,y1); vl(x1,y0,y1); }
static void inv(int x0,int y0,int x1,int y1){ for(int y=y0;y<=y1;y++) for(int x=x0;x<=x1;x++) pxi(x,y); }
static int fidx(char c){ for(int i=0;FCH[i];i++) if(FCH[i]==c) return i; return 0; }
static int t35(int x,int y,const char*s){ for(;*s;s++){ unsigned g=F35[fidx(*s)];
  for(int r=0;r<5;r++) for(int c=0;c<3;c++) if(g&(1<<(14-(r*3+c)))) px(x+c,y+r); x+=4; } return x; }
static int w35(const char*s){ int n=0; while(*s++) n++; return n*4-1; }
static void glyph(int x,int y,char ch){ const u8*g=&F57[fidx(ch)*5];
  for(int c=0;c<5;c++){ u8 col=g[c]; for(int r=0;r<7;r++) if(col&(1<<r)) px(x+c,y+r); } }
static int t57(int x,int y,const char*s){ for(;*s;s++){ glyph(x,y,*s); x+=6; } return x; }
static void num(char*b,int v){ if(v<0){*b++='-';v=-v;} if(v>=100){*b++='0'+v/100;v%=100;*b++='0'+v/10;*b++='0'+v%10;}
  else if(v>=10){*b++='0'+v/10;*b++='0'+v%10;} else *b++='0'+v; *b=0; }
static void cp(char*d,const char*s){ while((*d++=*s++)); }
static void tab(int x,int y,const char*s){ int e=t35(x+2,y+1,s); inv(x,y,e-2,y+6); }
static void line(int x0,int y0,int x1,int y1){ int dx=x1-x0, dy=y1-y0, ax=dx<0?-dx:dx, ay=dy<0?-dy:dy, n=ax>ay?ax:ay;
  if(!n){ px(x0,y0); return; } for(int i=0;i<=n;i++){ int ex=dx*i, ey=dy*i;
    px(x0+(ex>=0? (ex+n/2)/n : -((-ex+n/2)/n)), y0+(ey>=0? (ey+n/2)/n : -((-ey+n/2)/n))); } }

static const char *GN[16]={"OFF","64","32T","32","16T","32D","16","8T","16D","8","4T","8D","4","2T","4D","2"};
static const char *GLN[3]={"STOK","TAPE","JUMP"};
static void fmt(int i,int v,char*m,char*u){
  m[0]=u[0]=0;
  switch(i){
  case S_GLIDE: cp(m,GLN[v]); break;
  case S_PRATE: cp(m,PRN[v]); break;
  case S_PUMP: case S_DIFF: case S_AGE: if(!v) cp(m,"OFF"); else { num(m,(v*100+7)/15); cp(u,"%"); } break;
  case S_LOFI:  { int h=LOFIHZ[v]; if(!v) cp(m,"OFF"); else if(h>=10000){ num(m,h/1000); cp(u,"K"); }
                  else { m[0]='0'+h/1000; m[1]='.'; m[2]='0'+(h/100)%10; m[3]=0; cp(u,"K"); } } break;
  case S_GRID:  cp(m,GN[v]); break;
  case S_LIM:   if(!v) cp(m,"OFF"); else { num(m,LIMDB[v]); cp(u,"DB"); } break;
  }
}

static int pg2=0, onp=0, func_dn;

/* ---------------- presets (H): page 2 (A..G) and page 1 in one turn ---------------- */
#define NP 10
static const char *PN[NP]={"STOCK","DUB","SPACE","WASH","DUST","SLAP","TRIPS","PUMPED","TIDE","DRIFT"};
static const u8 PS[NP][7]={
  /*          GLID PUMP RATE DIFF LOFI GRID AGE */
  /* STOCK  */ { 0,  0,   4,   0,   0,   0,  0 },
  /* DUB    */ { 1,  0,   4,   0,   0,  11,  6 },   /* tape glide, 1/8D, a little worn */
  /* SPACE  */ { 1,  0,   4,   0,   0,   9,  9 },   /* a space echo: 1/8, dark and old */
  /* WASH   */ { 0,  0,   4,   0,   0,  12,  3 },   /* 1/4, a long soft wash (no more DIFF: LOOP and RESO make the cloud now) */
  /* DUST   */ { 1,  0,   4,   0,  13,  11, 12 },   /* 1/8D at 4.8 kHz, very worn */
  /* SLAP   */ { 2,  0,   4,   0,   0,   0,  4 },   /* a short slap from TIME, one repeat */
  /* TRIPS  */ { 0,  0,   4,   0,   0,   7,  0 },   /* 1/8T ping-pong */
  /* PUMPED */ { 0, 10,   4,   0,   0,  11,  0 },   /* 1/8D pumping on the quarters */
  /* TIDE   */ { 1, 13,   5,   0,   0,  12,  5 },   /* 1/4, a slow tide on the half notes */
  /* DRIFT  */ { 1,  0,   4,   0,   9,  14, 10 } }; /* 1/4D, smeared, gritty and drifting */
/* page 1 for each: TIME, X, WIDTH, FDBK, HPF, LPF (knob value x 256). REV and VOL are never touched. STOCK puts
   back a new project's delay page (0.31: TIME 23 = 1/8D, X off, WID 64, FDBK 32, HPF 32, LPF 96). */
static const u16 P1[NP][6]={
  /*            TIME    X       WID     FDBK    HPF     LPF       FDBK a repeat (64 = 0 dB) */
  /* STOCK  */ { 0x1700, 0x0000, 0x4000, 0x2000, 0x2000, 0x6000 },   /* -6 dB */
  /* DUB    */ { 0x1700, 0x0100, 0x7f00, 0x3300, 0x2800, 0x4400 },   /* -2 dB */
  /* SPACE  */ { 0x0f00, 0x0000, 0x4000, 0x3000, 0x1e00, 0x3c00 },   /* -2.5 dB */
  /* WASH   */ { 0x1f00, 0x0100, 0x7f00, 0x3900, 0x1e00, 0x5000 },   /* -1 dB */
  /* DUST   */ { 0x1700, 0x0100, 0x6000, 0x3000, 0x2800, 0x4000 },   /* -2.5 dB */
  /* SLAP   */ { 0x0300, 0x0000, 0x4000, 0x0000, 0x1400, 0x6400 },   /* one repeat */
  /* TRIPS  */ { 0x0f00, 0x0100, 0x7f00, 0x2800, 0x2000, 0x5a00 },   /* -4 dB */
  /* PUMPED */ { 0x1700, 0x0100, 0x7f00, 0x2d00, 0x2000, 0x5a00 },   /* -3 dB */
  /* TIDE   */ { 0x1f00, 0x0100, 0x7f00, 0x3600, 0x2000, 0x4800 },   /* -1.5 dB */
  /* DRIFT  */ { 0x2f00, 0x0100, 0x7f00, 0x3600, 0x2800, 0x4800 } }; /* -1.5 dB */
static void loadp1(int p){ u8*k=KITP; if(!k) return; u8*fx=k+0x530; u16*r=(u16*)(fx+34);
  for(int i=0;i<6;i++) r[i]=P1[p][i];
  FX_APPLY(fx); }
static int curp(void){ int v[S_N]; for(int i=0;i<S_LIM;i++) v[i]=sget(i);
  for(int p=0;p<NP;p++){ int ok=1;
    for(int i=0;i<S_LIM;i++){ if(i==S_DIFF) continue;                        /* DIFF: gone (0.24), old bits ignored */
      if(i==S_PRATE&&!v[S_PUMP]&&!PS[p][S_PUMP]) continue;  /* RATE counts only with PUMP on */
      if(v[i]!=PS[p][i]){ ok=0; break; } }
    if(ok) return !p&&(cget()||lget())? -1 : p; }                /* STOCK: with RESO and LOOP off too (0.31) */
  return -1; }
static void loadp(int p){ for(int i=0;i<S_LIM;i++) sset(i,PS[p][i]);
  if(!p){ cset(0); lset(0); }                                    /* STOCK switches RESO and LOOP off; the others leave them (0.31) */
  loadp1(p); }                                                   /* LIM is left as it is */
static int plast, pacc, ppend=-1, prest;                        /* ppend: the preset D is browsing to; it loads after prest UI ticks */
#define PREST 12                                                 /* ~0.4 s at rest */

static void draw2(void){
  char m[10],u[4];
  for(int i=0;i<1024;i++) fb[i]=0;
  t35(2,2,"DELAY 2/2");
  if(bit(B_FRZ)) t35(56,2,"FREEZE");
  t35(126-w35("YES FRZ"),2,"YES FRZ");
  inv(0,0,127,8);
  for(int kn=0;kn<8;kn++){ int x0=(kn&3)*32, y0= kn<4? 10 : 37, i=KS[kn];
    if(i==-2) continue;                                          /* an empty knob */
    rect(x0,y0,x0+31,y0+26); char k[2]={(char)('A'+kn),0}; tab(x0+2,y0+2,k);
    if(i==-3){ int v=loopv=lget(); t35(x0+11,y0+3,"LOOP");                /* H: LOOP */
      if(!v) cp(m,"OFF"); else num(m,(v*100+63)/127);
      int e=t57(x0+3,y0+11,m); if(v && e+1+w35("%")<=x0+29) t35(e+1,y0+13,"%");
      hl(x0+3,x0+28,y0+22); int xp=x0+3+v*24/127; for(int y=y0+20;y<=y0+24;y++) hl(xp,xp+1,y);
      px(x0+21,y0+25); px(x0+21,y0+19);                                /* the tick at 96: full level, from there it builds */
      continue; }
    if(i==-4){ int v=colv=cget(); t35(x0+11,y0+3,"RESO"); u[0]=0;         /* A: RESO */
      if(!v) cp(m,"OFF"); else { int h=RESOHZ[v]; if(h<1000) num(m,h);
        else { m[0]='0'+h/1000; m[1]='.'; m[2]='0'+(h/100)%10; m[3]=0; cp(u,"K"); } }
      int e=t57(x0+3,y0+11,m); if(u[0] && e+1+w35(u)<=x0+29) t35(e+1,y0+13,u);
      hl(x0+3,x0+28,y0+22); int xp=x0+3+v*24/127; for(int y=y0+20;y<=y0+24;y++) hl(xp,xp+1,y);
      continue; }
    if(i<0){ int p= ppend>=0? ppend : curp();                    /* D: TYPE (0.31) */
      const char*n= p<0? "USER" : PN[p]; t35(x0+11,y0+3,"TYPE");
      if(w35(n)<=16) t57(x0+3,y0+11,n); else t35(x0+16-(w35(n)+1)/2,y0+13,n);
      hl(x0+3,x0+28,y0+22); if(p>=0){ int xp=x0+3+p*24/(NP-1); for(int y=y0+20;y<=y0+24;y++) hl(xp,xp+1,y); }
      continue; }
    int v=sget(i);
    t35(x0+11,y0+3,SN[i]);
    fmt(i,v,m,u); int xs=x0+3; if(i==S_GRID&&v){ xs=t35(xs,y0+13,"1/")+1; }
    int e=t57(xs,y0+11,m); if(u[0] && e+1+w35(u)<=x0+29) t35(e+1,y0+13,u);
    hl(x0+3,x0+28,y0+22); int xp=x0+3+v*24/SMAX[i]; for(int y=y0+20;y<=y0+24;y++) hl(xp,xp+1,y); }
  if(bit(B_FRZ)) inv(54,1,80,7);
}

/* ---------------- page 1: TIME on the note grid, on the stock TIME knob ----------------
   FUNC+turn TIME switches between the stock TIME and the grid, once a FUNC press; on the grid, two detents step
   the note values and the TIME dial shows the note. The stock TIME is left as it was, so switching back gives it
   again. The page is told from the others by its X switch (its outline, whatever X is set to). */
static int p1vis, p1dirty, lastgrid=9, p1f, p1a, p1latch;
static int ondly(void){ unsigned*w=(unsigned*)fb;
  #define CW(x) ((w[(x)*2+1]>>16)&0xfff)
  if(CW(51)!=0x0f8||CW(67)!=0x0f8||CW(52)!=0x104||CW(66)!=0x104) return 0;
  for(int x=53;x<=65;x++){ unsigned c=CW(x); if((c&0x202)!=0x202||(c&0x104)) return 0; }
  return 1; }
static void draw1(void){
  int v=sget(S_GRID);
  for(int y=12;y<=37;y++) for(int x=21;x<=46;x++) pxc(x,y);
  for(int a=0;a<256;a+=4){ int sx=(SINT[a]*8+16384)>>15, sy=(SINT[(a+64)&255]*8+16384)>>15; px(33+sx,21-sy); }   /* the dial */
  int a=(-96+(v-1)*192/14)&255;                                  /* 1/64 at 7:30 .. 1/2 at 4:30, like the stock dials */
  int nx=(SINT[a]*6+16384)>>15, ny=(SINT[(a+64)&255]*6+16384)>>15; line(33,21,33+nx,21-ny);
  char t[8]; cp(t,"1/"); cp(t+2,GN[v]); t35(34-(w35(t)+1)/2,32,t);
  hl(29,37,10); }                                                /* a bar over the dial: on the grid */

/* ---------------- the UI events (elekloader core) ---------------- */
static int eacc[9], lastlim=8, llatch, lf;                    /* LIM's last level on, for FUNC+turn (0.19) */
static int lastpg=0x14, nofix;
int dp_key(void*brain,void*ev){ (void)brain;
  int code=*(int*)((char*)ev+12), act=*(int*)((char*)ev+16);
  if(code==1){ func_dn=act&1; if(!func_dn){ p1latch=0; p1f=0; llatch=0; lf=0; } return 0; }
  if(code==12 && !pg2 && !p1vis && (ccvon||ccson) && ACTTRK==FXT){  /* YES on track 15's MIDI pages: FREEZE (0.19) */
    if(act==1){ sbit(B_FRZ,!bit(B_FRZ)); p1dirty=1; } return 1; }
  /* NO on either page leaves it, for the page the track was on: the key is handed on as that page's key */
  if(code==13){
    if(act==1 && (pg2||p1vis)){ pg2=0; onp=0; p1vis=0; nofix=1; *(int*)((char*)ev+12)=lastpg; return 0; }
    if(act!=1 && nofix){ nofix=0; *(int*)((char*)ev+12)=lastpg; return 0; } }
  if(act==1 && code>=0x14 && code<=0x17) lastpg=code;            /* SRC FLTR AMP LFO: the page to go back to */
  if(act==3){
    if(code==0x15){ if(onp&&!pg2){ pg2=1; return 1; } if(pg2){ pg2=0; return 1; } onp=1; pg2=0; return 0; }
    onp=0; pg2=0; return 0; }
  if(act!=1) return pg2&&(code==12||code==13||code==16||code==17);
  if(code>=0x13&&code<=0x17){ onp=0; pg2=0; return 0; }
  if(pg2){
    if(code==16){ pg2=0; return 1; }                              /* LEFT: back to page 1 */
    if(code==12){ sbit(B_FRZ,!bit(B_FRZ)); return 1; }        /* YES: FREEZE */
    if(code==17) return 1;
    return 0; }
  if(onp&&code==17){ pg2=1; return 1; }
  return 0;
}
/* a detent is 4; a fast turn goes further; FUNC+turn puts a setting back to stock */
/* one slot's knob turned, wherever it sits: the delay's page 2 or track 15's MIDI pages */
static int slotturn(int a,int k,int d){
  int kd=AK[a];
  if(kd==K_FRZ){ if(!d) return 1; sbit(B_FRZ,d>0); p1dirty=1; if(SEQOBJ) REC_LOCK(SEQOBJ,FXT,apid(A_FRZ),d>0? 0x7f00 : 0); return 1; }   /* FREEZE (0.25): up on, down off */
  if(kd==K_PAR){ u8*kt=KITP; if(!kt) return 0; u16*fx=(u16*)(kt+0x530+34); int o=AA[a]>>1;
    if(a==A_TIME){ int v=sget(S_GRID);                             /* TIME: the note grid as on the delay page */
      if(func_dn){ if(p1latch) return 1; p1f+=d; if(p1f>=4||p1f<=-4){ p1f=0; p1latch=1;
          if(v){ lastgrid=v; sset(S_GRID,0); } else sset(S_GRID,lastgrid); p1dirty=1; } return 1; }
      p1f=0;
      if(v){ p1a+=d; int n=p1a/8; p1a-=n*8;
        if(n){ v+=n; if(v<1) v=1; if(v>15) v=15; sset(S_GRID,v); lastgrid=v; p1dirty=1; } return 1; } }
    if(a==A_X){ if(!d) return 1; fx[o]= d>0? 0x100 : 0; FX_APPLY(kt+0x530); p1dirty=1; return 1; }   /* X: up on, down off */
    vacc[k]+=d; int n=vacc[k]/4; if(!n) return 1; vacc[k]-=n*4;    /* a detent a step, faster on a fast turn */
    { int q= d<0? -d : d; if(q>=24) n*=4; else if(q>=12) n*=2; }
    int v=(fx[o]>>8)+n; if(v<0) v=0; if(v>127) v=127; fx[o]=v<<8; FX_APPLY(kt+0x530); p1dirty=1; return 1; }
  if(kd==K_RESO){                                                 /* RESO, a detent a step, a fast turn four */
    if(func_dn){ eacc[k]=0; cset(0); colv=0; return 1; }
    eacc[k]+=d; int n=eacc[k]/4; if(!n) return 1; eacc[k]-=n*4;
    { int q= d<0? -d : d; if(q>=16) n*=4; }
    { int v0=cget(); cset(v0+n); colv=cget(); if(colv!=v0&&SEQOBJ) REC_LOCK(SEQOBJ,FXT,apid(A_RESO),colv<<8); } return 1; }
  if(kd==K_LOOP){                                                 /* LOOP, a detent a step, a fast turn four */
    eacc[k]+=d; int n=eacc[k]/4; if(!n) return 1; eacc[k]-=n*4;
    { int q= d<0? -d : d; if(q>=16) n*=4; }
    { int v0=lget(); lset(v0+n); loopv=lget(); if(loopv!=v0&&SEQOBJ) REC_LOCK(SEQOBJ,FXT,apid(A_LOOP),loopv<<8); } return 1; }
  int i=AA[a];
  if(i==S_LIM){                                                  /* LIM (0.19): a turn never reaches OFF; FUNC+turn switches it off and on */
    int v=sget(S_LIM);
    if(func_dn){ if(llatch) return 1; lf+=d; if(lf<4&&lf>-4) return 1; lf=0; llatch=1;   /* one switch a FUNC press */
      if(v){ lastlim=v; sset(S_LIM,0); } else sset(S_LIM,lastlim); }
    else if(!v){ eacc[k]=0; sset(S_LIM,lastlim); }               /* off: a turn switches it on, where it was */
    else { eacc[k]+=d; int n=eacc[k]/8; if(!n) return 1; eacc[k]-=n*8;
      v+=n; if(v<1) v=1; if(v>15) v=15; if(v==sget(S_LIM)) return 1; sset(S_LIM,v); lastlim=v; }
    if(SEQOBJ) REC_LOCK(SEQOBJ,FXT,apid(A_LIM),aenc(sget(S_LIM),SMAX[S_LIM]));   /* live rec: a lock on track 15 */
    return 1; }
  if(func_dn){ eacc[k]=0; sset(i,SD[i]); return 1; }           /* FUNC+turn: back to stock at once */
  int per= SMAX[i]<=3? 12 : 8;                                    /* the short lists three detents a step, the rest two */
  eacc[k]+=d; int n=eacc[k]/per; if(!n) return 1; eacc[k]-=n*per;
  if(SMAX[i]>3){ int q= d<0? -d : d; if(q>=16) n*=2; }
  int v0=sget(i), v=v0+n; sset(i,v);
  if(sget(i)!=v0 && SEQOBJ) REC_LOCK(SEQOBJ,FXT,apid(a),aenc(sget(i),SMAX[i]));   /* live rec: a lock on track 15 */
  return 1; }
int dp_enc(void*brain,void*ev){ (void)brain; int k=*(int*)((char*)ev+12), d=*(int*)((char*)ev+16);
  if(!pg2&&p1vis&&k==1){                                           /* the delay page's TIME knob */
    int v=sget(S_GRID);
    if(func_dn||v) return slotturn(A_TIME,k,d);
    return 0; }                                                    /* the stock TIME */
  int mid= !pg2 && !p1vis && ACTTRK==FXT && k>=1 && k<=8;          /* track 15's MIDI pages: the performance layout (0.20) */
  if(mid && lfoon && !ccvon && !ccson){                             /* the LFO page: DEST picks the delay's parameter, no confirm */
    if(k!=4) return 0;
    dacc+=d; int n=dacc/8; if(!n) return 1; dacc-=n*8;              /* two detents a step */
    u8*kt=KITP; if(!kt) return 1; int v=lfo_dest()+n; if(v<0) v=0; if(v>LFO_ND-1) v=LFO_ND-1;
    *(volatile u16*)(kt+LFO_KIT+6)=v; p1dirty=1;                     /* the low byte: the firmware reads none */
    if(SEQOBJ) REC_LOCK(SEQOBJ,FXT,55,v);                           /* live rec: a DEST lock */
    return 1; }
  if(mid && ccvon) return slotturn(k-1,k,d);
  if(mid && ccson) return slotturn(8+k-1,k,d);
  if(!pg2||k<1||k>8) return 0;
  if(k==4){                                                      /* D: the presets, three detents a step (0.31) */
    if(func_dn){ pacc=0; ppend=0; prest=1; return 1; }             /* FUNC+turn: STOCK */
    pacc+=d; int n=pacc/12; pacc-=n*12; if(!n){ if(ppend>=0) prest=PREST; return 1; }
    int p= ppend>=0? ppend : curp(); if(p<0) p= n>0? plast-1 : plast+1;   /* from USER: the next step lands on the last preset */
    p+=n; if(p<0) p=0; if(p>NP-1) p=NP-1; ppend=p; prest=PREST; return 1; }
  return slotturn(P2A[k-1],k,d);
}
static int prev;
/* page 2 asks for a redraw only when something it shows has changed (the settings and FREEZE, all in the flag
   bits); opening or closing it, and page 1's grid dial, redraw once */
static unsigned lsig=0xffffffffu;
static unsigned dsig(void){ u8*p=PATP; unsigned s=0; if(!p) return 0;
  for(int t=0;t<16;t++) s=(s<<2)|((*(volatile u16*)(p+911*t+0x382)>>14)&3u);
  return s ^ ((unsigned)lget()*2654435761u) ^ ((unsigned)cget()*40503u) ^ ((unsigned)(ppend+1)<<26); }     /* LOOP, RESO, the preset D is browsing to */
static u8 *akit; static u16 alast[A_N]; static int kchg;   /* kchg: a new project, or a kit reloaded over the old one */
static void arec(void){ u8*k=KITP; if(!k) return; u16*fx=(u16*)(k+0x530+34);       /* page 1's knobs, as the kit has them */
  if(k!=akit||kchg){ akit=k; kchg=0; for(int i=0;i<A_N;i++) if(AK[i]==K_PAR) alast[i]=fx[AA[i]>>1]; return; }    /* a new kit: nothing was turned */
  for(int i=0;i<A_N;i++){ if(AK[i]!=K_PAR) continue; u16 v=fx[AA[i]>>1];
    if(v!=alast[i]){ alast[i]=v; if(SEQOBJ) REC_LOCK(SEQOBJ,FXT,apid(i),v>0x7f00? 0x7f00 : v); } } }
/* The FX track's dials follow the delay: track 15's CC VAL1-8 and CC SELECT1-8 (in the kit, 8.8) are kept at where
   each setting is, so the CC Value and CC Select pages show it. The base values only, not the
   locks playing. One way: turns on track 15's pages go through slotturn, so a dial that moved by itself is a kit
   written over this one (a new project, a reload), and the delay's value wins. (Taken for a turn before, a new project's
   empty dials went into the settings: LPF 0, silence.) */
static int clc[A_N], cle[A_N], cinit; static u8 *ckit;
static int ceget(int k,u16*fx){ switch(AK[k]){ case K_PAR: return fx[AA[k]>>1]; case K_SET: return aenc(sget(AA[k]),SMAX[AA[k]]);
  case K_RESO: return cget()<<8; case K_FRZ: return 0x4000; default: return lget()<<8; } }   /* FREEZE's dial rests at 64 */
static int csync(void){ u8*k=KITP; if(!k) return 0; u16*fx=(u16*)(k+0x530+34), *cc=(u16*)(k+0x86c); int dirty=0;   /* CC SELECT follows at +0x87c */
  if(k[0x8a8]!=0xff){ k[0x8a8]=0xff; dirty=1; }      /* VAL1-8 always on: no FUNC+push to switch them on (bit n = VALn+1) */
  if(k!=ckit||!cinit){ ckit=k; cinit=1; for(int i=0;i<A_N;i++){ int e=ceget(i,fx); cc[i]=e; clc[i]=e; cle[i]=e; } return 1; }
  for(int i=0;i<A_N;i++){ int c=cc[i], e=ceget(i,fx);
    if(c!=clc[i]) kchg=1;                                         /* not ours: a kit written in place */
    if(e!=cle[i] || c!=clc[i]){ cc[i]=e; clc[i]=e; cle[i]=e; dirty=1; } }   /* the dial follows the delay */
  return dirty; }
void dp_tick(void*ctrl){ starve=0; int cs=csync(); arec(); int d= cs || p1dirty || pg2!=prev;
  if(pg2){ unsigned s=dsig(); if(s!=lsig){ lsig=s; d=1; } } else lsig=0xffffffffu;
  if(d) ((u8*)ctrl)[0x20]=1; prev=pg2; p1dirty=0;
  if(ppend>=0 && --prest<=0){ loadp(ppend); plast=ppend; ppend=-1; } }   /* D rested: load */
#include "ccl.h"
#include "ccs.h"
#include "ccv.h"
static const char *const CCN[8]={"TIME","RESO","LOFI","AGE","HPF","LPF","LIMIT","LOOP"};     /* FLTR (0.20) */
static const char *const CSN[8]={"FDBK","PUMP","RATE","FREEZE","X","WIDTH","REV","VOL"};       /* AMP (0.20) */
/* a slot's value as text for its box, and its bar (0..127) */
static void sval(int a,u16*fx,char*m,int*pos){ int kd=AK[a];
  if(kd==K_PAR){ int x=fx[AA[a]>>1]>>8; *pos=x;
    if(a==A_TIME&&sget(S_GRID)){ int g=sget(S_GRID); cp(m,"1/"); cp(m+2,GN[g]); *pos=g*127/15; }   /* TIME on the grid */
    else if(a==A_X){ cp(m, x? "ON" : "OFF"); *pos= x? 127 : 0; }
    else num(m,x); return; }
  if(kd==K_FRZ){ cp(m, bit(B_FRZ)? "ON" : "OFF"); *pos= bit(B_FRZ)? 127 : 0; return; }
  *pos=ceget(a,fx)>>8;
  if(kd==K_RESO){ int c=cget(); if(!c) cp(m,"OFF"); else { int h=RESOHZ[c]; if(h<1000) num(m,h); else { m[0]='0'+h/1000; m[1]='.'; m[2]='0'+(h/100)%10; m[3]='K'; m[4]=0; } } }
  else if(kd==K_LOOP){ int l=lget(); if(!l) cp(m,"OFF"); else num(m,(l*100+63)/127); }
  else { char mm[8], uu[4]; int i=AA[a]; fmt(i,sget(i),mm,uu); int n=0; for(int q=0;mm[q]&&n<5;q++) m[n++]=mm[q]; for(int q=0;uu[q]&&n<5;q++) m[n++]=uu[q]; m[n]=0; } }
/* HPF and LPF as one box over knobs E and F, drawn as the stock delay page draws its filter: the HPF corner 0.4 px a
   step in from the left (here 3/8, the box being a little narrower), the LPF corner as far again past it, 45 degree
   slopes and a dotted line down from each corner; an LPF corner past the right edge is not drawn. */
static void fbox(u16*fx){
  for(int x=20;x<=70;x++) for(int y=38;y<=58;y++) pxc(x,y);
  hl(22,68,40); hl(22,68,56); for(int y=41;y<=55;y++){ px(21,y); px(69,y); }
  int h=22+((fx[4]*3+1024)>>11), l=h+((fx[5]*3+1024)>>11);       /* HPF at +8, LPF at +10: 8.8, 3/8 px a step */
  if(l>68) l=69;
  for(int x=h;x<l&&x<=68;x++) px(x,46);
  if(h>22){ for(int i=1;i<=9;i++) if(h-i>=22) px(h-i,46+i); for(int y=42;y<=54;y+=2) px(h,y); }
  if(l<=68){ px(l,46); for(int i=1;i<=9;i++) if(l+i<=68) px(l+i,46+i); for(int y=42;y<=54;y+=2) px(l,y); } }
/* RESO's box on the FLTR page (0.21): a resonant peak under the value in place of the bar, at RESO's pitch along the
   box (200 Hz left, 4 kHz right); OFF is a flat line */
static void rbox(void){ int bx=47, by=14, c=cget();
  for(int x=bx+1;x<=bx+21;x++) for(int y=by+8;y<=by+14;y++) pxc(x,y);
  int xp= c? bx+4+(c-1)*14/126 : -100;
  static const u8 BELL[4]={4,3,1,0};                              /* the peak's height, out from its centre */
  int py=-1;
  for(int x=bx+2;x<=bx+20;x++){ int dx=x-xp; if(dx<0) dx=-dx; int y=by+13-(dx<4? BELL[dx] : 0);
    if(py<0) py=y;
    for(int yy= y<py? y : py; yy<=(y<py? py : y); yy++) px(x,yy);  /* one line, joined column to column */
    if(y!=py) px(x,y); py=y; } }
/* the LFO page (0.23): told by the MID box letter and knob D's stock DEST label; the DEST box shows the delay's
   parameter, and knob D picks it (lfo.h) */
static const unsigned char LFS[20]={31,17,17,14,0,31,21,21,17,0,18,21,21,9,0,1,31,1,0,0};
static int lfopage(const unsigned*w){ if(!ccl_box(w,CCL_G)) return 0;
  for(int i=0;i<20;i++) if((w[(CCX(3)+i)*2]&0x1fu)!=LFS[i]) return 0; return 1; }
static void lfodraw(void){ unsigned*w=(unsigned*)fb; lfoon=lfopage(w); if(!lfoon) return;
  int bx=99, by=14; for(int x=bx-1;x<=bx+23;x++) for(int y=by-3;y<=by+17;y++) pxc(x,y);
  hl(bx+1,bx+21,by-1); hl(bx+1,bx+21,by+15); for(int y=by;y<=by+14;y++){ px(bx,y); px(bx+22,y); }
  const char*n=LDN[lfo_dest()]; int l=0; while(n[l]) l++;
  if(l*6-1<=19) t57(bx+11-(l*6-1)/2,by+4,n); else t35(bx+11-(l*4-1)/2,by+5,n); }
static void ccvvals(void){ u8*k=KITP; if(!k){ ccvon=0; return; } u16*fx=(u16*)(k+0x530+34); char v[8][6]; int pos[8];
  for(int j=0;j<8;j++) sval(j,fx,v[j],&pos[j]);
  ccvon=ccv_draw(fb,CCL_G,CCN,v,pos);
  if(ccvon){ fbox(fx); rbox(); } }
static void ccsvals(void){ u8*k=KITP; if(!k) return; u16*fx=(u16*)(k+0x530+34); char v[8][6]; int pos[8];
  for(int j=0;j<8;j++) sval(8+j,fx,v[j],&pos[j]);
  ccson=ccs_draw(fb,CCL_G,CSN,v,pos); }
void dp_draw(void*bmp,void*ctrl){ (void)bmp; (void)ctrl; fb=FB; if(!fb) return;
  if(!pg2){ ccvvals(); ccsvals(); lfodraw(); }                     /* the FX track's pages, drawn as boxes; the LFO page's DEST */
  if(!pg2 && (ccvon||ccson) && bit(B_FRZ)){ int x0=124-w35("FREEZE");   /* FREEZE on (YES): a tag in the title bar */
    for(int y=0;y<=9;y++) for(int x=x0-2;x<128;x++) pxc(x,y); t35(x0,2,"FREEZE"); }
  if(pg2){ p1vis=0; draw2(); return; }
  p1vis=onp&&ondly(); if(p1vis&&sget(S_GRID)) draw1(); }        /* opened with FUNC+FLTR and still showing */
