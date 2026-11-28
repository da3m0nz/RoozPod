/* City clocks: standard offsets and daylight-saving switches. */
#include "../src/core.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <stdbool.h>
#include "../src/cities.h"
static const City *find(const char *en){for(int i=0;i<CITY_COUNT;i++)if(!strcmp(cities[i].en,en))return &cities[i];assert(0);return 0;}
static time_t utc(int y,int m,int d,int h,int mi){return (time_t)(city_days(y,m,d)*86400+h*3600+mi*60);}
int main(){
 assert(city_offset(find("London"),utc(2026,7,1,12,0))==60&&city_offset(find("London"),utc(2026,12,1,12,0))==0);
 assert(city_offset(find("London"),utc(2026,3,29,0,59))==0&&city_offset(find("London"),utc(2026,3,29,1,0))==60);
 assert(city_offset(find("Paris"),utc(2026,10,25,0,59))==120&&city_offset(find("Paris"),utc(2026,10,25,1,0))==60);
 assert(city_offset(find("New York"),utc(2026,3,8,6,59))==-300&&city_offset(find("New York"),utc(2026,3,8,7,0))==-240);
 assert(city_offset(find("New York"),utc(2026,11,1,5,59))==-240&&city_offset(find("New York"),utc(2026,11,1,6,0))==-300);
 assert(city_offset(find("Los Angeles"),utc(2026,7,1,12,0))==-420);
 assert(city_offset(find("Sydney"),utc(2026,7,1,0,0))==600&&city_offset(find("Sydney"),utc(2027,1,10,0,0))==660);
 assert(city_offset(find("Sydney"),utc(2026,10,3,15,59))==600&&city_offset(find("Sydney"),utc(2026,10,3,16,0))==660);
 assert(city_offset(find("Auckland"),utc(2027,1,10,0,0))==780&&city_offset(find("Auckland"),utc(2026,7,1,0,0))==720);
 assert(city_offset(find("Cairo"),utc(2026,7,1,12,0))==180&&city_offset(find("Cairo"),utc(2026,12,1,12,0))==120);
 assert(city_offset(find("Tehran"),utc(2026,7,1,12,0))==210);           /* no summer time since 1402 */
 assert(city_offset(find("Tehran"),utc(2021,7,1,12,0))==270&&city_offset(find("Tehran"),utc(2021,12,1,12,0))==210);
 assert(city_offset(find("Kabul"),utc(2026,7,1,12,0))==270&&city_offset(find("Dubai"),utc(2026,7,1,12,0))==240);
 puts("time zones ok");return 0;
}
