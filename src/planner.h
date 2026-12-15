/* RoozPod's main window, shared by both desktops.
 *
 * planner_layout() turns the current state into a flat list of parts with
 * logical geometry. planner_paint() draws every part; backends only add
 * native text fields for EDIT parts and route clicks to planner_action(). */
#ifndef RP_PLANNER_H
#define RP_PLANNER_H
#include <time.h>
#include <stdlib.h>
#include "prayer.h"
#include "cities.h"
#include "tools.h"

enum { MONTH, UPCOMING, SEARCH, NOTES, MEMOS, CONVERT, GENERAL, CALENDARS, EVENTS, FEEDS, PRAYER, CITIES, FUN, ONBOARD, THEMES, PAGE_COUNT };
enum { TEXT, BUTTON, EDIT, CARD, RULE, DAY, SWITCH, TRACK, DETAILS, GLYPH, WHEEL, TILE, DOTS, THUMB, WEATHER, HOURS, FORECAST, QIBLA, CHIP };   /* CHIP: an event inside a day of the full window's month (role: 0 event, 1 holiday, 2 reminder) */
enum { PLAIN, PROMINENT, TINTED, LINK, DANGER, SEGMENT, NAV_ROW, ICON_BUTTON, SIDE_ROW };   /* SIDE_ROW: a section in the full window's sidebar */
enum { INK, MUTED, ACCENT, RED, FAINT };

enum {
 NO_ACTION, GO_SETTINGS, TAB_MONTH, TAB_UPCOMING, TAB_SEARCH, TAB_NOTES, TAB_MEMOS, TAB_CONVERT, GO_BACK,
 PREV_MONTH, NEXT_MONTH, TODAY_BTN, COPY_TEXT, COPY_NUMBER, SAVE_NOTE, MORE_NOTES,
 LOGIN_SWITCH, ALERT_SWITCH, OPEN_CALENDARS, OPEN_EVENTS, OPEN_FEEDS, SAVE_FEEDS,
 OPEN_SOURCES, QUIT_APP, TODAY_INPUT,
 QUERY_FIELD, TITLE_FIELD, CLOCK_FIELD, DATE_FIELD, FEEDS_FIELD,
 OPEN_PRAYER, OPEN_CITIES, PRAYER_SWITCH, AZAN_SWITCH, CITY_FIELD, UPDATE_SWITCH, GET_UPDATE, MEMO_FIELD, LINK_FIELD,
 BOARD_ALPHA_FIRST=220, HOVER_ALPHA_FIRST=224, WHEEL_FIRST=230,   /* date pickers: 3 columns (day, month, year) each */
 MODE_FIRST=240, LEAD_FIRST=244, HOTKEY_SWITCH=248, EXPORT_NOTES=249, IMPORT_NOTES=250, TODAY_INPUT2=251, OPEN_FUN=252, FUN_REFRESH=253, ONB_NEXT=254, ONB_BACK=255, ONB_SKIP=256, ONB_FINISH=257,
 UP_PREV=258, UP_TODAY=259, UP_NEXT=260, UP_FILTER_FIRST=262, OPEN_UPCOMING_DAY=270,
 UP_REMIND_FIRST=700,   /* 700–999: a reminder for an item of «پیش رو» */
 CLOCK_SWITCH=271, OPEN_CLOCK2=272, OPEN_CLOCK3=273, CLOCK_NONE=274, MEMO_SAVE=275, MEMO_CANCEL=276, MEMO_COLOR_FIRST=277, MEMO_MORE=281,
 MEMO_FORMAT_FIRST=282,   /* 6: bold, underline, strike, list, checklist, link */ MEMO_ITALIC=288, HIDE_BOARD=289, OPEN_FULL=296,   /* the full window */
 NOTE_FIELD=290, LOAN_FIELD=291, CHECK_FIELD=292, TEXT_FA=293, TEXT_EN=294, TEXT_CLEAN=295,   /* a reminder's note; the tools' fields and text buttons */
 SHIFT_DIR_FIRST=688, SHIFT_STEP_FIRST=690, SHIFT_PRESET_FIRST=694, LOAN_MONTHS_DOWN=698, LOAN_MONTHS_UP=699,   /* MODE2_FIRST 680–687: the tools */
 LOAN_KIND_FIRST=1394, LOAN_RATE_DOWN=1397, LOAN_RATE_UP=1398, LOAN_REMIND=1399,
 MEMO_PIN_FIRST=500, MEMO_EDIT_FIRST=530, MEMO_DELETE_FIRST=560, THEME_FIRST_ID=586, OPEN_THEMES=594, OPEN_LOCATION=595, TODAY_NOTE=596, CHECK_UPDATE=597, INSTALL_UPDATE=598, LATER_UPDATE=599, MOTION_SWITCH=600, TIME_WHEEL=601,   /* 601 the hour, 602 the minutes of a new reminder */
 DETAILS_MORE=603, OUTSIDE_SWITCH=604, LINK_APPLY=605, LINK_CANCEL=606, YEAR_PREV=607, YEAR_NEXT=608, YEAR_CLOSE=609, YEAR_FIRST=610,   /* 610–619: the years in the grid */
 WIDGET_SWITCH=620, WEATHER_SWITCH=621, WEATHER_ALERT_SWITCH=622, WIDGET2_SWITCH=623, WIDGET3_SWITCH=624, BAR_FIRST=625,   /* 625–627: beside the menu bar icon */
 VIEW_FIRST=650, WEEK_DAY_FIRST=652, CAL_ADD_FIRST=400, REPEAT2_FIRST=470, MEMO_DAY_SWITCH=476, SYNC_SWITCH=477, SYNC_FOLDER=478, MODE2_FIRST=680,   /* 680–683: the converter's tabs */ NOTE_FOUND_FIRST=480,   /* 480–503: a note found by search */   /* 400–463: a reminder into another calendar */   /* «ماه» / «هفته»; 652–658 the days of the week view */
 THEME_FIRST=40, COPY_CAL_FIRST=44, REPEAT_FIRST=48, SOURCE_FIRST=52,
 DAY_FIRST=60, OPTION_FIRST=100, DELETE_FIRST=130, METHOD_FIRST=200, ASR_FIRST=210, CITY_FIRST=1000, COUNTDOWN_FIRST=1330,   /* 1330–1393: a reminder in «شمارش معکوس» or not */ ACTION_LIMIT=1400
};
/* A note's styles (see «rich notes» below). */
enum { RICH_BOLD=1, RICH_UNDER=2, RICH_STRIKE=4, RICH_LINK=8, RICH_ITALIC=16 };   /* italic is ''written so'' */
#define RICH_MARK(q) (!strncmp(q,"**",2)?RICH_BOLD:!strncmp(q,"__",2)?RICH_UNDER:!strncmp(q,"~~",2)?RICH_STRIKE:!strncmp(q,"''",2)?RICH_ITALIC:0)
/* The keys that open the calendar from anywhere, as each system writes them. */
#ifdef __APPLE__
#define HOTKEY_LABEL "باز کردن تقویم با \u202aControl\u00a0+\u00a0Option\u00a0+\u00a0R\u202c"
#else
#define HOTKEY_LABEL "باز کردن تقویم با Ctrl\u00a0+\u00a0Alt\u00a0+\u00a0R"
#endif
static bool air_from_waqi(void);
/* The whole window: the small one, or the full one with its sidebar. */
static int board_width(void);
static void update_version(char *out,size_t n);
static int painting_part=-1;   /* the part being painted, for the scrolling title */
/* Text flags */
enum { MARQUEE=1<<10, KEEP_SIDE=1<<11 };   /* KEEP_SIDE: an English text stays on the right, like the Persian around it */   /* a one-line title wider than its box: it scrolls to show the rest */
/* Day flags */
enum { DAY_TODAY=1, DAY_SELECTED=2, DAY_HOLIDAY=4, DAY_EVENTS=8, DAY_REMINDER=16 };

typedef struct {
 Box bounds;
 int id,kind,style,size,role,align,flags,glyph;
 int bold;          /* REGULAR, BOLD or SERIF */
 bool wrap,on,enabled;
 char text[512];
} Part;

enum { MAX_PARTS=180 };
typedef struct {
 Part parts[MAX_PARTS];
 int count,page,day,cal,repeat,note_page,appearance,login,alert,source,height;
 int mouse_x,mouse_y;     /* pointer in logical points, -1 when outside */
 bool fields_dirty;       /* an action rewrote a field buffer; backends refresh their controls */
 bool paint_placeholders; /* the backend's text fields show the board behind them (Windows) */
 bool paint_fields;       /* the board draws single-line fields itself; the native field only takes input (Windows) */
 int caret_id;            /* field with the text cursor, 0 for none */
 int caret_byte;          /* cursor position as a byte offset into the field's text */
 bool caret_on,select_all;
 int city,method,asr,prayer_off,azan;   /* prayer times: city index, method, Hanafi asr, hidden, silent adhan notices */
 int no_update_check;     /* do not look for new releases */
 int board_alpha,hover_alpha;   /* window opacity steps: 0 100%, 1 90%, 2 80%, 3 70% */
 int still;               /* the theme's backdrop does not move */
 int details_day;         /* the day whose details are shown in full («بیشتر»), 0 for none */
 int close_outside;
 int link_open;
 int year_grid,year_base;
 int widget;              /* desktop widgets shown: 1 the month, 2 today and its weather, 4 prayer times */
 int widget_x[3],widget_y[3];   /* where each was left (0, 0 not placed yet) */
 int bar_extra;           /* beside the menu bar icon (Mac): 0 nothing, 1 the second clock, 2 the next prayer time */
 int no_weather;          /* the weather is not fetched or shown */
 int week_view;
 int memo_link,memo_link_day;
 int sync_on;             /* reminders and notes are shared through a cloud folder */
 char sync_path[520];     /* that folder (set by the backend) */
 char sync_state[160];    /* the last sync, in words */   /* the note being written shows on a day's card, and which */           /* the calendar shows a week, a row a day, instead of the month */
 int no_weather_alert;    /* no notice of rain, snow, storms, frost or bad air */
 int weather_alerted;     /* the day the last weather notice was given */
 long long weather_tried; /* when the forecast was last asked for */  /* a date picker's years shown as a grid (picker + 1, 0 none), from this year, ten at a time */           /* the note editor asks for a link's address */       /* the window closes on a click elsewhere (otherwise it stays, and closes itself after 90 s away) */
 int confirm_id;          /* a delete button pressed once: it now asks «حذف؟» and a second press deletes */
 bool reduce_motion;      /* the system asks for less motion (set by the backend) */
 int focus,focus_id;      /* part with keyboard focus (-1 none) and its action id, kept across layouts */
 char update_tag[32];     /* newer release found on GitHub, e.g. "v1.2.0" */
 char update_later[32];   /* the release the user put off with «بعداً» */
 int update_state;        /* 0 idle, 1 checking, 2 up to date, 3 check failed, 4 downloading, 5 download failed, 6 installer opened */
 int update_progress;     /* percent downloaded */
 char city_query[128];
 int note_minute;         /* the new reminder's time, minutes past midnight + 1 (0: not chosen yet, 9:00) */
 int note_day,conv_day,conv_day2,birth_day;   /* dates in the reminder, converter, distance and age pickers (day numbers) */
 int diff_mode;           /* the tools: 0 convert, 1 distance between two dates, 2 age, 3 world time, 4 a date moved by days, 5 instalments, 6 text, 7 checking numbers */
 int shift_days,shift_back;   /* how many days, and before (1) or after */
 int loan_kind,loan_months,loan_rate;   /* 0 a bank loan, 1 qard al-hasan, 2 four parts (SnapPay, TorobPay, DigiPay); the rate is the yearly percent, or the fee for four parts */
 int lead;                /* early alert for a new reminder: 0 none, 1 an hour, 2 a day */
 int wide;                /* the full window (sidebar and room) rather than the small one */
 int memo_format;         /* what the note editor writes now (the platform keeps it): RICH_BOLD, _UNDER, _STRIKE, _ITALIC; 32 a list, 64 a checklist */
 int no_hotkey;           /* Ctrl+Alt+R (Control-Option-R on the Mac) does not open the calendar */
 int fun_busy,fun_failed; /* entertainment calendar download in progress, last one failed */
 long long fun_time;      /* when the entertainment calendar was last received (0 never) */
 int onboarded;           /* the first-run setup was completed */
 int onboard_step;        /* its current step */
 int up_start,up_filter;  /* «پیش رو»: first day of the week shown, and the kind (0 all, 1 events, 2-5 a kind of work) */
 int clock2,clock3;       /* the second and third clocks: city index + 1, 0 for none (the first is the chosen city's) */
 int no_clocks;           /* hide the clocks */
 int city_pick;           /* what the city list chooses: 1 your city, 2 or 3 a clock, 4 the prayer-times city */
 int prayer_city;         /* the prayer-times city plus one, 0 for your own city */
 int theme;               /* THEME_SEASON … THEME_NEON */
 int memo_color,memo_editing,memo_page;   /* the note being written: its colour, the note it replaces plus one (0 a new one), the page of the list */
 int wheel_id,wheel_dir;  /* last column that rolled and its direction, for the animation */
 long anim_start,now_ms;  /* milliseconds; the backend sets now_ms before painting */
 int max_height;          /* tallest window the screen allows, set by the backend (0 = no limit) */
 bool marquee;            /* a title is scrolling: the backend repaints about 25 times a second */
 int marquee_part;        /* the long title under the pointer (-1 none), and when it started moving */
 long marquee_start;
 int scroll,content_height,fixed;   /* scrolling: how far down, the page's full height, how many parts (the tabs) stay put */
 char feedback[256],query[256],date_input[64],result[RP_TEXT],details[RP_TEXT];
} Planner;
static Planner planner;
static Canvas *measure;    /* set by the backend before planner_layout() */

static const char *repeats[]={"یک‌بار","هر ماه","هر سال","هر روز","هر هفته"};   /* stored values; 3 and 4 came later */
static const int repeat_order[]={0,3,4,1,2};   /* as offered: once, daily, weekly, monthly, yearly */
static const char *leads[]={"سر وقت","۱ ساعت قبل","۱ روز قبل"};
static const char *appearances[]={"خودکار","روشن","تیره"};
static const char *page_titles[]={"تقویم","پیش رو","جست‌وجو","یادآور","یادداشت","تبدیل","تنظیمات","تقویم‌ها","رویدادها","تقویم‌های شخصی","اوقات شرعی","انتخاب شهر","دنیای سرگرمی","راه‌اندازی","تم‌ها"};
/* ---------- notes ---------- */
/* Notes are kept on this computer; a pinned note also stays on the desktop as a sticky note. */
enum { MAX_MEMOS=24, MEMO_TEXT=1000, STICKY_WIDTH=230 };
typedef struct {char text[MEMO_TEXT];int color,pinned,x,y;} Memo;   /* x, y: where the sticky note was left (0, 0 not placed yet) */
static int memo_day[MAX_MEMOS];   /* the day a note shows on (0 none); kept apart from Memo, whose size is saved */
static void memo_excerpt(const char *s,char *out,size_t n,size_t keep);
static void plain_note(const char *s,char *out,size_t n);
static Memo memos[MAX_MEMOS];
static char draft_memo[MEMO_TEXT];
static char draft_link[300];   /* the address for a link being added to a note */
static void plain_note(const char *s,char *out,size_t n);
static const char *theme_names[THEME_COUNT]={"فصلی","مینیمال","شیشه‌ای","شب پرستاره","گیبلی","یورها","رترو","وایس سیتی"};
static const char *memo_colors[]={"زرد","صورتی","آبی","سبز"};
static char draft_note[120],draft_loan[40],draft_check[64];   /* a new reminder's note; the instalment amount; a number to check */
static char reminder_notes[MAX_REMINDERS][120];   /* a note for each reminder (saved beside them) */
static char draft_title[256],draft_clock[32]="۰۹:۰۰",draft_feeds[MAX_FEEDS*(URL_BYTES+2)];

static int parent_page(int page){
 if(page==GENERAL)return MONTH;
 if(page==ONBOARD)return -1;
 if(page==THEMES)return planner.onboarded?GENERAL:ONBOARD;
 /* During the first-run setup, the city list and personal calendars return to it. */
 if(page==FEEDS)return planner.onboarded?EVENTS:ONBOARD;
 if(page==CITIES)return planner.city_pick==4?PRAYER:planner.city_pick>=2?GENERAL:planner.onboarded?GENERAL:ONBOARD;
 return page>GENERAL?GENERAL:-1;
}
static int board_width(void){return planner.wide?full_w:POPOVER_WIDTH;}
static void set_page(int page){
 if(page!=planner.page)planner.scroll=0;
 planner.page=page;planner.feedback[0]=0;
 if(!planner.day)planner.day=today();
}
static char *field_buffer(int id,size_t *cap){
 #define RP_FIELD(name) do{if(cap)*cap=sizeof(name);return name;}while(0)
 if(id==QUERY_FIELD)RP_FIELD(planner.query);
 if(id==TITLE_FIELD)RP_FIELD(draft_title);
 if(id==CLOCK_FIELD)RP_FIELD(draft_clock);
 if(id==DATE_FIELD)RP_FIELD(planner.date_input);
 if(id==FEEDS_FIELD)RP_FIELD(draft_feeds);
 if(id==CITY_FIELD)RP_FIELD(planner.city_query);
 if(id==MEMO_FIELD)RP_FIELD(draft_memo);
 if(id==LINK_FIELD)RP_FIELD(draft_link);
 if(id==NOTE_FIELD)RP_FIELD(draft_note);
 if(id==LOAN_FIELD)RP_FIELD(draft_loan);
 if(id==CHECK_FIELD)RP_FIELD(draft_check);
 #undef RP_FIELD
 if(cap)*cap=0;return NULL;
}
static void set_field(int id,const char *value){
 size_t cap;char *dst=field_buffer(id,&cap);
 if(dst&&strlen(value)<cap)memcpy(dst,value,strlen(value)+1);
}

/* ---------- part builders ---------- */
static Part *add(int kind,int id,Box b){
 if(planner.count>=MAX_PARTS)return &planner.parts[MAX_PARTS-1];
 Part *p=&planner.parts[planner.count++];
 memset(p,0,sizeof(*p));p->kind=kind;p->id=id;p->bounds=b;p->enabled=true;p->align=LEADING;p->size=BODY;
 return p;
}
static Part *text(Box b,const char *s,int size,int bold,int role,int align){
 Part *p=add(TEXT,0,b);snprintf(p->text,sizeof(p->text),"%s",s);
 p->size=size;p->bold=bold;p->role=role;p->align=align;return p;
}
static Part *wrapped(int x,int y,int w,const char *s,int size,int role){
 /* Ragged lines on the reading side, like the rest of the interface (no justification). */
 int h=type(measure,box(x,0,w,0),s,size,REGULAR,0,LEADING,true);
 Part *p=text(box(x,y,w,h),s,size,REGULAR,role,LEADING);p->wrap=true;return p;
}
static Part *button(int id,Box b,const char *s,int style){
 Part *p=add(BUTTON,id,b);snprintf(p->text,sizeof(p->text),"%s",s);p->style=style;
 p->size=style==PROMINENT?BODY:FOOTNOTE;p->bold=style==PROMINENT||style==TINTED;p->align=CENTER;return p;
}
/* A link on the left, its words lined up with the text inside the cards (as the captions are on the right). */
static Part *edge_link(int id,int y,const char *label){Part *b=button(id,box(MARGIN+INSET,y-3,110,32),label,LINK);b->align=TRAILING;return b;}
static Part *icon_button(int id,Box b,int glyph,const char *label){
 Part *p=button(id,b,label,ICON_BUTTON);p->glyph=glyph;return p;
}
/* A delete button that asks first: pressed once it becomes «حذف؟», pressed again it deletes. */
static Part *delete_button(int id,Box b,const char *label){
 if(planner.confirm_id==id){Part *p=button(id,box(b.x,b.y,58,b.h),"حذف؟",DANGER);snprintf(p->text,sizeof(p->text),"حذف؟");return p;}
 Part *p=icon_button(id,b,ICON_TRASH,label);p->role=RED;return p;
}
static void card(Box b){add(CARD,0,b);}
static void rule(int y){add(RULE,0,box(MARGIN+INSET,y,CONTENT-INSET,1));}
static void section(int *y,const char *title){
 text(box(MARGIN+INSET,*y,CONTENT-2*INSET,20),title,CAPTION,BOLD,MUTED,LEADING);*y+=24;
}
/* A segmented control whose segments are ids first..first+n-1, right to left. */
static void segmented(Box b,int first,int n,const char *const *labels,int selected){
 add(TRACK,0,b);
 int inner=b.w-4;
 for(int i=0;i<n;i++){
  int x0=b.x+2+inner-(i+1)*inner/n,x1=b.x+2+inner-i*inner/n;
  Part *p=button(first+i,box(x0,b.y+2,x1-x0,b.h-4),labels[i],SEGMENT);p->on=i==selected;p->bold=i==selected;
 }
}
static const City *home_city(void);static void city_now_fa(const City *c,char *out,size_t n);static int clock_cities(const City *list[3]);
/* The full window's sidebar, right of the pages: the sections, search, today, and settings. */
static void sidebar(void){
 Planner *v=&planner;int x=WIDTH,w=SIDEBAR_WIDTH,y=18,h=v->wide&&v->max_height>0&&v->max_height<full_h?v->max_height:full_h;
 text(box(x+16,y,w-60,28),"روزپاد",TITLE,SERIF,INK,LEADING);y+=48;
 {Part *b=button(TAB_SEARCH,box(x+12,y,w-24,34),"جست‌وجو",SIDE_ROW);b->glyph=ICON_SEARCH;b->on=v->page==SEARCH;}y+=46;
 static const int pages[]={MONTH,UPCOMING,NOTES,MEMOS,CONVERT},ids[]={TAB_MONTH,TAB_UPCOMING,TAB_NOTES,TAB_MEMOS,TAB_CONVERT},glyphs[]={ICON_CALENDAR,ICON_WEEK,ICON_BELL,ICON_NOTE,ICON_TOOLS};
 static const char *names[]={"تقویم","پیش رو","یادآور","یادداشت","ابزار"};
 for(int k=0;k<5;k++){Part *b=button(ids[k],box(x+12,y,w-24,36),names[k],SIDE_ROW);b->glyph=glyphs[k];b->on=v->page==pages[k];y+=40;}
 /* today, at a glance, above settings */
 {int ty=h-56-88;card(box(x+12,ty,w-24,80));char buf[RP_TEXT],weekday[64]="",date[96],head[200],t[32];int j=today();summary(j,0,buf);sscanf(buf,"%63[^\n]",weekday);
  date_label(PERSIAN,j,0,date,sizeof(date));char *yr=strrchr(date,' ');if(yr)*yr=0;snprintf(head,sizeof(head),"%s، %s",weekday,date);
  text(box(x+24,ty+10,w-48,18),"امروز",CAPTION,REGULAR,MUTED,LEADING);
  text(box(x+24,ty+28,w-48,24),head,FOOTNOTE,BOLD,INK,LEADING);
  if(v->no_clocks){if(city_now_fa(home_city(),t,sizeof(t)),*t){char line[96];snprintf(line,sizeof(line),"%s %s",home_city()->fa,t);text(box(x+24,ty+52,w-48,18),line,CAPTION,REGULAR,MUTED,LEADING);}}
  else{const City *list[3];int count=clock_cities(list);char line[300]="";   /* the clocks: the chosen city's, then up to two more */
   for(int i=0;i<count;i++){char u[32];city_now_fa(list[i],u,sizeof(u));size_t l=strlen(line);snprintf(line+l,sizeof(line)-l,"%s%s %s",i?"  ـ  ":"",list[i]->fa,u);}
   text(box(x+24,ty+52,w-48,18),line,CAPTION,REGULAR,MUTED,LEADING);}}
 {Part *b=button(GO_SETTINGS,box(x+12,h-52,w-24,36),"تنظیمات",SIDE_ROW);b->glyph=ICON_GEAR;b->on=v->page>=GENERAL&&v->page!=ONBOARD;}
#ifndef __APPLE__
 icon_button(HIDE_BOARD,box(x+12,16,32,32),ICON_CLOSE,"بستن پنجره");   /* in the sidebar's corner; the Mac window has its own buttons */
#endif
}
static void toolbar(void){
 Planner *v=&planner;
 if(v->page==ONBOARD)return;
 if(v->wide){sidebar();
  if(v->page>=GENERAL){int parent=parent_page(v->page);   /* settings: back, and the page's name */
   if(parent!=MONTH){Part *back=button(GO_BACK,box(WIDTH-MARGIN-116,12,116,32),page_titles[parent],LINK);back->glyph=ICON_BACKWARD;back->align=LEADING;back->size=BODY;}
   text(box(100,10,WIDTH-200,34),page_titles[v->page],HEADLINE+1,SERIF,INK,CENTER);}
  return;}
 if(v->page<GENERAL){   /* the small window: a glance at the month; the rest is in the full window */
  icon_button(HIDE_BOARD,box(MARGIN,12,32,32),ICON_HIDE,"بستن پنجره");   /* puts the calendar away, as a click on the icon does */
  icon_button(OPEN_FULL,box(MARGIN+36,12,32,32),ICON_EXPAND,"پنجرهٔ کامل");
  icon_button(GO_SETTINGS,box(MARGIN+72,12,32,32),ICON_GEAR,"تنظیمات");
  /* the clocks, on the reading side: the chosen city's, then up to two more */
  if(!v->no_clocks){const City *list[3];int count=clock_cities(list);
   char t[32],first[160],rest[240]="";city_now_fa(list[0],t,sizeof(t));snprintf(first,sizeof(first),"%s  %s",list[0]->fa,t);
   for(int i=1;i<count;i++){char u[32];city_now_fa(list[i],u,sizeof(u));size_t w=strlen(rest);snprintf(rest+w,sizeof(rest)-w,"%s%s %s",i>1?"  ـ  ":"",list[i]->fa,u);}
   if(count==1)text(box(MARGIN+116,12,CONTENT-116,32),first,BODY,BOLD,INK,LEADING);
   else{text(box(MARGIN+116,6,CONTENT-116,22),first,BODY,BOLD,INK,LEADING);text(box(MARGIN+116,28,CONTENT-116,18),rest,CAPTION,REGULAR,MUTED,LEADING);}}
 }else{
  int parent=parent_page(v->page);
  Part *back=button(GO_BACK,box(WIDTH-MARGIN-116,12,116,32),page_titles[parent],LINK);
  back->glyph=ICON_BACKWARD;back->align=LEADING;back->size=BODY;
  icon_button(HIDE_BOARD,box(MARGIN,12,32,32),ICON_HIDE,"بستن پنجره");
  text(box(100,10,WIDTH-200,34),page_titles[v->page],HEADLINE+1,SERIF,INK,CENTER);
 }
}
/* A settings row with a label on the leading side and a control on the trailing side. */
static void switch_row(int *y,int id,const char *label,bool on,bool enabled){
 text(box(MARGIN+INSET+60,*y,CONTENT-2*INSET-60,ROW),label,BODY,false,enabled?INK:FAINT,LEADING);
 Part *s=add(SWITCH,id,box(MARGIN+INSET,*y+8,46,28));s->on=on;s->enabled=enabled;
 snprintf(s->text,sizeof(s->text),"%s",label);
 *y+=ROW;
}
static void nav_row(int *y,int id,const char *label){
 Part *p=button(id,box(MARGIN,*y,CONTENT,ROW),label,NAV_ROW);p->size=BODY;p->align=LEADING;
 *y+=ROW;
}
/* A settings row with its current value on the other side, beside the arrow. */
static void nav_value_row(int *y,int id,const char *label,const char *value){
 int top=*y;nav_row(y,id,label);
 text(box(MARGIN+INSET+22,top,150,ROW),value,BODY,BOLD,ACCENT,TRAILING);
}

/* ---------- date picker ---------- */
/* Three rolling columns (day, month, year) in the page's calendar, like
   the wheels of iOS: scroll, click the next or previous value, or use the
   arrow keys. Days follow the month's length and wrap; so do months.
   Picker 0 is the page's date; picker 1 the second date of the distance calculator. */
