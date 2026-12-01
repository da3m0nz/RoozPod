/* Shared drawing vocabulary. Geometry is in logical points; each backend
 * provides fill, stroke, type, image_pixels and pixel_density. */
#ifndef ROOZPOD_DESIGN
#define ROOZPOD_DESIGN
#include "core.h"
#include <string.h>
#include <stdio.h>
#include <stdbool.h>
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include "theme.h"
#include "raster.h"
#include "version.h"
#include "weather.h"
#include "weather_icons.h"

enum { WIDTH=440, CONTENT=WIDTH-2*MARGIN };
enum { LEADING, CENTER, TRAILING, JUSTIFIED };
typedef struct {int x,y,w,h;} Box;
typedef struct Canvas Canvas;
static void fill(Canvas*,Box,int radius,int rgb);
static void stroke(Canvas*,int,int,int,int,int rgb,int width);
/* A one-point border just inside a rounded rectangle. */
static void rim(Canvas*,Box,int radius,int rgb);
static int pixel_density(Canvas*);
/* Soft radial light centred on (cx,cy), clipped to a rounded rectangle; with
   `ring` only the border of that rectangle is lit. */
static void glow(Canvas*,Box clip,int radius,int cx,int cy,int reach,int rgb,bool ring);
static void image_pixels(Canvas*,Box,const uint32_t*,int,int);
static int type(Canvas*,Box,const char*,int size,int weight,int rgb,int align,bool wrap);
static int text_width(Canvas*,const char*,int size,int weight);   /* one line, in points */
static void clip_begin(Canvas*,Box);   /* drawing stays inside the box until clip_end */
static void clip_end(Canvas*);
static Box box(int x,int y,int w,int h){return (Box){x,y,w,h};}
static bool inside(Box b,int x,int y){return x>=b.x&&y>=b.y&&x<b.x+b.w&&y<b.y+b.h;}

/* ---------- theme art ---------- */
/* Each theme's backdrop has a still layer, painted once per size in device pixels
   and kept, and a moving layer drawn over a copy of it for each frame. Where
   nothing moves (the hover card, notices, the theme thumbnails) both are shown
   at time 0. */
static float art_time=-1;   /* seconds into the motion of the next backdrop drawn; below 0 it stays still */
static uint32_t art_seed;
static float art_rand(void){art_seed=art_seed*1664525u+1013904223u;return (float)((art_seed>>8)&0xffff)/65535.f;}
static void art_fill(Raster *r,int rgb){for(int i=0;i<r->w*r->h;i++)r->px[i]=(uint32_t)rgb&0xffffff;}
/* The paper laid over a theme's art so text stays easy to read; moving parts are drawn through it. */
static int art_paper;static float art_mist;
static int art_tone(int rgb){return (int)(((unsigned)rgb&0xff000000u)|(unsigned)mix_color(rgb&0xffffff,art_paper,art_mist));}
/* A vertical gradient through three colours, the middle one at `mid` (0..1). */
static void art_gradient(Raster *r,int top,int middle,int bottom,float mid){
 for(int y=0;y<r->h;y++){float t=(float)y/(r->h>1?r->h-1:1);
  int col=t<mid?mix_color(top,middle,t/mid):mix_color(middle,bottom,(t-mid)/(1-mid));
  for(int x=0;x<r->w;x++)r->px[y*r->w+x]=(uint32_t)col;}
}
/* A soft round light, strongest at its centre. */
static void art_glow(Raster *r,float cx,float cy,float radius,int rgb,float strength){
 int x0=(int)(cx-radius*1.6f),x1=(int)(cx+radius*1.6f),y0=(int)(cy-radius*1.6f),y1=(int)(cy+radius*1.6f);
 if(x0<0)x0=0;if(y0<0)y0=0;if(x1>r->w)x1=r->w;if(y1>r->h)y1=r->h;
 for(int y=y0;y<y1;y++)for(int x=x0;x<x1;x++){float d=((x-cx)*(x-cx)+(y-cy)*(y-cy))/(radius*radius);
  float a=strength*expf(-2.6f*d);if(a>.003f)raster_blend(r,x,y,rgb,a);}
}
static void art_disc(Raster *r,float cx,float cy,float radius,int rgb){raster_round_rect(r,cx-radius,cy-radius,2*radius,2*radius,radius,rgb);}
static void art_veil(Raster *r,int paper,float amount){
 if(amount<=0)return;
 for(int i=0;i<r->w*r->h;i++)r->px[i]=(uint32_t)mix_color((int)(r->px[i]&0xffffff),paper,amount);
}
static void art_grain(Raster *r,int amount){
 for(int i=0;i<r->w*r->h;i++){int n=(int)(art_rand()*2*amount)-amount;uint32_t c=r->px[i];int out=0;
  for(int k=0;k<24;k+=8){int v=(int)((c>>k)&255)+n;out|=(v<0?0:v>255?255:v)<<k;}r->px[i]=(uint32_t)out;}
}
/* A soft blur over part of the raster: three box passes each way, `radius` pixels. */
static void art_blur_area(Raster *r,int x0,int y0,int x1,int y1,int radius){
 if(x0<0)x0=0;if(y0<0)y0=0;if(x1>r->w)x1=r->w;if(y1>r->h)y1=r->h;
 int W=x1-x0,H=y1-y0;if(radius<1||W<2||H<2)return;int n=W>H?W:H;
 uint32_t *line=(uint32_t*)malloc((size_t)n*4);if(!line)return;
 for(int pass=0;pass<3;pass++)for(int dir=0;dir<2;dir++){
  int count=dir?W:H,len=dir?H:W;size_t step=dir?(size_t)r->w:1;
  for(int k=0;k<count;k++){uint32_t *p=dir?r->px+(size_t)y0*r->w+x0+k:r->px+(size_t)(y0+k)*r->w+x0;
   for(int i=0;i<len;i++)line[i]=p[i*step];
   unsigned sr=0,sg=0,sb=0;int span=2*radius+1;
   for(int i=-radius;i<=radius;i++){uint32_t c=line[i<0?0:i>=len?len-1:i];sr+=(c>>16)&255;sg+=(c>>8)&255;sb+=c&255;}
   for(int i=0;i<len;i++){p[i*step]=((sr/span)<<16)|((sg/span)<<8)|(sb/span);
    uint32_t out=line[i-radius<0?0:i-radius],in=line[i+radius+1>=len?len-1:i+radius+1];
    sr+=((in>>16)&255)-((out>>16)&255);sg+=((in>>8)&255)-((out>>8)&255);sb+=(in&255)-(out&255);}}}
 free(line);
}
static void art_blur(Raster *r,int radius){art_blur_area(r,0,0,r->w,r->h,radius);}
/* The same light blur on every picture theme, so their art reads as a backdrop. */
static int art_soft(float u){return (int)(2*u+.5f);}
/* Smooth noise, 0..1, that changes slowly when `t` runs. */
static float art_hash(int x,int y){uint32_t h=(uint32_t)x*374761393u+(uint32_t)y*668265263u;h=(h^(h>>13))*1274126177u;h^=h>>16;return (float)(h&0xffff)/65535.f;}
static float art_noise(float x,float y){
 float fx=floorf(x),fy=floorf(y),tx=x-fx,ty=y-fy;int xi=(int)fx,yi=(int)fy;tx=tx*tx*(3-2*tx);ty=ty*ty*(3-2*ty);
 float a=art_hash(xi,yi),b=art_hash(xi+1,yi),c=art_hash(xi,yi+1),d=art_hash(xi+1,yi+1);
 return a+(b-a)*tx+(c-a)*ty+(a-b-c+d)*tx*ty;
}
static float art_fbm(float x,float y){return .55f*art_noise(x,y)+.3f*art_noise(2.03f*x+17.1f,2.03f*y+9.2f)+.15f*art_noise(4.1f*x+31.7f,4.1f*y+3.3f);}
static float art_flow(float x,float y,float t){
 float a=art_fbm(x+t*.05f,y+t*.02f),b=art_fbm(x-t*.03f+43.f,y+t*.04f+11.f),k=.5f+.5f*sinf(t*.25f);
 return a+(b-a)*k;
}
static float art_clamp(float v){return v<0?0:v>1?1:v;}
/* Light of a colour at a strength, for adding to the picture. */
static uint32_t art_light(int rgb,float a){
 if(a<=0)return 0;if(a>1)a=1;
 return ((uint32_t)(((rgb>>16)&255)*a)<<16)|((uint32_t)(((rgb>>8)&255)*a)<<8)|(uint32_t)((rgb&255)*a);
}
/* A coarse picture, one sample every `step` device pixels, for soft fields that move:
   filled per sample, then spread smoothly over the raster. */
