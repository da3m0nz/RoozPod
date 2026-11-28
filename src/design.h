/* Shared drawing vocabulary. Geometry is in logical points; each backend
 * provides fill, stroke, type, image_pixels and pixel_density. */
#ifndef ROOZPOD_DESIGN
#define ROOZPOD_DESIGN
#include "core.h"
#include <string.h>
#include <stdio.h>
#include <stdbool.h>
#include "theme.h"

enum { WIDTH=360, CONTENT=WIDTH-2*MARGIN };
enum { LEADING, CENTER, TRAILING };
typedef struct {int x,y,w,h;} Box;
typedef struct Canvas Canvas;
static void fill(Canvas*,Box,int radius,int rgb);
static void stroke(Canvas*,int,int,int,int,int rgb,int width);
static int type(Canvas*,Box,const char*,int size,bool bold,int rgb,int align,bool wrap);
static Box box(int x,int y,int w,int h){return (Box){x,y,w,h};}

static void circle(Canvas *c,int cx,int cy,int r,int rgb){fill(c,box(cx-r,cy-r,2*r,2*r),r,rgb);}
static void divider(Canvas *c,int x,int y,int w,int rgb){fill(c,box(x,y,w,1),0,rgb);}

/* Glyphs drawn with strokes so they look identical on both systems. */
enum { ICON_NONE, ICON_GEAR, ICON_FORWARD, ICON_BACKWARD, ICON_SEARCH, ICON_CLOSE, ICON_TRASH };
static void chevron(Canvas *c,int cx,int cy,int dir,int rgb){
 /* dir>0 points right, dir<0 points left. */
 stroke(c,cx-3*dir,cy-6,cx+3*dir,cy,rgb,2);
 stroke(c,cx+3*dir,cy,cx-3*dir,cy+6,rgb,2);
}
static void icon(Canvas *c,int kind,int cx,int cy,int rgb,int background){
 if(kind==ICON_GEAR){
  static const int dx[]={0,6,9,6,0,-6,-9,-6},dy[]={-9,-6,0,6,9,6,0,-6};
  for(int k=0;k<8;k++)stroke(c,cx+dx[k]*2/3,cy+dy[k]*2/3,cx+dx[k],cy+dy[k],rgb,3);
  circle(c,cx,cy,7,rgb);circle(c,cx,cy,3,background);
 }else if(kind==ICON_FORWARD||kind==ICON_BACKWARD){
  /* In a right-to-left interface "forward" in time points left. */
  chevron(c,cx,cy,kind==ICON_FORWARD?-1:1,rgb);
 }else if(kind==ICON_SEARCH){
  circle(c,cx+1,cy-1,7,rgb);circle(c,cx+1,cy-1,5,background);stroke(c,cx-4,cy+4,cx-8,cy+8,rgb,2);
 }else if(kind==ICON_CLOSE){
  stroke(c,cx-4,cy-4,cx+4,cy+4,rgb,2);stroke(c,cx+4,cy-4,cx-4,cy+4,rgb,2);
 }else if(kind==ICON_TRASH){
  fill(c,box(cx-6,cy-6,12,2),1,rgb);fill(c,box(cx-2,cy-8,4,2),1,rgb);
  fill(c,box(cx-5,cy-3,10,11),2,rgb);fill(c,box(cx-3,cy-3,6,9),1,background);
  fill(c,box(cx-1,cy-2,2,7),1,rgb);
 }
}

static const char *setting_names[]={"شمسی","میلادی","قمری","نمایش رویدادها","رویدادهای تقویم رسمی ایران",
 "رویدادهای ایران باستان","رویدادهای بین‌المللی","نشان دادن تعطیلات رسمی","رویدادهای شخصی","رویدادهای شیعی",
 "اصناف و مشاغل","نام دری ماه‌های شمسی","نام انگلیسی ماه‌های میلادی"};
static int is_category(int i){return i==4||i==5||i==6||i==8||i==9||i==10;}

static void numeric_date(int cal,int j,char out[32]){
 Date d=from_day(cal,j);char buf[24];snprintf(buf,sizeof(buf),"%04d/%02d/%02d",d.y,d.m,d.d);size_t n=0;
 for(char *s=buf;*s&&n<29;s++){if(*s>='0'&&*s<='9'){out[n++]=(char)0xdb;out[n++]=(char)(0xb0+*s-'0');}else out[n++]=*s;}
 out[n]=0;
}

