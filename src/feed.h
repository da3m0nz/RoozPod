#ifndef RP_FEED_H
#define RP_FEED_H
#include <time.h>
#include "core.h"
enum { MAX_FEEDS=5, URL_BYTES=2048, FEED_LIMIT=4*1024*1024 };
typedef struct {int n;char url[MAX_FEEDS][URL_BYTES];} FeedList;
int parse_feeds(const char *input,FeedList *out);
int feed_titles(const char *ics,size_t length,time_t start,time_t end,char titles[RP_TEXT]);
int feed_records(const char *s,size_t n,time_t a,time_t b,char out[RP_TEXT]);
void feed_day(time_t *start,time_t *end);
#endif