typedef struct {uint32_t *px;int w,h;float step;} Coarse;
static Coarse art_coarse(Raster *r,float step){
 static uint32_t *buf;static size_t cap;
 Coarse c={0,(int)(r->w/step)+2,(int)(r->h/step)+2,step};size_t n=(size_t)c.w*c.h;
 if(n>cap){free(buf);buf=(uint32_t*)malloc(n*4);cap=buf?n:0;}
 c.px=buf;if(!buf)c.w=c.h=0;return c;
}
/* Replaces the raster with the coarse picture, or with `add` adds it as light; `grain`
   scatters film grain. Soft fields are worked out once per `block` square of pixels. */
static void art_spread(Raster *r,Coarse c,bool add,int grain,int block){
 if(!c.px)return;if(block<1)block=1;
 static int *cols;static uint32_t *weights;static int cap;
 int bw=(r->w+block-1)/block;
 if(bw>cap){free(cols);free(weights);cols=(int*)malloc(bw*sizeof(int));weights=(uint32_t*)malloc(bw*4);cap=cols&&weights?bw:0;if(!cap)return;}
 for(int bx=0;bx<bw;bx++){float f=(bx*block+.5f*(block-1))/c.step;int i=(int)f;if(i>c.w-2)i=c.w-2;cols[bx]=i;uint32_t w=(uint32_t)((f-i)*256);weights[bx]=w>256?256:w;}
 #define ART_MIX(a,b,w) (((((a)&0xff00ffu)*(256-(w))+((b)&0xff00ffu)*(w))>>8&0xff00ffu)|((((a)&0xff00u)*(256-(w))+((b)&0xff00u)*(w))>>8&0xff00u))
 for(int y0=0;y0<r->h;y0+=block){
  float f=(y0+.5f*(block-1))/c.step;int j=(int)f;if(j>c.h-2)j=c.h-2;uint32_t wy=(uint32_t)((f-j)*256);if(wy>256)wy=256;
  const uint32_t *r0=c.px+(size_t)j*c.w,*r1=r0+c.w;int rows=r->h-y0<block?r->h-y0:block;
  for(int bx=0;bx<bw;bx++){
   int i=cols[bx];uint32_t wx=weights[bx];
   uint32_t top=ART_MIX(r0[i],r0[i+1],wx),bottom=ART_MIX(r1[i],r1[i+1],wx),v=ART_MIX(top,bottom,wy);
   if(add&&!v)continue;
   int n=0;if(grain){uint32_t h=((uint32_t)bx*73856093u^(uint32_t)y0*19349663u)*2654435761u;n=(int)(((h>>24)*(uint32_t)(2*grain+1))>>8)-grain;}
   int x0=bx*block,cols_n=r->w-x0<block?r->w-x0:block;
   uint32_t grained=v;   /* the grain, added to or taken from each channel without overflow */
   if(n>0){uint32_t k=(uint32_t)n*0x010101u,rb=(v&0xff00ffu)+(k&0xff00ffu),g=(v&0xff00u)+(k&0xff00u);
    if(rb&0x100u)rb|=0xffu;if(rb&0x1000000u)rb|=0xff0000u;if(g&0x10000u)g|=0xff00u;grained=(rb&0xff00ffu)|(g&0xff00u);}
   else if(n<0){uint32_t inv=~v&0xffffffu,k=(uint32_t)(-n)*0x010101u,rb=(inv&0xff00ffu)+(k&0xff00ffu),g=(inv&0xff00u)+(k&0xff00u);
    if(rb&0x100u)rb|=0xffu;if(rb&0x1000000u)rb|=0xff0000u;if(g&0x10000u)g|=0xff00u;grained=~((rb&0xff00ffu)|(g&0xff00u))&0xffffffu;}
   for(int yy=0;yy<rows;yy++){uint32_t *out=r->px+(size_t)(y0+yy)*r->w+x0;
    for(int xx=0;xx<cols_n;xx++){
     if(add){uint32_t o=out[xx],sum=(o&0xff00ffu)+(v&0xff00ffu),g=(o&0xff00u)+(v&0xff00u);
      if(sum&0x100u)sum|=0xffu;if(sum&0x1000000u)sum|=0xff0000u;if(g&0x10000u)g|=0xff00u;out[xx]=(sum&0xff00ffu)|(g&0xff00u);}
     else out[xx]=grained;}}
  }
 }
 #undef ART_MIX
}
/* Brush strokes that follow swirling currents, as in The Starry Night. */
static void art_swirls(Raster *r,float u,float x0,float y0,float x1,float y1,const int *colors,int ncolors,int count,float length){
 static const float vortex[][3]={{.64f,.20f,.20f},{.30f,.34f,.14f},{.80f,.46f,.10f}};
 for(int n=0;n<count;n++){
  float x=(x0+(x1-x0)*art_rand())*r->w,y=(y0+(y1-y0)*art_rand())*r->h;
  int col=colors[(int)(art_rand()*ncolors)%ncolors];
  for(int k=0;k<8;k++){
   float vx=1,vy=.35f*sinf(y/r->h*9+x/r->w*4);
   for(int v=0;v<3;v++){float dx=x/r->w-vortex[v][0],dy=(y/r->h-vortex[v][1])*.5f,d=sqrtf(dx*dx+dy*dy)+.02f,w=vortex[v][2]/d;vx+=-dy/d*w*2.2f;vy+=dx/d*w*2.2f;}
   float m=sqrtf(vx*vx+vy*vy);vx/=m;vy/=m;
   float nx=x+vx*length*u,ny=y+vy*length*u;
   raster_line(r,x,y,nx,ny,1.5f*u,with_alpha(col,190));x=nx;y=ny;
  }
 }
}
static void art_cypress(Raster *r,float u,float base_x,float base_y,float height,int rgb){
 for(int k=0;k<36;k++){float t=k/35.f,w=(1-t)*(1-t*.3f)*24*u+2*u,y=base_y-t*height,x=base_x+sinf(t*9)*4*u;
  raster_round_rect(r,x-w/2,y-14*u,w,28*u,w/2,rgb);}
}
static void art_palm(Raster *r,float u,float bx,float by,float h,float lean,int rgb){
 float x=bx,y=by;
 for(int k=0;k<24;k++){float t=k/23.f,nx=bx+lean*h*t*t,ny=by-h*t;raster_line(r,x,y,nx,ny,(7-4*t)*u,rgb);x=nx;y=ny;}
 for(int f=0;f<8;f++){float a=-2.9f+f*.75f,len=h*.42f,px=x,py=y;
  for(int k=1;k<=10;k++){float t=k/10.f,qx=x+cosf(a)*len*t,qy=y+sinf(a)*len*t+len*.55f*t*t;raster_line(r,px,py,qx,qy,(3.2f-2*t)*u,rgb);px=qx;py=qy;}}
}
/* A cumulus cloud of overlapping discs, with a shaded underside. */
static void art_cloud(Raster *r,float cx,float cy,float s,int shade,int white,uint32_t seed){
 art_seed=seed;
 for(int pass=0;pass<2;pass++)for(int k=0;k<12;k++){float a=k/12.f*3.14159f,rx=cx+cosf(a)*46*s*(k%2?1:.7f),ry=cy-sinf(a)*18*s,rad=(14+art_rand()*12)*s;
  art_disc(r,rx+(pass?0:3*s),ry+(pass?0:6*s),rad,pass?white:shade);}
 raster_round_rect(r,cx-50*s,cy-4*s,100*s,22*s,11*s,white);
}
/* A streak of light with a fading tail, from (x,y) back along (dx,dy). */
static void art_streak(Raster *r,float x,float y,float dx,float dy,float length,float width,int rgb,float strength){
 for(int k=0;k<10;k++){float a=k/10.f,b=(k+1)/10.f;
  raster_line(r,x-dx*length*a,y-dy*length*a,x-dx*length*b,y-dy*length*b,width*(1-a*.6f),with_alpha(rgb,(int)(255*strength*(1-a))));}
}
/* How much paper is laid over each theme's art. */
static float theme_mist(Palette p){
 switch(p.theme){
 case THEME_STARRY:return p.dark?.6f:.4f;
 case THEME_MEADOW:return p.dark?.45f:.28f;
 case THEME_NEON:return p.dark?.18f:.26f;
 case THEME_VICE:return p.dark?.2f:.25f;
 default:return 0;
 }
}
/* stage 0 paints the still layer; stage 1 the moving one over it, `t` seconds in. */
static void paint_art(Raster *r,Palette p,float u,int stage,float t){
 int W=r->w,H=r->h;art_seed=1234567u+p.theme*7919u+p.dark*31u+stage*104729u;
 art_paper=p.paper;art_mist=theme_mist(p);
 if(!stage)art_fill(r,p.paper);
 switch(p.theme){
 case THEME_MINIMAL:   /* a dot grid stirred by two ripples that cross */
  if(!stage){art_fill(r,p.paper);return;}
  {float gap=18*u,ax=W*(.2f+.06f*sinf(t*.1f)),ay=H*.2f,bx=W*.82f,by=H*(.8f+.04f*sinf(t*.13f));
   for(float y=gap*.5f;y<H;y+=gap)for(float x=gap*.5f;x<W;x+=gap){
    float d1=sqrtf((x-ax)*(x-ax)+(y-ay)*(y-ay))/u,d2=sqrtf((x-bx)*(x-bx)+(y-by)*(y-by))/u;
    float h=.5f*(sinf(d1*.09f-t*1.4f)+sinf(d2*.075f-t*1.1f));
    art_disc(r,x,y,(.85f+.55f*h)*u,with_alpha(p.muted,(int)((p.dark?85:75)+(p.dark?65:55)*h)));}}
  return;
 case THEME_GLASS:{   /* clouds of colour drifting under film grain */
  if(!stage)return;
  static const int light[]={0x7fd1ff,0xb59cff,0xff9ec7,0x8cf5d2},deep[]={0x2b6cff,0x8a2be2,0xff3d8b,0x00c2a8};
  static const float spot[][3]={{.12f,.08f,.62f},{.92f,.32f,.55f},{.18f,.70f,.62f},{.86f,.96f,.60f}};
  float cx[4],cy[4],rad[4];
  for(int k=0;k<4;k++){cx[k]=(spot[k][0]+.14f*sinf(t*(.11f+.03f*k)+k*1.7f))*W;cy[k]=spot[k][1]*H+.12f*W*cosf(t*(.09f+.02f*k)+k);
   rad[k]=spot[k][2]*W*(1+.08f*sinf(t*.2f+k));}
  Coarse c=art_coarse(r,5*u);
  for(int j=0;j<c.h;j++)for(int i=0;i<c.w;i++){float x=i*c.step,y=j*c.step;int col=p.paper;
   for(int k=0;k<4;k++){float d=((x-cx[k])*(x-cx[k])+(y-cy[k])*(y-cy[k]))/(rad[k]*rad[k]);
    float a=(p.dark?.62f:.85f)*expf(-2.6f*d);if(a>.003f)col=mix_color(col,p.dark?deep[k]:light[k],a);}
   c.px[j*c.w+i]=(uint32_t)col;}
  art_spread(r,c,false,2,(int)u);
  return;}
 case THEME_STARRY:
  if(p.dark){
   if(!stage){
    art_gradient(r,0x0a1838,0x15306b,0x0f2452,.55f);
    static const int blues[]={0x2a56a8,0x3f74c9,0x6fa0e0,0x1b3b7a,0x5a8ad6,0xc9dbf2};
    art_swirls(r,u,0,0,1,.8f,blues,6,W*H/(int)(230*u*u),3.2f);
    art_glow(r,.9f*W,.035f*H,26*u,0xf8d84a,.45f);art_disc(r,.9f*W,.035f*H,13*u,0xf8d84a);art_disc(r,.9f*W+5*u,.035f*H-4*u,12*u,0x10265a);
    for(int k=0;k<W;k+=(int)u){float x=(float)k/W,hy=H*(.88f-.05f*sinf(x*7));for(int y=(int)hy;y<H;y++)raster_blend(r,k,y,0x0c1a3a,.95f);}
    for(int w=0;w<26;w++){float wx=(.35f+.6f*art_rand())*W,wy=H*(.9f+.07f*art_rand());raster_round_rect(r,wx,wy,3*u,3*u,u,0xf6d55c);}
    art_cypress(r,u,.12f*W,(float)H,.55f*H,0x07130e);
    art_blur(r,art_soft(u));art_veil(r,p.paper,art_mist);return;}
   /* Stars that breathe, small ones twinkling, and now and then a shooting star. */
   art_seed=4242u;
   for(int s=0;s<6;s++){float sx=(.06f+.82f*art_rand())*W,sy=(.16f+.36f*art_rand())*H,ph=art_rand()*6.28f,b=.75f+.25f*sinf(t*1.3f+ph);
    art_glow(r,sx,sy,18*u*(.85f+.2f*b),art_tone(0xf6d55c),.26f*b);art_disc(r,sx,sy,2.4f*u,art_tone(0xfffbe0));}
   for(int s=0;s<50;s++){float x=art_rand()*W,y=art_rand()*.6f*H,ph=art_rand()*6.28f,sp=.8f+art_rand()*2,a=.5f+.5f*sinf(t*sp+ph);
    if(a>.2f)art_glow(r,x,y,(1.2f+.8f*a)*u,art_tone(0xfffbe0),.8f*a);}
   {float period=7.f,phase=fmodf(t,period)/1.1f;int n=(int)(t/period);
    if(phase<1){float x0=(.35f+.55f*art_hash(n,7))*W,y0=(.04f+.22f*art_hash(n,11))*H,dx=-.86f,dy=.5f,go=phase*.5f*W;
     float len=70*u*(phase<.2f?phase/.2f:1),fade=phase>.8f?(1-phase)/.2f:1;
     art_streak(r,x0+dx*go,y0+dy*go,dx,dy,len,4*u,art_tone(0xfff6d8),.25f*fade);art_streak(r,x0+dx*go,y0+dy*go,dx,dy,len,1.8f*u,art_tone(0xfff6d8),.8f*fade);}}
  }else{
   if(!stage){
    art_gradient(r,0xb9d1f2,0xdbe7f8,0xe9c85a,.66f);
    static const int sky[]={0x9fbfe9,0xbcd3f2,0x7da7e0,0xe9f1fb,0x6b98d8};
    art_swirls(r,u,0,0,1,.62f,sky,5,W*H/(int)(170*u*u),3.f);
    static const int wheat[]={0xe8c14f,0xd49a2e,0xf1d77a,0xc9892a};
    for(int n=0;n<W*H/(int)(260*u*u);n++){float x=art_rand()*W,y=(.66f+.34f*art_rand())*H,a=-1.3f+art_rand()*.5f;
     raster_line(r,x,y,x+cosf(a)*9*u,y+sinf(a)*9*u,1.6f*u,with_alpha(wheat[n%4],200));}
    art_glow(r,.2f*W,.1f*H,46*u,0xffe066,.7f);art_disc(r,.2f*W,.1f*H,18*u,0xffe680);
    art_cypress(r,u,.88f*W,(float)H,.5f*H,0x1f3b2a);
    art_blur(r,art_soft(u));art_veil(r,p.paper,art_mist);return;}
   /* Rings of light leaving the sun, and gusts of wind running through the wheat. */
   for(int k=0;k<3;k++){float f=fmodf(k/3.f+t*.08f,1),rr=(20+40*f)*u;
    raster_outline(r,.2f*W-rr,.1f*H-rr,2*rr,2*rr,rr,1.6f*u,with_alpha(art_tone(0xf3c94a),(int)(190*(1-f)*(f<.15f?f/.15f:1))));}
   art_blur_area(r,(int)(.2f*W-64*u),(int)(.1f*H-64*u),(int)(.2f*W+64*u),(int)(.1f*H+64*u),art_soft(u));
   Coarse c=art_coarse(r,5*u);float front=fmodf(t*.11f,1.7f)-.35f;
   for(int j=0;j<c.h;j++)for(int i=0;i<c.w;i++){float x=i*c.step/W,y=j*c.step/H;uint32_t v=0;
    if(y>.6f){float g=x-front+(y-.66f)*.9f,a=expf(-g*g/.03f)*art_clamp((y-.6f)/.1f)*(.5f+.5f*art_noise(x*14-t*.8f,y*20));
     v=art_light(0xfff0b0,a*.13f*(1-art_mist));}
    c.px[j*c.w+i]=v;}
   art_spread(r,c,true,0,(int)u);
  }
  return;
 case THEME_MEADOW:{
  static const float cloud[][3]={{.2f,.05f,.8f},{.62f,.025f,.55f},{.1f,.6f,.9f},{.85f,.66f,.75f}};
  int shade=p.dark?0x223f52:0xd6e4ef,white=p.dark?0x35596e:0xffffff;
  if(!stage){
   if(p.dark){
    art_gradient(r,0x0a1e30,0x163d55,0x1d4a60,.55f);
    for(int s=0;s<120;s++){float sx=art_rand()*W,sy=art_rand()*.6f*H;art_disc(r,sx,sy,(.6f+art_rand())*u,with_alpha(0xffffff,120+(int)(art_rand()*120)));}
   }else art_gradient(r,0x5fb6ea,0xa9dcf5,0xdff3fb,.5f);
   for(int c=2;c<4;c++)art_cloud(r,cloud[c][0]*W,cloud[c][1]*H,cloud[c][2]*u,shade,white,77u+c);
   static const int light[]={0xa7d276,0x7fb85b,0x5e9a43},deep[]={0x1f3d2c,0x183324,0x122a1c};
   for(int layer=0;layer<3;layer++){float base=(.74f+layer*.08f)*H,amp=(18-layer*4)*u,freq=2.f+layer*1.3f;
    for(int x=0;x<W;x++){int top=(int)(base+amp*sinf((float)x/W*freq*3.14159f+layer));for(int y=top<0?0:top;y<H;y++)r->px[y*W+x]=(uint32_t)(p.dark?deep[layer]:light[layer]);}}
   if(!p.dark)for(int f=0;f<90;f++){static const int petals[]={0xffffff,0xffe066,0xff9ec7};float fx=art_rand()*W,fy=(.86f+.14f*art_rand())*H;art_disc(r,fx,fy,1.7f*u,petals[f%3]);}
   art_blur(r,art_soft(u));art_veil(r,p.paper,art_mist);return;}
  /* High clouds drifting across. */
  for(int c=0;c<2;c++){float s=cloud[c][2]*u,span=W+130*s,x=fmodf(cloud[c][0]*W+65*s+t*(c?2.2f:3.f)*u,span)-65*s;
   art_cloud(r,x,cloud[c][1]*H,s,art_tone(shade),art_tone(white),77u+c);
   art_blur_area(r,(int)(x-80*s),(int)(cloud[c][1]*H-60*s),(int)(x+80*s),(int)(cloud[c][1]*H+40*s),art_soft(u));}
  Coarse c=art_coarse(r,4*u);
  if(p.dark){   /* curtains of the northern lights, and fireflies */
   for(int j=0;j<c.h;j++)for(int i=0;i<c.w;i++){float x=i*c.step/W,y=j*c.step/H;uint32_t v=0;
    if(y<.62f){float mid=.2f+.06f*sinf(x*4.6f+t*.32f)+.025f*sinf(x*12.f-t*.55f),d=(y-mid)/.06f;
     float shape=d>0?expf(-d*d*2.5f):expf(-d*d*.22f),rays=.45f+.55f*art_noise(x*30+t*.3f,t*.12f),band=.55f+.45f*sinf(x*3.3f-t*.21f);
     float a=shape*rays*band*.5f*(1-art_mist);
     v=art_light(mix_color(0x46f5a0,0x9d7bff,art_clamp(-d*.18f)),a);}
    c.px[j*c.w+i]=v;}
   art_spread(r,c,true,0,(int)u);
   art_seed=9001u;
   for(int f=0;f<34;f++){float fx=art_rand()*W,fy=(.6f+.38f*art_rand())*H,ph=art_rand()*6.28f,sp=.6f+art_rand();
    fx+=sinf(t*.3f*sp+ph)*10*u;fy+=cosf(t*.23f*sp+ph*1.3f)*7*u;float a=.35f+.65f*(.5f+.5f*sinf(t*1.6f*sp+ph));
    art_glow(r,fx,fy,7*u,art_tone(0xd9f27a),.7f*a);art_disc(r,fx,fy,1.4f*u,with_alpha(art_tone(0xf4ffb0),(int)(255*a)));}
  }else{   /* patches of sunlight that swell and dim, as through leaves */
   for(int j=0;j<c.h;j++)for(int i=0;i<c.w;i++){float x=i*c.step,y=j*c.step,yy=y/H;
    float n=art_flow(x/(60*u),y/(60*u),t*.7f),a=art_clamp((n-.5f)*4.5f)*.2f*art_clamp((yy-.66f)/.1f);
    c.px[j*c.w+i]=art_light(0xfff2c0,a*(1-art_mist));}
   art_spread(r,c,true,0,(int)u);
  }
  return;}
 case THEME_YORHA:{
  int ink=p.ink,step=(int)(12*u);
  if(!stage){
   art_fill(r,p.paper);art_grain(r,4);
   for(int y=0;y<H;y+=step)for(int x=0;x<W;x++)raster_blend(r,x,y,ink,y%(step*4)?.05f:.11f);
   for(int x=0;x<W;x+=step)for(int y=0;y<H;y++)raster_blend(r,x,y,ink,x%(step*4)?.05f:.11f);
   for(int k=-H;k<W;k+=(int)(7*u))raster_line(r,(float)k,0,(float)k+14*u,14*u,u,with_alpha(ink,40));   /* hatching along the top */
   for(int m=0;m<10;m++){float mx=(.1f+.8f*art_rand())*W,my=(.1f+.8f*art_rand())*H;raster_round_rect(r,mx,my,4*u,4*u,0,with_alpha(ink,90));}
   return;}
  /* Drifting clouds of tone drawn as small squares, and beams running along the grid. */
  float cell=6*u;
  for(float y=0;y<H;y+=cell)for(float x=0;x<W;x+=cell){
   float n=art_flow(x/(80*u),y/(80*u),t*.6f),s=art_clamp((n-.52f)*3.4f);
   if(s>.08f){float side=s*cell*.6f;raster_round_rect(r,x+(cell-side)/2,y+(cell-side)/2,side,side,0,with_alpha(ink,p.dark?44:38));}}
  int major=step*4;
  for(int k=0;k<4;k++){float period=6.f,f=fmodf(t+k*1.6f,period)/period;int n=(int)((t+k*1.6f)/period);
   bool across=k%2==0;int lines=(across?H:W)/major;if(lines<1)continue;
   float at=(float)(major*(1+(int)(art_hash(n,k)*(lines-1)))),len=(across?W:H),tail=90*u,head=-tail+f*(len+2*tail);
   if(across)art_streak(r,head,at,1,0,tail,1.6f*u,ink,.55f);else art_streak(r,at,head,0,1,tail,1.6f*u,ink,.55f);}
  return;}
 case THEME_NEON:{   /* softly blurred, as through a haze */
  float horizon=.64f*H,sx=.5f*W;int line=p.dark?0x2de2e6:0xff4fa3;
  if(!stage){
   if(p.dark)art_gradient(r,0x120827,0x4a1460,0xff5e7e,.64f);else art_gradient(r,0xa98bff,0xff8fb8,0xffd29e,.64f);
   for(int s=0;p.dark&&s<70;s++)art_disc(r,art_rand()*W,art_rand()*.45f*H,(.6f+art_rand()*.9f)*u,with_alpha(0xffffff,150));
   /* The sun, striped in its lower half. */
   float sy=horizon,sr=.3f*W;
   art_glow(r,sx,sy-sr*.3f,sr*1.3f,p.dark?0xff3d8b:0xff6fae,.45f);
   for(int y=(int)(sy-sr);y<(int)sy;y++){if(y<0)continue;float f=(y-(sy-sr))/sr;
    if(f>.45f&&fmodf((sy-y)/u,(1-f)*22+4)<(f-.45f)*9)continue;
    int col=mix_color(0xffe27a,0xff3d8b,f);float half=sqrtf(fmaxf(0,sr*sr-(sy-y)*(sy-y)));
    for(int x=(int)(sx-half);x<(int)(sx+half);x++)if(x>=0&&x<W)r->px[y*W+x]=(uint32_t)col;}
   /* The floor: a neon grid running to the horizon. */
   for(int y=(int)horizon;y<H;y++)for(int x=0;x<W;x++)r->px[y*W+x]=(uint32_t)(p.dark?0x12062a:0xf5d3ee);
   for(int k=-12;k<=12;k++)raster_line(r,sx,horizon,sx+k*W*.16f,(float)H,1.6f*u,with_alpha(line,150));
   art_blur(r,art_soft(u));
   art_veil(r,p.paper,art_mist);return;}
  /* The grid's crossing lines run toward the viewer, soft like the rest; a glow rides the horizon. */
  float f0=fmodf(t*.35f,1);
  for(int k=0;k<14;k++){float f=(k+f0)/13.f;if(f>1)continue;float y=horizon+(H-horizon)*powf(f,1.8f),a=art_clamp(f*6);
   raster_line(r,0,y,(float)W,y,5*u,with_alpha(art_tone(line),(int)(45*a)));
   raster_line(r,0,y,(float)W,y,2*u,with_alpha(art_tone(line),(int)(120*a)));}
  {float b=.75f+.25f*sinf(t*1.5f);raster_line(r,0,horizon,(float)W,horizon,12*u,with_alpha(art_tone(line),(int)(40*b)));raster_line(r,0,horizon,(float)W,horizon,4*u,with_alpha(art_tone(line),(int)(110*b)));}
  return;}
 case THEME_VICE:{   /* dappled light: patches of warm light that swell and dim, as through leaves, in Vice City's sunset colours */
  static const int sky_dark[]={0x1e0d36,0x3b1150,0x4f1a4c},sky_light[]={0xcfe6ff,0xffd9ec,0xffe6cc};
  static const int glow_dark[]={0xff5fa2,0xff9a6a,0xffc98a,0x5fd8e0},glow_light[]={0xff8fbf,0xffa47a,0xffd49a,0x7fd8e0};
  const int *sky=p.dark?sky_dark:sky_light,*glow=p.dark?glow_dark:glow_light;
  if(!stage)return;
  /* Pools of light: soft round lights that drift, swell and dim, and melt into each other where they meet. */
  enum { POOLS=22 };float px_[POOLS],py_[POOLS],pr[POOLS],pa[POOLS];
  art_seed=6151u;
  for(int k=0;k<POOLS;k++){float x0=art_rand(),y0=art_rand(),rad=(38+art_rand()*58)*u,ph=art_rand()*6.28f,sp=.25f+art_rand()*.35f,dr=(10+art_rand()*18)*u;
   px_[k]=x0*W+sinf(t*sp*.5f+ph)*dr;py_[k]=y0*H+cosf(t*sp*.4f+ph*1.7f)*dr;
   pr[k]=rad*(.85f+.2f*sinf(t*sp+ph*2.3f));pa[k]=.55f+.45f*sinf(t*sp*1.3f+ph);}
  Coarse c=art_coarse(r,4*u);
  for(int j=0;j<c.h;j++){float y=j*c.step,f=y/H;
   int bg=f<.5f?mix_color(sky[0],sky[1],f/.5f):mix_color(sky[1],sky[2],(f-.5f)/.5f);
   for(int i=0;i<c.w;i++){float x=i*c.step,fx=x/W,sum=0;
    for(int k=0;k<POOLS;k++){float dx=x-px_[k],dy=y-py_[k],rr=pr[k]*pr[k],d=(dx*dx+dy*dy)/rr;if(d<6)sum+=pa[k]*expf(-1.6f*d);}
    float light=art_clamp((sum-.18f)/.75f);light=light*light*(3-2*light);
    /* The light's colour moves from pink at the top to peach and gold below, with a turquoise hint at the sides. */
    int tone=f<.5f?mix_color(glow[0],glow[1],f/.5f):mix_color(glow[1],glow[2],(f-.5f)/.5f);
    tone=mix_color(tone,glow[3],art_clamp((fabsf(fx-.5f)-.3f)*2.5f)*.6f);
    int col=mix_color(bg,tone,light*(p.dark?.62f:.85f));
    c.px[j*c.w+i]=(uint32_t)mix_color(col,p.paper,art_mist);}}
  art_spread(r,c,false,p.dark?2:0,(int)u);
  return;}
 default:{   /* the seasons: two large, very soft colour fields drifting over the paper */
  if(!stage)return;
  float rr=W*1.05f,ax=W*(.08f+.1f*sinf(t*.13f)),ay=-W*.25f+W*.1f*sinf(t*.1f+1),bx=W*(1.02f-.1f*sinf(t*.11f+2)),by=H+W*.12f-W*.1f*sinf(t*.09f);
  Coarse c=art_coarse(r,8*u);
  for(int j=0;j<c.h;j++)for(int i=0;i<c.w;i++){float x=i*c.step,y=j*c.step;
   float d1=((x-ax)*(x-ax)+(y-ay)*(y-ay))/(rr*rr),d2=((x-bx)*(x-bx)+(y-by)*(y-by))/(rr*rr);
   float w1=expf(-2.4f*d1)*p.fieldAlpha/255.f,w2=expf(-2.4f*d2)*p.fieldAlpha/255.f*.85f;
   int col=mix_color(p.paper,p.field[0],w1);col=mix_color(col,p.field[1],w2);c.px[j*c.w+i]=(uint32_t)col;}
  art_spread(r,c,false,0,(int)u);
  return;}
 }
}
/* The backdrop for a palette at a size. The still layer (or, where nothing moves,
   the whole still picture) is kept for a few sizes at a time; a moving frame is
   drawn over a copy of it whenever art_time changes. */
