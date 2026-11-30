/* Small anti-aliased software rasteriser used by the Windows backend and the
 * preview tool. Pixels are 0x00RRGGBB, matching a 32-bit top-down DIB. */
#ifndef ROOZPOD_RASTER_H
#define ROOZPOD_RASTER_H
#include <math.h>
#include <stdint.h>
#include <stdlib.h>

typedef struct {uint32_t *px;int w,h;} Raster;

static inline float raster_clamp(float v){return v<0?0:v>1?1:v;}

/* rgb may carry an opacity in its top byte (0 = opaque). */
static inline void raster_blend(Raster *r,int x,int y,int rgb,float a){
 unsigned op=((unsigned)rgb>>24)&255;if(op)a*=op/255.f;
 if(a<=0||x<0||y<0||x>=r->w||y>=r->h)return;
 uint32_t *d=&r->px[(size_t)y*r->w+x];
 if(a>=1){*d=(uint32_t)rgb&0xffffff;return;}
 uint32_t o=*d,out=0;
 for(int k=0;k<24;k+=8){
  float u=(float)((o>>k)&255),v=(float)((rgb>>k)&255);
  out|=(uint32_t)(u+(v-u)*a+.5f)<<k;
 }
 *d=out;
}

/* Signed distance from a point to a rounded rectangle. */
static inline float raster_rr_distance(float px,float py,float cx,float cy,float hw,float hh,float rad){
 float qx=fabsf(px-cx)-(hw-rad),qy=fabsf(py-cy)-(hh-rad);
 float ox=qx>0?qx:0,oy=qy>0?qy:0;
 float inside=qx>qy?qx:qy;
 return sqrtf(ox*ox+oy*oy)+(inside<0?inside:0)-rad;
}

static void raster_round_rect(Raster *r,float x,float y,float w,float h,float rad,int rgb){
 if(w<=0||h<=0)return;
 if(rad*2>w)rad=w/2;
 if(rad*2>h)rad=h/2;
 int x0=(int)floorf(x),y0=(int)floorf(y),x1=(int)ceilf(x+w),y1=(int)ceilf(y+h);
 if(x0<0)x0=0;
 if(y0<0)y0=0;
 if(x1>r->w)x1=r->w;
 if(y1>r->h)y1=r->h;
 float cx=x+w/2,cy=y+h/2;
 for(int py=y0;py<y1;py++)for(int px=x0;px<x1;px++){
  float d=raster_rr_distance(px+.5f,py+.5f,cx,cy,w/2,h/2,rad);
  /* Edge coverage, also clipped to the rectangle for sub-pixel edges. */
  float a=raster_clamp(.5f-d);
  a*=raster_clamp(fminf(px+1.f,x+w)-fmaxf((float)px,x))*raster_clamp(fminf(py+1.f,y+h)-fmaxf((float)py,y));
  raster_blend(r,px,py,rgb,a);
 }
}

/* A border of the given width just inside a rounded rectangle. */
static void raster_outline(Raster *r,float x,float y,float w,float h,float rad,float width,int rgb){
 if(w<=0||h<=0)return;
 if(rad*2>w)rad=w/2;
 if(rad*2>h)rad=h/2;
 int x0=(int)floorf(x),y0=(int)floorf(y),x1=(int)ceilf(x+w),y1=(int)ceilf(y+h);
 if(x0<0)x0=0;
 if(y0<0)y0=0;
 if(x1>r->w)x1=r->w;
 if(y1>r->h)y1=r->h;
 float cx=x+w/2,cy=y+h/2;
 for(int py=y0;py<y1;py++)for(int px=x0;px<x1;px++){
  float d=raster_rr_distance(px+.5f,py+.5f,cx,cy,w/2,h/2,rad);
  if(d<-width-1||d>1)continue;
  raster_blend(r,px,py,rgb,raster_clamp(fminf(.5f-d,d+width+.5f)));
 }
}

/* Radial light around (lx,ly), clipped to a rounded rectangle or its border. */
static void raster_glow(Raster *r,float x,float y,float w,float h,float rad,float lx,float ly,float reach,int rgb,int ring,float width){
 if(w<=0||h<=0||reach<=0)return;
 if(rad*2>w)rad=w/2;
 if(rad*2>h)rad=h/2;
 int x0=(int)floorf(fmaxf(x,lx-reach)),y0=(int)floorf(fmaxf(y,ly-reach)),x1=(int)ceilf(fminf(x+w,lx+reach)),y1=(int)ceilf(fminf(y+h,ly+reach));
 if(x0<0)x0=0;
 if(y0<0)y0=0;
 if(x1>r->w)x1=r->w;
 if(y1>r->h)y1=r->h;
 float cx=x+w/2,cy=y+h/2;
 for(int py=y0;py<y1;py++)for(int px=x0;px<x1;px++){
  float dx=px+.5f-lx,dy=py+.5f-ly,t=1-sqrtf(dx*dx+dy*dy)/reach;
  if(t<=0)continue;
  float d=raster_rr_distance(px+.5f,py+.5f,cx,cy,w/2,h/2,rad);
  float cov=ring?raster_clamp(fminf(.5f-d,d+width+.5f)):raster_clamp(.5f-d);
  raster_blend(r,px,py,rgb,cov*t*t);
 }
}

