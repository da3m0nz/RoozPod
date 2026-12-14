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
 int hours;           /* the next hours: how many, and for each the hour of day, temperature, code, daytime */
 int hour[24],hcode[24],hday[24];float htemp[24];
 int aqi;             /* air quality now, US AQI (-1 unknown) */
 long long aqi_when;
} Weather;
static Weather weather={.aqi=-1};

/* The request: host and path for the city's coordinates. */
static const char *weather_host="api.open-meteo.com";
static void weather_path(char *out,size_t n,double lat,double lon){
 snprintf(out,n,"/v1/forecast?latitude=%.2f&longitude=%.2f&current=temperature_2m,weather_code,is_day"
  "&daily=weather_code,temperature_2m_max,temperature_2m_min&hourly=temperature_2m,weather_code,is_day&forecast_hours=24&timezone=auto&forecast_days=16",lat,lon);
}
/* Air quality: a second, free Open-Meteo service. */
static const char *air_host="air-quality-api.open-meteo.com";
/* The air quality of the nearest measuring station, from the World Air Quality Index project (aqicn.org):
   closer to what Iranian cities' own stations say than Open-Meteo's model. Its key is given at build
   time (tools/build.py, from the WAQI_TOKEN secret); without one, Open-Meteo is used. */
#ifndef RP_WAQI_TOKEN
#define RP_WAQI_TOKEN ""
#endif
static const char *waqi_host="api.waqi.info";
static void air_path(char *out,size_t n,double lat,double lon){snprintf(out,n,"/v1/air-quality?latitude=%.2f&longitude=%.2f&current=us_aqi,pm2_5,pm10",lat,lon);}
/* This day in history: the events section of Persian Wikipedia's page for a date ("۱۰_آذر"). */
static const char *history_host="fa.wikipedia.org";
/* Wikitext lines of events ("* [[۱۳۵۷]] - …") made plain, the latest `max` of them, one per line. */
static int history_parse(const char *json,char *out,size_t n,int max){
 out[0]=0;const char *w=json?strstr(json,"\"wikitext\":\""):NULL;if(!w)return 0;w+=12;
 static char text[60000];size_t t=0;
 for(const char *q=w;*q&&*q!='"'&&t+4<sizeof(text);q++){if(*q=='\\'&&q[1]){q++;text[t++]=*q=='n'?'\n':*q=='t'?' ':*q;}else text[t++]=*q;}
 text[t]=0;
 static char lines[64][400];int count=0;
 for(char *line=strtok(text,"\n");line&&count<64;line=strtok(NULL,"\n")){
  if(line[0]!='*')continue;while(*line=='*'||*line==' ')line++;
  char *o=lines[count];size_t k=0;
  for(const char *q=line;*q&&k+4<sizeof(lines[0]);){
   if(!strncmp(q,"[[",2)){const char *e=strstr(q,"]]");if(!e)break;const char *bar=NULL;for(const char *b=q+2;b<e;b++)if(*b=='|')bar=b;
    const char *from=bar?bar+1:q+2;size_t l=(size_t)(e-from);if(k+l<sizeof(lines[0])-4){memcpy(o+k,from,l);k+=l;}q=e+2;continue;}
   if(!strncmp(q,"{{",2)){const char *e=strstr(q,"}}");q=e?e+2:q+strlen(q);continue;}
   if(!strncmp(q,"<ref",4)){const char *self=strstr(q,"/>"),*close=strstr(q,"</ref>");const char *gt=strchr(q,'>');
    if(gt&&self&&self<gt+1&&self+1==gt){q=gt+1;continue;}q=close?close+6:q+strlen(q);continue;}
   if(*q=='<'){const char *gt=strchr(q,'>');q=gt?gt+1:q+1;continue;}
   if(!strncmp(q,"''",2)){q+=2;continue;}
   if(!strncmp(q,"&nbsp;",6)){o[k++]=' ';q+=6;continue;}
   o[k++]=*q++;}
  o[k]=0;if(k>8)count++;}
 size_t used=0;int shown=0;
 for(int i=count-1;i>=0&&shown<max;i--,shown++){int len=snprintf(out+used,n-used,"%s%s",shown?"\n":"",lines[i]);if(len<0||used+(size_t)len>=n)break;used+=(size_t)len;}
 return shown;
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
 /* The next hours: the hour of day from each time ("2026-12-01T15:00"), then its temperature, sky and daytime. */
 const char *hourly=strstr(json,"\"hourly\":{");n.hours=0;
 if(hourly){float t[24],c[24],d[24];int nt=json_array(hourly,"temperature_2m",t,24),nc=json_array(hourly,"weather_code",c,24),nd=json_array(hourly,"is_day",d,24);
  const char *tm=strstr(hourly,"\"time\":[");int k=0;
  if(tm)for(const char *q=tm+8;*q&&*q!=']'&&k<24;q++)if(*q=='T'&&q[1]>='0'&&q[1]<='9'){n.hour[k++]=(q[1]-'0')*10+(q[2]-'0');}
  int m=nt<nc?nt:nc;if(k<m)m=k;
  for(int i=0;i<m;i++){n.htemp[i]=t[i];n.hcode[i]=(int)c[i];n.hday[i]=i<nd?(int)d[i]:1;}n.hours=m;}
 n.ok=true;*w=n;return true;
}
/* The US EPA's breakpoints: concentration (µg/m³) to index, linear in each band. */
typedef struct {float lo,hi;int ilo,ihi;} EpaBand;
static const EpaBand pm25_scale[]={{0,9,0,50},{9.1f,35.4f,51,100},{35.5f,55.4f,101,150},{55.5f,125.4f,151,200},{125.5f,225.4f,201,300},{225.5f,325.4f,301,500},{-1,0,0,0}};
static const EpaBand pm10_scale[]={{0,54,0,50},{55,154,51,100},{155,254,101,150},{255,354,151,200},{355,424,201,300},{425,604,301,500},{-1,0,0,0}};
static int epa_index(float c,const EpaBand *s){
 for(int i=0;s[i].lo>=0;i++)if(c<=s[i].hi||s[i+1].lo<0){float x=c>s[i].hi?s[i].hi:c;return (int)((s[i].ihi-s[i].ilo)*(x-s[i].lo)/(s[i].hi-s[i].lo)+s[i].ilo+.5f);}
 return -1;
}
static bool waqi_parse(const char *json,Weather *w){   /* {"status":"ok","data":{"aqi":57,…}}; "aqi":"-" when the station is silent */
 const char *data=json&&strstr(json,"\"status\":\"ok\"")?strstr(json,"\"data\":{"):NULL;float v;
 if(!data||!json_number(data,"aqi",&v)||v<0)return false;w->aqi=(int)(v+.5f);return true;
}
static bool air_parse(const char *json,Weather *w){
 const char *cur=json?strstr(json,"\"current\":{"):NULL;if(!cur)return false;
 float v,pm25,pm10;if(json_number(cur,"us_aqi",&v)&&v>=0){w->aqi=(int)(v+.5f);return true;}
 /* No index this hour (it is null at times): work it out from the particles, as the US EPA does. */
 int a=-1;if(json_number(cur,"pm2_5",&pm25)&&pm25>=0)a=epa_index(pm25,pm25_scale);
 if(json_number(cur,"pm10",&pm10)&&pm10>=0){int b=epa_index(pm10,pm10_scale);if(b>a)a=b;}
 if(a<0)return false;w->aqi=a;return true;
}
/* Air quality in words, and its colour. */
static const char *aqi_words(int a){return a<=50?"پاک":a<=100?"قابل قبول":a<=150?"ناسالم برای حساس‌ها":a<=200?"ناسالم":a<=300?"بسیار ناسالم":"خطرناک";}
static int aqi_color(int a){return a<=50?0x3fb950:a<=100?0xd6a01d:a<=150?0xf0883e:a<=200?0xe5534b:a<=300?0xa371f7:0x8b1a3a;}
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
