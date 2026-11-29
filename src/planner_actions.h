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
} Platform;

static void feedback(const char *s){snprintf(planner.feedback,sizeof(planner.feedback),"%s",s);}
static const char sources_url[]="https://github.com/da3m0nz/RoozPod/blob/main/SOURCES.md";
static const char releases_url[]="https://github.com/da3m0nz/RoozPod/releases/latest";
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
 const char *tag=json?strstr(json,"\"tag_name\""):NULL;if(!tag)return false;
 tag=strchr(tag+10,'"');if(!tag)return false;tag++;
 char found[32];size_t n=0;while(tag[n]&&tag[n]!='"'&&n<sizeof(found)-1){found[n]=tag[n];n++;}found[n]=0;
 if(version_compare(found,RP_VERSION)<=0||!strcmp(found,planner.update_tag))return false;
 snprintf(planner.update_tag,sizeof(planner.update_tag),"%s",found);return true;
}
static void announce_update(Platform p){
 char raw[96],fa[160],title[200];snprintf(raw,sizeof(raw),"%s",planner.update_tag[0]=='v'?planner.update_tag+1:planner.update_tag);persian_text(raw,fa,sizeof(fa));
 snprintf(title,sizeof(title),"روزپاد %s منتشر شد",fa);
 p.notify("نسخهٔ تازه",title,"برای دیدن تغییرات و دریافت، کلیک کنید.",0);
}

static void open_page(int page){
 set_page(page);
 if(page==CONVERT&&!planner.conv_day)planner.conv_day=planner.day;
 /* Reminders are nearly always for later: start at tomorrow, or the day chosen in the calendar if later. */
 if(page==NOTES)planner.note_day=planner.day>today()?planner.day:today()+1;
 planner.fields_dirty=true;
 if(page==FEEDS){
  draft_feeds[0]=0;
  for(int i=0;i<saved_feeds.n;i++){size_t n=strlen(draft_feeds);snprintf(draft_feeds+n,sizeof(draft_feeds)-n,"%s%s",i?"\n":"",saved_feeds.url[i]);}
 }
}

/* Called after a field changes; returns true if the layout depends on it. */
static bool planner_field_changed(int id){return id==QUERY_FIELD||id==DATE_FIELD||id==CITY_FIELD;}

