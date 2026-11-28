#ifndef ROOZPOD_H
#define ROOZPOD_H
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
enum { PERSIAN, GREGORIAN, HIJRI };
enum { RP_TEXT = 16384, ALL_OPTIONS = 2047, DARI = 2048, ENGLISH_MONTH = 4096, PREF_MASK = 8191 };
typedef struct {int y,m,d;} Date;
extern const char *group_names[6];
void display_preferences(unsigned mask);
void personal_events(int j,const char *titles);
extern const char *calnames[3];
Date from_day(int cal,int j);
int to_day(int cal,Date date);
int today(void);
void day_number(int j,char out[32]);
void summary(int j,unsigned mask,char out[RP_TEXT]);
int parse_date(int cal,const char *input);
void convert(int cal,const char *input,char out[RP_TEXT]);
#ifdef __cplusplus
}
#endif
#endif
