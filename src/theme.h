/* Design tokens for RoozPod.
 *
 * Colours follow Apple's semantic system colours (grouped backgrounds, labels,
 * separators, fills). The only seasonal element is the accent colour, which
 * follows the local Solar Hijri season: green in spring, amber in summer,
 * orange in autumn and blue in winter. */
#ifndef ROOZPOD_THEME_H
#define ROOZPOD_THEME_H
#include <stdbool.h>
#include "core.h"

typedef struct {
 int paper;     /* window background (systemGroupedBackground) */
 int card;      /* grouped cell background */
 int ink;       /* label */
 int muted;     /* secondaryLabel */
 int faint;     /* tertiaryLabel */
 int edge;      /* separator */
 int well;      /* control fill: segmented track, plain buttons, fields */
 int raised;    /* selected segment */
 int off;       /* switch track when off */
 int accent;    /* seasonal tint */
 int tint;      /* accent at low opacity over card */
 int onAccent;  /* text drawn on the accent colour */
 int red;       /* holidays and destructive actions */
 int redTint;   /* red at low opacity over card */
 int knob;      /* switch knob */
 int season;    /* 0 spring, 1 summer, 2 autumn, 3 winter */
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
 /* Accessible accent variants in light mode, vivid variants in dark mode. */
 static const int light_accent[]={0x248a3d,0xa05a00,0xc93400,0x0066cc};
 static const int dark_accent[]={0x30d158,0xffd60a,0xff9f0a,0x0a84ff};
 Palette p;
 p.season=season&3;
 p.dark=dark;
 if(dark){
  p.paper=0x1c1c1e;p.card=0x2c2c2e;p.ink=0xf5f5f7;p.muted=0x98989d;p.faint=0x6c6c70;
  p.edge=0x3d3d41;p.well=0x3a3a3c;p.raised=0x636366;p.off=0x48484a;
  p.red=0xff453a;p.knob=0xffffff;
  p.accent=dark_accent[p.season];
  p.onAccent=p.season==3?0xffffff:0x1c1c1e;
 }else{
  p.paper=0xf2f2f7;p.card=0xffffff;p.ink=0x1d1d1f;p.muted=0x6e6e73;p.faint=0xaeaeb2;
  p.edge=0xe3e3e8;p.well=0xe9e9ee;p.raised=0xffffff;p.off=0xe5e5ea;
  p.red=0xd70015;p.knob=0xffffff;
  p.accent=light_accent[p.season];
  p.onAccent=0xffffff;
 }
 p.tint=mix_color(p.card,p.accent,dark?.24f:.13f);
 p.redTint=mix_color(p.card,p.red,dark?.22f:.10f);
 return p;
}

static Palette palette(bool dark){return season_palette(season_of(from_day(PERSIAN,today()).m),dark);}

/* Typography scale, in logical points. Vazirmatn is used for every role. */
enum { CAPTION=12, FOOTNOTE=13, BODY=15, HEADLINE=17, TITLE=20, LARGE=22, HERO=44 };
/* Spacing and shape scale. */
enum { MARGIN=16, INSET=14, RADIUS_CARD=12, RADIUS_CONTROL=9, ROW=44 };
#endif