/* The value part of a summary line such as "میلادی   ۲۸ نوامبر ۲۰۲۶". */
static const char *date_value(const char *line){const char *v=strstr(line,"   ");return v?v+3:NULL;}

/* Event text column width, shared with tools/type_atlas.py (EVENT_WIDTH). */
enum { EVENT_WIDTH=286 };

/* Holiday notice, event groups and events of a summary, below its dates.
 * Returns the height used; stops at `limit` and reports what was left out. */
static int details_block(Canvas *c,int x,int y,int w,const char *text,Palette p,bool draw,int limit){
 char buf[RP_TEXT];snprintf(buf,sizeof(buf),"%s",text);
 int top=y,events=0,hidden=0;bool first=true;
 for(char *line=strtok(buf,"\n");line;line=strtok(NULL,"\n")){
  if(first){first=false;continue;}            /* weekday */
  if(date_value(line))continue;               /* calendar rows are drawn by the caller */
  if(!strncmp(line,"● ",4)){
   if(draw){fill(c,box(x,y,w,30),8,p.redTint);circle(c,x+w-14,y+15,4,p.red);
    type(c,box(x+10,y,w-34,30),line+4,FOOTNOTE,true,p.red,LEADING,false);}
   y+=38;continue;
  }
  if(!strncmp(line,"# ",2)){
   if(y-top+60>limit){hidden++;continue;}
   if(y>top)y+=6;
   if(draw)type(c,box(x,y,w,20),line+2,CAPTION,true,p.muted,LEADING,false);
   y+=24;continue;
  }
  const char *title=!strncmp(line,"• ",4)?line+4:line;
  int h=type(c,box(x,0,EVENT_WIDTH,0),title,BODY,false,p.ink,LEADING,true);
  if(h<22)h=22;
  if(y-top+h+30>limit){hidden++;continue;}
  if(draw){circle(c,x+w-4,y+11,3,p.accent);type(c,box(x+w-14-EVENT_WIDTH,y,EVENT_WIDTH,h),title,BODY,false,p.ink,LEADING,true);}
  y+=h+6;events++;
 }
 if(hidden){
  char more[96],fa[160];snprintf(more,sizeof(more),"و %d مورد دیگر",hidden);persian_text(more,fa,sizeof(fa));
  if(draw)type(c,box(x,y,w,22),fa,FOOTNOTE,false,p.muted,LEADING,false);
  y+=24;
 }
 (void)events;
 return y-top;
}

/* Floating card shown while the pointer rests on the tray or menu bar icon. */
static int hover_page(Canvas *c,const char *data,Palette p,bool draw){
 char buf[RP_TEXT];snprintf(buf,sizeof(buf),"%s",data);
 char *rows[3];int nr=0;char weekday[64]="";
 int index=0;
 for(char *line=strtok(buf,"\n");line;line=strtok(NULL,"\n"),index++){
  if(!index){snprintf(weekday,sizeof(weekday),"%s",line);continue;}
  if(date_value(line)&&nr<3)rows[nr++]=line;
 }
 if(draw)fill(c,box(0,0,WIDTH,2000),0,p.card);
 char number[32]="";day_number(today(),number);
 if(draw){
  fill(c,box(MARGIN,16,68,68),16,p.tint);
  type(c,box(MARGIN,16,68,68),number,HERO,true,p.accent,CENTER,false);
  type(c,box(100,14,WIDTH-100-MARGIN,28),weekday,TITLE,true,p.ink,LEADING,false);
 }
 int y=44;
 for(int i=0;i<nr;i++){
  if(draw)type(c,box(100,y,WIDTH-100-MARGIN,22),date_value(rows[i]),i?FOOTNOTE:BODY,i==0,i?p.muted:p.ink,LEADING,false);
  y+=i?20:24;
 }
 if(y<92)y=92;
 int rest=details_block(c,MARGIN,y+12,CONTENT,data,p,false,420);
 if(rest>0){
  if(draw){divider(c,MARGIN,y,CONTENT,p.edge);details_block(c,MARGIN,y+12,CONTENT,data,p,true,420);}
  y+=12+rest;
 }
 return y+6;
}
#endif
