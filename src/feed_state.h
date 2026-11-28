#ifndef RP_FEED_STATE_H
#define RP_FEED_STATE_H
#include "feed.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
typedef struct {unsigned version;int day;time_t from,until;FeedList list;int ok[MAX_FEEDS];char rows[MAX_FEEDS][RP_TEXT];} FeedJob;
static FeedList saved_feeds;
static unsigned feed_version;
static int feed_busy,feed_failed,feed_synced,feed_cached_day;
static time_t feed_last_attempt;
static char feed_cache[MAX_FEEDS][RP_TEXT];
static const char *feed_status(void){
 if(!saved_feeds.n)return "تقویمی متصل نیست";
 if(feed_busy)return "در حال دریافت رویدادها…";
 if(feed_failed)return "دریافت بعضی تقویم‌ها ناموفق بود";
 return feed_synced?"آخرین دریافت موفق بود":"آمادهٔ دریافت";
}
static void use_feeds(const FeedList *list){
 saved_feeds=*list;feed_version++;feed_busy=feed_failed=feed_synced=0;feed_last_attempt=0;
 memset(feed_cache,0,sizeof(feed_cache));personal_events(0,"");
}
static FeedJob *begin_feed(unsigned mask,int day){
 time_t now=time(NULL);
 if(!saved_feeds.n || !(mask&8) || !(mask&(1u<<8)) || feed_busy)return NULL;
 if(day==feed_cached_day && now>=feed_last_attempt && now-feed_last_attempt<(feed_failed?300:900))return NULL;
 FeedJob *j=(FeedJob*)calloc(1,sizeof(*j));if(!j)return NULL;
 if(day!=feed_cached_day){memset(feed_cache,0,sizeof(feed_cache));personal_events(0,"");}
 feed_cached_day=day;feed_last_attempt=now;feed_busy=1;j->list=saved_feeds;j->day=day;j->version=feed_version;feed_day(&j->from,&j->until);j->until+=7*86400;return j;
}
static void finish_feed(FeedJob *j){
 if(j->version==feed_version){
  feed_busy=0;feed_failed=0;feed_synced=1;
  if(j->day==today()){
   for(int i=0;i<j->list.n;i++){
    if(j->ok[i])memcpy(feed_cache[i],j->rows[i],RP_TEXT);else feed_failed=1;
   }
  }else feed_last_attempt=0;
 }free(j);
}
static time_t next_start;
static char next_title[960];
static void prepare_agenda(int day,time_t now){
 char rows[RP_TEXT]="";
 Date g=from_day(GREGORIAN,day);struct tm civil={0};civil.tm_year=g.y-1900;civil.tm_mon=g.m-1;civil.tm_mday=g.d;civil.tm_isdst=-1;
 time_t from=mktime(&civil);civil.tm_mday++;civil.tm_isdst=-1;time_t until=mktime(&civil);
 next_start=0;next_title[0]=0;
 for(int i=0;i<saved_feeds.n;i++){
  const char *s=feed_cache[i];
  while(*s){
   const char *end=strchr(s,'\n');if(!end)end=s+strlen(s);
   long long a,b;int all,skip=0;
   if(sscanf(s,"%lld\t%lld\t%d%n",&a,&b,&all,&skip)==3 && s+skip<end && s[skip]=='\t'){
    const char *title=s+skip+1;size_t n=(size_t)(end-title),w=strlen(rows);
    if(a<until && (b>a?b>from:a>=from) && w+n+2<sizeof(rows)){if(w)rows[w++]='\n';memcpy(rows+w,title,n);rows[w+n]=0;}
    if(!all && a>=now && (!next_start||a<next_start) && n<sizeof(next_title)){next_start=(time_t)a;memcpy(next_title,title,n);next_title[n]=0;}
   }s=*end?end+1:end;
  }
 }
 personal_events(day,rows);
}
#endif