enum { WHEEL_ROW=30, WHEEL_ROWS=3, WHEEL_MS=170 };
static int *picker_ref(int k){return k==2?&planner.birth_day:k?&planner.conv_day2:planner.page==CONVERT?&planner.conv_day:&planner.note_day;}
static int picker_cal(void){return planner.page==CONVERT?planner.source:PERSIAN;}
static int month_length(int cal,int y,int m){int n=31;while(n>28&&!to_day(cal,(Date){y,m,n}))n--;return n;}
static void month_name(int cal,int y,int m,char *out,size_t n){
 char label[128];date_label(cal,to_day(cal,(Date){y,m,1}),0,label,sizeof(label));
 char *a=strchr(label,' '),*b=strrchr(label,' ');
 if(a&&b&&b>a){*b=0;snprintf(out,n,"%s",a+1);}else snprintf(out,n,"%s",label);
}
/* The value `steps` away from the current one in a column, as a date (0 if out of range). */
static int wheel_shift(int k,int col,int steps){
 int cal=picker_cal();Date d=from_day(cal,*picker_ref(k));if(!d.y)return 0;
 if(col==0){int len=month_length(cal,d.y,d.m);d.d=((d.d-1+steps)%len+len)%len+1;}
 else if(col==1){d.m=((d.m-1+steps)%12+12)%12+1;}
 else d.y+=steps;
 int len=month_length(cal,d.y,d.m);if(d.d>len)d.d=len;
 return to_day(cal,d);
}
/* The reminder's time picker: an hour column (0–23) and a minutes column in steps of five, both wrapping. */
static bool time_wheel(int id){return id==TIME_WHEEL||id==TIME_WHEEL+1;}
static int note_minutes(void){return planner.note_minute>0?planner.note_minute-1:9*60;}
static int time_shift(int col,int steps){
 int m=note_minutes();
 if(col==0)return ((m/60+steps)%24+24)%24*60+m%60;
 return m/60*60+((m%60/5+steps)%12+12)%12*5;
}
/* The time as the reminder field takes it, e.g. "۰۹:۳۰". */
static void note_clock(char *out,size_t n){char raw[16];int m=note_minutes();snprintf(raw,sizeof(raw),"%02d:%02d",m/60,m%60);persian_text(raw,out,n);}
/* Rolls the column with action id `id` by `steps` rows. */
static void wheel_roll(int id,int steps){
 if(!steps)return;
 if(time_wheel(id)){planner.note_minute=time_shift(id-TIME_WHEEL,steps)+1;}
 else{int k=(id-WHEEL_FIRST)/3,col=(id-WHEEL_FIRST)%3;int j=wheel_shift(k,col,steps);if(!j)return;*picker_ref(k)=j;}
 planner.wheel_id=id;planner.wheel_dir=steps>0?1:-1;planner.anim_start=planner.now_ms;
}
static void wheel_label(int col,int j,char *out,size_t n){
 int cal=picker_cal();Date d=from_day(cal,j);char raw[16];
 if(col==1){month_name(cal,d.y,d.m,out,n);return;}
 snprintf(raw,sizeof(raw),"%d",col==0?d.d:d.y);persian_text(raw,out,n);
}
static bool wheel_animating(void){return planner.now_ms-planner.anim_start<WHEEL_MS;}
static void picker(int *y,int k){
 int cw[3]={70,CONTENT-2*INSET-70-96-16,96};   /* day, month, year widths */
 Box band=box(MARGIN+INSET-4,*y+WHEEL_ROW*(WHEEL_ROWS/2),CONTENT-2*INSET+8,WHEEL_ROW);
 add(TRACK,0,band);
 int x=WIDTH-MARGIN-INSET;
 for(int col=0;col<3;col++){
  x-=cw[col];Part *p=add(WHEEL,WHEEL_FIRST+3*k+col,box(x,*y,cw[col],WHEEL_ROW*WHEEL_ROWS));
  static const char *names[]={"روز","ماه","سال"};char value[64];wheel_label(col,*picker_ref(k),value,sizeof(value));
  snprintf(p->text,sizeof(p->text),"%s: %s",names[col],value);x-=8;
 }
 *y+=WHEEL_ROW*WHEEL_ROWS;
}
static void paint_wheel(Canvas *c,Palette p,const Part *a){
 bool clock=time_wheel(a->id);
 int k=clock?0:(a->id-WHEEL_FIRST)/3,col=clock?a->id-TIME_WHEEL:(a->id-WHEEL_FIRST)%3;Box b=a->bounds;int mid=b.y+b.h/2;
 float shift=0;
 if(a->id==planner.wheel_id&&wheel_animating()){float t=(planner.now_ms-planner.anim_start)/(float)WHEEL_MS;shift=planner.wheel_dir*(1-t)*(1-t)*WHEEL_ROW;}
 for(int r=-2;r<=2;r++){
  int j=clock?time_shift(col,r):wheel_shift(k,col,r);if(!clock&&!j)continue;
  int cy=mid+r*WHEEL_ROW+(int)shift;
  float dist=fabsf((cy-mid)/(float)WHEEL_ROW);if(dist>1.4f)continue;
  char label[64];
  if(clock){char raw[8];snprintf(raw,sizeof(raw),"%02d",col?j%60:j/60);persian_text(raw,label,sizeof(label));}
  else wheel_label(col,j,label,sizeof(label));
  bool centre=dist<.5f;int color=centre?p.ink:mix_color(p.muted,p.paper,dist>1?.45f:.1f);
  type(c,box(b.x,cy-WHEEL_ROW/2,b.w,WHEEL_ROW),label,centre?BODY:FOOTNOTE,centre?BOLD:REGULAR,color,CENTER,false);
 }
}
/* A click on a column: the row clicked becomes the value. */
static void wheel_click(int i,int y){
 const Part *a=&planner.parts[i];int mid=a->bounds.y+a->bounds.h/2;
 int rows=(y-mid+(y>mid?WHEEL_ROW/2:-WHEEL_ROW/2))/WHEEL_ROW;
 /* The year itself: a grid of years, to go far quickly. */
 if(!rows&&!time_wheel(a->id)&&(a->id-WHEEL_FIRST)%3==2){int k=(a->id-WHEEL_FIRST)/3;Date d=from_day(picker_cal(),*picker_ref(k));
  if(d.y){planner.year_grid=k+1;planner.year_base=d.y-((d.y%10)+10)%10;}return;}
 wheel_roll(a->id,rows);
}
/* The years of the grid: ten, from a year ending in 0, with the decades either side. */
static void year_grid(int *y,int k){
 int cal=picker_cal();Date d=from_day(cal,*picker_ref(k));int base=planner.year_base;
 char raw[64],title[96];snprintf(raw,sizeof(raw),"%d تا %d",base,base+9);persian_text(raw,title,sizeof(title));
 int w3=(CONTENT-2*INSET-16)/3;
 Part *prev=button(YEAR_PREV,box(WIDTH-MARGIN-INSET-w3,*y,w3,30),"دههٔ قبل",PLAIN);prev->glyph=ICON_BACKWARD;
 text(box(MARGIN+INSET+w3+8,*y,w3,30),title,BODY,BOLD,INK,CENTER);
 Part *next=button(YEAR_NEXT,box(MARGIN+INSET,*y,w3,30),"دههٔ بعد",PLAIN);next->glyph=ICON_FORWARD;
 *y+=38;
 int cw=(CONTENT-2*INSET-4*8)/5;
 for(int n=0;n<10;n++){int year=base+n,col=n%5,row=n/5;
  Date t=d;t.y=year;int len=month_length(cal,t.y,t.m);if(t.d>len)t.d=len;bool ok=to_day(cal,t)!=0;
  char label[32];snprintf(raw,sizeof(raw),"%d",year);persian_text(raw,label,sizeof(label));
  Part *b=button(ok?YEAR_FIRST+n:NO_ACTION,box(WIDTH-MARGIN-INSET-(col+1)*cw-col*8,*y+row*40,cw,34),label,year==d.y?PROMINENT:PLAIN);
  if(!ok)b->style=LINK;}
 *y+=80;
 Part *done=edge_link(YEAR_CLOSE,*y+2,"بازگشت به چرخ‌ها");(void)done;*y+=34;
}
/* A picker's date in words, with its weekday and distance from today. */
static void picker_caption(int k,char *out,size_t n){
 int j=*picker_ref(k),cal=picker_cal();char date[128],weekday[64]="",rel[64],buf[RP_TEXT];
 summary(j,0,buf);sscanf(buf,"%63[^\n]",weekday);date_label(cal,j,0,date,sizeof(date));
 int delta=j-today();
 if(delta==0)snprintf(rel,sizeof(rel),"امروز");else if(delta==1)snprintf(rel,sizeof(rel),"فردا");else if(delta==-1)snprintf(rel,sizeof(rel),"دیروز");
 else{char raw[64];snprintf(raw,sizeof(raw),"%d روز %s",abs(delta),delta>0?"دیگر":"پیش");persian_text(raw,rel,sizeof(rel));}
 snprintf(out,n,"%s، %s، %s",weekday,date,rel);
}
/* A picker in its own card, with the caption under it. */
static void picker_card(int *y,int k){
 int top=*y;card(box(MARGIN,*y,CONTENT,0));int ci=planner.count-1;*y+=8;
 if(planner.year_grid==k+1){*y+=4;year_grid(y,k);}else picker(y,k);
 char line[256];picker_caption(k,line,sizeof(line));
 text(box(MARGIN+INSET,*y+4,CONTENT-2*INSET,24),line,FOOTNOTE,BOLD,ACCENT,CENTER);*y+=36;
 planner.parts[ci].bounds.h=*y-top;
}
/* Whole years, months and days from a to b in a calendar, as people count ages. */
static void ymd_between(int cal,int a,int b,int *years,int *months,int *days){
 if(a>b){int t=a;a=b;b=t;}
 Date x=from_day(cal,a),z=from_day(cal,b);
 *years=z.y-x.y;*months=z.m-x.m;*days=z.d-x.d;
 if(*days<0){(*months)--;int pm=z.m-1,py=z.y;if(pm<1){pm=12;py--;}*days+=month_length(cal,py,pm);}
 if(*months<0){(*years)--;*months+=12;}
}

/* ---------- pages ---------- */
static void relative_day(int delta,char *out,size_t n){
 char buf[64];
 if(delta==0)snprintf(buf,sizeof(buf),"امروز");
 else if(delta==1)snprintf(buf,sizeof(buf),"فردا");
 else if(delta==-1)snprintf(buf,sizeof(buf),"دیروز");
 else snprintf(buf,sizeof(buf),"%d روز %s",abs(delta),delta>0?"دیگر":"پیش");
 persian_text(buf,out,n);
}
static void day_snapshot_core(unsigned mask,char out[RP_TEXT]);

/* ---------- prayer times ---------- */
/* Your city (the first clock), and the city of the prayer times, which is yours unless another is chosen. */
static const City *home_city(void){int i=planner.city;return &cities[i>=0&&i<CITY_COUNT?i:0];}
static const City *current_city(void){int i=planner.prayer_city-1;return i>=0&&i<CITY_COUNT?&cities[i]:home_city();}
/* A prayer time on the chosen city's own clock. */
static void city_clock_fa(time_t t,char *out,size_t n){
 const City *c=current_city();time_t local=t+city_offset(c,t)*60;struct tm l=*gmtime(&local);
 char raw[16];snprintf(raw,sizeof(raw),"%02d:%02d",l.tm_hour,l.tm_min);persian_text(raw,out,n);
}
/* ---------- clocks ---------- */
/* The time now in a city, "۱۴:۳۵". */
static void city_now_fa(const City *c,char *out,size_t n){
 time_t t=time(NULL),local=t+city_offset(c,t)*60;struct tm l=*gmtime(&local);
 char raw[16];snprintf(raw,sizeof(raw),"%02d:%02d",l.tm_hour,l.tm_min);persian_text(raw,out,n);
}
/* The clocks shown: the chosen city's, then up to two more. */
static int clock_cities(const City *list[3]){
 int n=0;list[n++]=home_city();
 if(planner.clock2>0&&planner.clock2<=CITY_COUNT)list[n++]=&cities[planner.clock2-1];
 if(planner.clock3>0&&planner.clock3<=CITY_COUNT)list[n++]=&cities[planner.clock3-1];
 return n;
}
/* "تهران ۱۴:۳۵ ـ لندن ۱۱:۰۵ ـ نیویورک ۰۶:۰۵", or empty when the clocks are hidden. */
static void clocks_line(char *out,size_t n){
 out[0]=0;if(planner.no_clocks)return;
 const City *list[3];int count=clock_cities(list);size_t w=0;
 for(int i=0;i<count;i++){char t[32];city_now_fa(list[i],t,sizeof(t));int len=snprintf(out+w,n-w,"%s%s %s",i?"  ـ  ":"",list[i]->fa,t);if(len<0||w+(size_t)len>=n)break;w+=(size_t)len;}
}
/* Whether this device's clock currently differs from the chosen city's. */
static bool city_clock_differs(void){
 time_t now=time(NULL);struct tm g=*gmtime(&now);g.tm_isdst=-1;long device=(long)(now-mktime(&g))/60+(localtime(&now)->tm_isdst>0?60:0);
 return device!=city_offset(current_city(),now);
}
static void day_prayers(int j,time_t out[PRAYER_TIMES]){
 Date g=from_day(GREGORIAN,j);const City *c=current_city();
 prayer_times(g.y,g.m,g.d,c->lat,c->lon,planner.method,planner.asr?2:1,out);
}
/* The six times shown for a day, Shia or Sunni. */
static void prayer_rows(const int **ids,const char *const **names){
 static const int shia[]={FAJR,SUNRISE,DHUHR,SUNSET,MAGHRIB,MIDNIGHT},sunni[]={FAJR,SUNRISE,DHUHR,ASR,MAGHRIB,ISHA};
 static const char *shia_names[]={"اذان صبح","طلوع خورشید","اذان ظهر","غروب خورشید","اذان مغرب","نیمه‌شب شرعی"};
 static const char *sunni_names[]={"فجر","طلوع خورشید","ظهر","عصر","مغرب","عشا"};
 bool s=prayer_methods[planner.method%METHOD_COUNT].shia;*ids=s?shia:sunni;*names=s?shia_names:sunni_names;
}
/* A "# اوقات شرعی" group: a grid of all six times, or only the next one. */
static void prayer_block(int j,int mode,char *out,size_t n){   /* mode: 0 grid, 1 next time, 2 one line */
 bool next_only=mode==1;
 out[0]=0;if(planner.prayer_off)return;
 const int *ids;const char *const *names;prayer_rows(&ids,&names);
 time_t t[PRAYER_TIMES];day_prayers(j,t);
 size_t w=(size_t)snprintf(out,n,"# اوقات شرعی ـ %s%s\n",current_city()->fa,city_clock_differs()?"، به وقت محلی":"");
 if(mode==2){   /* the three main times on one line, for small screens */
  int pick[3]={0,2,4};char line[400]="";
  for(int k=0;k<3;k++){char a[32];city_clock_fa(t[ids[pick[k]]],a,sizeof(a));size_t l=strlen(line);
   const char *name=names[pick[k]];if(!strncmp(name,"اذان ",strlen("اذان ")))name+=strlen("اذان ");
   snprintf(line+l,sizeof(line)-l,"%s%s %s",k?" ـ ":"",name,a);}
  snprintf(out+w,n-w,"• %s\n",line);return;
 }
 if(!next_only){
  /* "\x02label\tvalue\tlabel\tvalue" is drawn as two columns. */
  for(int r=0;r<3&&w<n;r++){char a[32],b[32];city_clock_fa(t[ids[2*r]],a,sizeof(a));city_clock_fa(t[ids[2*r+1]],b,sizeof(b));
   w+=(size_t)snprintf(out+w,n-w,"• \x02%s\t%s\t%s\t%s\n",names[2*r],a,names[2*r+1],b);}
  return;
 }
 time_t now=time(NULL);
 for(int k=0;k<6;k++){if(ids[k]==SUNRISE||ids[k]==SUNSET||ids[k]==MIDNIGHT)continue;
  if(t[ids[k]]>now){char a[32],raw[160],fa[260];city_clock_fa(t[ids[k]],a,sizeof(a));
   snprintf(raw,sizeof(raw),"%s ـ ساعت %s ـ %ld دقیقهٔ دیگر",names[k],a,(long)((t[ids[k]]-now+59)/60));persian_text(raw,fa,sizeof(fa));
   snprintf(out+w,n-w,"• %s\n",fa);return;}}
 time_t tomorrow[PRAYER_TIMES];day_prayers(j+1,tomorrow);char a[32];city_clock_fa(tomorrow[FAJR],a,sizeof(a));
 snprintf(out+w,n-w,"• %s فردا ـ ساعت %s\n",names[0],a);
}
/* Insert a block before the sky section (or at the end). */
static void insert_before_sky(char *text,const char *block){
 if(!*block)return;
 char *sky=strstr(text,"\n# آسمان");char tail[RP_TEXT]="";if(sky){snprintf(tail,sizeof(tail),"%s",sky);*sky=0;}
 size_t n=strlen(text);
 snprintf(text+n,RP_TEXT-n,"\n%.*s%s",(int)(strlen(block)-1),block,tail);
}
static int day_has_reminder(int j){
 for(int i=0;i<MAX_REMINDERS;i++)if(reminder_matches(&reminders[i],j))return 1;return 0;
}
/* A dot on the tray or menu bar icon for today: red on an official holiday (not a Friday), blue for a reminder; 0 none. */
static int icon_mark(unsigned mask){int j=today();if((mask&128)&&day_holiday(j)==1&&(j+2)%7!=6)return 0xe5484d;if(day_has_reminder(j))return 0x3b82f6;return 0;}
static bool weather_for(int j,char *temp,size_t tn,char *line,size_t ln,int *code,int *day);
static void paint_hours(Canvas *c,Box b,Palette p);
static const char *history_of(int j);
static void paint_qibla(Canvas *c,Box b,Palette p);
static void paint_forecast(Canvas *c,Box b,Palette p,int from);
/* Moves the parts from `from` on sideways: a column laid out at the left edge, put in its place. */
static void shift_parts(int from,int dx){for(int i=from;i<planner.count;i++)planner.parts[i].bounds.x+=dx;}
enum { FORM_COLUMN=400 };
static int planner_form_end;   /* where a page's form column ends, when the list beside it is shorter */   /* the full window's form column (reminders, notes) */
enum { DAY_PANEL=380 };   /* wide enough for event titles, which are pre-wrapped at EVENT_WIDTH */   /* the full window's day column, left of the month */
static int month_page(unsigned mask,int y){
 Planner *v=&planner;
 /* In the full window: the month on the right, the day beside it on the left. */
 int full_width=ui_width,first_part=v->count,page_top=y;
 if(v->wide)ui_width=full_width-DAY_PANEL;
 Date d=from_day(PERSIAN,v->day);
 int first=v->day-d.d+1,days=0;while(days<31&&from_day(PERSIAN,first+days).m==d.m)days++;
 int offset=(first+2)%7,now=today();
 char title[96];
 date_label(PERSIAN,first,0,title,sizeof(title));{char *sp=strchr(title,' ');if(sp)memmove(title,sp+1,strlen(sp));}
 /* A new release: a banner with «نصب» and «بعداً», until put off. */
 if(v->update_tag[0]&&strcmp(v->update_tag,v->update_later)){
  int top=y-6;card(box(MARGIN,top,CONTENT,52));char fa[64],line[160];update_version(fa,sizeof(fa));
  snprintf(line,sizeof(line),v->update_state==4?"در حال دریافت روزپاد %s…":"روزپاد %s منتشر شد",fa);
  text(box(MARGIN+INSET+150,top,CONTENT-2*INSET-150,52),line,BODY,BOLD,INK,LEADING);
  button(INSTALL_UPDATE,box(MARGIN+INSET+64,top+11,78,30),"نصب",PROMINENT);
  button(LATER_UPDATE,box(MARGIN+INSET-6,top+11,66,30),"بعداً",PLAIN);
  y+=60;
 }
 if(v->week_view){   /* the week's dates as the title: «۸ تا ۱۴ آذر ۱۴۰۵» */
  int s=v->day-(v->day+2)%7;Date a=from_day(PERSIAN,s),b=from_day(PERSIAN,s+6);char last[96],raw[200];date_label(PERSIAN,s+6,0,last,sizeof(last));
  if(a.m==b.m)snprintf(raw,sizeof(raw),"%d تا %s",a.d,last);else{char f[96];date_label(PERSIAN,s,0,f,sizeof(f));char *yr=strrchr(f,' ');if(yr&&a.y==b.y)*yr=0;snprintf(raw,sizeof(raw),"%s تا %s",f,last);}
  persian_text(raw,title,sizeof(title));}
 if(v->wide){   /* as calendar apps have it: the title on the reading side; the view and the arrows across from it, small */
  text(box(MARGIN+300,y-4,CONTENT-300,36),title,v->week_view?TITLE:LARGE,SERIF,INK,LEADING);
  icon_button(NEXT_MONTH,box(MARGIN,y,32,32),ICON_FORWARD,v->week_view?"هفتهٔ بعد":"ماه بعد");
  button(TODAY_BTN,box(MARGIN+36,y,64,32),"امروز",PLAIN);
  icon_button(PREV_MONTH,box(MARGIN+104,y,32,32),ICON_BACKWARD,v->week_view?"هفتهٔ قبل":"ماه قبل");
  {static const char *views[]={"ماه","هفته"};segmented(box(MARGIN+152,y+3,112,26),VIEW_FIRST,2,views,v->week_view);}
  y+=52;
 }else{
 text(box(150,y-4,WIDTH-150-MARGIN,36),title,v->week_view?TITLE:LARGE,SERIF,INK,LEADING);
 {static const char *views[]={"ماه","هفته"};segmented(box(WIDTH/2-56,y+42+46,112,26),VIEW_FIRST,2,views,v->week_view);}
 /* Clocks on the other side of the title: the chosen city's large, the others smaller. */
 if(0){const City *list[3];   /* the full window has its clocks in the sidebar */int count=clock_cities(list);   /* the small window has them in its top row */
  char t[32],first[160],rest[240]="";city_now_fa(list[0],t,sizeof(t));snprintf(first,sizeof(first),"%s  %s",list[0]->fa,t);
  for(int i=1;i<count;i++){char u[32];city_now_fa(list[i],u,sizeof(u));size_t w=strlen(rest);snprintf(rest+w,sizeof(rest)-w,"%s%s %s",i>1?"  ـ  ":"",list[i]->fa,u);}
  if(count==1)text(box(MARGIN,y,150,26),first,HEADLINE,BOLD,INK,TRAILING);
  else{text(box(MARGIN,y-4,170,22),first,BODY,BOLD,INK,TRAILING);text(box(MARGIN,y+18,170,18),rest,CAPTION,REGULAR,MUTED,TRAILING);}}
 y+=42;
 /* Named month navigation, right to left: previous, today, next. */
 {int w3=(CONTENT-16)/3;
  Part *prev=button(PREV_MONTH,box(WIDTH-MARGIN-w3,y,w3,32),v->week_view?"هفتهٔ قبل":"ماه قبل",PLAIN);prev->glyph=ICON_BACKWARD;
  button(TODAY_BTN,box(MARGIN+w3+8,y,w3,32),"امروز",PROMINENT);   /* coloured like the circle of today */
  Part *next=button(NEXT_MONTH,box(MARGIN,y,w3,32),v->week_view?"هفتهٔ بعد":"ماه بعد",PLAIN);next->glyph=ICON_FORWARD;}
 y+=46;
 y+=34;   /* «ماه» / «هفته», centred under the buttons */
 }
 int month_rows=(offset+days+6)/7;
 int grid_room=(v->max_height>0&&v->max_height<full_h?v->max_height:full_h)-y-24-40;   /* the full window's grid fills its height */
 const int CELL=v->wide?(v->week_view?(grid_room/6>74?grid_room/6:74):(grid_room/month_rows>74?grid_room/month_rows:74)):v->cal==PERSIAN?40:48;
 int spare=0;   /* the rows a short month leaves empty: kept at the bottom of the page, so the day card sits 16 under the grid and the page keeps its height */
 if(v->week_view){   /* a row a day, in the room of the month's grid, so nothing else moves */
  int s=v->day-(v->day+2)%7,area=24+6*CELL,rh=area/7;
  static const char *names[]={"شنبه","یکشنبه","دوشنبه","سه‌شنبه","چهارشنبه","پنجشنبه","جمعه"};
  for(int k=0;k<7;k++){int j=s+k,ry=y+k*rh;bool hol=(mask&128)&&(day_holiday(j)||k==6);
   if(j==v->day)add(TRACK,0,box(MARGIN,ry+1,CONTENT,rh-2));
   Part *hit=button(WEEK_DAY_FIRST+k,box(MARGIN,ry,CONTENT,rh),names[k],NAV_ROW);hit->style=99;
   char num[32],raw[96],head[128];day_number(j,num);snprintf(raw,sizeof(raw),"%s ـ %s",num,names[k]);persian_text(raw,head,sizeof(head));
   text(box(WIDTH-MARGIN-INSET-110,ry,110,rh),head,FOOTNOTE,BOLD,j==now?ACCENT:hol?RED:INK,LEADING);
   /* the day's first event (or meeting), and how many more */
   char buf[RP_TEXT],first[240]="";int more=0;summary(j,mask&~(unsigned)FUN_ALL,buf);
   for(char *line=strtok(buf,"\n");line;line=strtok(NULL,"\n"))if(!strncmp(line,"• ",strlen("• "))){if(!*first)snprintf(first,sizeof(first),"%s",line+strlen("• "));else more++;}
   if(more){char m[64],mr[32];snprintf(mr,sizeof(mr),"%d+",more);persian_text(mr,m,sizeof(m));text(box(MARGIN+INSET,ry,34,rh),m,CAPTION,BOLD,MUTED,TRAILING);}   /* "+۴" in a right-to-left line */
   if(*first)text(box(MARGIN+INSET+(more?36:0),ry,CONTENT-2*INSET-120-(more?36:0),rh),first,FOOTNOTE,REGULAR,day_has_reminder(j)?ACCENT:MUTED,LEADING);
   if(k<6)rule(ry+rh);}
  y+=area+16;
 }else{
 static const char *wd[]={"ش","ی","د","س","چ","پ","ج"};
 static const char *wd_long[]={"شنبه","یکشنبه","دوشنبه","سه‌شنبه","چهارشنبه","پنجشنبه","جمعه"};
 for(int i=0;i<7;i++){int x=MARGIN+(6-i)*CONTENT/7;
  if(v->wide)text(box(x+10,y,CONTENT/7-20,18),wd_long[i],CAPTION,false,i==6?RED:MUTED,LEADING);   /* full names, over the numbers */
  else text(box(x,y,CONTENT/7,18),wd[i],CAPTION,false,i==6?RED:MUTED,CENTER);}
 y+=24;
 int rows=month_rows;
 if(v->wide){   /* hairlines between the weeks and the days; Fridays shaded */
  Part *fri=add(RULE,0,box(MARGIN,y,CONTENT/7,rows*CELL));fri->style=1;
  for(int r=0;r<=rows;r++)add(RULE,0,box(MARGIN,y+r*CELL,CONTENT,1));
  for(int i=1;i<7;i++)add(RULE,0,box(MARGIN+i*CONTENT/7,y,1,rows*CELL));}
 for(int n=0;n<days;n++){
  int j=first+n,pos=offset+n,col=pos%7,row=pos/7;
  int x=MARGIN+(6-col)*CONTENT/7;
  char num[32];day_number(j,num);
  Part *p=add(DAY,DAY_FIRST+n+1,box(x,y+row*CELL,CONTENT/7,CELL));
  snprintf(p->text,sizeof(p->text),"%s",num);
  /* The chosen calendar's day number goes after the terminator, drawn small. */
  if(v->cal!=PERSIAN){char raw[8];size_t at=strlen(p->text)+1;snprintf(raw,sizeof(raw),"%d",from_day(v->cal,j).d);persian_text(raw,p->text+at,sizeof(p->text)-at);p->glyph=1;}
  if(j==now)p->flags|=DAY_TODAY;
  if(j==v->day)p->flags|=DAY_SELECTED;
  if((mask&128)&&day_holiday(j))p->flags|=DAY_HOLIDAY;
  if(day_has_reminder(j))p->flags|=DAY_REMINDER;
  if(v->wide){   /* up to two of the day's events, and how many more */
   char buf[RP_TEXT];summary(j,mask&~(unsigned)FUN_ALL,buf);{char *sky=strstr(buf,"\n# آسمان");if(sky)*sky=0;}
   int shown=0,more=0,cy=y+row*CELL+38,cw=CONTENT/7,slots=(CELL-42)/18,total=0;
   {char copy[RP_TEXT];memcpy(copy,buf,sizeof(copy));for(char *l=strtok(copy,"\n");l;l=strtok(NULL,"\n"))if(!strncmp(l,"• ",strlen("• ")))total++;}
   int fit=total>slots?slots-1:slots;   /* when they don't all fit, the last line says how many more */
   for(char *line=strtok(buf,"\n");line;line=strtok(NULL,"\n")){if(strncmp(line,"• ",strlen("• ")))continue;
    const char *t=line+strlen("• ");if(shown>=fit){more++;continue;}
    int role=0;for(int i=0;i<MAX_REMINDERS;i++)if(reminders[i].title[0]&&!strcmp(reminders[i].title,t)&&reminder_matches(&reminders[i],j))role=2;
    if(!role&&(mask&128)&&day_holiday(j)==1&&(j+2)%7!=6&&!shown)role=1;   /* the first event of a holiday is why */
    Part *ch=add(CHIP,0,box(x+5,cy+shown*18,cw-10,16));snprintf(ch->text,sizeof(ch->text),"%s",t);ch->role=role;shown++;}
   if(more){char raw[16],fa[32];snprintf(raw,sizeof(raw),"%d",more);persian_text(raw,fa,sizeof(fa));{char m[64];snprintf(m,sizeof(m),"%s مورد دیگر",fa);text(box(x+8,cy+shown*18,cw-16,16),m,CAPTION-1,REGULAR,MUTED,LEADING);}}
  }
 }
 spare=v->wide?0:(6-rows)*CELL;y+=rows*CELL+16;   /* the page is always six weeks tall (spare goes at the end), so the buttons above stay in place from month to month */
 }

 /* Selected day */
 int grid_end=y;
 if(v->wide){shift_parts(first_part,DAY_PANEL);ui_width=DAY_PANEL;y=page_top;}
 unsigned all=mask;mask&=~(unsigned)FUN_ALL;   /* the day's releases are one line here; the lists are in «پیش رو» */
 if(v->day==now)day_snapshot_core(mask,v->details);else summary(v->day,mask,v->details);
 {char block[1200];prayer_block(v->day,0,block,sizeof(block));insert_before_sky(v->details,block);}
 {const char *past=history_of(v->day);   /* this day in history */
  if(past&&*past){char block[1600];size_t w=(size_t)snprintf(block,sizeof(block),"# امروز در تاریخ\n");
   char copy[1400];snprintf(copy,sizeof(copy),"%s",past);for(char *l=strtok(copy,"\n");l;l=strtok(NULL,"\n")){int len=snprintf(block+w,sizeof(block)-w,"• %s\n",l);if(len<0||w+(size_t)len>=sizeof(block))break;w+=(size_t)len;}
   insert_before_sky(v->details,block);}}
 {char block[1200];size_t w=0;block[0]=0;   /* the notes put on this day */
  for(int i=0;i<MAX_MEMOS;i++)if(memos[i].text[0]&&memo_day[i]==v->day){char plain[MEMO_TEXT],shown[200];plain_note(memos[i].text,plain,sizeof(plain));memo_excerpt(plain,shown,sizeof(shown),140);
   int len=snprintf(block+w,sizeof(block)-w,"%s• %s\n",w?"":"# یادداشت‌ها\n",shown);if(len>0&&w+(size_t)len<sizeof(block))w+=(size_t)len;}
  if(w)insert_before_sky(v->details,block);}
 char heading[200],date[128],weekday[64]="";
 sscanf(v->details,"%63[^\n]",weekday);
 date_label(v->cal,v->day,0,date,sizeof(date));snprintf(heading,sizeof(heading),"%s، %s",weekday,date);
 int top=y;card(box(MARGIN,y,CONTENT,0));int card_index=v->count-1;y+=INSET;
 char rel[64];relative_day(v->day-now,rel,sizeof(rel));
 int head_top=y,aside=v->wide?0:140;   /* the small window keeps the weather beside the title; the full window's narrower column puts it under */
 text(box(MARGIN+INSET+aside,y-2,CONTENT-2*INSET-aside,30),heading,HEADLINE+1,SERIF,INK,LEADING);
 /* «امروز» (or how far the day is) just after the title */
 {int tw=text_width(measure,heading,HEADLINE+1,SERIF);if(tw>CONTENT-2*INSET-aside-60)tw=CONTENT-2*INSET-aside-60;int right=WIDTH-MARGIN-INSET-tw-8;
  if(v->day==now){Part *b=text(box(right-52,y+2,52,22),rel,CAPTION,BOLD,ACCENT,CENTER);b->kind=GLYPH;b->style=TINTED;}
  else text(box(right-90,y,90,26),rel,CAPTION,REGULAR,MUTED,LEADING);}
 y+=30;
 char others[300]="";
 {char buf[RP_TEXT];snprintf(buf,sizeof(buf),"%s",v->details);int k=0;
  for(char *line=strtok(buf,"\n");line;line=strtok(NULL,"\n")){
   const char *val=date_value(line);if(!val||!strncmp(line,calnames[v->cal],strlen(calnames[v->cal])))continue;
   size_t n=strlen(others);snprintf(others+n,sizeof(others)-n,"%s%s",k++?" ـ ":"",val);
  }}
 int weather_row=0;
 {char temp[32],line[160];int code,day;bool has=weather_for(v->day,temp,sizeof(temp),line,sizeof(line),&code,&day);
  if(*others)text(box(MARGIN+INSET+aside,y,CONTENT-2*INSET-aside,20),others,FOOTNOTE,REGULAR,MUTED,LEADING);
  if(*others||has)y+=24;
  if(has){Part *w=v->wide?add(WEATHER,0,box(WIDTH-MARGIN-INSET-170,y+2,170,46))   /* its own row, on the reading side */
    :add(WEATHER,0,box(MARGIN+INSET-2,head_top-2+(52-46)/2,136,46));   /* at the left, centred on the title and dates (52 points) */
   snprintf(w->text,sizeof(w->text),"%s\n%s",temp,line);w->glyph=code;w->on=day;if(v->wide)y+=52;}}
 if(v->day==now&&!v->no_weather&&weather.ok&&weather.city==v->city&&weather.hours>=6){   /* today: the next hours and the air, from the details' room */
  y+=4;rule(y);y+=6;add(HOURS,0,box(MARGIN+INSET,y,CONTENT-2*INSET,58));y+=62;weather_row=72;}
 /* The details have a fixed room, so the card (and the window) keep one height from day to day;
    a longer day shows «بیشتر» to open the rest. */
 enum { DETAILS_ROOM=250 };
 bool open=v->details_day==v->day||v->wide;   /* the full window has the room: all of it */
 int full=details_block(measure,MARGIN+INSET,y,CONTENT-2*INSET,v->details,season_palette(0,false),false,100000);
 bool longer=full>DETAILS_ROOM-20-weather_row;
 int room=(open?full:longer?DETAILS_ROOM-20-34:DETAILS_ROOM-20)-(open?0:weather_row);   /* what the details may fill, under their rule */
 int start=y,hidden=0;
 if(full>0){y+=8;rule(y);y+=12;details_quiet=true;int h=details_block(measure,MARGIN+INSET,y,CONTENT-2*INSET,v->details,season_palette(0,false),false,room+30);details_quiet=false;
  hidden=details_hidden;Part *d=add(DETAILS,0,box(MARGIN+INSET,y,CONTENT-2*INSET,room+30));d->flags=1;y+=h;}
 else if(mask&8){y+=8;rule(y);y+=10;text(box(MARGIN+INSET,y,CONTENT-2*INSET,22),"رویدادی برای این روز ثبت نشده است.",FOOTNOTE,REGULAR,MUTED,LEADING);y+=24;}
 if(!open)y=start+20+room;   /* exactly the same room every day (less the weather's line) */
 if(longer&&!v->wide){char label[96],raw[96];snprintf(raw,sizeof(raw),"%d مورد دیگر",hidden);persian_text(raw,label,sizeof(label));
  edge_link(DETAILS_MORE,y+4,open?"نمایش کمتر":hidden?label:"نمایش همه");y+=34;}
 {char counts[200];entertainment_counts(v->day,all,counts,sizeof(counts));
  y+=6;rule(y);y+=4;
  if(*counts){char label[260];snprintf(label,sizeof(label),"دنیای سرگرمی: %s",counts);
   Part *b=button(OPEN_UPCOMING_DAY,box(MARGIN+INSET-6,y,CONTENT-2*INSET+12,34),label,LINK);b->glyph=ICON_FORWARD;b->align=LEADING;}
  else text(box(MARGIN+INSET,y,CONTENT-2*INSET,34),"دنیای سرگرمی: چیزی برای این روز نیست",FOOTNOTE,REGULAR,FAINT,LEADING);   /* the row is always there, so the card keeps its height */
  y+=34;}
 y+=INSET-4;
 v->parts[card_index].bounds.h=y-top;
 y+=12;
 if(!v->wide){   /* the small window: what to do next, in the full window */
  int w3=(CONTENT-16)/3;
  button(TAB_NOTES,box(WIDTH-MARGIN-w3,y,w3,34),"یادآور تازه",PLAIN);
  button(TAB_MEMOS,box(MARGIN+w3+8,y,w3,34),"یادداشت تازه",PLAIN);
  button(TAB_SEARCH,box(MARGIN,y,w3,34),"جست‌وجو",PLAIN);
  return y+34+spare;}
 static const char *cals[]={"شمسی","میلادی","قمری"};
 segmented(box(WIDTH-MARGIN-150,y,150,32),COPY_CAL_FIRST,3,cals,v->cal);
 button(COPY_TEXT,box(MARGIN+86,y,82,32),"کپی متنی",PLAIN);
 button(COPY_NUMBER,box(MARGIN,y,82,32),"کپی عددی",PLAIN);
 if(v->wide){ui_width=full_width;return y+32>grid_end?y+32:grid_end;}
 return y+32+spare;
}

