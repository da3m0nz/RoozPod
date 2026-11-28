#ifndef ROOZPOD_SEASONS
#define ROOZPOD_SEASONS
#include <stdint.h>
#include <stdlib.h>
#include <math.h>
typedef struct {int paper,card,ink,muted,edge,accent,tint,off,disabled,start,middle,end,mark,onAccent;bool dark;} Palette;
/* The month belongs to the local Solar Hijri date, including at Nowruz. */
static Palette seasonal_palette(int month,bool dark){
 static const Palette light[]={
  {0xf0f7f2,0xfcfffc,0x103e32,0x3e6455,0xcddfd4,0x086650,0xc6edd7,0xb8cbc0,0x65786d,0x85d9b3,0xbcebcf,0xe0f3bb,0x146348,0xffffff,0},
  {0xfaf7eb,0xfffdf6,0x44360c,0x695a30,0xe5ddbe,0x786000,0xf9e99d,0xd0c8ab,0x7c735b,0xe9c249,0xffe38a,0xf4efac,0x715918,0xffffff,0},
  {0xfcf4ed,0xfffcf8,0x462b23,0x795547,0xead7ca,0x994627,0xffdfbf,0xd4c1b5,0x856e62,0xfa985d,0xffc090,0xffdeb1,0x904126,0xffffff,0},
  {0xf0f5fc,0xfbfdff,0x1e3652,0x47617c,0xd3deed,0x345e9a,0xd3e7ff,0xbac9db,0x6a7a90,0x8cb5f0,0xaccff7,0xcce6f9,0x304f84,0xffffff,0}
 };
 static const Palette night[]={
  {0x111e1c,0x1a2c28,0xe4f6eb,0xb0c9bb,0x324740,0x80dbb0,0x284c3c,0x41544b,0x99ab9f,0x164438,0x235c48,0x304f37,0xc4f5d9,0x102d21,1},
  {0x201d13,0x2e2a1a,0xfff4ca,0xd5c9a0,0x48412a,0xf1d567,0x504529,0x5d553c,0xb5a988,0x4b3b10,0x63511f,0x53552b,0xffe899,0x312b0d,1},
  {0x251a18,0x34251f,0xffeee0,0xdec0ad,0x50382d,0xffb187,0x583927,0x615044,0xb9a191,0x512e24,0x75402b,0x684733,0xffcaab,0x381c10,1},
  {0x161f30,0x202d42,0xecf5ff,0xb7cce4,0x36475d,0x9dc9ff,0x314965,0x485870,0xa0aec0,0x213555,0x324d75,0x2d5367,0xc7e6ff,0x152c46,1}
 };
 int season=month>=1&&month<=12?(month-1)/3:0;return dark?night[season]:light[season];
}
static Palette palette(bool dark){return seasonal_palette(from_day(PERSIAN,today()).m,dark);}
static int mix_color(int a,int b,float t){
 if(t<0)t=0;if(t>1)t=1;int color=0;for(int k=0;k<24;k+=8){int u=(a>>k)&255,v=(b>>k)&255;color|=(int)(u+(v-u)*t+.5f)<<k;}return color;
}
static void image_pixels(Canvas*,Box,const uint32_t*,int,int);
static void seasonal_surface(Canvas*c,Box b,Palette p){
 /* Two surfaces are retained: a compact title bar and the currently visible day card. */
 typedef struct {uint32_t *pixels;int w,h,tone;} Surface;
 static Surface cache[2];Surface *s=&cache[b.h==87?0:1];
 if(!s->pixels || s->w!=b.w || s->h!=b.h || s->tone!=p.start){
  free(s->pixels);s->pixels=(uint32_t*)malloc((size_t)b.w*b.h*4);if(!s->pixels){fill(c,b,0,p.middle);return;}
  s->w=b.w;s->h=b.h;s->tone=p.start;
  for(int y=0;y<b.h;y++)for(int x=0;x<b.w;x++){
   float u=x/(float)b.w,v=y/(float)b.h,t=.72f*u+.28f*(1-v);
   int col=t<.52f?mix_color(p.start,p.middle,t/.52f):mix_color(p.middle,p.end,(t-.52f)/.48f);
   /* Grazing light across offset glass sheets, confined to the left edge. */
   float q=u-.37f*v*v+.16f*v,light=0;
   for(int i=0;i<3;i++){float dist=q-(-.17f+i*.105f);if(dist<0&&dist>-.125f)light+=(1+dist/.125f)*.10f;
    if(fabsf(dist)<.0022f)light+=.18f;}
   col=mix_color(col,0xffffff,light);s->pixels[y*b.w+x]=0xff000000u|(unsigned)col;
  }
 }
 image_pixels(c,b,s->pixels,s->w,s->h);
}
#endif
