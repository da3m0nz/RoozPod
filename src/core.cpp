#include "core.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <ctype.h>
/* primary: index of the same occasion in another category, or -1; the event is
   left out on days its primary is shown. */
typedef struct {int cal,group,rule,y,m,d,nth,weekday,offset,holiday,primary; const char *title;} Event;
#include "tables.h"
#include "sky.h"
template<class T, size_t N>
constexpr int count_of(const T (&)[N]) noexcept { return static_cast<int>(N); }
const char *group_names[]={"رویدادهای شخصی","رویدادهای تقویم رسمی ایران","رویدادهای ایران باستان","رویدادهای بین‌المللی","رویدادهای شیعی","اصناف و مشاغل"};
static const int group_bits[]={8,4,5,6,9,10};
static unsigned display_mask=ALL_OPTIONS;
static int personal_day;
static char private_titles[RP_TEXT];
void display_preferences(unsigned mask){display_mask=mask;}
void personal_events(int j,const char *titles){personal_day=j;snprintf(private_titles,sizeof(private_titles),"%s",titles?titles:"");}
static const char *dari[]={"حمل","ثور","جوزا","سرطان","اسد","سنبله","میزان","عقرب","قوس","جدی","دلو","حوت"};
static const char *english[]={"January","February","March","April","May","June","July","August","September","October","November","December"};
const char *calnames[]={"شمسی","میلادی","قمری"};
static const char *months[][12]={
 {"فروردین","اردیبهشت","خرداد","تیر","مرداد","شهریور","مهر","آبان","آذر","دی","بهمن","اسفند"},
 {"ژانویه","فوریه","مارس","آوریل","مه","ژوئن","ژوئیه","اوت","سپتامبر","اکتبر","نوامبر","دسامبر"},
 {"محرم","صفر","ربیع‌الاول","ربیع‌الثانی","جمادی‌الاول","جمادی‌الثانی","رجب","شعبان","رمضان","شوال","ذی‌القعده","ذی‌الحجه"}};
