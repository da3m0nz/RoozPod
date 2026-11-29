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
#include "version.h"

enum { WIDTH=400, CONTENT=WIDTH-2*MARGIN };
enum { LEADING, CENTER, TRAILING, JUSTIFIED };
typedef struct {int x,y,w,h;} Box;
typedef struct Canvas Canvas;
static void fill(Canvas*,Box,int radius,int rgb);
static void stroke(Canvas*,int,int,int,int,int rgb,int width);
/* A one-point border just inside a rounded rectangle. */
static void rim(Canvas*,Box,int radius,int rgb);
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

/* Colour fields behind the glass: two large, very soft blobs on the paper. */
static void backdrop(Canvas *c,Box b,Palette p){
 static uint32_t *px;static int cw,ch,key=-1;
 int k=p.season*2+p.dark;
 if(!px||cw!=b.w||ch!=b.h||key!=k){
  uint32_t *n=(uint32_t*)realloc(px,(size_t)b.w*b.h*4);if(!n){fill(c,b,0,p.paper);return;}
  px=n;cw=b.w;ch=b.h;key=k;
  float r=b.w*1.05f,ax=b.w*.08f,ay=-b.w*.25f,bx=b.w*1.02f,by=b.h+b.w*.12f;
  for(int y=0;y<b.h;y++)for(int x=0;x<b.w;x++){
   float d1=((x-ax)*(x-ax)+(y-ay)*(y-ay))/(r*r),d2=((x-bx)*(x-bx)+(y-by)*(y-by))/(r*r);
   float w1=expf(-2.4f*d1)*p.fieldAlpha/255.f,w2=expf(-2.4f*d2)*p.fieldAlpha/255.f*.85f;
   int col=mix_color(p.paper,p.field[0],w1);col=mix_color(col,p.field[1],w2);
   px[y*b.w+x]=0xff000000u|(unsigned)col;
  }
 }
 image_pixels(c,b,px,cw,ch);
}
/* Frosted panel: soft shadow, translucent fill and a bright edge. */
static void glass(Canvas *c,Box b,int radius,Palette p){
 for(int i=3;i>=1;i--)fill(c,box(b.x-i*2,b.y+i*3,b.w+i*4,b.h+i*2),radius+i*2,with_alpha(p.shade,p.dark?16:7));
 fill(c,b,radius,p.glass);
 rim(c,b,radius,p.glassEdge);
}
static void glass_thin(Canvas *c,Box b,int radius,Palette p){fill(c,b,radius,p.glassThin);rim(c,b,radius,p.glassEdge);}

static void circle(Canvas *c,int cx,int cy,int r,int rgb){fill(c,box(cx-r,cy-r,2*r,2*r),r,rgb);}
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
 if(hidden){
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
/* Clocks for the hover card, e.g. "تهران ۱۴:۳۵ ـ لندن ۱۱:۰۵"; set by the planner. */
static char hover_clocks[300];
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
 if(*hover_clocks){type(c,box(104,ry+2,WIDTH-104-MARGIN,20),hover_clocks,FOOTNOTE,BOLD,p.accent,LEADING,false);}
 if(rest>0){divider(c,MARGIN,top,CONTENT,p.edge);details_block(c,MARGIN,top+14,CONTENT,data,p,true,420);}
 return height;
}
#endif
