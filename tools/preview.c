/* Renders RoozPod's shared interface on any system, for review and for the
 * screenshots in docs/. Shapes and atlas text are rasterised exactly as on
 * Windows; text that the atlas cannot draw is listed in a sidecar file and
 * drawn by tools/preview.py.
 *
 *   preview <atlas> <out-prefix> <page|hover> <dark 0/1> <season 0-3> [query] */
#include <time.h>
#include "../src/feed_state.h"
#include "../src/design.h"
#include "../src/raster.h"
struct Canvas {Raster r;int scale;FILE *log;};
static Canvas *current;
static void fill(Canvas *c,Box b,int radius,int rgb){
 int s=c->scale;raster_round_rect(&c->r,(float)b.x*s,(float)b.y*s,(float)b.w*s,(float)b.h*s,(float)radius*s,rgb);
}
static void stroke(Canvas *c,int x,int y,int x2,int y2,int rgb,int width){
 int s=c->scale;raster_line(&c->r,(float)x*s,(float)y*s,(float)x2*s,(float)y2*s,(float)width*s,rgb);
}
static void rim(Canvas *c,Box b,int radius,int rgb){
 int s=c->scale;raster_outline(&c->r,(float)b.x*s,(float)b.y*s,(float)b.w*s,(float)b.h*s,(float)radius*s,(float)s,rgb);
}
static void glow(Canvas *c,Box b,int radius,int cx,int cy,int reach,int rgb,bool ring){
 int s=c->scale;raster_glow(&c->r,(float)b.x*s,(float)b.y*s,(float)b.w*s,(float)b.h*s,(float)radius*s,(float)cx*s,(float)cy*s,(float)reach*s,rgb,ring,(float)s);
}
static int pixel_density(Canvas *c){return c&&c->scale>=2?2:1;}
static void image_pixels(Canvas *c,Box b,const uint32_t *px,int w,int h){
 int s=c->scale;raster_image(&c->r,b.x*s,b.y*s,b.w*s,b.h*s,px,w,h);
}
#include "../src/typography.h"
/* Clipping: text rows carry the clip box, and preview.py crops them to it. */
static Box preview_clip;static int clipping;
static void clip_begin(Canvas *c,Box b){(void)c;preview_clip=b;clipping=1;}
static void clip_end(Canvas *c){(void)c;clipping=0;}
static int text_width(Canvas *c,const char *s,int size,int weight){
 (void)c;int w=shared_width(s,size,weight);if(w>=0)return w;
 int chars=0;for(const unsigned char *q=(const unsigned char*)s;*q;q++)if((*q&0xc0)!=0x80)chars++;return chars*size*48/100;
}
static int type(Canvas *c,Box b,const char *s,int size,int bold,int rgb,int align,bool wrap){
 if(!c)c=current;
 int done=shared_type(c,b,s,size,bold,rgb,align,wrap);if(done>=0)return done;
 /* Approximate metrics for the fallback renderer. */
 int chars=0;for(const unsigned char *q=(const unsigned char*)s;*q;q++)if((*q&0xc0)!=0x80)chars++;
 int line=size*16/10,width=chars*size*52/100,lines=wrap&&b.w>0?(width+b.w-1)/b.w:1;if(lines<1)lines=1;
 int h=lines*line;
 if(b.h&&c->log){
  fprintf(c->log,"%d\t%d\t%d\t%d\t%d\t%d\t%08x\t%d\t%d\t",b.x,b.y,b.w,b.h,size,bold,rgb,align,wrap);
  if(clipping)fprintf(c->log,"\x02%d,%d,%d,%d\x02",preview_clip.x,preview_clip.y,preview_clip.w,preview_clip.h);
  if(text_direction)fputc(text_direction==1?3:4,c->log);   /* a direction the text is drawn in, as the backends do */
  for(const char *q=s;*q;q++)fputc(*q=='\n'||*q=='\t'?' ':*q,c->log);fputc('\n',c->log);
 }
 return h;
}
#include "../src/planner.h"
#include "../src/planner_actions.h"
static int ok(void){return 1;}
static int ok1(int v){(void)v;return 1;}
static int ok_s(const char *s){(void)s;return 1;}
static void none_s(const char *s){(void)s;}
static void none_n(const char *a,const char *b,const char *c,int d){(void)a;(void)b;(void)c;(void)d;}
static void none_m(unsigned m){(void)m;}
static void none(void){}
int main(int argc,char **argv){
 if(argc<6)return 2;
 if(!load_atlas(fopen(argv[1],"rb")))return 3;
 bool dark=atoi(argv[4]);int season=atoi(argv[5]);
 unsigned mask=ALL_OPTIONS;display_preferences(mask);
 if(getenv("RP_FUN")){FILE *f=fopen(getenv("RP_FUN"),"rb");static char buf[1<<20];size_t n=f?fread(buf,1,sizeof(buf)-1,f):0;if(f)fclose(f);
  buf[n]=0;if(entertainment_load(buf,n)>=0){mask|=FUN_ALL;planner.fun_time=(long long)time(NULL);}}
 if(getenv("RP_THEME")){ui_theme=atoi(getenv("RP_THEME"));planner.theme=ui_theme;}
 Palette p=theme_palette(ui_theme,season,dark);
 int start=to_day(GREGORIAN,(Date){2026,11,28});
 /* Sample reminders. */
 Reminder *r=&reminders[0];r->day=start+3;r->minute=9*60;r->repeat=2;snprintf(r->title,sizeof(r->title),"تمدید بیمهٔ خودرو");
 /* Sample notes. */
 snprintf(memos[0].text,MEMO_TEXT,"**خرید برای شب یلدا**\n- انار و هندوانه\n- آجیل و __شیرینی__\n[x] دعوت از خاله\n[ ] دعوت از دایی\n~~کیک تولد~~\nدستور پخت: https://example.com/yalda\nWatch Dune Part Three");memos[0].color=0;memos[0].pinned=1;
 snprintf(memos[1].text,MEMO_TEXT,"ایده‌های تم روزپاد: ونگوگ، گیبلی، یورها، و وایس سیتی");memos[1].color=2;
 snprintf(memos[2].text,MEMO_TEXT,"کتاب «صد سال تنهایی» را تا آخر ماه تمام کنم.");memos[2].color=3;
 r=&reminders[1];r->day=start+12;r->minute=18*60+30;r->repeat=1;snprintf(r->title,sizeof(r->title),"پرداخت قبض اینترنت");
 Canvas c={0};c.scale=2;current=&c;measure=&c;
 char path[512];snprintf(path,sizeof(path),"%s.txt",argv[2]);c.log=fopen(path,"w");
 const char *page=argv[3];int h;
 /* RP_WEATHER=<file>: an Open-Meteo answer to show. */
 if(getenv("RP_WEATHER")){FILE *f=fopen(getenv("RP_WEATHER"),"rb");static char json[1<<16];size_t n=f?fread(json,1,sizeof(json)-1,f):0;if(f)fclose(f);json[n]=0;weather_arrived(json);}
 if(getenv("RP_AIR")){char json[64];snprintf(json,sizeof(json),"{\"current\":{\"us_aqi\":%s}}",getenv("RP_AIR"));air_arrived(json);}   /* an air quality to show */
 if(!strcmp(page,"json")){static char j[1<<17];widget_json(mask,j,sizeof(j));puts(j);return 0;}   /* what the macOS widgets are given */
 if(!strcmp(page,"notice")||!strcmp(page,"notice2")){
  const char *kind=page[6]?"۱۰ دقیقه تا قرار بعدی":"یادآور",*title=page[6]?"جلسهٔ هفتگی تیم طراحی":"تمدید بیمهٔ خودرو";
  const char *detail=page[6]?"ساعت ۱۴:۳۰":"۷ آذر ۱۴۰۵ ـ ساعت ۰۹:۰۰ ـ هر سال";
  FILE *log=c.log;c.log=NULL;h=notice_page(&c,kind,title,detail,p,false);c.log=log;
  c.r.w=NOTICE_WIDTH*2;c.r.h=h*2;c.r.px=calloc((size_t)c.r.w*c.r.h,4);notice_page(&c,kind,title,detail,p,true);
 }else if(!strcmp(page,"sticky")){
  FILE *log=c.log;c.log=NULL;h=sticky_page(&c,&memos[0],p,false);c.log=log;
  c.r.w=STICKY_WIDTH*2;c.r.h=h*2;c.r.px=calloc((size_t)c.r.w*c.r.h,4);sticky_page(&c,&memos[0],p,true);
 }else if(!strncmp(page,"widget",6)){   /* widget, widget1 (today), widget2 (prayer times) */
  int kind=page[6]?page[6]-'0':0;
  FILE *log=c.log;c.log=NULL;h=widget_page(&c,p,false,true,kind);c.log=log;
  c.r.w=widget_width(kind)*2;c.r.h=h*2;c.r.px=calloc((size_t)c.r.w*c.r.h,4);widget_page(&c,p,true,true,kind);
 }else if(!strcmp(page,"hover")){
  if(getenv("RP_CLOCKS"))sscanf(getenv("RP_CLOCKS"),"%d,%d",&planner.clock2,&planner.clock3);
  char snap[RP_TEXT];day_snapshot(mask,snap);
  FILE *log=c.log;c.log=NULL;h=hover_page(&c,snap,p,false);c.log=log;
  c.r.w=POPOVER_WIDTH*2;c.r.h=h*2;c.r.px=calloc((size_t)c.r.w*c.r.h,4);hover_page(&c,snap,p,true);
 }else{
  static const char *names[]={"month","upcoming","search","notes","memos","convert","general","calendars","events","feeds","prayer","cities","fun","onboard","themes"};
  int pg=MONTH;for(int i=0;i<PAGE_COUNT;i++)if(!strcmp(page,names[i]))pg=i;
  planner.day=start;planner.max_height=getenv("RP_HEIGHT")?atoi(getenv("RP_HEIGHT")):1000;planner.appearance=0;planner.alert=1;planner.mouse_x=planner.mouse_y=-1;
  if(getenv("RP_CAL"))planner.cal=atoi(getenv("RP_CAL"));
  if(getenv("RP_FOCUS"))planner.focus_id=atoi(getenv("RP_FOCUS"));
  if(getenv("RP_UPDATE"))snprintf(planner.update_tag,sizeof(planner.update_tag),"%s",getenv("RP_UPDATE"));
  if(getenv("RP_DAY"))planner.day=start+atoi(getenv("RP_DAY"));
  if(getenv("RP_MOUSE")){planner.mouse_x=200;planner.mouse_y=atoi(getenv("RP_MOUSE"));}
  open_page(pg);
  if(argc>6){if(pg==CITIES)snprintf(planner.city_query,sizeof(planner.city_query),"%s",argv[6]);else snprintf(planner.query,sizeof(planner.query),"%s",argv[6]);}
  if(getenv("RP_DIFF")){planner.diff_mode=1;planner.conv_day=start-atoi(getenv("RP_DIFF"));planner.conv_day2=start;}
  if(getenv("RP_AGE")){planner.diff_mode=2;planner.birth_day=start-atoi(getenv("RP_AGE"));}
  if(getenv("RP_STEP"))planner.onboard_step=atoi(getenv("RP_STEP"));
  if(getenv("RP_WIDE"))planner.wide=1;   /* the full window */
  if(getenv("RP_WORLD"))planner.diff_mode=3;   /* the converter's world time */
  if(getenv("RP_TOOL")){planner.diff_mode=atoi(getenv("RP_TOOL"));planner.loan_rate=23;planner.loan_months=12;   /* a tool, with something typed */
   snprintf(draft_loan,sizeof(draft_loan),"100000000");snprintf(draft_check,sizeof(draft_check),"6219861034529007");}
  if(getenv("RP_NOTE")){snprintf(reminder_notes[0],sizeof(reminder_notes[0]),"%s","بیمه‌نامهٔ شمارهٔ ۱۲۳۴۵");}
  if(getenv("RP_WEEK"))planner.week_view=1;   /* the calendar as a week */
  if(getenv("RP_YEARS")){planner.year_grid=1;planner.year_base=atoi(getenv("RP_YEARS"));}   /* the year grid of the first picker, from this year */
  if(getenv("RP_CLOCKS"))sscanf(getenv("RP_CLOCKS"),"%d,%d",&planner.clock2,&planner.clock3);
  if(getenv("RP_THEME")){planner.theme=atoi(getenv("RP_THEME"));ui_theme=planner.theme;}
  if(getenv("RP_METHOD"))planner.method=atoi(getenv("RP_METHOD"));
  if(getenv("RP_CITY"))planner.city=atoi(getenv("RP_CITY"));
  if(pg==NOTES){planner.lead=1;reminders[0].lead=2;}
  if(pg==NOTES)snprintf(draft_title,sizeof(draft_title),"قرار دندان‌پزشکی");
  if(pg==UPCOMING){int keep=planner.page;planner.page=MONTH;planner_layout(mask);planner.page=keep;}   /* as in the app: «پیش رو» takes the calendar's height */
  FILE *log=c.log;c.log=NULL;planner_layout(mask);c.log=log;
  c.r.w=board_width()*2;c.r.h=planner.height*2;c.r.px=calloc((size_t)c.r.w*c.r.h,4);
  if(getenv("RP_TIME"))planner.now_ms=atol(getenv("RP_TIME"));   /* moment of the moving backdrop, in ms */
  if(getenv("RP_STILL"))planner.still=1;
  /* RP_MOTION=frames,ms: the backdrop alone at one point per pixel, frame after frame, as raw RGB in <prefix>.rgb */
  if(getenv("RP_MOTION")){int frames=0,ms=50;sscanf(getenv("RP_MOTION"),"%d,%d",&frames,&ms);
   char rp[512];snprintf(rp,sizeof(rp),"%s.rgb",argv[2]);FILE *o=fopen(rp,"wb");Canvas one={{0},1,NULL};
   one.r.w=WIDTH;one.r.h=planner.height;one.r.px=calloc((size_t)WIDTH*planner.height,4);
   for(int k=0;k<frames;k++){art_time=k*ms/1000.f;backdrop(&one,box(0,0,WIDTH,planner.height),p);art_time=-1;
    for(int i=0;i<one.r.w*one.r.h;i++){uint32_t v=one.r.px[i];fputc((v>>16)&255,o);fputc((v>>8)&255,o);fputc(v&255,o);}}
   fclose(o);}
  if(getenv("RP_BENCH")){int n=atoi(getenv("RP_BENCH"));clock_t t0=clock();   /* the moving backdrop's cost per frame, at two pixels per point */
   int bw,bh;for(int k=0;k<n;k++){art_time=1+k*.05f;if(getenv("RP_FULL"))backdrop(&c,box(0,0,WIDTH,planner.height),p);else backdrop_pixels(&c,box(0,0,WIDTH,planner.height),p,&bw,&bh);art_time=-1;}
   fprintf(stderr,"%.2f ms a frame\n",(clock()-t0)*1000.0/CLOCKS_PER_SEC/n);}
  planner_paint(&c,p,-1);
  for(int i=0;i<planner.count;i++){Part *a=&planner.parts[i];if(a->kind!=EDIT)continue;
   size_t cap;char *val=field_buffer(a->id,&cap);bool empty=!val||!*val;
   Box b=a->bounds;
   fprintf(c.log,"%d\t%d\t%d\t%d\t%d\t%d\t%08x\t%d\t%d\t%s\n",b.x+6,b.y,b.w-12,b.h,a->size==TITLE?TITLE:BODY,a->bold,empty?p.muted:p.ink,a->align==CENTER?CENTER:LEADING,0,empty?a->text:val);
  }
 }
 fclose(c.log);
 snprintf(path,sizeof(path),"%s.ppm",argv[2]);FILE *f=fopen(path,"wb");
 fprintf(f,"P6\n%d %d\n255\n",c.r.w,c.r.h);
 for(int i=0;i<c.r.w*c.r.h;i++){uint32_t v=c.r.px[i];fputc((v>>16)&255,f);fputc((v>>8)&255,f);fputc(v&255,f);}
 fclose(f);
 /* (void) silence unused callbacks in this harness */
 Platform unused={ok,ok1,ok_s,none_n,none_m,ok_s,none_s,none};(void)unused;
 return 0;
}