/* Years since a yearly reminder's first date (a birthday, an anniversary), on day j; 0 if none. */
static int years_since(const Reminder *r,int j){
 if(r->repeat!=2)return 0;int a=from_day(PERSIAN,r->day).y,b=from_day(PERSIAN,j).y;return b>a?b-a:0;
}
/* Countdowns: Nowruz, Yalda, the next official holiday and the reminders marked for it (the clock on a saved reminder), nearest first. */
typedef struct {int j;char name[260];} Countdown;
static int countdowns(unsigned mask,Countdown *out,int max){
 int now=today(),n=0;Date d=from_day(PERSIAN,now);
 #define PUT(day,...) do{if(n<max&&(day)>=now){out[n].j=(day);snprintf(out[n].name,sizeof(out[n].name),__VA_ARGS__);n++;}}while(0)
 {int j=to_day(PERSIAN,(Date){d.y,1,1});if(j<now)j=to_day(PERSIAN,(Date){d.y+1,1,1});char raw[64],fa[96];snprintf(raw,sizeof(raw),"نوروز %d",from_day(PERSIAN,j).y);persian_text(raw,fa,sizeof(fa));PUT(j,"%s",fa);}
 {int j=to_day(PERSIAN,(Date){d.y,9,30});if(j<now)j=to_day(PERSIAN,(Date){d.y+1,9,30});PUT(j,"شب یلدا");}
 for(int j=now+1;j<now+200;j++)if(day_holiday(j)==1&&(j+2)%7!=6){char buf[RP_TEXT],first[220]="";summary(j,mask&~(unsigned)FUN_ALL,buf);
   for(char *line=strtok(buf,"\n");line;line=strtok(NULL,"\n"))if(!strncmp(line,"• ",strlen("• "))){snprintf(first,sizeof(first),"%s",line+strlen("• "));break;}
   PUT(j,"تعطیلی بعدی%s%s",*first?": ":"",first);break;}
 int taken=0;
 for(int pass=0;pass<max;pass++){int best=-1,bj=0;
  for(int i=0;i<MAX_REMINDERS;i++){const Reminder *r=&reminders[i];if(!r->title[0]||!(r->lead&REMINDER_COUNTDOWN))continue;
   bool used=false;for(int k=0;k<n;k++)if(strstr(out[k].name,r->title))used=true;if(used)continue;
   for(int j=now;j<now+370;j++)if(reminder_matches(r,j)){if(best<0||j<bj){best=i;bj=j;}break;}}
  if(best<0)break;int y=years_since(&reminders[best],bj);
  if(y){char raw[300],fa[300];snprintf(raw,sizeof(raw),"%s ـ %d سال",reminders[best].title,y);persian_text(raw,fa,sizeof(fa));PUT(bj,"%s",fa);}
  else PUT(bj,"%s",reminders[best].title);taken++;}
 (void)taken;
 #undef PUT
 for(int a=0;a<n;a++)for(int b=a+1;b<n;b++)if(out[b].j<out[a].j){Countdown t=out[a];out[a]=out[b];out[b]=t;}
 return n;
}
/* «پیش رو»: a week of releases and world events, by day, with a filter by kind. */
/* The items shown, so their bells can set a reminder for them. */
static struct {int j;char title[236];} up_rows[300];static int up_rows_n;
static int reminder_for(int j,const char *title){for(int i=0;i<MAX_REMINDERS;i++)if(reminders[i].title[0]&&reminders[i].day==j&&!strcmp(reminders[i].title,title))return i;return -1;}
/* Titles of releases and events on «پیش رو» and in search results. */
enum { FUN_TITLE=FOOTNOTE };
/* The week's weather and the countdowns: above the list, or beside it in the full window. */
static int upcoming_side(unsigned mask,int y,int from,int to){
 Planner *v=&planner;int now=today();(void)v;
 {bool any=false;for(int j=from;j<=to;j++){char t[32],l[160];int c,d;if(weather_for(j,t,sizeof(t),l,sizeof(l),&c,&d))any=true;}
  if(any){card(box(MARGIN,y,CONTENT,96));add(FORECAST,0,box(MARGIN+8,y+6,CONTENT-16,84));y+=108;}}   /* the week's weather */
 {static Countdown cd[8];int n=countdowns(mask,cd,8);if(n>5)n=5;   /* how long until… */
  if(n){section(&y,"شمارش معکوس");card(box(MARGIN,y,CONTENT,n*34+8));y+=4;
   for(int k=0;k<n;k++){char left[64];int dd=cd[k].j-now;
    if(!dd)snprintf(left,sizeof(left),"امروز");else if(dd==1)snprintf(left,sizeof(left),"فردا");else{char raw[48];snprintf(raw,sizeof(raw),"%d روز دیگر",dd);persian_text(raw,left,sizeof(left));}
    if(k)rule(y);
    Part *t=text(box(MARGIN+INSET+92,y,CONTENT-2*INSET-92,34),cd[k].name,FOOTNOTE,REGULAR,INK,LEADING);if(text_width(measure,cd[k].name,FOOTNOTE,REGULAR)>t->bounds.w)t->flags|=MARQUEE;
    text(box(MARGIN+INSET,y,88,34),left,FOOTNOTE,BOLD,dd<=1?ACCENT:MUTED,TRAILING);y+=34;}
   y+=16;}}
 return y;
}
static int upcoming_body(unsigned mask,int y){
 Planner *v=&planner;int now=today();if(!v->up_start)v->up_start=now;
 int from=v->up_start,to=from+6;
 /* Title: "۴ تا ۱۰ دی ۱۴۰۵" (or across two months). */
 {Date a=from_day(PERSIAN,from),b=from_day(PERSIAN,to);char first[96],last[96],raw[200],title[260];
  date_label(PERSIAN,to,0,last,sizeof(last));
  if(a.m==b.m)snprintf(raw,sizeof(raw),"%d تا %s",a.d,last);
  else{date_label(PERSIAN,from,0,first,sizeof(first));char *yr=strrchr(first,' ');if(yr&&a.y==b.y)*yr=0;snprintf(raw,sizeof(raw),"%s تا %s",first,last);}
  persian_text(raw,title,sizeof(title));
  text(box(v->wide?MARGIN+150:MARGIN,y-4,v->wide?CONTENT-150:CONTENT,36),title,a.m==b.m?LARGE:TITLE,SERIF,INK,LEADING);}
 if(v->wide){   /* small arrows across from the title, as on the calendar */
  icon_button(UP_NEXT,box(MARGIN,y,32,32),ICON_FORWARD,"هفتهٔ بعد");
  button(UP_TODAY,box(MARGIN+36,y,64,32),"امروز",PLAIN);
  icon_button(UP_PREV,box(MARGIN+104,y,32,32),ICON_BACKWARD,"هفتهٔ قبل");
  y+=52;
 }else{
 y+=42;
 {int w3=(CONTENT-16)/3;
  Part *prev=button(UP_PREV,box(WIDTH-MARGIN-w3,y,w3,32),"هفتهٔ قبل",PLAIN);prev->glyph=ICON_BACKWARD;
  button(UP_TODAY,box(MARGIN+w3+8,y,w3,32),"امروز",from==now?PROMINENT:PLAIN);
  Part *next=button(UP_NEXT,box(MARGIN,y,w3,32),"هفتهٔ بعد",PLAIN);next->glyph=ICON_FORWARD;}
 y+=44;
 }
 static const char *kinds[]={"همه","رویدادها","سینما","تلویزیون","بازی","موسیقی"};
 segmented(box(MARGIN,y,CONTENT,30),UP_FILTER_FIRST,6,kinds,v->up_filter);
 y+=44;
 if(!v->wide)y=upcoming_side(mask,y,from,to);   /* the full window has them in their own column */
 static const unsigned filters[]={FUN_ALL,FUN_TECH|FUN_SHOWS|FUN_SPORTS,FUN_FILMS,FUN_SERIES,FUN_GAMES,FUN_MUSIC};
 unsigned want=mask&filters[v->up_filter<0||v->up_filter>5?0:v->up_filter];
 if(!(mask&FUN_ALL)||!want){
  int top=y;card(box(MARGIN,y,CONTENT,0));int ci=planner.count-1;y+=INSET;
  Part *t=wrapped(MARGIN+INSET,y,CONTENT-2*INSET,!(mask&FUN_ALL)?"تاریخ انتشار بازی‌ها، فیلم‌ها، سریال‌ها، و آلبوم‌ها، و رویدادهای فناوری، جشنواره‌ها، و مسابقات ورزشی اینجا نشان داده می‌شود. برای شروع، دسته‌های دلخواه را روشن کنید."
   :"این دسته در تنظیمات خاموش است.",FOOTNOTE,MUTED);y+=t->bounds.h+8;
  button(OPEN_FUN,box(MARGIN+INSET,y,CONTENT-2*INSET,36),"تنظیمات دنیای سرگرمی",TINTED);y+=36+INSET;
  planner.parts[ci].bounds.h=y-top;return y;
 }
 if(!entertainment_count()){
  text(box(MARGIN,y,CONTENT,24),v->fun_busy?"در حال دریافت فهرست…":"فهرست هنوز دریافت نشده است. اتصال اینترنت را بررسی کنید.",FOOTNOTE,REGULAR,MUTED,CENTER);
  return y+30;
 }
 /* One card a day; inside it the kinds in the filter's order, each with a heading and its titles. */
 static const int order[]={4,1,2,0,3};   /* events (all three kinds), films, series, games, albums */
 static char list[RP_TEXT];entertainment_upcoming(want,from,600,list);
 typedef struct {int j,cat,flags;char *title;} Item;
 static Item items[300];int count=0;
 for(char *line=strtok(list,"\n");line&&count<300;line=strtok(NULL,"\n")){
  int j=0,cat=0,flags=0,at=0;if(sscanf(line,"%d\t%d\t%d\t%n",&j,&cat,&flags,&at)<3||!at)continue;
  if(j>to)break;items[count++]=(Item){j,cat,flags,line+at};
 }
 int room=1<<30,shown=0,hidden=0;   /* the page scrolls, so everything is shown */
 up_rows_n=0;
 for(int k=0;k<count;){
  int j=items[k].j,end=k;while(end<count&&items[end].j==j)end++;
  /* The day: its heading, then a card. */
  if(hidden||y+26+24+30>room){hidden+=end-k;k=end;continue;}
  char date[128],raw[200],head[300],rel[64];date_label(PERSIAN,j,0,date,sizeof(date));relative_day(j-now,rel,sizeof(rel));
  char buf[RP_TEXT],weekday[64]="";summary(j,0,buf);sscanf(buf,"%63[^\n]",weekday);
  snprintf(raw,sizeof(raw),"%s، %s",weekday,date);persian_text(raw,head,sizeof(head));
  /* The card: the date at its top right, how far it is at the top left, then the kinds. */
  int top=y;card(box(MARGIN,y,CONTENT,0));int ci=planner.count-1;y+=10;
  text(box(MARGIN+INSET+90,y,CONTENT-2*INSET-90,22),head,FOOTNOTE,BOLD,j==now?ACCENT:INK,LEADING);
  text(box(MARGIN+INSET,y,90,22),rel,CAPTION,REGULAR,MUTED,TRAILING);
  y+=28;rule(y);y+=8;
  bool first=true;
  for(int o=0;o<5;o++){
   int group=order[o];bool any=false;
   for(int i=k;i<end;i++)if((items[i].cat>=4?4:items[i].cat)==group){
    if(y+(any?0:24)+28>room){hidden++;continue;}
    if(!any){
     if(!first){y+=4;rule(y);y+=6;}
     text(box(MARGIN+INSET,y,CONTENT-2*INSET,20),fun_labels[group],CAPTION,BOLD,ACCENT,LEADING);
     y+=22;any=true;first=false;
    }
    char status[160];entertainment_status(items[i].flags,status,sizeof(status));
    const char *st=status[0]?status+strlen(" ـ "):"";   /* "آغاز", "تاریخ تقریبی"… without the leading separator */
    int sw=*st?text_width(measure,st,CAPTION,REGULAR)+12:0;if(sw>140)sw=140;
    /* A bell at the left: one click sets a reminder for the day (9 a.m.), another takes it away. */
    if(up_rows_n<300){int k=up_rows_n++;up_rows[k].j=items[i].j;snprintf(up_rows[k].title,sizeof(up_rows[k].title),"%s",items[i].title);
     bool set=reminder_for(items[i].j,up_rows[k].title)>=0;
     Part *bell=button(UP_REMIND_FIRST+k,box(MARGIN+INSET-4,y+3,20,20),set?"یادآور گذاشته شده. برداشتن":"یادآور برای این روز",ICON_BUTTON);bell->glyph=set?ICON_BELL_ON:ICON_BELL;bell->on=set;}
    sw+=22;
    Part *t=text(box(MARGIN+INSET+sw,y,CONTENT-2*INSET-sw,26),items[i].title,FUN_TITLE,REGULAR,INK,LEADING);
    if(text_width(measure,items[i].title,FUN_TITLE,REGULAR)>t->bounds.w)t->flags|=MARQUEE;
    if(*st)text(box(MARGIN+INSET+22,y,sw-22,26),st,CAPTION,REGULAR,items[i].flags&FUN_POSTPONED?RED:MUTED,TRAILING);
    y+=28;shown++;
   }
  }
  y+=6;planner.parts[ci].bounds.h=y-top;y+=10;k=end;
 }
 if(!shown){
  card(box(MARGIN,y,CONTENT,ROW));
  text(box(MARGIN+INSET,y,CONTENT-2*INSET,ROW),"در این هفته چیزی نیست. هفتهٔ بعد را ببینید.",FOOTNOTE,REGULAR,MUTED,LEADING);y+=ROW;
 }
 if(hidden){char raw[200],fa[400];snprintf(raw,sizeof(raw),"و %d مورد دیگر در این هفته. با دسته‌ها فهرست را کوتاه کنید.",hidden);persian_text(raw,fa,sizeof(fa));
  text(box(MARGIN,y+8,CONTENT,20),fa,CAPTION,REGULAR,MUTED,CENTER);y+=28;}
 return y;
}
enum { UP_PANEL=300 };   /* the full window's column of weather and countdowns */
static int upcoming_page(unsigned mask,int y){
 Planner *v=&planner;if(!v->wide)return upcoming_body(mask,y);
 int full_width=ui_width,first=v->count;ui_width=full_width-UP_PANEL;
 int end=upcoming_body(mask,y);shift_parts(first,UP_PANEL);   /* the week on the right */
 ui_width=UP_PANEL;int from=v->up_start?v->up_start:today();
 int side=upcoming_side(mask,y+86,from,from+6);   /* beside the week, level with its days */
 ui_width=full_width;return end>side?end:side;
}

static int search_page(unsigned mask,int y){
 Planner *v=&planner;
 Part *well=add(TRACK,0,box(MARGIN,y,CONTENT,36));well->glyph=ICON_SEARCH;
 Part *f=add(EDIT,QUERY_FIELD,box(MARGIN+12,y+6,CONTENT-48,24));snprintf(f->text,sizeof(f->text),"نام رویداد");
 y+=48;
 if(!v->query[0]){
  y+=24;
  text(box(MARGIN,y,CONTENT,30),"رویدادهای دو سال آینده را پیدا کنید",TITLE,SERIF,INK,CENTER);y+=40;
  text(box(MARGIN,y,CONTENT,20),"مثلاً یلدا، نوروز یا روز مهندس",FOOTNOTE,REGULAR,MUTED,CENTER);y+=20;
  return y+24;
 }
 event_search(v->query,today(),mask,v->result);
 /* Notes whose words hold the query (Latin letters in either case). */
 int found[MAX_MEMOS],nf=0;
 for(int i=0;i<MAX_MEMOS;i++)if(memos[i].text[0]){char plain[MEMO_TEXT];plain_note(memos[i].text,plain,sizeof(plain));
  size_t ql=strlen(v->query);for(const char *q=plain;*q&&ql;q++){size_t k=0;while(k<ql&&q[k]&&((unsigned char)q[k]<128&&(unsigned char)v->query[k]<128?tolower((unsigned char)q[k])==tolower((unsigned char)v->query[k]):q[k]==v->query[k]))k++;if(k==ql){found[nf++]=i;break;}}}
 if(nf){section(&y,"یادداشت‌ها");card(box(MARGIN,y,CONTENT,nf*44));
  for(int k=0;k<nf;k++){char plain[MEMO_TEXT],shown[200];plain_note(memos[found[k]].text,plain,sizeof(plain));memo_excerpt(plain,shown,sizeof(shown),110);
   if(k)rule(y);Part *b=button(NOTE_FOUND_FIRST+found[k],box(MARGIN,y,CONTENT,44),shown,NAV_ROW);b->size=FOOTNOTE;b->align=LEADING;y+=44;}
  y+=16;if(strstr(v->result," — "))section(&y,"رویدادها");}
 if(!strstr(v->result," — ")){
  if(nf)return y;
  y+=16;text(box(MARGIN,y,CONTENT,22),v->result,BODY,REGULAR,MUTED,CENTER);return y+40;
 }
 char buf[RP_TEXT];snprintf(buf,sizeof(buf),"%s",v->result);
 int shown=0,total=0,top=y;
 Part *c=add(CARD,0,box(MARGIN,y,CONTENT,0));int card_index=v->count-1;
 for(char *line=strtok(buf,"\n");line;line=strtok(NULL,"\n")){
  char *title=strstr(line," — ");if(!title)continue;total++;
  if(shown>=8)continue;
  *title=0;title+=strlen(" — ");
  char *rel=NULL;for(char *s=strstr(line," ـ ");s;s=strstr(s+1," ـ "))rel=s;   /* the last one: before it the date (and a status) */
  if(rel){*rel=0;rel+=strlen(" ـ ");}
  if(shown)rule(y);
  /* As on «پیش رو»: the title as written, the same size and weight; every title on the right. */
  Part *t=text(box(MARGIN+INSET+86,y+6,CONTENT-2*INSET-86,24),title,FUN_TITLE,REGULAR,INK,LEADING);
  t->flags|=KEEP_SIDE;if(text_width(measure,title,FUN_TITLE,REGULAR)>t->bounds.w)t->flags|=MARQUEE;
  text(box(MARGIN+INSET+86,y+30,CONTENT-2*INSET-86,18),line,CAPTION,REGULAR,MUTED,LEADING);
  if(rel)text(box(MARGIN+INSET,y,82,56),rel,CAPTION,REGULAR,ACCENT,TRAILING);
  y+=56;shown++;
 }
 v->parts[card_index].bounds.h=y-top;(void)c;
 if(total>shown){
  char more[128],fa[200];snprintf(more,sizeof(more),"%d نتیجهٔ دیگر. عبارت دقیق‌تری بنویسید",total-shown);persian_text(more,fa,sizeof(fa));
  text(box(MARGIN,y+8,CONTENT,20),fa,CAPTION,REGULAR,MUTED,CENTER);y+=28;
 }
 return y;
}

/* The first lines of a note, cut at a character boundary, with "…" when longer. */
static void memo_excerpt(const char *s,char *out,size_t n,size_t keep){
 size_t len=strlen(s);if(len<=keep){snprintf(out,n,"%s",s);return;}
 while(keep>0&&((unsigned char)s[keep]&0xc0)==0x80)keep--;
 snprintf(out,n,"%.*s…",(int)keep,s);
}
static int memos_body(unsigned mask,int y);
/* In the full window: the editor on the right, the notes beside it (memos_body lays out both). */
static int memo_split_top,memo_split_first;
static int memos_page(unsigned mask,int y){
 Planner *v=&planner;if(!v->wide)return memos_body(mask,y);
 int full_width=ui_width;memo_split_top=y;memo_split_first=v->count;ui_width=FORM_COLUMN;
 int end=memos_body(mask,y);if(end<planner_form_end)end=planner_form_end;ui_width=full_width;return end;
}
static int memos_body(unsigned mask,int y){
 Planner *v=&planner;(void)mask;
 bool editing=v->memo_editing>0&&v->memo_editing<=MAX_MEMOS&&memos[v->memo_editing-1].text[0];if(!editing)v->memo_editing=0;
 text(box(MARGIN,y-2,CONTENT,30),editing?"ویرایش یادداشت":"یادداشت تازه",TITLE,SERIF,INK,LEADING);
 y+=40;
 {int top=y;card(box(MARGIN,y,CONTENT,0));int ci=planner.count-1;y+=10;
  add(TRACK,0,box(MARGIN+INSET-4,y-2,CONTENT-2*INSET+8,118));
  Part *f=add(EDIT,MEMO_FIELD,box(MARGIN+INSET+4,y+4,CONTENT-2*INSET-8,106));f->flags|=1;snprintf(f->text,sizeof(f->text),"هر چه می‌خواهید بنویسید…");
  y+=124;
  text(box(WIDTH-MARGIN-INSET-60,y,60,ROW),"رنگ",BODY,REGULAR,INK,LEADING);
  segmented(box(MARGIN+INSET,y+7,240,30),MEMO_COLOR_FIRST,4,memo_colors,v->memo_color);
  y+=ROW;rule(y);
  {char date[128],raw[200],label[260];int d=v->memo_link_day?v->memo_link_day:v->day;date_label(PERSIAN,d,0,date,sizeof(date));
   snprintf(raw,sizeof(raw),"در کارت روز %s",date);persian_text(raw,label,sizeof(label));switch_row(&y,MEMO_DAY_SWITCH,label,v->memo_link,true);}   /* the day chosen in the calendar */
  rule(y);y+=8;
  /* Formatting, as in Windows Sticky Notes: on the selected words, or on what is typed next; shown as it is, without marks. */
  /* Right to left: bold, italic, underline, strike, list, checklist, link; lit while it applies to what is typed. */
  {static const char *formats[]={"درشت","کج","زیرخط","خط‌خورده","فهرست","چک‌لیست","لینک"};
   static const int glyphs[]={ICON_BOLD,ICON_ITALIC,ICON_UNDERLINE,ICON_STRIKE,ICON_LIST,ICON_CHECKLIST,ICON_LINK};
   static const int ids[]={MEMO_FORMAT_FIRST,MEMO_ITALIC,MEMO_FORMAT_FIRST+1,MEMO_FORMAT_FIRST+2,MEMO_FORMAT_FIRST+3,MEMO_FORMAT_FIRST+4,MEMO_FORMAT_FIRST+5};
   static const int bits[]={RICH_BOLD,RICH_ITALIC,RICH_UNDER,RICH_STRIKE,32,64,0};
   int fw=(CONTENT-2*INSET-6*6)/7;for(int k=0;k<7;k++){Part *b=icon_button(ids[k],box(WIDTH-MARGIN-INSET-(k+1)*fw-k*6,y,fw,30),glyphs[k],formats[k]);   /* the label is read by screen readers */
    b->on=k==6?v->link_open:(v->memo_format&bits[k])!=0;}}
  y+=36;
  if(v->link_open){   /* the address for the selected words */
   add(TRACK,0,box(MARGIN+INSET+128,y,CONTENT-2*INSET-128,32));
   Part *f=add(EDIT,LINK_FIELD,box(MARGIN+INSET+136,y+4,CONTENT-2*INSET-144,24));snprintf(f->text,sizeof(f->text),"https://…");f->align=TRAILING;
   button(LINK_APPLY,box(MARGIN+INSET+64,y+1,58,30),"افزودن",PROMINENT);
   button(LINK_CANCEL,box(MARGIN+INSET,y+1,58,30),"انصراف",PLAIN);
   y+=40;}
  text(box(MARGIN+INSET,y,CONTENT-2*INSET,18),v->link_open?"واژه‌ها را انتخاب کرده‌اید. نشانی را بنویسید و «افزودن» را بزنید.":"برای لینک، واژه‌ها را انتخاب کنید و «لینک» را بزنید.",CAPTION,REGULAR,MUTED,LEADING);y+=24;
  planner.parts[ci].bounds.h=y-top;}
 y+=12;
 if(editing){int w2=(CONTENT-8)/2;
  button(MEMO_SAVE,box(WIDTH-MARGIN-w2,y,w2,40),"ذخیرهٔ تغییرات",PROMINENT);button(MEMO_CANCEL,box(MARGIN,y,w2,40),"انصراف",PLAIN);}
 else button(MEMO_SAVE,box(MARGIN,y,CONTENT,40),"افزودن یادداشت",PROMINENT);
 y+=52;
 if(v->wide){int full=full_w-SIDEBAR_WIDTH;planner_form_end=y;shift_parts(memo_split_first,full-FORM_COLUMN);ui_width=full-FORM_COLUMN;y=memo_split_top+6;}
 int ids[MAX_MEMOS],n=0;for(int i=0;i<MAX_MEMOS;i++)if(memos[i].text[0])ids[n++]=i;
 section(&y,"یادداشت‌ها");
 if(!n){int top=y;card(box(MARGIN,y,CONTENT,0));int ci=planner.count-1;y+=12;
  Part *t=wrapped(MARGIN+INSET,y,CONTENT-2*INSET,"هنوز یادداشتی ندارید. با انتخاب گزینهٔ «روی دسکتاپ»، یادداشت به‌صورت برگهٔ چسبان کنار کارهایتان می‌ماند.",FOOTNOTE,MUTED);
  y+=t->bounds.h+12;planner.parts[ci].bounds.h=y-top;return y;}
 int PER_PAGE=v->wide?7:3;   /* the full window has room for more */
 if(v->memo_page*PER_PAGE>=n)v->memo_page=0;
 int from=v->memo_page*PER_PAGE,to=from+PER_PAGE<n?from+PER_PAGE:n;
 for(int k=from;k<to;k++){Memo *m=&memos[ids[k]];
  char plain[MEMO_TEXT],shown[400];plain_note(m->text,plain,sizeof(plain));int h=0;
  for(int limit=220;limit>=40;limit-=20){memo_excerpt(plain,shown,sizeof(shown),limit);h=type(measure,box(0,0,CONTENT-2*INSET,0),shown,BODY,REGULAR,0,LEADING,true);if(h<=66)break;}   /* at most three lines, in any width */
  if(h>66)h=66;if(h<22)h=22;
  int top=y;Part *c=add(CARD,0,box(MARGIN,y,CONTENT,h+58));c->style=m->color+1;
  Part *t=text(box(MARGIN+INSET,y+10,CONTENT-2*INSET,h),shown,BODY,REGULAR,INK,LEADING);t->wrap=true;
  y+=h+18;
  /* Actions: on the desktop or not, edit, delete. */
  button(MEMO_PIN_FIRST+ids[k],box(WIDTH-MARGIN-INSET-150,y,150,28),m->pinned?"برداشتن از دسکتاپ":"روی دسکتاپ",TINTED);
  button(MEMO_EDIT_FIRST+ids[k],box(WIDTH-MARGIN-INSET-150-8-70,y,70,28),"ویرایش",PLAIN);
  delete_button(MEMO_DELETE_FIRST+ids[k],box(MARGIN+8,y-2,32,32),"حذف یادداشت");
  y=top+h+58+10;
 }
 if(n>PER_PAGE){char more[96],fa[160];snprintf(more,sizeof(more),"صفحهٔ %d از %d ـ بعدی",v->memo_page+1,(n+PER_PAGE-1)/PER_PAGE);persian_text(more,fa,sizeof(fa));
  button(MEMO_MORE,box(MARGIN,y-4,CONTENT,28),fa,LINK);y+=28;}
 return y;
}
/* ---------- rich notes ---------- */
/* Notes take a few marks, as Windows Sticky Notes offers: **bold**, __underline__,
   ~~strike~~, lines starting "- " (a list) or "[ ] " / "[x] " (a checklist),
   and web addresses, which become links. rich_text() lays them out right to
   left (a line written all in Latin script reads from the left), and records
   where links and boxes are, so a sticky note can open or tick them. */
