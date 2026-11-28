/* Design tokens for RoozPod, shared with the YoRHa Software family.
 *
 * A warm paper base (never pure white or black), soft colour fields painted
 * behind frosted glass panels, Doran for headings and Vazirmatn for
 * everything else. The colour fields and the accent follow the local Solar
 * Hijri season.
 *
 * Colours are 0xRRGGBB, or 0xAARRGGBB with AA as opacity (AA = 0 is opaque). */
#ifndef ROOZPOD_THEME_H
#define ROOZPOD_THEME_H
#include <stdbool.h>
#include "core.h"

static int with_alpha(int rgb,int a){if(a<=0)a=1;if(a>=255)return rgb&0xffffff;return (int)(((unsigned)a<<24)|((unsigned)rgb&0xffffff));}
static int opacity_of(int color){unsigned a=((unsigned)color>>24)&255;return a?(int)a:255;}

typedef struct {
 int paper;      /* window base */
 int ink;        /* primary text */
 int muted;      /* secondary text */
 int faint;      /* tertiary text */
 int glass;      /* frosted panel fill (translucent) */
 int glassEdge;  /* panel border highlight (translucent) */
 int glassThin;  /* controls, fields (translucent) */
 int raised;     /* selected segment (translucent) */
 int edge;       /* separators (translucent) */
 int shade;      /* panel shadow colour */
 int spot;       /* light under the pointer (translucent) */
 int off;        /* switch track when off (translucent) */
 int accent,tint,onAccent,red,redTint,knob;
 int field[2];   /* backdrop colour fields */
 int fieldAlpha;
 int season;     /* 0 spring, 1 summer, 2 autumn, 3 winter */
 bool dark;
} Palette;

static int mix_color(int a,int b,float t){
 if(t<0)t=0;
 if(t>1)t=1;
 int color=0;
 for(int k=0;k<24;k+=8){
  int u=(a>>k)&255,v=(b>>k)&255;
  color|=(int)(u+(v-u)*t+.5f)<<k;
 }
 return color;
}

static int season_of(int month){return month>=1&&month<=12?(month-1)/3:0;}

static Palette season_palette(int season,bool dark){
 /* spring: sage and blossom; summer: wheat and sun; autumn: terracotta and
    peach (YoRHa's own); winter: slate blue and frost. */
 static const int light_accent[]={0x3d7f55,0x9a6a12,0xc4623f,0x3f6ea6};
 static const int dark_accent[]={0x86cf9f,0xe7bb5a,0xe0896a,0x93b9ec};
 static const int fields[4][2]={{0x8fd3a4,0xf2c6d8},{0xf6cf72,0xf3a76b},{0xf09a6c,0xf5cf8e},{0x93bdf0,0xc6b9ee}};
 Palette p;
 p.season=season&3;p.dark=dark;
 p.field[0]=fields[p.season][0];p.field[1]=fields[p.season][1];
 if(dark){
  p.paper=0x1f1e1c;p.ink=0xede9e1;p.muted=0xa39d94;p.faint=0x6f6a63;
  p.glass=with_alpha(0x302e2b,140);p.glassEdge=with_alpha(0xffffff,26);p.glassThin=with_alpha(0xffffff,18);
  p.raised=with_alpha(0xffffff,36);p.edge=with_alpha(0xffffff,22);p.shade=0x000000;p.spot=with_alpha(0xffffff,30);
  p.off=with_alpha(0xffffff,40);p.red=0xef8070;p.knob=0xf4f1ea;p.fieldAlpha=80;
  p.accent=dark_accent[p.season];p.onAccent=0x1f1e1c;
 }else{
  p.paper=0xf4f1ea;p.ink=0x2b2824;p.muted=0x7a7369;p.faint=0xafa89e;
  p.glass=with_alpha(0xffffff,133);p.glassEdge=with_alpha(0xffffff,190);p.glassThin=with_alpha(0xffffff,105);
  p.raised=with_alpha(0xffffff,215);p.edge=with_alpha(0x2b2824,24);p.shade=0x46321e;p.spot=with_alpha(0xffffff,150);
  p.off=with_alpha(0x2b2824,36);p.red=0xc0432f;p.knob=0xfffdf8;p.fieldAlpha=125;
  p.accent=light_accent[p.season];p.onAccent=0xfffdf8;
 }
 p.tint=with_alpha(p.accent,dark?60:40);
 p.redTint=with_alpha(p.red,dark?50:30);
 return p;
}

static Palette palette(bool dark){return season_palette(season_of(from_day(PERSIAN,today()).m),dark);}

/* Typography: weights for type(). Text is Vazirmatn; SERIF selects Doran Bold for headings. */
enum { REGULAR=0, BOLD=1, SERIF=2 };
enum { CAPTION=12, FOOTNOTE=13, BODY=15, HEADLINE=17, TITLE=20, LARGE=24, HERO=44 };
/* Spacing and shape. */
enum { MARGIN=16, INSET=14, RADIUS_CARD=18, RADIUS_CONTROL=11, ROW=44 };
#endif
