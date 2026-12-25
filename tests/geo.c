/* Prints city offsets and prayer times for the C engine, to compare with core/examples/geo.rs. */
#include <stdio.h>
#include <time.h>
#include "../src/cities.h"
#include "../src/prayer.h"
int main(void){
    int n=sizeof cities/sizeof cities[0];
    for(long day=19000;day<21000;day+=7){
        time_t t=(time_t)day*86400+(day%24)*3600;
        for(int i=0;i<n;i++) printf("%ld %d %d\n",day,i,city_offset(&cities[i],t));
    }
    for(int i=0;i<n;i+=3) for(int m=1;m<=12;m++){
        time_t o[PRAYER_TIMES];
        prayer_times(2026,m,15,cities[i].lat,cities[i].lon,i%METHOD_COUNT,1+(i&1),o);
        printf("%d %d",i,m); for(int k=0;k<PRAYER_TIMES;k++) printf(" %ld",(long)o[k]); printf("\n");
    }
    return 0;
}