/* A link written as [words](https://…): where its words end and its address. */
static const char *link_mark(const char *q,const char **words_end,const char **url,int *url_len){
 if(*q!='[')return NULL;const char *close=q+1;while(*close&&*close!=']'&&*close!='\n')close++;
 if(*close!=']'||close==q+1||close[1]!='(')return NULL;
 const char *u=close+2;if(strncmp(u,"http://",7)&&strncmp(u,"https://",8)&&strncmp(u,"www.",4))return NULL;
 const char *e=u;while(*e&&*e!=')'&&*e!='\n'&&*e!=' ')e++;if(*e!=')')return NULL;
 *words_end=close;*url=u;*url_len=(int)(e-u);return e+1;   /* past the mark */
}
/* A note's text without marks, and the styled runs over it (byte offsets), for the editors. */
typedef struct {int a,b,style;char url[300];} NoteRun;
enum { MAX_NOTE_RUNS=96 };
static int note_runs(const char *src,char *plain,size_t cap,NoteRun *runs,int max){
 size_t w=0;int n=0,style=0,from=0;
 #define CUT(next) do{if((int)w>from&&style&&n<max){runs[n].a=from;runs[n].b=(int)w;runs[n].style=style;runs[n].url[0]=0;n++;}from=(int)w;style=(next);}while(0)
 for(const char *q=src;*q&&w+1<cap;){
  if(*q=='\n'){CUT(0);plain[w++]='\n';q++;from=(int)w;continue;}   /* marks end with their line */
  int mark=RICH_MARK(q);
  if(mark){CUT(style^mark);q+=2;continue;}
  const char *words_end,*url;int url_len;const char *past=link_mark(q,&words_end,&url,&url_len);
  if(past){CUT(style);
   /* The link's words, each stretch in its own style, all pointing to the address. */
   #define LINK_RUN() do{if(n<max&&(int)w>from){runs[n].a=from;runs[n].b=(int)w;runs[n].style=style|RICH_LINK;snprintf(runs[n].url,sizeof(runs[n].url),"%.*s",url_len>299?299:url_len,url);n++;}from=(int)w;}while(0)
   for(const char *k=q+1;k<words_end&&w+1<cap;){
    int m=RICH_MARK(k);
    if(m&&k+2<=words_end){LINK_RUN();style^=m;k+=2;continue;}
    plain[w++]=*k++;}
   LINK_RUN();
   #undef LINK_RUN
   q=past;continue;}
  plain[w++]=*q++;
 }
 CUT(0);plain[w]=0;
 #undef CUT
 return n;
}
/* The other way: a text and its styled runs written with marks. */
static void note_markup(const char *plain,const NoteRun *runs,int n,char *out,size_t cap){
 static const char *marks[]={"**","__","~~","","''"};   /* by bit: bold, underline, strike, (link), italic */
 size_t w=0;int open=0,link=-1;
 #define PUT(s) do{const char *s_=(s);size_t l_=strlen(s_);if(w+l_+1<cap){memcpy(out+w,s_,l_);w+=l_;}}while(0)
 int len=(int)strlen(plain);
 for(int i=0;i<=len;i++){
  int style=0,in=-1;
  if(i<len&&plain[i]!='\n')for(int k=0;k<n;k++)if(i>=runs[k].a&&i<runs[k].b){style|=runs[k].style&(RICH_BOLD|RICH_UNDER|RICH_STRIKE|RICH_ITALIC);if(runs[k].style&RICH_LINK)in=k;}
  if(style!=open||in!=link){
   for(int m=4;m>=0;m--)if(m!=3&&(open&(1<<m)))PUT(marks[m]);
   if(link>=0&&in!=link){PUT("](");PUT(runs[link].url);PUT(")");}
   if(in>=0&&in!=link)PUT("[");
   for(int m=0;m<5;m++)if(m!=3&&(style&(1<<m)))PUT(marks[m]);
   open=style;link=in;
  }
  if(i<len&&w+2<cap)out[w++]=plain[i];
 }
 out[w]=0;
 #undef PUT
}
enum { MAX_RICH_HITS=48 };
static struct {Box at;int kind;int line;char url[300];} rich_hits[MAX_RICH_HITS];   /* kind 0 link, 1 box */
static int rich_hit_count;
typedef struct {char text[160];int style,width;bool space,latin;char url[300];} Piece;
static bool latin_piece(const char *s){
 for(const unsigned char *u=(const unsigned char*)s;*u;u++)if(*u>=0xd8&&*u<=0xdb)return false;
 return true;
}
/* Draws (or only measures) a note; returns its height. */
static int rich_text(Canvas *c,Box b,const char *s,int size,Palette p,int ink,bool draw){
 int line_h=size*16/10+2,y=b.y;rich_hit_count=0;
 char bare[MEMO_TEXT];NoteRun none[1];note_runs(s,bare,sizeof(bare),none,0);bool note_ltr=starts_latin(bare);
 int space=text_width(c,"ا ا",size,REGULAR)-2*text_width(c,"ا",size,REGULAR);if(space<3)space=size/4;
 int line_no=0;
 for(const char *line=s;*line;line_no++){
  const char *end=strchr(line,'\n');size_t len=end?(size_t)(end-line):strlen(line);
  char buf[MEMO_TEXT];if(len>=sizeof(buf))len=sizeof(buf)-1;memcpy(buf,line,len);buf[len]=0;line=end?end+1:line+len;
  /* The line's kind: a list item, a box to tick, or plain. */
  int kind=0;const char *t=buf;
  if(!strncmp(t,"- ",2)||!strncmp(t,"• ",strlen("• "))){kind=1;t+=t[0]=='-'?2:strlen("• ");}
  else if(!strncmp(t,"[ ] ",4)){kind=2;t+=4;}else if(!strncmp(t,"[x] ",4)||!strncmp(t,"[X] ",4)){kind=3;t+=4;}
  /* Pieces: words, cut where a mark changes the style. */
  static Piece pieces[200];int n=0,style=0;bool space_before=false;char word[160];size_t w=0;
  char link_url[300]="";
  #define FLUSH() do{if(w&&n<200){word[w]=0;Piece *pc=&pieces[n++];snprintf(pc->text,sizeof(pc->text),"%s",word);pc->style=style;pc->space=space_before;snprintf(pc->url,sizeof(pc->url),"%s",link_url);space_before=false;w=0;}}while(0)
  const char *link_end=NULL,*link_past=NULL;
  for(const char *q=t;;){
   if(!*q){FLUSH();break;}
   if(link_end&&q==link_end){FLUSH();style&=~RICH_LINK;link_url[0]=0;q=link_past;link_end=NULL;continue;}
   {const char *we,*u;int ul;const char *past=!link_end?link_mark(q,&we,&u,&ul):NULL;
    if(past){FLUSH();style|=RICH_LINK;snprintf(link_url,sizeof(link_url),"%.*s",ul>299?299:ul,u);link_end=we;link_past=past;q++;continue;}}
   if(*q==' '){FLUSH();space_before=true;q++;continue;}
   int mark=RICH_MARK(q);
   if(mark){FLUSH();style^=mark;q+=2;continue;}
   if(w<sizeof(word)-4)word[w++]=*q;q++;
  }
  #undef FLUSH
  for(int i=0;i<n;i++){Piece *pc=&pieces[i];
   if(!strncmp(pc->text,"http://",7)||!strncmp(pc->text,"https://",8)||!strncmp(pc->text,"www.",4))pc->style|=RICH_LINK;
   if(kind==3)pc->style|=RICH_STRIKE;
   pc->latin=latin_piece(pc->text);pc->width=text_width(c,pc->text,size,pc->style&RICH_BOLD?BOLD:REGULAR);}
  bool ltr=note_ltr;   /* the whole note reads the way its first letter does */
  int indent=kind?20:0,width=b.w-indent;
  if(!n){y+=line_h;continue;}
  /* Wrap into visual lines, then place runs: right to left, with Latin words kept in order. */
  for(int first=0;first<n;){
   int last=first,used=pieces[first].width;
   while(last+1<n&&used+(pieces[last+1].space?space:0)+pieces[last+1].width<=width){last++;used+=(pieces[last].space?space:0)+pieces[last].width;}
   if(draw||first==0){
    int x=ltr?b.x+(kind?indent:0):b.x+b.w-indent;
    if(first==0&&kind){   /* the bullet or the box, on the reading side */
     int mx=ltr?b.x+2:b.x+b.w-16,my=y+line_h/2;
     if(kind==1){if(draw)circle(c,mx+6,my,3,ink);}
     else{Box cb=box(mx,my-7,14,14);if(draw)icon_sized(c,kind==3?ICON_BOX_ON:ICON_BOX,mx+7,my,18,kind==3?p.accent:ink);
      if(rich_hit_count<MAX_RICH_HITS){rich_hits[rich_hit_count].at=box(cb.x-4,cb.y-4,cb.w+8,cb.h+8);rich_hits[rich_hit_count].kind=1;rich_hits[rich_hit_count].line=line_no;rich_hit_count++;}}
    }
    for(int i=first;i<=last;){
     /* A run: one Persian word, or Latin words that read together. */
     int j=i,rw=pieces[i].width;bool inner=pieces[i].latin;
     if(inner!=ltr)while(j+1<=last&&pieces[j+1].latin==inner){j++;rw+=(pieces[j].space?space:0)+pieces[j].width;}
     int rx=ltr?x:x-rw,px=inner?rx:rx+rw;   /* Latin words left to right, Persian ones right to left */
     for(int k=i;k<=j;k++){Piece *pc=&pieces[k];
      if(k>i&&pc->space)px+=inner?space:-space;
      if(!inner)px-=pc->width;
      int color=pc->style&RICH_LINK?p.accent:kind==3?mix_color(ink,p.paper,.45f):ink;
      if(draw){
       type(c,box(px,y,pc->width+2,line_h),pc->text,size,pc->style&RICH_BOLD?BOLD:REGULAR,color,CENTER,false);
       if(pc->style&(RICH_UNDER|RICH_LINK))fill(c,box(px,y+line_h-4,pc->width,1),0,color);
       if(pc->style&RICH_STRIKE)fill(c,box(px,y+line_h/2+1,pc->width,1),0,color);
      }
      if((pc->style&RICH_LINK)&&rich_hit_count<MAX_RICH_HITS){
       rich_hits[rich_hit_count].at=box(px,y,pc->width,line_h);rich_hits[rich_hit_count].kind=0;rich_hits[rich_hit_count].line=line_no;
       const char *u=pc->url[0]?pc->url:pc->text;
       snprintf(rich_hits[rich_hit_count].url,sizeof(rich_hits[0].url),"%s%s",strncmp(u,"www.",4)?"":"https://",u);rich_hit_count++;}
      if(inner)px+=pc->width;
     }
     int next=j+1<=last&&pieces[j+1].space?space:0;
     if(ltr)x+=rw+next;else x-=rw+next;
     i=j+1;
    }
   }
   y+=line_h;first=last+1;
  }
 }
 return y-b.y;
}
/* Ticks or unticks the box on a line of a note. */
static void toggle_box(char *text,int line){
 char *q=text;for(int k=0;k<line&&q;k++){q=strchr(q,'\n');if(q)q++;}
 if(!q)return;if(!strncmp(q,"[ ] ",4))q[1]='x';else if(!strncmp(q,"[x] ",4)||!strncmp(q,"[X] ",4))q[1]=' ';
}
/* The note editors show a checklist's "[ ] " and "[x] " as boxes, "☐ " and "☑ ": four bytes each way, so the
   formatting around them keeps its place. */
static void boxes_shown(char *s){
 for(char *q=s;*q;q++)if(q==s||q[-1]=='\n'){
  if(!strncmp(q,"[ ] ",4))memcpy(q,"\xe2\x98\x90 ",4);else if(!strncmp(q,"[x] ",4)||!strncmp(q,"[X] ",4))memcpy(q,"\xe2\x98\x91 ",4);}
}
static void boxes_stored(char *s){
 for(char *q=s;*q;q++)if(q==s||q[-1]=='\n'){
  if(!strncmp(q,"\xe2\x98\x90 ",4))memcpy(q,"[ ] ",4);else if(!strncmp(q,"\xe2\x98\x91 ",4))memcpy(q,"[x] ",4);}
}
/* A note without its marks, for the list of notes. */
static void plain_note(const char *s,char *out,size_t n){
 size_t w=0;
 for(const char *q=s;*q&&w+1<n;){
  {const char *we,*u;int ul;const char *past=link_mark(q,&we,&u,&ul);if(past){for(const char *k=q+1;k<we&&w+1<n;k++)out[w++]=*k;q=past;continue;}}
  if(RICH_MARK(q)){q+=2;continue;}
  if((q==s||q[-1]=='\n')&&(!strncmp(q,"[ ] ",4)||!strncmp(q,"[x] ",4))){q+=4;continue;}
  out[w++]=*q=='\n'?' ':*q;q++;
 }
 out[w]=0;
}
/* Applies a format to a note being written: the marks around the selection
   (bytes a to b), or a list or box at the start of each selected line. */
static void format_note(char *text,size_t cap,int *a,int *b,int kind){
 size_t len=strlen(text);if(*a<0)*a=0;if(*b<*a)*b=*a;if((size_t)*b>len)*b=(int)len;if((size_t)*a>len)*a=(int)len;
 char out[MEMO_TEXT*2];
 if(kind<3){static const char *marks[]={"**","__","~~"};const char *m=marks[kind];size_t ml=strlen(m);
  if(len+2*ml>=cap)return;
  snprintf(out,sizeof(out),"%.*s%s%.*s%s%s",*a,text,m,*b-*a,text+*a,m,text+*b);
  snprintf(text,cap,"%s",out);*a+=(int)ml;*b+=(int)ml;return;}
 const char *prefix=kind==3?"- ":"[ ] ";size_t pl=strlen(prefix);
 int start=*a;while(start>0&&text[start-1]!='\n')start--;
 size_t w=0;memcpy(out,text,(size_t)start);w=(size_t)start;int shift=0;
 for(int i=start;i<=(int)len;){
  int e=i;while(text[e]&&text[e]!='\n')e++;
  bool has=!strncmp(text+i,prefix,pl);
  if(has){memcpy(out+w,text+i+pl,(size_t)(e-i)-pl);w+=(size_t)(e-i)-pl;shift-=(int)pl;}
  else{memcpy(out+w,prefix,pl);w+=pl;memcpy(out+w,text+i,(size_t)(e-i));w+=(size_t)(e-i);shift+=(int)pl;}
  if(!text[e]){i=e+1;break;}
  out[w++]='\n';i=e+1;
  if(i>*b){memcpy(out+w,text+i,len-(size_t)i);w+=len-(size_t)i;break;}
 }
 out[w]=0;if(w<cap)snprintf(text,cap,"%s",out);*b+=shift;if(*b<*a)*b=*a;
}

/* A note as a sticky note on the desktop: a strip to drag it by, with "×" to take it off, then its text. */
static Box sticky_close(void){return box(6,5,22,22);}
static int sticky_page(Canvas *c,const Memo *m,Palette p,bool draw){
 int ink=p.dark?0xfaf6ee:0x2a2620;   /* stronger than the board's ink, on the note's colour */
 int h=rich_text(c,box(14,36,STICKY_WIDTH-28,0),m->text,BODY,p,ink,false);
 int height=34+h+16;if(height<120)height=120;if(height>460)height=460;
 if(!draw)return height;
 int bg=memo_color(m->color,p.dark);
 fill(c,box(0,0,STICKY_WIDTH,height),0,bg);
 fill(c,box(0,0,STICKY_WIDTH,30),0,mix_color(bg,p.dark?0xffffff:0x000000,.06f));
 icon(c,ICON_CLOSE,6+11,5+11,mix_color(bg,p.ink,.6f),bg);
 circle(c,STICKY_WIDTH-18,15,4,mix_color(bg,p.accent,.8f));
 clip_begin(c,box(0,34,STICKY_WIDTH,height-40));
 rich_text(c,box(14,36,STICKY_WIDTH-28,0),m->text,BODY,p,ink,true);
 clip_end(c);
 return height;
}

static int notes_page(unsigned mask,int y){
 Planner *v=&planner;(void)mask;
 /* In the full window: the new reminder on the right, the saved ones beside it. */
 int full_width=ui_width,first_part=v->count,page_top=y;if(v->wide)ui_width=FORM_COLUMN;
 char date[128],line[256];
 text(box(MARGIN,y-2,CONTENT,30),"یادآور تازه",TITLE,SERIF,INK,LEADING);
 y+=40;(void)line;
 /* The date, with a way back to today, as in the converter. */
 text(box(MARGIN+INSET+70,y,CONTENT-2*INSET-70,20),"تاریخ",CAPTION,BOLD,MUTED,LEADING);
 edge_link(TODAY_NOTE,y-4,"امروز");
 y+=24;
 picker_card(&y,0);
 y+=12;
 int top=y;card(box(MARGIN,y,CONTENT,4*ROW+WHEEL_ROW*WHEEL_ROWS+8));
 text(box(WIDTH-MARGIN-INSET-60,y,60,ROW),"عنوان",BODY,REGULAR,INK,LEADING);
 Part *f=add(EDIT,TITLE_FIELD,box(MARGIN+INSET,y+10,CONTENT-2*INSET-70,24));snprintf(f->text,sizeof(f->text),"مثلاً تمدید بیمه");
 y+=ROW;rule(y);
 text(box(WIDTH-MARGIN-INSET-60,y,60,ROW),"توضیح",BODY,REGULAR,INK,LEADING);   /* a line shown under the title and in the notice */
 f=add(EDIT,NOTE_FIELD,box(MARGIN+INSET,y+10,CONTENT-2*INSET-70,24));snprintf(f->text,sizeof(f->text),"اختیاری، مثلاً شمارهٔ بیمه‌نامه");
 y+=ROW;rule(y);
 /* The time: hour and minutes columns, rolled like the date (drag, scroll, click or arrow keys). */
 {int th=WHEEL_ROW*WHEEL_ROWS+8,cw=56;
  text(box(WIDTH-MARGIN-INSET-60,y,60,th),"ساعت",BODY,REGULAR,INK,LEADING);
  int x=MARGIN+INSET,wy=y+4;
  add(TRACK,0,box(x-4,wy+WHEEL_ROW*(WHEEL_ROWS/2),2*cw+24+8,WHEEL_ROW));
  int m=note_minutes();char hh[16],mm[16],raw[8];
  snprintf(raw,sizeof(raw),"%02d",m/60);persian_text(raw,hh,sizeof(hh));snprintf(raw,sizeof(raw),"%02d",m%60);persian_text(raw,mm,sizeof(mm));
  Part *hour=add(WHEEL,TIME_WHEEL,box(x,wy,cw,WHEEL_ROW*WHEEL_ROWS));snprintf(hour->text,sizeof(hour->text),"ساعت: %s",hh);
  text(box(x+cw,wy+WHEEL_ROW,24,WHEEL_ROW),":",BODY,BOLD,INK,CENTER);
  Part *min=add(WHEEL,TIME_WHEEL+1,box(x+cw+24,wy,cw,WHEEL_ROW*WHEEL_ROWS));snprintf(min->text,sizeof(min->text),"دقیقه: %s",mm);
  y+=th;rule(y);}
 text(box(WIDTH-MARGIN-INSET-60,y,60,ROW),"تکرار",BODY,REGULAR,INK,LEADING);
 {static const char *labels[]={"یک‌بار","هر روز","هر هفته","هر ماه","هر سال"};int at=0;for(int k=0;k<5;k++)if(repeat_order[k]==v->repeat)at=k;
  segmented(box(MARGIN+INSET,y+7,CONTENT-2*INSET-70,30),REPEAT2_FIRST,5,labels,at);}
 y+=ROW;rule(y);
 text(box(WIDTH-MARGIN-INSET-60,y,60,ROW),"هشدار",BODY,REGULAR,INK,LEADING);
 segmented(box(MARGIN+INSET,y+7,230,30),LEAD_FIRST,3,leads,v->lead);
 y=top+4*ROW+WHEEL_ROW*WHEEL_ROWS+8+12;
 button(SAVE_NOTE,box(MARGIN,y,CONTENT,40),"افزودن یادآور",PROMINENT);
 y+=52;
 int form_end=y;
 if(v->wide){shift_parts(first_part,full_width-FORM_COLUMN);ui_width=full_width-FORM_COLUMN;y=page_top+6;}
 int ids[MAX_REMINDERS],n=0;
 for(int i=0;i<MAX_REMINDERS;i++)if(reminders[i].title[0])ids[n++]=i;
 section(&y,"یادآورهای ذخیره‌شده");
 if(!n){   /* empty: say what to do next */
  int top=y;card(box(MARGIN,y,CONTENT,0));int ci=planner.count-1;y+=12;
  Part *t=wrapped(MARGIN+INSET,y,CONTENT-2*INSET,"هنوز یادآوری ندارید. عنوان و ساعت را بالا بنویسید و «افزودن یادآور» را بزنید.",FOOTNOTE,MUTED);
  y+=t->bounds.h+12;planner.parts[ci].bounds.h=y-top;
 }else{
 int PER_PAGE=v->wide?7:3;   /* the full window has room for more */
 if(v->note_page*PER_PAGE>=n)v->note_page=0;
 int from=v->note_page*PER_PAGE,to=from+PER_PAGE<n?from+PER_PAGE:n;
 {int h=0;for(int k=from;k<to;k++)h+=reminder_notes[ids[k]][0]?74:54;card(box(MARGIN,y,CONTENT,h));}   /* a row with a note is taller */
 for(int k=from;k<to;k++){
  Reminder *r=&reminders[ids[k]];
  if(k>from)rule(y);
  char when[300],raw[300];date_label(PERSIAN,r->day,0,date,sizeof(date));
  int lead=reminder_lead(r);
  {int next=r->day;for(int j=today();j<today()+370;j++)if(reminder_matches(r,j)){next=j;break;}int yrs=years_since(r,next);char years[48]="";if(yrs)snprintf(years,sizeof(years)," ـ %d سال",yrs);   /* a birthday: how many years */
   snprintf(raw,sizeof(raw),"%s ـ %02d:%02d ـ %s%s%s%s",date,r->minute/60,r->minute%60,repeats[r->repeat],years,lead?" ـ هشدار ":"",lead?leads[lead]:"");}persian_text(raw,when,sizeof(when));
  text(box(MARGIN+INSET+116,y+6,CONTENT-2*INSET-116,24),r->title,BODY,BOLD,INK,LEADING);
  text(box(MARGIN+INSET+116,y+30,CONTENT-2*INSET-116,18),when,CAPTION,REGULAR,MUTED,LEADING);
  if(reminder_notes[ids[k]][0]){Part *n=text(box(MARGIN+INSET+116,y+50,CONTENT-2*INSET-116,18),reminder_notes[ids[k]],CAPTION,REGULAR,INK,LEADING);(void)n;}
  delete_button(DELETE_FIRST+ids[k],box(MARGIN+8,y+11,32,32),"حذف یادآور");
  if(reminders[ids[k]].title[0]&&planner.confirm_id!=DELETE_FIRST+ids[k])icon_button(CAL_ADD_FIRST+ids[k],box(MARGIN+44,y+11,32,32),ICON_CALENDAR,"افزودن به تقویم");
  {bool on=r->lead&REMINDER_COUNTDOWN;Part *cd=icon_button(COUNTDOWN_FIRST+ids[k],box(MARGIN+80,y+11,32,32),ICON_CLOCK,on?"در شمارش معکوس. برداشتن":"افزودن به شمارش معکوس");cd->on=on;}
  y+=reminder_notes[ids[k]][0]?74:54;
 }
 if(n>PER_PAGE){
  char more[96],fa[160];snprintf(more,sizeof(more),"صفحهٔ %d از %d ـ بعدی",v->note_page+1,(n+PER_PAGE-1)/PER_PAGE);persian_text(more,fa,sizeof(fa));
  button(MORE_NOTES,box(MARGIN,y+6,CONTENT,28),fa,LINK);y+=34;
 }
 }
 /* Backup: all reminders to a text file and back, e.g. for a new computer. */
 y+=14;{int w2=(CONTENT-8)/2;
 if(n)button(EXPORT_NOTES,box(WIDTH-MARGIN-w2,y,w2,32),"ذخیرهٔ پشتیبان در فایل",PLAIN);
 button(IMPORT_NOTES,box(MARGIN,y,w2,32),"بازیابی از فایل",PLAIN);}
 if(v->wide){ui_width=full_width;return y+32>form_end?y+32:form_end;}
 return y+32;
}

/* Ages are counted as in US and European official use: whole years, months
   and days in the Gregorian calendar since the date of birth, the age going
   up on each anniversary. A date that does not exist in a month (29 February
   in a common year, or the 31st) falls on the first day of the next month. */
