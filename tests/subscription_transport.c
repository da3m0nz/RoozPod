/* Build as Objective-C on macOS to exercise the app's NSURLSession transport. */
#ifdef _WIN32
#define UNICODE
#define _UNICODE
#include <windows.h>
#include <strsafe.h>
#else
#import <Cocoa/Cocoa.h>
#endif
#include "../src/feed_state.h"
#ifdef _WIN32
static HWND owner;
static void wide(const char *s,wchar_t *w,int n){MultiByteToWideChar(CP_UTF8,0,s,-1,w,n);}
#include "../src/win_feeds.h"
#else
#include "../src/mac_feeds.h"
#endif
int main(int argc,char **argv){
 if(argc!=2)return 2;
 static FeedJob job;
 if(!parse_feeds(argv[1],&job.list))return 3;
 job.from=1795824000;job.until=job.from+86400;
#ifdef _WIN32
 HINTERNET session=WinHttpOpen(L"RoozPod test",WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,NULL,NULL,0);
 if(!session)return 4;
 job.ok[0]=download_feed(session,&job,0);
 WinHttpCloseHandle(session);
#else
 @autoreleasepool {fetch_job(&job);}
#endif
 if(!job.ok[0] || !strstr(job.rows[0],"جلسه") || strstr(job.rows[0],"excluded"))return 5;
 saved_feeds=job.list;memcpy(feed_cache[0],job.rows[0],RP_TEXT);
 prepare_agenda(to_day(GREGORIAN,(Date){2026,11,28}),job.from);
 if(next_start!=job.from+36000||strcmp(next_title,"جلسه"))return 6;
 prepare_agenda(to_day(GREGORIAN,(Date){2026,11,28}),job.from+36001);
 if(next_start)return 7;
 puts(job.rows[0]);return 0;
}
