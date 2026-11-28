/* Each backend binds these operations to the active user's desktop. */
typedef struct {
 int (*save)(void),(*startup)(int),(*copy)(const char *);
 void (*settings)(int),(*notify)(const char *);
} Platform;
static char draft_title[256],draft_clock[32]="۰۹:۰۰";
static void feedback(const char *s){snprintf(planner.feedback,sizeof(planner.feedback),"%s",s);}
static void planner_action(Platform p,int id,unsigned mask){
 feedback("");
 if(id==PREFS)set_page(GENERAL);
 else if(id==HOME_PAGE)set_page(MONTH);
 else if(id==FIND_PAGE){set_page(SEARCH);event_search(planner.query,today(),mask,planner.result);}
 else if(id==NOTE_PAGE)set_page(NOTES);
 else if(id==PREV_MONTH||id==NEXT_MONTH)shift_month(id==PREV_MONTH?-1:1);
 else if(id==TODAY_BTN)planner.day=today();
 else if(id>DAY_FIRST&&id<=DAY_FIRST+31)planner.day+=id-DAY_FIRST-from_day(PERSIAN,planner.day).d;
 else if(id==COPY_CAL)planner.cal=(planner.cal+1)%3;
 else if(id==COPY_LONG||id==COPY_SHORT){char text[200];date_label(planner.cal,planner.day,id==COPY_SHORT,text,sizeof(text));feedback(p.copy(text)?"تاریخ کپی شد.":"کپی تاریخ انجام نشد.");}
 else if(id==FIND_BTN)event_search(planner.query,today(),mask,planner.result);
 else if(id==REPEAT_BTN)planner.repeat=(planner.repeat+1)%3;
 else if(id==SAVE_NOTE){Reminder backup[MAX_REMINDERS];memcpy(backup,reminders,sizeof(backup));
  feedback(add_reminder(draft_title,draft_clock));if(!memcmp(backup,reminders,sizeof(backup)))return;
  if(p.save()){draft_title[0]=0;}else{memcpy(reminders,backup,sizeof(backup));feedback("ذخیره انجام نشد.");}}
 else if(id==OLDER_NOTE||id==NEWER_NOTE)browse_note(id==OLDER_NOTE?-1:1);
 else if(id==DELETE_NOTE){Reminder old=reminders[planner.index];memset(&reminders[planner.index],0,sizeof(Reminder));if(!p.save()){reminders[planner.index]=old;feedback("حذف انجام نشد.");}else browse_note(1);}
 else if(id==THEME_BTN){int old=planner.appearance;planner.appearance=(old+1)%3;if(!p.save()){planner.appearance=old;feedback("ذخیره انجام نشد.");}}
 else if(id==LOGIN_BTN){if(p.startup(!planner.login))planner.login=!planner.login;else feedback("تغییر اجرای خودکار انجام نشد.");}
 else if(id==ALERT_BTN){planner.alert=!planner.alert;if(!p.save()){planner.alert=!planner.alert;feedback("ذخیره انجام نشد.");}}
 else if(id==LANG_BTN||id==EVENT_BTN||id==CONVERT_BTN)p.settings(id);
}
static void planner_tick(Platform p,unsigned mask,time_t now){
 static time_t notified;
 int j=today();prepare_agenda(j,now);
 if(planner.alert&&(mask&264)==264&&next_start>now&&next_start-now<=600&&notified!=next_start){
  char text[1800];next_caption(mask,now,text,sizeof(text));p.notify(text);notified=next_start;}
 struct tm t=*localtime(&now);int minute=t.tm_hour*60+t.tm_min;
 for(int i=0;i<MAX_REMINDERS;i++){Reminder *r=&reminders[i];if(reminder_matches(r,j)&&r->last!=j&&minute>=r->minute){
   r->last=j;p.save();p.notify(r->title);}}
}
static void day_snapshot(unsigned mask,char out[RP_TEXT]){
 summary(today(),mask,out);char next[1800];next_caption(mask,time(NULL),next,sizeof(next));
 if(*next){char *where=strstr(out,"\n# ");char tail[RP_TEXT]="";if(where){snprintf(tail,sizeof(tail),"%s",where);*where=0;}
  size_t n=strlen(out);if(n+strlen(next)+strlen(tail)+50<RP_TEXT)snprintf(out+n,RP_TEXT-n,"\n# برنامهٔ پیش رو\n• %s%s",next,tail);
  else if(where)memcpy(where,tail,strlen(tail)+1);}
}
