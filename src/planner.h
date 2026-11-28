#ifndef RP_PLANNER_H
#define RP_PLANNER_H
/* Shared view model. Both native front ends use the same geometry and text. */
enum { MONTH, SEARCH, NOTES, GENERAL };
enum { LABEL, BUTTON, EDIT, OUTPUT };
enum { PREFS=1,HOME_PAGE,FIND_PAGE,NOTE_PAGE,PREV_MONTH,NEXT_MONTH,TODAY_BTN,COPY_LONG,COPY_SHORT,
 COPY_CAL,FIND_BTN,REPEAT_BTN,SAVE_NOTE,OLDER_NOTE,NEWER_NOTE,DELETE_NOTE,THEME_BTN,LOGIN_BTN,
 ALERT_BTN,LANG_BTN,EVENT_BTN,CONVERT_BTN,QUERY,TITLE_INPUT,CLOCK_INPUT,DAY_FIRST=40 };
typedef struct {Box bounds;int id,kind,style;char text[1024];} Part;
typedef struct {Part parts[80];int count,page,day,cal,repeat,index,appearance,login,alert;
 char feedback[256],result[RP_TEXT],query[256];} Planner;
static Planner planner;
static const char *page_names[]={"تقویم ماه","جست‌وجوی رویدادها","یادآور آفلاین","تنظیمات عمومی"};
static const char *repeats[]={"یک‌بار","هر ماه","هر سال"};
static void part(int kind,int id,int x,int y,int w,int h,const char *text,int style){
 Part *p=&planner.parts[planner.count++];p->bounds=box(x,y,w,h);p->kind=kind;p->id=id;p->style=style;
 snprintf(p->text,sizeof(p->text),"%s",text);
}
static void button(int id,int x,int y,int w,const char *s,int style){part(BUTTON,id,x,y,w,34,s,style);}
static void label(int x,int y,int w,const char *s){part(LABEL,0,x,y,w,32,s,0);}
static void set_page(int page){planner.page=page;planner.feedback[0]=0;if(!planner.day)planner.day=today();}
static void day_snapshot(unsigned mask,char out[RP_TEXT]);
static void planner_layout(unsigned mask){
 Planner *v=&planner;v->count=0;
 button(PREFS,18,15,40,"⚙",1);label(64,16,292,page_names[v->page]);
 button(HOME_PAGE,272,62,89,"تقویم ماه",v->page==MONTH);
 button(FIND_PAGE,145,62,120,"جست‌وجو",v->page==SEARCH);
 button(NOTE_PAGE,18,62,120,"یادآور",v->page==NOTES);
 if(v->page==MONTH){
  Date d=from_day(PERSIAN,v->day);int first=v->day-d.d+1,offset=(first+2)%7;
  char heading[128];date_label(0,v->day,0,heading,sizeof(heading));label(85,110,210,heading);
  button(PREV_MONTH,306,110,54,"قبلی",0);button(NEXT_MONTH,18,110,58,"بعدی",0);
  const char *wd[]={"ش","ی","د","س","چ","پ","ج"};
  for(int i=0;i<7;i++)part(LABEL,0,316-49*i,150,44,30,wd[i],3);
  for(int n=1;n<=31;n++){int j=first+n-1;if(from_day(PERSIAN,j).m!=d.m)break;
   int pos=offset+n-1;char num[32];day_number(j,num);
   button(DAY_FIRST+n,316-(pos%7)*49,183+(pos/7)*38,43,num,j==v->day?1:day_holiday(j)?2:0);}
  button(TODAY_BTN,288,421,72,"امروز",0);button(COPY_CAL,202,421,80,calnames[v->cal],0);
  button(COPY_LONG,112,421,84,"کپی متنی",0);button(COPY_SHORT,18,421,88,"کپی عددی",0);
  prepare_agenda(v->day,time(NULL));if(v->day==today())day_snapshot(mask,v->result);else summary(v->day,mask,v->result);
  part(OUTPUT,0,18,467,342,148,"",0);
 }else if(v->page==SEARCH){
  label(18,115,342,"نام رویداد، مانند یلدا یا روز پزشک");part(EDIT,QUERY,100,154,260,36,v->query,0);
  button(FIND_BTN,18,155,76,"جست‌وجو",1);part(OUTPUT,0,18,210,342,405,"",0);
 }else if(v->page==NOTES){
  char date[144];date_label(0,v->day,0,date,sizeof(date));label(18,112,342,date);
  label(18,150,342,"عنوان یادآور");part(EDIT,TITLE_INPUT,18,185,342,36,"",0);
  label(18,228,342,"ساعت محلی (ساعت:دقیقه)");part(EDIT,CLOCK_INPUT,210,265,150,36,"۰۹:۰۰",0);
  button(REPEAT_BTN,18,266,178,repeats[v->repeat],0);button(SAVE_NOTE,18,315,342,"ذخیرهٔ یادآور برای این تاریخ",1);
  label(18,369,342,"یادآورهای ذخیره‌شده");int count=0;
  for(int i=0;i<MAX_REMINDERS;i++)if(reminders[i].title[0])count++;
  if(count){Reminder *r=&reminders[v->index];if(!r->title[0]){for(int i=0;i<MAX_REMINDERS;i++)if(reminders[i].title[0]){v->index=i;break;}r=&reminders[v->index];}
   char buf[700],fa[900];date_label(0,r->day,0,date,sizeof(date));snprintf(buf,sizeof(buf),"%s\n%s · %02d:%02d · %s",r->title,date,r->minute/60,r->minute%60,repeats[r->repeat]);
   persian_text(buf,fa,sizeof(fa));snprintf(v->result,RP_TEXT,"%s",fa);part(OUTPUT,0,18,411,342,93,"",0);
   button(OLDER_NOTE,268,521,92,"قبلی",0);button(NEWER_NOTE,162,521,98,"بعدی",0);button(DELETE_NOTE,18,521,132,"حذف یادآور",2);
  }else label(18,413,342,"هنوز یادآوری ثبت نشده است.");
 }else{
  const char *modes[]={"همراه سیستم","روشن","تیره"};
  label(184,128,177,"ظاهر برنامه");button(THEME_BTN,18,127,156,modes[v->appearance],0);
  label(152,190,208,"اجرای خودکار هنگام ورود");button(LOGIN_BTN,18,189,117,v->login?"فعال":"غیرفعال",v->login);
  label(122,252,238,"اعلان ۱۰ دقیقه پیش از قرار");button(ALERT_BTN,18,251,100,v->alert?"فعال":"غیرفعال",v->alert);
  button(LANG_BTN,18,330,342,"تقویم‌ها و برگردان نام ماه‌ها",0);button(EVENT_BTN,18,378,342,"رویدادها و تقویم‌های شخصی",0);button(CONVERT_BTN,18,426,342,"تبدیل تاریخ",0);
 }
 label(18,622,342,v->feedback);
}
static void planner_paint(Canvas *c,Palette p){
 fill(c,box(0,0,WIDTH,660),0,p.paper);seasonal_surface(c,box(0,0,WIDTH,60),p);
 for(int i=0;i<planner.count;i++){Part *a=&planner.parts[i];Box b=a->bounds;
  if(a->kind==EDIT||a->kind==OUTPUT)continue;
  if(a->kind==BUTTON)fill(c,b,9,a->style==1?p.accent:a->style==2?p.tint:p.card);
  if(a->id==PREFS){
   int cx=b.x+b.w/2,cy=b.y+b.h/2;
   const int dx[]={0,6,9,6,0,-6,-9,-6},dy[]={-9,-6,0,6,9,6,0,-6};
   for(int k=0;k<8;k++)stroke(c,cx+dx[k]*2/3,cy+dy[k]*2/3,cx+dx[k],cy+dy[k],p.onAccent,3);
   fill(c,box(cx-8,cy-8,16,16),8,p.onAccent);fill(c,box(cx-4,cy-4,8,8),4,p.accent);continue;
  }
  type(c,b,a->text,15,a->style==1,a->style==1?p.onAccent:a->style==2?0xb24e43:p.ink,a->kind==BUTTON||a->style==3?CENTER:LEADING,false);
 }
}
static void shift_month(int direction){
 Date d=from_day(PERSIAN,planner.day);d.m+=direction;if(d.m==0){d.m=12;d.y--;}if(d.m==13){d.m=1;d.y++;}
 while(d.d){int j=to_day(PERSIAN,d);if(j){planner.day=j;return;}d.d--;}
}
static int clock_minute(const char *s){
 char ascii[12];int n=0;
 for(const unsigned char *p=(const unsigned char*)s;*p;p++){if(n>=5)return -1;
 if(*p==0xdb&&p[1]>=0xb0&&p[1]<=0xb9){ascii[n++]='0'+(p[1]&15);p++;}else if((*p>='0'&&*p<='9')||*p==':')ascii[n++]=*p;else return -1;}
 ascii[n]=0;if(n<4||ascii[n-3]!=':')return -1;
 for(int i=0;i<n;i++)if(i!=n-3&&(ascii[i]<'0'||ascii[i]>'9'))return -1;
 int h=atoi(ascii),m=atoi(ascii+n-2);if(h>23||m>59)return -1;return h*60+m;
}
static const char *add_reminder(const char *title,const char *clock){
 int m=clock_minute(clock);if(!title[0]||strlen(title)>=sizeof(reminders[0].title)||m<0)return "عنوان و ساعت معتبر وارد کنید.";
 for(int i=0;i<MAX_REMINDERS;i++)if(!reminders[i].title[0]){
  Reminder *r=&reminders[i];r->day=planner.day;r->minute=m;r->repeat=planner.repeat;r->last=0;memcpy(r->title,title,strlen(title)+1);planner.index=i;return "یادآور ذخیره شد.";}
 return "فهرست یادآورها پر است.";
}
static void browse_note(int dir){for(int k=0;k<MAX_REMINDERS;k++){planner.index=(planner.index+MAX_REMINDERS+dir)%MAX_REMINDERS;if(reminders[planner.index].title[0])break;}}
static void next_caption(unsigned mask,time_t now,char *out,size_t size){
 out[0]=0;if((mask&264)!=264||!next_start||next_start<now)return;
 struct tm t=*localtime(&next_start);char buf[1340];long minutes=(long)((next_start-now+59)/60);
 snprintf(buf,sizeof(buf),"قرار بعدی · %s · %02d:%02d · %ld دقیقه دیگر",next_title,t.tm_hour,t.tm_min,minutes);
 persian_text(buf,out,size);
}
#endif
