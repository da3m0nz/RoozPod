#include "../src/core.h"
#include <assert.h>
#include <string.h>
#include <stdio.h>
int main(void){
 int j=to_day(GREGORIAN,(Date){2026,11,28});
 assert(j && j==to_day(PERSIAN,(Date){1405,9,7}));
 for(int k=to_day(PERSIAN,(Date){1304,1,1});k<=to_day(PERSIAN,(Date){1498,12,30});k++)
  for(int c=0;c<3;c++)assert(to_day(c,from_day(c,k))==k);
 char text[RP_TEXT];summary(j,255,text);puts(text);assert(strstr(text,"شنبه") && strstr(text,"نیروی دریایی"));
 summary(to_day(PERSIAN,(Date){1405,1,1}),128,text);assert(strstr(text,"تعطیل رسمی") && !strstr(text,"نوروز"));
 convert(0,"۱۴۰۵/۰۹/۰۷",text);assert(strstr(text,"۲۸ نوامبر ۲۰۲۶"));
 convert(0,"۱۴۰۵/۱۲/۳۰",text);assert(strstr(text,"معتبر"));
 assert(!to_day(1,(Date){2025,2,29}));
 return 0;
}