static const uint32_t *backdrop_pixels(Canvas *c,Box b,Palette p,int *pw,int *ph){
 enum { SLOTS=12 };
 static struct {uint32_t *px;int w,h,key;} cache[SLOTS];static int next;
 bool live=art_time>=0;
 /* Painted for the height rounded up to 64 points and shown from the top, so pages of nearby
    heights share one picture: building one takes about a tenth of a second. */
 int d=pixel_density(c)>=2?2:1,w=b.w*d,h=b.h*d,hb=(b.h+63)/64*64*d,key=((p.theme*8+p.season)*2+p.dark)*2+live;*pw=w;*ph=h;
 if(w<=0||h<=0)return NULL;
 uint32_t *still=NULL;
 for(int i=0;i<SLOTS;i++)if(cache[i].px&&cache[i].w==w&&cache[i].h==hb&&cache[i].key==key)still=cache[i].px;
 if(!still){
  still=(uint32_t*)malloc((size_t)w*hb*4);if(!still)return NULL;
  Raster r={still,w,hb};paint_art(&r,p,(float)d,0,0);if(!live)paint_art(&r,p,(float)d,1,0);
  for(int i=0;i<w*hb;i++)still[i]|=0xff000000u;
  free(cache[next].px);cache[next].px=still;cache[next].w=w;cache[next].h=hb;cache[next].key=key;next=(next+1)%SLOTS;
 }
 if(!live)return still;
 static uint32_t *frame;static size_t frame_cap;static int fw,fh,fkey=-1;static float ft=-1;
 if(frame&&fw==w&&fh==hb&&fkey==key&&ft==art_time)return frame;
 if((size_t)w*hb>frame_cap){free(frame);frame=(uint32_t*)malloc((size_t)w*hb*4);frame_cap=frame?(size_t)w*hb:0;if(!frame)return still;}
 memcpy(frame,still,(size_t)w*hb*4);
 Raster r={frame,w,hb};paint_art(&r,p,(float)d,1,art_time);
 for(int i=0;i<w*h;i++)frame[i]|=0xff000000u;
 fw=w;fh=hb;fkey=key;ft=art_time;
 return frame;
}
static void backdrop(Canvas *c,Box b,Palette p){
 int w,h;const uint32_t *px=backdrop_pixels(c,b,p,&w,&h);if(!px){fill(c,b,0,p.paper);return;}
 image_pixels(c,b,px,w,h);
}
/* The top `band` points of a backdrop of size `full`, drawn again (over scrolled content). */
static void backdrop_band(Canvas *c,Box full,int band,Palette p){
 int w,h;const uint32_t *px=backdrop_pixels(c,full,p,&w,&h);if(!px){fill(c,box(0,0,full.w,band),0,p.paper);return;}
 int d=h/(full.h>0?full.h:1);if(d<1)d=1;
 image_pixels(c,box(full.x,full.y,full.w,band),px,w,band*d);
}
/* Whether a text starts in Latin script: its first letter (past digits, spaces, marks and list
   bullets) is Latin. Typed text takes its direction from it, as in Telegram. */
