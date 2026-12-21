/* The FX track's second page: tracks 15/16's AMP page (CC SELECT 1-8 on a MIDI track) shows what SEL1..8 drive, with
   each box holding the setting's value instead of a CC's name. Told by the MID box letter, the boxes' outline and at
   least one stock SELn label. Generated from OS 1.54 frames. */
static const unsigned char CCS_LAB[8][20]={
  {0,18,21,21,9,0,31,21,21,17,0,31,16,16,0,18,31,16,0,0},
  {18,21,21,9,0,31,21,21,17,0,31,16,16,0,25,21,21,18,0,0},
  {18,21,21,9,0,31,21,21,17,0,31,16,16,0,17,21,21,10,0,0},
  {18,21,21,9,0,31,21,21,17,0,31,16,16,0,7,4,4,31,0,0},
  {18,21,21,9,0,31,21,21,17,0,31,16,16,0,23,21,21,9,0,0},
  {18,21,21,9,0,31,21,21,17,0,31,16,16,0,14,21,21,9,0,0},
  {18,21,21,9,0,31,21,21,17,0,31,16,16,0,1,25,5,3,0,0},
  {18,21,21,9,0,31,21,21,17,0,31,16,16,0,10,21,21,10,0,0}};
static int ccs_is(const unsigned*w,int k){ int x0=CCX(k);
  for(int i=0;i<20;i++){ unsigned v=w[(x0+i)*2]; v= k<4? v&0x1fu : v>>27; if(v!=CCS_LAB[k][i]) return 0; } return 1; }
static int ccs_px(const unsigned*w,int x,int y){ y=63-y; return (w[x*2+(y>>5)]>>(31-(y&31)))&1; }
static int ccs_page(const unsigned*w){ for(int x=22;x<=42;x++) if(!ccs_px(w,x,13)) return 0;          /* box A's top edge */
  for(int y=14;y<=28;y++) if(!ccs_px(w,21,y)||!ccs_px(w,43,y)) return 0;                                  /* and its sides */
  for(int k=0;k<8;k++) if(ccs_is(w,k)) return 1; return 0; }
static void ccs_clr(unsigned*w,int x,int y){ y=63-y; w[x*2+(y>>5)]&=~(0x80000000u>>(y&31)); }
/* names over the SELn labels, and each box's inside: the value's text and a bar (pos 0..127) */
static int ccs_draw(u8*fbp,const unsigned*sig,const char*const*nm,char vals[8][6],const int*pos){ unsigned*w=(unsigned*)fbp;   /* 1: the page is showing */
  if(!ccl_box(w,sig)||!ccs_page(w)) return 0;
  for(int k=0;k<8;k++){ int bx=21+26*(k&3), by= k<4? 14 : 41;
    for(int x=bx+1;x<=bx+21;x++) for(int y=by;y<=by+14;y++) ccs_clr(w,x,y);
    if(!nm[k][0]) for(int x=bx-2;x<=bx+24;x++) for(int y=by-2;y<=by+16;y++) ccs_clr(w,x,y);   /* an empty knob: no box either */
    if(!nm[k][0]){ int x0=CCX(k)-2; for(int x=x0;x<x0+24;x++) w[x*2]&= k<4? ~0x1fu : 0x07ffffffu; continue; }   /* an empty knob */
    const char*v=vals[k]; int n=0; while(v[n]) n++;
    if(n*6-1<=19) t57(bx+11-(n*6-1)/2,by+1,v); else t35(bx+11-(n*4-1)/2,by+2,v);   /* the small font when it would not fit */
    hl(bx+3,bx+19,by+11); int xp=bx+3+pos[k]*15/127; for(int y=by+9;y<=by+13;y++) hl(xp,xp+1,y);
    { int x0=CCX(k)-2, y= k<4? 32 : 59;                           /* the name, always: not the CC number the firmware flashes there */
      for(int x=x0;x<x0+24;x++) w[x*2]&= k<4? ~0x1fu : 0x07ffffffu;
      int c=33+26*(k&3); ccl_t(c-(ccl_w(nm[k])+1)/2+1,y,nm[k]); } }
  return 1; }
