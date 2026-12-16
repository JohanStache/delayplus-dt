/* LFO (DELAY+ 0.23, VERB+ 0.26): the FX track's own LFO page (SPD MULT FADE DEST / WAVE PHAS MODE DEPTH) moves the
   effect's parameters instead of a CC. DEST lists the effect's parameters (the mod's LFO_NAMES); the choice is kept
   in the low byte of the firmware's DEST value, whose whole part stays 0 (none), so the stock MIDI LFO stays idle and
   asks for no confirm. Every knob locks and live-records as usual. OS 1.54: a MIDI track's LFO page is 8 u16 (8.8)
   in the kit at LFO_KIT, in knob order; its locks are slots 1-8 (params 52, 60, 54, 55, 56, 57, 58, 59).
   SPD -64..63 (64 = 0), MULT 0-11 BPM 1..2K (12-23 the same at 120 BPM), FADE -64..63 (in / out), WAVE TRI SINE SQR
   SAW EXP RMP RND, PHAS 0-127, MODE FREE TRIG HOLD ONE HALF, DEPTH -64..63. A cycle takes 2048 / (SPD x MULT) steps,
   as on the stock LFO. The output is added to the parameter's value (its knob, or its lock playing): DEPTH 63 swings
   it half the range each way (+-63 on a 0-127 knob), as the stock LFO does. Runs once a block. */
static volatile int lfolk[8]={-1,-1,-1,-1,-1,-1,-1,-1};           /* the LFO page's locks playing now (8.8), or -1 */
static volatile int lfo_trig;                                     /* a trig fired on the FX track */
static unsigned lfo_ph, lfo_prog, lfo_seed=0x1234567u; static int lfo_rnd, lfo_env=65536, lfo_go=1, lfo_hold, lfo_held;
static int lfo_kv(int i){ int v=lfolk[i]; if(v>=0) return v; u8*k=*(u8**)0x800019ac; return k? *(volatile u16*)(k+LFO_KIT+2*i) : 0; }
static int lfo_dest(void){ int v=lfolk[3]; if(v<0){ u8*k=*(u8**)0x800019ac; v= k? *(volatile u16*)(k+LFO_KIT+6) : 0; }
  if(v>>8) return 0; v&=0xff; return v<LFO_ND? v : 0; }           /* 0: none */
static void lfo_lockrow(u8*p,int st,int trg){ for(int i=0;i<8;i++){ u8*a=p+0x38F0+FXT*6965+(st*54+1+i)*2;
  int v=(a[0]<<8)|a[1]; if(v!=0xffff) lfolk[i]=v; else if(trg) lfolk[i]=-1; } }
static int lfo_wave(int w,unsigned p){ int x=p>>16;
  switch(w){
  case 0: return x<16384? x*2 : x<49152? 65536-2*x : 2*x-131072;   /* TRI, from 0 up */
  case 1: return SINT[x>>8];                                       /* SINE */
  case 2: return x<32768? 32767 : -32767;                          /* SQR */
  case 3: return 32767-x;                                          /* SAW, falling */
  case 4: { int f=65535-x; f=(f*f)>>16; f=(f*f)>>16; return f>>1; } /* EXP, 1 falling to 0 */
  case 5: return x>>1;                                             /* RMP, 0 rising to 1 */
  default: return lfo_rnd; } }                                     /* RND: a new value each cycle */
/* this block's LFO, Q15 x DEPTH: -32768..32767 at DEPTH 63; 0 with no DEST */
static int lfo_block(void){
  if(!lfo_dest()){ lfo_trig=0; return 0; }
  int spd=(lfo_kv(0)>>8)-64, mu=lfo_kv(1)>>8, fade=(lfo_kv(2)>>8)-64, wv=lfo_kv(4)>>8, phs=lfo_kv(5)>>8,
      md=lfo_kv(6)>>8, dep=lfo_kv(7)-0x4000;
  if(wv>6) wv=6; if(mu>23) mu=23;
  int t= mu<12? *(volatile int*)0x4020df10 : 14400; if(t<2400) t=2400;   /* the dotted MULTs run at 120 BPM */
  unsigned k=((unsigned)t*50902u)>>16;                            /* 2^26 / 86,400,000 x tempo: a step's phase */
  int a= spd<0? -spd : spd; unsigned inc=k*(unsigned)a*(1u<<(mu%12));   /* one cycle in 2048 / (SPD x MULT) steps */
  if(lfo_trig){ lfo_trig=0;
    if(md==1||md>=3){ lfo_ph=(unsigned)phs<<25; lfo_go=1; lfo_prog=0; }        /* TRIG ONE HALF: back to PHAS */
    if(md==2){ lfo_hold=1; lfo_held=lfo_wave(wv,lfo_ph); }         /* HOLD: the value at the trig */
    lfo_env= fade<0? 0 : 65536; }
  unsigned p0=lfo_ph;
  if(lfo_go){ if(spd<0) lfo_ph-=inc; else lfo_ph+=inc;
    if((spd>=0&&lfo_ph<p0)||(spd<0&&lfo_ph>p0)){ lfo_seed=lfo_seed*1664525u+1013904223u; lfo_rnd=(int)(lfo_seed>>16)-32768; }
    if(md>=3){ unsigned st=(unsigned)phs<<25, lim= md==3? 0xffffffffu : 0x80000000u;   /* ONE: a cycle, HALF: half, then stop */
      if(lfo_prog>lim-inc){ lfo_go=0; lfo_ph= spd>=0? st+lim : st-lim; } else lfo_prog+=inc; } }
  if(fade){ int fs=(int)((inc>>12)*(unsigned)(fade<0? -fade : fade))>>8; if(fs<1) fs=1;   /* 16/|FADE| cycles */
    if(fade<0){ lfo_env+=fs; if(lfo_env>65536) lfo_env=65536; } else { lfo_env-=fs; if(lfo_env<0) lfo_env=0; } }
  else lfo_env=65536;
  int w= md==2&&lfo_hold? lfo_held : lfo_wave(wv,lfo_ph);
  w=(w*(lfo_env>>1))>>15;
  return (w*dep)>>14; }                                            /* DEPTH 8.8: 64 x 256 = 1 */
/* a value, lo..hi, moved by the LFO: at full depth it swings half the range each way, as the stock LFO does */
static int lfo_mv(int v,int o,int lo,int hi){ v+=(o*(hi-lo))>>16; return v<lo? lo : v>hi? hi : v; }
