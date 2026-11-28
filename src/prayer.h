/* Prayer times and sunrise/sunset for a city, offline.
 *
 * The method is the widely used PrayTimes algorithm (H. Hassani, praytimes.org):
 * solar declination and equation of time from a short solar series, times for
 * the Sun at a given depression angle, one refinement pass, and the
 * "middle of the night" rule at high latitudes. Results are UTC Unix times. */
#ifndef ROOZPOD_PRAYER_H
#define ROOZPOD_PRAYER_H
#include <math.h>
#include <time.h>

enum { FAJR, SUNRISE, DHUHR, ASR, SUNSET, MAGHRIB, ISHA, MIDNIGHT, PRAYER_TIMES };
enum { METHOD_TEHRAN, METHOD_JAFARI, METHOD_MWL, METHOD_MAKKAH, METHOD_EGYPT, METHOD_KARACHI, METHOD_ISNA, METHOD_COUNT };

typedef struct {
 const char *name;
 double fajr;        /* depression angle, degrees */
 double isha;        /* depression angle, or minutes after maghrib when isha_minutes */
 double maghrib;     /* depression angle, 0 = at sunset */
 int isha_minutes;
 int shia;           /* Shia timetable: no asr/isha shown, midnight from sunset to fajr */
} PrayerMethod;

static const PrayerMethod prayer_methods[METHOD_COUNT]={
 {"مؤسسهٔ ژئوفیزیک دانشگاه تهران",17.7,14,4.5,0,1},
 {"شیعهٔ اثنی‌عشری، قم",16,14,4,0,1},
 {"رابطهٔ جهان اسلام",18,17,0,0,0},
 {"ام‌القری، مکه",18.5,90,0,1,0},
 {"سازمان نقشه‌برداری مصر",19.5,17.5,0,0,0},
 {"دانشگاه علوم اسلامی کراچی",18,18,0,0,0},
 {"انجمن اسلامی آمریکای شمالی",15,15,0,0,0}};

static double pt_rad(double d){return d*3.14159265358979323846/180;}
static double pt_deg(double r){return r*180/3.14159265358979323846;}
static double pt_fix(double a,double b){a=a-b*floor(a/b);return a<0?a+b:a;}

/* Declination (degrees) and equation of time (hours) for a Julian day. */
static void pt_sun(double jd,double *decl,double *eqt){
 double D=jd-2451545.0;
 double g=pt_fix(357.529+0.98560028*D,360),q=pt_fix(280.459+0.98564736*D,360);
 double L=pt_fix(q+1.915*sin(pt_rad(g))+0.020*sin(pt_rad(2*g)),360),e=23.439-0.00000036*D;
 double RA=pt_deg(atan2(cos(pt_rad(e))*sin(pt_rad(L)),cos(pt_rad(L))))/15;
 *eqt=q/15-pt_fix(RA,24);*decl=pt_deg(asin(sin(pt_rad(e))*sin(pt_rad(L))));
}

typedef struct {double jd,lat,lon;} PrayerDay;
static double pt_noon(const PrayerDay *d,double t){double decl,eqt;pt_sun(d->jd+t,&decl,&eqt);return pt_fix(12-eqt,24);}
/* Time (local mean hours at longitude 0 offset applied later) when the Sun is `angle` below the horizon. */
static double pt_angle_time(const PrayerDay *d,double angle,double t,int before_noon){
 double decl,eqt;pt_sun(d->jd+t,&decl,&eqt);
 double c=(-sin(pt_rad(angle))-sin(pt_rad(decl))*sin(pt_rad(d->lat)))/(cos(pt_rad(decl))*cos(pt_rad(d->lat)));
 if(c<-1||c>1)return NAN;
 double T=pt_deg(acos(c))/15,noon=pt_noon(d,t);
 return noon+(before_noon?-T:T);
}
static double pt_asr_time(const PrayerDay *d,double factor,double t){
 double decl,eqt;pt_sun(d->jd+t,&decl,&eqt);
 double angle=-pt_deg(atan(1/(factor+tan(pt_rad(fabs(d->lat-decl))))));
 return pt_angle_time(d,angle,t,0);
}

/* Prayer times for a Gregorian date at (lat, lon), as UTC Unix times.
   asr_factor: 1 standard (Shafi'i, Maliki, Hanbali), 2 Hanafi. */
static void prayer_times(int y,int m,int dd,double lat,double lon,int method,int asr_factor,time_t out[PRAYER_TIMES]){
 const PrayerMethod *pm=&prayer_methods[method>=0&&method<METHOD_COUNT?method:0];
 if(m<=2){y-=1;m+=12;}
 double A=floor(y/100.0),B=2-A+floor(A/4);
 double jd=floor(365.25*(y+4716))+floor(30.6001*(m+1))+dd+B-1524.5;
 PrayerDay d={jd-lon/(15*24.0),lat,lon};
 double t[PRAYER_TIMES]={5,6,12,13,18,18,18,0};
 for(int pass=0;pass<2;pass++){
  double p[PRAYER_TIMES];for(int i=0;i<PRAYER_TIMES;i++)p[i]=t[i]/24;
  t[FAJR]=pt_angle_time(&d,pm->fajr,p[FAJR],1);
  t[SUNRISE]=pt_angle_time(&d,0.833,p[SUNRISE],1);
  t[DHUHR]=pt_noon(&d,p[DHUHR]);
  t[ASR]=pt_asr_time(&d,asr_factor>1?2:1,p[ASR]);
  t[SUNSET]=pt_angle_time(&d,0.833,p[SUNSET],0);
  t[MAGHRIB]=pm->maghrib>0?pt_angle_time(&d,pm->maghrib,p[MAGHRIB],0):t[SUNSET];
  t[ISHA]=pm->isha_minutes?t[MAGHRIB]+pm->isha/60:pt_angle_time(&d,pm->isha,p[ISHA],0);
 }
 /* Middle-of-the-night rule where twilight does not end (high latitudes). */
 double night=pt_fix(t[SUNRISE]-t[SUNSET],24),half=night/2;
 if(isnan(t[FAJR])||pt_fix(t[SUNRISE]-t[FAJR],24)>half)t[FAJR]=t[SUNRISE]-half;
 if(!pm->isha_minutes&&(isnan(t[ISHA])||pt_fix(t[ISHA]-t[SUNSET],24)>half))t[ISHA]=t[SUNSET]+half;
 if(isnan(t[MAGHRIB])||pt_fix(t[MAGHRIB]-t[SUNSET],24)>half)t[MAGHRIB]=t[SUNSET]+half/8;
 t[MIDNIGHT]=pm->shia?t[SUNSET]+pt_fix(t[FAJR]+24-t[SUNSET],24)/2:t[SUNSET]+night/2;
 /* Hours are local mean solar time at the city; convert to UTC. */
 struct tm u={0};u.tm_year=(m>12?y+1:y)-1900;u.tm_mon=(m>12?m-12:m)-1;u.tm_mday=dd;
 /* days since epoch from the civil date, independent of the device time zone */
 long yy=u.tm_year+1900,mm=u.tm_mon+1;if(mm<=2){yy--;mm+=12;}
 long days=365*yy+yy/4-yy/100+yy/400+(153*(mm-3)+2)/5+dd-719469;
 for(int i=0;i<PRAYER_TIMES;i++){
  double h=t[i]-lon/15;
  out[i]=isnan(h)?0:(time_t)(days*86400+llround(h*3600));
 }
}
#endif
