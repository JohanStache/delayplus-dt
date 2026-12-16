/* THROW (MUTE+ 0.4 sets it, INPUT on TRIG 2/2 of tracks 15/16): the FX track's input opens only on its trigs. A trig
   that fires (its conditions and probability passed) opens it for the trig's LEN (its own LEN, or the track's), then
   it closes; fxm_in fades it in and out over ~5 ms, and MUTE+'s ring-out type decides the tail each time it closes.
   INF stays open. Kept in the pattern: bit 0 (the delay) or 1 (the reverb) of track 9's flag word, which nothing else
   uses (the live-play stubs keep those bits out of trig flags). OS 1.54: a MIDI track's LEN is at +0x381 of its 911
   bytes, a step's own at +192+step (255: the track's); 0-30 are 1/16 step apart from 0.125, each 16 after that twice
   the last, 126 is 128 steps, 127 INF. */
#define THR_P  (*(u8**)0x4199ec38)
#define THR_T  (*(volatile int*)0x4020df10)                        /* the tempo, BPM x 120 */
static volatile int thr_on, thr_left;                             /* samples the input stays open; -1: INF */
static int thr_closed(void){ return thr_on && thr_left==0; }
static void thr_read(void){ u8*p=THR_P; thr_on= p? (*(volatile u16*)(p+911*8+0x382)>>(FXT-14))&1 : 0; }
static int thr_q16(int idx){ if(idx>=127) return -1; if(idx<=30) return 2+idx;  /* LEN in 1/16 steps */
  int b=(idx-31)>>4, r=((idx-31)&15)+1; return (32<<b)+r*(2<<b); }
static void thr_fire(int step){ u8*p=THR_P; if(!p) return;
  int idx=p[911*FXT+192+(step&63)]; if(idx==255) idx=p[911*FXT+0x381];
  int q=thr_q16(idx); if(q<0){ thr_left=-1; return; }
  int t=THR_T; if(t<2400) t=2400;
  int n=(q*(54000000/t))/10; thr_left= n>0? n : 1; }               /* 1/16 step = 5,400,000 / (BPM x 120) samples */
static void thr_block(void){ int l=thr_left; if(l>0){ l-=32; thr_left= l>0? l : 0; } }
