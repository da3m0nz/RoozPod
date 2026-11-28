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
 feed_cached_day=day;feed_last_attempt=now;feed_busy=1;j->list=saved_feeds;j->day=day;j->version=feed_version;feed_day(&j->from,&j->until);return j;
}
static void finish_feed(FeedJob *j){
 if(j->version==feed_version){
  feed_busy=0;feed_failed=0;feed_synced=1;char rows[RP_TEXT]="";
  if(j->day==today()){
   for(int i=0;i<j->list.n;i++){
    if(j->ok[i])memcpy(feed_cache[i],j->rows[i],RP_TEXT);else feed_failed=1;
    size_t n=strlen(rows);if(feed_cache[i][0] && n+strlen(feed_cache[i])+2<=RP_TEXT)snprintf(rows+n,RP_TEXT-n,"%s%s",n?"\n":"",feed_cache[i]);
   }personal_events(j->day,rows);
  }else feed_last_attempt=0;
 }free(j);
}
#endif