static bool starts_latin(const char *s){
 for(const unsigned char *u=(const unsigned char*)s;*u;u++){
  if(*u>=0xd8&&*u<=0xdb)return false;   /* Arabic script: Persian */
  if((*u|32)>='a'&&(*u|32)<='z')return true;
 }
 return false;
}
/* The reading direction type() uses: 0 from the text itself, 1 left to right, 2 right to left. */
static int text_direction;
/* Whether a text is written entirely in Latin script (an English title): it then reads from the left. */
static bool all_latin(const char *s){
 bool letter=false;
 for(const unsigned char *u=(const unsigned char*)s;*u;u++){if(*u>=0xd8&&*u<=0xdb)return false;if((*u|32)>='a'&&(*u|32)<='z')letter=true;}
 return letter;
}
/* Panels: each theme its own. */
static void glass(Canvas *c,Box b,int radius,Palette p){
 radius=radius_of(p,radius);
 switch(p.theme){
 case THEME_MINIMAL:fill(c,b,radius,p.glass);rim(c,b,radius,p.glassEdge);return;
 case THEME_YORHA:   /* square, outlined, with small marks at the corners */
  fill(c,b,radius,p.glass);rim(c,b,radius,p.glassEdge);
  fill(c,box(b.x-1,b.y-1,7,2),0,p.ink);fill(c,box(b.x-1,b.y-1,2,7),0,p.ink);
  fill(c,box(b.x+b.w-6,b.y+b.h-1,7,2),0,p.ink);fill(c,box(b.x+b.w-1,b.y+b.h-6,2,7),0,p.ink);return;
 case THEME_NEON: case THEME_VICE:   /* a neon edge that glows */
  for(int i=3;i>=1;i--)rim(c,box(b.x-i*2,b.y-i*2,b.w+i*4,b.h+i*4),radius+i*2,with_alpha(p.theme==THEME_VICE&&p.dark?0xffb08a:p.accent,p.dark?22:16));
  fill(c,b,radius,p.glass);rim(c,b,radius,p.glassEdge);return;
 case THEME_GLASS:   /* clear glass: a soft shadow, a bright top edge */
  for(int i=3;i>=1;i--)fill(c,box(b.x-i*2,b.y+i*3,b.w+i*4,b.h+i*2),radius+i*2,with_alpha(0x0a0f1e,p.dark?20:9));
  fill(c,b,radius,p.glass);fill(c,box(b.x+radius,b.y+1,b.w-2*radius,1),0,with_alpha(0xffffff,p.dark?90:230));rim(c,b,radius,p.glassEdge);return;
 default:
  for(int i=3;i>=1;i--)fill(c,box(b.x-i*2,b.y+i*3,b.w+i*4,b.h+i*2),radius+i*2,with_alpha(p.shade,p.dark?16:7));
  fill(c,b,radius,p.glass);rim(c,b,radius,p.glassEdge);
 }
}
static void glass_thin(Canvas *c,Box b,int radius,Palette p){radius=radius_of(p,radius);fill(c,b,radius,p.glassThin);rim(c,b,radius,p.glassEdge);}