static int anniversary(Date birth,int months){
 int y=birth.y+(birth.m-1+months)/12,m=(birth.m-1+months)%12+1;
 int j=to_day(GREGORIAN,(Date){y,m,birth.d});if(j)return j;
 if(++m>12){m=1;y++;}return to_day(GREGORIAN,(Date){y,m,1});
}
static int age_section(int y){
 Planner *v=&planner;
 section(&y,"تقویم تاریخ تولد");y-=4;
 static const char *cals[]={"شمسی","میلادی","قمری"};
 segmented(box(MARGIN,y,CONTENT,32),SOURCE_FIRST,3,cals,v->source);
 y+=44;
 text(box(MARGIN+INSET,y,CONTENT-2*INSET,20),"تاریخ تولد",CAPTION,BOLD,MUTED,LEADING);
 y+=24;
 picker_card(&y,2);y+=12;
 int t=today(),born=v->birth_day;
 int top=y;card(box(MARGIN,y,CONTENT,0));int ci=planner.count-1;
 if(born>t){
  text(box(MARGIN+INSET,y,CONTENT-2*INSET,ROW),"تاریخ تولد نمی‌تواند در آینده باشد.",BODY,REGULAR,MUTED,CENTER);y+=ROW;
 }else{
  Date b=from_day(GREGORIAN,born);int total=0;
  while(anniversary(b,total+12)<=t)total+=12;
  while(anniversary(b,total+1)<=t)total++;
  int years=total/12,months=total%12,days=t-anniversary(b,total),next=anniversary(b,(years+1)*12)-t;
  char raw[160],big[64],exact[200],lived[96],until[200];
  snprintf(raw,sizeof(raw),"%d",years);persian_text(raw,big,sizeof(big));
  {char s[160]="";int parts[3]={years,months,days};const char *units[3]={"سال","ماه","روز"};int shown=0,last=-1;
   for(int i=0;i<3;i++)if(parts[i])last=i;
   for(int i=0;i<3;i++)if(parts[i]){size_t l=strlen(s);snprintf(s+l,sizeof(s)-l,"%s%d %s",shown?(i==last?" و ":"، "):"",parts[i],units[i]);shown++;}
   if(!shown)snprintf(s,sizeof(s),"امروز به دنیا آمده‌اید");persian_text(s,exact,sizeof(exact));}
  snprintf(raw,sizeof(raw),"%d روز",t-born);persian_text(raw,lived,sizeof(lived));
  if(days==0&&months==0&&years>0)snprintf(until,sizeof(until),"امروز است. تولدت مبارک!");
  else{snprintf(raw,sizeof(raw),"%d روز دیگر",next);persian_text(raw,until,sizeof(until));}
  /* The age, large, beside "سال". */
  y+=10;
  Part *n=text(box(MARGIN+INSET,y,120,64),big,HERO-6,SERIF,ACCENT,LEADING);(void)n;
  text(box(WIDTH-MARGIN-INSET-200,y+8,200,26),"سن شما",HEADLINE,BOLD,INK,LEADING);
  text(box(WIDTH-MARGIN-INSET-200,y+34,200,22),"سال تمام",FOOTNOTE,REGULAR,MUTED,LEADING);
  y+=70;rule(y);
  static const char *labels[]={"سن دقیق","روزهای زندگی","تا تولد بعدی"};const char *values[]={exact,lived,until};
  for(int i=0;i<3;i++){
   if(i)rule(y);
   text(box(WIDTH-MARGIN-INSET-100,y,100,ROW),labels[i],BODY,REGULAR,MUTED,LEADING);
   text(box(MARGIN+INSET,y,CONTENT-2*INSET-104,ROW),values[i],BODY,BOLD,i==2&&days==0&&months==0?ACCENT:INK,TRAILING);
   y+=ROW;
  }
 }
 planner.parts[ci].bounds.h=y-top;
 Part *note=wrapped(MARGIN+4,y+8,CONTENT-8,"روش محاسبه: سال‌های کامل از روز تولد به تقویم میلادی، همان روشی که ادارات رسمی آمریکا و اروپا به کار می‌برند. متولدان ۲۹ فوریه در سال‌های غیرکبیسه از ۱ مارس یک سال بزرگ‌تر می‌شوند.",CAPTION,MUTED);
 return y+8+note->bounds.h+6;
}

/* Distance between two dates: days, weeks, and years-months-days (an age). */
/* «ساعت جهانی»: a time in your city, at the same moment in the clocks' cities and a few others. */
static long long days_from_civil(int y,int m,int d){y-=m<=2;long long era=(y>=0?y:y-399)/400;unsigned yoe=(unsigned)(y-era*400),doy=(153*(m+(m>2?-3:9))+2)/5+d-1,doe=yoe*365+yoe/4-yoe/100+doy;return era*146097+(long long)doe-719468;}
static int world_time_section(int y){
 Planner *v=&planner;const City *home=home_city();
 {char raw[160],fa[200];snprintf(raw,sizeof(raw),"ساعت در %s",home->fa);persian_text(raw,fa,sizeof(fa));section(&y,fa);}
 {int th=WHEEL_ROW*WHEEL_ROWS+8,cw=56;int top=y;card(box(MARGIN,y,CONTENT,th+8));
  int x=MARGIN+(CONTENT-(2*cw+24))/2,wy=y+8;add(TRACK,0,box(x-4,wy+WHEEL_ROW*(WHEEL_ROWS/2),2*cw+24+8,WHEEL_ROW));
  int m=note_minutes();char hh[16],mm[16],raw[8];snprintf(raw,sizeof(raw),"%02d",m/60);persian_text(raw,hh,sizeof(hh));snprintf(raw,sizeof(raw),"%02d",m%60);persian_text(raw,mm,sizeof(mm));
  Part *h=add(WHEEL,TIME_WHEEL,box(x,wy,cw,WHEEL_ROW*WHEEL_ROWS));snprintf(h->text,sizeof(h->text),"ساعت: %s",hh);
  text(box(x+cw,wy+WHEEL_ROW,24,WHEEL_ROW),":",BODY,BOLD,INK,CENTER);
  Part *mi=add(WHEEL,TIME_WHEEL+1,box(x+cw+24,wy,cw,WHEEL_ROW*WHEEL_ROWS));snprintf(mi->text,sizeof(mi->text),"دقیقه: %s",mm);
  y=top+th+8+16;}
 /* The moment, in UTC: today in your city at that time. */
 Date g=from_day(GREGORIAN,today());time_t now=time(NULL);
 time_t at=(time_t)(days_from_civil(g.y,g.m,g.d)*86400LL+note_minutes()*60LL-city_offset(home,now)*60LL);
 static const char *others[]={"London","Paris","Berlin","Istanbul","Dubai","Moscow","New York","Toronto","Los Angeles","Tokyo","Beijing","Sydney"};
 int list[16],n=0;
 for(int k=0;k<2;k++){int c=k?v->clock3:v->clock2;if(c>0&&c<=CITY_COUNT&&&cities[c-1]!=home)list[n++]=c-1;}
 for(int k=0;k<12&&n<12;k++)for(int c=0;c<CITY_COUNT;c++)if(!strcmp(cities[c].en,others[k])&&&cities[c]!=home){bool dup=false;for(int i=0;i<n;i++)if(list[i]==c)dup=true;if(!dup)list[n++]=c;break;}
 card(box(MARGIN,y,CONTENT,n*36));
 for(int i=0;i<n;i++){const City *c=&cities[list[i]];time_t local=at+city_offset(c,at)*60;struct tm t=*gmtime(&local);
  long long day=(long long)(local>=0?local/86400:(local-86399)/86400),base=days_from_civil(g.y,g.m,g.d);
  char raw[32],fa[64],when[64]="";snprintf(raw,sizeof(raw),"%02d:%02d",t.tm_hour,t.tm_min);persian_text(raw,fa,sizeof(fa));
  if(day<base)snprintf(when,sizeof(when),"دیروز");else if(day>base)snprintf(when,sizeof(when),"فردا");
  if(i)rule(y);
  text(box(WIDTH-MARGIN-INSET-200,y,200,36),c->fa,BODY,REGULAR,INK,LEADING);
  text(box(MARGIN+INSET,y,90,36),fa,BODY,BOLD,ACCENT,TRAILING);
  if(*when)text(box(MARGIN+INSET+94,y,60,36),when,CAPTION,REGULAR,MUTED,TRAILING);
  y+=36;}
 text(box(MARGIN,y+8,CONTENT,20),"ساعت دوم و سوم تنظیمات اول می‌آیند. شهرتان را در «موقعیت» عوض کنید.",CAPTION,REGULAR,MUTED,CENTER);
 return y+30;
}
static int distance_section(int y){
 Planner *v=&planner;
 picker_card(&y,0);y+=12;
 text(box(MARGIN+INSET+70,y,CONTENT-2*INSET-70,20),"تا تاریخ",CAPTION,BOLD,MUTED,LEADING);
 edge_link(TODAY_INPUT2,y-4,"امروز");
 y+=24;
 picker_card(&y,1);y+=12;
 int a=v->conv_day,b=v->conv_day2,days=abs(b-a),yy,mm,dd;ymd_between(v->source,a,b,&yy,&mm,&dd);
 char raw[3][160],fa[3][240];
 snprintf(raw[0],sizeof(raw[0]),"%d روز",days);
 if(days%7)snprintf(raw[1],sizeof(raw[1]),"%d هفته و %d روز",days/7,days%7);else snprintf(raw[1],sizeof(raw[1]),"%d هفته",days/7);
 {char *s=raw[2];size_t n=sizeof(raw[2]);s[0]=0;
  int parts[3]={yy,mm,dd};const char *units[3]={"سال","ماه","روز"};int shown=0,last=-1;
  for(int i=0;i<3;i++)if(parts[i])last=i;
  for(int i=0;i<3;i++)if(parts[i]){size_t l=strlen(s);snprintf(s+l,n-l,"%s%d %s",shown?(i==last?" و ":"، "):"",parts[i],units[i]);shown++;}
  if(!shown)snprintf(s,n,"همان روز");}
 for(int i=0;i<3;i++)persian_text(raw[i],fa[i],sizeof(fa[i]));
 /* Working days: from the day after the first to the second, without Fridays and official holidays. */
 char work_fa[120];{int lo=a<b?a:b,hi=a<b?b:a,n=0;for(int j=lo+1;j<=hi&&j<lo+20000;j++)if((j+2)%7!=6&&day_holiday(j)!=1)n++;char r[64];snprintf(r,sizeof(r),"%d روز",n);persian_text(r,work_fa,sizeof(work_fa));}
 static const char *labels[]={"فاصله","به هفته","به سال و ماه"};
 card(box(MARGIN,y,CONTENT,4*ROW));
 for(int i=0;i<3;i++){
  if(i)rule(y);
  text(box(WIDTH-MARGIN-INSET-100,y,100,ROW),labels[i],BODY,REGULAR,MUTED,LEADING);
  text(box(MARGIN+INSET,y,CONTENT-2*INSET-104,ROW),fa[i],BODY,BOLD,i?INK:ACCENT,TRAILING);
  y+=ROW;
 }
 rule(y);text(box(WIDTH-MARGIN-INSET-100,y,100,ROW),"روز کاری",BODY,REGULAR,MUTED,LEADING);
 text(box(MARGIN+INSET,y,CONTENT-2*INSET-104,ROW),work_fa,BODY,BOLD,INK,TRAILING);y+=ROW;
 Part *w=wrapped(MARGIN+INSET,y+8,CONTENT-2*INSET,"روز کاری: بدون جمعه‌ها و تعطیلات رسمی. برای حساب سن، تاریخ تولد را در «از تاریخ» بگذارید.",CAPTION,MUTED);
 return y+8+w->bounds.h+12;
}


/* ---------- the tools: a date moved by days, instalments, Persian text, checking numbers ---------- */
/* 1234567 → "۱,۲۳۴,۵۶۷": a comma keeps the groups in order in a right-to-left line (the Arabic separator would split them) */
static void money_fa(double value,char *out,size_t n){
 long long v=(long long)(value+.5);char raw[40],grouped[80];snprintf(raw,sizeof(raw),"%lld",v<0?-v:v);
 size_t len=strlen(raw),w=0;if(v<0)grouped[w++]='-';
 for(size_t i=0;i<len;i++){if(i&&(len-i)%3==0)grouped[w++]=',';grouped[w++]=raw[i];}
 grouped[w]=0;persian_text(grouped,out,n);
}
/* A row with a label on the right and − value + on the left. */
static void stepper_row(int *y,const char *label,const char *value,int down,int up){
 text(box(WIDTH-MARGIN-INSET-150,*y,150,ROW),label,BODY,REGULAR,INK,LEADING);
 int x=MARGIN+INSET;
 button(down,box(x,*y+8,36,28),"−",PLAIN);
 text(box(x+40,*y,96,ROW),value,BODY,BOLD,INK,CENTER);
 button(up,box(x+140,*y+8,36,28),"+",PLAIN);
 *y+=ROW;
}
/* A label and its value in a card row: "قسط ماهانه … ۹٬۴۰۷٬۶۳۲ تومان". */
static void value_row(int *y,const char *label,const char *value,int role){
 text(box(WIDTH-MARGIN-INSET-170,*y,170,ROW),label,BODY,REGULAR,MUTED,LEADING);
 text(box(MARGIN+INSET,*y,CONTENT-2*INSET-170,ROW),value,BODY,BOLD,role,TRAILING);
 *y+=ROW;
}
static int shift_section(int y){
 Planner *v=&planner;if(v->shift_days<=0)v->shift_days=30;
 {static const char *dirs[]={"بعد","قبل"};segmented(box(MARGIN,y,CONTENT,32),SHIFT_DIR_FIRST,2,dirs,v->shift_back?1:0);}
 y+=44;
 {int top=y;card(box(MARGIN,y,CONTENT,ROW+44));char raw[40],fa[64];snprintf(raw,sizeof(raw),"%d روز",v->shift_days);persian_text(raw,fa,sizeof(fa));
  text(box(MARGIN,y,CONTENT,ROW),fa,TITLE,BOLD,ACCENT,CENTER);
  int w=(CONTENT-2*INSET-3*8)/4;static const char *steps[]={"\u200e−۱۰","\u200e−۱","\u200e+۱","\u200e+۱۰"};   /* the sign before the number, as written */
  for(int k=0;k<4;k++)button(SHIFT_STEP_FIRST+k,box(MARGIN+INSET+k*(w+8),y+ROW,w,32),steps[3-k],PLAIN);   /* left to right: −10 −1 +1 +10 as read, laid out right to left */
  y=top+ROW+44;}
 y+=8;
 {static const char *presets[]={"یک هفته","یک ماه","سه ماه","یک سال"};segmented(box(MARGIN,y,CONTENT,30),SHIFT_PRESET_FIRST,4,presets,-1);}
 y+=44;
 int j=v->conv_day+(v->shift_back?-v->shift_days:v->shift_days);if(!from_day(PERSIAN,j).y)return y;
 int top=y;card(box(MARGIN,y,CONTENT,0));int ci=planner.count-1;y+=INSET;
 char date[128],head[200],buf[RP_TEXT],weekday[64]="";summary(j,0,buf);sscanf(buf,"%63[^\n]",weekday);
 date_label(PERSIAN,j,0,date,sizeof(date));snprintf(head,sizeof(head),"%s، %s",weekday,date);
 text(box(MARGIN+INSET,y,CONTENT-2*INSET,30),head,HEADLINE,SERIF,INK,LEADING);y+=32;
 char g[128],h[128],rel[64],line[320];date_label(GREGORIAN,j,0,g,sizeof(g));date_label(HIJRI,j,0,h,sizeof(h));relative_day(j-today(),rel,sizeof(rel));
 snprintf(line,sizeof(line),"%s ـ %s",g,h);text(box(MARGIN+INSET,y,CONTENT-2*INSET,20),line,FOOTNOTE,REGULAR,MUTED,LEADING);y+=22;
 text(box(MARGIN+INSET,y,CONTENT-2*INSET,20),rel,FOOTNOTE,BOLD,ACCENT,LEADING);y+=22+INSET-6;
 planner.parts[ci].bounds.h=y-top;return y;
}
static int loan_section(int y){
 Planner *v=&planner;if(v->loan_months<=0)v->loan_months=12;
 {static const char *kinds[]={"وام بانکی","قرض‌الحسنه","چهار قسطی"};segmented(box(MARGIN,y,CONTENT,32),LOAN_KIND_FIRST,3,kinds,v->loan_kind);}
 y+=44;
 int top=y;card(box(MARGIN,y,CONTENT,0));int ci=planner.count-1;
 text(box(WIDTH-MARGIN-INSET-80,y,80,ROW),"مبلغ",BODY,REGULAR,INK,LEADING);
 add(TRACK,0,box(MARGIN+INSET,y+6,CONTENT-2*INSET-90,32));
 {Part *f=add(EDIT,LOAN_FIELD,box(MARGIN+INSET+8,y+10,CONTENT-2*INSET-106,24));snprintf(f->text,sizeof(f->text),"به تومان، مثلاً ۵۰۰۰۰۰۰۰");f->align=CENTER;}
 y+=ROW;rule(y);
 char val[64],raw[64];
 if(v->loan_kind<2){
  snprintf(raw,sizeof(raw),"%d ماه",v->loan_months);persian_text(raw,val,sizeof(val));stepper_row(&y,"تعداد قسط",val,LOAN_MONTHS_DOWN,LOAN_MONTHS_UP);rule(y);
  snprintf(raw,sizeof(raw),"%d٪",v->loan_rate);persian_text(raw,val,sizeof(val));stepper_row(&y,"سود سالانه",val,LOAN_RATE_DOWN,LOAN_RATE_UP);
 }else{snprintf(raw,sizeof(raw),"%d٪",v->loan_rate);persian_text(raw,val,sizeof(val));stepper_row(&y,"کارمزد",val,LOAN_RATE_DOWN,LOAN_RATE_UP);}
 planner.parts[ci].bounds.h=y-top;y+=8;
 if(v->loan_kind==2){Part *w=wrapped(MARGIN+INSET,y,CONTENT-2*INSET,"۲۵٪ هنگام خرید و سه قسط ماهانه، مثل اسنپ‌پی، ترب‌پی، و دیجی‌پی. کارمزد هر سرویس و هر خرید فرق دارد. آن را از خود سرویس بپرسید.",CAPTION,MUTED);y+=w->bounds.h+8;}
 else{Part *w=wrapped(MARGIN+INSET,y,CONTENT-2*INSET,v->loan_kind?"قرض‌الحسنه معمولاً ۴٪ کارمزد سالانه دارد.":"سقف سود تسهیلات بانکی ۲۳٪ است. نرخ وام خودتان را از قرارداد ببینید.",CAPTION,MUTED);y+=w->bounds.h+8;}
 char d[40];plain_digits(draft_loan,d,sizeof(d));double amount=0;for(char *q=d;*q;q++)if(*q>='0'&&*q<='9')amount=amount*10+(*q-'0');
 if(amount<=0)return y+8;
 y+=8;top=y;card(box(MARGIN,y,CONTENT,0));ci=planner.count-1;
 char money[80],line[200];int now=today();
 if(v->loan_kind<2){
  double pay=monthly_payment(amount,v->loan_rate,v->loan_months),total=pay*v->loan_months;
  money_fa(pay,money,sizeof(money));snprintf(line,sizeof(line),"%s تومان",money);value_row(&y,"قسط ماهانه",line,ACCENT);rule(y);
  money_fa(total,money,sizeof(money));snprintf(line,sizeof(line),"%s تومان",money);value_row(&y,"جمع بازپرداخت",line,INK);rule(y);
  money_fa(total-amount,money,sizeof(money));snprintf(line,sizeof(line),"%s تومان",money);value_row(&y,"سود کل",line,INK);rule(y);
  Date t=from_day(PERSIAN,now);t.m+=v->loan_months;while(t.m>12){t.m-=12;t.y++;}int last=0;while(t.d&&!(last=to_day(PERSIAN,t)))t.d--;
  date_label(PERSIAN,last,0,line,sizeof(line));value_row(&y,"قسط آخر",line,INK);
 }else{
  double total=amount*(1+v->loan_rate/100.0),part=total/4;
  money_fa(part,money,sizeof(money));snprintf(line,sizeof(line),"%s تومان",money);value_row(&y,"پرداخت امروز",line,ACCENT);rule(y);
  value_row(&y,"هر قسط ماهانه (سه قسط)",line,INK);rule(y);
  money_fa(total,money,sizeof(money));snprintf(line,sizeof(line),"%s تومان",money);value_row(&y,"جمع",line,INK);
 }
 planner.parts[ci].bounds.h=y-top;y+=12;
 button(LOAN_REMIND,box(MARGIN,y,CONTENT,36),"یادآور ماهانهٔ اقساط",TINTED);
 return y+36;
}
static int text_section(int y){
 int top=y;card(box(MARGIN,y,CONTENT,0));int ci=planner.count-1;y+=INSET;
 Part *w=wrapped(MARGIN+INSET,y,CONTENT-2*INSET,"متنی را کپی کنید و یکی از دکمه‌ها را بزنید. متن اصلاح‌شده دوباره کپی می‌شود تا هر جا خواستید بچسبانید.",FOOTNOTE,MUTED);
 y+=w->bounds.h+INSET;planner.parts[ci].bounds.h=y-top;y+=12;
 button(TEXT_CLEAN,box(MARGIN,y,CONTENT,40),"ویرایش متن فارسی",PROMINENT);y+=48;
 w=wrapped(MARGIN+INSET,y,CONTENT-2*INSET,"ی و ک عربی، اعداد عربی، فاصله‌های اضافی، فاصلهٔ پیش از نشانه‌ها، و نیم‌فاصلهٔ «می»، «نمی»، و «ها».",CAPTION,MUTED);y+=w->bounds.h+16;
 int w2=(CONTENT-8)/2;
 button(TEXT_FA,box(WIDTH-MARGIN-w2,y,w2,36),"اعداد به فارسی",PLAIN);
 button(TEXT_EN,box(MARGIN,y,w2,36),"اعداد به انگلیسی",PLAIN);
 return y+36;
}
static int check_section(int y){
 add(TRACK,0,box(MARGIN,y,CONTENT,40));
 {Part *f=add(EDIT,CHECK_FIELD,box(MARGIN+12,y+8,CONTENT-24,24));snprintf(f->text,sizeof(f->text),"کد ملی، شماره کارت، شبا، یا موبایل");f->align=CENTER;}
 y+=52;
 if(draft_check[0]){
  Checked c=check_number(draft_check);
  int top=y;card(box(MARGIN,y,CONTENT,0));int ci=planner.count-1;
  if(!c.known){y+=INSET;Part *w=wrapped(MARGIN+INSET,y,CONTENT-2*INSET,"این را نشناختم. کد ملی ۱۰ رقم، کارت ۱۶ رقم، شبا ۲۴ رقم پس از IR، و موبایل ۱۱ رقم است.",FOOTNOTE,MUTED);y+=w->bounds.h+INSET;}
  else{value_row(&y,c.kind,c.ok?"درست است":"نادرست است",c.ok?ACCENT:RED);
   if(c.detail){rule(y);value_row(&y,!strcmp(c.kind,"موبایل")?"اپراتور":"بانک",c.detail,INK);}}
  planner.parts[ci].bounds.h=y-top;y+=8;
 }
 Part *w=wrapped(MARGIN+INSET,y+4,CONTENT-2*INSET,"همه‌چیز روی همین کامپیوتر بررسی می‌شود و چیزی فرستاده نمی‌شود.",CAPTION,MUTED);
 return y+4+w->bounds.h;
}
/* The tools, in two rows: dates (convert, distance, a date moved by days, age, world time), then the rest. */
static const int tool_row1[]={0,1,4,2,3},tool_row2[]={5,6,7};
static int convert_body(unsigned mask,int y);
enum { TOOL_LIST=196 };   /* the full window's list of tools */
static int convert_page(unsigned mask,int y){
 Planner *v=&planner;if(!v->wide)return convert_body(mask,y);
 int full_width=ui_width,x=full_width-MARGIN-TOOL_LIST,top=y;
 static const char *names[]={"تبدیل تاریخ","فاصلهٔ دو تاریخ","جابه‌جایی تاریخ","چند سالمه؟","ساعت جهانی","اقساط","متن فارسی","اعتبارسنجی"};
 static const int glyphs[]={ICON_CALENDAR,ICON_WEEK,ICON_FORWARD,ICON_STAR,ICON_CLOCK,ICON_TOOLS,ICON_BOLD,ICON_CHECK};
 card(box(x,y,TOOL_LIST,8*40+12));
 for(int k=0;k<8;k++){int mode=k<5?tool_row1[k]:tool_row2[k-5];
  Part *b=button(MODE2_FIRST+k,box(x+6,y+6+k*40,TOOL_LIST-12,38),names[k],SIDE_ROW);b->glyph=glyphs[k];b->on=v->diff_mode==mode;}
 ui_width=full_width-TOOL_LIST-MARGIN;   /* the tool beside the list */
 int end=convert_body(mask,top);ui_width=full_width;
 return end>top+8*40+12?end:top+8*40+12;
}
static int convert_body(unsigned mask,int y){
 Planner *v=&planner;(void)mask;
 if(!v->wide){static const char *dates[]={"تبدیل","فاصله","جابه‌جایی","چند سالمه؟","ساعت جهانی"},*others[]={"اقساط","متن فارسی","اعتبارسنجی"};
  int a=-1,b=-1;for(int k=0;k<5;k++)if(tool_row1[k]==v->diff_mode)a=k;for(int k=0;k<3;k++)if(tool_row2[k]==v->diff_mode)b=k;
  segmented(box(MARGIN,y,CONTENT,32),MODE2_FIRST,5,dates,a);y+=40;
  segmented(box(MARGIN,y,CONTENT,32),MODE2_FIRST+5,3,others,b);
 y+=48;}
 if(v->diff_mode==3)return world_time_section(y);
 if(v->diff_mode==2)return age_section(y);
 if(v->diff_mode==5)return loan_section(y);
 if(v->diff_mode==6)return text_section(y);
 if(v->diff_mode==7)return check_section(y);
 section(&y,v->diff_mode?"تقویم":"تقویم مبدأ");y-=4;
 static const char *cals[]={"شمسی","میلادی","قمری"};
 segmented(box(MARGIN,y,CONTENT,32),SOURCE_FIRST,3,cals,v->source);
 y+=44;
 text(box(MARGIN+INSET+70,y,CONTENT-2*INSET-70,20),v->diff_mode?"از تاریخ":"تاریخ",CAPTION,BOLD,MUTED,LEADING);
 edge_link(TODAY_INPUT,y-4,"امروز");
 y+=24;
 if(v->diff_mode==1)return distance_section(y);
 {int top=y;card(box(MARGIN,y,CONTENT,0));int ci=planner.count-1;y+=8;if(planner.year_grid==1){y+=4;year_grid(&y,0);}else picker(&y,0);y+=8;planner.parts[ci].bounds.h=y-top;}
 y+=12;
 if(v->diff_mode==4)return shift_section(y);
 numeric_date(v->source,v->conv_day,v->date_input);
 char out[RP_TEXT];convert(v->source,v->date_input,out);
 if(!strstr(out,"   ")){
  int top=y;card(box(MARGIN,y,CONTENT,0));int ci=planner.count-1;
  y+=INSET;Part *w=wrapped(MARGIN+INSET,y,CONTENT-2*INSET,out,FOOTNOTE,MUTED);y+=w->bounds.h+INSET;
  planner.parts[ci].bounds.h=y-top;return y;
 }
 int rows=1;for(char *s=out;(s=strstr(s,"   "));s+=3)rows++;
 card(box(MARGIN,y,CONTENT,rows*ROW));
 /* The weekday is the same in every calendar, so it is shown once. */
 char weekday[64]="";{char buf[RP_TEXT];summary(parse_date(v->source,v->date_input),0,buf);sscanf(buf,"%63[^\n]",weekday);}
 text(box(WIDTH-MARGIN-INSET-80,y,80,ROW),"روز هفته",BODY,REGULAR,MUTED,LEADING);
 text(box(MARGIN+INSET,y,CONTENT-2*INSET-90,ROW),weekday,BODY,BOLD,ACCENT,TRAILING);
 y+=ROW;
 int k=1;
 for(char *line=strtok(out,"\n");line;line=strtok(NULL,"\n")){
  char *val=strstr(line,"   ");if(!val)continue;*val=0;val+=3;
  if(k)rule(y);
  text(box(WIDTH-MARGIN-INSET-80,y,80,ROW),line,BODY,REGULAR,MUTED,LEADING);
  text(box(MARGIN+INSET,y,CONTENT-2*INSET-90,ROW),val,BODY,BOLD,INK,TRAILING);
  y+=ROW;k++;
 }
 return y;
}

