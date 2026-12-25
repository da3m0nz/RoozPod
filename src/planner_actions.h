/* What each control in the main window does. Backends supply Platform. */
typedef struct {
 int (*save)(void);                 /* persist appearance, alert and reminders */
 int (*startup)(int enable);        /* launch at login */
 int (*copy)(const char *utf8);     /* clipboard */
 void (*notify)(const char *kind,const char *title,const char *detail,int sound); /* user notification */
 void (*set_mask)(unsigned mask);   /* persist display options and refresh */
 int (*save_feeds)(const char *utf8);
 void (*open_url)(const char *url);
 void (*quit)(void);
 void (*hotkey)(void);                     /* apply planner.no_hotkey */
 int (*export_text)(const char *utf8);     /* save a file the user chooses; 1 saved, 0 cancelled, -1 failed */
 int (*import_text)(char *out,size_t cap); /* read a file the user chooses; same results */
 void (*fetch_fun)(void);                  /* download the entertainment calendar now */
 void (*stickies)(void);                   /* show, move or remove the sticky notes to match the notes */
 void (*format)(int kind);                 /* format_note() on the note field's selection */
 void (*check_update)(void);               /* look for a new release now */
 void (*install_update)(void);             /* download the new release's installer and open it */
 void (*widget)(void);                     /* show, update or remove the desktop calendar */
 void (*fetch_weather)(void);              /* ask for the forecast (weather_request), then weather_arrived() */
 void (*open_file)(const char *name,const char *utf8);
 void (*sync)(int what);                   /* reminders and notes through a cloud folder: 0 turned on or off, 1 choose the folder */   /* write a temporary file and open it with its app (an .ics in the calendar) */
 bool (*paste)(char *out,size_t n);
 void (*full)(int on);                     /* the full window (1) or the small one (0) */        /* the text on the clipboard, as UTF-8 (the tools change it and copy it back) */
} Platform;

static void feedback(const char *s){snprintf(planner.feedback,sizeof(planner.feedback),"%s",s);}
static const char sources_url[]="https://github.com/da3m0nz/RoozPod/blob/main/SOURCES.md";
static const char releases_url[]="https://github.com/da3m0nz/RoozPod/releases/latest";
static const char fun_url[]="https://raw.githubusercontent.com/da3m0nz/RoozPod/data/entertainment.tsv";
static const char releases_api[]="https://api.github.com/repos/da3m0nz/RoozPod/releases/latest";

/* Version numbers "1.2.3" or "v1.2.3": positive when a is newer than b. */
static int version_compare(const char *a,const char *b){
 int x[3]={0},y[3]={0};if(*a=='v')a++;if(*b=='v')b++;
 sscanf(a,"%d.%d.%d",&x[0],&x[1],&x[2]);sscanf(b,"%d.%d.%d",&y[0],&y[1],&y[2]);
 for(int i=0;i<3;i++)if(x[i]!=y[i])return x[i]-y[i];
 return 0;
}
/* Called by the backend with the body of the GitHub "latest release" reply.
   Returns true when a newer version was found for the first time. */
static bool release_checked(const char *json){
 const char *tag=json?strstr(json,"\"tag_name\""):NULL;if(!tag){planner.update_state=3;return false;}
 tag=strchr(tag+10,'"');if(!tag)return false;tag++;
 char found[32];size_t n=0;while(tag[n]&&tag[n]!='"'&&n<sizeof(found)-1){found[n]=tag[n];n++;}found[n]=0;
 if(version_compare(found,RP_VERSION)<=0){planner.update_state=2;return false;}
 planner.update_state=0;
 if(!strcmp(found,planner.update_tag))return false;
 snprintf(planner.update_tag,sizeof(planner.update_tag),"%s",found);return true;
}
static void announce_update(Platform p){
 char raw[96],fa[160],title[200];snprintf(raw,sizeof(raw),"%s",planner.update_tag[0]=='v'?planner.update_tag+1:planner.update_tag);persian_text(raw,fa,sizeof(fa));
 snprintf(title,sizeof(title),"روزپاد %s منتشر شد",fa);
 p.notify("نسخهٔ تازه",title,"برای دیدن تغییرات و دریافت، کلیک کنید.",0);
}

/* Reminder backups are plain UTF-8 text, one reminder a line:
   Persian date, time, repeat (0 once, 1 monthly, 2 yearly), early alert, title. */
static const char backup_header[]="RoozPod reminders 1";
static void reminders_to_text(char *out,size_t n){
 size_t len=(size_t)snprintf(out,n,"%s\n",backup_header);
 for(int i=0;i<MAX_REMINDERS&&len<n;i++){const Reminder *r=&reminders[i];if(!r->title[0])continue;
  Date d=from_day(PERSIAN,r->day);
  len+=(size_t)snprintf(out+len,n-len,"%04d/%02d/%02d\t%02d:%02d\t%d\t%d\t%s%s%s\n",d.y,d.m,d.d,r->minute/60,r->minute%60,r->repeat,reminder_lead(r)|(r->lead&REMINDER_COUNTDOWN),r->title,reminder_notes[i][0]?"\t":"",reminder_notes[i]);}   /* the note, if any, after a tab */
}
/* Adds the reminders of a backup that are not already here; returns how many, or -1. */
static int reminders_from_text(const char *text){
 if(strncmp(text,backup_header,strlen(backup_header)))return -1;
 int added=0;const char *line=strchr(text,'\n');
 while(line&&*++line){
  const char *end=strchr(line,'\n');size_t len=end?(size_t)(end-line):strlen(line);
  char row[400];if(len<sizeof(row)){memcpy(row,line,len);row[len]=0;if(len&&row[len-1]=='\r')row[len-1]=0;
   Date d;int h,m,repeat,lead,at=0;
   if(sscanf(row,"%d/%d/%d\t%d:%d\t%d\t%d\t%n",&d.y,&d.m,&d.d,&h,&m,&repeat,&lead,&at)==7&&at&&row[at]){
    int day=to_day(PERSIAN,d);char *title=row+at,*note=strchr(title,'\t');if(note)*note++=0;
    bool known=false;for(int i=0;i<MAX_REMINDERS;i++)if(reminders[i].title[0]&&reminders[i].day==day&&reminders[i].minute==h*60+m&&!strcmp(reminders[i].title,title))known=true;
    if(day&&h>=0&&h<24&&m>=0&&m<60&&repeat>=0&&repeat<5&&lead>=0&&lead<=(2|REMINDER_COUNTDOWN)&&(lead&3)<3&&strlen(title)<sizeof(reminders[0].title)&&!known)
     for(int i=0;i<MAX_REMINDERS;i++)if(!reminders[i].title[0]){Reminder *r=&reminders[i];memset(r,0,sizeof(*r));
      r->day=day;r->minute=h*60+m;r->repeat=repeat;r->lead=lead;memcpy(r->title,title,strlen(title)+1);snprintf(reminder_notes[i],sizeof(reminder_notes[0]),"%s",note?note:"");added++;break;}
   }}
  line=end;
 }
 return added;
}

