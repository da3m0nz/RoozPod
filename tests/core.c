#include "../src/core.h"
#include <assert.h>
#include <string.h>
#include <stdio.h>
int main(void){
 int j=to_day(GREGORIAN,(Date){2026,11,28});
 assert(j && j==to_day(PERSIAN,(Date){1405,9,7}));
 for(int k=to_day(PERSIAN,(Date){1304,1,1});k<=to_day(PERSIAN,(Date){1498,12,30});k++)
  for(int c=0;c<3;c++)assert(to_day(c,from_day(c,k))==k);
 char text[RP_TEXT];summary(j,255,text);puts(text);assert(strstr(text,"شنبه") && strstr(text,"نیروی دریایی"));
 summary(to_day(PERSIAN,(Date){1405,1,1}),128,text);assert(strstr(text,"تعطیل رسمی") && !strstr(text,"نوروز"));
 convert(0,"۱۴۰۵/۰۹/۰۷",text);assert(strstr(text,"۲۸ نوامبر ۲۰۲۶"));
 convert(0,"۱۴۰۵/۱۲/۳۰",text);assert(strstr(text,"معتبر"));
 assert(!to_day(1,(Date){2025,2,29}));
 const int examples[][2]={{1,1},{2,14},{10,31},{12,25}};
 const char *names[]={"سال نوی میلادی","ولنتاین","هالووین","کریسمس"};
 for(int i=0;i<4;i++){int date=to_day(GREGORIAN,(Date){2026,examples[i][0],examples[i][1]});summary(date,8|64,text);assert(strstr(text,names[i])&&strstr(text,"بین‌المللی"));summary(date,8|16,text);assert(!strstr(text,names[i]));}
 summary(to_day(PERSIAN,(Date){1405,6,1}),8|1024,text);assert(strstr(text,"روز پزشک")&&strstr(text,"اصناف و مشاغل"));
 summary(to_day(HIJRI,(Date){1448,1,10}),8|512,text);assert(strstr(text,"عاشورای حسینی"));
 personal_events(j,"جلسه خصوصی");summary(j,8|256,text);assert(strstr(text,"جلسه خصوصی"));summary(j,8|64,text);assert(!strstr(text,"جلسه خصوصی"));
 display_preferences(DARI);summary(j,7,text);assert(strstr(text,"قوس")&&strstr(text,"نوامبر"));
 display_preferences(ENGLISH_MONTH);summary(j,7,text);assert(strstr(text,"آذر")&&strstr(text,"November"));
 display_preferences(DARI|ENGLISH_MONTH);convert(HIJRI,"۱۴۴۸/۰۶/۱۸",text);assert(strstr(text,"قوس")&&strstr(text,"November"));
 Reminder *r=&reminders[0];r->day=j;r->repeat=1;memcpy(r->title,"یادآور",sizeof("یادآور"));
 assert(reminder_matches(r,to_day(PERSIAN,(Date){1405,10,7})));r->repeat=2;
 assert(!reminder_matches(r,to_day(PERSIAN,(Date){1405,10,7})));
 assert(reminder_matches(r,to_day(PERSIAN,(Date){1406,9,7})));
 event_search("یلدا",j,ALL_OPTIONS,text);assert(strstr(text,"یلدا")&&strstr(text,"روز دیگر"));
 assert(day_holiday(to_day(PERSIAN,(Date){1405,1,1})));
 /* United States and Christian observances, including Easter's computus. */
 const struct {int y,m,d;const char *title;} us[]={{2026,11,26,"شکرگزاری"},{2029,11,23,"جمعهٔ سیاه"},{2026,4,5,"عید پاک"},{2027,3,28,"عید پاک"},
  {2026,4,3,"جمعهٔ نیک"},{2026,5,25,"روز یادبود"},{2026,9,7,"روز کارگر"},{2026,7,4,"استقلال آمریکا"},{2026,1,19,"مارتین لوتر کینگ"}};
 for(int i=0;i<9;i++){summary(to_day(GREGORIAN,(Date){us[i].y,us[i].m,us[i].d}),8|64,text);assert(strstr(text,us[i].title));}
 summary(to_day(GREGORIAN,(Date){2026,4,12}),8|64,text);assert(!strstr(text,"عید پاک"));
 /* Sky: Nowruz moment (TZ=UTC in CI: 2026-03-20 14:46), new moon, Qamar dar Aqrab, animal year, switch. */
 summary(to_day(GREGORIAN,(Date){2026,3,20}),0,text);assert(strstr(text,"آسمان")&&strstr(text,"تحویل سال ۱۴۰۵")&&strstr(text,"سال مار"));
 summary(to_day(GREGORIAN,(Date){2026,3,21}),0,text);assert(strstr(text,"سال اسب")&&strstr(text,"برج حمل"));
 summary(to_day(GREGORIAN,(Date){2026,12,9}),0,text);assert(strstr(text,"ماه نو"));
 summary(to_day(GREGORIAN,(Date){2026,12,9}),NO_SKY,text);assert(!strstr(text,"آسمان"));
 int aqrab=0;for(int k=0;k<30;k++){summary(j+k,0,text);if(strstr(text,"قمر در عقرب"))aqrab++;}assert(aqrab>=2&&aqrab<=4);
 return 0;
}
