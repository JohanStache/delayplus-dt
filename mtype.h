/* MUTE+'s mute types for this FX track (MUTE+ sets them; without it they stay RING): read with the settings from the
   FX track's flag word, bits 8 and 11 the type, 12 and 13 the time. RING: fxm_in alone (the input cut). SHORT: the
   output and what goes round fade away over TIME. LAST (the delay): what goes round is cut, so one more repeat.
   KILL: the output fades out in 8 blocks (~5 ms) and the tail is cleared. Unmuted, all of it comes back in 8 blocks. */
enum { MT_RING, MT_SHORT, MT_LAST, MT_KILL };
static int mtyp, mtim, menv=16384, mlg, mdead, mlast=16384;
static void mread(void){ u8*p=*(u8**)0x4199ec38; if(!p){ mtyp=mtim=0; return; }
  int v=*(volatile u16*)(p+911*FXT+0x382); mtyp=((v>>8)&1)|(((v>>11)&1)<<1); mtim=(v>>12)&3; thr_read(); }
static int mmuted(void){ return ((MUTES>>FXT)&1)||thr_closed(); }   /* muted, or THROW closed: the ring-out type */
static const u16 MF16[16]={16384,15899,15429,14972,14529,14099,13682,13277,12884,12503,12133,11774,11425,11087,10759,10441};
/* this block's envelope, Q14, from e0 to the new menv */
static void mstep(int *e0){ *e0=menv; int m=mmuted();
  if(m && mtyp==MT_SHORT){ int t=*(volatile int*)0x4020df10; if(t<2400) t=2400;
    int n=(10800000/t)<<mtim; if(n<1) n=1;                          /* blocks in 1/4, 1/2, 1 bar, 2 bars */
    mlg+=(10<<16)/n;                                                 /* -60 dB (2^-10) over TIME */
    if(mlg>=(10<<16)){ menv=0; mdead=1; } else menv=(16384>>(mlg>>16))*MF16[(mlg>>12)&15]>>14; }
  else if(m && mtyp==MT_KILL){ menv-=2048; if(menv<=0){ menv=0; mdead=1; } }
  else { mlg=0; mdead=0; if(menv<16384){ menv+=2048; if(menv>16384) menv=16384; } } }
/* a ramp across the block's 32 frames, e0 to e1 (Q14) */
static void mramp(int *b,int e0,int e1){ if(e0==16384&&e1==16384) return; int st=(e1-e0)>>5, g=e0;
  if(!e0&&!e1){ for(int i=0;i<64;i++) b[i]=0; return; }
  for(int i=0;i<64;i+=2){ b[i]=(b[i]>>14)*g; b[i+1]=(b[i+1]>>14)*g; g+=st; } }