static const char *week[]={"شنبه","یکشنبه","دوشنبه","سه‌شنبه","چهارشنبه","پنجشنبه","جمعه"};
static int greg(Date t){
 int a=(14-t.m)/12,y=t.y+4800-a,m=t.m+12*a-3;
 return t.d+(153*m+2)/5+365*y+y/4-y/100+y/400-32045;
}
static int boundary(int cal,int y,int m){
 int index=(y-(cal==PERSIAN?1304:1264))*12+m-1;
 const int *table=cal==PERSIAN?solar:lunar;
 int n=cal==PERSIAN?count_of(solar):count_of(lunar);
 if(index>=0 && index<n)return table[index];
 if(cal!=HIJRI || index<0)return 0;
 /* Continue from the last Iranian month boundary with tabular month lengths. */
 int result=table[n-1];
 for(int i=n-1;i<index;i++){
  int year=1264+i/12,month=i%12+1;
  result+=29+(month%2 || (month==12 && (11*year+14)%30<11));
 }
 return result;
}
Date from_day(int cal,int j){
 if(cal==GREGORIAN){
  int a=j+32044,b=(4*a+3)/146097,c=a-(146097*b)/4,d=(4*c+3)/1461,e=c-(1461*d)/4,m=(5*e+2)/153;
  return Date{100*b+d-4800+m/10,m+3-12*(m/10),e-(153*m+2)/5+1};
 }
 if(j<solar[0] || j>=solar[count_of(solar)-1])return Date{};
 int low=0,high=cal==PERSIAN?count_of(solar)-1:12*(1600-1264);
 int origin=cal==PERSIAN?1304:1264;
 while(high-low>1){
  int mid=(low+high)/2;
  if(boundary(cal,origin+mid/12,mid%12+1)<=j)low=mid;else high=mid;
 }
 int y=origin+low/12,m=low%12+1;
 return Date{y,m,j-boundary(cal,y,m)+1};
}
int to_day(int cal,Date t){
 if(cal<0 || cal>2 || t.y<1 || t.y>2200 || t.m<1 || t.m>12 || t.d<1 || t.d>31)return 0;
 int j=cal==GREGORIAN?greg(t):boundary(cal,t.y,t.m)+t.d-1;
 if(j<solar[0] || j>=solar[count_of(solar)-1])return 0;
 Date r=from_day(cal,j);
 return r.y==t.y && r.m==t.m && r.d==t.d?j:0;
}
int today(void){
 time_t now=time(NULL);struct tm *t=localtime(&now);
 return greg(Date{t->tm_year+1900,t->tm_mon+1,t->tm_mday});
}
static void append(char *out,const char *s){
 size_t n=strlen(out);
 size_t take=strlen(s),room=RP_TEXT-1-n;
 if(take>room){take=room;while(take && ((unsigned char)s[take]&0xc0)==0x80)take--;}
 memcpy(out+n,s,take);out[n+take]=0;
}
void persian_text(const char *s,char *out,size_t size){
 size_t n=0;
 for(;*s && n+2<size;s++){
  if(*s>='0' && *s<='9'){out[n++]=(char)0xdb;out[n++]=(char)(0xb0+*s-'0');}
  else out[n++]=*s;
 }
 out[n]=0;
}
void day_number(int j,char out[32]){
 char buf[16];snprintf(buf,sizeof(buf),"%d",from_day(PERSIAN,j).d);persian_text(buf,out,32);
}
static void date_line(int cal,int j,char *out){
 Date d=from_day(cal,j);
 char buf[512],fa[1024];
 snprintf(buf,sizeof(buf),"%s   %d %s %d%s\n",calnames[cal],d.d,(cal==PERSIAN && (display_mask&DARI)?dari:cal==GREGORIAN && (display_mask&ENGLISH_MONTH)?english:months[cal])[d.m-1],d.y,
  cal==HIJRI && j>=boundary(PERSIAN,1406,1)?" (محاسباتی)":"");
 persian_text(buf,fa,sizeof(fa));append(out,fa);
}
static int matches(const Event *e,int j){
 int base=j-e->offset;
 Date d=from_day(e->cal,base);
 if(!d.y)return 0;
 if(e->rule==5)return base==greg(Date{d.y,e->m,e->d})+e->nth-1;
 if(e->rule==6){ /* Western Easter (anonymous Gregorian computus) */
  Date g=from_day(GREGORIAN,base);int y=g.y,a=y%19,b=y/100,c=y%100,dd=b/4,ee=b%4,f=(b+8)/25,gg=(b-f+1)/3;
  int h=(19*a+b-dd-gg+15)%30,i=c/4,k=c%4,l=(32+2*ee+2*i-h-k)%7,m=(a+11*h+22*l)/451;
  return base==greg(Date{y,(h+l-7*m+114)/31,(h+l-7*m+114)%31+1});
 }
 if(d.m!=e->m)return 0;
 int wd=(base+2)%7;
 switch(e->rule){
 case 0:return d.d==e->d;
 case 1:return d.y==e->y && d.d==e->d;
 case 2:return from_day(e->cal,base+1).m!=d.m;
 case 3:return wd==e->weekday && (d.d-1)/7+1==e->nth;
 default:return wd==e->weekday && from_day(e->cal,base+7).m!=d.m;
 }
}
Reminder reminders[MAX_REMINDERS]={};
void reminders_loaded(void){
 for(Reminder &r:reminders){r.title[sizeof(r.title)-1]=0;if(r.lead<0||r.lead>(2|REMINDER_COUNTDOWN)||(r.lead&3)>2){r.lead=0;r.lead_last=0;}}
}
int reminder_matches(const Reminder *r,int j){
 if(!r->title[0]||j<r->day)return 0;
 if(!r->repeat)return j==r->day;
 if(r->repeat==3)return 1;                    /* every day */
 if(r->repeat==4)return (j-r->day)%7==0;      /* every week, on the same weekday */
 Date a=from_day(PERSIAN,r->day),b=from_day(PERSIAN,j);
 return a.d==b.d && (r->repeat==1||a.m==b.m);
}
int day_holiday(int j){
 int wd=(j+2)%7;
 int holiday=wd==6;
 for(const Event& e:events)if(e.holiday && matches(&e,j)){
  if(e.cal==HIJRI && j>=boundary(PERSIAN,1406,1)){if(!holiday)holiday=2;}else holiday=1;
 }
 return holiday;
}
void date_label(int cal,int j,int numeric,char *out,size_t size){
 Date d=from_day(cal,j);out[0]=0;if(!d.y)return;
 char buf[256];
 const char *month=(cal==PERSIAN&&(display_mask&DARI)?dari:cal==GREGORIAN&&(display_mask&ENGLISH_MONTH)?english:months[cal])[d.m-1];
 if(numeric)snprintf(buf,sizeof(buf),"%04d/%02d/%02d",d.y,d.m,d.d);
 else snprintf(buf,sizeof(buf),"%d %s %d",d.d,month,d.y);
 persian_text(buf,out,size);
}
static bool shadowed(const Event &e,int j,unsigned mask){
 if(e.primary<0)return false;const Event &p=events[e.primary];
 return (mask&(1u<<group_bits[p.group]))&&matches(&p,j);
}
/* ---------- entertainment ---------- */
struct Release{int day,cat,postponed;char title[200],detail[120];};
enum { MAX_RELEASES=2000 };
static Release releases[MAX_RELEASES];
static int release_count;
const char *fun_labels[FUN_KINDS]={"بازی‌های ویدیویی","فیلم‌های سینمایی","سریال‌ها","آلبوم‌های موسیقی",
 "رویدادهای دنیای سرگرمی","رویدادهای دنیای سرگرمی","رویدادهای دنیای سرگرمی"};
