/* Weather for the chosen city, from Open-Meteo (open-meteo.com, free, no key;
 * data CC BY 4.0). Only the city's coordinates are sent. Shared by the backends,
 * which fetch the forecast and hand its JSON to weather_parse(). */
#ifndef ROOZPOD_WEATHER
#define ROOZPOD_WEATHER
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <time.h>

enum { WEATHER_DAYS=16 };   /* the longest forecast Open-Meteo gives */
typedef struct {
 bool ok;             /* a forecast has arrived */
 float temp;          /* now, °C */
 int code,is_day;     /* now: WMO weather code, daytime */
 float hi[WEATHER_DAYS],lo[WEATHER_DAYS];   /* today and the days after it */
 int dcode[WEATHER_DAYS];
 int first_day;       /* the day number (core.h) of hi[0] */
 long long when;      /* when it arrived */
 int city;            /* the city it is for (index) */
} Weather;
static Weather weather;

/* The request: host and path for the city's coordinates. */
static const char *weather_host="api.open-meteo.com";
static void weather_path(char *out,size_t n,double lat,double lon){
 snprintf(out,n,"/v1/forecast?latitude=%.2f&longitude=%.2f&current=temperature_2m,weather_code,is_day"
  "&daily=weather_code,temperature_2m_max,temperature_2m_min&timezone=auto&forecast_days=16",lat,lon);
}
/* A number after "key": inside the object that starts at `from`. */
static bool json_number(const char *from,const char *key,float *out){
 char pat[64];snprintf(pat,sizeof(pat),"\"%s\":",key);const char *p=strstr(from,pat);if(!p)return false;
 p+=strlen(pat);while(*p==' ')p++;if(*p=='['||*p=='"')return false;
 char *end;double v=strtod(p,&end);if(end==p)return false;*out=(float)v;return true;
}
static int json_array(const char *from,const char *key,float *out,int max){
 char pat[64];snprintf(pat,sizeof(pat),"\"%s\":[",key);const char *p=strstr(from,pat);if(!p)return 0;
 p+=strlen(pat);int n=0;
 while(*p&&*p!=']'&&n<max){char *end;double v=strtod(p,&end);if(end==p){if(!strncmp(p,"null",4)){p+=4;out[n++]=-999;}else p++;continue;}out[n++]=(float)v;p=end;while(*p==','||*p==' ')p++;}
 return n;
}
/* Reads Open-Meteo's answer; false if it is not one. */
static bool weather_parse(const char *json,Weather *w){
 if(!json)return false;
 const char *cur=strstr(json,"\"current\":{"),*daily=strstr(json,"\"daily\":{");if(!cur||!daily)return false;
 Weather n=*w;float v;
 if(!json_number(cur,"temperature_2m",&v))return false;n.temp=v;
 if(json_number(cur,"weather_code",&v))n.code=(int)v;
 if(json_number(cur,"is_day",&v))n.is_day=(int)v;else n.is_day=1;
 float codes[WEATHER_DAYS],hi[WEATHER_DAYS],lo[WEATHER_DAYS];
 for(int i=0;i<WEATHER_DAYS;i++)codes[i]=hi[i]=lo[i]=-999;
 if(json_array(daily,"weather_code",codes,WEATHER_DAYS)<1||json_array(daily,"temperature_2m_max",hi,WEATHER_DAYS)<1||json_array(daily,"temperature_2m_min",lo,WEATHER_DAYS)<1)return false;
 for(int i=0;i<WEATHER_DAYS;i++){n.dcode[i]=(int)codes[i];n.hi[i]=hi[i];n.lo[i]=lo[i];}
 n.ok=true;*w=n;return true;
}
/* The kind of sky for a WMO code: 0 clear, 1 partly cloudy, 2 cloudy, 3 fog, 4 rain, 5 snow, 6 thunder. */
static int weather_kind(int code){
 if(code<=1)return 0;if(code==2)return 1;if(code==3)return 2;if(code==45||code==48)return 3;
 if((code>=71&&code<=77)||code==85||code==86)return 5;if(code>=95)return 6;
 if(code>=51)return 4;return 2;
}
static const char *weather_words(int code){
 switch(code){
 case 0:return "صاف";case 1:return "کمی ابری";case 2:return "نیمه‌ابری";case 3:return "ابری";
 case 45:case 48:return "مه";
 case 51:case 53:case 55:case 56:case 57:return "نم‌نم باران";
 case 61:case 63:case 66:return "باران";case 65:case 67:return "باران شدید";
 case 71:case 73:case 77:return "برف";case 75:return "برف سنگین";
 case 80:case 81:return "رگبار";case 82:return "رگبار شدید";
 case 85:case 86:return "بارش برف";
 case 95:return "رعد و برق";case 96:case 99:return "رعد و برق و تگرگ";
 }
 return "";
}
#endif