static void circle(Canvas *c,int cx,int cy,int r,int rgb){fill(c,box(cx-r,cy-r,2*r,2*r),r,rgb);}
/* A weather sign from Meteocons (src/weather_icons.h), `s` points square around (cx,cy). */
static void weather_icon(Canvas *c,int cx,int cy,int s,int code,bool day,Palette p){
 (void)p;int k=weather_kind(code),i;
 bool showers=code>=80&&code<=82,drizzle=code>=51&&code<=57;
 switch(k){
 case 0:i=day?WI_CLEAR_DAY:WI_CLEAR_NIGHT;break;
 case 1:i=day?WI_PARTLY_CLOUDY_DAY:WI_PARTLY_CLOUDY_NIGHT;break;
 case 2:i=WI_OVERCAST;break;
 case 3:i=day?WI_FOG_DAY:WI_FOG_NIGHT;break;
 case 4:i=showers?(day?WI_PARTLY_CLOUDY_DAY_RAIN:WI_PARTLY_CLOUDY_NIGHT_RAIN):drizzle?WI_DRIZZLE:WI_RAIN;break;
 case 5:i=WI_SNOW;break;
 default:i=day?WI_THUNDERSTORMS_DAY_RAIN:WI_THUNDERSTORMS_NIGHT_RAIN;break;
 }
 image_pixels(c,box(cx-s/2,cy-s/2,s,s),weather_icon_pixels[i],WEATHER_ICON_SIZE,WEATHER_ICON_SIZE);
}
/* The weather beside its sign: the icon (`icon` points square) at the left of `b`, then the
   longest of the wordings (one per line, longest first) that fits beside it. */