/* ---------- sync ---------- */
/* Reminders and notes as one text file in a cloud folder (iCloud Drive, OneDrive…), so two computers share them;
   the newer file wins. Notes keep their colour, pin and day; line breaks and tabs are escaped. */
static const char sync_header[]="RoozPod sync 1";
static void sync_to_text(char *out,size_t n){
 size_t w=(size_t)snprintf(out,n,"%s\n",sync_header);
 for(int i=0;i<MAX_REMINDERS&&w<n;i++){const Reminder *r=&reminders[i];if(!r->title[0])continue;Date d=from_day(PERSIAN,r->day);
  w+=(size_t)snprintf(out+w,n-w,"R\t%04d/%02d/%02d\t%02d:%02d\t%d\t%d\t%s%s%s\n",d.y,d.m,d.d,r->minute/60,r->minute%60,r->repeat,reminder_lead(r)|(r->lead&REMINDER_COUNTDOWN),r->title,reminder_notes[i][0]?"\t":"",reminder_notes[i]);}
 for(int i=0;i<MAX_MEMOS&&w<n;i++){const Memo *m=&memos[i];if(!m->text[0])continue;
  Date d=memo_day[i]?from_day(PERSIAN,memo_day[i]):(Date){0,0,0};
  w+=(size_t)snprintf(out+w,n-w,"N\t%d\t%d\t%04d/%02d/%02d\t",m->color,m->pinned,d.y,d.m,d.d);
  for(const char *q=m->text;*q&&w+3<n;q++){if(*q=='\n'){out[w++]='\\';out[w++]='n';}else if(*q=='\t'){out[w++]='\\';out[w++]='t';}else if(*q=='\\'){out[w++]='\\';out[w++]='\\';}else out[w++]=*q;}
  if(w+1<n)out[w++]='\n';out[w<n?w:n-1]=0;}
 if(w>=n)w=n-1;out[w]=0;
}
/* Replaces the reminders and notes with the file's; false if it is not a sync file. Where a note was left on the desktop stays. */
static bool sync_from_text(const char *text){
 if(strncmp(text,sync_header,strlen(sync_header)))return false;
 static Reminder rs[MAX_REMINDERS];static Memo ms[MAX_MEMOS];static int ds[MAX_MEMOS];static char ns[MAX_REMINDERS][120];memset(rs,0,sizeof(rs));memset(ms,0,sizeof(ms));memset(ds,0,sizeof(ds));memset(ns,0,sizeof(ns));
 int nr=0,nm=0;
 for(const char *line=strchr(text,'\n');line&&*++line;line=strchr(line,'\n')){
  const char *end=strchr(line,'\n');size_t len=end?(size_t)(end-line):strlen(line);static char row[MEMO_TEXT*2+64];if(len>=sizeof(row))continue;memcpy(row,line,len);row[len]=0;if(len&&row[len-1]=='\r')row[len-1]=0;
  Date d;int a,b,c,e,at=0;
  if(row[0]=='R'&&nr<MAX_REMINDERS&&sscanf(row,"R\t%d/%d/%d\t%d:%d\t%d\t%d\t%n",&d.y,&d.m,&d.d,&a,&b,&c,&e,&at)==7&&at&&row[at]){
   char *note=strchr(row+at,'\t');if(note)*note++=0;if(strlen(row+at)>=sizeof(rs[0].title))continue;
   Reminder *r=&rs[nr];r->day=to_day(PERSIAN,d);r->minute=a*60+b;r->repeat=c>=0&&c<5?c:0;r->lead=e>=0&&e<=(2|REMINDER_COUNTDOWN)&&(e&3)<3?e:0;snprintf(r->title,sizeof(r->title),"%s",row+at);
   snprintf(ns[nr],sizeof(ns[0]),"%s",note?note:"");if(r->day)nr++;else{memset(r,0,sizeof(*r));ns[nr][0]=0;}}
  else if(row[0]=='N'&&nm<MAX_MEMOS&&sscanf(row,"N\t%d\t%d\t%d/%d/%d\t%n",&a,&b,&d.y,&d.m,&d.d,&at)==5&&at){
   Memo *m=&ms[nm];m->color=a&3;m->pinned=b?1:0;size_t w=0;
   for(const char *q=row+at;*q&&w+1<sizeof(m->text);q++){if(*q=='\\'&&q[1]){q++;m->text[w++]=*q=='n'?'\n':*q=='t'?'\t':*q;}else m->text[w++]=*q;}
   m->text[w]=0;ds[nm]=d.y?to_day(PERSIAN,d):0;
   for(int k=0;k<MAX_MEMOS;k++)if(memos[k].text[0]&&!strcmp(memos[k].text,m->text)){m->x=memos[k].x;m->y=memos[k].y;}   /* where it sat on this desktop */
   if(m->text[0])nm++;}
 }
 memcpy(reminders,rs,sizeof(rs));memcpy(reminder_notes,ns,sizeof(ns));memcpy(memos,ms,sizeof(ms));memcpy(memo_day,ds,sizeof(ds));reminders_loaded();return true;
}
/* Turning sync on where a file already is: the two sets together, nothing lost. */
static void sync_merge(const char *text){
 static Reminder lr[MAX_REMINDERS];static Memo lm[MAX_MEMOS];static int ld[MAX_MEMOS];static char ln[MAX_REMINDERS][120];
 memcpy(lr,reminders,sizeof(lr));memcpy(ln,reminder_notes,sizeof(ln));memcpy(lm,memos,sizeof(lm));memcpy(ld,memo_day,sizeof(ld));
 if(!sync_from_text(text))return;
 for(int i=0;i<MAX_REMINDERS;i++)if(lr[i].title[0]){bool have=false;
  for(int k=0;k<MAX_REMINDERS;k++)if(reminders[k].title[0]&&reminders[k].day==lr[i].day&&reminders[k].minute==lr[i].minute&&!strcmp(reminders[k].title,lr[i].title))have=true;
  if(!have)for(int k=0;k<MAX_REMINDERS;k++)if(!reminders[k].title[0]){reminders[k]=lr[i];memcpy(reminder_notes[k],ln[i],sizeof(ln[i]));break;}}
 for(int i=0;i<MAX_MEMOS;i++)if(lm[i].text[0]){bool have=false;for(int k=0;k<MAX_MEMOS;k++)if(!strcmp(memos[k].text,lm[i].text))have=true;
  if(!have)for(int k=0;k<MAX_MEMOS;k++)if(!memos[k].text[0]){memos[k]=lm[i];memo_day[k]=ld[i];break;}}
 reminders_loaded();
}
/* "Remind me later" on a reminder notice. */
static struct {time_t at;char title[256],detail[320];} snoozed;
enum { SNOOZE_SECONDS=600 };
static void snooze_notice(const char *title,const char *detail){
 snoozed.at=time(NULL)+SNOOZE_SECONDS;snprintf(snoozed.title,sizeof(snoozed.title),"%s",title);snprintf(snoozed.detail,sizeof(snoozed.detail),"%s",detail?detail:"");
}

