/* Prints the C engine's view of many days; core/examples/golden.rs prints the Rust engine's. Both must match. */
#include "../src/core.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int main(int argc,char **argv){
 int from=to_day(PERSIAN,(Date){1340,1,1}),to=to_day(PERSIAN,(Date){1460,12,29}),step=argc>1?atoi(argv[1]):1;
 if(argc>2){FILE *f=fopen(argv[2],"rb");if(f){static char buf[1<<20];size_t n=fread(buf,1,sizeof(buf),f);fclose(f);printf("fun %d\n",entertainment_load(buf,n));}}
 Reminder r={0};r.day=to_day(PERSIAN,(Date){1400,5,10});r.repeat=1;strcpy(r.title,"تولد سارا");reminders[0]=r;
 r.day=to_day(PERSIAN,(Date){1403,1,1});r.repeat=4;strcpy(r.title,"کلاس زبان");reminders[1]=r;
 r.day=to_day(PERSIAN,(Date){1405,9,10});r.repeat=0;strcpy(r.title,"تمدید بیمه");reminders[2]=r;
 reminders_loaded();
 static char out[RP_TEXT];
 unsigned masks[]={ALL_OPTIONS,ALL_OPTIONS|FUN_ALL,ALL_OPTIONS|DARI|NO_SKY,1|8|16|64};  /* holidays off: RoozPod 2 names a holiday even when its group is off */
 for(int j=from;j<=to;j+=step){
  for(int c=0;c<3;c++){Date d=from_day(c,j);printf("%d %d %d/%d/%d %d\n",j,c,d.y,d.m,d.d,to_day(c,d));}
  printf("hol %d\n",day_holiday(j));
  unsigned m=masks[(j/step)%4];display_preferences(m);
  summary(j,m,out);printf("%s\n--\n",out);
  char l[256];date_label(PERSIAN,j,0,l,sizeof l);printf("%s|",l);date_label(GREGORIAN,j,1,l,sizeof l);printf("%s|",l);date_label(HIJRI,j,0,l,sizeof l);printf("%s\n",l);
  if(m&FUN_ALL){entertainment_counts(j,m,l,sizeof l);printf("cnt %s\n",l);}
 }
 display_preferences(ALL_OPTIONS);
 const char *q[]={"نوروز","یلدا","کلاس","Avengers","شهادت",""};int start=to_day(PERSIAN,(Date){1405,9,24});
 for(int i=0;i<6;i++){event_search(q[i],start,ALL_OPTIONS|FUN_ALL,out);printf("search %s\n%s\n",q[i],out);}
 const char *in[]={"1405/9/24","۱۴۰۵/۰۹/۲۴","1405-12-30","1404/12/30","abc","14055/1/1","1405/1/1/",""};
 for(int c=0;c<3;c++)for(int i=0;i<8;i++){convert(c,in[i],out);printf("conv %d %s\n%s\n",c,in[i],out);printf("parse %d\n",parse_date(c,in[i]));}
 entertainment_upcoming(FUN_ALL,start,30,out);printf("up\n%s\n",out);
 return 0;
}
