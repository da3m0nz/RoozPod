#include "../src/feed.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int main(void){
 const char ics[]="BEGIN:VCALENDAR\r\nVERSION:2.0\r\nBEGIN:VEVENT\r\nUID:demo\r\nDTSTART;TZID=America/New_York:20261127T200000\r\nDTEND;TZID=America/New_York:20261127T210000\r\nSUMMARY:جلسهٔ تیم 📅\r\nEND:VEVENT\r\nBEGIN:VEVENT\r\nUID:series\r\nDTSTART;VALUE=DATE:20261121\r\nDTEND;VALUE=DATE:20261122\r\nRRULE:FREQ=WEEKLY;COUNT=3\r\nSUMMARY:هفتگی\r\nEND:VEVENT\r\nEND:VCALENDAR\r\n";
 char out[RP_TEXT]="";FeedList f;assert(parse_feeds("https://example.com/one.ics\nhttps://example.com/two.ics",&f)&&f.n==2);
 assert(!parse_feeds("http://example.com/private",&f));assert(parse_feeds("",&f)&&!f.n);
 struct tm day={0};day.tm_year=126;day.tm_mon=10;day.tm_mday=28;day.tm_isdst=-1;time_t start=mktime(&day);
 assert(feed_titles(ics,sizeof(ics)-1,start,start+86400,out));assert(strstr(out,"هفتگی"));if(getenv("TZ")&&!strcmp(getenv("TZ"),"UTC"))assert(strstr(out,"جلسهٔ تیم 📅"));puts(out);
 assert(!feed_titles("bad",3,start,start+86400,out));return 0;
}
