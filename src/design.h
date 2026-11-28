/* Shared geometry is in logical pixels. Native backends shape and measure Persian text. */
#ifndef ROOZPOD_DESIGN
#define ROOZPOD_DESIGN
#include "core.h"
#include <string.h>
#include <stdio.h>
#include <stdbool.h>
enum { WIDTH=380, SETTINGS_H=590, CONVERTER_H=372 };
enum { HOVER, SETTINGS, CONVERTER, FEEDS, EVENT_LIST };
enum { LEADING, CENTER, TRAILING };
enum { SOURCE=32,CLOSE=36,TAB_CAL=37,TAB_EVENTS=38,CONNECT=39,SAVE_FEEDS=40,SOURCES=41 };
typedef struct {int x,y,w,h;} Box;
typedef struct Canvas Canvas;
static void fill(Canvas*,Box,int radius,int rgb);
static void stroke(Canvas*,int,int,int,int,int rgb,int width);
static int type(Canvas*,Box,const char*,int size,bool bold,int rgb,int align,bool wrap);
static Box box(int x,int y,int w,int h){return (Box){x,y,w,h};}
#include "seasons.h"
static void divider(Canvas *c,int x,int y,int w,int color){fill(c,box(x,y,w,1),0,color);}
static void calendar_mark(Canvas*c,int x,int y,Palette p){
 int rim=mix_color(p.middle,0xffffff,.65f),face=mix_color(p.start,p.card,.62f);
 fill(c,box(x+2,y+3,34,34),10,mix_color(p.start,p.mark,.2f));
 fill(c,box(x,y,34,34),10,rim);fill(c,box(x+1,y+1,32,32),9,face);
 fill(c,box(x+8,y-1,3,6),2,rim);fill(c,box(x+23,y-1,3,6),2,rim);
 type(c,box(x+4,y+3,26,27),"۷",17,true,p.mark,CENTER,false);
 stroke(c,x+25,y+27,x+29,y+23,mix_color(p.start,p.mark,.40f),2);
}
static void header(Canvas *c,const char *title,Palette p){
 seasonal_surface(c,box(0,0,WIDTH,87),p);calendar_mark(c,WIDTH-58,25,p);
 type(c,box(62,14,WIDTH-137,23),"روزپاد",13,false,p.mark,LEADING,false);
 type(c,box(62,35,WIDTH-137,39),title,25,true,p.ink,LEADING,false);
 fill(c,box(20,26,32,32),16,mix_color(p.start,p.card,.50f));
 stroke(c,31,37,41,47,p.ink,2);stroke(c,41,37,31,47,p.ink,2);
}
static int settings_tab;
static const char *setting_names[]={"شمسی","میلادی","قمری","نمایش رویدادها","رویدادهای تقویم رسمی ایران","رویدادهای ایران باستان","رویدادهای بین‌المللی","اعلام تعطیلی رسمی","رویدادهای شخصی","رویدادهای شیعی","اصناف و مشاغل","نام دری ماه‌های شمسی","نام انگلیسی ماه‌های میلادی"};
static const int calendar_options[]={0,1,2,11,12,7},event_options[]={3,8,4,5,6,9,10};
static int option_count(void){return settings_tab?7:6;}
static int option_at(int i){return settings_tab?event_options[i]:calendar_options[i];}
static int is_category(int i){return i==4||i==5||i==6||i==8||i==9||i==10;}
static Box action_box(int page,int action){
 if(action==CLOSE)return box(17,23,38,38);
 if(page==SETTINGS){
  if(action==TAB_CAL || action==TAB_EVENTS)return box(action==TAB_CAL?190:23,106,167,35);
  if(action==SOURCES)return box(21,559,338,27);
  if(action==CONNECT)return box(21,488,338,44);
  for(int i=0;i<option_count();i++)if(option_at(i)==action)return box(21,161+45*i,338,44);
 }
 if(page==FEEDS && action==SAVE_FEEDS)return box(22,310,336,43);
 if(page==CONVERTER && action>=SOURCE && action<SOURCE+3)return box(24+(2-(action-SOURCE))*111,129,110,34);
 return box(0,0,0,0);
}
static void settings_page(Canvas*c,unsigned mask,Palette p){
 fill(c,box(0,0,WIDTH,SETTINGS_H),0,p.paper);header(c,"تنظیمات",p);
 fill(c,box(20,102,340,43),11,p.edge);
 for(int i=0;i<2;i++){Box b=action_box(SETTINGS,TAB_CAL+i);if(i==settings_tab)fill(c,b,8,p.accent);
 type(c,b,i?"رویدادها":"تقویم‌ها",15,i==settings_tab,i==settings_tab?p.onAccent:p.ink,CENTER,false);}
 fill(c,box(20,158,340,option_count()*45+5),12,p.card);
 for(int k=0;k<option_count();k++){
  int i=option_at(k),y=161+45*k;bool on=mask&(1u<<i),enabled=!is_category(i)||(mask&8);
  type(c,box(82,y,258,44),setting_names[i],16,i==3,enabled?p.ink:p.disabled,LEADING,false);
  fill(c,box(37,y+11,39,22),11,enabled&&on?p.accent:p.off);fill(c,box(on?56:40,y+14,16,16),8,0xffffff);
  if(k+1<option_count())divider(c,37,y+44,305,p.edge);
 }
 if(settings_tab){Box b=action_box(SETTINGS,CONNECT);fill(c,b,10,p.tint);type(c,b,"اتصال تقویم شخصی",16,true,p.ink,CENTER,false);
  type(c,box(22,540,336,33),feed_status(),14,false,p.muted,CENTER,false);
  type(c,action_box(SETTINGS,SOURCES),"منابع رویدادها",13,false,p.accent,CENTER,false);}
}
static void feed_page(Canvas*c,Palette p){
 fill(c,box(0,0,WIDTH,375),0,p.paper);header(c,"تقویم‌های شخصی",p);
 type(c,box(22,102,336,54),"نشانی خصوصی iCal را از تنظیمات تقویم کپی کنید. هر نشانی HTTPS را در یک سطر قرار دهید.",15,false,p.ink,LEADING,true);
 fill(c,box(20,162,340,112),10,p.card);
 type(c,box(24,277,330,26),"برای قطع اتصال، نشانی آن تقویم را حذف کنید.",13,false,p.muted,LEADING,false);
 Box b=action_box(FEEDS,SAVE_FEEDS);fill(c,b,10,p.accent);type(c,b,"ذخیره و همگام‌سازی",16,true,p.onAccent,CENTER,false);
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
 fill(c,box(0,0,WIDTH,CONVERTER_H),0,p.paper);header(c,"تبدیل تاریخ",p);
 type(c,box(24,96,332,25),"تقویم مبدأ",14,true,p.muted,LEADING,false);
 fill(c,box(20,125,340,42),11,p.edge);
 for(int i=0;i<3;i++){Box b=action_box(CONVERTER,SOURCE+i);if(i==source)fill(c,b,8,p.accent);
  type(c,b,calnames[i],15,i==source,i==source?p.onAccent:p.ink,CENTER,false);}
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
  if(!strncmp(line,"# ",2)&&ne<128)events[ne++]=line;
  else if(!strncmp(line,"• ",4)&&ne<128)events[ne++]=line+4;
  else if(strstr(line,"   ")){if(!primary)primary=line;else if(nd<2)dates[nd++]=line;}
  else if(!strncmp(line,"● ",4))holiday=line+4;
 }
 char *rows[3];int nr=0;
 if(primary)rows[nr++]=primary;
 for(int i=0;i<nd;i++)rows[nr++]=dates[i];
 int y=nr?50+nr*30+15:59;
 if(draw){
  seasonal_surface(c,box(0,0,WIDTH,y),p);
  type(c,box(102,13,252,32),weekday,20,true,p.ink,LEADING,false);
  char number[32]="";
  if(primary){const char *v=strstr(primary,"   ")+3;size_t n=strcspn(v," ");if(n<sizeof(number)){memcpy(number,v,n);number[n]=0;}}
  type(c,box(20,18,76,y-33),number,53,false,p.mark,CENTER,false);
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
 if(ne){if(draw){fill(c,box(0,y,WIDTH,42),0,p.paper);type(c,box(22,y+6,335,32),"رویدادهای امروز",14,true,p.muted,LEADING,false);}y+=42;
  for(int i=0;i<ne;i++){
   if(y>520){if(draw){fill(c,box(0,y,WIDTH,38),0,p.paper);type(c,box(20,y,338,38),"ادامه در منوی رویدادهای امروز",14,false,p.muted,LEADING,false);}y+=38;break;}
   if(!strncmp(events[i],"# ",2)){if(draw){fill(c,box(0,y,WIDTH,32),0,p.paper);type(c,box(20,y,336,32),events[i]+2,14,true,p.accent,LEADING,false);}y+=32;continue;}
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