static void weather_group(Canvas *c,Box b,int icon,const char *wordings,int code,bool day,Palette p,int size,int weight){
 weather_icon(c,b.x+icon/2,b.y+b.h/2,icon,code,day,p);
 int room=b.w-icon-2;char v[128];
 for(const char *s=wordings;*s;){const char *e=strchr(s,'\n');size_t l=e?(size_t)(e-s):strlen(s);if(l>=sizeof(v))l=sizeof(v)-1;memcpy(v,s,l);v[l]=0;
  if(!e||text_width(c,v,size,weight)<=room){type(c,box(b.x+icon+2,b.y,room,b.h),v,size,weight,p.ink,TRAILING,false);return;}
  s=e+1;}
}
/* Badges: a tinted box with its words in the accent, as «امروز»; the weather badge has its sign first.
   All are BADGE_W x BADGE_H with words of one size, so they line up. */
enum { BADGE_W=156, BADGE_H=24 };
static void badge(Canvas *c,Box b,const char *s,Palette p){fill(c,b,b.h/2,p.tint);type(c,b,s,CAPTION,BOLD,p.accent,CENTER,false);}
static void weather_badge(Canvas *c,Box b,const char *wordings,int code,bool day,Palette p){
 fill(c,b,b.h/2,p.tint);
 int icon=b.h+6,room=b.w-icon-14;char v[128]="";
 for(const char *s=wordings;*s;){const char *e=strchr(s,'\n');size_t l=e?(size_t)(e-s):strlen(s);if(l>=sizeof(v))l=sizeof(v)-1;memcpy(v,s,l);v[l]=0;
  if(!e||text_width(c,v,CAPTION,BOLD)<=room)break;s=e+1;}
 int tw=text_width(c,v,CAPTION,BOLD);if(tw>room)tw=room;int x=b.x+(b.w-(icon-6+tw))/2;   /* the sign and the words, centred together */
 weather_icon(c,x+(icon-6)/2,b.y+b.h/2,icon,code,day,p);
 type(c,box(x+icon-6,b.y,tw+2,b.h),v,CAPTION,BOLD,p.accent,TRAILING,false);
}
/* Temperature in Persian digits, e.g. "۱۸°" or "−۳°". */
static void degrees(float t,char *out,size_t n){   /* "°" first in the text: in a Persian line it then shows after the number, ۱۲° */
 char raw[16],fa[32];int v=(int)lroundf(t);snprintf(raw,sizeof(raw),"%s%d",v<0?"−":"",v<0?-v:v);persian_text(raw,fa,sizeof(fa));snprintf(out,n,"°%s",fa);
}
static void divider(Canvas *c,int x,int y,int w,int rgb){fill(c,box(x,y,w,1),0,rgb);}