const char *fun_names[FUN_KINDS]={"بازی‌های ویدیویی","فیلم‌های سینمایی","سریال‌ها","آلبوم‌های موسیقی",
 "رویدادهای فناوری و بازی","جشنواره‌ها و مراسم","رویدادهای ورزشی"};
int entertainment_load(const char *text,size_t n){
 static const char header[]="RoozPod entertainment 1";
 if(!text||n<sizeof(header)-1||strncmp(text,header,sizeof(header)-1))return -1;
 static const char *cats[FUN_KINDS]={"game","film","series","music","tech","show","sport"};
 int count=0;const char *p=text,*end=text+n;
 while(p<end&&count<MAX_RELEASES){
  const char *eol=(const char*)memchr(p,'\n',(size_t)(end-p));if(!eol)eol=end;
  char line[600];size_t len=(size_t)(eol-p);const char *start=p;p=eol<end?eol+1:end;
  if(len>=sizeof(line))continue;memcpy(line,start,len);line[len]=0;
  if(len&&line[len-1]=='\r')line[--len]=0;
  if(!len||line[0]=='#'||line[0]=='R')continue;
  char *f[5]={0};int k=0;f[k++]=line;
  for(char *c=line;*c&&k<5;c++)if(*c=='\t'){*c=0;f[k++]=c+1;}
  if(k<4||!*f[3]||strlen(f[3])>=sizeof(releases[0].title))continue;
  Date d={0,0,0};if(sscanf(f[0],"%d-%d-%d",&d.y,&d.m,&d.d)!=3)continue;
  int day=to_day(GREGORIAN,d),cat=-1;for(int c=0;c<FUN_KINDS;c++)if(!strcmp(f[1],cats[c]))cat=c;
  if(!day||cat<0)continue;
  Release &r=releases[count++];r.day=day;r.cat=cat;r.postponed=atoi(f[2]);   /* FUN_POSTPONED, FUN_ESTIMATED, FUN_FIRST_DAY, FUN_LAST_DAY */
  snprintf(r.title,sizeof(r.title),"%s",f[3]);snprintf(r.detail,sizeof(r.detail),"%s",k>4&&strlen(f[4])<sizeof(r.detail)?f[4]:"");
 }
 release_count=count;return count;
}
int entertainment_count(void){return release_count;}
/* A release as one line of its own:
   film "Title"; series "Title | S05"; game "Title | PS5 - PC"; album "Artist - Album"; event "Title | Place". */
