#ifndef ROOZPOD_H
#define ROOZPOD_H
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
enum { PERSIAN, GREGORIAN, HIJRI };
/* NO_SKY hides the sky section; it is a "hide" bit so saved preferences keep it shown. */
enum { RP_TEXT = 16384, ALL_OPTIONS = 2047, DARI = 2048, ENGLISH_MONTH = 4096, NO_SKY = 8192,
       /* entertainment calendar, off by default: games, films, series, albums,
          then events: technology and games showcases, festivals and ceremonies, sports */
       FUN_GAMES = 1<<14, FUN_FILMS = 1<<15, FUN_SERIES = 1<<16, FUN_MUSIC = 1<<17,
       FUN_TECH = 1<<18, FUN_SHOWS = 1<<19, FUN_SPORTS = 1<<20, FUN_ALL = 127<<14, FUN_KINDS = 7,
       PREF_MASK = (1<<21)-1 };
typedef struct {int y,m,d;} Date;
extern const char *group_names[6];
void display_preferences(unsigned mask);
void personal_events(int j,const char *titles);
extern const char *calnames[3];
Date from_day(int cal,int j);
int to_day(int cal,Date date);
int today(void);
void day_number(int j,char out[32]);
/* 260 bytes, as in 1.2: lead and lead_last took the last 8 bytes of the title. */
typedef struct {int day,repeat,minute,last;char title[236];int lead,lead_last;} Reminder;
/* lead: the early alert in its low two bits (0 none, 1 an hour, 2 a day); REMINDER_COUNTDOWN marks a reminder for «شمارش معکوس». */
enum { REMINDER_COUNTDOWN=4 };
static inline int reminder_lead(const Reminder *r){int l=r->lead&3;return r->lead>=0&&l<=2?l:0;}
void reminders_loaded(void);   /* call after reading saved reminders */
/* Entertainment calendar (tools/entertainment.py): returns the number of releases, or -1 if the text is not one. */
int entertainment_load(const char *text,size_t n);
int entertainment_count(void);
extern const char *fun_names[FUN_KINDS];
extern const char *fun_labels[FUN_KINDS];   /* the kind under each title in lists */
/* Flags of a release: postponed, an estimated date, first or last day of an event. */
enum { FUN_POSTPONED=1, FUN_ESTIMATED=2, FUN_FIRST_DAY=4, FUN_LAST_DAY=8 };
/* "1 ـ آغاز ـ تاریخ تقریبی"-style status words for flags, each after " ـ ". */
void entertainment_status(int flags,char *out,size_t n);
/* The next releases from day `start` in the categories of `mask`: lines "day<TAB>category<TAB>flags<TAB>title". */
void entertainment_upcoming(unsigned mask,int start,int limit,char out[RP_TEXT]);
/* A day's releases and events in short, e.g. "۳ فیلم ـ ۱ بازی"; empty when there are none. */
void entertainment_counts(int j,unsigned mask,char *out,size_t n);
enum { MAX_REMINDERS=64 };
extern Reminder reminders[MAX_REMINDERS];
int reminder_matches(const Reminder *r,int j);
int day_holiday(int j);
void date_label(int cal,int j,int numeric,char *out,size_t size);
void event_search(const char *query,int start,unsigned mask,char out[RP_TEXT]);
void persian_text(const char *s,char *out,size_t n);
void summary(int j,unsigned mask,char out[RP_TEXT]);
/* Sky lines for day j ("# آسمان" group), appended to out. */
void sky_summary(int j,char out[RP_TEXT]);
int parse_date(int cal,const char *input);
void convert(int cal,const char *input,char out[RP_TEXT]);
#ifdef __cplusplus
}
#endif
#endif
