/* Cities for prayer times: Persian name, English name (for search),
   latitude, longitude, standard UTC offset and daylight-saving rule.
   Coordinates are city centres (GeoNames values,
   rounded); 0.01° of longitude is about 2.4 seconds of time. Iranian
   cities first; the first entry is the default. */
#ifndef ROOZPOD_CITIES_H
#define ROOZPOD_CITIES_H
#include <stdbool.h>
#include <time.h>
#include "core.h"
/* Daylight-saving rules; offsets are standard time, minutes east of UTC. */
enum { ZONE_NONE, ZONE_EU, ZONE_US, ZONE_AUSTRALIA, ZONE_NEW_ZEALAND, ZONE_EGYPT, ZONE_LEBANON, ZONE_IRAN };
typedef struct {const char *fa,*en;double lat,lon;int utc_minutes,dst;} City;
static const City cities[]={
 {"تهران","Tehran",35.6892,51.3890,210,ZONE_IRAN},{"مشهد","Mashhad",36.2605,59.6168,210,ZONE_IRAN},{"اصفهان","Isfahan",32.6546,51.6680,210,ZONE_IRAN},
 {"شیراز","Shiraz",29.5918,52.5837,210,ZONE_IRAN},{"تبریز","Tabriz",38.0800,46.2919,210,ZONE_IRAN},{"کرج","Karaj",35.8400,50.9391,210,ZONE_IRAN},
 {"اهواز","Ahvaz",31.3183,48.6706,210,ZONE_IRAN},{"قم","Qom",34.6416,50.8746,210,ZONE_IRAN},{"کرمانشاه","Kermanshah",34.3142,47.0650,210,ZONE_IRAN},
 {"ارومیه","Urmia",37.5527,45.0761,210,ZONE_IRAN},{"رشت","Rasht",37.2808,49.5832,210,ZONE_IRAN},{"زاهدان","Zahedan",29.4963,60.8629,210,ZONE_IRAN},
 {"کرمان","Kerman",30.2839,57.0834,210,ZONE_IRAN},{"همدان","Hamedan",34.7983,48.5148,210,ZONE_IRAN},{"یزد","Yazd",31.8974,54.3569,210,ZONE_IRAN},
 {"اردبیل","Ardabil",38.2498,48.2933,210,ZONE_IRAN},{"بندرعباس","Bandar Abbas",27.1832,56.2666,210,ZONE_IRAN},{"اراک","Arak",34.0954,49.7013,210,ZONE_IRAN},
 {"زنجان","Zanjan",36.6736,48.4787,210,ZONE_IRAN},{"سنندج","Sanandaj",35.3219,46.9862,210,ZONE_IRAN},{"قزوین","Qazvin",36.2688,50.0041,210,ZONE_IRAN},
 {"خرم‌آباد","Khorramabad",33.4878,48.3558,210,ZONE_IRAN},{"گرگان","Gorgan",36.8456,54.4393,210,ZONE_IRAN},{"ساری","Sari",36.5633,53.0601,210,ZONE_IRAN},
 {"بجنورد","Bojnurd",37.4747,57.3290,210,ZONE_IRAN},{"بیرجند","Birjand",32.8663,59.2211,210,ZONE_IRAN},{"بوشهر","Bushehr",28.9234,50.8203,210,ZONE_IRAN},
 {"ایلام","Ilam",33.6374,46.4227,210,ZONE_IRAN},{"شهرکرد","Shahrekord",32.3256,50.8644,210,ZONE_IRAN},{"سمنان","Semnan",35.5729,53.3971,210,ZONE_IRAN},
 {"یاسوج","Yasuj",30.6682,51.5880,210,ZONE_IRAN},{"کاشان","Kashan",33.9850,51.4100,210,ZONE_IRAN},{"آمل","Amol",36.4696,52.3507,210,ZONE_IRAN},
 {"بابل","Babol",36.5385,52.6768,210,ZONE_IRAN},{"دزفول","Dezful",32.3830,48.4058,210,ZONE_IRAN},{"آبادان","Abadan",30.3392,48.3043,210,ZONE_IRAN},
 {"کیش","Kish",26.5578,54.0194,210,ZONE_IRAN},{"قشم","Qeshm",26.9581,56.2719,210,ZONE_IRAN},{"نیشابور","Neyshabur",36.2133,58.7958,210,ZONE_IRAN},
 {"سبزوار","Sabzevar",36.2126,57.6819,210,ZONE_IRAN},{"چابهار","Chabahar",25.2919,60.6430,210,ZONE_IRAN},{"مهاباد","Mahabad",36.7631,45.7222,210,ZONE_IRAN},
 {"خوی","Khoy",38.5503,44.9521,210,ZONE_IRAN},{"بروجرد","Borujerd",33.8973,48.7516,210,ZONE_IRAN},{"ملایر","Malayer",34.2969,48.8235,210,ZONE_IRAN},
 {"ساوه","Saveh",35.0213,50.3566,210,ZONE_IRAN},{"نجف‌آباد","Najafabad",32.6324,51.3650,210,ZONE_IRAN},{"ورامین","Varamin",35.3242,51.6457,210,ZONE_IRAN},
 {"اسلامشهر","Eslamshahr",35.5523,51.2350,210,ZONE_IRAN},{"شهریار","Shahriar",35.6597,51.0592,210,ZONE_IRAN},{"رفسنجان","Rafsanjan",30.4067,55.9939,210,ZONE_IRAN},
 {"سیرجان","Sirjan",29.4520,55.6814,210,ZONE_IRAN},{"بم","Bam",29.1060,58.3570,210,ZONE_IRAN},{"زابل","Zabol",31.0287,61.5012,210,ZONE_IRAN},
 {"گنبد کاووس","Gonbad-e Kavus",37.2500,55.1672,210,ZONE_IRAN},{"مراغه","Maragheh",37.3917,46.2394,210,ZONE_IRAN},{"لاهیجان","Lahijan",37.2072,50.0039,210,ZONE_IRAN},
 {"بندر انزلی","Bandar Anzali",37.4727,49.4622,210,ZONE_IRAN},{"نوشهر","Nowshahr",36.6490,51.4960,210,ZONE_IRAN},{"ماهشهر","Mahshahr",30.5589,49.1981,210,ZONE_IRAN},
 {"کازرون","Kazerun",29.6195,51.6541,210,ZONE_IRAN},{"جهرم","Jahrom",28.5000,53.5605,210,ZONE_IRAN},{"مرودشت","Marvdasht",29.8742,52.8025,210,ZONE_IRAN},
 {"تربت حیدریه","Torbat-e Heydarieh",35.2740,59.2195,210,ZONE_IRAN},{"قوچان","Quchan",37.1060,58.5096,210,ZONE_IRAN},{"شاهرود","Shahrud",36.4182,54.9763,210,ZONE_IRAN},
 {"دامغان","Damghan",36.1680,54.3480,210,ZONE_IRAN},{"میاندوآب","Miandoab",36.9694,46.1027,210,ZONE_IRAN},{"سقز","Saqqez",36.2499,46.2735,210,ZONE_IRAN},
 {"مریوان","Marivan",35.5219,46.1760,210,ZONE_IRAN},{"اندیمشک","Andimeshk",32.4600,48.3592,210,ZONE_IRAN},{"شوشتر","Shushtar",32.0455,48.8567,210,ZONE_IRAN},
 {"کابل","Kabul",34.5553,69.2075,270,ZONE_NONE},{"هرات","Herat",34.3529,62.2040,270,ZONE_NONE},{"مزار شریف","Mazar-i-Sharif",36.7090,67.1109,270,ZONE_NONE},
 {"دوشنبه","Dushanbe",38.5598,68.7870,300,ZONE_NONE},{"تاشکند","Tashkent",41.2995,69.2401,300,ZONE_NONE},{"سمرقند","Samarkand",39.6542,66.9597,300,ZONE_NONE},
 {"باکو","Baku",40.4093,49.8671,240,ZONE_NONE},{"ایروان","Yerevan",40.1792,44.4991,240,ZONE_NONE},{"تفلیس","Tbilisi",41.7151,44.8271,240,ZONE_NONE},
 {"استانبول","Istanbul",41.0082,28.9784,180,ZONE_NONE},{"آنکارا","Ankara",39.9334,32.8597,180,ZONE_NONE},{"دبی","Dubai",25.2048,55.2708,240,ZONE_NONE},
 {"ابوظبی","Abu Dhabi",24.4539,54.3773,240,ZONE_NONE},{"دوحه","Doha",25.2854,51.5310,180,ZONE_NONE},{"منامه","Manama",26.2285,50.5860,180,ZONE_NONE},
 {"کویت","Kuwait City",29.3759,47.9774,180,ZONE_NONE},{"مسقط","Muscat",23.5880,58.3829,240,ZONE_NONE},{"ریاض","Riyadh",24.7136,46.6753,180,ZONE_NONE},
 {"مکه","Mecca",21.3891,39.8579,180,ZONE_NONE},{"مدینه","Medina",24.5247,39.5692,180,ZONE_NONE},{"بغداد","Baghdad",33.3152,44.3661,180,ZONE_NONE},
 {"نجف","Najaf",32.0000,44.3350,180,ZONE_NONE},{"کربلا","Karbala",32.6160,44.0249,180,ZONE_NONE},{"بیروت","Beirut",33.8938,35.5018,120,ZONE_LEBANON},
 {"دمشق","Damascus",33.5138,36.2765,180,ZONE_NONE},{"قاهره","Cairo",30.0444,31.2357,120,ZONE_EGYPT},{"اسلام‌آباد","Islamabad",33.6844,73.0479,300,ZONE_NONE},
 {"کراچی","Karachi",24.8607,67.0011,300,ZONE_NONE},{"لاهور","Lahore",31.5204,74.3587,300,ZONE_NONE},{"دهلی نو","New Delhi",28.6139,77.2090,330,ZONE_NONE},
 {"کوالالامپور","Kuala Lumpur",3.1390,101.6869,480,ZONE_NONE},{"جاکارتا","Jakarta",-6.2088,106.8456,420,ZONE_NONE},{"پکن","Beijing",39.9042,116.4074,480,ZONE_NONE},
 {"توکیو","Tokyo",35.6762,139.6503,540,ZONE_NONE},{"مسکو","Moscow",55.7558,37.6173,180,ZONE_NONE},{"لندن","London",51.5074,-0.1278,0,ZONE_EU},
 {"منچستر","Manchester",53.4808,-2.2426,0,ZONE_EU},{"پاریس","Paris",48.8566,2.3522,60,ZONE_EU},{"برلین","Berlin",52.5200,13.4050,60,ZONE_EU},
 {"هامبورگ","Hamburg",53.5511,9.9937,60,ZONE_EU},{"فرانکفورت","Frankfurt",50.1109,8.6821,60,ZONE_EU},{"کلن","Cologne",50.9375,6.9603,60,ZONE_EU},
 {"مونیخ","Munich",48.1351,11.5820,60,ZONE_EU},{"آمستردام","Amsterdam",52.3676,4.9041,60,ZONE_EU},{"بروکسل","Brussels",50.8503,4.3517,60,ZONE_EU},
 {"وین","Vienna",48.2082,16.3738,60,ZONE_EU},{"زوریخ","Zurich",47.3769,8.5417,60,ZONE_EU},{"رم","Rome",41.9028,12.4964,60,ZONE_EU},
 {"میلان","Milan",45.4642,9.1900,60,ZONE_EU},{"مادرید","Madrid",40.4168,-3.7038,60,ZONE_EU},{"استکهلم","Stockholm",59.3293,18.0686,60,ZONE_EU},
 {"گوتنبرگ","Gothenburg",57.7089,11.9746,60,ZONE_EU},{"اسلو","Oslo",59.9139,10.7522,60,ZONE_EU},{"کپنهاگ","Copenhagen",55.6761,12.5683,60,ZONE_EU},
 {"هلسینکی","Helsinki",60.1699,24.9384,120,ZONE_EU},{"تورنتو","Toronto",43.6532,-79.3832,-300,ZONE_US},{"ونکوور","Vancouver",49.2827,-123.1207,-480,ZONE_US},
 {"مونترال","Montreal",45.5017,-73.5673,-300,ZONE_US},{"اتاوا","Ottawa",45.4215,-75.6972,-300,ZONE_US},{"نیویورک","New York",40.7128,-74.0060,-300,ZONE_US},
 {"واشینگتن","Washington",38.9072,-77.0369,-300,ZONE_US},{"لس‌آنجلس","Los Angeles",34.0522,-118.2437,-480,ZONE_US},{"سان‌فرانسیسکو","San Francisco",37.7749,-122.4194,-480,ZONE_US},
 {"سن‌خوزه","San Jose",37.3382,-121.8863,-480,ZONE_US},{"سیاتل","Seattle",47.6062,-122.3321,-480,ZONE_US},{"هیوستون","Houston",29.7604,-95.3698,-360,ZONE_US},
 {"دالاس","Dallas",32.7767,-96.7970,-360,ZONE_US},{"شیکاگو","Chicago",41.8781,-87.6298,-360,ZONE_US},{"آتلانتا","Atlanta",33.7490,-84.3880,-300,ZONE_US},
 {"سیدنی","Sydney",-33.8688,151.2093,600,ZONE_AUSTRALIA},{"ملبورن","Melbourne",-37.8136,144.9631,600,ZONE_AUSTRALIA},{"اوکلند","Auckland",-36.8485,174.7633,720,ZONE_NEW_ZEALAND},
};
enum { CITY_COUNT=sizeof(cities)/sizeof(cities[0]) };