/* The version found, without "v", in Persian digits. */
static void update_version(char *out,size_t n){
 char raw[48];snprintf(raw,sizeof(raw),"%s",planner.update_tag[0]=='v'?planner.update_tag+1:planner.update_tag);persian_text(raw,out,n);
}
static void update_status(char *out,size_t n){
 char raw[160];
 switch(planner.update_state){
  case 1:snprintf(raw,sizeof(raw),"در حال بررسی…");break;
  case 3:snprintf(raw,sizeof(raw),"بررسی انجام نشد. اتصال اینترنت را ببینید.");break;
  case 4:snprintf(raw,sizeof(raw),"در حال دریافت… %d٪",planner.update_progress);break;
  case 5:snprintf(raw,sizeof(raw),"دریافت انجام نشد. دوباره امتحان کنید.");break;
  case 6:snprintf(raw,sizeof(raw),"نصب‌کننده باز شد.");break;
  default:if(planner.update_tag[0]){char v[48];snprintf(v,sizeof(v),"%s",planner.update_tag[0]=='v'?planner.update_tag+1:planner.update_tag);snprintf(raw,sizeof(raw),"نسخهٔ %s آماده است.",v);}
   else snprintf(raw,sizeof(raw),planner.update_state==2?"روزپاد به‌روز است (نسخهٔ %s).":"نسخهٔ فعلی: %s",RP_VERSION);
 }
 persian_text(raw,out,n);
}
static int general_page(unsigned mask,int y){
 Planner *v=&planner;(void)mask;
 section(&y,"ظاهر");
 card(box(MARGIN,y,CONTENT,3*(ROW+4)+2*ROW));
 nav_value_row(&y,OPEN_THEMES,"تم برنامه",theme_names[v->theme]);rule(y);
 text(box(WIDTH-MARGIN-INSET-140,y,140,ROW+4),"حالت نمایش",BODY,REGULAR,INK,LEADING);
 segmented(box(MARGIN+INSET-6,y+8,170,30),THEME_FIRST,3,appearances,v->appearance);
 y+=ROW+4;rule(y);
 static const char *opacity[]={"۱۰۰٪","۹۰٪","۸۰٪","۷۰٪"};
 text(box(WIDTH-MARGIN-INSET-140,y,140,ROW+4),"شفافیت تقویم",BODY,REGULAR,INK,LEADING);
 segmented(box(MARGIN+INSET-6,y+8,170,30),BOARD_ALPHA_FIRST,4,opacity,v->board_alpha);
 y+=ROW+4;rule(y);
 text(box(WIDTH-MARGIN-INSET-140,y,140,ROW+4),"شفافیت کارت شناور",BODY,REGULAR,INK,LEADING);
 segmented(box(MARGIN+INSET-6,y+8,170,30),HOVER_ALPHA_FIRST,4,opacity,v->hover_alpha);
 y+=ROW+4;rule(y);
 switch_row(&y,MOTION_SWITCH,v->reduce_motion?"پس‌زمینهٔ متحرک (کاهش حرکت سیستم روشن است)":"پس‌زمینهٔ متحرک",!v->still&&!v->reduce_motion,!v->reduce_motion);
 y+=16;
 section(&y,"سیستم");
 card(box(MARGIN,y,CONTENT,4*ROW));
 switch_row(&y,LOGIN_SWITCH,"اجرا هنگام ورود به سیستم",v->login,true);rule(y);
 switch_row(&y,OUTSIDE_SWITCH,"بستن تقویم با کلیک بیرون از آن",v->close_outside,true);rule(y);
 switch_row(&y,ALERT_SWITCH,"اعلان ۱۰ دقیقه پیش از قرار",v->alert,true);rule(y);
#ifdef __APPLE__
 switch_row(&y,HOTKEY_SWITCH,"باز کردن تقویم با \u202a⌃⌥R\u202c",!v->no_hotkey,true);
#else
 switch_row(&y,HOTKEY_SWITCH,HOTKEY_LABEL,!v->no_hotkey,true);
#endif
 {Part *w=wrapped(MARGIN+INSET,y+4,CONTENT-2*INSET,   /* the shortcuts inside the calendar */
#ifdef __APPLE__
  "میانبرها: \u202a⌘\u00a0+\u00a01\u202c تا \u202a⌘\u00a0+\u00a06\u202c تب‌ها، \u202a⌘\u00a0+\u00a0,\u202c تنظیمات، \u202a⌘\u00a0+\u00a0F\u202c جست‌وجو، \u202a⌘\u00a0+\u00a0T\u202c امروز، و \u202a⌘\u00a0+\u00a0N\u202c یادداشت تازه. پنجرهٔ کامل با \u202a⌃⌥⇧R\u202c باز می‌شود.",
#else
  "میانبرها: Ctrl\u00a0+\u00a01 تا Ctrl\u00a0+\u00a06 تب‌ها، Ctrl\u00a0+\u00a0,\u200e تنظیمات، Ctrl\u00a0+\u00a0F جست‌وجو، Ctrl\u00a0+\u00a0T امروز، و Ctrl\u00a0+\u00a0N یادداشت تازه. پنجرهٔ کامل با Ctrl\u00a0+\u00a0Alt\u00a0+\u00a0Shift\u00a0+\u00a0R باز می‌شود.",
#endif
  CAPTION,MUTED);y+=w->bounds.h+8;}
#ifdef __APPLE__
 y+=8;section(&y,"منوبار");   /* beside the menu bar icon */
 card(box(MARGIN,y,CONTENT,ROW));
 {static const char *extras[]={"هیچ","ساعت دوم","اذان بعدی"};text(box(WIDTH-MARGIN-INSET-120,y,120,ROW),"کنار آیکون",BODY,REGULAR,INK,LEADING);
  segmented(box(MARGIN+INSET-6,y+7,230,30),BAR_FIRST,3,extras,v->bar_extra);y+=ROW;}
#endif
 y+=16;
 section(&y,"ساعت");
 card(box(MARGIN,y,CONTENT,3*ROW));
 switch_row(&y,CLOCK_SWITCH,"نمایش ساعت‌ها در تقویم و کارت شناور",!v->no_clocks,true);rule(y);
 for(int k=0;k<2;k++){int c=k?v->clock3:v->clock2;
  nav_value_row(&y,k?OPEN_CLOCK3:OPEN_CLOCK2,k?"ساعت سوم":"ساعت دوم",c>0&&c<=CITY_COUNT?cities[c-1].fa:"انتخاب نشده");if(!k)rule(y);}
 {char note[300];snprintf(note,sizeof(note),"ساعت اول، ساعت شهر شما (%s) است. آن را در «موقعیت» عوض کنید.",home_city()->fa);
  Part *w=wrapped(MARGIN+INSET,y+4,CONTENT-2*INSET,note,CAPTION,MUTED);y+=w->bounds.h+8;}
 y+=12;
 section(&y,"تقویم و رویداد");
 card(box(MARGIN,y,CONTENT,3*ROW));
 nav_row(&y,OPEN_CALENDARS,"تقویم‌ها و نام ماه‌ها");rule(y);
 nav_row(&y,OPEN_EVENTS,"رویدادها و تقویم‌های شخصی");rule(y);
 nav_row(&y,OPEN_FUN,"دنیای سرگرمی");
 y+=16;
 section(&y,"موقعیت");
 card(box(MARGIN,y,CONTENT,2*ROW));
 nav_value_row(&y,OPEN_LOCATION,"شهر شما",home_city()->fa);rule(y);
 nav_value_row(&y,OPEN_PRAYER,"اوقات شرعی",current_city()->fa);
 y+=16;
 section(&y,"ویجت و آب‌وهوا");
 card(box(MARGIN,y,CONTENT,5*ROW));
 switch_row(&y,WIDGET_SWITCH,"تقویم ماه روی دسکتاپ",v->widget&1,true);rule(y);
 switch_row(&y,WIDGET2_SWITCH,"امروز و آب‌وهوا روی دسکتاپ",v->widget&2,true);rule(y);
 switch_row(&y,WIDGET3_SWITCH,"اوقات شرعی روی دسکتاپ",v->widget&4,true);rule(y);
 switch_row(&y,WEATHER_SWITCH,"آب‌وهوای شهر شما",!v->no_weather,true);rule(y);
 switch_row(&y,WEATHER_ALERT_SWITCH,"اعلان باران، برف، یخبندان، و هوای ناسالم",!v->no_weather&&!v->no_weather_alert,!v->no_weather);
 {char note[300],raw[300];
  if(v->no_weather)snprintf(note,sizeof(note),"خاموش است. چیزی فرستاده نمی‌شود.");
  else if(weather.ok&&weather.city==v->city){char t[32];degrees(weather.temp,t,sizeof(t));snprintf(raw,sizeof(raw),"اکنون در %s: %s %s ـ از Open-Meteo.com. فقط مختصات شهر فرستاده می‌شود.",home_city()->fa,t,weather_words(weather.code));persian_text(raw,note,sizeof(note));}
  else snprintf(note,sizeof(note),"در حال دریافت از Open-Meteo.com. فقط مختصات شهر فرستاده می‌شود.");
  if(!v->no_weather&&air_from_waqi()){size_t n=strlen(note);snprintf(note+n,sizeof(note)-n," کیفیت هوا از نزدیک‌ترین ایستگاه سنجش، از WAQI (aqicn.org).");}
  Part *w=wrapped(MARGIN+INSET,y+4,CONTENT-2*INSET,note,CAPTION,MUTED);y+=w->bounds.h+8;}
 y+=8;
#ifdef __APPLE__
 {Part *w=wrapped(MARGIN+INSET,y,CONTENT-2*INSET,"ویجت‌های مک: روی دسکتاپ راست‌کلیک کنید، «ویرایش ویجت‌ها» را بزنید، و «روزپاد» را پیدا کنید.",CAPTION,MUTED);y+=w->bounds.h+12;}   /* the widget gallery's widgets (mac/widgets) */
#endif
 section(&y,"همگام‌سازی");
 card(box(MARGIN,y,CONTENT,ROW));
 switch_row(&y,SYNC_SWITCH,"یادآورها و یادداشت‌ها در فضای ابری",v->sync_on,true);
 {char note[700];
  if(v->sync_on&&v->sync_path[0])snprintf(note,sizeof(note),"%s%s%s",v->sync_path,v->sync_state[0]?" ـ ":"",v->sync_state);
  else snprintf(note,sizeof(note),"روشن کنید تا یادآورها و یادداشت‌ها در iCloud Drive یا OneDrive ذخیره و بین ویندوز و مک یکی شوند.");
  Part *w=wrapped(MARGIN+INSET,y+4,CONTENT-2*INSET-120,note,CAPTION,MUTED);
  if(v->sync_on)edge_link(SYNC_FOLDER,y+2,"انتخاب پوشه");y+=w->bounds.h+12;}
 y+=8;
 section(&y,"به‌روزرسانی");
 card(box(MARGIN,y,CONTENT,ROW));
 switch_row(&y,UPDATE_SWITCH,"بررسی خودکار نسخهٔ تازه",!v->no_update_check,true);
 {char status[300];update_status(status,sizeof(status));
  text(box(MARGIN+INSET+120,y+6,CONTENT-2*INSET-120,20),status,CAPTION,REGULAR,v->update_state==3||v->update_state==5?RED:MUTED,LEADING);
  edge_link(CHECK_UPDATE,y+2,v->update_state==1?"در حال بررسی…":"بررسی الآن");y+=34;}
 if(v->update_tag[0]){
  char label[160],fa[64];update_version(fa,sizeof(fa));
  snprintf(label,sizeof(label),v->update_state==4?"در حال دریافت…":"دریافت و نصب نسخهٔ %s",fa);
  button(INSTALL_UPDATE,box(MARGIN,y,CONTENT,40),label,PROMINENT);y+=44;
  button(GET_UPDATE,box(MARGIN,y,CONTENT,24),"تغییرات این نسخه",LINK);y+=26;
 }
 y+=16;
 {Part *q=button(QUIT_APP,box(MARGIN,y,CONTENT,40),"خروج از روزپاد",DANGER);q->bold=true;}
 y+=48;
 button(OPEN_SOURCES,box(MARGIN,y,CONTENT,22),"منابع داده و مجوزها",LINK);
 text(box(MARGIN,y+26,CONTENT,20),"روزپاد ـ نسخهٔ " RP_VERSION_FA,CAPTION,BOLD,MUTED,CENTER);
 text(box(MARGIN,y+46,CONTENT,20),RP_COPYRIGHT,CAPTION,REGULAR,MUTED,CENTER);
 text(box(MARGIN,y+66,CONTENT,20),"این نرم‌افزار آزاد است و تحت مجوز GPL نسخهٔ ۳ منتشر می‌شود.",CAPTION,REGULAR,FAINT,CENTER);
 return y+88;
}

static int calendars_page(unsigned mask,int y){
 static const struct {const char *title;int count;int options[3];} groups[]={
  {"نمایش تاریخ",3,{0,1,2}},{"نام ماه‌ها",2,{11,12}},{"تعطیلات",1,{7}},{"آسمان",1,{13}}};
 for(int g=0;g<4;g++){
  section(&y,groups[g].title);
  card(box(MARGIN,y,CONTENT,groups[g].count*ROW));
  for(int k=0;k<groups[g].count;k++){
   int i=groups[g].options[k];if(k)rule(y);
   /* Option 13 is a "hide" bit, so its switch shows the inverse. */
   switch_row(&y,OPTION_FIRST+i,setting_names[i],i==13?!((mask>>i)&1):(mask>>i)&1,true);
  }
  y+=16;
 }
 return y-16;
}

static int events_page(unsigned mask,int y){
 bool on=(mask&8)!=0;
 card(box(MARGIN,y,CONTENT,ROW));
 switch_row(&y,OPTION_FIRST+3,setting_names[3],on,true);
 y+=16;
 section(&y,"دسته‌ها");
 static const int options[]={8,4,5,6,9,10};
 card(box(MARGIN,y,CONTENT,6*ROW));
 for(int k=0;k<6;k++){int i=options[k];if(k)rule(y);switch_row(&y,OPTION_FIRST+i,setting_names[i],(mask>>i)&1,on);}
 y+=16;
 section(&y,"تقویم شخصی");
 card(box(MARGIN,y,CONTENT,ROW));
 nav_row(&y,OPEN_FEEDS,"اتصال Google Calendar یا iCal");
 text(box(MARGIN+INSET,y+6,CONTENT-2*INSET,20),feed_status(),CAPTION,REGULAR,MUTED,LEADING);
 return y+28;
}

/* Release dates of games, films, series and albums, from a list built daily on GitHub. */
static int fun_page(unsigned mask,int y){
 Planner *v=&planner;
 Part *intro=wrapped(MARGIN+4,y,CONTENT-8,"تاریخ انتشار آثار مهم و رویدادهای بزرگ جهان، در کارت هر روز و در جست‌وجو. فهرست هر روز به‌روز می‌شود و تأخیرها هم در آن می‌آید. رویدادی که هنوز اعلام نشده با «تاریخ تقریبی» مشخص است. برای دریافت، اینترنت لازم است و پس از آن بدون اینترنت هم دیده می‌شود.",FOOTNOTE,MUTED);
 y+=intro->bounds.h+14;
 section(&y,"تاریخ انتشار");
 card(box(MARGIN,y,CONTENT,4*ROW));
 for(int c=0;c<4;c++){if(c)rule(y);switch_row(&y,OPTION_FIRST+14+c,fun_names[c],(mask>>(14+c))&1,true);}
 y+=14;section(&y,"رویدادها");
 card(box(MARGIN,y,CONTENT,3*ROW));
 for(int c=4;c<FUN_KINDS;c++){if(c>4)rule(y);switch_row(&y,OPTION_FIRST+14+c,fun_names[c],(mask>>(14+c))&1,true);}
 char status[200],raw[160];
 if(!(mask&FUN_ALL))snprintf(status,sizeof(status),"همهٔ دسته‌ها خاموش است.");
 else if(v->fun_busy)snprintf(status,sizeof(status),"در حال دریافت فهرست…");
 else if(!entertainment_count())snprintf(status,sizeof(status),v->fun_failed?"دریافت فهرست ناموفق بود. اتصال اینترنت را بررسی کنید.":"فهرست هنوز دریافت نشده است.");
 else{time_t t=(time_t)v->fun_time;char when[128]="";
  if(t){date_label(PERSIAN,today()-(int)((time(NULL)-t)/86400),0,when,sizeof(when));}
  snprintf(raw,sizeof(raw),"%d اثر در فهرست%s%s%s",entertainment_count(),*when?" ـ دریافت: ":"",when,v->fun_failed?" ـ آخرین تلاش ناموفق بود":"");persian_text(raw,status,sizeof(status));}
 text(box(MARGIN+INSET+90,y+6,CONTENT-2*INSET-90,20),status,CAPTION,REGULAR,MUTED,LEADING);
 if(mask&FUN_ALL)edge_link(FUN_REFRESH,y+2,"به‌روزرسانی");
 y+=34;
 if((mask&FUN_ALL)&&entertainment_count()){
  static char list[RP_TEXT];entertainment_upcoming(mask,today(),5,list);
  if(*list){
   section(&y,"به‌زودی");
   int rows=0;for(char *s=list;*s;s++)if(*s=='\n')rows++;
   card(box(MARGIN,y,CONTENT,rows*54));int k=0;
   for(char *line=strtok(list,"\n");line;line=strtok(NULL,"\n"),k++){
    int j=0,cat=0,flags=0,at=0;if(sscanf(line,"%d\t%d\t%d\t%n",&j,&cat,&flags,&at)<3||!at)continue;
    if(k)rule(y);
    char date[128],when[400],rawd[400],status[160];date_label(PERSIAN,j,0,date,sizeof(date));entertainment_status(flags,status,sizeof(status));
    snprintf(rawd,sizeof(rawd),"%s ـ %s%s",fun_labels[cat<0||cat>=FUN_KINDS?0:cat],date,status);persian_text(rawd,when,sizeof(when));
    text(box(MARGIN+INSET,y+6,CONTENT-2*INSET,24),line+at,BODY,REGULAR,INK,LEADING);
    text(box(MARGIN+INSET,y+30,CONTENT-2*INSET,18),when,CAPTION,REGULAR,MUTED,LEADING);
    y+=54;
   }
   y+=4;
  }
 }
 y+=10;
 text(box(MARGIN,y,CONTENT,18),"داده‌ها از TMDB، IGDB، و Wikidata",CAPTION,REGULAR,FAINT,CENTER);
 text(box(MARGIN,y+20,CONTENT,18),"This product uses the TMDB API but is not",CAPTION,REGULAR,FAINT,CENTER);
 text(box(MARGIN,y+38,CONTENT,18),"endorsed or certified by TMDB",CAPTION,REGULAR,FAINT,CENTER);
 return y+60;
}

/* ---------- first-run setup ---------- */
/* Shown once, in the board, when RoozPod first starts: a welcome in the
   manner of Apple's, then a few pages of the choices that matter most. Each
   switch is the same one as in Settings and takes effect at once. */
enum { ONBOARD_STEPS=7 };
static void step_title(int *y,const char *title,const char *subtitle){
 text(box(MARGIN,*y,CONTENT,34),title,LARGE,SERIF,INK,CENTER);*y+=38;
 Part *s=wrapped(MARGIN+12,*y,CONTENT-24,subtitle,FOOTNOTE,MUTED);s->align=CENTER;*y+=s->bounds.h+16;
}
static void feature(int *y,int glyph,const char *title,const char *detail){
 Part *t=add(TILE,0,box(WIDTH-MARGIN-44,*y+2,40,40));t->glyph=glyph;
 text(box(MARGIN,*y,CONTENT-56,22),title,BODY,BOLD,INK,LEADING);
 Part *d=wrapped(MARGIN,*y+22,CONTENT-56,detail,FOOTNOTE,MUTED);
 *y+=22+d->bounds.h+14;
}
static int onboard_page(unsigned mask,int y){
 Planner *v=&planner;int step=v->onboard_step;if(step<0||step>=ONBOARD_STEPS)step=v->onboard_step=0;
 Part *dots=add(DOTS,0,box(MARGIN,y+4,CONTENT,6));dots->flags=ONBOARD_STEPS;dots->role=step;
 if(step>0&&step<ONBOARD_STEPS-1)button(ONB_SKIP,box(MARGIN-6,y-6,70,26),"رد شدن",LINK);
 y+=30;
 if(step==0){
  char number[32];day_two_digits(today(),number);
  Part *tile=add(TILE,0,box(WIDTH/2-40,y,80,80));snprintf(tile->text,sizeof(tile->text),"%s",number);tile->size=HERO-6;
  y+=96;
  step_title(&y,"به روزپاد خوش آمدید","تقویم فارسی، همیشه کنار ساعت سیستم.");
  y+=4;
  feature(&y,ICON_CALENDAR,"سه تقویم در یک نگاه","شمسی، میلادی، و قمری، با رویدادها و تعطیلات رسمی.");
  feature(&y,ICON_MOON,"اوقات شرعی و آسمان","اذان به وقت شهر شما، ماه و خورشید، و برج‌ها.");
  feature(&y,ICON_CLOCK,"یادآور و تبدیل تاریخ","یادآور با هشدار زودتر، تبدیل و فاصلهٔ تاریخ‌ها، و حساب سن.");
  feature(&y,ICON_STAR,"دنیای سرگرمی","بازی، فیلم، سریال، و آلبوم. رویدادهای اپل و گیمینگ، جشنواره‌ها، و مسابقات بزرگ.");
  y+=6;
  button(ONB_NEXT,box(MARGIN,y,CONTENT,44),"شروع راه‌اندازی",PROMINENT);y+=52;
  text(box(MARGIN,y,CONTENT,18),"کمتر از یک دقیقه زمان می‌برد. می‌توانید همه را بعداً در تنظیمات هم تغییر دهید.",CAPTION,REGULAR,MUTED,CENTER);
  return y+22;
 }
 if(step==1){
  step_title(&y,"تقویم‌ها و ظاهر","کدام تاریخ‌ها در کارت روز دیده شوند و روزپاد چه رنگی داشته باشد.");
  section(&y,"تاریخ‌ها");
  card(box(MARGIN,y,CONTENT,3*ROW));
  for(int i=0;i<3;i++){if(i)rule(y);switch_row(&y,OPTION_FIRST+i,setting_names[i],(mask>>i)&1,true);}
  y+=14;section(&y,"نام ماه‌ها");
  card(box(MARGIN,y,CONTENT,2*ROW));
  switch_row(&y,OPTION_FIRST+11,setting_names[11],(mask>>11)&1,true);rule(y);
  switch_row(&y,OPTION_FIRST+12,setting_names[12],(mask>>12)&1,true);
  y+=14;section(&y,"ظاهر");
  card(box(MARGIN,y,CONTENT,ROW+4));
  text(box(WIDTH-MARGIN-INSET-120,y,120,ROW+4),"حالت نمایش",BODY,REGULAR,INK,LEADING);
  segmented(box(MARGIN+INSET-6,y+8,170,30),THEME_FIRST,3,appearances,v->appearance);
  y+=ROW+4;
  y+=10;card(box(MARGIN,y,CONTENT,ROW));
  nav_value_row(&y,OPEN_THEMES,"تم برنامه",theme_names[v->theme]);
 }else if(step==2){
  step_title(&y,"رویدادها","کدام رویدادها در کارت روز و جست‌وجو نمایش داده شوند.");
  bool on=(mask&8)!=0;
  card(box(MARGIN,y,CONTENT,ROW));switch_row(&y,OPTION_FIRST+3,setting_names[3],on,true);
  y+=14;
  static const int options[]={4,5,6,9,10,8,7};
  card(box(MARGIN,y,CONTENT,7*ROW));
  for(int k=0;k<7;k++){int i=options[k];if(k)rule(y);switch_row(&y,OPTION_FIRST+i,setting_names[i],(mask>>i)&1,i==7||on);}
 }else if(step==3){
  step_title(&y,"اوقات شرعی و آسمان","اوقات به وقت محلی شهری که انتخاب می‌کنید حساب می‌شود.");
  card(box(MARGIN,y,CONTENT,2*ROW));
  switch_row(&y,PRAYER_SWITCH,"نمایش اوقات شرعی",!v->prayer_off,true);rule(y);
  switch_row(&y,AZAN_SWITCH,"اعلان بی‌صدا هنگام اذان",v->azan,!v->prayer_off);
  y+=14;section(&y,"شهر");
  card(box(MARGIN,y,CONTENT,ROW));
  nav_value_row(&y,OPEN_LOCATION,"شهر شما",home_city()->fa);
  y+=14;section(&y,"آسمان");
  card(box(MARGIN,y,CONTENT,ROW));
  switch_row(&y,OPTION_FIRST+13,setting_names[13],!((mask>>13)&1),true);
 }else if(step==4){
  step_title(&y,"دنیای سرگرمی","انتشار آثار مهم، رویدادهای فناوری، جشنواره‌ها، و مسابقات بزرگ. فهرست از اینترنت دریافت و برای استفادهٔ بدون اینترنت نگه داشته می‌شود.");
  card(box(MARGIN,y,CONTENT,4*ROW));
  for(int c=0;c<4;c++){if(c)rule(y);switch_row(&y,OPTION_FIRST+14+c,fun_names[c],(mask>>(14+c))&1,true);}
  y+=12;card(box(MARGIN,y,CONTENT,3*ROW));
  for(int c=4;c<FUN_KINDS;c++){if(c>4)rule(y);switch_row(&y,OPTION_FIRST+14+c,fun_names[c],(mask>>(14+c))&1,true);}
  y+=8;text(box(MARGIN,y,CONTENT,18),"داده‌ها از TMDB، IGDB، و Wikidata",CAPTION,REGULAR,FAINT,CENTER);y+=18;
 }else if(step==5){
  step_title(&y,"سیستم و تقویم‌های شخصی","رفتار روزپاد روی این کامپیوتر.");
  card(box(MARGIN,y,CONTENT,4*ROW));
  switch_row(&y,LOGIN_SWITCH,"اجرا هنگام ورود به سیستم",v->login,true);rule(y);
#ifdef __APPLE__
  switch_row(&y,HOTKEY_SWITCH,"باز کردن تقویم با \u202a⌃⌥R\u202c",!v->no_hotkey,true);rule(y);
#else
  switch_row(&y,HOTKEY_SWITCH,HOTKEY_LABEL,!v->no_hotkey,true);rule(y);
#endif
  switch_row(&y,ALERT_SWITCH,"اعلان ۱۰ دقیقه پیش از قرار",v->alert,true);rule(y);
  switch_row(&y,UPDATE_SWITCH,"بررسی خودکار نسخهٔ تازه",!v->no_update_check,true);
  y+=14;section(&y,"تقویم‌های شخصی");
  card(box(MARGIN,y,CONTENT,ROW));
  nav_row(&y,OPEN_FEEDS,"اتصال Google Calendar یا iCal");
  text(box(MARGIN+INSET,y+4,CONTENT-2*INSET,18),feed_status(),CAPTION,REGULAR,MUTED,LEADING);y+=22;
 }else{
  y+=10;
  Part *tile=add(TILE,0,box(WIDTH/2-40,y,80,80));tile->glyph=ICON_CHECK;y+=96;
  step_title(&y,"همه چیز آماده است","روزپاد کنار ساعت سیستم منتظر شماست.");
  feature(&y,ICON_CALENDAR,"کلیک روی آیکون","تقویم، جست‌وجو، یادآور، و تبدیل تاریخ باز می‌شود.");
  feature(&y,ICON_CLOCK,"نگه داشتن نشانگر روی آیکون","پس از دو ثانیه، کارت امروز نمایش داده می‌شود.");
  feature(&y,ICON_GEAR,"تنظیمات","هر انتخاب این راه‌اندازی را از چرخ‌دندهٔ بالای تقویم می‌توانید تغییر دهید.");
  button(ONB_FINISH,box(MARGIN,y+4,CONTENT,44),"شروع استفاده",PROMINENT);
  return y+52;
 }
 y+=20;
 button(ONB_NEXT,box(MARGIN,y,CONTENT,44),"ادامه",PROMINENT);y+=50;
 button(ONB_BACK,box(MARGIN,y,CONTENT,26),"مرحلهٔ قبل",LINK);
 return y+28;
}

/* ---------- themes ---------- */
static const char *theme_notes[THEME_COUNT]={
 "حال‌وهوای برنامه با هر فصل تغییر می‌کند: سبز و صورتی در بهار، طلایی در تابستان، نارنجی در پاییز، و آبی در زمستان. دو هالهٔ رنگ آرام روی صفحه جابه‌جا می‌شوند.",
 "سفید و مشکی خاص با قرمز تیره، بی‌گرادیان و بی‌سایه. شبکه‌ای از نقطه‌های ریز که دو موج آرام از رویشان می‌گذرد.",
 "شیشهٔ مات و شفاف روی ابرهای رنگی آبی، بنفش، صورتی، و سبز که زیر دانهٔ فیلم شناورند، با لبه‌های درخشان.",
 "با الهام از «شب پرستارهٔ» ونگوگ: آسمان چرخان از ضربه‌های قلم، ستاره‌هایی که نفس می‌کشند و چشمک می‌زنند، و گاهی یک شهاب. روزها حلقه‌های نور خورشید و وزش باد در گندمزار.",
 "با الهام از آسمان انیمه‌های استودیو گیبلی: ابرهای پنبه‌ای که می‌گذرند و نور خورشید که از لای برگ‌ها روی تپه‌ها می‌افتد. شب‌ها شفق قطبی و کرم‌های شب‌تاب.",
 "با الهام از بازی ویدئویی NieR: Automata. خاکی و قهوه‌ای، شبکهٔ ظریف با پرتوهایی که روی خط‌هایش می‌دوند، ابرهای پیکسلی، و نشانه‌های گوشه.",
 "غروب رترو: خورشید راه‌راه و کف شبکه‌ای نئونی که به سمت شما حرکت می‌کند، نرم و مه‌آلود، در رنگ‌های صورتی و بنفش.",
 "با رنگ‌های غروب وایس سیتی و GTA VI: لکه‌های نور صورتی، هلویی، و طلایی که مثل آفتابِ لای برگ‌ها آرام بزرگ و کم‌رنگ می‌شوند. روزها روی آسمان پاستلی، شب‌ها روی آسمان بنفش."};
static int themes_page(unsigned mask,int y){
 Planner *v=&planner;(void)mask;
 /* The chosen theme, described. */
 {int top=y;card(box(MARGIN,y,CONTENT,0));int ci=planner.count-1;y+=12;
  text(box(MARGIN+INSET,y,CONTENT-2*INSET,28),theme_names[v->theme],TITLE,SERIF,INK,LEADING);y+=32;
  Part *d=wrapped(MARGIN+INSET,y,CONTENT-2*INSET,theme_notes[v->theme],FOOTNOTE,MUTED);y+=d->bounds.h+12;
  planner.parts[ci].bounds.h=y-top;}
 y+=16;
 /* Every theme as a small window: its own backdrop and a panel, light or dark as the system is. */
 int cw=(CONTENT-12)/2,th=96;
 /* Quiet themes first, then the pictures. */
 static const int order[THEME_COUNT]={THEME_SEASON,THEME_MINIMAL,THEME_YORHA,THEME_GLASS,THEME_STARRY,THEME_MEADOW,THEME_NEON,THEME_VICE};
 for(int n=0;n<THEME_COUNT;n++){int t=order[n];
  int x=n%2==0?WIDTH-MARGIN-cw:MARGIN,ty=y+(n/2)*(th+40);
  Part *pic=add(THUMB,0,box(x,ty,cw,th));pic->glyph=t;pic->on=t==v->theme;
  text(box(x,ty+th+6,cw,22),theme_names[t],FOOTNOTE,BOLD,t==v->theme?ACCENT:INK,CENTER);
  Part *hit=button(THEME_FIRST_ID+t,box(x,ty,cw,th+28),theme_names[t],NAV_ROW);hit->style=99;hit->on=t==v->theme;
 }
 return y+((THEME_COUNT+1)/2)*(th+40);
}

