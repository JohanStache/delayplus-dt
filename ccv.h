/* The FX track's first page drawn like its second (0.18 / 0.23): tracks 15/16's FLTR page (CC VALUE 1-8 on a MIDI
   track) shows a box per knob, as the AMP page does, with the value inside, a bar under it and the name below,
   instead of the stock dials. Told by the MID box letter, not the AMP page's boxes, and at least one stock VALn label. */
static void ccv_vl(int x,int y0,int y1){ for(int y=y0;y<=y1;y++) px(x,y); }
static int ccv_draw(u8*fbp,const unsigned*sig,const char*const*nm,char vals[8][6],const int*pos){ unsigned*w=(unsigned*)fbp;
  if(!ccl_box(w,sig)||ccs_page(w)) return 0;
  { int any=0; for(int k=0;k<8;k++) if(ccl_is(w,k)){ any=1; break; } if(!any) return 0; }
  for(int k=0;k<8;k++){ int bx=21+26*(k&3), by= k<4? 14 : 41;
    for(int x=bx-1;x<=bx+23;x++) for(int y=by-3;y<=by+17;y++) ccs_clr(w,x,y);      /* the stock dial */
    hl(bx+1,bx+21,by-1); hl(bx+1,bx+21,by+15); ccv_vl(bx,by,by+14); ccv_vl(bx+22,by,by+14);   /* the box, as the AMP page's */
    const char*v=vals[k]; int n=0; while(v[n]) n++;
    if(n*6-1<=19) t57(bx+11-(n*6-1)/2,by+1,v); else t35(bx+11-(n*4-1)/2,by+2,v);
    hl(bx+3,bx+19,by+11); int xp=bx+3+pos[k]*15/127; for(int y=by+9;y<=by+13;y++) hl(xp,xp+1,y);
    { int x0=CCX(k)-2, y= k<4? 32 : 59;                           /* the name, over the VALn label */
      for(int x=x0;x<x0+24;x++) w[x*2]&= k<4? ~0x1fu : 0x07ffffffu;
      int c=33+26*(k&3); ccl_t(c-(ccl_w(nm[k])+1)/2+1,y,nm[k]); } }
  return 1; }