/* The backend received the entertainment calendar; returns true if it is valid (then cache it). */
static bool fun_received(const char *body,size_t n){
 planner.fun_busy=0;
 int count=body?entertainment_load(body,n):-1;
 planner.fun_failed=count<0;if(count>=0)planner.fun_time=(long long)time(NULL);
 return count>=0;
}
/* Whether to download again: once a day while a category is on. */
static bool fun_due(unsigned mask){
 return (mask&FUN_ALL)&&!planner.fun_busy&&time(NULL)-(time_t)planner.fun_time>(planner.fun_failed?3600:12*3600);
}

static void open_page(int page){
 set_page(page);planner.year_grid=0;
 if(page==CONVERT&&!planner.conv_day)planner.conv_day=planner.day;
 /* Reminders are nearly always for later: start at tomorrow, or the day chosen in the calendar if later. */
 if(page==NOTES)planner.note_day=planner.day>today()?planner.day:today()+1;
 if(page==CONVERT&&!planner.conv_day2)planner.conv_day2=today();
 if(page==CONVERT&&!planner.birth_day){Date d=from_day(PERSIAN,today());d.y-=30;planner.birth_day=to_day(PERSIAN,d);}
 planner.fields_dirty=true;
 if(page==FEEDS){
  draft_feeds[0]=0;
  for(int i=0;i<saved_feeds.n;i++){size_t n=strlen(draft_feeds);snprintf(draft_feeds+n,sizeof(draft_feeds)-n,"%s%s",i?"\n":"",saved_feeds.url[i]);}
 }
}

/* Called after a field changes; returns true if the layout depends on it. */
static bool planner_field_changed(int id){return id==QUERY_FIELD||id==DATE_FIELD||id==CITY_FIELD||id==LOAN_FIELD||id==CHECK_FIELD;}   /* the page follows what is typed */