static void release_title(const Release &r,char *out,size_t n){
 if(!r.detail[0]||r.cat==1)snprintf(out,n,"%s",r.title);
 else if(r.cat==3)snprintf(out,n,"%s - %s",r.detail,r.title);
 else snprintf(out,n,"%s | %s",r.title,r.detail);
}
void entertainment_status(int flags,char *out,size_t n){
 snprintf(out,n,"%s%s%s%s",flags&FUN_FIRST_DAY?" ـ آغاز":"",flags&FUN_LAST_DAY?" ـ روز پایانی":"",
  flags&FUN_ESTIMATED?" ـ تاریخ تقریبی":"",flags&FUN_POSTPONED?" ـ به تعویق افتاد":"");
}
static void release_line(const Release &r,char *out,size_t n){
 char title[400],status[160];release_title(r,title,sizeof(title));entertainment_status(r.postponed,status,sizeof(status));
 snprintf(out,n,"%s%s",title,status);
}
void entertainment_upcoming(unsigned mask,int start,int limit,char out[RP_TEXT]){
 out[0]=0;int shown=0;size_t w=0;
 for(int i=0;i<release_count&&shown<limit;i++){const Release &r=releases[i];
  if(r.day<start||!(mask&(FUN_GAMES<<r.cat)))continue;
  char text[400];release_title(r,text,sizeof(text));
  int len=snprintf(out+w,RP_TEXT-w,"%d\t%d\t%d\t%s\n",r.day,r.cat,r.postponed,text);if(len<0||w+(size_t)len>=RP_TEXT){out[w]=0;break;}
  w+=(size_t)len;shown++;
 }
}
void entertainment_counts(int j,unsigned mask,char *out,size_t n){
 int count[5]={0};   /* games, films, series, albums, events */
 for(int i=0;i<release_count;i++){const Release &r=releases[i];if(r.day==j&&(mask&(FUN_GAMES<<r.cat)))count[r.cat<4?r.cat:4]++;}
 static const char *units[5]={"بازی","فیلم","سریال","آلبوم","رویداد"};
 char raw[200]="";size_t w=0;
 for(int k=0;k<5;k++)if(count[k]){int len=snprintf(raw+w,sizeof(raw)-w,"%s%d %s",w?" ـ ":"",count[k],units[k]);if(len>0&&w+(size_t)len<sizeof(raw))w+=(size_t)len;}
 persian_text(raw,out,n);
}
/* Case-insensitive for Latin letters: titles are in their original language. */
static bool contains_text(const char *hay,const char *needle){
 size_t n=strlen(needle),h=strlen(hay);if(!n||n>h)return false;
 for(size_t i=0;i+n<=h;i++){size_t k=0;
  while(k<n){unsigned char a=(unsigned char)hay[i+k],b=(unsigned char)needle[k];
   if(a<128&&b<128){if(tolower(a)!=tolower(b))break;}else if(a!=b)break;k++;}
  if(k==n)return true;}
 return false;
}