static void raster_line(Raster *r,float ax,float ay,float bx,float by,float width,int rgb){
 float half=width/2;
 int x0=(int)floorf(fminf(ax,bx)-half-1),x1=(int)ceilf(fmaxf(ax,bx)+half+1);
 int y0=(int)floorf(fminf(ay,by)-half-1),y1=(int)ceilf(fmaxf(ay,by)+half+1);
 if(x0<0)x0=0;
 if(y0<0)y0=0;
 if(x1>r->w)x1=r->w;
 if(y1>r->h)y1=r->h;
 float dx=bx-ax,dy=by-ay,len=dx*dx+dy*dy;
 for(int py=y0;py<y1;py++)for(int px=x0;px<x1;px++){
  float qx=px+.5f-ax,qy=py+.5f-ay,t=len>0?(qx*dx+qy*dy)/len:0;
  t=raster_clamp(t);
  float ex=qx-t*dx,ey=qy-t*dy;
  raster_blend(r,px,py,rgb,raster_clamp(half+.5f-sqrtf(ex*ex+ey*ey)));
 }
}

/* Composite a premultiplied ARGB image, scaled with box filtering. */
static void raster_image(Raster *r,int dx,int dy,int dw,int dh,const uint32_t *src,int sw,int sh){
 if(dw<=0||dh<=0)return;
 if(dw==sw&&dh==sh){   /* the same size: copy, blending only pixels that are not opaque */
  for(int y=0;y<dh;y++){int ty=dy+y;if(ty<0||ty>=r->h)continue;const uint32_t *row=src+(size_t)y*sw;uint32_t *out=r->px+(size_t)ty*r->w;
   for(int x=0;x<dw;x++){int tx=dx+x;if(tx<0||tx>=r->w)continue;uint32_t s=row[x];unsigned a=s>>24;
    if(a==255){out[tx]=s&0xffffff;continue;}if(!a)continue;
    uint32_t o=out[tx];unsigned inv=255-a;
    unsigned R=((s>>16)&255)+(((o>>16)&255)*inv+127)/255,G=((s>>8)&255)+(((o>>8)&255)*inv+127)/255,B=(s&255)+((o&255)*inv+127)/255;
    out[tx]=((R>255?255:R)<<16)|((G>255?255:G)<<8)|(B>255?255:B);}}
  return;}
 /* Each target pixel averages the source pixels under it; the spans of each column are worked out once. */
 static int *span;static int span_cap;
 if(dw>span_cap){free(span);span=(int*)malloc((size_t)dw*2*sizeof(int));span_cap=span?dw:0;if(!span)return;}
 for(int x=0;x<dw;x++){int a=(int)((long long)x*sw/dw),b=(int)((long long)(x+1)*sw/dw);if(b<=a)b=a+1;if(b>sw)b=sw;span[2*x]=a;span[2*x+1]=b;}
 for(int y=0;y<dh;y++){
  int ty=dy+y;if(ty<0||ty>=r->h)continue;
  int sy0=(int)((long long)y*sh/dh),sy1=(int)((long long)(y+1)*sh/dh);if(sy1<=sy0)sy1=sy0+1;if(sy1>sh)sy1=sh;
  for(int x=0;x<dw;x++){
   int tx=dx+x;if(tx<0||tx>=r->w)continue;
   int sx0=span[2*x],sx1=span[2*x+1];
   unsigned a=0,cr=0,cg=0,cb=0,n=0;
   for(int sy=sy0;sy<sy1;sy++){const uint32_t *row=src+(size_t)sy*sw;for(int sx=sx0;sx<sx1;sx++){
    uint32_t s=row[sx];a+=s>>24;cr+=(s>>16)&255;cg+=(s>>8)&255;cb+=s&255;n++;}}
   if(!n||!a)continue;
   if(n>1){a/=n;cr/=n;cg/=n;cb/=n;}
   uint32_t *d=&r->px[(size_t)ty*r->w+tx],o=*d;
   if(a==255){*d=(cr<<16)|(cg<<8)|cb;continue;}
   unsigned inv=255-a;
   unsigned R=cr+(((o>>16)&255)*inv+127)/255,G=cg+(((o>>8)&255)*inv+127)/255,B=cb+((o&255)*inv+127)/255;
   *d=((R>255?255:R)<<16)|((G>255?255:G)<<8)|(B>255?255:B);
  }
 }
}
#endif