static void planner_action(Platform p,int id,unsigned mask){
 Planner *v=&planner;
 feedback("");
 if(id==GO_SETTINGS)open_page(GENERAL);
 else if(id>=TAB_MONTH&&id<=TAB_CONVERT)open_page(MONTH+id-TAB_MONTH);
 else if(id==GO_BACK){int parent=parent_page(v->page);open_page(parent<0?MONTH:parent);}
 else if(id==PREV_MONTH||id==NEXT_MONTH)shift_month(id==PREV_MONTH?-1:1);
 else if(id==TODAY_BTN)v->day=today();
 else if(id>DAY_FIRST&&id<=DAY_FIRST+31)v->day+=id-DAY_FIRST-from_day(PERSIAN,v->day).d;
 else if(id>=COPY_CAL_FIRST&&id<COPY_CAL_FIRST+3)v->cal=id-COPY_CAL_FIRST;
 else if(id==COPY_TEXT||id==COPY_NUMBER){
  char text[200];date_label(v->cal,v->day,id==COPY_NUMBER,text,sizeof(text));
  feedback(p.copy(text)?"تاریخ کپی شد.":"کپی تاریخ انجام نشد.");
 }
 else if(id>=REPEAT_FIRST&&id<REPEAT_FIRST+3)v->repeat=id-REPEAT_FIRST;
 else if(id==SAVE_NOTE){
  Reminder backup[MAX_REMINDERS];memcpy(backup,reminders,sizeof(backup));
  feedback(add_reminder(draft_title,draft_clock));
  if(!memcmp(backup,reminders,sizeof(backup)))return;
  if(p.save()){draft_title[0]=0;v->fields_dirty=true;}
  else{memcpy(reminders,backup,sizeof(backup));feedback("ذخیره انجام نشد.");}
 }
 else if(id==MORE_NOTES)v->note_page++;
 else if(id>=DELETE_FIRST&&id<DELETE_FIRST+MAX_REMINDERS){
  int i=id-DELETE_FIRST;Reminder old=reminders[i];memset(&reminders[i],0,sizeof(Reminder));
  if(!p.save()){reminders[i]=old;feedback("حذف انجام نشد.");}else feedback("یادآور حذف شد.");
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
  if(p.save_feeds(draft_feeds)){open_page(EVENTS);feedback("نشانی‌ها ذخیره شد.");}
  else feedback("تا پنج نشانی HTTPS معتبر، هر کدام در یک سطر وارد کنید.");
 }
 else if(id==OPEN_SOURCES)p.open_url(sources_url);
 else if(id==OPEN_PRAYER)open_page(PRAYER);
 else if(id==OPEN_CITIES){v->city_query[0]=0;open_page(CITIES);}
 else if(id==PRAYER_SWITCH){v->prayer_off=!v->prayer_off;p.save();}
 else if(id==AZAN_SWITCH){v->azan=!v->azan;p.save();}
 else if(id>=BOARD_ALPHA_FIRST&&id<BOARD_ALPHA_FIRST+4){v->board_alpha=id-BOARD_ALPHA_FIRST;p.save();}
 else if(id>=HOVER_ALPHA_FIRST&&id<HOVER_ALPHA_FIRST+4){v->hover_alpha=id-HOVER_ALPHA_FIRST;p.save();}
 else if(id==UPDATE_SWITCH){v->no_update_check=!v->no_update_check;p.save();}
 else if(id==GET_UPDATE)p.open_url(releases_url);
 else if(id>=METHOD_FIRST&&id<METHOD_FIRST+METHOD_COUNT){v->method=id-METHOD_FIRST;p.save();}
 else if(id>=ASR_FIRST&&id<ASR_FIRST+2){v->asr=id-ASR_FIRST;p.save();}
 else if(id>=CITY_FIRST&&id<CITY_FIRST+CITY_COUNT){v->city=id-CITY_FIRST;p.save();open_page(PRAYER);}
 else if(id==QUIT_APP)p.quit();
 else if(id>=SOURCE_FIRST&&id<SOURCE_FIRST+3)v->source=id-SOURCE_FIRST;   /* same day, shown in the other calendar */
 else if(id==TODAY_INPUT)v->conv_day=today();
 else if(id>=WHEEL_FIRST&&id<WHEEL_FIRST+3)wheel_step(id-WHEEL_FIRST,1);   /* Space or Return on a column */
 else if(id>=OPTION_FIRST&&id<OPTION_FIRST+14)p.set_mask(mask^(1u<<(id-OPTION_FIRST)));
}

/* Default action for the Return key in a field. */
static int planner_default_action(void){
 if(planner.page==NOTES)return SAVE_NOTE;
 if(planner.page==FEEDS)return SAVE_FEEDS;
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
 for(int i=0;i<MAX_REMINDERS;i++){Reminder *r=&reminders[i];
  if(reminder_matches(r,j)&&r->last!=j&&minute>=r->minute){
   r->last=j;p.save();
   char date[128],raw[200],detail[300];date_label(PERSIAN,j,0,date,sizeof(date));
   snprintf(raw,sizeof(raw),"%s · ساعت %02d:%02d · %s",date,r->minute/60,r->minute%60,repeats[r->repeat]);persian_text(raw,detail,sizeof(detail));
   p.notify("یادآور",r->title,detail,1);}}
 /* Silent adhan notices. */
 static time_t announced;
 if(planner.azan&&!planner.prayer_off){
  const int *ids;const char *const *names;prayer_rows(&ids,&names);time_t t[PRAYER_TIMES];day_prayers(j,t);
  for(int k=0;k<6;k++){int id=ids[k];if(id==SUNRISE||id==SUNSET||id==MIDNIGHT)continue;
   if(t[id]&&now>=t[id]&&now-t[id]<120&&announced!=t[id]){announced=t[id];
    char a[32],raw[200],detail[300];city_clock_fa(t[id],a,sizeof(a));snprintf(raw,sizeof(raw),"%s · ساعت %s",current_city()->fa,a);persian_text(raw,detail,sizeof(detail));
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
 day_snapshot_core(mask,out);
 char block[600];prayer_block(today(),1,block,sizeof(block));insert_before_sky(out,block);
}