static int prayer_page(unsigned mask,int y){
 Planner *v=&planner;(void)mask;
 card(box(MARGIN,y,CONTENT,2*ROW));
 switch_row(&y,PRAYER_SWITCH,"نمایش اوقات شرعی",!v->prayer_off,true);rule(y);
 switch_row(&y,AZAN_SWITCH,"اعلان بی‌صدا هنگام اذان",v->azan,!v->prayer_off);
 y+=16;
 section(&y,"شهر اوقات شرعی");
 card(box(MARGIN,y,CONTENT,ROW));
 nav_value_row(&y,OPEN_CITIES,"شهر",v->prayer_city?current_city()->fa:"همان شهر شما");
 y+=16;
 section(&y,"قبله");card(box(MARGIN,y,CONTENT,132));add(QIBLA,0,box(MARGIN+INSET,y+6,CONTENT-2*INSET,120));y+=132+16;
 section(&y,"روش محاسبه");
 card(box(MARGIN,y,CONTENT,METHOD_COUNT*ROW));
 for(int i=0;i<METHOD_COUNT;i++){
  if(i)rule(y);
  Part *p=button(METHOD_FIRST+i,box(MARGIN,y,CONTENT,ROW),prayer_methods[i].name,NAV_ROW);p->size=BODY;p->align=LEADING;
  p->on=i==v->method;p->glyph=1;   /* a radio row: check mark instead of a chevron */
  y+=ROW;
 }
 y+=16;
 if(!prayer_methods[v->method%METHOD_COUNT].shia){
  section(&y,"وقت عصر");
  static const char *asr[]={"شافعی، مالکی، حنبلی","حنفی"};
  segmented(box(MARGIN,y,CONTENT,32),ASR_FIRST,2,asr,v->asr);
  y+=48;
 }
 Part *w=wrapped(MARGIN+INSET,y,CONTENT-2*INSET,"اوقات به وقت محلی همان شهر و با احتساب ساعت تابستانی است. روش‌های شیعه سه وقت اذان و نیمه‌شب شرعی، و روش‌های اهل سنت پنج وقت نماز را نشان می‌دهند.",CAPTION,MUTED);
 return y+w->bounds.h+8;
}
static int cities_page(unsigned mask,int y){
 Planner *v=&planner;(void)mask;
 Part *well=add(TRACK,0,box(MARGIN,y,CONTENT,36));well->glyph=ICON_SEARCH;
 Part *f=add(EDIT,CITY_FIELD,box(MARGIN+12,y+6,CONTENT-48,24));snprintf(f->text,sizeof(f->text),"نام شهر به فارسی یا انگلیسی");
 y+=48;
 int shown=0,top=y;card(box(MARGIN,y,CONTENT,0));int ci=planner.count-1;
 int picked=v->city_pick==2?v->clock2-1:v->city_pick==3?v->clock3-1:v->city_pick==4?v->prayer_city-1:v->city;
 if(v->city_pick>=2&&!v->city_query[0]){char same[160];snprintf(same,sizeof(same),"همان شهر شما (%s)",home_city()->fa);
  Part *p=button(CLOCK_NONE,box(MARGIN,y,CONTENT,ROW),v->city_pick==4?same:"بدون این ساعت",NAV_ROW);p->size=BODY;p->align=LEADING;p->on=picked<0;p->glyph=1;y+=ROW;shown++;}
 for(int i=0;i<CITY_COUNT&&shown<40;i++){   /* the page scrolls */
  const City *c=&cities[i];
  if(v->city_query[0]){
   bool hit=strstr(c->fa,v->city_query)!=NULL;
   if(!hit){char a[64],q[128];size_t k=0;for(;c->en[k]&&k<63;k++)a[k]=(char)((c->en[k]|32));a[k]=0;
    for(k=0;v->city_query[k]&&k<127;k++)q[k]=(char)(v->city_query[k]>='A'&&v->city_query[k]<='Z'?v->city_query[k]|32:v->city_query[k]);q[k]=0;
    hit=strstr(a,q)!=NULL;}
   if(!hit)continue;
  }
  if(shown)rule(y);
  Part *p=button(CITY_FIRST+i,box(MARGIN,y,CONTENT,ROW),c->fa,NAV_ROW);p->size=BODY;p->align=LEADING;p->on=i==picked;p->glyph=1;
  y+=ROW;shown++;
 }
 if(!shown){text(box(MARGIN+INSET,y,CONTENT-2*INSET,ROW),"شهری پیدا نشد.",FOOTNOTE,REGULAR,MUTED,LEADING);y+=ROW;}
 planner.parts[ci].bounds.h=y-top;
 return y;
}
static int feeds_page(unsigned mask,int y){
 (void)mask;
 Part *w=wrapped(MARGIN+INSET,y,CONTENT-2*INSET,"نشانی خصوصی iCal را از تنظیمات تقویم کپی کنید و هر نشانی HTTPS را در یک سطر بگذارید.",FOOTNOTE,MUTED);
 y+=w->bounds.h+12;
 card(box(MARGIN,y,CONTENT,124));
 Part *f=add(EDIT,FEEDS_FIELD,box(MARGIN+10,y+10,CONTENT-20,104));f->flags=1;f->align=TRAILING;f->size=FOOTNOTE;
 y+=132;
 text(box(MARGIN+INSET,y,CONTENT-2*INSET,20),"تا پنج نشانی. برای قطع اتصال، سطر آن را پاک کنید.",CAPTION,REGULAR,MUTED,LEADING);
 y+=30;
 button(SAVE_FEEDS,box(MARGIN,y,CONTENT,40),"ذخیره و همگام‌سازی",PROMINENT);
 y+=48;
 text(box(MARGIN,y,CONTENT,20),feed_status(),CAPTION,REGULAR,MUTED,CENTER);
 return y+22;
}

static void planner_layout(unsigned mask){
 Planner *v=&planner;v->count=0;v->marquee=false;v->marquee_part=-1;
 if(!v->day)v->day=today();
 if(v->page==ONBOARD)v->wide=0;   /* the first-run setup is the small window's */
 ui_width=v->wide?full_w-SIDEBAR_WIDTH:POPOVER_WIDTH;   /* pages fill the room beside the sidebar */
 toolbar();v->fixed=v->count;
 int y=v->page==ONBOARD?14:v->wide?(v->page<GENERAL?20:60):60,end;
#ifdef __APPLE__
 if(v->wide&&v->page<GENERAL)y=34;   /* under the window's buttons */
#endif
 switch(v->page){
  case MONTH:end=month_page(mask,y);break;
  case UPCOMING:end=upcoming_page(mask,y);break;
  case SEARCH:end=search_page(mask,y);break;
  case NOTES:end=notes_page(mask,y);break;
  case MEMOS:end=memos_page(mask,y);break;
  case CONVERT:end=convert_page(mask,y);break;
  case CALENDARS:end=calendars_page(mask,y);break;
  case EVENTS:end=events_page(mask,y);break;
  case FEEDS:end=feeds_page(mask,y);break;
  case PRAYER:end=prayer_page(mask,y);break;
  case CITIES:end=cities_page(mask,y);break;
  case FUN:end=fun_page(mask,y);break;
  case ONBOARD:end=onboard_page(mask,y);break;
  case THEMES:end=themes_page(mask,y);break;
  default:end=general_page(mask,y);break;
 }
 /* What an action did («تاریخ کپی شد.») is painted over the bottom of the window, so the page keeps its height. */
 /* Taller than the screen allows: the window stops there and the page scrolls under the tabs. */
 v->content_height=end+MARGIN<220?220:end+MARGIN;
 /* «پیش رو» is exactly as tall as the calendar, so moving between the two, from week to week, or filter to filter,
    nothing moves; a longer week scrolls. */
 static int month_height;
 if(v->page==MONTH&&!v->wide)month_height=v->content_height;
 if(v->page==UPCOMING){int h=month_height?month_height:v->max_height;if(h>0&&v->content_height<h)v->content_height=h;
}
 v->height=v->max_height>0&&v->content_height>v->max_height?v->max_height:v->content_height;
 if(v->page==UPCOMING&&month_height&&v->height>month_height&&!v->wide)v->height=month_height;   /* never taller than the calendar */
 if(v->wide){int h=v->max_height>0&&v->max_height<full_h?v->max_height:full_h;   /* the full window keeps its size; pages scroll in it */
  if(v->content_height<h)v->content_height=h;v->height=h;}
 {int most=v->content_height-v->height;if(v->scroll>most)v->scroll=most;if(v->scroll<0)v->scroll=0;}
 v->focus=-1;
 if(v->focus_id)for(int i=0;i<v->count;i++)if(v->parts[i].id==v->focus_id&&(v->parts[i].kind==BUTTON||v->parts[i].kind==DAY||v->parts[i].kind==SWITCH||v->parts[i].kind==WHEEL)){v->focus=i;break;}
 if(v->height<220)v->height=220;
}

/* ---------- painting ---------- */
static int role_color(Palette p,int role){
 return role==MUTED?p.muted:role==ACCENT?p.accent:role==RED?p.red:role==FAINT?p.faint:p.ink;
}
static void paint_part(Canvas *c,Palette p,const Part *a,int hover){
 Box b=a->bounds;
 switch(a->kind){
 case CARD:if(a->style>0){int k=a->style-1;fill(c,b,RADIUS_CARD-4,memo_color(k,p.dark));rim(c,b,RADIUS_CARD-4,with_alpha(mix_color(memo_color(k,p.dark),p.ink,.25f),p.dark?120:150));break;}   /* a note: its own colour */
  glass(c,b,RADIUS_CARD,p);
  if(!flat_ui&&inside(b,planner.mouse_x,planner.mouse_y)){
   glow(c,b,RADIUS_CARD,planner.mouse_x,planner.mouse_y,220,p.spot,false);
   glow(c,b,RADIUS_CARD,planner.mouse_x,planner.mouse_y,140,with_alpha(mix_color(p.accent,0xffffff,.3f),p.dark?150:190),true);
  }
  break;
 case RULE:fill(c,b,0,a->style?p.glassThin:p.edge);break;   /* style 1: a shaded band (the full window's Fridays) */
 case TRACK:
  glass_thin(c,b,RADIUS_CONTROL,p);
  if(a->glyph)icon(c,a->glyph,b.x+b.w-18,b.y+b.h/2,p.muted,mix_color(p.paper,0xffffff,p.dark?.06f:.6f));
  break;
 case TEXT:
  if(a->flags&MARQUEE){   /* pause, slide to the end, pause, slide back */
   int full=text_width(c,a->text,a->size,a->bold)+4,over=full-b.w;if(over<1)over=1;
   long off=0;
   if(painting_part==planner.marquee_part){   /* under the pointer: a short wait, then once to the end, where it stays */
    long t=planner.now_ms-planner.marquee_start-300;off=t<0?0:t*42/1000;if(off>=over){off=over;planner.marquee=false;}}
   bool latin=(unsigned char)a->text[0]<128;   /* English titles start on the left, Persian ones on the right */
   clip_begin(c,b);
   type(c,box(latin?b.x-(int)off:b.x+b.w-full+(int)off,b.y,full,b.h),a->text,a->size,a->bold,role_color(p,a->role),latin?TRAILING:LEADING,false);
   clip_end(c);break;
  }
  if(a->align==JUSTIFIED)justified(c,b,a->text,a->size,a->bold,role_color(p,a->role),true);
  else type(c,b,a->text,a->size,a->bold,role_color(p,a->role),a->align==LEADING&&all_latin(a->text)&&!(a->flags&KEEP_SIDE)?TRAILING:a->align,a->wrap);
  break;
 case WEATHER:{char temp[32];const char *nl=strchr(a->text,'\n');size_t l=nl?(size_t)(nl-a->text):0;if(l>=sizeof(temp))l=sizeof(temp)-1;memcpy(temp,a->text,l);temp[l]=0;
  weather_block(c,b,temp,nl?nl+1:"",a->glyph,a->on,p);break;}
 case HOURS:paint_hours(c,b,p);break;
 case FORECAST:paint_forecast(c,b,p,planner.up_start);break;
 case QIBLA:paint_qibla(c,b,p);break;
 case GLYPH:fill(c,b,b.h/2,p.tint);type(c,b,a->text,a->size,a->bold,p.accent,CENTER,false);break;
 case CHIP:{   /* reminders and a holiday's reason as small tinted labels; other events as a line with a dot */
  int fg=a->role==2?p.accent:a->role==1?p.red:mix_color(p.ink,p.muted,.25f);
  if(a->role)fill(c,b,5,a->role==2?p.tint:p.redTint);else circle(c,b.x+b.w-6,b.y+b.h/2,2,p.faint);
  clip_begin(c,b);type(c,box(b.x+4,b.y,b.w-(a->role?8:14),b.h),a->text,CAPTION-1,REGULAR,fg,LEADING,false);clip_end(c);break;}
 case DETAILS:details_quiet=a->flags&1;details_block(c,b.x,b.y,b.w,planner.details,p,true,b.h);details_quiet=false;break;
 case TILE:   /* an app-icon tile: accent square with a white glyph, or a glass square with Doran digits */
  if(a->glyph){fill(c,b,b.w*5/18,p.accent);icon_drawn(c,a->glyph,b.x+b.w/2,b.y+b.h/2,b.w*11/20,p.onAccent,true);}
  else{glass(c,b,b.w*5/18,p);type(c,b,a->text,a->size,SERIF,p.accent,CENTER,false);}
  break;
 case THUMB:{   /* a theme in small: its backdrop, a panel with lines of text, a button */
  Palette tp=theme_palette(a->glyph,p.season,p.dark);
  backdrop(c,b,tp);
  Box panel=box(b.x+12,b.y+18,b.w-24,b.h-36);glass(c,panel,radius_of(tp,10),tp);
  fill(c,box(panel.x+panel.w-56,panel.y+10,44,6),3,tp.ink);fill(c,box(panel.x+panel.w-80,panel.y+22,68,4),2,tp.muted);
  fill(c,box(panel.x+10,panel.y+panel.h-20,40,12),radius_of(tp,6),tp.accent);
  rim(c,b,4,a->on?p.accent:p.edge);if(a->on)rim(c,box(b.x-2,b.y-2,b.w+4,b.h+4),6,p.accent);
  break;}
 case DOTS:   /* progress of the setup: flags is the number of steps, role the current one */
  for(int k=0;k<a->flags;k++){int cx=b.x+b.w/2+(a->flags-1-2*k)*8;bool now=k==a->role;
   fill(c,box(now?cx-7:cx-3,b.y,now?14:6,6),3,now?p.accent:mix_color(p.muted,p.paper,.55f));}
  break;
 case WHEEL:paint_wheel(c,p,a);break;
 case SWITCH:{
  int track=a->on?p.accent:p.off;if(!a->enabled)track=with_alpha(track&0xffffff,70);
  fill(c,b,b.h/2,track);
  int kx=a->on?b.x+b.w-b.h+2:b.x+2,k=b.h-4;
  fill(c,box(kx,b.y+3,k,k),k/2,with_alpha(0x000000,p.dark?60:28));
  fill(c,box(kx,b.y+2,k,k),k/2,a->enabled?p.knob:with_alpha(p.knob,150));
  break;}
 case DAY:if(b.h>=60){   /* the full window: the number in the cell's corner, the chosen day a quiet tint */
  int f=a->flags,r=13,cx=b.x+b.w-10-r,cy=b.y+6+r,color=f&DAY_HOLIDAY?p.red:p.ink,weight=REGULAR;
  if(f&DAY_SELECTED)fill(c,box(b.x+2,b.y+2,b.w-3,b.h-3),6,with_alpha(p.ink&0xffffff,p.dark?26:12));
  else if(hover)fill(c,box(b.x+2,b.y+2,b.w-3,b.h-3),6,with_alpha(p.ink&0xffffff,p.dark?14:6));
  if(f&DAY_TODAY){circle(c,cx,cy,r,p.accent);color=p.onAccent;weight=BOLD;}else if(f&DAY_SELECTED)weight=BOLD;
  type(c,box(cx-r-4,cy-r,2*r+8,2*r),a->text,BODY,weight,color,CENTER,false);
  if(a->glyph)type(c,box(b.x+6,cy-9,b.w-2*r-26,18),a->text+strlen(a->text)+1,CAPTION,REGULAR,p.muted,TRAILING,false);   /* the other calendar's day, across */
  break;}
 {
  bool second=a->glyph!=0;
  int cx=b.x+b.w/2,cy=b.y+(second?19:18),f=a->flags;
  int color=f&DAY_HOLIDAY?p.red:p.ink,sub=p.muted,weight=REGULAR;
  if(f&DAY_SELECTED){
   circle(c,cx,cy,second?18:16,f&DAY_TODAY?p.accent:p.ink);
   color=sub=f&DAY_TODAY?p.onAccent:p.paper;weight=BOLD;
  }else if(f&DAY_TODAY){color=p.accent;weight=BOLD;circle(c,cx,cy,second?18:16,p.tint);}
  else if(hover)circle(c,cx,cy,second?18:16,p.theme==THEME_STARRY?with_alpha(p.dark?0xffffff:0x2c5aa0,p.dark?44:36):p.glassThin);   /* on the starry sky glassThin is too faint to see */
  if(second){
   type(c,box(cx-18,cy-15,36,22),a->text,BODY,weight,color,CENTER,false);
   type(c,box(cx-18,cy+3,36,16),a->text+strlen(a->text)+1,CAPTION,REGULAR,sub,CENTER,false);
  }else type(c,box(cx-16,cy-16,32,32),a->text,BODY,weight,color,CENTER,false);
  if((f&DAY_REMINDER)&&b.h<60)circle(c,cx,b.y+b.h-5,2,p.accent);   /* the full window shows the reminder itself */
  break;}
 case BUTTON:if(a->style==99){if(hover)fill(c,a->bounds,6,p.spot);break;}
{
  int fg=p.ink;
  switch(a->style){
   case PROMINENT:{int bg=hover?mix_color(p.accent,p.dark?0xffffff:0x000000,.1f):p.accent;
    fill(c,b,radius_of(p,RADIUS_CONTROL),bg);fg=p.onAccent;break;}
   case TINTED:fill(c,b,radius_of(p,RADIUS_CONTROL),p.tint);fg=p.accent;break;
   case LINK:fg=hover?mix_color(p.accent,p.ink,.3f):p.accent;break;
   case DANGER:glass(c,b,RADIUS_CONTROL,p);if(hover)fill(c,b,radius_of(p,RADIUS_CONTROL),p.redTint);fg=p.red;break;
   case SEGMENT:
    if(a->on){if(!flat_ui)fill(c,box(b.x,b.y+1,b.w,b.h),8,with_alpha(p.shade,p.dark?60:18));fill(c,b,8,p.raised);rim(c,b,8,p.glassEdge);}
    else if(hover)fill(c,b,8,p.glassThin);
    fg=a->on?p.ink:p.muted;break;
   case NAV_ROW:if(hover)fill(c,b,RADIUS_CARD,p.glassThin);break;
   case SIDE_ROW:if(a->on)fill(c,b,8,with_alpha(p.ink&0xffffff,p.dark?26:14));else if(hover)fill(c,b,8,with_alpha(p.ink&0xffffff,p.dark?14:7));   /* a quiet tint, not a raised card */fg=a->on?p.ink:mix_color(p.ink,p.muted,.35f);break;
   case ICON_BUTTON:if(b.h>=24)glass_thin(c,b,b.h/2,p);   /* a small one (the bells of «پیش رو») is just the icon, until hovered */
    if(hover)fill(c,b,b.h/2,p.glassThin);fg=a->role==RED?p.red:a->on?p.accent:p.muted;break;
   default:glass_thin(c,b,RADIUS_CONTROL,p);if(hover)fill(c,b,radius_of(p,RADIUS_CONTROL),p.glassThin);break;
  }
  if(a->style==ICON_BUTTON){icon_drawn(c,a->glyph,b.x+b.w/2,b.y+b.h/2,b.h<24?18:20,fg,a->on);break;}   /* filled when on */
  if(a->style==SIDE_ROW){   /* icon on the reading side, then the name */
   icon_drawn(c,a->glyph,b.x+b.w-22,b.y+b.h/2,18,a->on?p.accent:fg,a->on);
   type(c,box(b.x+10,b.y,b.w-48,b.h),a->text,BODY,a->on?BOLD:REGULAR,fg,LEADING,false);break;}
  if(a->style==NAV_ROW){
   if(a->glyph){if(a->on)icon_sized(c,ICON_CHECK,b.x+INSET+6,b.y+b.h/2,18,p.accent);}
   else chevron(c,b.x+INSET+4,b.y+b.h/2,-1,p.faint);
   type(c,box(b.x+INSET+20,b.y,b.w-2*INSET-20,b.h),a->text,a->size,REGULAR,p.ink,LEADING,false);break;
  }
  if(a->style==PLAIN&&a->glyph){   /* a named button with a chevron on its outer side */
   bool right=a->glyph==ICON_BACKWARD;
   chevron(c,right?b.x+b.w-14:b.x+14,b.y+b.h/2,right?1:-1,p.muted);
   type(c,box(b.x+(right?6:20),b.y,b.w-26,b.h),a->text,a->size,REGULAR,fg,CENTER,false);break;
  }
  if(a->style==LINK&&a->glyph){
   chevron(c,b.x+b.w-6,b.y+b.h/2,1,fg);
   type(c,box(b.x,b.y,b.w-18,b.h),a->text,a->size,REGULAR,fg,LEADING,false);break;
  }
  type(c,b,a->text,a->size,a->bold,fg,a->align,false);
  break;}
 }
}
/* ---------- accessibility and keyboard ---------- */
static bool planner_focusable(int i){
 const Part *a=&planner.parts[i];return a->kind==BUTTON||a->kind==DAY||a->kind==SWITCH||a->kind==WHEEL;
}
enum { ROLE_BUTTON, ROLE_CHECKBOX, ROLE_RADIO };
static int planner_role(int i){
 const Part *a=&planner.parts[i];
 if(a->kind==SWITCH)return ROLE_CHECKBOX;
 if(a->kind==DAY||(a->kind==BUTTON&&(a->style==SEGMENT||(a->style==NAV_ROW&&a->glyph))))return ROLE_RADIO;
 return ROLE_BUTTON;
}
static bool planner_checked(int i){
 const Part *a=&planner.parts[i];return a->kind==DAY?(a->flags&DAY_SELECTED)!=0:a->on;
}
/* What a screen reader says for a part. */
static void planner_label(int i,char *out,size_t n){
 const Part *a=&planner.parts[i];
 if(a->kind==DAY){
  int j=planner.day-from_day(PERSIAN,planner.day).d+(a->id-DAY_FIRST);
  char date[128],raw[256];date_label(PERSIAN,j,0,date,sizeof(date));
  snprintf(raw,sizeof(raw),"%s%s%s%s",date,a->flags&DAY_TODAY?"، امروز":"",a->flags&DAY_HOLIDAY?"، تعطیل":"",a->flags&DAY_REMINDER?"، یادآور دارد":"");
  snprintf(out,n,"%s",raw);return;
 }
 if(a->kind==BUTTON&&a->style==LINK&&a->id==GO_BACK){snprintf(out,n,"بازگشت به %s",a->text);return;}
 snprintf(out,n,"%s",a->text);
}
/* The day card as plain text, for screen readers. */
static void planner_details_text(char *out,size_t n){
 size_t w=0;out[0]=0;
 for(const char *s=planner.details;*s&&w+4<n;s++){
  if(*s=='\x01'){s+=3;continue;}                 /* moon phase marker and its digits */
  if(*s=='\x02'||*s=='\t'){out[w++]=' ';continue;}
  if(*s=='#'&&(s==planner.details||s[-1]=='\n')){if(s[1]==' ')s++;continue;}
  out[w++]=*s;
 }
 out[w]=0;
}
/* Move keyboard focus to the next or previous focusable part. */
static void planner_focus_step(int dir){
 int n=planner.count,i=planner.focus;
 for(int k=0;k<n;k++){i=(i<0?(dir>0?0:n-1):(i+dir+n)%n);if(planner_focusable(i)){planner.focus=i;planner.focus_id=planner.parts[i].id;return;}}
}

/* Window opacity for a step: 255, 230, 204 or 179. */
static int opacity_step(int step){static const int v[]={255,230,204,179};return v[step&3];}

/* ---------- scrolling ---------- */
enum { BAR_HEIGHT_TABS=56, FEEDBACK_MS=5000 };
#define BAR_HEIGHT (planner.wide?0:BAR_HEIGHT_TABS)   /* the tabs stay at the top of the small window; the full one has its sidebar */   /* FEEDBACK_MS: how long «تاریخ کپی شد.» stays */   /* the tabs (or the settings title) stay at the top */
static int scroll_most(void){int m=planner.content_height-planner.height;return m>0?m:0;}
/* Where a part is in the window now. */
static Box on_screen(int i){Box b=planner.parts[i].bounds;if(i>=planner.fixed)b.y-=planner.scroll;return b;}
/* Whether the point (window coordinates) is on part i; scrolled parts are hidden under the tabs. */
static bool part_at(int i,int x,int y){
 if(i>=planner.fixed&&planner.fixed&&planner.scroll>0&&y<BAR_HEIGHT)return false;
 return inside(on_screen(i),x,y);
}
/* Scrolls by `delta` points; true if it moved. */
static bool scroll_by(int delta){
 int before=planner.scroll;planner.scroll+=delta;
 if(planner.scroll>scroll_most())planner.scroll=scroll_most();if(planner.scroll<0)planner.scroll=0;
 return planner.scroll!=before;
}
static int planner_hit(int x,int y){
 for(int i=planner.count-1;i>=0;i--){const Part *a=&planner.parts[i];
  if((a->kind==BUTTON||a->kind==DAY||a->kind==WHEEL||(a->kind==SWITCH&&a->enabled))&&part_at(i,x,y))return i;}
 return -1;
}
/* A long title starts moving when the pointer comes onto it; true if that changed. */
static bool marquee_hover(int x,int y){
 int hit=-1;for(int i=0;i<planner.count;i++)if(planner.parts[i].kind==TEXT&&(planner.parts[i].flags&MARQUEE)&&part_at(i,x,y))hit=i;
 if(hit==planner.marquee_part)return false;
 planner.marquee_part=hit;planner.marquee_start=planner.now_ms;planner.marquee=hit>=0;return true;
}
/* Whether the window's backdrop moves; the backend then repaints it about 20 times a second. */
/* ---------- weather ---------- */
/* The weather for a day: its temperature ("۱۲°", now for today, the high for the days after, up to 16)
   and a short line ("تهران، نیمه‌ابری"). */
static bool weather_for(int j,char *temp,size_t tn,char *line,size_t ln,int *code,int *day){
 if(planner.no_weather||!weather.ok||weather.city!=planner.city)return false;
 int i=j-weather.first_day;if(i<0||i>=WEATHER_DAYS)return false;   /* up to 16 days ahead */
 bool today_now=i==0&&j==today();float t=today_now?weather.temp:weather.hi[i];if(t<-900||weather.dcode[i]<0)return false;
 *code=today_now?weather.code:weather.dcode[i];*day=today_now?weather.is_day:1;
 temperature(t,temp,tn);snprintf(line,ln,"%s، %s",home_city()->fa,weather_words(*code));
 return true;
}
/* The next hours, every three, from now (right) onwards, and the air quality at the left. */
static void paint_hours(Canvas *c,Box b,Palette p){
 int air=weather.aqi>=0&&(long long)time(NULL)-weather.aqi_when<3*3600?100:0,slots=6,w=(b.w-air)/slots;
 for(int k=0;k<slots;k++){int i=k*3;if(i>=weather.hours)break;int x=b.x+b.w-(k+1)*w;
  char label[16],raw[8],t[32];if(!k)snprintf(label,sizeof(label),"اکنون");else{snprintf(raw,sizeof(raw),"%d",weather.hour[i]);persian_text(raw,label,sizeof(label));}
  type(c,box(x,b.y,w,16),label,CAPTION,REGULAR,p.muted,CENTER,false);
  weather_icon(c,x+w/2,b.y+30,30,weather.hcode[i],weather.hday[i],p);
  temperature(weather.htemp[i],t,sizeof(t));text_direction=1;type(c,box(x,b.y+42,w,16),t,FOOTNOTE,BOLD,p.ink,CENTER,false);text_direction=0;}
 if(air){char n[16],raw[8];snprintf(raw,sizeof(raw),"%d",weather.aqi);persian_text(raw,n,sizeof(n));
  type(c,box(b.x,b.y,air,16),"کیفیت هوا",CAPTION,REGULAR,p.muted,CENTER,false);
  text_direction=1;type(c,box(b.x,b.y+16,air,24),n,TITLE,BOLD,aqi_color(weather.aqi),CENTER,false);text_direction=0;
  type(c,box(b.x,b.y+40,air,18),aqi_words(weather.aqi),CAPTION,BOLD,aqi_color(weather.aqi),CENTER,false);}
}
/* The week of «پیش رو»: each day's weekday, sky, high and low. */
static void paint_forecast(Canvas *c,Box b,Palette p,int from){
 static const char *wd[]={"ش","ی","د","س","چ","پ","ج"};int w=b.w/7;
 for(int k=0;k<7;k++){int j=from+k,x=b.x+b.w-(k+1)*w,i=j-weather.first_day;
  type(c,box(x,b.y,w,18),wd[(j+2)%7],CAPTION,BOLD,j==today()?p.accent:p.muted,CENTER,false);
  if(!weather.ok||weather.city!=planner.city||i<0||i>=WEATHER_DAYS||weather.hi[i]<-900){type(c,box(x,b.y+24,w,30),"–",BODY,REGULAR,p.faint,CENTER,false);continue;}
  weather_icon(c,x+w/2,b.y+36,34,weather.dcode[i],1,p);
  char hi[32],lo[32];temperature(weather.hi[i],hi,sizeof(hi));temperature(weather.lo[i],lo,sizeof(lo));
  text_direction=1;type(c,box(x,b.y+54,w,16),hi,FOOTNOTE,BOLD,p.ink,CENTER,false);type(c,box(x,b.y+69,w,15),lo,CAPTION,REGULAR,p.muted,CENTER,false);text_direction=0;}
}
/* A notice once a day: rain, snow or a storm tomorrow, frost tonight, or unhealthy air today. */
static bool weather_alert(char *title,size_t tn,char *detail,size_t dn){
 if(planner.no_weather||planner.no_weather_alert||!weather.ok||weather.city!=planner.city||planner.weather_alerted==today())return false;
 int i=today()+1-weather.first_day;title[0]=0;
 if(i>=0&&i<WEATHER_DAYS&&weather.hi[i]>-900){int k=weather_kind(weather.dcode[i]);
  if(k==4)snprintf(title,tn,"فردا باران می‌بارد");else if(k==5)snprintf(title,tn,"فردا برف می‌بارد");else if(k==6)snprintf(title,tn,"فردا رعد و برق و رگبار");
  else if(weather.lo[i]<=0)snprintf(title,tn,"فردا یخبندان است");
  if(*title){char hi[32],lo[32],raw[200];degrees(weather.hi[i],hi,sizeof(hi));degrees(weather.lo[i],lo,sizeof(lo));
   snprintf(raw,sizeof(raw),"%s ـ %s ـ بیشینه %s کمینه %s",home_city()->fa,weather_words(weather.dcode[i]),hi,lo);snprintf(detail,dn,"%s",raw);}}
 if(!*title&&weather.aqi>150&&(long long)time(NULL)-weather.aqi_when<3*3600){char raw[200],n[16],r2[8];snprintf(r2,sizeof(r2),"%d",weather.aqi);persian_text(r2,n,sizeof(n));
  snprintf(title,tn,"هوای امروز %s است",aqi_words(weather.aqi));snprintf(raw,sizeof(raw),"%s ـ شاخص کیفیت هوا %s",home_city()->fa,n);snprintf(detail,dn,"%s",raw);}
 if(!*title)return false;planner.weather_alerted=today();return true;
}
/* «امروز در تاریخ»: a few events of this date in past years, kept for the days looked at. */
static struct {int day;char text[1400];} history[6];static int history_next;static int history_asked;static long long history_asked_at;
static const char *history_of(int j){for(int i=0;i<6;i++)if(history[i].day==j)return history[i].text;return NULL;}
static bool history_due(void){return !planner.no_weather&&!history_of(planner.day)&&(history_asked!=planner.day||(long long)time(NULL)-history_asked_at>600);}
static void history_request(char *path,size_t n){
 Date d=from_day(PERSIAN,planner.day);static const char *months[]={"فروردین","اردیبهشت","خرداد","تیر","مرداد","شهریور","مهر","آبان","آذر","دی","بهمن","اسفند"};
 char raw[64],title[96];snprintf(raw,sizeof(raw),"%d_%s",d.d,months[(d.m+11)%12]);persian_text(raw,title,sizeof(title));
 char enc[400];size_t w=0;for(const unsigned char *q=(const unsigned char*)title;*q&&w+4<sizeof(enc);q++){if(*q<128&&(isalnum(*q)||*q=='_'))enc[w++]=(char)*q;else w+=(size_t)snprintf(enc+w,sizeof(enc)-w,"%%%02X",*q);}enc[w]=0;
 snprintf(path,n,"/w/api.php?action=parse&page=%s&prop=wikitext&section=1&format=json&formatversion=2&utf8=1",enc);
 history_asked=planner.day;history_asked_at=(long long)time(NULL);
}
static bool history_arrived(int day,const char *json){
 char out[1400];if(!history_parse(json,out,sizeof(out),3))return false;
 history[history_next].day=day;snprintf(history[history_next].text,sizeof(history[0].text),"%s",out);history_next=(history_next+1)%6;return true;
}
static long long air_tried;
/* The air quality is asked for on its own: every half hour, again 10 minutes after a failure. */
static bool air_due(void){long long now=(long long)time(NULL);return !planner.no_weather&&weather.ok&&now-air_tried>=600&&now-weather.aqi_when>1800;}
static long long waqi_resting;   /* WAQI did not answer: Open-Meteo until then */
static bool air_from_waqi(void){return RP_WAQI_TOKEN[0]&&(long long)time(NULL)>=waqi_resting;}
static const char *air_source_host(void){return air_from_waqi()?waqi_host:air_host;}
static void air_request(char *path,size_t n){const City *c=home_city();
 if(air_from_waqi())snprintf(path,n,"/feed/geo:%.4f;%.4f/?token=%s",c->lat,c->lon,RP_WAQI_TOKEN);else air_path(path,n,c->lat,c->lon);
 air_tried=(long long)time(NULL);}
