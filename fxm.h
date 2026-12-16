/* FX track mute: muting the FX track (any mute: FUNC+trig, mute mode) stops new sound going into the effect. What is in
   it already rings out: the echoes and the tail are left alone. The input fades over 8 blocks (~5 ms), so no click.
   The firmware keeps the mutes as a mask, bit n for track n+1; this is its copy next to the audio engine (OS 1.54). */
#define MUTES (*(volatile unsigned short*)0x80001966)
#include "thr.h"
static int fxm_g=4096, fxm_buf[64];
static int *fxm_in(int *in){
  thr_block();
  int tgt= ((MUTES>>FXT)&1)||thr_closed()? 0 : 4096, g0=fxm_g;   /* muted, or THROW closed */
  if(g0==4096 && tgt==4096) return in;                     /* not muted: the stock input, untouched */
  int g1= tgt>g0? (g0+512>tgt? tgt : g0+512) : (g0-512<tgt? tgt : g0-512); fxm_g=g1;
  if(!g0 && !g1){ for(int i=0;i<64;i++) fxm_buf[i]=0; return fxm_buf; }
  for(int i=0;i<32;i++){ int g=g0+(((g1-g0)*i)>>5);       /* a ramp across the block's 32 frames */
    fxm_buf[2*i]=(in[2*i]>>12)*g; fxm_buf[2*i+1]=(in[2*i+1]>>12)*g; }
  return fxm_buf; }
