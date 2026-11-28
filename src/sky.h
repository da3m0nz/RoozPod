/* Sky facts for a civil day: the Sun's sign, the Moon's sign and phase,
 * equinoxes and solstices, and the animal year.
 *
 * Algorithms from Jean Meeus, "Astronomical Algorithms" (2nd ed.):
 *  - Moon: chapter 47, the largest periodic terms (error well under 0.05°,
 *    i.e. a few minutes of time at sign changes).
 *  - Sun: chapter 25, low accuracy (about 0.01°).
 *  - Equinoxes and solstices: chapter 27 (about a minute).
 * Times are reported in the device's local time zone. */
#ifndef ROOZPOD_SKY_H
#define ROOZPOD_SKY_H
#include <math.h>
#include <time.h>

namespace sky {

const double PI=3.14159265358979323846;
inline double rad(double d){return d*PI/180;}
inline double norm(double d){d=fmod(d,360);return d<0?d+360:d;}

/* Julian Ephemeris Day for a Unix time (Delta T from the 2005-2050 fit). */
inline double jde(time_t t){
 double jd=t/86400.0+2440587.5,y=2000+(jd-2451545.0)/365.25,u=y-2000;
 return jd+(62.92+0.32217*u+0.005589*u*u)/86400.0;
}
inline double centuries(double jde){return (jde-2451545.0)/36525;}

/* Apparent geocentric ecliptic longitude of the Sun, degrees. */
inline double sun_longitude(double jde){
 double T=centuries(jde);
 double L0=280.46646+36000.76983*T+0.0003032*T*T,M=rad(357.52911+35999.05029*T-0.0001537*T*T);
 double C=(1.914602-0.004817*T-0.000014*T*T)*sin(M)+(0.019993-0.000101*T)*sin(2*M)+0.000289*sin(3*M);
 double omega=rad(125.04-1934.136*T);
 return norm(L0+C-0.00569-0.00478*sin(omega));
}

/* Apparent geocentric ecliptic longitude of the Moon, degrees. */
inline double moon_longitude(double jde){
 static const signed char arg[][4]={
  {0,0,1,0},{2,0,-1,0},{2,0,0,0},{0,0,2,0},{0,1,0,0},{0,0,0,2},{2,0,-2,0},{2,-1,-1,0},{2,0,1,0},{2,-1,0,0},
  {0,1,-1,0},{1,0,0,0},{0,1,1,0},{2,0,0,-2},{0,0,1,2},{0,0,1,-2},{4,0,-1,0},{0,0,3,0},{4,0,-2,0},{2,1,-1,0},
  {2,1,0,0},{1,0,-1,0},{1,1,0,0},{2,-1,1,0},{2,0,2,0},{4,0,0,0},{2,0,-3,0},{0,1,-2,0},{2,0,-1,2},{2,-1,-2,0},
  {1,0,1,0},{2,-2,0,0},{0,1,2,0},{0,2,0,0},{2,-2,-1,0},{2,0,1,-2},{2,0,0,2},{4,-1,-1,0},{0,0,2,2},{3,0,-1,0},
  {2,1,1,0},{4,-1,-2,0},{0,2,-1,0},{2,2,-1,0},{2,1,-2,0},{2,-1,0,-2},{4,0,1,0},{0,0,4,0},{4,-1,0,0},{1,0,-2,0}};
 static const int coeff[]={
  6288774,1274027,658314,213618,-185116,-114332,58793,57066,53322,45758,
  -40923,-34720,-30383,15327,-12528,10980,10675,10034,8548,-7888,
  -6766,-5163,4987,4036,3994,3861,3665,-2689,-2602,2390,
  -2348,2236,-2120,-2069,2048,-1773,-1595,1215,-1110,-892,
  -810,759,-713,-700,691,596,549,537,520,-487};
 double T=centuries(jde),T2=T*T,T3=T2*T,T4=T3*T;
 double Lp=218.3164477+481267.88123421*T-0.0015786*T2+T3/538841-T4/65194000;
 double D=297.8501921+445267.1114034*T-0.0018819*T2+T3/545868-T4/113065000;
 double M=357.5291092+35999.0502909*T-0.0001536*T2+T3/24490000;
 double Mp=134.9633964+477198.8675055*T+0.0087414*T2+T3/69699-T4/14712000;
 double F=93.2720950+483202.0175233*T-0.0036539*T2-T3/3526000+T4/863310000;
 double A1=119.75+131.849*T,E=1-0.002516*T-0.0000074*T2;
 double sum=0;
 for(unsigned i=0;i<sizeof(coeff)/sizeof(coeff[0]);i++){
  double a=arg[i][0]*D+arg[i][1]*M+arg[i][2]*Mp+arg[i][3]*F,c=coeff[i];
  int m=arg[i][1]<0?-arg[i][1]:arg[i][1];if(m==1)c*=E;if(m==2)c*=E*E;
  sum+=c*sin(rad(a));
 }
 sum+=3958*sin(rad(A1))+1962*sin(rad(Lp-F));
 double omega=rad(125.04452-1934.136261*T);
 return norm(Lp+sum/1e6-0.004778*sin(omega));   /* nutation in longitude, main term */
}

/* Elongation of the Moon from the Sun, 0..360 (0 new, 180 full). */
inline double elongation(time_t t){double j=jde(t);return norm(moon_longitude(j)-sun_longitude(j));}

/* Equinox or solstice of a Gregorian year as a Unix time.
   season: 0 March, 1 June, 2 September, 3 December. */
inline time_t season_start(int year,int season){
 static const double base[4][5]={
  {2451623.80984,365242.37404,0.05169,-0.00411,-0.00057},
  {2451716.56767,365241.62603,0.00325,0.00888,-0.00030},
  {2451810.21715,365242.01767,-0.11575,0.00337,0.00078},
  {2451900.05952,365242.74049,-0.06223,-0.00823,0.00032}};
 static const double A[]={485,203,199,182,156,136,77,74,70,58,52,50,45,44,29,18,17,16,14,12,12,12,9,8};
 static const double B[]={324.96,337.23,342.08,27.85,73.14,171.52,222.54,296.72,243.58,119.81,297.17,21.02,
  247.54,325.15,60.93,155.12,288.79,198.04,199.76,95.39,287.11,320.81,227.73,15.45};
 static const double C[]={1934.136,32964.467,20.186,445267.112,45036.886,22518.443,65928.934,3034.906,9037.513,
  33718.147,150.678,2281.226,29929.562,31555.956,4443.417,67555.328,4562.452,62894.029,31436.921,14577.848,
  31931.756,34777.259,1222.114,16859.074};
 const double *b=base[season&3];double Y=(year-2000)/1000.0;
 double j0=b[0]+b[1]*Y+b[2]*Y*Y+b[3]*Y*Y*Y+b[4]*Y*Y*Y*Y,T=centuries(j0);
 double W=rad(35999.373*T-2.47),dl=1+0.0334*cos(W)+0.0007*cos(2*W),S=0;
 for(int i=0;i<24;i++)S+=A[i]*cos(rad(B[i]+C[i]*T));
 double J=j0+0.00001*S/dl;
 double u=(J-2451545.0)/365.25,dt=(62.92+0.32217*u+0.005589*u*u)/86400.0;
 return (time_t)llround((J-dt-2440587.5)*86400.0);
}

/* First second in [a,b) where f(t) changes from before to after, f monotone there. */
template<class P> time_t crossing(time_t a,time_t b,P before){
 while(b-a>1){time_t m=a+(b-a)/2;if(before(m))a=m;else b=m;}
 return b;
}

}  // namespace sky
#endif