static void air_failed(void){if(air_from_waqi()){waqi_resting=(long long)time(NULL)+3600;air_tried=0;}}   /* try the other source at once */
static bool air_arrived(const char *json){
 bool ok=strstr(json,"\"status\":")?waqi_parse(json,&weather):air_parse(json,&weather);
 if(!ok){air_failed();return false;}weather.aqi_when=(long long)time(NULL);return true;}
/* Whether to ask for the forecast: none yet, another city, or older than half an hour (and not asked in the last ten minutes). */
static bool weather_due(void){
 if(planner.no_weather)return false;long long now=(long long)time(NULL);
 if(now-planner.weather_tried<600)return false;
 return !weather.ok||weather.city!=planner.city||now-weather.when>1800;
}
static void weather_request(char *path,size_t n){const City *c=home_city();weather_path(path,n,c->lat,c->lon);planner.weather_tried=(long long)time(NULL);}
static bool weather_arrived(const char *json){
 if(!weather_parse(json,&weather))return false;
 if(weather.city!=planner.city){weather.aqi=-1;weather.aqi_when=0;air_tried=0;}   /* another city: its own air, asked for now */
 weather.when=(long long)time(NULL);weather.city=planner.city;weather.first_day=today();return true;
}
/* ---------- the desktop calendar ---------- */
/* A small month on the desktop: the month's name, the weather, the days with today marked. */
enum { WIDGET_W=272 };
static int month_widget(Canvas *c,Palette p,bool draw,bool background){
 enum { PAD=16, CELL_H=26 };
 int j0=today();Date d=from_day(PERSIAN,j0);int first=j0-d.d+1,days=0;while(days<31&&from_day(PERSIAN,first+days).m==d.m)days++;
 int offset=(first+2)%7,weeks=(offset+days+6)/7;   /* as tall as this month's weeks */
 int h=PAD+28+6+18+weeks*CELL_H+8+1+10+26+PAD-4;
 if(!draw)return h;
 if(background){fill(c,box(0,0,WIDGET_W,h),0,mix_color(p.paper,p.glass&0xffffff,opacity_of(p.glass)/255.f));}
 int cw=(WIDGET_W-2*PAD)/7;
 char title[96];date_label(PERSIAN,first,0,title,sizeof(title));{char *sp=strchr(title,' ');if(sp)memmove(title,sp+1,strlen(sp));}
 type(c,box(PAD,PAD,WIDGET_W-2*PAD,28),title,HEADLINE,SERIF,p.ink,LEADING,false);
 {char t[32],clock[96];city_now_fa(home_city(),t,sizeof(t));snprintf(clock,sizeof(clock),"%s %s",home_city()->fa,t);   /* the time in your city, opposite the month */
  type(c,box(PAD,PAD,WIDGET_W/2-PAD,28),clock,FOOTNOTE,BOLD,p.muted,TRAILING,false);}
 /* Under the days: a hairline, then the weather at the left ("تهران ۱۲°" with its sign) and the weekday at the right. */
 {int fy=PAD+28+6+18+weeks*CELL_H+8;fill(c,box(PAD,fy,WIDGET_W-2*PAD,1),0,p.edge);fy+=11;   /* a row 26 points tall: the weekday, the sign and the words all centred on it */
  char buf[RP_TEXT],weekday[64]="";summary(j0,0,buf);sscanf(buf,"%63[^\n]",weekday);
  text_direction=2;type(c,box(WIDGET_W/2,fy,WIDGET_W/2-PAD,26),weekday,FOOTNOTE,BOLD,p.ink,LEADING,false);text_direction=0;   /* both drawn the same way, so they sit on one line */
  char temp[32],line[160];int code,day;
  if(weather_for(j0,temp,sizeof(temp),line,sizeof(line),&code,&day)){char words[96],deg[32];degrees(weather.temp,deg,sizeof(deg));snprintf(words,sizeof(words),"%s %s",home_city()->fa,deg);
   weather_icon(c,PAD+12,fy+13,30,code,day,p);text_direction=2;type(c,box(PAD+28,fy,WIDGET_W/2-PAD-28,26),words,FOOTNOTE,BOLD,p.ink,TRAILING,false);text_direction=0;}}
 int y=PAD+34;
 static const char *wd[]={"ش","ی","د","س","چ","پ","ج"};
 for(int i=0;i<7;i++)type(c,box(PAD+(6-i)*cw,y,cw,18),wd[i],CAPTION,REGULAR,i==6?p.red:p.muted,CENTER,false);
 y+=18;
 for(int n=0;n<days;n++){int j=first+n,pos=offset+n,col=pos%7,row=pos/7,x=PAD+(6-col)*cw,cy=y+row*CELL_H;
  char num[32];day_number(j,num);bool now=j==j0,holiday=day_holiday(j)!=0||col==6;
  if(now)circle(c,x+cw/2,cy+CELL_H/2,11,p.accent);
  type(c,box(x,cy,cw,CELL_H),num,FOOTNOTE,now?BOLD:REGULAR,now?p.onAccent:holiday?p.red:p.ink,CENTER,false);}
 return h;
}
/* «امروز»: the weekday, the day's number large, the month and year, and the weather. */
enum { TODAY_W=220, PRAYER_W=236 };
static int today_widget(Canvas *c,Palette p,bool draw,bool background){
 enum { PAD=16 };int h=PAD+26+64+24+(weather.ok&&!planner.no_weather?50:0)+PAD-4;
 if(!draw)return h;
 if(background)fill(c,box(0,0,TODAY_W,h),0,mix_color(p.paper,p.glass&0xffffff,opacity_of(p.glass)/255.f));
 int j=today();char buf[RP_TEXT],weekday[64]="";summary(j,0,buf);sscanf(buf,"%63[^\n]",weekday);
 type(c,box(PAD,PAD,TODAY_W-2*PAD,26),weekday,HEADLINE,BOLD,(j+2)%7==6||day_holiday(j)==1?p.red:p.accent,LEADING,false);
 char num[32];day_two_digits(j,num);type(c,box(PAD,PAD+26,TODAY_W-2*PAD,64),num,HERO,SERIF,p.ink,LEADING,false);
 char month[96];date_label(PERSIAN,j,0,month,sizeof(month));{char *sp=strchr(month,' ');if(sp)memmove(month,sp+1,strlen(sp));}
 type(c,box(PAD,PAD+90,TODAY_W-2*PAD,24),month,FOOTNOTE,BOLD,p.muted,LEADING,false);
 char t[32],line[160];int code,day;
 if(weather_for(j,t,sizeof(t),line,sizeof(line),&code,&day)){int y=PAD+118;fill(c,box(PAD,y,TODAY_W-2*PAD,1),0,p.edge);
  weather_block(c,box(PAD-4,y+4,TODAY_W-2*PAD,34),t,line,code,day,p);}
 return h;
}
/* «اوقات شرعی»: today's six times in the prayer city, the next one in the accent. */
static int prayer_widget(Canvas *c,Palette p,bool draw,bool background){
 enum { PAD=16, ROW_H=26 };int h=PAD+28+6*ROW_H+PAD-4;
 if(!draw)return h;
 if(background)fill(c,box(0,0,PRAYER_W,h),0,mix_color(p.paper,p.glass&0xffffff,opacity_of(p.glass)/255.f));
 char raw[160],title[200];snprintf(raw,sizeof(raw),"اوقات شرعی ـ %s",current_city()->fa);persian_text(raw,title,sizeof(title));
 type(c,box(PAD,PAD,PRAYER_W-2*PAD,26),title,FOOTNOTE,BOLD,p.ink,LEADING,false);
 const int *ids;const char *const *names;prayer_rows(&ids,&names);time_t t[PRAYER_TIMES];day_prayers(today(),t);time_t now=time(NULL);int next=-1;
 for(int k=0;k<6;k++)if(t[ids[k]]>now){next=k;break;}
 for(int k=0;k<6;k++){int y=PAD+30+k*ROW_H;char a[32];city_clock_fa(t[ids[k]],a,sizeof(a));int col=k==next?p.accent:p.ink;
  if(k==next)fill(c,box(PAD-6,y+1,PRAYER_W-2*PAD+12,ROW_H-2),(ROW_H-2)/2,p.tint);
  type(c,box(PAD,y,PRAYER_W-2*PAD-70,ROW_H),names[k],FOOTNOTE,k==next?BOLD:REGULAR,col,LEADING,false);
  type(c,box(PAD,y,70,ROW_H),a,FOOTNOTE,BOLD,col,TRAILING,false);}
 return h;
}
static int widget_width(int kind){return kind==1?TODAY_W:kind==2?PRAYER_W:WIDGET_W;}
static int widget_page(Canvas *c,Palette p,bool draw,bool background,int kind){
 return kind==1?today_widget(c,p,draw,background):kind==2?prayer_widget(c,p,draw,background):month_widget(c,p,draw,background);
}
/* The text beside the menu bar icon (Mac): the second clock, or the next prayer time. */
static void bar_text(char *out,size_t n){
 out[0]=0;
 if(planner.bar_extra==1){   /* the second clock, or the home city's when there is none */
  const City *c=planner.clock2>0&&planner.clock2<=CITY_COUNT?&cities[planner.clock2-1]:home_city();char t[32];city_now_fa(c,t,sizeof(t));snprintf(out,n,"%s %s",c->fa,t);}
 if(planner.bar_extra==2){const int *ids;const char *const *names;prayer_rows(&ids,&names);time_t now=time(NULL);
  for(int d=0;d<2&&!*out;d++){time_t t[PRAYER_TIMES];day_prayers(today()+d,t);   /* after the last one of the day: tomorrow's first */
   for(int k=0;k<6;k++)if(ids[k]!=SUNRISE&&ids[k]!=SUNSET&&ids[k]!=MIDNIGHT&&t[ids[k]]>now){char a[32];city_clock_fa(t[ids[k]],a,sizeof(a));
    const char *name=names[k];if(!strncmp(name,"اذان ",strlen("اذان ")))name+=strlen("اذان ");snprintf(out,n,"%s %s",name,a);break;}}}
}
/* The qibla from a city: the bearing to the Kaaba, clockwise from north, in degrees. */
static double qibla_bearing(double lat,double lon){
 double p1=lat*M_PI/180,p2=21.4225*M_PI/180,dl=(39.8262-lon)*M_PI/180;
 double b=atan2(sin(dl)*cos(p2),cos(p1)*sin(p2)-sin(p1)*cos(p2)*cos(dl))*180/M_PI;return b<0?b+360:b;
}
static void paint_qibla(Canvas *c,Box b,Palette p){
 int r=b.h/2-6,cx=b.x+r+8,cy=b.y+b.h/2;double q=qibla_bearing(current_city()->lat,current_city()->lon);
 for(int k=0;k<2;k++)rim(c,box(cx-r+k,cy-r+k,2*(r-k),2*(r-k)),r-k,p.edge);
 static const char *marks[]={"ش","ق","ج","غ"};for(int k=0;k<4;k++){double a=k*M_PI/2;int mx=cx+(int)((r-12)*sin(a)),my=cy-(int)((r-12)*cos(a));type(c,box(mx-10,my-10,20,20),marks[k],CAPTION,BOLD,k?p.muted:p.red,CENTER,false);}
 double a=q*M_PI/180;int ex=cx+(int)((r-4)*sin(a)),ey=cy-(int)((r-4)*cos(a));stroke(c,cx,cy,ex,ey,p.accent,3);circle(c,ex,ey,5,p.accent);circle(c,cx,cy,4,p.ink);
 static const char *dirs[]={"شمال","شمال‌شرق","شرق","جنوب‌شرق","جنوب","جنوب‌غرب","غرب","شمال‌غرب"};
 char raw[160],fa[220];snprintf(raw,sizeof(raw),"%d درجه از شمال",(int)lround(q));persian_text(raw,fa,sizeof(fa));
 int tx=cx+r+16;type(c,box(tx,cy-30,b.x+b.w-tx,28),fa,HEADLINE,BOLD,p.ink,LEADING,false);
 char line[200];snprintf(line,sizeof(line),"رو به %s ـ %s",dirs[((int)lround(q/45))%8],current_city()->fa);
 type(c,box(tx,cy+2,b.x+b.w-tx,22),line,FOOTNOTE,REGULAR,p.muted,LEADING,false);
}
/* Shortcuts inside the calendar (Ctrl on Windows, ⌘ on the Mac): 1–6 the tabs, «,» settings, F search, T today, N a new note. */
static int shortcut_action(int key){
 if(key>='1'&&key<='6')return TAB_MONTH+key-'1';
 switch(key){case ',':return GO_SETTINGS;case 'F':case 'f':return TAB_SEARCH;case 'T':case 't':return TODAY_BTN;case 'N':case 'n':return TAB_MEMOS;}
 return 0;
}
/* Closed by itself after a while away: it opens next on the calendar, at today. */
static void idle_reset(void){if(planner.onboarded&&planner.page!=ONBOARD){planner.page=MONTH;planner.day=today();planner.scroll=0;}}
/* The page the calendar reopens on: where it was left (the first-run setup until it is done). */
static int reopen_page(void){return !planner.onboarded?ONBOARD:MONTH;}   /* the small window is the month's */
/* Pages the small window shows; any other opens in the full window (all of them until the first-run setup is done). */
static bool in_small(int page){return page==MONTH||page==ONBOARD||!planner.onboarded;}
/* Paints the backdrop of the page the calendar opens on ahead of time, so opening it is quick. */
static void warm_backdrop(Canvas *c,Palette p,unsigned mask){
 int page=planner.page;planner_layout(mask);int w,h;float was=art_time;
 art_time=!planner.still&&!planner.reduce_motion?0:-1;backdrop_pixels(c,box(0,0,board_width(),planner.height),p,&w,&h);art_time=was;(void)page;
}
static bool backdrop_moves(void){return !planner.still&&!planner.reduce_motion;}
static void planner_paint(Canvas *c,Palette p,int hover){
 float moment=backdrop_moves()?(float)(planner.now_ms%3600000)/1000.f:-1;
 art_time=moment;backdrop(c,box(0,0,board_width(),planner.height),p);art_time=-1;
 flat_ui=planner.wide;
 if(planner.wide){   /* calm surfaces: the theme's art shows faintly through the sidebar, more faintly behind the pages */
  fill(c,box(0,0,WIDTH,planner.height),0,with_alpha(p.paper,p.dark?205:215));
  fill(c,box(WIDTH,0,SIDEBAR_WIDTH,planner.height),0,with_alpha(p.paper,p.dark?150:165));fill(c,box(WIDTH,0,1,planner.height),0,p.edge);}
 bool scrolled=planner.fixed&&planner.scroll>0;
 for(int pass=0;pass<2;pass++){
 if(pass==1&&scrolled&&!planner.wide){   /* the tabs over the scrolled page */
  art_time=moment;backdrop_band(c,box(0,0,WIDTH,planner.height),BAR_HEIGHT,p);art_time=-1;fill(c,box(0,BAR_HEIGHT-1,WIDTH,1),0,p.edge);}
 for(int i=pass?0:planner.fixed;i<(pass?planner.fixed:planner.count);i++){
  Part shown=planner.parts[i];shown.bounds=on_screen(i);const Part *a=&shown;
  if(a->bounds.y>planner.height||a->bounds.y+a->bounds.h<0)continue;
  painting_part=i;
  if(a->kind!=EDIT){
   paint_part(c,p,a,i==hover);
   if(i==planner.focus){Box f=a->bounds;
    if(a->kind==DAY){int cx=f.x+f.w/2,cy=f.y+(a->glyph?19:18),r=a->glyph?20:18;f=box(cx-r,cy-r,2*r,2*r);}
    int rad=a->kind==SWITCH||a->kind==DAY?f.h/2:a->style==ICON_BUTTON?f.h/2:radius_of(p,RADIUS_CONTROL);
    rim(c,box(f.x-3,f.y-3,f.w+6,f.h+6),rad+3,p.accent);rim(c,box(f.x-2,f.y-2,f.w+4,f.h+4),rad+2,p.accent);}
   continue;}
  /* Placeholder of an empty field, seen through the transparent field. */
  const char *value=field_buffer(a->id,NULL);
  Box fb=box(a->bounds.x+3,a->bounds.y,a->bounds.w-6,a->bounds.h);
  if(planner.paint_fields&&!(a->flags&1)&&value){
   /* The field drawn on the glass: text or placeholder, selection and cursor. */
   bool centred=a->align==CENTER,focused=planner.caret_id==a->id;
   /* Typed text takes its side from its first letter: Latin from the left, Persian from the right (addresses always from the left). */
   bool ltr=!centred&&(a->align==TRAILING||starts_latin(value));
   int width=value[0]?text_width(c,value,a->size,a->bold):0;if(width>fb.w)width=fb.w;
   int start=centred?fb.x+(fb.w-width)/2:ltr?fb.x:fb.x+fb.w-width;
   if(focused&&planner.select_all&&value[0])fill(c,box(start-3,fb.y+3,width+6,fb.h-6),5,p.tint);
   text_direction=centred?0:ltr?1:2;
   if(value[0])type(c,fb,value,a->size,a->bold,p.ink,centred?CENTER:ltr?TRAILING:LEADING,false);
   else if(a->text[0])type(c,fb,a->text,a->size,REGULAR,p.muted,centred?CENTER:ltr?TRAILING:LEADING,false);
   text_direction=0;
   if(focused&&planner.caret_on&&!planner.select_all){
    char prefix[256];int n=planner.caret_byte;if(n<0)n=0;if(n>(int)strlen(value))n=(int)strlen(value);if(n>255)n=255;
    memcpy(prefix,value,n);prefix[n]=0;int pw=n?text_width(c,prefix,a->size,a->bold):0;
    /* Persian fields grow leftwards from the right edge; centred ones are numbers, left to right. */
    int x=centred||ltr?start+pw:(value[0]?start+width-pw:fb.x+fb.w);
    if(x<fb.x)x=fb.x;if(x>fb.x+fb.w)x=fb.x+fb.w;
    fill(c,box(x,fb.y+5,2,fb.h-10),1,p.accent);
   }
  }
  else if(planner.paint_placeholders&&value&&!value[0]&&a->text[0])
   type(c,fb,a->text,a->size,REGULAR,p.muted,a->align==CENTER?CENTER:LEADING,false);
 }
 }
 painting_part=-1;
 if(scroll_most()>0){   /* where the window is in the page */
  int track=planner.height-BAR_HEIGHT-12,thumb=track*planner.height/planner.content_height;if(thumb<28)thumb=28;
  int top=BAR_HEIGHT+6+(track-thumb)*planner.scroll/scroll_most();
  fill(c,box(WIDTH-7,top,4,thumb),2,with_alpha(p.ink,p.dark?70:60));
 }
 if(planner.feedback[0]){   /* a small notice at the bottom; the platform clears it after FEEDBACK_MS */
  int w=text_width(c,planner.feedback,CAPTION,REGULAR)+32;if(w>CONTENT)w=CONTENT;
  Box b=box((WIDTH-w)/2,planner.height-30-12,w,30);glass(c,b,15,p);
  type(c,b,planner.feedback,CAPTION,REGULAR,p.ink,CENTER,false);
 }
}

/* ---------- reminders ---------- */
static int clock_minute(const char *s){
 char ascii[12];int n=0;
 for(const unsigned char *p=(const unsigned char*)s;*p;p++){
  if(n>=5)return -1;
  if(*p==0xdb&&p[1]>=0xb0&&p[1]<=0xb9){ascii[n++]='0'+(p[1]&15);p++;}
  else if(*p==0xd9&&p[1]>=0xa0&&p[1]<=0xa9){ascii[n++]='0'+(p[1]&15);p++;}
  else if((*p>='0'&&*p<='9')||*p==':')ascii[n++]=*p;
  else return -1;
 }
 ascii[n]=0;if(n<4||ascii[n-3]!=':')return -1;
 for(int i=0;i<n;i++)if(i!=n-3&&(ascii[i]<'0'||ascii[i]>'9'))return -1;
 int h=atoi(ascii),m=atoi(ascii+n-2);if(h>23||m>59)return -1;return h*60+m;
}
static const char *add_reminder(const char *title,const char *clock){
 int m=clock_minute(clock);
 if(!title[0]||strlen(title)>=sizeof(reminders[0].title)||m<0)return "عنوان و ساعت معتبر وارد کنید.";
 for(int i=0;i<MAX_REMINDERS;i++)if(!reminders[i].title[0]){
  Reminder *r=&reminders[i];r->day=planner.note_day?planner.note_day:planner.day;r->minute=m;r->repeat=planner.repeat;r->last=0;r->lead=planner.lead;r->lead_last=0;
  memcpy(r->title,title,strlen(title)+1);return "یادآور ذخیره شد.";}
 return "فهرست یادآورها پر است.";
}
static void shift_month(int direction){
 Date d=from_day(PERSIAN,planner.day);d.m+=direction;
 if(d.m==0){d.m=12;d.y--;}
 if(d.m==13){d.m=1;d.y++;}
 while(d.d){int j=to_day(PERSIAN,d);if(j){planner.day=j;return;}d.d--;}
}
static void next_caption(unsigned mask,time_t now,char *out,size_t size){
 out[0]=0;if((mask&264)!=264||!next_start||next_start<now)return;
 struct tm t=*localtime(&next_start);char buf[1340];long minutes=(long)((next_start-now+59)/60);
 snprintf(buf,sizeof(buf),"قرار بعدی ـ %s ـ %02d:%02d ـ %ld دقیقه دیگر",next_title,t.tm_hour,t.tm_min,minutes);
 persian_text(buf,out,size);
}

/* ---------- the macOS widgets ---------- */
/* What the widgets in the macOS widget gallery show (mac/widgets), as JSON: three days from today
   (dates, events, prayer times, weather) and the month of today and the next. The app writes it
   into the widget extension's own folder; the widgets read it, and work out the plain dates
   themselves when it is missing. */
typedef struct {char *s;size_t n,w;} Json;
static void jraw(Json *o,const char *t){size_t k=strlen(t);if(o->w+k<o->n){memcpy(o->s+o->w,t,k);o->w+=k;o->s[o->w]=0;}}
static void jstr(Json *o,const char *t){   /* a quoted, escaped string */
 jraw(o,"\"");for(const unsigned char *q=(const unsigned char*)t;*q;q++){char e[8];
  if(*q=='"'||*q=='\\'){e[0]='\\';e[1]=(char)*q;e[2]=0;}else if(*q<0x20)snprintf(e,sizeof(e),"\\u%04x",*q);else{e[0]=(char)*q;e[1]=0;}jraw(o,e);}
 jraw(o,"\"");}
static void jkey(Json *o,const char *k,const char *v){jstr(o,k);jraw(o,":");jstr(o,v);}
static void jnum(Json *o,const char *k,long long v){char b[48];jstr(o,k);snprintf(b,sizeof(b),":%lld",v);jraw(o,b);}
static void jcolor(Json *o,const char *k,int light,int dark){char b[64];jstr(o,k);snprintf(b,sizeof(b),":[\"#%06x\",\"#%06x\"]",light&0xffffff,dark&0xffffff);jraw(o,b);}
static long long day_start(int j){Date g=from_day(GREGORIAN,j);struct tm t={0};t.tm_year=g.y-1900;t.tm_mon=g.m-1;t.tm_mday=g.d;t.tm_isdst=-1;return (long long)mktime(&t);}
static size_t widget_json(unsigned mask,char *out,size_t n){
 Json o={out,n,0};out[0]=0;int now=today();Palette l=palette(false),d=palette(true);
 jraw(&o,"{\"v\":1,");
 jcolor(&o,"accent",l.accent,d.accent);jraw(&o,",");jcolor(&o,"red",l.red,d.red);jraw(&o,",");
 jkey(&o,"city",current_city()->fa);jraw(&o,",\"days\":[");
 for(int k=0;k<3;k++){int j=now+k;char buf[RP_TEXT],v[160],num[32];
  if(k)jraw(&o,",");jraw(&o,"{");jnum(&o,"start",day_start(j));jraw(&o,",");
  summary(j,mask&~(unsigned)FUN_ALL,buf);char weekday[64]="";sscanf(buf,"%63[^\n]",weekday);jkey(&o,"weekday",weekday);jraw(&o,",");
  {char *sky=strstr(buf,"\n# آسمان");if(sky)*sky=0;}   /* events only, not the sky */
  day_number(j,num);jkey(&o,"day",num);jraw(&o,",");
  date_label(PERSIAN,j,0,v,sizeof(v));jkey(&o,"date",v);jraw(&o,",");
  {const char *sp=strchr(v,' ');jkey(&o,"month",sp?sp+1:v);jraw(&o,",");}   /* "آذر ۱۴۰۵" */
  date_label(GREGORIAN,j,0,v,sizeof(v));jkey(&o,"greg",v);jraw(&o,",");
  date_label(HIJRI,j,0,v,sizeof(v));jkey(&o,"hijri",v);jraw(&o,",");
  jnum(&o,"holiday",(mask&128)&&day_holiday(j)==1?1:(j+2)%7==6);jraw(&o,",\"events\":[");
  {int e=0;for(char *line=strtok(buf,"\n");line;line=strtok(NULL,"\n"))if(!strncmp(line,"• ",strlen("• "))&&e<6){if(e++)jraw(&o,",");jstr(&o,line+strlen("• "));}}
  jraw(&o,"],\"prayers\":[");
  if(!planner.prayer_off){const int *ids;const char *const *names;prayer_rows(&ids,&names);time_t t[PRAYER_TIMES];day_prayers(j,t);
   for(int q=0;q<6;q++){char a[32];city_clock_fa(t[ids[q]],a,sizeof(a));if(q)jraw(&o,",");jraw(&o,"{");jkey(&o,"name",names[q]);jraw(&o,",");jkey(&o,"time",a);jraw(&o,",");jnum(&o,"at",(long long)t[ids[q]]);jraw(&o,"}");}}
  jraw(&o,"]");
  {char temp[32],words[160];int code,day;if(weather_for(j,temp,sizeof(temp),words,sizeof(words),&code,&day)){
    jraw(&o,",\"weather\":{");jkey(&o,"temp",temp);jraw(&o,",");jkey(&o,"words",words);jraw(&o,",");jnum(&o,"code",code);jraw(&o,",");jnum(&o,"day",day);jraw(&o,"}");}}
  jraw(&o,"}");}
 jraw(&o,"],\"months\":[");
 for(int m=0;m<2;m++){Date t=from_day(PERSIAN,now);int y=t.y,mo=t.m+m;if(mo>12){mo=1;y++;}
  int first=to_day(PERSIAN,(Date){y,mo,1});if(!first)break;int last=first;while(from_day(PERSIAN,last+1).m==mo)last++;
  char title[160];date_label(PERSIAN,first,0,title,sizeof(title));const char *sp=strchr(title,' ');
  if(m)jraw(&o,",");jraw(&o,"{");jkey(&o,"title",sp?sp+1:title);jraw(&o,",");jnum(&o,"offset",(first+2)%7);jraw(&o,",");jnum(&o,"start",day_start(first));jraw(&o,",\"days\":[");
  for(int j=first;j<=last;j++){char num[32];day_number(j,num);if(j>first)jraw(&o,",");jraw(&o,"{");jkey(&o,"n",num);jraw(&o,",");
   jnum(&o,"h",(mask&128)&&day_holiday(j)==1?1:(j+2)%7==6);jraw(&o,",");jnum(&o,"r",day_has_reminder(j)?1:0);jraw(&o,"}");}
  jraw(&o,"]}");}
 jraw(&o,"]}");return o.w;
}
#endif
