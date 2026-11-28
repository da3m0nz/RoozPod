/* Shared geometry is in logical pixels. Native backends shape and measure Persian text. */
#ifndef ROOZPOD_DESIGN
#define ROOZPOD_DESIGN
#include "core.h"
#include <string.h>
#include <stdio.h>
#include <stdbool.h>
enum { WIDTH=380, SETTINGS_H=568, CONVERTER_H=372 };
enum { HOVER, SETTINGS, CONVERTER };
enum { LEADING, CENTER, TRAILING };
enum { CLOSE=20, SOURCE=10 };
typedef struct {int x,y,w,h;} Box;
typedef struct {int paper,card,ink,muted,edge,accent,tint,off,disabled;} Palette;
static Palette palette(bool dark){
 return dark?(Palette){0x26231f,0x302c26,0xf6f0e5,0xcfc1ac,0x443d33,0xa07040,0x503d2c,0x585147,0xa29888}:
 (Palette){0xf8f5ee,0xfffdf8,0x322c25,0x766852,0xe5ddce,0x895c34,0xf1e3ce,0xc8c1b4,0x8d8375};
}
typedef struct Canvas Canvas;
static void fill(Canvas*,Box,int radius,int rgb);
static void stroke(Canvas*,int,int,int,int,int rgb,int width);
static int type(Canvas*,Box,const char*,int size,bool bold,int rgb,int align,bool wrap);
static Box box(int x,int y,int w,int h){return (Box){x,y,w,h};}
static void divider(Canvas *c,int x,int y,int w,int color){fill(c,box(x,y,w,1),0,color);}
static void calendar_mark(Canvas *c,int x,int y){
 fill(c,box(x,y+4,32,30),7,0xe9c57e); fill(c,box(x+2,y+6,28,26),5,0x493b2d);
 divider(c,x+2,y+13,28,0xe9c57e);
 fill(c,box(x+8,y,3,9),1,0xe9c57e);fill(c,box(x+21,y,3,9),1,0xe9c57e);
 for(int i=0;i<3;i++)fill(c,box(x+7+7*i,y+20,3,3),1,0xe9c57e);
}
static void header(Canvas *c,const char *title){
 fill(c,box(0,0,WIDTH,87),0,0x493b2d);
 calendar_mark(c,WIDTH-58,26);
 type(c,box(62,14,WIDTH-137,23),"روزپاد",13,false,0xead6b5,LEADING,false);
 type(c,box(62,35,WIDTH-137,39),title,25,true,0xffffff,LEADING,false);
 fill(c,box(20,26,32,32),16,0x605143);
 stroke(c,31,37,41,47,0xf4e9d8,2);stroke(c,41,37,31,47,0xf4e9d8,2);
}
static const int option_y[]={127,169,211,304,346,388,430,504};
static const char *setting_names[]={"شمسی","میلادی","قمری","نمایش مناسبت‌ها","ایرانی","ایران باستان","جهانی","اعلام تعطیلی رسمی"};
static Box action_box(int page,int action){
 if(action==CLOSE)return box(17,23,38,38);
 if(page==SETTINGS && action>=0 && action<8)return box(21,option_y[action],338,41);
 if(page==CONVERTER && action>=SOURCE && action<SOURCE+3)return box(24+(2-(action-SOURCE))*111,129,110,34);
 return box(0,0,0,0);
}
static void settings_page(Canvas*c,unsigned mask,Palette p){
 fill(c,box(0,0,WIDTH,SETTINGS_H),0,p.paper);header(c,"تنظیمات");
 type(c,box(23,94,334,28),"تقویم‌های نمایشی",14,true,p.muted,LEADING,false);
 type(c,box(23,270,334,28),"مناسبت‌ها",14,true,p.muted,LEADING,false);
 fill(c,box(20,125,340,130),12,p.card);fill(c,box(20,302,340,172),12,p.card);
 fill(c,box(20,501,340,49),12,p.card);
 for(int i=0;i<8;i++){
  int y=option_y[i];bool on=mask&(1u<<i),enabled=i<4||i>6||(mask&8);
  int indent=i>=4&&i<=6?13:0;
  type(c,box(92,y,247-indent,41),setting_names[i],16,i==3,enabled?p.ink:p.disabled,LEADING,false);
  if(indent)fill(c,box(335,y+18,5,5),2,p.accent);
  fill(c,box(37,y+10,39,22),11,enabled&&on?p.accent:p.off);
  fill(c,box((on?56:40),y+13,16,16),8,0xffffff);
  if(i!=2&&i!=6&&i!=7)divider(c,37,y+41,305,p.edge);
 }
}
static void numeric_date(int cal,int j,char out[32]){
 Date d=from_day(cal,j);char buf[24];snprintf(buf,sizeof(buf),"%04d/%02d/%02d",d.y,d.m,d.d);size_t n=0;
 for(char *s=buf;*s&&n<29;s++){if(*s>='0'&&*s<='9'){out[n++]=(char)0xdb;out[n++]=(char)(0xb0+*s-'0');}else out[n++]=*s;}out[n]=0;
}
static void date_row(Canvas*c,int y,char *line,Palette p){
 char *value=strstr(line,"   ");if(!value)return;*value=0;value+=3;
 type(c,box(272,y,67,39),line,14,false,p.muted,LEADING,false);
 type(c,box(37,y,228,39),value,16,true,p.ink,TRAILING,false);
}
static void converter_page(Canvas*c,int source,const char *input,Palette p){
 fill(c,box(0,0,WIDTH,CONVERTER_H),0,p.paper);header(c,"تبدیل تاریخ");
 type(c,box(24,96,332,25),"تقویم مبدأ",14,true,p.muted,LEADING,false);
 fill(c,box(20,125,340,42),11,p.edge);
 for(int i=0;i<3;i++){Box b=action_box(CONVERTER,SOURCE+i);if(i==source)fill(c,b,8,p.accent);
  type(c,b,calnames[i],15,i==source,i==source?0xffffff:p.ink,CENTER,false);}
 type(c,box(24,181,332,25),"سال / ماه / روز",14,true,p.muted,LEADING,false);
 fill(c,box(20,211,340,45),10,p.accent);fill(c,box(22,213,336,41),8,p.card);
 fill(c,box(20,272,340,84),12,p.card);
 char text[RP_TEXT];convert(source,input,text);
 if(!strstr(text,"   ")){type(c,box(36,280,308,68),text,14,false,p.ink,LEADING,true);return;}
 int y=274;for(char *line=strtok(text,"\n");line;line=strtok(NULL,"\n")){date_row(c,y,line,p);y+=40;}
 divider(c,38,314,304,p.edge);
}
static int hover_page(Canvas*c,const char *data,Palette p,bool draw){
 char buf[RP_TEXT];snprintf(buf,sizeof(buf),"%s",data);
 char *line=strtok(buf,"\n");if(!line)return 55;
 char *weekday=line,*primary=NULL,*dates[2]={0},*events[128],*holiday=NULL;int nd=0,ne=0;
 while((line=strtok(NULL,"\n"))){
  if(strstr(line,"   ")){if(!primary)primary=line;else if(nd<2)dates[nd++]=line;}
  else if(!strncmp(line,"● ",4))holiday=line+4;
  else if(!strncmp(line,"• ",4)&&ne<128)events[ne++]=line+4;
 }
 char *rows[3];int nr=0;
 if(primary)rows[nr++]=primary;
 for(int i=0;i<nd;i++)rows[nr++]=dates[i];
 int y=nr?50+nr*30+15:59;
 if(draw){
  fill(c,box(0,0,WIDTH,y),0,p.card);
  type(c,box(102,13,252,32),weekday,20,true,p.ink,LEADING,false);
  char number[32]="";
  if(primary){const char *v=strstr(primary,"   ")+3;size_t n=strcspn(v," ");if(n<sizeof(number)){memcpy(number,v,n);number[n]=0;}}
  type(c,box(20,18,76,y-33),number,53,false,p.accent,CENTER,false);
  for(int i=0;i<nr;i++){
   char *v=strstr(rows[i],"   ");*v=0;v+=3;
   int cal=!strcmp(rows[i],calnames[0])?0:!strcmp(rows[i],calnames[1])?1:2;
   char numeric[32];numeric_date(cal,today(),numeric);
   char *month=strchr(v,' ');if(!month)continue;month++;
   bool estimated=strstr(month,"(محاسباتی)")!=NULL;char *year=strchr(month,' ');if(year)*year=0;
   char caption[160];snprintf(caption,sizeof(caption),"%s%s",month,estimated?" (محاسباتی)":"");
   type(c,box(238,46+30*i,116,30),numeric,17,i==0,p.ink,LEADING,false);
   type(c,box(99,46+30*i,131,30),caption,16,false,p.muted,LEADING,false);
  }
  divider(c,22,y-1,336,p.edge);
 }
 if(holiday){if(draw){fill(c,box(0,y,WIDTH,40),0,0xfbe9e1);type(c,box(22,y,335,40),holiday,15,true,0x8a392d,LEADING,false);}y+=40;}
 if(ne){if(draw){fill(c,box(0,y,WIDTH,42),0,p.paper);type(c,box(22,y+6,335,32),"مناسبت‌های امروز",14,true,p.muted,LEADING,false);}y+=42;
  for(int i=0;i<ne;i++){
   Box b=box(23,y,312,0);
   int h=type(c,b,events[i],16,false,p.ink,LEADING,true)+12;
   if(draw){fill(c,box(0,y,WIDTH,h),0,p.paper);fill(c,box(346,y+12,6,6),3,p.accent);
    type(c,box(23,y,312,h),events[i],16,false,p.ink,LEADING,true);}y+=h;
  }
 }
 if(draw)fill(c,box(0,y,WIDTH,10),0,ne?p.paper:p.card);
 return y+10;
}
#endif