/* ---------- local time of a city ---------- */
static long city_days(long y,long m,long d){   /* days since 1970-01-01 */
 if(m<=2){y--;m+=12;}return 365*y+y/4-y/100+y/400+(153*(m-3)+2)/5+d-719469;
}
static int city_weekday(long days){return (int)(((days+4)%7+7)%7);}   /* 0 Sunday */
static long city_last(long y,long m,int wd){      /* last given weekday of a month */
 long last=city_days(m==12?y+1:y,m==12?1:m+1,1)-1;return last-((city_weekday(last)-wd+7)%7);
}
static long city_nth(long y,long m,int wd,int n){  /* n-th given weekday of a month */
 long first=city_days(y,m,1);return first+((wd-city_weekday(first)+7)%7)+7*(n-1);
}
/* Minutes east of UTC at a moment, with daylight saving where the city uses it. */
static int city_offset(const City *c,time_t utc){
 int std=c->utc_minutes;long t=(long)utc;
 struct tm g;time_t local=utc+std*60;g=*gmtime(&local);long y=g.tm_year+1900;
 long s=0,e=0;bool south=false;
 switch(c->dst){
  case ZONE_EU:s=city_last(y,3,0)*86400+3600;e=city_last(y,10,0)*86400+3600;break;
  case ZONE_US:if(y<2007)return std;s=city_nth(y,3,0,2)*86400+7200-std*60;e=city_nth(y,11,0,1)*86400+7200-(std+60)*60;break;
  case ZONE_AUSTRALIA:s=city_nth(y,10,0,1)*86400+7200-std*60;e=city_nth(y,4,0,1)*86400+10800-(std+60)*60;south=true;break;
  case ZONE_NEW_ZEALAND:s=city_last(y,9,0)*86400+7200-std*60;e=city_nth(y,4,0,1)*86400+10800-(std+60)*60;south=true;break;
  case ZONE_EGYPT:if(y<2023)return std;s=city_last(y,4,5)*86400-std*60;e=(city_last(y,10,4)+1)*86400-(std+60)*60;break;
  case ZONE_LEBANON:s=city_last(y,3,0)*86400-std*60;e=city_last(y,10,0)*86400-(std+60)*60;break;
  case ZONE_IRAN:{
   /* Iran kept summer time in 1370-1384 and 1387-1401: from Farvardin 2 to the end of Shahrivar 30. */
   int jdn=(int)(local/86400+2440588);Date p=from_day(PERSIAN,jdn);
   if(!p.y||!((p.y>=1370&&p.y<=1384)||(p.y>=1387&&p.y<=1401)))return std;
   s=(long)(to_day(PERSIAN,(Date){p.y,1,2})-2440588)*86400-std*60;e=(long)(to_day(PERSIAN,(Date){p.y,6,31})-2440588)*86400-(std+60)*60;break;}
  default:return std;
 }
 bool dst=south?(t>=s||t<e):(t>=s&&t<e);
 return dst?std+60:std;
}
#endif
