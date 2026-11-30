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
#include <math.h>

static int with_alpha(int rgb,int a){if(a<=0)a=1;if(a>=255)return rgb&0xffffff;return (int)(((unsigned)a<<24)|((unsigned)rgb&0xffffff));}
static int opacity_of(int color){unsigned a=((unsigned)color>>24)&255;return a?(int)a:255;}

#define THEME_SEASON_ID 0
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
 int theme;      /* THEME_SEASON … THEME_NEON */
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
 p.season=season&3;p.dark=dark;p.theme=THEME_SEASON_ID;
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

/* ---------- themes ---------- */
/* Seasons (the original), Minimal, Glass, Starry Night (after Van Gogh),
   Meadow (after Studio Ghibli's skies), YoRHa (after NieR:Automata) and
   Neon (after Vice City's sunsets). Each changes the colours here and, in
   design.h, the backdrop and the panels. */
enum { THEME_SEASON, THEME_MINIMAL, THEME_GLASS, THEME_STARRY, THEME_MEADOW, THEME_YORHA, THEME_NEON, THEME_VICE, THEME_COUNT };   /* NEON is «رترو» */
static int ui_theme;   /* the chosen theme, set by the backend */
/* Contrast between two colours, 1 to 21, as WCAG measures it. */
static double channel_light(int c){double v=c/255.0;return v<=.04045?v/12.92:pow((v+.055)/1.055,2.4);}
static double luminance(int rgb){return .2126*channel_light((rgb>>16)&255)+.7152*channel_light((rgb>>8)&255)+.0722*channel_light(rgb&255);}
static double contrast_ratio(int a,int b){double x=luminance(a&0xffffff),y=luminance(b&0xffffff);return x>y?(x+.05)/(y+.05):(y+.05)/(x+.05);}
/* A colour with an opacity (top byte, 0 opaque) laid over another. */
static int layer_over(int top,int under){unsigned op=((unsigned)top>>24)&255;return op?mix_color(under&0xffffff,top&0xffffff,op/255.f):top&0xffffff;}
/* `fg` moved toward `toward` in small steps until it reaches `min` against both backgrounds. */
static int readable(int fg,int bg1,int bg2,int toward,double min){
 int c=fg&0xffffff;
 for(int k=1;k<=20&&(contrast_ratio(c,bg1)<min||contrast_ratio(c,bg2)<min);k++)c=mix_color(fg&0xffffff,toward,k*.05f);
 return c;
}
static Palette theme_palette(int theme,int season,bool dark){
 Palette p=season_palette(season,dark);p.theme=theme<0||theme>=THEME_COUNT?0:theme;
 #define SET(paper_,ink_,muted_,faint_,accent_,on_) do{p.paper=paper_;p.ink=ink_;p.muted=muted_;p.faint=faint_;p.accent=accent_;p.onAccent=on_;}while(0)
 switch(p.theme){
 case THEME_MINIMAL:   /* a particular white and black, with a deep red */
  if(dark){SET(0x1c1c1e,0xf2f1ee,0xa09e9b,0x67655f,0xd0504c,0x1c1c1e);p.glass=with_alpha(0x2a2a2d,245);p.glassEdge=with_alpha(0xffffff,22);p.glassThin=with_alpha(0xffffff,14);p.raised=with_alpha(0xffffff,30);p.edge=with_alpha(0xffffff,18);p.red=0xe0605a;}
  else{SET(0xf5f3ef,0x121212,0x5c5b58,0x9e9c98,0x8c1c1c,0xf5f3ef);p.glass=with_alpha(0xffffff,250);p.glassEdge=with_alpha(0x000000,26);p.glassThin=with_alpha(0x000000,10);p.raised=0xffffff;p.edge=with_alpha(0x000000,20);p.red=0x8c1c1c;}
  p.shade=0x000000;p.spot=with_alpha(dark?0xffffff:0x000000,dark?10:6);p.fieldAlpha=0;break;
 case THEME_GLASS:     /* clear frosted glass over an aurora */
  if(dark){SET(0x0a0f1e,0xf1f4ff,0xa7b0cc,0x6c7594,0x8ea6ff,0x0a0f1e);p.glass=with_alpha(0xffffff,24);p.glassEdge=with_alpha(0xffffff,70);p.glassThin=with_alpha(0xffffff,20);p.raised=with_alpha(0xffffff,46);p.edge=with_alpha(0xffffff,26);}
  else{SET(0xe9eef8,0x1b2033,0x5d6581,0x9aa1b8,0x3d5afe,0xffffff);p.glass=with_alpha(0xffffff,92);p.glassEdge=with_alpha(0xffffff,235);p.glassThin=with_alpha(0xffffff,90);p.raised=with_alpha(0xffffff,210);p.edge=with_alpha(0x1b2033,20);}
  p.fieldAlpha=dark?170:150;p.spot=with_alpha(0xffffff,dark?40:150);break;
 case THEME_STARRY:    /* Van Gogh's night: deep blues, gold */
  if(dark){SET(0x0d1d47,0xf4ecd2,0xb6b9cf,0x7c84a8,0xf2c94c,0x0d1d47);p.glass=with_alpha(0x0f2257,228);p.glassEdge=with_alpha(0xf2c94c,70);p.glassThin=with_alpha(0x102660,222);p.raised=with_alpha(0x2f4f96,240);p.edge=with_alpha(0xf4ecd2,24);p.red=0xff8a6b;}
  else{SET(0xe6edf7,0x1c2a4a,0x51607f,0x8f9ab3,0x2c5aa0,0xffffff);p.glass=with_alpha(0xf8fbff,205);p.glassEdge=with_alpha(0xffffff,230);p.glassThin=with_alpha(0xffffff,140);p.raised=0xffffff;p.edge=with_alpha(0x1c2a4a,22);}
  break;
 case THEME_MEADOW:    /* a summer sky over green hills */
  if(dark){SET(0x10283a,0xeef4e6,0xaebfb0,0x748a7c,0xb9e07a,0x10283a);p.glass=with_alpha(0x15344a,228);p.glassEdge=with_alpha(0xffffff,40);p.glassThin=with_alpha(0x163a52,222);p.raised=with_alpha(0x2b5878,240);p.edge=with_alpha(0xffffff,22);}
  else{SET(0xeef7fb,0x26352b,0x5b6b5e,0x9aa89b,0x3f8a3b,0xffffff);p.glass=with_alpha(0xfffdf6,215);p.glassEdge=with_alpha(0xffffff,240);p.glassThin=with_alpha(0xffffff,215);p.raised=0xffffff;p.edge=with_alpha(0x26352b,22);}
  break;
 case THEME_YORHA:     /* khaki and dark brown, square panels */
  if(dark){SET(0x2a2924,0xdcd7c0,0x9d9884,0x6b675a,0xdcd7c0,0x2a2924);p.glass=with_alpha(0x34322c,235);p.glassEdge=with_alpha(0xdcd7c0,90);p.glassThin=with_alpha(0xdcd7c0,20);p.raised=with_alpha(0xdcd7c0,50);p.edge=with_alpha(0xdcd7c0,40);p.red=0xd2765f;}
  else{SET(0xd3ceb8,0x4b483f,0x6f6b5d,0x9a9584,0x4b483f,0xd3ceb8);p.glass=with_alpha(0xdcd8c4,235);p.glassEdge=with_alpha(0x4b483f,110);p.glassThin=with_alpha(0x4b483f,22);p.raised=with_alpha(0xe8e4d2,255);p.edge=with_alpha(0x4b483f,50);p.red=0xa34a3b;}
  p.shade=0x000000;p.fieldAlpha=0;p.spot=with_alpha(dark?0xdcd7c0:0x4b483f,14);p.off=with_alpha(p.ink,50);p.knob=p.paper;break;
 case THEME_NEON:      /* a Miami sunset: magenta, violet, cyan */
  if(dark){SET(0x140a2e,0xfbf1ff,0xc7b3dc,0x8a79a6,0xff4fa3,0x140a2e);p.glass=with_alpha(0x1d0f3d,205);p.glassEdge=with_alpha(0xff4fa3,150);p.glassThin=with_alpha(0xffffff,22);p.raised=with_alpha(0xffffff,40);p.edge=with_alpha(0xff4fa3,50);p.red=0xff6b6b;}
  else{SET(0xffe9f3,0x2a1240,0x6d4c86,0xa58db8,0xd81b7a,0xffffff);p.glass=with_alpha(0xffffff,228);p.glassEdge=with_alpha(0xff4fa3,170);p.glassThin=with_alpha(0xffffff,150);p.raised=0xffffff;p.edge=with_alpha(0x2a1240,26);}
 break;
 case THEME_VICE:      /* after GTA VI: Miami pastels by day, pink and turquoise neon by night */
  if(dark){SET(0x120c26,0xfff1f6,0xc8b6d0,0x8a7896,0xff5f9e,0x120c26);p.glass=with_alpha(0x2a1a46,212);p.glassEdge=with_alpha(0xffb08a,120);p.glassThin=with_alpha(0x2a1a46,205);p.raised=with_alpha(0x4a3070,240);p.edge=with_alpha(0xffb08a,40);p.red=0xff7a7a;}
  else{SET(0xfff4ec,0x2a1838,0x6e5a74,0xa898a8,0xe0336d,0xffffff);p.glass=with_alpha(0xffffff,230);p.glassEdge=with_alpha(0xff7ab0,170);p.glassThin=with_alpha(0xffffff,210);p.raised=0xffffff;p.edge=with_alpha(0x2a1838,24);}
  break;
 }
 #undef SET
 /* Readable in every theme (WCAG AA, as the ui-design rules ask): text colours are moved toward the ink,
    keeping their hue, until they stand out enough from both the page and a card on it. */
 {int card=layer_over(p.glass,p.paper);
  p.muted=readable(p.muted,p.paper,card,p.ink,4.5);
  p.accent=readable(p.accent,p.paper,card,p.ink,4.5);
  p.red=readable(p.red,p.paper,card,p.ink,4.5);
  p.faint=readable(p.faint,p.paper,card,p.ink,3.0);
  if(contrast_ratio(p.onAccent,p.accent)<4.5)p.onAccent=contrast_ratio(0xffffff,p.accent)>=contrast_ratio(p.paper,p.accent)?0xffffff:p.paper;}
 p.tint=with_alpha(p.accent,dark?60:40);p.redTint=with_alpha(p.red,dark?50:30);
 return p;
}
/* Corner radii: YoRHa's panels are square. */
static int radius_of(Palette p,int r){return p.theme==THEME_YORHA?(r>3?2:r):r;}
static Palette palette(bool dark){return theme_palette(ui_theme,season_of(from_day(PERSIAN,today()).m),dark);}

/* Typography: weights for type(). Text is Vazirmatn; SERIF selects Doran Bold for headings. */
enum { REGULAR=0, BOLD=1, SERIF=2 };
enum { CAPTION=12, FOOTNOTE=13, BODY=15, HEADLINE=17, TITLE=20, LARGE=24, HERO=44 };
/* Spacing and shape. */
enum { MARGIN=16, INSET=14, RADIUS_CARD=18, RADIUS_CONTROL=11, ROW=44 };
#endif