void event_search(const char *query,int start,unsigned mask,char out[RP_TEXT]){
 out[0]=0;if(!query||!*query)return;
 for(int delta=0;delta<=731;delta++){   /* two years: tournaments are announced early */
  int j=start+delta;if(!from_day(PERSIAN,j).y)break;
  /* "weekday، date[ ـ status] ـ N روز دیگر — title": the date in Persian digits, the title as written
     (an English title keeps its own digits, as on «پیش رو»). */
  auto add=[&](const char *title,const char *status=""){char date[150],buf[1200],line[1600];date_label(0,j,0,date,sizeof(date));
   snprintf(buf,sizeof(buf),"%s، %s%s ـ %d روز دیگر — ",week[(j+2)%7],date,status,delta);
   persian_text(buf,line,sizeof(line));append(out,line);append(out,title);append(out,"\n");};
  for(const Event& e:events)if((mask&(1u<<group_bits[e.group]))&&strstr(e.title,query)&&matches(&e,j)&&!shadowed(e,j,mask))add(e.title);
  if(mask&256)for(const Reminder& r:reminders)if(reminder_matches(&r,j)&&strstr(r.title,query))add(r.title);
  for(int i=0;i<release_count;i++){const Release &r=releases[i];
   if(r.day==j&&(mask&(FUN_GAMES<<r.cat))&&contains_text(r.title,query)){char t[400],status[160];release_title(r,t,sizeof(t));entertainment_status(r.postponed,status,sizeof(status));add(t,status);}}
  if(strlen(out)>RP_TEXT-1600)break;
 }
 if(!*out)append(out,"تا دو سال آینده رویدادی پیدا نشد.");
}
void summary(int j,unsigned mask,char out[RP_TEXT]){
 out[0]=0;
 if(!from_day(PERSIAN,j).y){append(out,"تاریخ خارج از بازهٔ پشتیبانی است");return;}
 int wd=(j+2)%7;
 append(out,week[wd]);append(out,"\n");
 for(int c=0;c<3;c++)if(mask&(1u<<c))date_line(c,j,out);
 int holiday=day_holiday(j);
 if(holiday && (mask&128))append(out,holiday==2?"● تعطیلی قمری پیش‌بینی‌شده\n":"● تعطیل رسمی\n");
 if(mask&8)for(int g=0;g<6;g++){
  if(!(mask&(1u<<group_bits[g])))continue;
  bool heading=false;
  auto event_line=[&](const char *title){
   if(!heading){append(out,"# ");append(out,group_names[g]);append(out,"\n");heading=true;}
   append(out,"• ");append(out,title);append(out,"\n");
  };
  if(g==0)for(const Reminder& r:reminders)if(reminder_matches(&r,j))event_line(r.title);
  if(g==0 && j==personal_day){
   char copy[RP_TEXT];snprintf(copy,sizeof(copy),"%s",private_titles);
   for(char *p=copy;*p;){char *next=strchr(p,'\n');if(next)*next=0;if(*p)event_line(p);if(!next)break;p=next+1;}
  }
  for(const Event& e:events)if(e.group==g && matches(&e,j)&&!shadowed(e,j,mask))event_line(e.title);
 }
 for(int c=0;c<FUN_KINDS;c++)if(mask&(FUN_GAMES<<c)){
  bool heading=false;
  for(int i=0;i<release_count;i++){const Release &r=releases[i];if(r.day!=j||r.cat!=c)continue;
   if(!heading){append(out,"# ");append(out,fun_names[c]);append(out,"\n");heading=true;}
   char t[400];release_line(r,t,sizeof(t));append(out,"• ");append(out,t);append(out,"\n");}
 }
 /* After the events, so a long day keeps its events and shortens the sky. */
 if(!(mask&NO_SKY))sky_summary(j,out);
 size_t n=strlen(out);if(n && out[n-1]=='\n')out[n-1]=0;
}
/* ---------- sky ---------- */
static const char *signs[]={"حمل","ثور","جوزا","سرطان","اسد","سنبله","میزان","عقرب","قوس","جدی","دلو","حوت"};
static const char *animals[]={"موش","گاو","پلنگ","خرگوش","نهنگ","مار","اسب","گوسفند","میمون","مرغ","سگ","خوک"};
static void clock_text(time_t t,char *out,size_t n){
 t+=30;struct tm l=*localtime(&t);char raw[16];snprintf(raw,sizeof(raw),"%02d:%02d",l.tm_hour,l.tm_min);persian_text(raw,out,n);
}
static void sky_line(char *out,const char *text){
 char fa[512];persian_text(text,fa,sizeof(fa));append(out,"• ");append(out,fa);append(out,"\n");
}
void sky_summary(int j,char out[RP_TEXT]){
 Date p=from_day(PERSIAN,j),g=from_day(GREGORIAN,j);if(!p.y)return;
 struct tm civil={};civil.tm_year=g.y-1900;civil.tm_mon=g.m-1;civil.tm_mday=g.d;civil.tm_isdst=-1;
 time_t from=mktime(&civil);civil.tm_mday++;civil.tm_isdst=-1;time_t until=mktime(&civil);
 if(from==(time_t)-1||until<=from)return;
 append(out,"# آسمان\n");
 char line[512],a[32],b[32];
 /* Order: the moment-bound facts first, so a full card keeps them. */
 /* Equinoxes and solstices. */
 static const char *seasons[]={"لحظهٔ تحویل سال","آغاز تابستان (انقلاب تابستانی)","آغاز پاییز (اعتدال پاییزی)","آغاز زمستان (انقلاب زمستانی)"};
 for(int q=0;q<4;q++){time_t t=sky::season_start(g.y,q);
  if(t>=from&&t<until){clock_text(t,a,sizeof(a));
   if(q==0)snprintf(line,sizeof(line),"%s %d: ساعت %s",seasons[0],p.m==1?p.y:p.y+1,a);
   else snprintf(line,sizeof(line),"%s: ساعت %s",seasons[q],a);
   sky_line(out,line);}}
 /* Moon's sign, its change during the day, and Qamar dar Aqrab. */
 auto sign_at=[](time_t t){return (int)(sky::moon_longitude(sky::jde(t))/30)%12;};
 int s0=sign_at(from),s1=sign_at(until-1);time_t change=0;
 if(s0!=s1)for(time_t t=from;t<until;t+=3600){time_t n=t+3600<until?t+3600:until;
  if(sign_at(t)!=sign_at(n)){change=sky::crossing(t,n,[&](time_t x){return sign_at(x)==sign_at(t);});break;}}
 if(change){clock_text(change,a,sizeof(a));snprintf(line,sizeof(line),"ماه در برج %s، از ساعت %s در برج %s",signs[s0],a,signs[s1]);}
 else snprintf(line,sizeof(line),"ماه در برج %s",signs[s0]);
 char moon_line[512];snprintf(moon_line,sizeof(moon_line),"%s",line);
 if(s0==7||s1==7){
  if(s0==7&&s1==7)snprintf(line,sizeof(line),"قمر در عقرب، تمام روز");
  else if(s1==7){clock_text(change,a,sizeof(a));snprintf(line,sizeof(line),"قمر در عقرب، از ساعت %s",a);}
  else{clock_text(change,b,sizeof(b));snprintf(line,sizeof(line),"قمر در عقرب، تا ساعت %s",b);}
  sky_line(out,line);
 }
 /* Moon phase at noon; principal phases that fall in the day. The line starts
    with \x01 and the elongation in three digits for the phase drawing. */
 time_t noon=from+(until-from)/2;double e=sky::elongation(noon);
 static const char *phases[]={"محاق","هلال افزاینده","تربیع اول","کوژ افزاینده","بدر","کوژ کاهنده","تربیع دوم","هلال کاهنده"};
 const char *named=NULL;time_t when=0;
 for(int q=0;q<4&&!named;q++){
  double target=q*90.0;
  auto before=[&](time_t t){return sky::norm(sky::elongation(t)-target+180)<180;};
  for(time_t t=from;t<until;t+=3600){time_t n=t+3600<until?t+3600:until;
   if(before(t)&&!before(n)&&sky::norm(sky::elongation(n)-target)<20){when=sky::crossing(t,n,before);named=q==0?"ماه نو":q==1?"تربیع اول":q==2?"ماه کامل (بدر)":"تربیع دوم";break;}}
 }
 int lit=(int)lround((1-cos(sky::rad(e)))*50);
 if(named){clock_text(when,a,sizeof(a));snprintf(line,sizeof(line),"\x01%03d%s در ساعت %s",(int)e,named,a);}
 else snprintf(line,sizeof(line),"\x01%03d%s ـ %d٪ روشن",(int)e,phases[(int)(sky::norm(e+22.5)/45)%8],lit);
 {char fa[512];persian_text(line+4,fa,sizeof(fa));char head[8];memcpy(head,line,4);head[4]=0;
  append(out,"• ");append(out,head);append(out,fa);append(out,"\n");}
 /* Sun's sign follows the Solar Hijri month; the animal year turns at Nowruz. */
 snprintf(line,sizeof(line),"خورشید در برج %s ـ سال %s",signs[p.m-1],animals[(p.y+5)%12]);sky_line(out,line);
 sky_line(out,moon_line);
}

