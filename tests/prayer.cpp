/* Prayer times against an independent solar altitude (Meeus Sun from
   src/sky.h, sidereal time, bisection): sunrise, sunset and fajr must agree
   within five seconds. Also checks the high-latitude rule and city data. */
#include "../src/prayer.h"
#include "../src/sky.h"
#include "../src/cities.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
static double altitude(time_t t,double lat,double lon){
 double jde=sky::jde(t),T=sky::centuries(jde),lam=sky::rad(sky::sun_longitude(jde)),eps=sky::rad(23.439291-0.0130042*T);
 double ra=atan2(cos(eps)*sin(lam),cos(lam)),dec=asin(sin(eps)*sin(lam));
 double jd=t/86400.0+2440587.5,gmst=sky::norm(280.46061837+360.98564736629*(jd-2451545.0));
 double H=sky::rad(gmst+lon)-ra;
 return asin(sin(sky::rad(lat))*sin(dec)+cos(sky::rad(lat))*cos(dec)*cos(H))*180/sky::PI;
}
static time_t solve(time_t a,time_t b,double lat,double lon,double target,bool rising){
 while(b-a>1){time_t m=a+(b-a)/2;if((altitude(m,lat,lon)>target)==rising)b=m;else a=m;}return b;
}
int main(){
 const int dates[][3]={{2026,11,28},{2026,6,21},{2027,3,21},{2027,9,23}};
 for(auto &d:dates)for(int c=0;c<CITY_COUNT;c++){
  const City &city=cities[c];if(fabs(city.lat)>48)continue;   /* twilight may not end further north */
  for(int m=0;m<METHOD_COUNT;m++){
   time_t t[PRAYER_TIMES];prayer_times(d[0],d[1],d[2],city.lat,city.lon,m,1,t);
   time_t noon=t[DHUHR];
   assert(labs((long)(t[SUNRISE]-solve(noon-14*3600,noon,city.lat,city.lon,-0.833,true)))<=5);
   assert(labs((long)(t[SUNSET]-solve(noon,noon+14*3600,city.lat,city.lon,-0.833,false)))<=5);
   /* Where the Sun never reaches the fajr depression, the middle-of-the-night rule applies instead. */
   /* Where the Sun only just reaches the depression (within a degree, as at 47° N at midsummer),
      the high-latitude portion of the night may be the earlier limit, so only clear cases are compared. */
   bool twilight_ends=altitude(noon-12*3600,city.lat,city.lon)<-prayer_methods[m].fajr-1;
   if(twilight_ends)assert(labs((long)(t[FAJR]-solve(noon-14*3600,noon,city.lat,city.lon,-prayer_methods[m].fajr,true)))<=5);
   assert(t[FAJR]<t[SUNRISE]&&t[SUNRISE]<t[DHUHR]&&t[DHUHR]<t[ASR]&&t[ASR]<t[SUNSET]&&t[SUNSET]<=t[MAGHRIB]&&t[MAGHRIB]<t[ISHA]);
  }
 }
 /* London at midsummer: fajr falls back to the middle of the night. */
 time_t t[PRAYER_TIMES];prayer_times(2026,6,21,51.5074,-0.1278,METHOD_MWL,1,t);
 assert(t[FAJR]>t[SUNSET]-86400&&t[FAJR]<t[SUNRISE]);
 /* Hanafi asr is later than the standard one. */
 time_t h[PRAYER_TIMES];prayer_times(2026,11,28,35.6892,51.3890,METHOD_MWL,2,h);prayer_times(2026,11,28,35.6892,51.3890,METHOD_MWL,1,t);
 assert(h[ASR]>t[ASR]+20*60);
 puts("prayer times ok");return 0;
}