/* Glyphs drawn with strokes so they look identical on both systems. */
enum { ICON_NONE, ICON_GEAR, ICON_FORWARD, ICON_BACKWARD, ICON_SEARCH, ICON_CLOSE, ICON_TRASH, ICON_CALENDAR, ICON_MOON, ICON_CLOCK, ICON_STAR, ICON_CHECK };
static void chevron(Canvas *c,int cx,int cy,int dir,int rgb){
 /* dir>0 points right, dir<0 points left. */
 stroke(c,cx-3*dir,cy-6,cx+3*dir,cy,rgb,2);
 stroke(c,cx+3*dir,cy,cx-3*dir,cy+6,rgb,2);
}
/* A ring of the given thickness; its middle stays transparent over glass. */
static void ring(Canvas *c,int cx,int cy,int r,int thickness,int rgb){
 for(int k=0;k<thickness;k++)rim(c,box(cx-r+k,cy-r+k,2*(r-k),2*(r-k)),r-k,rgb);
}
static void icon(Canvas *c,int kind,int cx,int cy,int rgb,int background){
 (void)background;
 if(kind==ICON_GEAR){
  static const int dx[]={0,6,9,6,0,-6,-9,-6},dy[]={-9,-6,0,6,9,6,0,-6};
  for(int k=0;k<8;k++)stroke(c,cx+dx[k]*2/3,cy+dy[k]*2/3,cx+dx[k],cy+dy[k],rgb,3);
  ring(c,cx,cy,7,4,rgb);
 }else if(kind==ICON_FORWARD||kind==ICON_BACKWARD){
  /* In a right-to-left interface "forward" in time points left. */
  chevron(c,cx,cy,kind==ICON_FORWARD?-1:1,rgb);
 }else if(kind==ICON_SEARCH){
  ring(c,cx+1,cy-1,7,2,rgb);stroke(c,cx-4,cy+4,cx-8,cy+8,rgb,2);
 }else if(kind==ICON_CLOSE){
  stroke(c,cx-4,cy-4,cx+4,cy+4,rgb,2);stroke(c,cx+4,cy-4,cx-4,cy+4,rgb,2);
 }else if(kind==ICON_TRASH){
  fill(c,box(cx-6,cy-6,12,2),1,rgb);fill(c,box(cx-2,cy-8,4,2),1,rgb);
  for(int k=0;k<2;k++)rim(c,box(cx-5+k,cy-3+k,10-2*k,11-2*k),2,rgb);
  fill(c,box(cx-1,cy-1,2,6),1,rgb);
 }else if(kind==ICON_CALENDAR){
  for(int k=0;k<2;k++)rim(c,box(cx-10+k,cy-9+k,20-2*k,19-2*k),4-k,rgb);
  fill(c,box(cx-10,cy-9,20,6),3,rgb);fill(c,box(cx-6,cy-12,2,5),1,rgb);fill(c,box(cx+4,cy-12,2,5),1,rgb);
  for(int r=0;r<2;r++)for(int k=0;k<3;k++)fill(c,box(cx-6+k*5,cy+r*5,3,3),1,rgb);
 }else if(kind==ICON_MOON){
  circle(c,cx,cy,10,rgb);circle(c,cx+5,cy-4,9,background);
 }else if(kind==ICON_CLOCK){
  ring(c,cx,cy,10,2,rgb);stroke(c,cx,cy,cx,cy-6,rgb,2);stroke(c,cx,cy,cx+5,cy+2,rgb,2);
 }else if(kind==ICON_STAR){
  /* A four-pointed sparkle with curved sides. */
  for(int dy=-11;dy<=11;dy++){float t=1-fabsf((float)dy)/11;int w=(int)(11*t*t*t+.5f);if(w<1)w=1;fill(c,box(cx-w,cy+dy,2*w,1),0,rgb);}
 }else if(kind==ICON_CHECK){
  stroke(c,cx-8,cy,cx-2,cy+6,rgb,3);stroke(c,cx-2,cy+6,cx+9,cy-6,rgb,3);
 }
}

static const char *setting_names[]={"شمسی","میلادی","قمری","نمایش رویدادها","رویدادهای تقویم رسمی ایران",
 "رویدادهای ایران باستان","رویدادهای بین‌المللی","نشان دادن تعطیلات رسمی","رویدادهای شخصی","رویدادهای شیعی",
 "اصناف و مشاغل","نام دری ماه‌های شمسی","نام انگلیسی ماه‌های میلادی","اطلاعات نجومی"};
static int is_category(int i){return i==4||i==5||i==6||i==8||i==9||i==10;}

static void numeric_date(int cal,int j,char out[32]){
 Date d=from_day(cal,j);char buf[24];snprintf(buf,sizeof(buf),"%04d/%02d/%02d",d.y,d.m,d.d);size_t n=0;
 for(char *s=buf;*s&&n<29;s++){if(*s>='0'&&*s<='9'){out[n++]=(char)0xdb;out[n++]=(char)(0xb0+*s-'0');}else out[n++]=*s;}
 out[n]=0;
}

/* The value part of a summary line such as "میلادی   ۲۸ نوامبر ۲۰۲۶". */
static const char *date_value(const char *line){const char *v=strstr(line,"   ");return v?v+3:NULL;}

/* Right-to-left text justified to both edges; the last line keeps natural
   spacing. Returns the height; draws only when `draw`. */
static int justified(Canvas *c,Box b,const char *s,int size,int weight,int rgb,bool draw){
 int space=text_width(c,"ا ا",size,weight)-2*text_width(c,"ا",size,weight);if(space<3)space=size/4;
 int line=type(c,box(0,0,b.w,0),"ا",size,weight,rgb,LEADING,false);if(line<size)line=size*3/2;
 char all[1024];snprintf(all,sizeof(all),"%s",s);
 int y=b.y;char *rest=all;
 while(rest){                                   /* each paragraph */
  char *para=rest,*nl=strchr(rest,'\n');if(nl){*nl=0;rest=nl+1;}else rest=NULL;
  char *words[128];int widths[128],n=0;
  for(char *q=para;*q&&n<128;){
   while(*q==' ')q++;if(!*q)break;
   words[n]=q;while(*q&&*q!=' ')q++;if(*q)*q++=0;
   widths[n]=text_width(c,words[n],size,weight);n++;
  }
  int i=0;
  while(i<n){
   int j=i,sum=widths[i];
   while(j+1<n&&sum+space+widths[j+1]<=b.w){j++;sum+=space+widths[j];}
   int count=j-i+1,words_w=sum-space*(count-1);bool last=j==n-1;
   double gap=!last&&count>1?(double)(b.w-words_w)/(count-1):space;
   if(draw){double x=b.x+b.w;
    for(int k=i;k<=j;k++){x-=widths[k];type(c,box((int)(x+.5),y,widths[k]+2,line),words[k],size,weight,rgb,TRAILING,false);x-=gap;}}
   y+=line;i=j+1;
  }
 }
 return y-b.y;
}

/* The Moon as seen from the northern hemisphere for an elongation from the
   Sun in degrees (0 new, 90 first quarter, 180 full), with an exact terminator. */
static int pixel_density(Canvas*);
static void moon_phase(Canvas *c,int cx,int cy,int r,int elongation,Palette p){
 int d=pixel_density(c)>=2?2:1,n=2*r*d;uint32_t *px=(uint32_t*)calloc((size_t)n*n,4);if(!px)return;
 int lit=p.dark?0xf1e6cf:0xb89a5c,dark=p.dark?0x4a4540:0xd9d2c4;
 double ce=cos(elongation*3.14159265358979/180);bool waxing=elongation<180;
 for(int y=0;y<n;y++)for(int x=0;x<n;x++){
  int on=0,cover=0;
  for(int sy=0;sy<4;sy++)for(int sx=0;sx<4;sx++){
   double u=(x+(sx+.5)/4)/n*2-1,v=(y+(sy+.5)/4)/n*2-1;if(u*u+v*v>1)continue;cover++;
   double edge=ce*sqrt(1-v*v);if(waxing?u>=edge:-u>=edge)on++;
  }
  if(!cover)continue;
  int col=mix_color(dark,lit,cover?on/(float)cover:0);unsigned a=cover*255/16;
  px[y*n+x]=(a<<24)|((((col>>16)&255)*a/255)<<16)|((((col>>8)&255)*a/255)<<8)|((col&255)*a/255);
 }
 image_pixels(c,box(cx-r,cy-r,2*r,2*r),px,n,n);free(px);
}

/* Event text column width, shared with tools/type_atlas.py (EVENT_WIDTH). */
enum { EVENT_WIDTH=286 };

/* Holiday notice, event groups and events of a summary, below its dates.
 * Returns the height used; stops at `limit` and reports what was left out. */