static void planner_action(Platform p,int id,unsigned mask){
 Planner *v=&planner;
 feedback("");
 /* Deleting asks first (the ui-design rules: confirm what cannot be undone). */
 bool deleting=(id>=DELETE_FIRST&&id<DELETE_FIRST+MAX_REMINDERS)||(id>=MEMO_DELETE_FIRST&&id<MEMO_DELETE_FIRST+MAX_MEMOS);
 if(deleting&&v->confirm_id!=id){v->confirm_id=id;return;}
 v->confirm_id=0;
 if(id==GO_SETTINGS)open_page(GENERAL);
 else if(id>=TAB_MONTH&&id<=TAB_CONVERT){int day=v->day;bool from_month=v->page==MONTH;open_page(MONTH+id-TAB_MONTH);if(id==TAB_NOTES&&from_month)v->note_day=day;}   /* a new reminder on the day chosen in the calendar */
 else if(id==GO_BACK){int parent=parent_page(v->page);v->city_pick=0;open_page(parent<0?MONTH:parent);}
 else if(id==PREV_MONTH||id==NEXT_MONTH){if(v->week_view)v->day+=id==PREV_MONTH?-7:7;else shift_month(id==PREV_MONTH?-1:1);}
 else if(id==VIEW_FIRST||id==VIEW_FIRST+1)v->week_view=id-VIEW_FIRST;
 else if(id>=WEEK_DAY_FIRST&&id<WEEK_DAY_FIRST+7)v->day=v->day-(v->day+2)%7+id-WEEK_DAY_FIRST;
 else if(id==TODAY_BTN){v->day=today();if(v->page!=MONTH)open_page(MONTH);}
 else if(id>DAY_FIRST&&id<=DAY_FIRST+31)v->day+=id-DAY_FIRST-from_day(PERSIAN,v->day).d;
 else if(id>=COPY_CAL_FIRST&&id<COPY_CAL_FIRST+3)v->cal=id-COPY_CAL_FIRST;
 else if(id==COPY_TEXT||id==COPY_NUMBER){
  char text[200];date_label(v->cal,v->day,id==COPY_NUMBER,text,sizeof(text));
  feedback(p.copy(text)?"تاریخ کپی شد.":"کپی تاریخ انجام نشد.");
 }
 else if(id>=REPEAT_FIRST&&id<REPEAT_FIRST+3)v->repeat=id-REPEAT_FIRST;
 else if(id>=REPEAT2_FIRST&&id<REPEAT2_FIRST+5)v->repeat=repeat_order[id-REPEAT2_FIRST];
 else if(id==MEMO_DAY_SWITCH){v->memo_link=!v->memo_link;if(v->memo_link&&!v->memo_link_day)v->memo_link_day=v->day;}
 else if(id>=NOTE_FOUND_FIRST&&id<NOTE_FOUND_FIRST+MAX_MEMOS&&memos[id-NOTE_FOUND_FIRST].text[0]){int i=id-NOTE_FOUND_FIRST;   /* a note found: open it */
  open_page(MEMOS);v->memo_editing=i+1;snprintf(draft_memo,sizeof(draft_memo),"%s",memos[i].text);v->memo_color=memos[i].color;v->memo_link=memo_day[i]!=0;v->memo_link_day=memo_day[i];v->fields_dirty=true;}
 else if(id==SAVE_NOTE){
  Reminder backup[MAX_REMINDERS];memcpy(backup,reminders,sizeof(backup));
  note_clock(draft_clock,sizeof(draft_clock));   /* the time from its wheels */
  feedback(add_reminder(draft_title,draft_clock));
  if(!memcmp(backup,reminders,sizeof(backup)))return;
  for(char *q=draft_note;*q;q++)if(*q=='\t'||*q=='\n')*q=' ';   /* one line: the backup keeps it after a tab */
  int slot=-1;for(int i=0;i<MAX_REMINDERS&&slot<0;i++)if(memcmp(&backup[i],&reminders[i],sizeof(Reminder)))slot=i;   /* the new one gets its note */
  char old_note[120]="";if(slot>=0){memcpy(old_note,reminder_notes[slot],sizeof(old_note));snprintf(reminder_notes[slot],sizeof(reminder_notes[0]),"%s",draft_note);}
  if(p.save()){draft_title[0]=0;draft_note[0]=0;v->fields_dirty=true;}
  else{memcpy(reminders,backup,sizeof(backup));if(slot>=0)memcpy(reminder_notes[slot],old_note,sizeof(old_note));feedback("ذخیره انجام نشد.");}
 }
 else if(id==MORE_NOTES)v->note_page++;
 else if(id>=DELETE_FIRST&&id<DELETE_FIRST+MAX_REMINDERS){
  int i=id-DELETE_FIRST;Reminder old=reminders[i];memset(&reminders[i],0,sizeof(Reminder));char old_note[120];memcpy(old_note,reminder_notes[i],sizeof(old_note));reminder_notes[i][0]=0;
  if(!p.save()){reminders[i]=old;memcpy(reminder_notes[i],old_note,sizeof(old_note));feedback("حذف انجام نشد.");}else feedback("یادآور حذف شد.");
 }
 else if(id>=THEME_FIRST&&id<THEME_FIRST+3){
  int old=v->appearance;v->appearance=id-THEME_FIRST;
  if(!p.save()){v->appearance=old;feedback("ذخیره انجام نشد.");}
 }
 else if(id==LOGIN_SWITCH){if(p.startup(!v->login))v->login=!v->login;else feedback("تغییر اجرای خودکار انجام نشد.");}
 else if(id==ALERT_SWITCH){v->alert=!v->alert;if(!p.save()){v->alert=!v->alert;feedback("ذخیره انجام نشد.");}}
 else if(id==OPEN_CALENDARS)open_page(CALENDARS);
 else if(id==OPEN_EVENTS)open_page(EVENTS);
 else if(id==OPEN_FEEDS)open_page(FEEDS);
 else if(id==SAVE_FEEDS){
  if(p.save_feeds(draft_feeds)){open_page(v->onboarded?EVENTS:ONBOARD);feedback("نشانی‌ها ذخیره شد.");}
  else feedback("تا پنج نشانی HTTPS معتبر، هر کدام در یک سطر وارد کنید.");
 }
 else if(id==OPEN_SOURCES)p.open_url(sources_url);
 else if(id==OPEN_PRAYER)open_page(PRAYER);
 else if(id==OPEN_CITIES){v->city_query[0]=0;v->city_pick=4;open_page(CITIES);}
 else if(id==OPEN_LOCATION){v->city_query[0]=0;v->city_pick=1;open_page(CITIES);}
 else if(id==PRAYER_SWITCH){v->prayer_off=!v->prayer_off;p.save();}
 else if(id==AZAN_SWITCH){v->azan=!v->azan;p.save();}
 else if(id>=BOARD_ALPHA_FIRST&&id<BOARD_ALPHA_FIRST+4){v->board_alpha=id-BOARD_ALPHA_FIRST;p.save();}
 else if(id>=HOVER_ALPHA_FIRST&&id<HOVER_ALPHA_FIRST+4){v->hover_alpha=id-HOVER_ALPHA_FIRST;p.save();}
 else if(id==MOTION_SWITCH){v->still=!v->still;p.save();}
 else if(id==OUTSIDE_SWITCH){v->close_outside=!v->close_outside;p.save();}
 else if(id==YEAR_PREV||id==YEAR_NEXT)v->year_base+=id==YEAR_NEXT?10:-10;
 else if(id==YEAR_CLOSE)v->year_grid=0;
 else if(id>=YEAR_FIRST&&id<YEAR_FIRST+10&&v->year_grid>0){   /* a year chosen: the same day and month in it */
  int k=v->year_grid-1,cal=picker_cal();Date d=from_day(cal,*picker_ref(k));d.y=v->year_base+id-YEAR_FIRST;
  int len=month_length(cal,d.y,d.m);if(d.d>len)d.d=len;int j=to_day(cal,d);if(j)*picker_ref(k)=j;v->year_grid=0;}
 else if(id==WIDGET_SWITCH||id==WIDGET2_SWITCH||id==WIDGET3_SWITCH){v->widget^=id==WIDGET_SWITCH?1:id==WIDGET2_SWITCH?2:4;p.save();if(p.widget)p.widget();}
 else if(id>=BAR_FIRST&&id<BAR_FIRST+3){v->bar_extra=id-BAR_FIRST;p.save();}
 else if(id==WEATHER_ALERT_SWITCH){v->no_weather_alert=!v->no_weather_alert;p.save();}
 else if(id==WEATHER_SWITCH){v->no_weather=!v->no_weather;v->weather_tried=0;p.save();if(p.widget)p.widget();}
 else if(id>=UP_REMIND_FIRST&&id<UP_REMIND_FIRST+300&&id-UP_REMIND_FIRST<up_rows_n){   /* a bell in «پیش رو» */
  int k=id-UP_REMIND_FIRST,r=reminder_for(up_rows[k].j,up_rows[k].title);
  if(r>=0){memset(&reminders[r],0,sizeof(Reminder));reminder_notes[r][0]=0;reminders_loaded();p.save();feedback("یادآور برداشته شد.");}
  else{int free_slot=-1;for(int i=0;i<MAX_REMINDERS&&free_slot<0;i++)if(!reminders[i].title[0])free_slot=i;
   if(free_slot<0)feedback("فهرست یادآورها پر است.");
   else{Reminder *n=&reminders[free_slot];memset(n,0,sizeof(*n));reminder_notes[free_slot][0]=0;n->day=up_rows[k].j;n->minute=9*60;n->repeat=0;n->lead=0;
    snprintf(n->title,sizeof(n->title),"%s",up_rows[k].title);reminders_loaded();p.save();feedback("یادآور برای ساعت ۹ صبح همان روز گذاشته شد.");}}}
 else if(id>=CAL_ADD_FIRST&&id<CAL_ADD_FIRST+MAX_REMINDERS&&reminders[id-CAL_ADD_FIRST].title[0]){   /* a reminder into Google Calendar, iCloud or Outlook */
  const Reminder *r=&reminders[id-CAL_ADD_FIRST];int j=r->day;for(int k=today();k<today()+370;k++)if(reminder_matches(r,k)){j=k;break;}
  Date g=from_day(GREGORIAN,j);int h=r->minute/60,m=r->minute%60,e=r->minute+30;
  char start[32],end[32];snprintf(start,sizeof(start),"%04d%02d%02dT%02d%02d00",g.y,g.m,g.d,h,m);snprintf(end,sizeof(end),"%04d%02d%02dT%02d%02d00",g.y,g.m,g.d,e/60%24,e%60);
  bool google=false;for(int i=0;i<saved_feeds.n;i++)if(strstr(saved_feeds.url[i],"google.com"))google=true;
  if(google&&p.open_url){   /* Google Calendar's own page for a new event, filled in */
   char text[800];size_t w=0;for(const unsigned char *q=(const unsigned char*)r->title;*q&&w+4<sizeof(text);q++){
    if((*q>='a'&&*q<='z')||(*q>='A'&&*q<='Z')||(*q>='0'&&*q<='9')||*q=='-'||*q=='.'||*q=='_')text[w++]=(char)*q;else w+=(size_t)snprintf(text+w,sizeof(text)-w,"%%%02X",*q);}
   text[w]=0;char url[1200];snprintf(url,sizeof(url),"https://calendar.google.com/calendar/render?action=TEMPLATE&text=%s&dates=%s/%s",text,start,end);p.open_url(url);}
  else if(p.open_file){   /* an .ics: the system's calendar adds it (Calendar and iCloud on the Mac, Outlook on Windows) */
   time_t now=time(NULL);struct tm u=*gmtime(&now);char ics[1400];
   snprintf(ics,sizeof(ics),"BEGIN:VCALENDAR\r\nVERSION:2.0\r\nPRODID:-//RoozPod//FA\r\nBEGIN:VEVENT\r\nUID:%d-%d@roozpod\r\nDTSTAMP:%04d%02d%02dT%02d%02d%02dZ\r\nDTSTART:%s\r\nDTEND:%s\r\nSUMMARY:%s\r\n%sBEGIN:VALARM\r\nTRIGGER:-PT10M\r\nACTION:DISPLAY\r\nDESCRIPTION:%s\r\nEND:VALARM\r\nEND:VEVENT\r\nEND:VCALENDAR\r\n",
    j,r->minute,u.tm_year+1900,u.tm_mon+1,u.tm_mday,u.tm_hour,u.tm_min,u.tm_sec,start,end,r->title,r->repeat==2?"RRULE:FREQ=YEARLY\r\n":"",r->title);
   p.open_file("RoozPod-reminder.ics",ics);}
  feedback("یادآور به تقویم فرستاده شد.");}
 else if(id==SYNC_SWITCH){v->sync_on=!v->sync_on;if(p.sync)p.sync(0);p.save();}
 else if(id==SYNC_FOLDER&&p.sync){p.sync(1);p.save();}
 else if(id==DETAILS_MORE)v->details_day=v->details_day==v->day?0:v->day;
 else if(id==UPDATE_SWITCH){v->no_update_check=!v->no_update_check;p.save();}
 else if(id==GET_UPDATE)p.open_url(releases_url);
 else if(id==CHECK_UPDATE&&p.check_update&&v->update_state!=1){v->update_state=1;p.check_update();}
 else if(id==INSTALL_UPDATE&&p.install_update&&v->update_state!=4){v->update_state=4;v->update_progress=0;p.install_update();}
 else if(id==LATER_UPDATE)snprintf(v->update_later,sizeof(v->update_later),"%s",v->update_tag);
 else if(id>=METHOD_FIRST&&id<METHOD_FIRST+METHOD_COUNT){v->method=id-METHOD_FIRST;p.save();}
 else if(id>=ASR_FIRST&&id<ASR_FIRST+2){v->asr=id-ASR_FIRST;p.save();}
 else if(id>=CITY_FIRST&&id<CITY_FIRST+CITY_COUNT){int i=id-CITY_FIRST,pick=v->city_pick;v->city_pick=0;
  if(pick==2||pick==3){if(pick==2)v->clock2=i+1;else v->clock3=i+1;p.save();open_page(GENERAL);}   /* a clock */
  else if(pick==4){v->prayer_city=i+1;p.save();open_page(PRAYER);}                                 /* prayer times */
  else{v->city=i;p.save();open_page(v->onboarded?GENERAL:ONBOARD);}}                               /* your city */
 else if(id==CLOCK_NONE){int pick=v->city_pick;v->city_pick=0;
  if(pick==4){v->prayer_city=0;p.save();open_page(PRAYER);}else{if(pick==2)v->clock2=0;else v->clock3=0;p.save();open_page(GENERAL);}}
 else if(id==OPEN_CLOCK2||id==OPEN_CLOCK3){v->city_pick=id==OPEN_CLOCK2?2:3;v->city_query[0]=0;open_page(CITIES);}
 else if(id==CLOCK_SWITCH){v->no_clocks=!v->no_clocks;p.save();}
 else if(id==QUIT_APP)p.quit();
 else if(id==OPEN_THEMES)open_page(THEMES);
 else if(id>=THEME_FIRST_ID&&id<THEME_FIRST_ID+THEME_COUNT){v->theme=id-THEME_FIRST_ID;ui_theme=v->theme;p.save();}
 else if(id==MEMO_SAVE){v->link_open=0;
  if(!draft_memo[0]){feedback("متن یادداشت را بنویسید.");return;}
  int i=v->memo_editing-1;
  if(i<0||i>=MAX_MEMOS||!memos[i].text[0]){i=-1;for(int k=0;k<MAX_MEMOS;k++)if(!memos[k].text[0]){i=k;break;}}
  if(i<0){feedback("فهرست یادداشت‌ها پر است.");return;}
  bool fresh=!memos[i].text[0];snprintf(memos[i].text,sizeof(memos[i].text),"%s",draft_memo);memos[i].color=v->memo_color;
  memo_day[i]=v->memo_link?(v->memo_link_day?v->memo_link_day:v->day):0;v->memo_link=0;v->memo_link_day=0;
  if(fresh){memos[i].pinned=0;memos[i].x=memos[i].y=0;}
  draft_memo[0]=0;v->memo_editing=0;v->fields_dirty=true;
  feedback(p.save()?(fresh?"یادداشت ذخیره شد.":"تغییرات ذخیره شد."):"ذخیره انجام نشد.");if(p.stickies)p.stickies();
 }
 else if(id==MEMO_CANCEL){v->memo_link=0;v->memo_link_day=0;v->link_open=0;v->memo_editing=0;draft_memo[0]=0;v->fields_dirty=true;}
 else if(id>=MEMO_COLOR_FIRST&&id<MEMO_COLOR_FIRST+4)v->memo_color=id-MEMO_COLOR_FIRST;
 else if(id==MEMO_MORE)v->memo_page++;
 else if(id>=MEMO_FORMAT_FIRST&&id<MEMO_FORMAT_FIRST+5&&p.format)p.format(id-MEMO_FORMAT_FIRST);
 else if(id==MEMO_ITALIC&&p.format)p.format(7);   /* italic */
 else if(id==MEMO_FORMAT_FIRST+5){   /* a link: remember the selected words, then ask for the address */
  if(v->link_open)v->link_open=0;else{if(p.format)p.format(5);v->link_open=1;draft_link[0]=0;}v->fields_dirty=true;}
 else if(id==LINK_APPLY){
  if(strncmp(draft_link,"http://",7)&&strncmp(draft_link,"https://",8)&&strncmp(draft_link,"www.",4)){feedback("نشانی باید با https:// شروع شود.");return;}
  if(p.format)p.format(6);v->link_open=0;draft_link[0]=0;v->fields_dirty=true;}
 else if(id==LINK_CANCEL){v->link_open=0;draft_link[0]=0;v->fields_dirty=true;}
 else if(id>=MEMO_EDIT_FIRST&&id<MEMO_EDIT_FIRST+MAX_MEMOS){int i=id-MEMO_EDIT_FIRST;
  v->memo_editing=i+1;snprintf(draft_memo,sizeof(draft_memo),"%s",memos[i].text);v->memo_color=memos[i].color;v->memo_link=memo_day[i]!=0;v->memo_link_day=memo_day[i];v->fields_dirty=true;}
 else if(id>=MEMO_PIN_FIRST&&id<MEMO_PIN_FIRST+MAX_MEMOS){int i=id-MEMO_PIN_FIRST;memos[i].pinned=!memos[i].pinned;p.save();if(p.stickies)p.stickies();}
 else if(id>=MEMO_DELETE_FIRST&&id<MEMO_DELETE_FIRST+MAX_MEMOS){int i=id-MEMO_DELETE_FIRST;
  memset(&memos[i],0,sizeof(memos[i]));memo_day[i]=0;if(v->memo_editing==i+1){v->memo_editing=0;draft_memo[0]=0;v->fields_dirty=true;}
  feedback(p.save()?"یادداشت حذف شد.":"حذف انجام نشد.");if(p.stickies)p.stickies();}
 else if(id==UP_PREV)v->up_start=(v->up_start?v->up_start:today())-7;
 else if(id==UP_NEXT)v->up_start=(v->up_start?v->up_start:today())+7;
 else if(id==UP_TODAY)v->up_start=today();
 else if(id>=UP_FILTER_FIRST&&id<UP_FILTER_FIRST+6)v->up_filter=id-UP_FILTER_FIRST;
 else if(id==OPEN_UPCOMING_DAY){v->up_start=v->day;v->up_filter=0;open_page(UPCOMING);}
 else if(id==ONB_NEXT){if(v->onboard_step<ONBOARD_STEPS-1)v->onboard_step++;}
 else if(id==ONB_BACK){if(v->onboard_step>0)v->onboard_step--;}
 else if(id==ONB_SKIP)v->onboard_step=ONBOARD_STEPS-1;
 else if(id==ONB_FINISH){v->onboarded=1;p.save();open_page(MONTH);}
 else if(id>=SOURCE_FIRST&&id<SOURCE_FIRST+3)v->source=id-SOURCE_FIRST;   /* same day, shown in the other calendar */
 else if(id==TODAY_INPUT)v->conv_day=today();
 else if(id==TODAY_INPUT2)v->conv_day2=today();
 else if(id==TODAY_NOTE)v->note_day=today();
 else if((id>=WHEEL_FIRST&&id<WHEEL_FIRST+9)||time_wheel(id))wheel_roll(id,1);   /* Space or Return on a column */
 else if(id>=MODE_FIRST&&id<MODE_FIRST+3){v->diff_mode=id-MODE_FIRST;if(v->diff_mode&&!v->conv_day2)v->conv_day2=today();}
 else if(id==OPEN_FULL){if(p.full)p.full(1);}
 else if(id>=MODE2_FIRST&&id<MODE2_FIRST+8){v->diff_mode=id<MODE2_FIRST+5?tool_row1[id-MODE2_FIRST]:tool_row2[id-MODE2_FIRST-5];if(v->diff_mode&&!v->conv_day2)v->conv_day2=today();
  if(v->diff_mode==5&&!v->loan_rate&&v->loan_kind==0)v->loan_rate=23;}
 else if(id>=SHIFT_DIR_FIRST&&id<SHIFT_DIR_FIRST+2)v->shift_back=id-SHIFT_DIR_FIRST;
 else if(id>=SHIFT_STEP_FIRST&&id<SHIFT_STEP_FIRST+4){static const int steps[]={10,1,-1,-10};v->shift_days+=steps[id-SHIFT_STEP_FIRST];if(v->shift_days<1)v->shift_days=1;if(v->shift_days>36500)v->shift_days=36500;}
 else if(id>=SHIFT_PRESET_FIRST&&id<SHIFT_PRESET_FIRST+4){static const int days[]={7,30,90,365};v->shift_days=days[id-SHIFT_PRESET_FIRST];}
 else if(id>=LOAN_KIND_FIRST&&id<LOAN_KIND_FIRST+3){v->loan_kind=id-LOAN_KIND_FIRST;v->loan_rate=v->loan_kind==0?23:v->loan_kind==1?4:0;if(v->loan_kind==1&&v->loan_months<24)v->loan_months=24;}
 else if(id==LOAN_MONTHS_DOWN||id==LOAN_MONTHS_UP){static const int steps[]={3,6,9,12,18,24,36,48,60,72,84,120};int k=0;while(k<11&&steps[k]<v->loan_months)k++;
  k+=id==LOAN_MONTHS_UP?(steps[k]==v->loan_months?1:0):-1;if(k<0)k=0;if(k>11)k=11;v->loan_months=steps[k];}
 else if(id==LOAN_RATE_DOWN||id==LOAN_RATE_UP){v->loan_rate+=id==LOAN_RATE_UP?1:-1;if(v->loan_rate<0)v->loan_rate=0;if(v->loan_rate>60)v->loan_rate=60;}
 else if(id==LOAN_REMIND){   /* a monthly reminder on today's day of the month, the instalment in its title */
  char d[40];plain_digits(draft_loan,d,sizeof(d));double amount=0;for(char *q=d;*q;q++)if(*q>='0'&&*q<='9')amount=amount*10+(*q-'0');
  if(amount<=0){feedback("اول مبلغ را بنویسید.");return;}
  double pay=v->loan_kind<2?monthly_payment(amount,v->loan_rate,v->loan_months):amount*(1+v->loan_rate/100.0)/4;
  int months=v->loan_kind<2?v->loan_months:3;char money[80],title[236],raw[160];money_fa(pay,money,sizeof(money));
  snprintf(title,sizeof(title),"قسط %s ـ %s تومان",v->loan_kind==0?"وام":v->loan_kind==1?"قرض‌الحسنه":"خرید اقساطی",money);
  int free_slot=-1;for(int i=0;i<MAX_REMINDERS&&free_slot<0;i++)if(!reminders[i].title[0])free_slot=i;
  if(free_slot<0){feedback("فهرست یادآورها پر است.");return;}
  Date t=from_day(PERSIAN,today());t.m+=1;if(t.m>12){t.m=1;t.y++;}int first=0;while(t.d&&!(first=to_day(PERSIAN,t)))t.d--;
  Reminder *r=&reminders[free_slot];memset(r,0,sizeof(*r));r->day=first;r->minute=9*60;r->repeat=1;r->lead=1|REMINDER_COUNTDOWN;snprintf(r->title,sizeof(r->title),"%s",title);
  snprintf(raw,sizeof(raw),"%d قسط، هر ماه",months);persian_text(raw,reminder_notes[free_slot],sizeof(reminder_notes[0]));
  if(p.save())feedback("یادآور ماهانهٔ قسط ساخته شد. در «یادآور» می‌بینیدش.");else{memset(r,0,sizeof(*r));reminder_notes[free_slot][0]=0;feedback("ذخیره انجام نشد.");}}
 else if(id==TEXT_FA||id==TEXT_EN||id==TEXT_CLEAN){   /* the copied text, changed and copied again */
  static char in[16384],out[32768];
  if(!p.paste||!p.paste(in,sizeof(in))||!in[0]){feedback("اول متنی را کپی کنید.");return;}
  int changes=1;if(id==TEXT_CLEAN)changes=clean_persian(in,out,sizeof(out));else convert_digits(in,out,sizeof(out),id==TEXT_FA);
  if(id!=TEXT_CLEAN)changes=strcmp(in,out)!=0;
  if(!changes){feedback(id==TEXT_CLEAN?"متن نیازی به ویرایش نداشت.":"عددی برای تبدیل نبود.");return;}
  feedback(p.copy(out)?"متن اصلاح شد و دوباره کپی شد. حالا بچسبانیدش.":"کپی انجام نشد.");}
 else if(id>=LEAD_FIRST&&id<LEAD_FIRST+3)v->lead=id-LEAD_FIRST;
 else if(id>=COUNTDOWN_FIRST&&id<COUNTDOWN_FIRST+MAX_REMINDERS&&reminders[id-COUNTDOWN_FIRST].title[0]){   /* a reminder in «شمارش معکوس» or not */
  Reminder *r=&reminders[id-COUNTDOWN_FIRST];r->lead^=REMINDER_COUNTDOWN;
  if(!p.save()){r->lead^=REMINDER_COUNTDOWN;feedback("ذخیره انجام نشد.");}
  else feedback(r->lead&REMINDER_COUNTDOWN?"به شمارش معکوس در «پیش رو» اضافه شد.":"از شمارش معکوس برداشته شد.");}
 else if(id==HOTKEY_SWITCH){v->no_hotkey=!v->no_hotkey;p.save();p.hotkey();}
 else if(id==EXPORT_NOTES){
  static char text[MAX_REMINDERS*400];reminders_to_text(text,sizeof(text));int r=p.export_text(text);
  if(r>0)feedback("پشتیبان یادآورها ذخیره شد.");else if(r<0)feedback("ذخیرهٔ فایل انجام نشد.");
 }
 else if(id==IMPORT_NOTES){
  static char text[MAX_REMINDERS*400+1];int r=p.import_text(text,sizeof(text));
  if(r<0)feedback("خواندن فایل انجام نشد.");
  else if(r>0){
   Reminder backup[MAX_REMINDERS];memcpy(backup,reminders,sizeof(backup));
   int added=reminders_from_text(text);
   if(added<0)feedback("این فایل پشتیبان روزپاد نیست.");
   else if(added&&!p.save()){memcpy(reminders,backup,sizeof(backup));feedback("ذخیره انجام نشد.");}
   else{char raw[96];snprintf(raw,sizeof(raw),"%d یادآور بازیابی شد.",added);persian_text(raw,v->feedback,sizeof(v->feedback));}
  }
 }
 else if(id>=OPTION_FIRST&&id<OPTION_FIRST+21){
  unsigned next=mask^(1u<<(id-OPTION_FIRST));p.set_mask(next);
  if((next&FUN_ALL)&&!(mask&FUN_ALL)&&p.fetch_fun)p.fetch_fun();   /* first category turned on */
 }
 else if(id==OPEN_FUN)open_page(FUN);
 else if(id==FUN_REFRESH&&p.fetch_fun)p.fetch_fun();
 if((weather_due()||history_due())&&p.fetch_weather)p.fetch_weather();   /* a new city: its weather; another day: its history */
}

