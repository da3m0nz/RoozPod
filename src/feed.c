#include "feed.h"
#include "../build/ical/duktape.h"
#include "../build/ical/program.h"
#include <string.h>
#include <stdlib.h>
#include <time.h>
int roozpod_feed_timeout(void *deadline){return time(NULL)>*(time_t*)deadline;}
static void decode(duk_context *ctx,const char *arg,size_t n,double start,double end){
 duk_get_global_string(ctx,"readCalendar");duk_push_lstring(ctx,arg,n);duk_push_number(ctx,start);duk_push_number(ctx,end);
}
static int parse_calendar(int detailed,const char *ics,size_t n,time_t start,time_t end,char out[RP_TEXT]){
 if(!ics||!n||n>FEED_LIMIT)return 0;
 time_t deadline=time(NULL)+12;duk_context *ctx=duk_create_heap(NULL,NULL,NULL,&deadline,NULL);if(!ctx)return 0;
 int ok=0;
 if(duk_peval_lstring(ctx,program,sizeof(program)-1)==0){
  duk_pop(ctx);decode(ctx,ics,n,(double)start,(double)end);
  duk_push_boolean(ctx,detailed);
  if(duk_pcall(ctx,4)==0 && duk_is_string(ctx,-1)){
   size_t bytes;const char *s=duk_get_lstring(ctx,-1,&bytes);
   size_t i=0,w=0;
   const unsigned char *u=(const unsigned char*)s;
   while(i<bytes && w+4<RP_TEXT){
    if(i+5<bytes && u[i]==0xed && (u[i+1]&0xf0)==0xa0 && u[i+3]==0xed && (u[i+4]&0xf0)==0xb0){
     unsigned cp=65536+(((u[i+1]&15)*64+(u[i+2]&63))*1024)+(u[i+4]&15)*64+(u[i+5]&63);
     out[w++]=(char)(0xf0|(cp>>18));out[w++]=(char)(0x80|(cp>>12&63));
     out[w++]=(char)(0x80|(cp>>6&63));out[w++]=(char)(0x80|(cp&63));i+=6;
    }else{
     size_t width=u[i]<128?1:u[i]<224?2:u[i]<240?3:4;
     if(i+width>bytes)break;
     memcpy(out+w,s+i,width);w+=width;i+=width;
    }
   }out[w]=0;ok=1;
  }
 }
 duk_destroy_heap(ctx);return ok;
}
int parse_feeds(const char *p,FeedList *out){
 memset(out,0,sizeof(*out));
 while(*p){
  while(*p==' '||*p=='\r'||*p=='\n'||*p=='\t')p++;
  if(!*p)break;
  size_t n=strcspn(p,"\r\n");const char *next=p+n;
  while(n && (p[n-1]==' '||p[n-1]=='\t'))n--;
  if(n<9||n>=URL_BYTES||out->n==MAX_FEEDS||strncmp(p,"https://",8))return 0;
  size_t host=8;while(host<n && p[host]!='/'&&p[host]!='?'&&p[host]!='#')host++;
  if(host==8||memchr(p+8,'@',host-8))return 0;
  for(size_t i=0;i<n;i++)if((unsigned char)p[i]<=32||p[i]=='\\'||p[i]=='"')return 0;
  memcpy(out->url[out->n],p,n);out->url[out->n][n]=0;
  for(int i=0;i<out->n;i++)if(!strcmp(out->url[i],out->url[out->n]))return 0;
  out->n++;p=next;
 }return 1;
}
void feed_day(time_t *start,time_t *end){
 time_t now=time(NULL);struct tm tm=*localtime(&now);tm.tm_hour=tm.tm_min=tm.tm_sec=0;tm.tm_isdst=-1;*start=mktime(&tm);
 tm.tm_mday++;tm.tm_isdst=-1;*end=mktime(&tm);
}

int feed_titles(const char *s,size_t n,time_t a,time_t b,char out[RP_TEXT]){return parse_calendar(0,s,n,a,b,out);}
int feed_records(const char *s,size_t n,time_t a,time_t b,char out[RP_TEXT]){return parse_calendar(1,s,n,a,b,out);}