int parse_date(int cal,const char *input){
 char ascii[64];size_t n=0;
 for(const unsigned char *p=(const unsigned char*)input;*p;p++){
  if(n+1>=sizeof(ascii))goto invalid;
  if((*p==0xdb && p[1]>=0xb0 && p[1]<=0xb9) || (*p==0xd9 && p[1]>=0xa0 && p[1]<=0xa9)){
   ascii[n++]='0'+(p[1]&15);p++;
  }else if(*p=='-' || *p=='/')ascii[n++]='/';
  else if(*p>='0' && *p<='9')ascii[n++]=*p;
  else goto invalid;
 }
 ascii[n]=0;Date d;char extra;
 if(sscanf(ascii,"%4d/%2d/%2d%c",&d.y,&d.m,&d.d,&extra)==3){
  return to_day(cal,d);
 }
 invalid:return 0;
}
void convert(int cal,const char *input,char out[RP_TEXT]){
 int j=parse_date(cal,input);
 if(j){out[0]=0;for(int c=0;c<3;c++)if(c!=cal)date_line(c,j,out);return;}
 snprintf(out,RP_TEXT,"تاریخ معتبر وارد کنید، مانند ۱۴۰۵/۰۹/۰۷\nبازهٔ تبدیل از ۱۳۰۴ تا ۱۴۹۸ شمسی است.");
}