/* How many items the last details_block left out; with details_quiet it leaves them unsaid (the page offers them). */
static int details_hidden;static bool details_quiet;
static int details_block(Canvas *c,int x,int y,int w,const char *text,Palette p,bool draw,int limit){
 char buf[RP_TEXT];snprintf(buf,sizeof(buf),"%s",text);
 int top=y,events=0,hidden=0;bool first=true,skip_group=false;
 for(char *line=strtok(buf,"\n");line;line=strtok(NULL,"\n")){
  if(first){first=false;continue;}            /* weekday */
  if(date_value(line))continue;               /* calendar rows are drawn by the caller */
  if(!strncmp(line,"● ",4)){
   if(draw){fill(c,box(x,y,w,30),8,p.redTint);circle(c,x+w-14,y+15,4,p.red);
    type(c,box(x+10,y,w-34,30),line+4,FOOTNOTE,BOLD,p.red,LEADING,false);}
   y+=38;continue;
  }
  if(!strncmp(line,"# ",2)){
   skip_group=y-top+84>limit;   /* no room for the heading and a line: leave out the group */
   if(skip_group)continue;
   if(y>top)y+=6;
   if(draw)type(c,box(x,y,w,20),line+2,CAPTION,BOLD,p.muted,LEADING,false);
   y+=24;continue;
  }
  if(skip_group){hidden++;continue;}
  const char *title=!strncmp(line,"• ",4)?line+4:line;
  if(title[0]=='\x02'){   /* "\x02label\tvalue\tlabel\tvalue": two columns */
   if(y-top+28+30>limit){hidden++;continue;}
   char cell[256];snprintf(cell,sizeof(cell),"%s",title+1);char *f[4]={0};int nf=0;
   for(char *q=cell;nf<4;){f[nf++]=q;q=strchr(q,'\t');if(!q)break;*q++=0;}
   if(draw)for(int k=0;k<2&&2*k+1<nf;k++){
    int cw=(w-12)/2,cx=x+w-(k+1)*cw-k*12;
    type(c,box(cx+60,y,cw-60,26),f[2*k],FOOTNOTE,REGULAR,p.muted,LEADING,false);
    type(c,box(cx,y,58,26),f[2*k+1],BODY,BOLD,p.ink,TRAILING,false);
   }
   y+=28;events++;continue;
  }
  int phase=-1;   /* "\x01NNN" marks the Moon line with its elongation */
  if(title[0]=='\x01'&&title[1]&&title[2]&&title[3]){phase=(title[1]-'0')*100+(title[2]-'0')*10+(title[3]-'0');title+=4;}
  int h=type(c,box(x,0,EVENT_WIDTH,0),title,BODY,REGULAR,p.ink,LEADING,true);
  if(h<22)h=22;
  if(y-top+h+30>limit){hidden++;continue;}
  if(draw){
   if(phase>=0)moon_phase(c,x+w-6,y+11,7,phase,p);else circle(c,x+w-4,y+11,3,p.accent);
   type(c,box(x+w-16-EVENT_WIDTH,y,EVENT_WIDTH,h),title,BODY,REGULAR,p.ink,LEADING,true);}
  y+=h+6;events++;
 }
 details_hidden=hidden;
 if(hidden&&!details_quiet){
  char more[96],fa[160];snprintf(more,sizeof(more),"و %d مورد دیگر",hidden);persian_text(more,fa,sizeof(fa));
  if(draw)type(c,box(x,y,w,22),fa,FOOTNOTE,REGULAR,p.muted,LEADING,false);
  y+=24;
 }
 (void)events;
 return y-top;
}

/* Notification for a reminder or an upcoming meeting: a small glass card
   with the day tile, what kind of notice it is, the title and a detail line. */
enum { NOTICE_WIDTH=340 };
static void day_two_digits(int j,char out[32]);
/* Reminder notices carry a "later" button. */
static bool notice_snoozable(const char *kind){return kind&&!strncmp(kind,"یادآور",strlen("یادآور"));}
static Box snooze_box(int height){return box(MARGIN,height-14-28,112,28);}
static int notice_page(Canvas *c,const char *kind,const char *title,const char *detail,Palette p,bool draw){
 int text_x=MARGIN,text_w=NOTICE_WIDTH-2*MARGIN-56;
 int th=type(c,box(text_x,0,text_w,0),title,BODY,BOLD,p.ink,LEADING,true);if(th<22)th=22;
 int height=14+20+th+(detail&&*detail?22:0)+14;if(notice_snoozable(kind))height+=38;if(height<76)height=76;
 if(!draw)return height;
 backdrop(c,box(0,0,NOTICE_WIDTH,height),p);
 fill(c,box(0,0,NOTICE_WIDTH,height),0,with_alpha(p.paper,p.dark?60:70));
 Box tile=box(NOTICE_WIDTH-MARGIN-44,16,44,44);
 fill(c,tile,14,p.glass);rim(c,tile,14,p.glassEdge);
 char number[32];day_two_digits(today(),number);
 type(c,tile,number,TITLE,SERIF,p.accent,CENTER,false);
 int y=14;
 circle(c,text_x+text_w-4,y+10,3,p.accent);
 type(c,box(text_x,y,text_w-14,20),kind,CAPTION,BOLD,p.muted,LEADING,false);y+=20;
 type(c,box(text_x,y,text_w,th),title,BODY,BOLD,p.ink,LEADING,true);y+=th;
 if(detail&&*detail)type(c,box(text_x,y+2,text_w,20),detail,FOOTNOTE,REGULAR,p.muted,LEADING,false);
 if(notice_snoozable(kind)){Box b=snooze_box(height);fill(c,b,14,p.glass);rim(c,b,14,p.glassEdge);
  type(c,b,"۱۰ دقیقهٔ بعد",FOOTNOTE,BOLD,p.accent,CENTER,false);}
 return height;
}

/* Day of the Persian month with two digits, as on the tray icon: "۰۷". */
static void day_two_digits(int j,char out[32]){
 char buf[8];snprintf(buf,sizeof(buf),"%02d",from_day(PERSIAN,j).d);persian_text(buf,out,32);
}

/* Sticky-note colours: yellow, pink, blue, green; soft in light mode, deep in dark mode. */
static int memo_color(int k,bool dark){
 static const int light[]={0xfbe9a6,0xf8cdd6,0xcfe0f6,0xd3ecc9},deep[]={0x584a1f,0x5a2f3b,0x263b57,0x2e4a2c};
 k=k<0||k>3?0:k;return dark?deep[k]:light[k];
}
/* Clocks for the hover card, e.g. "تهران ۱۴:۳۵ ـ لندن ۱۱:۰۵", and the weather with its sign; set by the planner. */
static char hover_clocks[300],hover_weather[240];static int hover_weather_code,hover_weather_day;
/* Floating card shown while the pointer rests on the tray or menu bar icon. */
static int hover_page(Canvas *c,const char *data,Palette p,bool draw){
 char buf[RP_TEXT];snprintf(buf,sizeof(buf),"%s",data);
 char *rows[3];int nr=0;char weekday[64]="";
 int index=0;
 for(char *line=strtok(buf,"\n");line;line=strtok(NULL,"\n"),index++){
  if(!index){snprintf(weekday,sizeof(weekday),"%s",line);continue;}
  if(date_value(line)&&nr<3)rows[nr++]=line;
 }
 /* The Persian date, then the other calendars together on one line, then the clocks. */
 char others[256]="";
 for(int i=1;i<nr;i++){size_t n=strlen(others);snprintf(others+n,sizeof(others)-n,"%s%s",i>1?" ـ ":"",date_value(rows[i]));}
 int y=50+(nr?24:0)+(*others?20:0)+(*hover_clocks?22:0);
 if(y<16+72)y=16+72;
 if(*hover_weather&&y<16+72+8+BADGE_H)y=16+72+8+BADGE_H;
 int top=y+14;
 int rest=details_block(c,MARGIN,top+14,CONTENT,data,p,false,420);
 int height=(rest>0?top+14+rest:y)+12;
 if(!draw)return height;
 backdrop(c,box(0,0,WIDTH,height),p);
 fill(c,box(0,0,WIDTH,height),0,with_alpha(p.paper,p.dark?60:70));
 char number[32];day_two_digits(today(),number);
 fill(c,box(MARGIN,16,72,72),20,p.glass);rim(c,box(MARGIN,16,72,72),20,p.glassEdge);
 type(c,box(MARGIN,16,72,72),number,HERO-6,SERIF,p.accent,CENTER,false);
 type(c,box(104,14,WIDTH-104-MARGIN,32),weekday,TITLE,SERIF,p.ink,LEADING,false);
 int ry=50;
 if(nr){type(c,box(104,ry,WIDTH-104-MARGIN,22),date_value(rows[0]),BODY,BOLD,p.ink,LEADING,false);ry+=24;}
 if(*others){type(c,box(104,ry,WIDTH-104-MARGIN,20),others,FOOTNOTE,REGULAR,p.muted,LEADING,false);ry+=20;}
 if(*hover_clocks)type(c,box(104,ry+2,WIDTH-104-MARGIN,20),hover_clocks,FOOTNOTE,BOLD,p.accent,LEADING,false);
 if(*hover_weather)weather_badge(c,box(MARGIN,16+72+8,BADGE_W,BADGE_H),hover_weather,hover_weather_code,hover_weather_day,p);   /* under the date tile, its left edge with the tile's */
 if(rest>0){divider(c,MARGIN,top,CONTENT,p.edge);details_block(c,MARGIN,top+14,CONTENT,data,p,true,420);}
 return height;
}
#endif
