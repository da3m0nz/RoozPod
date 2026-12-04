#ifndef ROOZPOD_TYPOGRAPHY_H
#define ROOZPOD_TYPOGRAPHY_H
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef struct {uint32_t hash,key,offset;uint16_t count,width,height,pad;} TextRun;
typedef struct {uint16_t w,h;int16_t left,top;uint32_t offset;} GlyphMask;
typedef struct {uint32_t glyph;int16_t x,y;} GlyphAt;
static struct { TextRun *runs;GlyphMask *glyphs;GlyphAt *points;char *keys;unsigned char *coverage;uint32_t count;void *storage; } atlas;
static int load_atlas(FILE *f){
 if(!f)return 0;
 uint32_t h[6]={0};int ok=fread(h,sizeof(h),1,f)==1 && !memcmp(h,"RP03",4);
 uint64_t bytes=(uint64_t)h[1]*sizeof(TextRun)+(uint64_t)h[2]*sizeof(GlyphMask)+(uint64_t)h[3]*sizeof(GlyphAt)+h[4]+h[5];
 if(!ok || bytes>64000000u){fclose(f);return 0;}
 unsigned char *data=(unsigned char*)malloc((size_t)bytes);if(!data||fread(data,1,(size_t)bytes,f)!=bytes){free(data);fclose(f);return 0;}fclose(f);
 TextRun *runs=(TextRun*)data;GlyphMask *glyphs=(GlyphMask*)(runs+h[1]);GlyphAt *points=(GlyphAt*)(glyphs+h[2]);char *keys=(char*)(points+h[3]);
 for(uint32_t i=0;i<h[1];i++)if(runs[i].offset>h[3]||runs[i].count>h[3]-runs[i].offset||runs[i].key>=h[4]||!memchr(keys+runs[i].key,0,h[4]-runs[i].key))goto bad;
 for(uint32_t i=0;i<h[2];i++)if((uint64_t)glyphs[i].offset+(uint64_t)glyphs[i].w*glyphs[i].h>h[5])goto bad;
 for(uint32_t i=0;i<h[3];i++)if(points[i].glyph>=h[2])goto bad;
 atlas.storage=data;atlas.runs=runs;atlas.glyphs=glyphs;atlas.points=points;atlas.keys=keys;atlas.coverage=(unsigned char*)keys+h[4];atlas.count=h[1];return 1;
 bad:free(data);return 0;
}
static const TextRun *lookup_run(const char *text,int size,int bold){
 uint32_t hash=2166136261u;hash=(hash^(unsigned)size)*16777619u;hash=(hash^(unsigned)bold)*16777619u;
 for(const unsigned char *s=(const unsigned char*)text;*s;s++)hash=(hash^*s)*16777619u;
 uint32_t lo=0,hi=atlas.count;while(lo<hi){uint32_t mid=lo+(hi-lo)/2;if(atlas.runs[mid].hash<hash)lo=mid+1;else hi=mid;}
 for(;lo<atlas.count&&atlas.runs[lo].hash==hash;lo++)if(!strcmp(atlas.keys+atlas.runs[lo].key,text))return &atlas.runs[lo];
 return NULL;
}
typedef struct {const TextRun *item[160];int n,w,h;} LineRuns;
static bool put_run(LineRuns *line,const TextRun *r){
 if(!r||line->n>=160)return false;line->item[line->n++]=r;line->w+=r->width;if(line->h<r->height)line->h=r->height;return true;
}
static bool build_line(const char *s,int size,int bold,LineRuns *l){
 const TextRun *complete=lookup_run(s,size,bold);if(complete)return put_run(l,complete);
 char buf[512];if(strlen(s)>=sizeof(buf)||strchr(s,'\n'))return false;memcpy(buf,s,strlen(s)+1);
 char *parts[32];int n=0;char *p=buf;
 while(*p){while(*p==' ')p++;if(!*p)break;if(n==32)return false;parts[n++]=p;while(*p&&*p!=' ')p++;if(*p)*p++=0;}
 /* Words are laid out right to left, so consecutive Latin words would be
    reversed; leave such text to the native bidirectional renderer. */
 /* A Latin word next to another, or next to a sign or number that is not Persian ("Ctrl + 1"), reads left to right too. */
 for(int k=1;k<n;k++){
  bool a=false,b=false,pa=false,pb=false;
  for(const unsigned char *q=(const unsigned char*)parts[k-1];*q;q++){if((*q|32)>='a'&&(*q|32)<='z')a=true;if(*q>=0xd8&&*q<=0xdb)pa=true;}
  for(const unsigned char *q=(const unsigned char*)parts[k];*q;q++){if((*q|32)>='a'&&(*q|32)<='z')b=true;if(*q>=0xd8&&*q<=0xdb)pb=true;}
  if((a&&(b||!pb))||(b&&!pa))return false;
 }
 for(int k=n-1;k>=0;k--){
  if(k<n-1&&!put_run(l,lookup_run(" ",size,bold)))return false;
  const TextRun *word=lookup_run(parts[k],size,bold);if(word){if(!put_run(l,word))return false;continue;}
  /* Dynamic numeric tokens keep their internal left-to-right digit order. */
  for(const unsigned char *d=(unsigned char*)parts[k];*d;){
   char digit[3]={0};if(d[0]==0xdb && d[1]>=0xb0 && d[1]<=0xb9){digit[0]=*d++;digit[1]=*d++;}
   else if(*d=='/'||*d=='-')digit[0]=*d++;else return false;
   if(!put_run(l,lookup_run(digit,size,bold)))return false;
  }
 }return l->n>0;
}
static void image_pixels(Canvas*,Box,const uint32_t*,int,int);
static int pixel_density(Canvas*);
/* Width of a single line from the atlas, or -1 when the atlas cannot draw it. */
static int shared_width(const char *s,int size,int bold){LineRuns l={0};return build_line(s,size,bold,&l)?(l.w+1)/2:-1;}
static int shared_type(Canvas*c,Box b,const char*s,int size,int bold,int color,int align,bool wrap){
 if(text_direction)return -1;   /* a direction set on purpose (a temperature, a row drawn together): the native renderer, for one order and one baseline */
 LineRuns l={0};if(!build_line(s,size,bold,&l))return -1;
 int h=(l.h+1)/2,width=(l.w+1)/2;
 /* Text wider than its box is wrapped or truncated by the native renderer. */
 if(width>b.w)return -1;
 if(!b.h)return h;
 if(width<=0||h<=0)return h;
 int w=width*2,height=h*2;unsigned char *alpha=(unsigned char*)calloc((size_t)w,height);
 if(!alpha)return -1;
 int x=0;for(int i=0;i<l.n;i++){const TextRun *r=l.item[i];
  for(unsigned j=0;j<r->count;j++){
   GlyphAt g=atlas.points[r->offset+j];GlyphMask m=atlas.glyphs[g.glyph];int x0=x+g.x+m.left,y0=(size*9+2)/4+g.y+m.top;
   for(int yy=0;yy<m.h;yy++){int y=y0+yy;if(y<0||y>=height)continue;
    for(int xx=0;xx<m.w;xx++){int u=x0+xx;if(u<0||u>=w)continue;unsigned a=atlas.coverage[m.offset+yy*m.w+xx];unsigned char *dst=&alpha[y*w+u];*dst=(unsigned char)(a+(*dst*(255-a)+127)/255);}
   }
  }x+=r->width;
 }
 int d=pixel_density(c)>=2?2:1,ow=width*d,oh=h*d;
 uint32_t *pixels=(uint32_t*)malloc((size_t)ow*oh*4);if(pixels){
  for(int y=0;y<oh;y++)for(int u=0;u<ow;u++){const unsigned char *src=&alpha[(y*(2/d))*w+u*(2/d)];
   unsigned a=d==2?*src:(src[0]+src[1]+src[w]+src[w+1]+2)/4;
   pixels[y*ow+u]=(a<<24)|((((color>>16)&255)*a+127)/255<<16)|((((color>>8)&255)*a+127)/255<<8)|(((color&255)*a+127)/255);}
  int dx=align==CENTER?(b.w-width)/2:align==LEADING?b.w-width:0;
  image_pixels(c,box(b.x+dx,b.y+(wrap?0:(b.h-h)/2),width,h),pixels,ow,oh);free(pixels);}
 free(alpha);return h;
}
#endif