/* Default action for the Return key in a field. */
static int planner_default_action(void){
 if(planner.page==NOTES)return SAVE_NOTE;
 if(planner.page==FEEDS)return SAVE_FEEDS;
 if(planner.page==MEMOS&&planner.link_open)return LINK_APPLY;
 return NO_ACTION;
}

static void planner_tick(Platform p,unsigned mask,time_t now){
 static time_t notified;
 int j=today();prepare_agenda(j,now);
 if(planner.alert&&(mask&264)==264&&next_start>now&&next_start-now<=600&&notified!=next_start){
  struct tm t=*localtime(&next_start);char raw[64],detail[96];
  snprintf(raw,sizeof(raw),"ساعت %02d:%02d",t.tm_hour,t.tm_min);persian_text(raw,detail,sizeof(detail));
  p.notify("۱۰ دقیقه تا قرار بعدی",next_title,detail,1);notified=next_start;}
 struct tm t=*localtime(&now);int minute=t.tm_hour*60+t.tm_min;
 {char title[160],detail[300];if(t.tm_hour>=7&&weather_alert(title,sizeof(title),detail,sizeof(detail)))p.notify("آب‌وهوا",title,detail,0);}   /* from 7 a.m., once a day */
 if(snoozed.at&&now>=snoozed.at){snoozed.at=0;p.notify("یادآور",snoozed.title,snoozed.detail,1);}
 /* Early alerts: an hour or a day before; within the first half hour of that moment. */
 for(int i=0;i<MAX_REMINDERS;i++){Reminder *r=&reminders[i];int lead=reminder_lead(r);if(!lead)continue;
  int before=lead==1?60:1440;long now_m=(long)j*1440+minute;
  for(int o=j;o<=j+1;o++){long at=(long)o*1440+r->minute;
   if(reminder_matches(r,o)&&r->lead_last!=o&&now_m>=at-before&&now_m<at-before+30&&now_m<at){
    r->lead_last=o;p.save();
    char date[128],raw[200],detail[300];date_label(PERSIAN,o,0,date,sizeof(date));
    snprintf(raw,sizeof(raw),"%s ـ ساعت %02d:%02d",date,r->minute/60,r->minute%60);persian_text(raw,detail,sizeof(detail));
    p.notify(lead==1?"یادآور ـ یک ساعت دیگر":"یادآور ـ فردا",r->title,detail,1);}}}
 for(int i=0;i<MAX_REMINDERS;i++){Reminder *r=&reminders[i];
  if(reminder_matches(r,j)&&r->last!=j&&minute>=r->minute){
   r->last=j;p.save();
   char date[128],raw[200],detail[300];date_label(PERSIAN,j,0,date,sizeof(date));
   {int yrs=years_since(r,j);char years[48]="";if(yrs)snprintf(years,sizeof(years)," ـ %d سال",yrs);   /* a birthday or anniversary: its years */
    snprintf(raw,sizeof(raw),"%s ـ ساعت %02d:%02d ـ %s%s",date,r->minute/60,r->minute%60,repeats[r->repeat],years);}persian_text(raw,detail,sizeof(detail));
   if(reminder_notes[i][0]){size_t n=strlen(detail);snprintf(detail+n,sizeof(detail)-n,"\n%s",reminder_notes[i]);}   /* its note under the date */
   p.notify("یادآور",r->title,detail,1);}}
 /* Silent adhan notices. */
 static time_t announced;
 if(planner.azan&&!planner.prayer_off){
  const int *ids;const char *const *names;prayer_rows(&ids,&names);time_t t[PRAYER_TIMES];day_prayers(j,t);
  for(int k=0;k<6;k++){int id=ids[k];if(id==SUNRISE||id==SUNSET||id==MIDNIGHT)continue;
   if(t[id]&&now>=t[id]&&now-t[id]<120&&announced!=t[id]){announced=t[id];
    char a[32],raw[200],detail[300];city_clock_fa(t[id],a,sizeof(a));snprintf(raw,sizeof(raw),"%s ـ ساعت %s",current_city()->fa,a);persian_text(raw,detail,sizeof(detail));
    char title[96];snprintf(title,sizeof(title),"وقت %s",names[k]);p.notify("اوقات شرعی",title,detail,0);}}
 }
}
/* Today for the month card: summary with the next meeting. */
static void day_snapshot_core(unsigned mask,char out[RP_TEXT]){
 summary(today(),mask,out);char next[1800];next_caption(mask,time(NULL),next,sizeof(next));
 if(*next){char *where=strstr(out,"\n# ");char tail[RP_TEXT]="";if(where){snprintf(tail,sizeof(tail),"%s",where);*where=0;}
  size_t n=strlen(out);if(n+strlen(next)+strlen(tail)+50<RP_TEXT)snprintf(out+n,RP_TEXT-n,"\n# برنامهٔ پیش رو\n• %s%s",next,tail);
  else if(where)memcpy(where,tail,strlen(tail)+1);}
}
/* Today for the hover card: also the next prayer time. */
static void day_snapshot(unsigned mask,char out[RP_TEXT]){
 clocks_line(hover_clocks,sizeof(hover_clocks));
 {int code=0,day=1;if(!weather_for(today(),hover_temp,sizeof(hover_temp),hover_weather,sizeof(hover_weather),&code,&day))hover_temp[0]=hover_weather[0]=0;hover_weather_code=code;hover_weather_day=day;}   /* and the weather */
 unsigned all=mask;mask&=~(unsigned)FUN_ALL;   /* releases in one line, as on the day card */
 day_snapshot_core(mask,out);
 {char counts[200];entertainment_counts(today(),all,counts,sizeof(counts));
  if(*counts){char block[300];snprintf(block,sizeof(block),"# دنیای سرگرمی\n• %s\n",counts);insert_before_sky(out,block);}}
 char block[600];prayer_block(today(),1,block,sizeof(block));insert_before_sky(out,block);
}
