/* RoozPod for Windows: notification-area icon, hover card and a flyout
 * calendar anchored to the taskbar, drawn with the shared design in planner.h. */
#define UNICODE
#define _UNICODE
#include <windows.h>
#include <richedit.h>
#include <shlobj.h>
#include <windowsx.h>
#include <shellapi.h>
#include <strsafe.h>
#include "feed_state.h"
#include "design.h"
#include "raster.h"
#define TRAY (WM_APP+1)
#define RP_WIDEN(x) L##x
#define RP_WIDE(x) RP_WIDEN(x)
#define RP_VERSION_W RP_WIDE(RP_VERSION)

struct Canvas {HDC dc;Raster r;};
static HWND owner,pop,board,notice,fields[16];   /* room for every field in field_ids */
static HINSTANCE instance;
static NOTIFYICONDATAW tray;
static UINT recreated;
static unsigned mask=ALL_OPTIONS;
static int lastday,lastdark=-1,dpi=96,hover_part=-1,pressed_part=-1,field_page=-1;
static DWORD hidden_at;
static char snapshot[RP_TEXT];
static HFONT faces[64][3];
static wchar_t fontpath[3][MAX_PATH];
static const wchar_t *font_files[3]={L"Vazirmatn-Regular.ttf",L"Vazirmatn-Bold.ttf",L"Doran-Bold.ttf"};
static Canvas measure_canvas;

static int scale(int n){return MulDiv(n,dpi,96);}
static int unscale(int n){return MulDiv(n,96,dpi);}
static float factor(void){return dpi/96.f;}
static COLORREF rgb(int n){return RGB((n>>16)&255,(n>>8)&255,n&255);}
static void wide(const char *s,wchar_t *w,int n){if(!MultiByteToWideChar(CP_UTF8,0,s,-1,w,n))w[0]=0;}
static HFONT face(int size,int weight){
 if(size<1||size>63)size=BODY;
 if(weight<0||weight>2)weight=0;
 HFONT *f=&faces[size][weight];
 if(!*f)*f=CreateFontW(-scale(size),0,0,0,weight?700:400,0,0,0,DEFAULT_CHARSET,OUT_TT_PRECIS,0,CLEARTYPE_QUALITY,0,weight==2?L"Doran":L"Vazirmatn");
 return *f;
}

/* ---------- canvas ---------- */
static void fill(Canvas *c,Box b,int radius,int color){
 if(!c||!c->r.px)return;GdiFlush();float s=factor();
 raster_round_rect(&c->r,b.x*s,b.y*s,b.w*s,b.h*s,radius*s,color);
}
static void stroke(Canvas *c,int x,int y,int x2,int y2,int color,int width){
 if(!c||!c->r.px)return;GdiFlush();float s=factor();
 raster_line(&c->r,x*s,y*s,x2*s,y2*s,width*s,color);
}
static void rim(Canvas *c,Box b,int radius,int color){
 if(!c||!c->r.px)return;GdiFlush();float s=factor();
 raster_outline(&c->r,b.x*s,b.y*s,b.w*s,b.h*s,radius*s,s<1?1:s,color);
}
static void glow(Canvas *c,Box b,int radius,int cx,int cy,int reach,int color,bool ring){
 if(!c||!c->r.px)return;GdiFlush();float s=factor();
 raster_glow(&c->r,b.x*s,b.y*s,b.w*s,b.h*s,radius*s,cx*s,cy*s,reach*s,color,ring,s<1?1:s);
}
static int pixel_density(Canvas *c){(void)c;return dpi>96?2:1;}
static void image_pixels(Canvas *c,Box b,const uint32_t *pixels,int w,int h){
 if(!c||!c->r.px)return;GdiFlush();
 raster_image(&c->r,scale(b.x),scale(b.y),scale(b.x+b.w)-scale(b.x),scale(b.y+b.h)-scale(b.y),pixels,w,h);
}
#include "typography.h"
static int text_width(Canvas *c,const char *s,int size,int weight){
 /* Windows draws all text natively, with ClearType at the monitor's own scale. */
 if(!c)c=&measure_canvas;wchar_t text[1024];wide(s,text,1024);HGDIOBJ old=SelectObject(c->dc,face(size,weight));
 RECT r={0,0,0,0};DrawTextW(c->dc,text,-1,&r,DT_CALCRECT|DT_SINGLELINE|DT_NOPREFIX|DT_RTLREADING);SelectObject(c->dc,old);
 return unscale(r.right-r.left)+1;
}
static void clip_begin(Canvas *c,Box b){if(!c||!c->dc)return;SaveDC(c->dc);IntersectClipRect(c->dc,scale(b.x),scale(b.y),scale(b.x+b.w),scale(b.y+b.h));}
static void clip_end(Canvas *c){if(c&&c->dc)RestoreDC(c->dc,-1);}
static int type(Canvas *c,Box b,const char *s,int size,int bold,int color,int align,bool wrap){
 if(!c)c=&measure_canvas;
 wchar_t text[2048];wide(s,text,2048);HDC dc=c->dc;HGDIOBJ old=SelectObject(dc,face(size,bold));
 bool ltr=text_direction?text_direction==1:all_latin(s);
 UINT flags=DT_NOPREFIX|(ltr?0:DT_RTLREADING)|(align==CENTER?DT_CENTER:align==LEADING?DT_RIGHT:DT_LEFT);   /* English reads left to right */
 flags|=wrap?DT_WORDBREAK:DT_SINGLELINE;
 RECT r={scale(b.x),scale(b.y),scale(b.x+b.w),scale(b.y+b.h)},m=r;DrawTextW(dc,text,-1,&m,flags|DT_CALCRECT);
 if(b.h&&c->r.px){GdiFlush();SetBkMode(dc,TRANSPARENT);SetTextColor(dc,rgb(color&0xffffff));
  DrawTextW(dc,text,-1,&r,flags|(wrap?0:DT_VCENTER|DT_END_ELLIPSIS));}
 SelectObject(dc,old);return unscale(m.bottom-m.top);
}

#include "win_feeds.h"
#include "planner.h"
#include "planner_actions.h"

static DWORD setting(const wchar_t *path,const wchar_t *key,DWORD fallback){
 DWORD v,size=sizeof(v);
 return RegGetValueW(HKEY_CURRENT_USER,path,key,RRF_RT_REG_DWORD,NULL,&v,&size)==ERROR_SUCCESS?v:fallback;
}
static const wchar_t personalize[]=L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize";
static Palette theme(void){
 bool dark=planner.appearance?planner.appearance==2:!setting(personalize,L"AppsUseLightTheme",1);
 return palette(dark);
}

/* ---------- platform services ---------- */
static const wchar_t runkey[]=L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
static void refresh(int force);
static void board_layout(void);
/* ---------- sync ---------- */
/* Reminders and notes in RoozPod-sync.txt in a cloud folder; the newer file wins. */
static char sync_written[200000];static FILETIME sync_seen;
static bool sync_file(wchar_t path[MAX_PATH]){
 if(!planner.sync_path[0])return false;wchar_t dir[520];wide(planner.sync_path,dir,520);
 return SUCCEEDED(StringCchPrintfW(path,MAX_PATH,L"%s\\RoozPod-sync.txt",dir));
}
static void sync_stamp(const char *what){char raw[160];time_t t=time(NULL);struct tm l=*localtime(&t);snprintf(raw,sizeof(raw),"%s ساعت %02d:%02d",what,l.tm_hour,l.tm_min);persian_text(raw,planner.sync_state,sizeof(planner.sync_state));}
static void sync_write(void){
 if(!planner.sync_on)return;wchar_t path[MAX_PATH];if(!sync_file(path))return;
 static char text[200000];sync_to_text(text,sizeof(text));if(!strcmp(text,sync_written))return;
 FILE *f=_wfopen(path,L"wb");if(!f){snprintf(planner.sync_state,sizeof(planner.sync_state),"نوشتن در پوشه انجام نشد.");return;}
 fwrite(text,1,strlen(text),f);fclose(f);snprintf(sync_written,sizeof(sync_written),"%s",text);
 WIN32_FILE_ATTRIBUTE_DATA a;if(GetFileAttributesExW(path,GetFileExInfoStandard,&a))sync_seen=a.ftLastWriteTime;sync_stamp("ذخیره شد");
}
/* The file, if another computer changed it; merge instead of replacing when sync is just turned on. */
static bool sync_read(bool merge){
 if(!planner.sync_on)return false;wchar_t path[MAX_PATH];if(!sync_file(path))return false;
 WIN32_FILE_ATTRIBUTE_DATA a;if(!GetFileAttributesExW(path,GetFileExInfoStandard,&a))return false;
 if(!merge&&!CompareFileTime(&a.ftLastWriteTime,&sync_seen))return false;sync_seen=a.ftLastWriteTime;
 FILE *f=_wfopen(path,L"rb");if(!f)return false;static char text[200000];size_t n=fread(text,1,sizeof(text)-1,f);fclose(f);text[n]=0;
 if(!merge&&!strcmp(text,sync_written))return false;
 if(merge)sync_merge(text);else if(!sync_from_text(text))return false;
 snprintf(sync_written,sizeof(sync_written),"%s",text);sync_stamp("به‌روز شد");return true;
}
static void sync_stickies(void);static void board_layout(void);static int save_plan(void);
/* 0: turned on or off (a cloud folder found when none was chosen); 1: choose the folder. */
static void sync_now(int what){
 if(what==1){BROWSEINFOW bi={0};bi.hwndOwner=board;bi.lpszTitle=L"پوشه‌ای در iCloud Drive، OneDrive یا Dropbox";bi.ulFlags=BIF_RETURNONLYFSDIRS;
  PIDLIST_ABSOLUTE id=SHBrowseForFolderW(&bi);if(!id)return;wchar_t dir[MAX_PATH];
  if(SHGetPathFromIDListW(id,dir))WideCharToMultiByte(CP_UTF8,0,dir,-1,planner.sync_path,sizeof(planner.sync_path),NULL,NULL);ILFree(id);}
 if(!planner.sync_on)return;
 if(!planner.sync_path[0]){   /* iCloud Drive, then OneDrive, then Documents */
  const wchar_t *home=_wgetenv(L"USERPROFILE"),*one=_wgetenv(L"OneDrive");wchar_t dir[MAX_PATH]=L"";
  if(home){StringCchPrintfW(dir,MAX_PATH,L"%s\\iCloudDrive",home);if(GetFileAttributesW(dir)==INVALID_FILE_ATTRIBUTES)dir[0]=0;}
  if(!dir[0]&&one)StringCchCopyW(dir,MAX_PATH,one);
  if(!dir[0]&&home)StringCchPrintfW(dir,MAX_PATH,L"%s\\Documents",home);
  if(!dir[0])return;StringCchCatW(dir,MAX_PATH,L"\\RoozPod");CreateDirectoryW(dir,NULL);
  WideCharToMultiByte(CP_UTF8,0,dir,-1,planner.sync_path,sizeof(planner.sync_path),NULL,NULL);}
 sync_written[0]=0;if(sync_read(true)){sync_stickies();}
 save_plan();
}
static int save_plan(void){
 DWORD v=planner.appearance|(planner.alert<<8)|((DWORD)(planner.city&255)<<9)|((DWORD)planner.method<<17)|((DWORD)planner.asr<<20)|((DWORD)planner.prayer_off<<21)|((DWORD)planner.azan<<22)|((DWORD)planner.no_update_check<<23)|((DWORD)planner.board_alpha<<24)|((DWORD)planner.hover_alpha<<26)|((DWORD)planner.no_hotkey<<28)|((DWORD)planner.onboarded<<29)|((DWORD)planner.still<<30)|((DWORD)planner.close_outside<<31);
 DWORD clocks=(DWORD)planner.clock2|((DWORD)planner.clock3<<9)|((DWORD)planner.no_clocks<<18);
 {DWORD wg=(DWORD)(planner.widget&1)|((DWORD)planner.no_weather<<1)|((DWORD)planner.no_weather_alert<<2)|((DWORD)((planner.widget>>1)&3)<<3);   /* the widgets and the weather */
  RegSetKeyValueW(HKEY_CURRENT_USER,feed_key,L"Widget",REG_DWORD,&wg,sizeof(wg));
  for(int k=0;k<3;k++){wchar_t nx[16],ny[16];StringCchPrintfW(nx,16,k?L"WidgetX%d":L"WidgetX",k);StringCchPrintfW(ny,16,k?L"WidgetY%d":L"WidgetY",k);
   DWORD x=(DWORD)planner.widget_x[k],y=(DWORD)planner.widget_y[k];RegSetKeyValueW(HKEY_CURRENT_USER,feed_key,nx,REG_DWORD,&x,sizeof(x));RegSetKeyValueW(HKEY_CURRENT_USER,feed_key,ny,REG_DWORD,&y,sizeof(y));}}
 RegSetKeyValueW(HKEY_CURRENT_USER,feed_key,L"Clocks",REG_DWORD,&clocks,sizeof(clocks));
 DWORD look=(DWORD)planner.theme;RegSetKeyValueW(HKEY_CURRENT_USER,feed_key,L"Theme",REG_DWORD,&look,sizeof(look));
 {DWORD size=(DWORD)full_w<<16|(DWORD)full_h;RegSetKeyValueW(HKEY_CURRENT_USER,feed_key,L"FullSize",REG_DWORD,&size,sizeof(size));}   /* the full window's size */
 /* Cities by number, past the 255 the Planner value has room for. */
 DWORD home=(DWORD)planner.city,pray=(DWORD)planner.prayer_city;RegSetKeyValueW(HKEY_CURRENT_USER,feed_key,L"City",REG_DWORD,&home,sizeof(home));
 RegSetKeyValueW(HKEY_CURRENT_USER,feed_key,L"PrayerCity",REG_DWORD,&pray,sizeof(pray));
 {DWORD on=(DWORD)planner.sync_on;RegSetKeyValueW(HKEY_CURRENT_USER,feed_key,L"Sync",REG_DWORD,&on,sizeof(on));
  wchar_t w[520];wide(planner.sync_path,w,520);RegSetKeyValueW(HKEY_CURRENT_USER,feed_key,L"SyncPath",REG_SZ,w,(DWORD)((wcslen(w)+1)*sizeof(wchar_t)));}
 sync_write();
 return RegSetKeyValueW(HKEY_CURRENT_USER,feed_key,L"Planner",REG_DWORD,&v,sizeof(v))==ERROR_SUCCESS &&
  RegSetKeyValueW(HKEY_CURRENT_USER,feed_key,L"Reminders",REG_BINARY,reminders,sizeof(reminders))==ERROR_SUCCESS &&
  RegSetKeyValueW(HKEY_CURRENT_USER,feed_key,L"Notes",REG_BINARY,memos,sizeof(memos))==ERROR_SUCCESS&&
  RegSetKeyValueW(HKEY_CURRENT_USER,feed_key,L"NoteDays",REG_BINARY,memo_day,sizeof(memo_day))==ERROR_SUCCESS&&
  RegSetKeyValueW(HKEY_CURRENT_USER,feed_key,L"ReminderNotes",REG_BINARY,reminder_notes,sizeof(reminder_notes))==ERROR_SUCCESS;
}
static int startup(int enable){
 if(!enable){LSTATUS v=RegDeleteKeyValueW(HKEY_CURRENT_USER,runkey,L"RoozPod");return v==ERROR_SUCCESS||v==ERROR_FILE_NOT_FOUND;}
 wchar_t path[32768],command[32770];DWORD n=GetModuleFileNameW(NULL,path,32768);
 if(!n||n>=32768||FAILED(StringCchPrintfW(command,32770,L"\"%s\"",path)))return 0;
 return RegSetKeyValueW(HKEY_CURRENT_USER,runkey,L"RoozPod",REG_SZ,command,(DWORD)((wcslen(command)+1)*sizeof(wchar_t)))==ERROR_SUCCESS;
}
static void restore_plan(void){
 DWORD n=sizeof(reminders),v=setting(feed_key,L"Planner",0);planner.appearance=(v&255)%3;planner.alert=(v>>8)&1;
 planner.city=(int)((v>>9)&255)%CITY_COUNT;planner.method=(int)((v>>17)&7)%METHOD_COUNT;planner.asr=(v>>20)&1;planner.prayer_off=(v>>21)&1;planner.azan=(v>>22)&1;planner.no_update_check=(v>>23)&1;planner.board_alpha=(v>>24)&3;planner.hover_alpha=(v>>26)&3;planner.no_hotkey=(v>>28)&1;planner.onboarded=(v>>29)&1;planner.still=(v>>30)&1;planner.close_outside=(v>>31)&1;
 planner.login=RegGetValueW(HKEY_CURRENT_USER,runkey,L"RoozPod",RRF_RT_REG_SZ,NULL,NULL,NULL)==ERROR_SUCCESS;
 if(RegGetValueW(HKEY_CURRENT_USER,feed_key,L"Reminders",RRF_RT_REG_BINARY,NULL,reminders,&n)!=ERROR_SUCCESS||n!=sizeof(reminders))memset(reminders,0,sizeof(reminders));
 reminders_loaded();
 {DWORD size=0,n2=sizeof(size);if(RegGetValueW(HKEY_CURRENT_USER,feed_key,L"FullSize",RRF_RT_REG_DWORD,NULL,&size,&n2)==ERROR_SUCCESS&&size)set_full_size((int)(size>>16),(int)(size&0xffff));}
 {DWORD size=sizeof(memos);if(RegGetValueW(HKEY_CURRENT_USER,feed_key,L"Notes",RRF_RT_REG_BINARY,NULL,memos,&size)!=ERROR_SUCCESS||size!=sizeof(memos))memset(memos,0,sizeof(memos));
  for(int i=0;i<MAX_MEMOS;i++){memos[i].text[MEMO_TEXT-1]=0;memos[i].color&=3;}}
 {DWORD size=sizeof(memo_day);if(RegGetValueW(HKEY_CURRENT_USER,feed_key,L"NoteDays",RRF_RT_REG_BINARY,NULL,memo_day,&size)!=ERROR_SUCCESS||size!=sizeof(memo_day))memset(memo_day,0,sizeof(memo_day));}
 {DWORD size=sizeof(reminder_notes);if(RegGetValueW(HKEY_CURRENT_USER,feed_key,L"ReminderNotes",RRF_RT_REG_BINARY,NULL,reminder_notes,&size)!=ERROR_SUCCESS||size!=sizeof(reminder_notes))memset(reminder_notes,0,sizeof(reminder_notes));
  for(int i=0;i<MAX_REMINDERS;i++)reminder_notes[i][sizeof(reminder_notes[0])-1]=0;}   /* each reminder's note */   /* the day each note shows on */
 planner.sync_on=(int)setting(feed_key,L"Sync",0)&1;
 {wchar_t w[520];DWORD size=sizeof(w);if(RegGetValueW(HKEY_CURRENT_USER,feed_key,L"SyncPath",RRF_RT_REG_SZ,NULL,w,&size)==ERROR_SUCCESS)WideCharToMultiByte(CP_UTF8,0,w,-1,planner.sync_path,sizeof(planner.sync_path),NULL,NULL);}
 planner.theme=(int)setting(feed_key,L"Theme",0)%THEME_COUNT;ui_theme=planner.theme;
 planner.city=(int)setting(feed_key,L"City",(DWORD)planner.city)%CITY_COUNT;planner.prayer_city=(int)setting(feed_key,L"PrayerCity",0)%(CITY_COUNT+1);
 {DWORD wg=setting(feed_key,L"Widget",0);planner.widget=(int)((wg&1)|(((wg>>3)&3)<<1));planner.no_weather=(wg>>1)&1;planner.no_weather_alert=(wg>>2)&1;
  for(int k=0;k<3;k++){wchar_t nx[16],ny[16];StringCchPrintfW(nx,16,k?L"WidgetX%d":L"WidgetX",k);StringCchPrintfW(ny,16,k?L"WidgetY%d":L"WidgetY",k);planner.widget_x[k]=(int)setting(feed_key,nx,0);planner.widget_y[k]=(int)setting(feed_key,ny,0);}}
 DWORD clocks=setting(feed_key,L"Clocks",0);planner.clock2=(int)(clocks&511)%(CITY_COUNT+1);planner.clock3=(int)((clocks>>9)&511)%(CITY_COUNT+1);planner.no_clocks=(clocks>>18)&1;
}
static int clipboard_text(const char *s){
 int units=MultiByteToWideChar(CP_UTF8,0,s,-1,NULL,0);if(units<=0)return 0;   /* any length: the tools copy whole texts back */
 size_t n=(size_t)units*sizeof(wchar_t);HGLOBAL mem=GlobalAlloc(GMEM_MOVEABLE,n);
 if(!mem)return 0;void *ptr=GlobalLock(mem);if(!ptr){GlobalFree(mem);return 0;}MultiByteToWideChar(CP_UTF8,0,s,-1,(wchar_t*)ptr,units);GlobalUnlock(mem);
 int ok=0;if(OpenClipboard(owner)){if(EmptyClipboard())ok=SetClipboardData(CF_UNICODETEXT,mem)!=NULL;CloseClipboard();}
 if(!ok)GlobalFree(mem);return ok;
}
/* The text on the clipboard, as UTF-8. */
static bool paste_text(char *out,size_t n){
 bool ok=false;out[0]=0;if(!OpenClipboard(owner))return false;
 HANDLE h=GetClipboardData(CF_UNICODETEXT);const wchar_t *w=h?(const wchar_t*)GlobalLock(h):NULL;
 if(w){int k=WideCharToMultiByte(CP_UTF8,0,w,-1,out,(int)n,NULL,NULL);ok=k>0;if(!ok)out[0]=0;GlobalUnlock(h);}
 CloseClipboard();
 size_t r=0;for(size_t i=0;out[i];i++)if(out[i]!='\r')out[r++]=out[i];out[r]=0;   /* line ends as \n */
 return ok;
}
/* Notifications are RoozPod cards above the taskbar (see show_notice). */
static char notice_kind[128],notice_title[512],notice_detail[512];
static void show_notice(void);
static void notify_user(const char *kind,const char *title,const char *detail,int sound){
 snprintf(notice_kind,sizeof(notice_kind),"%s",kind);snprintf(notice_title,sizeof(notice_title),"%s",title);
 snprintf(notice_detail,sizeof(notice_detail),"%s",detail?detail:"");
 show_notice();
 if(sound)MessageBeep(MB_ICONASTERISK);
}
static void set_mask(unsigned value){
 mask=value&PREF_MASK;DWORD v=mask;RegSetKeyValueW(HKEY_CURRENT_USER,feed_key,L"Display4",REG_DWORD,&v,sizeof(v));
 display_preferences(mask);refresh(1);
}
static int save_feeds(const char *urls){
 FeedList list;if(!parse_feeds(urls,&list)||!store_links(urls))return 0;
 use_feeds(&list);refresh(1);return 1;
}
static void open_url(const char *url){wchar_t w[512];wide(url,w,512);ShellExecuteW(NULL,L"open",w,NULL,NULL,SW_SHOWNORMAL);}
static void quit_app(void){DestroyWindow(owner);}
/* A temporary file opened with its app: an .ics goes to the calendar. */
static void open_file(const char *name,const char *utf8){
 wchar_t dir[MAX_PATH],path[MAX_PATH],n[128];if(!GetTempPathW(MAX_PATH,dir))return;wide(name,n,128);if(FAILED(StringCchPrintfW(path,MAX_PATH,L"%s%s",dir,n)))return;
 FILE *f=_wfopen(path,L"wb");if(!f)return;fwrite(utf8,1,strlen(utf8),f);fclose(f);ShellExecuteW(NULL,L"open",path,NULL,NULL,SW_SHOWNORMAL);
}
/* Ctrl+Alt+R opens or closes the calendar from anywhere. */
/* Windows' "Show animations" setting: when off, the backdrop stays still. */
#ifndef SPI_GETCLIENTAREAANIMATION
#define SPI_GETCLIENTAREAANIMATION 0x1042
#endif
static void read_reduce_motion(void){BOOL on=TRUE;if(SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION,0,&on,0))planner.reduce_motion=!on;}
static void apply_hotkey(void){
 UnregisterHotKey(owner,1);
 UnregisterHotKey(owner,2);
 if(!planner.no_hotkey){RegisterHotKey(owner,1,MOD_CONTROL|MOD_ALT|0x4000 /* MOD_NOREPEAT */,'R');RegisterHotKey(owner,2,MOD_CONTROL|MOD_ALT|MOD_SHIFT|0x4000,'R');}   /* with Shift: the full window */
}
/* The common open and save dialogs, loaded when first needed. */
static bool dialog_open;   /* the board stays open while a dialog has the focus */
static int file_dialog(bool save,wchar_t path[MAX_PATH]){
 HMODULE m=LoadLibraryW(L"comdlg32.dll");if(!m)return -1;
 BOOL (WINAPI *run)(OPENFILENAMEW*)=(BOOL (WINAPI*)(OPENFILENAMEW*))(void*)GetProcAddress(m,save?"GetSaveFileNameW":"GetOpenFileNameW");if(!run)return -1;
 OPENFILENAMEW o={0};o.lStructSize=sizeof(o);o.hwndOwner=board;o.lpstrFilter=L"Text (*.txt)\0*.txt\0All files\0*.*\0";
 o.lpstrFile=path;o.nMaxFile=MAX_PATH;o.lpstrDefExt=L"txt";o.Flags=OFN_NOCHANGEDIR|(save?OFN_OVERWRITEPROMPT|OFN_PATHMUSTEXIST:OFN_FILEMUSTEXIST);
 dialog_open=true;BOOL ok=run(&o);dialog_open=false;SetForegroundWindow(board);
 return ok?1:0;
}
static int export_text(const char *utf8){
 wchar_t path[MAX_PATH]=L"RoozPod-reminders.txt";int r=file_dialog(true,path);if(r<=0)return r;
 FILE *f=_wfopen(path,L"wb");if(!f)return -1;
 size_t n=strlen(utf8);bool ok=fwrite(utf8,1,n,f)==n;return fclose(f)==0&&ok?1:-1;
}
static int import_text(char *out,size_t cap){
 wchar_t path[MAX_PATH]=L"";int r=file_dialog(false,path);if(r<=0)return r;
 FILE *f=_wfopen(path,L"rb");if(!f)return -1;
 size_t n=fread(out,1,cap-1,f);fclose(f);out[n]=0;
 if(n>=3&&(unsigned char)out[0]==0xEF&&(unsigned char)out[1]==0xBB&&(unsigned char)out[2]==0xBF)memmove(out,out+3,n-2);   /* byte order mark */
 return 1;
}
/* ---------- entertainment calendar ---------- */
/* Downloaded from the repository's data branch on a worker thread and kept
   in %LOCALAPPDATA%\RoozPod so it is there without a connection. */
typedef struct {char *body;DWORD n;} Download;
enum { FUN_LIMIT=4*1024*1024 };
static DWORD WINAPI fun_job(void *arg){
 (void)arg;Download *d=calloc(1,sizeof(*d));char *body=malloc(FUN_LIMIT+1);DWORD total=0;bool ok=false;
 HINTERNET session=WinHttpOpen(L"RoozPod/" RP_VERSION_W,WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,NULL,NULL,0);
 if(session&&body&&d){WinHttpSetTimeouts(session,15000,15000,15000,30000);
  HINTERNET conn=WinHttpConnect(session,L"raw.githubusercontent.com",INTERNET_DEFAULT_HTTPS_PORT,0);
  HINTERNET req=conn?WinHttpOpenRequest(conn,L"GET",L"/da3m0nz/RoozPod/data/entertainment.tsv",NULL,WINHTTP_NO_REFERER,WINHTTP_DEFAULT_ACCEPT_TYPES,WINHTTP_FLAG_SECURE):NULL;
  if(req){DWORD features=WINHTTP_DISABLE_COOKIES|WINHTTP_DISABLE_AUTHENTICATION;WinHttpSetOption(req,WINHTTP_OPTION_DISABLE_FEATURE,&features,sizeof(features));}
  if(req&&WinHttpSendRequest(req,NULL,0,NULL,0,0,0)&&WinHttpReceiveResponse(req,NULL)){
   DWORD status=0,count=sizeof(status);WinHttpQueryHeaders(req,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,NULL,&status,&count,NULL);
   if(status==200){DWORD got=0;ok=true;
    while(total<FUN_LIMIT){if(!WinHttpReadData(req,body+total,min(FUN_LIMIT-total,65536),&got)){ok=false;break;}if(!got)break;total+=got;}}}
  if(req)WinHttpCloseHandle(req);if(conn)WinHttpCloseHandle(conn);}
 if(session)WinHttpCloseHandle(session);
 if(d){if(ok&&body){body[total]=0;d->body=body;d->n=total;}else free(body);
  if(!PostMessageW(owner,WM_APP+4,0,(LPARAM)d)){free(d->body);free(d);}}
 else free(body);
 return 0;
}
static bool fun_path(wchar_t path[MAX_PATH]){
 const wchar_t *base=_wgetenv(L"LOCALAPPDATA");if(!base)return false;
 if(FAILED(StringCchPrintfW(path,MAX_PATH,L"%s\\RoozPod",base)))return false;CreateDirectoryW(path,NULL);
 return SUCCEEDED(StringCchCatW(path,MAX_PATH,L"\\entertainment.tsv"));
}
static void fetch_fun(void){
 if(planner.fun_busy)return;planner.fun_busy=1;
 HANDLE worker=CreateThread(NULL,0,fun_job,NULL,0,NULL);if(worker)CloseHandle(worker);else planner.fun_busy=0;
}
static void fun_arrived(Download *d){
 if(fun_received(d->body,d->n)){wchar_t path[MAX_PATH];
  if(fun_path(path)){FILE *f=_wfopen(path,L"wb");if(f){fwrite(d->body,1,d->n,f);fclose(f);}}}
 free(d->body);free(d);
}
static void load_fun_cache(void){
 wchar_t path[MAX_PATH];if(!fun_path(path))return;
 FILE *f=_wfopen(path,L"rb");if(!f)return;
 char *body=malloc(FUN_LIMIT+1);size_t n=body?fread(body,1,FUN_LIMIT,f):0;fclose(f);
 if(body){body[n]=0;if(entertainment_load(body,n)>=0){
  WIN32_FILE_ATTRIBUTE_DATA a;if(GetFileAttributesExW(path,GetFileExInfoStandard,&a)){
   ULARGE_INTEGER t={.LowPart=a.ftLastWriteTime.dwLowDateTime,.HighPart=a.ftLastWriteTime.dwHighDateTime};
   planner.fun_time=(long long)(t.QuadPart/10000000ULL)-11644473600LL;}}}
 free(body);
}
/* ---------- sticky notes ---------- */
/* A pinned note is a small window of its own on the desktop: drag it anywhere,
   "×" takes it off, a double click opens it for editing. It stays below other
   windows, like a note on the desk. */
static HWND stickies[MAX_MEMOS];
static void sync_stickies(void);
static void round_corners(HWND w,int width,int height);
static void paint_window(HWND w,HDC target);
static void open_board(int page);
static int sticky_index(HWND w){for(int i=0;i<MAX_MEMOS;i++)if(stickies[i]==w)return i;return -1;}
static void place_sticky(int i){
 Canvas c=measure_canvas;int w=scale(STICKY_WIDTH),h=scale(sticky_page(&c,&memos[i],theme(),false));
 Memo *m=&memos[i];
 if(!m->x&&!m->y){   /* first time: the top right of the screen, a little lower for each note */
  MONITORINFO mi={.cbSize=sizeof(mi)};GetMonitorInfoW(MonitorFromWindow(owner,MONITOR_DEFAULTTOPRIMARY),&mi);
  int k=0;for(int j=0;j<i;j++)if(memos[j].pinned&&memos[j].text[0])k++;
  m->x=mi.rcWork.right-w-scale(24)-k*scale(18);m->y=mi.rcWork.top+scale(24)+k*scale(28);
 }
 SetWindowPos(stickies[i],NULL,m->x,m->y,w,h,SWP_NOZORDER|SWP_NOACTIVATE);
 HRGN r=CreateRoundRectRgn(0,0,w+1,h+1,scale(24),scale(24));if(!SetWindowRgn(stickies[i],r,TRUE))DeleteObject(r);   /* rounded, like the calendar */
 InvalidateRect(stickies[i],NULL,FALSE);
}
static void sync_stickies(void){
 for(int i=0;i<MAX_MEMOS;i++){
  bool want=memos[i].text[0]&&memos[i].pinned;
  if(want&&!stickies[i]){
   stickies[i]=CreateWindowExW(WS_EX_TOOLWINDOW,L"RoozPodSticky",L"یادداشت",WS_POPUP,0,0,0,0,NULL,NULL,instance,NULL);
   place_sticky(i);ShowWindow(stickies[i],SW_SHOWNOACTIVATE);
  }else if(!want&&stickies[i]){DestroyWindow(stickies[i]);stickies[i]=NULL;}
  else if(want)place_sticky(i);
 }
}
static LRESULT CALLBACK sticky_proc(HWND w,UINT msg,WPARAM wp,LPARAM lp){
 int i=sticky_index(w);
 switch(msg){
 case WM_ERASEBKGND:return 1;
 case WM_PAINT:{PAINTSTRUCT ps;HDC dc=BeginPaint(w,&ps);paint_window(w,dc);EndPaint(w,&ps);return 0;}
 case WM_NCHITTEST:{   /* drag anywhere but the "×" */
  POINT pt={GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};ScreenToClient(w,&pt);
  int x=unscale(pt.x),y=unscale(pt.y);if(inside(sticky_close(),x,y))return HTCLIENT;
  if(i>=0){Canvas c=measure_canvas;sticky_page(&c,&memos[i],theme(),false);for(int k=0;k<rich_hit_count;k++)if(inside(rich_hits[k].at,x,y))return HTCLIENT;}
  return HTCAPTION;}
 case WM_SETCURSOR:SetCursor(LoadCursor(NULL,LOWORD(lp)==HTCLIENT?IDC_HAND:IDC_SIZEALL));return TRUE;
 case WM_LBUTTONUP:if(i>=0){
  int x=unscale(GET_X_LPARAM(lp)),y=unscale(GET_Y_LPARAM(lp));
  if(inside(sticky_close(),x,y)){memos[i].pinned=0;save_plan();sync_stickies();if(IsWindowVisible(board)&&planner.page==MEMOS)board_layout();return 0;}
  Canvas c=measure_canvas;sticky_page(&c,&memos[i],theme(),false);
  for(int k=0;k<rich_hit_count;k++)if(inside(rich_hits[k].at,x,y)){
   if(rich_hits[k].kind==0)open_url(rich_hits[k].url);
   else{toggle_box(memos[i].text,rich_hits[k].line);save_plan();place_sticky(i);}
   break;}}
  return 0;
 case WM_NCLBUTTONDBLCLK:if(i>=0){planner.memo_editing=i+1;snprintf(draft_memo,sizeof(draft_memo),"%s",memos[i].text);planner.memo_color=memos[i].color;planner.fields_dirty=true;open_board(MEMOS);}return 0;
 case WM_EXITSIZEMOVE:if(i>=0){RECT r;GetWindowRect(w,&r);memos[i].x=r.left;memos[i].y=r.top;save_plan();}return 0;
 case WM_DPICHANGED:if(i>=0)place_sticky(i);return 0;
 }
 return DefWindowProcW(w,msg,wp,lp);
}
/* ---------- the desktop widgets ---------- */
/* Small windows on the desktop, below other windows like the sticky notes: the month, today and its
   weather, the prayer times. Drag one anywhere; double-click it to open the calendar; Settings turns each off. */
static HWND widgets[3];
static int widget_index(HWND w){for(int k=0;k<3;k++)if(w&&widgets[k]==w)return k;return -1;}
static void place_widget(int k){
 Canvas c=measure_canvas;int w=scale(widget_width(k)),h=scale(widget_page(&c,theme(),false,true,k));
 if(!planner.widget_x[k]&&!planner.widget_y[k]){   /* first time: along the top left of the screen */
  MONITORINFO mi={.cbSize=sizeof(mi)};GetMonitorInfoW(MonitorFromWindow(owner,MONITOR_DEFAULTTOPRIMARY),&mi);
  int x=mi.rcWork.left+scale(24);for(int i=0;i<k;i++)x+=scale(widget_width(i)+16);
  planner.widget_x[k]=x;planner.widget_y[k]=mi.rcWork.top+scale(24);}
 SetWindowPos(widgets[k],NULL,planner.widget_x[k],planner.widget_y[k],w,h,SWP_NOZORDER|SWP_NOACTIVATE);
 HRGN r=CreateRoundRectRgn(0,0,w+1,h+1,scale(28),scale(28));if(!SetWindowRgn(widgets[k],r,TRUE))DeleteObject(r);
 InvalidateRect(widgets[k],NULL,FALSE);
}
static void sync_widget(void){
 for(int k=0;k<3;k++){bool want=planner.widget&(1<<k);
  if(want&&!widgets[k]){
   widgets[k]=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_LAYERED,L"RoozPodWidget",L"روزپاد",WS_POPUP,0,0,0,0,NULL,NULL,instance,NULL);
   SetLayeredWindowAttributes(widgets[k],0,238,LWA_ALPHA);   /* a little of the desktop shows through the glass */
   place_widget(k);ShowWindow(widgets[k],SW_SHOWNOACTIVATE);}
  else if(!want&&widgets[k]){DestroyWindow(widgets[k]);widgets[k]=NULL;}
  else if(want)place_widget(k);}
}
static void redraw_widgets(void){for(int k=0;k<3;k++)if(widgets[k])InvalidateRect(widgets[k],NULL,FALSE);}
static LRESULT CALLBACK widget_proc(HWND w,UINT msg,WPARAM wp,LPARAM lp){
 int k=widget_index(w);
 switch(msg){
 case WM_ERASEBKGND:return 1;
 case WM_PAINT:{PAINTSTRUCT ps;HDC dc=BeginPaint(w,&ps);paint_window(w,dc);EndPaint(w,&ps);return 0;}
 case WM_NCHITTEST:return HTCAPTION;   /* drag it anywhere */
 case WM_SETCURSOR:SetCursor(LoadCursor(NULL,IDC_SIZEALL));return TRUE;
 case WM_NCLBUTTONDBLCLK:open_board(k==2?PRAYER:MONTH);return 0;
 case WM_EXITSIZEMOVE:if(k>=0){RECT r;GetWindowRect(w,&r);planner.widget_x[k]=r.left;planner.widget_y[k]=r.top;save_plan();}return 0;
 case WM_DPICHANGED:if(k>=0)place_widget(k);return 0;
 }
 return DefWindowProcW(w,msg,wp,lp);
}
/* ---------- weather ---------- */
/* The forecast from Open-Meteo on a worker thread; the answer comes back as WM_APP+9. */
static bool weather_busy;
static DWORD WINAPI weather_job(void *arg){
 /* arg: the path, after one byte for the kind: 0 the forecast, 1 the air */
 wchar_t *path=(wchar_t*)arg;int kind=path[0]-L'0';path++;   /* 0 the forecast, 1 the air, 2 this day in history */enum { LIMIT=64*1024 };char *body=malloc(LIMIT+1);DWORD total=0;bool ok=false;
 HINTERNET session=WinHttpOpen(L"RoozPod/" RP_VERSION_W,WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,NULL,NULL,0);
 if(session&&body){WinHttpSetTimeouts(session,10000,10000,10000,15000);
  wchar_t host[64];wide(kind==2?history_host:kind?air_source_host():weather_host,host,64);
  HINTERNET conn=WinHttpConnect(session,host,INTERNET_DEFAULT_HTTPS_PORT,0);
  HINTERNET req=conn?WinHttpOpenRequest(conn,L"GET",path,NULL,WINHTTP_NO_REFERER,WINHTTP_DEFAULT_ACCEPT_TYPES,WINHTTP_FLAG_SECURE):NULL;
  if(req){DWORD features=WINHTTP_DISABLE_COOKIES|WINHTTP_DISABLE_AUTHENTICATION;WinHttpSetOption(req,WINHTTP_OPTION_DISABLE_FEATURE,&features,sizeof(features));}
  if(req&&WinHttpSendRequest(req,NULL,0,NULL,0,0,0)&&WinHttpReceiveResponse(req,NULL)){
   DWORD status=0,count=sizeof(status);WinHttpQueryHeaders(req,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,NULL,&status,&count,NULL);
   if(status==200){DWORD got=0;ok=true;while(total<LIMIT){if(!WinHttpReadData(req,body+total,min(LIMIT-total,16384),&got)){ok=false;break;}if(!got)break;total+=got;}}}
  if(req)WinHttpCloseHandle(req);if(conn)WinHttpCloseHandle(conn);}
 if(session)WinHttpCloseHandle(session);
 if(body){if(ok)body[total]=0;else{free(body);body=NULL;}}
 if(!PostMessageW(owner,WM_APP+9,(WPARAM)kind,(LPARAM)body))free(body);
 free(path-1);return 0;
}
static void fetch_weather(void){
 if(history_due()){char h[600];history_request(h,sizeof(h));wchar_t *hp=malloc(601*sizeof(wchar_t));   /* the day's history, beside the weather */
  if(hp){hp[0]=L'2';wide(h,hp+1,600);HANDLE worker=CreateThread(NULL,0,weather_job,hp,0,NULL);if(worker)CloseHandle(worker);else free(hp);}}
 if(weather_busy||planner.no_weather||!weather_due())return;
 char p[400];weather_request(p,sizeof(p));wchar_t *path=malloc(401*sizeof(wchar_t));if(!path)return;path[0]=L'0';wide(p,path+1,400);
 weather_busy=true;HANDLE worker=CreateThread(NULL,0,weather_job,path,0,NULL);if(worker)CloseHandle(worker);else{weather_busy=false;free(path);}
}
static void fetch_air(void){   /* after the forecast: the air quality */
 char p[400];air_request(p,sizeof(p));wchar_t *path=malloc(401*sizeof(wchar_t));if(!path)return;path[0]=L'1';wide(p,path+1,400);
 HANDLE worker=CreateThread(NULL,0,weather_job,path,0,NULL);if(worker)CloseHandle(worker);else free(path);
}
static void format_memo(int kind);
static void check_update_now(void);static void install_update(void);
static void full_window(int on);
static Platform desktop={save_plan,startup,clipboard_text,notify_user,set_mask,save_feeds,open_url,quit_app,apply_hotkey,export_text,import_text,fetch_fun,sync_stickies,format_memo,check_update_now,install_update,sync_widget,fetch_weather,open_file,sync_now,paste_text,full_window};

/* ---------- painting ---------- */
/* Text fields cannot be translucent, so they paint their background with a
   brush cut from the board itself (rendered without the pointer light). */
static HBRUSH field_brush;
static HBITMAP field_bitmap;
static uint32_t *field_bits;static int field_bits_w,field_bits_h;
static bool field_brush_stale=true;
static void paint_window(HWND w,HDC target);
static bool needs_field_brush(void);
static void refresh_field_brush(HDC target){
 /* The whole page at its final size, even while the window is still easing to it. */
 RECT rc={0,0,scale(board_width()),scale(planner.height)};if(rc.right<=0||rc.bottom<=0)return;
 BITMAPINFO info={0};info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);info.bmiHeader.biWidth=rc.right;info.bmiHeader.biHeight=-rc.bottom;
 info.bmiHeader.biPlanes=1;info.bmiHeader.biBitCount=32;info.bmiHeader.biCompression=BI_RGB;
 void *bits=NULL;HBITMAP bmp=CreateDIBSection(target,&info,DIB_RGB_COLORS,&bits,NULL,0);if(!bmp)return;
 HDC dc=CreateCompatibleDC(target);HGDIOBJ old=SelectObject(dc,bmp);
 Canvas c={dc,{bits,rc.right,rc.bottom}};
 int mx=planner.mouse_x,my=planner.mouse_y;planner.mouse_x=planner.mouse_y=-1;
 planner_paint(&c,theme(),-1);
 planner.mouse_x=mx;planner.mouse_y=my;
 GdiFlush();SelectObject(dc,old);DeleteDC(dc);
 HBRUSH brush=CreatePatternBrush(bmp);
 if(brush){if(field_brush)DeleteObject(field_brush);if(field_bitmap)DeleteObject(field_bitmap);field_brush=brush;field_bitmap=bmp;field_bits=bits;field_bits_w=rc.right;field_bits_h=rc.bottom;}
 else DeleteObject(bmp);
 field_brush_stale=false;
}
/* Page transitions: the previous page and the new one, each drawn once,
   cross-fade with a short slide in the direction of travel while the window
   height eases to its new size. Frames only blend the two images, so the
   animation keeps up with the screen. */
enum { PAGE_MS=200 };   /* interaction feedback stays within 200 ms */
static uint32_t *trans_bits,*trans_next;static int trans_w,trans_h,trans_from_height,next_w,next_h,trans_dir;static DWORD trans_start;
static float transition_ease(void){
 if(!trans_bits)return 1;float t=(GetTickCount()-trans_start)/(float)PAGE_MS;if(t>1)t=1;
 return t<.5f?4*t*t*t:1-(2-2*t)*(2-2*t)*(2-2*t)/2;   /* ease in and out */
}
static inline uint32_t pixel_at(const uint32_t *px,int w,int h,int x,int y){
 if(x<0)x=0;if(x>=w)x=w-1;if(y<0)y=0;if(y>=h)y=h-1;return px[(size_t)y*w+x];
}
/* One frame of the transition into the window's bitmap. */
static void blend_transition(uint32_t *out,int w,int h){
 float e=transition_ease();unsigned a=(unsigned)(e*256),b=256-a;
 int shift=scale(16),in=(int)((1-e)*shift)*trans_dir,away=(int)(e*shift/2)*trans_dir;
 for(int y=0;y<h;y++)for(int x=0;x<w;x++){
  uint32_t n=pixel_at(trans_next,next_w,next_h,x+in,y),o=pixel_at(trans_bits,trans_w,trans_h,x-away,y);
  out[(size_t)y*w+x]=((((n&0xff00ff)*a+(o&0xff00ff)*b)>>8)&0xff00ff)|((((n&0xff00)*a+(o&0xff00)*b)>>8)&0xff00);
 }
}
static void paint_window(HWND w,HDC target){
 planner.now_ms=GetTickCount();
 RECT rc;GetClientRect(w,&rc);if(rc.right<=0||rc.bottom<=0)return;
 if(w==board&&field_brush_stale&&needs_field_brush()){refresh_field_brush(target);for(int i=0;i<16;i++)if(fields[i])InvalidateRect(fields[i],NULL,TRUE);}
 BITMAPINFO info={0};info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);info.bmiHeader.biWidth=rc.right;info.bmiHeader.biHeight=-rc.bottom;
 info.bmiHeader.biPlanes=1;info.bmiHeader.biBitCount=32;info.bmiHeader.biCompression=BI_RGB;
 HDC dc=CreateCompatibleDC(target);void *bits=NULL;HBITMAP bmp=CreateDIBSection(target,&info,DIB_RGB_COLORS,&bits,NULL,0);
 if(!bmp){DeleteDC(dc);return;}
 HGDIOBJ old=SelectObject(dc,bmp);
 Canvas c={dc,{bits,rc.right,rc.bottom}};Palette p=theme();
 if(w==pop)hover_page(&c,snapshot,p,true);
 else if(w==notice)notice_page(&c,notice_kind,notice_title,notice_detail,p,true);
 else if(sticky_index(w)>=0)sticky_page(&c,&memos[sticky_index(w)],p,true);
 else if(widget_index(w)>=0)widget_page(&c,p,true,true,widget_index(w));
 else{
  if(trans_bits&&trans_next)blend_transition((uint32_t*)bits,rc.right,rc.bottom);
  else planner_paint(&c,p,hover_part);
 }
 GdiFlush();BitBlt(target,0,0,rc.right,rc.bottom,dc,0,0,SRCCOPY);SelectObject(dc,old);DeleteObject(bmp);DeleteDC(dc);
}
static void round_corners(HWND w,int width,int height){
 typedef HRESULT (WINAPI *SetAttribute)(HWND,DWORD,LPCVOID,DWORD);
 static SetAttribute set;static int tried;
 if(!tried){tried=1;HMODULE dwm=LoadLibraryW(L"dwmapi.dll");if(dwm)set=(SetAttribute)(void*)GetProcAddress(dwm,"DwmSetWindowAttribute");}
 DWORD round=2;/* DWMWA_WINDOW_CORNER_PREFERENCE = 33, DWMWCP_ROUND = 2 (Windows 11) */
 if(set&&SUCCEEDED(set(w,33,&round,sizeof(round))))return;
 HRGN r=CreateRoundRectRgn(0,0,width+1,height+1,scale(16),scale(16));if(!SetWindowRgn(w,r,TRUE))DeleteObject(r);
}

/* ---------- native text fields ---------- */
static const int field_ids[]={QUERY_FIELD,TITLE_FIELD,CLOCK_FIELD,DATE_FIELD,FEEDS_FIELD,CITY_FIELD,MEMO_FIELD,LINK_FIELD,NOTE_FIELD,LOAN_FIELD,CHECK_FIELD};
/* Multi-line fields: shown by Windows itself, and Return makes a new line. */
static bool multi_line(int id){return id==FEEDS_FIELD||id==MEMO_FIELD;}
enum { FIELD_COUNT=sizeof(field_ids)/sizeof(field_ids[0]) };
_Static_assert(FIELD_COUNT<=16,"fields[] holds 16");
static int field_slot(int id){for(int i=0;i<FIELD_COUNT;i++)if(field_ids[i]==id)return i;return -1;}
static const Part *field_part(int id){for(int i=0;i<planner.count;i++)if(planner.parts[i].kind==EDIT&&planner.parts[i].id==id)return &planner.parts[i];return NULL;}
static void put_text(HWND w,const char *utf8){
 static wchar_t value[RP_TEXT],lines[RP_TEXT*2];wide(utf8,value,RP_TEXT);int k=0;
 for(int i=0;value[i]&&k<RP_TEXT*2-2;i++){if(value[i]==L'\n')lines[k++]=L'\r';lines[k++]=value[i];}lines[k]=0;SetWindowTextW(w,lines);
}
static void rich_store(HWND f,char *out,size_t cap);
static int field_background(HWND w);
static void rich_load(HWND f,const char *markup);
static void read_field(int slot){
 if(field_ids[slot]==MEMO_FIELD&&fields[slot]){rich_store(fields[slot],draft_memo,sizeof(draft_memo));return;}   /* the note editor shows formatting; it is stored with marks */
 size_t cap;char *dst=field_buffer(field_ids[slot],&cap);if(!dst||!fields[slot])return;
 static wchar_t value[MAX_FEEDS*(URL_BYTES+2)];GetWindowTextW(fields[slot],value,(int)(sizeof(value)/sizeof(value[0])));
 int k=0;for(int i=0;value[i];i++)if(value[i]!=L'\r')value[k++]=value[i];value[k]=0;
 if(!WideCharToMultiByte(CP_UTF8,0,value,-1,dst,(int)cap,NULL,NULL))dst[0]=0;
}
static WNDPROC edit_proc;
static void perform(int id);
/* Where the text cursor is, for the board to draw. */
enum { CARET_BLINK_MS=530 };
static void update_caret(void){
 HWND f=GetFocus();int slot=-1;for(int i=0;i<FIELD_COUNT;i++)if(fields[i]&&fields[i]==f)slot=i;
 if(slot<0||multi_line(field_ids[slot])){if(planner.caret_id){planner.caret_id=0;KillTimer(board,3);InvalidateRect(board,NULL,FALSE);}return;}
 static wchar_t text[512];int n=GetWindowTextW(f,text,512);DWORD a=0,b=0;SendMessageW(f,EM_GETSEL,(WPARAM)&a,(LPARAM)&b);
 if((int)b>n)b=(DWORD)n;
 planner.caret_id=field_ids[slot];planner.select_all=n>0&&a==0&&(int)b==n;
 planner.caret_byte=b?WideCharToMultiByte(CP_UTF8,0,text,(int)b,NULL,0,NULL,NULL):0;
 planner.caret_on=true;SetTimer(board,3,CARET_BLINK_MS,NULL);InvalidateRect(board,NULL,FALSE);
}
static bool memo_newline(HWND f);static bool memo_click(HWND f,LPARAM lp);static void memo_state(HWND f);static void board_layout(void);
/* Ctrl+Backspace in a one-line field: the word before the cursor goes (a rich editor does this itself). */
static void delete_word(HWND f){
 static wchar_t t[512];int n=GetWindowTextW(f,t,512);DWORD a=0,b=0;SendMessageW(f,EM_GETSEL,(WPARAM)&a,(LPARAM)&b);
 if(a==b){int k=(int)a;if(k>n)k=n;while(k>0&&t[k-1]==L' ')k--;while(k>0&&t[k-1]!=L' ')k--;a=(DWORD)k;}
 SendMessageW(f,EM_SETSEL,a,b);SendMessageW(f,EM_REPLACESEL,TRUE,(LPARAM)L"");
}
static bool skip_return;   /* the Return a list item already handled */
static LRESULT CALLBACK field_proc(HWND w,UINT msg,WPARAM wp,LPARAM lp){
 if(msg==WM_LBUTTONDOWN){int slot=-1;for(int i=0;i<FIELD_COUNT;i++)if(fields[i]==w)slot=i;
  if(slot>=0&&field_ids[slot]==MEMO_FIELD&&GetPropW(w,L"RoozPodRich")&&memo_click(w,lp)){read_field(slot);return 0;}}   /* a checklist's box, ticked */
 if(msg==WM_CHAR&&wp==L'\r'&&skip_return){skip_return=false;return 0;}
 if(msg==WM_CHAR&&wp==0x7f)return 0;   /* Ctrl+Backspace types this; the key itself is handled below */
 if(msg==WM_KEYUP||msg==WM_LBUTTONUP){int slot=-1;for(int i=0;i<FIELD_COUNT;i++)if(fields[i]==w)slot=i;   /* the format buttons follow the cursor */
  if(slot>=0&&field_ids[slot]==MEMO_FIELD&&GetPropW(w,L"RoozPodRich")){LRESULT r=CallWindowProcW((WNDPROC)GetPropW(w,L"RoozPodProc")?(WNDPROC)GetPropW(w,L"RoozPodProc"):edit_proc,w,msg,wp,lp);memo_state(w);return r;}}
 if(msg==WM_KEYDOWN){
  int slot=-1;for(int i=0;i<FIELD_COUNT;i++)if(fields[i]==w)slot=i;
  if(wp==VK_RETURN&&slot>=0&&field_ids[slot]==MEMO_FIELD&&GetPropW(w,L"RoozPodRich")&&GetKeyState(VK_SHIFT)>=0&&memo_newline(w)){skip_return=true;read_field(slot);return 0;}
  if(wp==VK_ESCAPE){ShowWindow(board,SW_HIDE);return 0;}
  if(wp=='A'&&GetKeyState(VK_CONTROL)<0&&GetKeyState(VK_MENU)>=0){SendMessageW(w,EM_SETSEL,0,-1);update_caret();return 0;}   /* Ctrl+A selects everything */
  if(wp==VK_BACK&&GetKeyState(VK_CONTROL)<0&&!GetPropW(w,L"RoozPodRich")){delete_word(w);return 0;}   /* the change is read on EN_CHANGE */
  if(wp==VK_RETURN&&slot>=0&&!multi_line(field_ids[slot])){int id=planner_default_action();if(id)perform(id);return 0;}
  if(wp==VK_TAB){for(int k=1;k<=FIELD_COUNT;k++){int n=(slot+(GetKeyState(VK_SHIFT)<0?FIELD_COUNT-k:k))%FIELD_COUNT;if(fields[n]){SetFocus(fields[n]);SendMessageW(fields[n],EM_SETSEL,0,-1);break;}}return 0;}
 }
 if(msg==WM_CHAR&&(wp==L'\r'||wp==L'\t'||wp==27)){
  int slot=-1;for(int i=0;i<FIELD_COUNT;i++)if(fields[i]==w)slot=i;
  if(!(wp==L'\r'&&slot>=0&&multi_line(field_ids[slot])))return 0;
 }
 WNDPROC original=(WNDPROC)GetPropW(w,L"RoozPodProc");LRESULT r=CallWindowProcW(original?original:edit_proc,w,msg,wp,lp);
 /* An empty multi-line field shows its placeholder itself: Windows has none for them. */
 if(msg==WM_SETFOCUS||msg==WM_KILLFOCUS)InvalidateRect(w,NULL,TRUE);
 if(msg==WM_PAINT&&GetWindowTextLengthW(w)==0&&GetFocus()!=w){int slot=-1;for(int i=0;i<FIELD_COUNT;i++)if(fields[i]==w)slot=i;
  const Part *a=slot>=0?field_part(field_ids[slot]):NULL;
  if(a&&a->id==MEMO_FIELD){HDC dc=GetDC(w);RECT rc;GetClientRect(w,&rc);wchar_t hint[256];wide(a->text,hint,256);Palette p=theme();
   HGDIOBJ old=SelectObject(dc,face(a->size,REGULAR));SetBkMode(dc,TRANSPARENT);SetTextColor(dc,rgb(p.faint));rc.left+=scale(4);rc.right-=scale(4);rc.top+=scale(2);
   DrawTextW(dc,hint,-1,&rc,DT_RIGHT|DT_RTLREADING|DT_WORDBREAK|DT_NOPREFIX);SelectObject(dc,old);ReleaseDC(w,dc);}}
 if(msg==WM_KEYDOWN||msg==WM_KEYUP||msg==WM_CHAR||msg==WM_SETFOCUS||msg==WM_KILLFOCUS||msg==EM_SETSEL||msg==WM_PASTE||msg==WM_CUT)update_caret();
 return r;
}
/* True while the program itself writes into fields, so EN_CHANGE is ignored. */
static bool syncing;
static void sync_fields(void){
 syncing=true;
 if(field_page!=planner.page){for(int i=0;i<FIELD_COUNT;i++)if(fields[i]){DestroyWindow(fields[i]);fields[i]=NULL;}field_page=planner.page;}
 for(int i=0;i<FIELD_COUNT;i++){
  const Part *a=field_part(field_ids[i]);
  if(!a){if(fields[i]){DestroyWindow(fields[i]);fields[i]=NULL;}continue;}
  Box b=on_screen((int)(a-planner.parts));
  bool hidden=(planner.fixed&&planner.scroll>0&&b.y<BAR_HEIGHT)||b.y+b.h>planner.height;   /* scrolled under the tabs or below the window */
  if(!fields[i]){
   bool multi=a->flags&1,rtl=a->id==QUERY_FIELD||a->id==TITLE_FIELD||a->id==CITY_FIELD||a->id==MEMO_FIELD||a->id==NOTE_FIELD;
   DWORD style=WS_CHILD|WS_VISIBLE|WS_TABSTOP|(multi?ES_MULTILINE|ES_AUTOVSCROLL|ES_WANTRETURN|(a->id==MEMO_FIELD?0:WS_VSCROLL):ES_AUTOHSCROLL)|
    (a->align==CENTER?ES_CENTER:rtl?ES_RIGHT:ES_LEFT);
   bool rich=a->id==MEMO_FIELD;   /* the note editor: a rich edit control, showing bold, underline, strike and links as they are */
   if(rich){static int loaded;if(!loaded){loaded=1;LoadLibraryW(L"Msftedit.dll");}
    style=WS_CHILD|WS_VISIBLE|WS_TABSTOP|ES_MULTILINE|ES_AUTOVSCROLL|ES_WANTRETURN|ES_NOHIDESEL;}
   fields[i]=CreateWindowExW(rich?0:rtl?WS_EX_RTLREADING:0,rich?MSFTEDIT_CLASS:L"EDIT",L"",style,0,0,0,0,board,(HMENU)(INT_PTR)(300+i),instance,NULL);
   if(!fields[i]&&rich){rich=false;fields[i]=CreateWindowExW(WS_EX_RTLREADING,L"EDIT",L"",style|ES_RIGHT,0,0,0,0,board,(HMENU)(INT_PTR)(300+i),instance,NULL);}
   SetPropW(fields[i],L"RoozPodProc",(HANDLE)SetWindowLongPtrW(fields[i],GWLP_WNDPROC,(LONG_PTR)field_proc));
   if(!edit_proc&&!rich)edit_proc=(WNDPROC)GetPropW(fields[i],L"RoozPodProc");
   if(rich){SendMessageW(fields[i],EM_SETEVENTMASK,0,ENM_CHANGE);SendMessageW(fields[i],EM_AUTOURLDETECT,AURL_ENABLEURL,0);SetPropW(fields[i],L"RoozPodRich",(HANDLE)1);}
   SendMessageW(fields[i],WM_SETFONT,(WPARAM)face(a->size,a->bold),TRUE);
   SendMessageW(fields[i],EM_SETLIMITTEXT,a->id==FEEDS_FIELD?MAX_FEEDS*URL_BYTES:a->id==MEMO_FIELD?MEMO_TEXT/2-1:200,0);
   size_t cap;const char *value=field_buffer(a->id,&cap);
   if(GetPropW(fields[i],L"RoozPodRich"))rich_load(fields[i],value?value:"");else put_text(fields[i],value?value:"");
  }
  else if(planner.fields_dirty){size_t cap;const char *value=field_buffer(a->id,&cap);
   if(GetPropW(fields[i],L"RoozPodRich"))rich_load(fields[i],value?value:"");else put_text(fields[i],value?value:"");}
  if(GetPropW(fields[i],L"RoozPodRich")){   /* the panel's colour behind the text, and the ink */
   SendMessageW(fields[i],EM_SETBKGNDCOLOR,0,rgb(field_background(fields[i])));
   CHARFORMAT2W cf={0};cf.cbSize=sizeof(cf);cf.dwMask=CFM_COLOR;cf.crTextColor=rgb(theme().ink);SendMessageW(fields[i],EM_SETCHARFORMAT,SCF_ALL,(LPARAM)&cf);}
  /* A single-line edit draws its text at the top, so size it to one line and
     centre it in its box, where the board draws the placeholder. */
  int x=scale(b.x),y=scale(b.y),w=scale(b.w),h=scale(b.h);
  if(!(a->flags&1)){
   HDC dc=GetDC(fields[i]);HGDIOBJ old=SelectObject(dc,face(a->size,a->bold));TEXTMETRICW tm;
   if(GetTextMetricsW(dc,&tm)&&tm.tmHeight+2<h){y+=(h-tm.tmHeight-2)/2;h=tm.tmHeight+2;}
   SelectObject(dc,old);ReleaseDC(fields[i],dc);
  }
  /* Single-line fields are drawn by the board; the edit only takes input (and stays
     readable by screen readers), so it has no size. */
  if(!(a->flags&1)||hidden)w=h=0;
  SetWindowPos(fields[i],NULL,x,y,w,h,SWP_NOZORDER|SWP_NOACTIVATE);
 }
 planner.fields_dirty=false;
 syncing=false;
}
/* Bold, underline, strike, list or checklist on the note field's selection. */
static int wide_to_bytes(const wchar_t *w,int count){   /* UTF-8 bytes of the first `count` characters, without carriage returns */
 int bytes=0;for(int i=0;i<count&&w[i];i++){if(w[i]==L'\r')continue;wchar_t c=w[i];bytes+=c<0x80?1:c<0x800?2:(c>=0xd800&&c<0xdc00)?(i++,4):3;}return bytes;
}
static int bytes_to_wide(const wchar_t *w,int bytes){   /* the character index at a UTF-8 offset, counting carriage returns */
 int i=0,b=0;while(w[i]&&b<bytes){if(w[i]!=L'\r'){wchar_t c=w[i];b+=c<0x80?1:c<0x800?2:(c>=0xd800&&c<0xdc00)?(i++,4):3;}i++;}return i;
}
/* ---------- the note editor ---------- */
/* Notes are kept with marks (**bold**, [words](https://…)); the editor shows them as formatting.
   Character positions in the rich edit control count UTF-16 units, with "\r" between paragraphs. */
static struct {wchar_t words[160];char url[300];} rich_links[64];static int rich_link_count;
static int units_of(const char *utf8,int bytes){   /* UTF-16 units in the first `bytes` bytes */
 int u=0;for(int i=0;i<bytes&&utf8[i];i++){unsigned char c=(unsigned char)utf8[i];if((c&0xc0)!=0x80)u+=c>=0xf0?2:1;}return u;
}
static int rich_text_of(HWND f,wchar_t *w,int cap){
 GETTEXTEX gt={0};gt.cb=(DWORD)(cap*sizeof(wchar_t));gt.flags=GT_DEFAULT;gt.codepage=1200;
 int n=(int)SendMessageW(f,EM_GETTEXTEX,(WPARAM)&gt,(LPARAM)w);if(n<0)n=0;if(n>=cap)n=cap-1;w[n]=0;return n;
}
static void rich_select(HWND f,int a,int b){CHARRANGE r={a,b};SendMessageW(f,EM_EXSETSEL,0,(LPARAM)&r);}
static void rich_effects(HWND f,DWORD mask,DWORD effects){CHARFORMAT2W cf={0};cf.cbSize=sizeof(cf);cf.dwMask=mask;cf.dwEffects=effects;SendMessageW(f,EM_SETCHARFORMAT,SCF_SELECTION,(LPARAM)&cf);}
/* The direction of the whole note from its first letter, as in Telegram: Latin reads from the left. */
static void rich_direction(HWND f,bool force){
 static wchar_t w[MEMO_TEXT*2];int n=rich_text_of(f,w,MEMO_TEXT*2);char head[400];
 int k=WideCharToMultiByte(CP_UTF8,0,w,n<120?n:120,head,sizeof(head)-1,NULL,NULL);head[k>0?k:0]=0;
 int want=starts_latin(head)?1:2,had=(int)(INT_PTR)GetPropW(f,L"RoozPodDirection");
 if(want==had&&!force)return;SetPropW(f,L"RoozPodDirection",(HANDLE)(INT_PTR)want);
 CHARRANGE keep;SendMessageW(f,EM_EXGETSEL,0,(LPARAM)&keep);
 PARAFORMAT2 pf={0};pf.cbSize=sizeof(pf);pf.dwMask=PFM_ALIGNMENT|PFM_RTLPARA;pf.wAlignment=want==1?PFA_LEFT:PFA_RIGHT;pf.wEffects=want==1?0:PFE_RTLPARA;
 bool was=syncing;syncing=true;rich_select(f,0,-1);SendMessageW(f,EM_SETPARAFORMAT,0,(LPARAM)&pf);SendMessageW(f,EM_EXSETSEL,0,(LPARAM)&keep);syncing=was;
}
/* The checklist boxes in a font that has them (Vazirmatn has not). */
static void rich_boxes(HWND f){
 static wchar_t w[MEMO_TEXT*2];int len=rich_text_of(f,w,MEMO_TEXT*2);bool was=syncing;syncing=true;CHARRANGE keep;SendMessageW(f,EM_EXGETSEL,0,(LPARAM)&keep);bool moved=false;
 for(int i=0;i<len;i++)if((w[i]==0x2610||w[i]==0x2611)&&(i==0||w[i-1]==L'\r')){
  CHARFORMAT2W cf={0};cf.cbSize=sizeof(cf);cf.dwMask=CFM_FACE;memcpy(cf.szFaceName,L"Segoe UI Symbol",sizeof(L"Segoe UI Symbol"));rich_select(f,i,i+1);SendMessageW(f,EM_SETCHARFORMAT,SCF_SELECTION,(LPARAM)&cf);moved=true;}
 if(moved)SendMessageW(f,EM_EXSETSEL,0,(LPARAM)&keep);syncing=was;
}
static void rich_load(HWND f,const char *markup){
 static char plain[MEMO_TEXT];static NoteRun runs[MAX_NOTE_RUNS];int n=note_runs(markup,plain,sizeof(plain),runs,MAX_NOTE_RUNS);
 boxes_shown(plain);static wchar_t w[MEMO_TEXT*2];wide(plain,w,MEMO_TEXT*2);for(wchar_t *q=w;*q;q++)if(*q==L'\n')*q=L'\r';
 for(wchar_t *q=w;*q;q++)if((q==w||q[-1]==L'\r')&&q[0]==L'-'&&q[1]==L' ')q[0]=0x2022;   /* a list shows bullets: "- " and "• " are both two units */
 bool was=syncing;syncing=true;
 SETTEXTEX st={ST_DEFAULT,1200};SendMessageW(f,EM_SETTEXTEX,(WPARAM)&st,(LPARAM)w);
 rich_select(f,0,-1);rich_effects(f,CFM_BOLD|CFM_ITALIC|CFM_UNDERLINE|CFM_STRIKEOUT|CFM_LINK,0);
 rich_link_count=0;
 for(int k=0;k<n;k++){int a=units_of(plain,runs[k].a),b=units_of(plain,runs[k].b);rich_select(f,a,b);
  DWORD e=(runs[k].style&RICH_BOLD?CFE_BOLD:0)|(runs[k].style&RICH_ITALIC?CFE_ITALIC:0)|(runs[k].style&RICH_UNDER?CFE_UNDERLINE:0)|(runs[k].style&RICH_STRIKE?CFE_STRIKEOUT:0)|(runs[k].style&RICH_LINK?CFE_LINK:0);
  rich_effects(f,CFM_BOLD|CFM_ITALIC|CFM_UNDERLINE|CFM_STRIKEOUT|CFM_LINK,e);
  if((runs[k].style&RICH_LINK)&&rich_link_count<64){int len=b-a<159?b-a:159;memcpy(rich_links[rich_link_count].words,w+a,len*sizeof(wchar_t));rich_links[rich_link_count].words[len]=0;
   snprintf(rich_links[rich_link_count].url,sizeof(rich_links[0].url),"%s",runs[k].url);rich_link_count++;}}
 int end=(int)wcslen(w);rich_select(f,end,end);rich_effects(f,CFM_BOLD|CFM_ITALIC|CFM_UNDERLINE|CFM_STRIKEOUT|CFM_LINK,0);
 rich_boxes(f);rich_direction(f,true);syncing=was;memo_state(f);
}
/* Reads the editor back as a note with marks: its runs of one style, found by halving ranges that are not all alike. */
static void rich_runs(HWND f,const wchar_t *w,const int *off,int a,int b,NoteRun *runs,int *n){
 if(a>=b||*n>=MAX_NOTE_RUNS)return;
 rich_select(f,a,b);CHARFORMAT2W cf={0};cf.cbSize=sizeof(cf);SendMessageW(f,EM_GETCHARFORMAT,SCF_SELECTION,(LPARAM)&cf);
 DWORD all=CFM_BOLD|CFM_ITALIC|CFM_UNDERLINE|CFM_STRIKEOUT|CFM_LINK;
 if((cf.dwMask&all)!=all&&b-a>1){int m=(a+b)/2;rich_runs(f,w,off,a,m,runs,n);rich_runs(f,w,off,m,b,runs,n);return;}
 int style=(cf.dwEffects&CFE_BOLD?RICH_BOLD:0)|(cf.dwEffects&CFE_ITALIC?RICH_ITALIC:0)|(cf.dwEffects&CFE_UNDERLINE?RICH_UNDER:0)|(cf.dwEffects&CFE_STRIKEOUT?RICH_STRIKE:0);
 const char *url=NULL;
 if(cf.dwEffects&CFE_LINK){   /* a link made here: its address by its words (a bare address needs no mark) */
  for(int k=0;k<rich_link_count&&!url;k++){int len=(int)wcslen(rich_links[k].words);
   for(int s=a-len+1;s<=a&&!url;s++)if(s>=0&&!wcsncmp(w+s,rich_links[k].words,len)&&s+len>=b)url=rich_links[k].url;}}
 if(url)style|=RICH_LINK;
 if(!style)return;
 NoteRun *last=*n?&runs[*n-1]:NULL;
 if(last&&last->b==off[a]&&last->style==style&&(!url||!strcmp(last->url,url))){last->b=off[b];return;}
 runs[*n].a=off[a];runs[*n].b=off[b];runs[*n].style=style;snprintf(runs[*n].url,sizeof(runs[0].url),"%s",url?url:"");(*n)++;
}
static void rich_store(HWND f,char *out,size_t cap){
 static wchar_t w[MEMO_TEXT*2];int len=rich_text_of(f,w,MEMO_TEXT*2);
 for(int i=0;i<len;i++)if((i==0||w[i-1]==L'\r')&&w[i]==0x2022&&w[i+1]==L' ')w[i]=L'-';   /* bullets are kept as "- " */
 static char plain[MEMO_TEXT*3];static int off[MEMO_TEXT*2+1];int bytes=0;
 for(int i=0;i<len;i++){off[i]=bytes;wchar_t c=w[i]==L'\r'?L'\n':w[i];
  if(c>=0xd800&&c<0xdc00&&i+1<len){char u[8];int k=WideCharToMultiByte(CP_UTF8,0,w+i,2,u,8,NULL,NULL);if(bytes+k<(int)sizeof(plain)-1){memcpy(plain+bytes,u,k);bytes+=k;}off[++i]=bytes;continue;}
  char u[8];int k=WideCharToMultiByte(CP_UTF8,0,&c,1,u,8,NULL,NULL);if(bytes+k<(int)sizeof(plain)-1){memcpy(plain+bytes,u,k);bytes+=k;}}
 off[len]=bytes;plain[bytes]=0;
 static NoteRun runs[MAX_NOTE_RUNS];int n=0;
 bool was=syncing;syncing=true;SendMessageW(f,WM_SETREDRAW,FALSE,0);
 CHARRANGE keep;SendMessageW(f,EM_EXGETSEL,0,(LPARAM)&keep);POINT scroll;SendMessageW(f,EM_GETSCROLLPOS,0,(LPARAM)&scroll);
 CHARFORMAT2W typing={0};typing.cbSize=sizeof(typing);if(keep.cpMin==keep.cpMax)SendMessageW(f,EM_GETCHARFORMAT,SCF_SELECTION,(LPARAM)&typing);   /* bold or not for what is typed next */
 rich_runs(f,w,off,0,len,runs,&n);
 SendMessageW(f,EM_EXSETSEL,0,(LPARAM)&keep);SendMessageW(f,EM_SETSCROLLPOS,0,(LPARAM)&scroll);
 if(keep.cpMin==keep.cpMax){typing.dwMask&=CFM_BOLD|CFM_ITALIC|CFM_UNDERLINE|CFM_STRIKEOUT|CFM_LINK|CFM_FACE;SendMessageW(f,EM_SETCHARFORMAT,SCF_SELECTION,(LPARAM)&typing);}
 SendMessageW(f,WM_SETREDRAW,TRUE,0);syncing=was;
 boxes_stored(plain);note_markup(plain,runs,n,out,cap);
}
static CHARRANGE link_words;   /* the words a link is being added to */
/* Bold, underline, strike (on the selection, or on what is typed next), a list or checklist on the
   selected lines, and links: 5 remembers the selected words, 6 links them to the address typed. */
static void format_memo(int kind){
 int slot=field_slot(MEMO_FIELD);HWND f=slot>=0?fields[slot]:NULL;if(!f)return;
 if(!GetPropW(f,L"RoozPodRich"))return;
 CHARRANGE sel;SendMessageW(f,EM_EXGETSEL,0,(LPARAM)&sel);
 if(kind<3||kind==7){static const DWORD masks[]={CFM_BOLD,CFM_UNDERLINE,CFM_STRIKEOUT,0,0,0,0,CFM_ITALIC},effects[]={CFE_BOLD,CFE_UNDERLINE,CFE_STRIKEOUT,0,0,0,0,CFE_ITALIC};
  CHARFORMAT2W cf={0};cf.cbSize=sizeof(cf);SendMessageW(f,EM_GETCHARFORMAT,SCF_SELECTION,(LPARAM)&cf);
  bool on=(cf.dwMask&masks[kind])&&(cf.dwEffects&effects[kind]);rich_effects(f,masks[kind],on?0:effects[kind]);
  if(sel.cpMin==sel.cpMax){memo_state(f);SetFocus(f);return;}}   /* only what is typed next changes: nothing to read back, and reading would move the cursor and lose it */
 else if(kind<5){   /* "- " or "[ ] " at the start of each selected line, or taken away */
  static wchar_t w[MEMO_TEXT*2];int len=rich_text_of(f,w,MEMO_TEXT*2);
  const wchar_t *prefix=kind==3?L"\x2022 ":L"\x2610 ";int pl=(int)wcslen(prefix);
  int starts[400],ns=0;for(int i=0;i<=len&&ns<400;i++)if((i==0||w[i-1]==L'\r')&&i<=len)starts[ns++]=i;
  int shift=0;bool was=syncing;syncing=true;
  for(int k=ns-1;k>=0;k--){int s=starts[k],e=k+1<ns?starts[k+1]-1:len;   /* the lines the selection touches */
   if(e<sel.cpMin||s>sel.cpMax||(s==sel.cpMax&&sel.cpMax>sel.cpMin))continue;
   bool has=!wcsncmp(w+s,prefix,pl)||(kind==4&&!wcsncmp(w+s,L"\x2611 ",2));
   if(has){rich_select(f,s,s+pl);SendMessageW(f,EM_REPLACESEL,TRUE,(LPARAM)L"");shift-=pl;}
   else{rich_select(f,s,s);rich_effects(f,CFM_BOLD|CFM_UNDERLINE|CFM_STRIKEOUT|CFM_LINK,0);SendMessageW(f,EM_REPLACESEL,TRUE,(LPARAM)prefix);shift+=pl;}}
  syncing=was;rich_select(f,sel.cpMin,sel.cpMax+shift>sel.cpMin?sel.cpMax+shift:sel.cpMin);
 }
 else if(kind==5)link_words=sel;
 else if(kind==6&&link_words.cpMax>link_words.cpMin){
  static wchar_t w[MEMO_TEXT*2];rich_text_of(f,w,MEMO_TEXT*2);
  rich_select(f,link_words.cpMin,link_words.cpMax);rich_effects(f,CFM_LINK,CFE_LINK);
  if(rich_link_count<64){int len=link_words.cpMax-link_words.cpMin;if(len>159)len=159;memcpy(rich_links[rich_link_count].words,w+link_words.cpMin,len*sizeof(wchar_t));rich_links[rich_link_count].words[len]=0;
   snprintf(rich_links[rich_link_count].url,sizeof(rich_links[0].url),"%s",draft_link);rich_link_count++;}
  rich_select(f,link_words.cpMax,link_words.cpMax);rich_effects(f,CFM_LINK,0);   /* what is typed next is not part of the link */
 }
 if(kind==4)rich_boxes(f);
 read_field(slot);memo_state(f);SetFocus(f);
}
/* Return in a list or checklist item starts the next item; on an empty item it ends the list. */
static bool memo_newline(HWND f){
 static wchar_t w[MEMO_TEXT*2];int len=rich_text_of(f,w,MEMO_TEXT*2);CHARRANGE sel;SendMessageW(f,EM_EXGETSEL,0,(LPARAM)&sel);
 int s=sel.cpMin<len?sel.cpMin:len;while(s>0&&w[s-1]!=L'\r')s--;int e=s;while(e<len&&w[e]!=L'\r')e++;
 const wchar_t *prefix=!wcsncmp(w+s,L"\x2022 ",2)?L"\x2022 ":(!wcsncmp(w+s,L"\x2610 ",2)||!wcsncmp(w+s,L"\x2611 ",2))?L"\x2610 ":NULL;
 if(!prefix||sel.cpMin<s+2)return false;
 bool was=syncing;syncing=true;
 if(e-s<=2){rich_select(f,s,e);SendMessageW(f,EM_REPLACESEL,TRUE,(LPARAM)L"");}
 else{wchar_t next[4]={L'\r',prefix[0],L' ',0};SendMessageW(f,EM_REPLACESEL,TRUE,(LPARAM)next);}
 syncing=was;rich_boxes(f);return true;
}
/* A click on a checklist's box ticks or unticks it. */
static bool memo_click(HWND f,LPARAM lp){
 static wchar_t w[MEMO_TEXT*2];int len=rich_text_of(f,w,MEMO_TEXT*2);
 POINTL pt={(short)LOWORD(lp),(short)HIWORD(lp)};int i=(int)SendMessageW(f,EM_CHARFROMPOS,0,(LPARAM)&pt);
 for(int k=i;k>=i-1&&k>=0;k--)if(k<len&&(w[k]==0x2610||w[k]==0x2611)&&(k==0||w[k-1]==L'\r')){
  bool was=syncing;syncing=true;CHARRANGE keep;SendMessageW(f,EM_EXGETSEL,0,(LPARAM)&keep);
  rich_select(f,k,k+1);SendMessageW(f,EM_REPLACESEL,TRUE,(LPARAM)(w[k]==0x2610?L"\x2611":L"\x2610"));
  SendMessageW(f,EM_EXSETSEL,0,(LPARAM)&keep);syncing=was;rich_boxes(f);return true;}
 return false;
}
/* Which format buttons are lit: the styles where the cursor is (or of the whole selection), and the line's list or checklist. */
static void memo_state(HWND f){
 CHARFORMAT2W cf={0};cf.cbSize=sizeof(cf);SendMessageW(f,EM_GETCHARFORMAT,SCF_SELECTION,(LPARAM)&cf);
 int bits=0;if((cf.dwMask&CFM_BOLD)&&(cf.dwEffects&CFE_BOLD))bits|=RICH_BOLD;if((cf.dwMask&CFM_ITALIC)&&(cf.dwEffects&CFE_ITALIC))bits|=RICH_ITALIC;
 if((cf.dwMask&CFM_UNDERLINE)&&(cf.dwEffects&CFE_UNDERLINE))bits|=RICH_UNDER;if((cf.dwMask&CFM_STRIKEOUT)&&(cf.dwEffects&CFE_STRIKEOUT))bits|=RICH_STRIKE;
 static wchar_t w[MEMO_TEXT*2];int len=rich_text_of(f,w,MEMO_TEXT*2);CHARRANGE sel;SendMessageW(f,EM_EXGETSEL,0,(LPARAM)&sel);
 int s=sel.cpMin<len?sel.cpMin:len;while(s>0&&w[s-1]!=L'\r')s--;
 if(w[s]==0x2022&&w[s+1]==L' ')bits|=32;else if((w[s]==0x2610||w[s]==0x2611)&&w[s+1]==L' ')bits|=64;
 if(bits!=planner.memo_format){planner.memo_format=bits;board_layout();InvalidateRect(board,NULL,FALSE);}
}
/* Edit controls cannot be translucent; paint them with the colour the glass
   has over the paper so they blend into the panel behind them. */
static int field_background(HWND w){
 Palette p=theme();int panel=mix_color(p.paper,p.glass&0xffffff,opacity_of(p.glass)/255.f);
 for(int i=0;i<FIELD_COUNT;i++)if(fields[i]==w&&field_ids[i]!=TITLE_FIELD&&field_ids[i]!=FEEDS_FIELD)
  return mix_color(p.paper,p.glassThin&0xffffff,opacity_of(p.glassThin)/255.f);
 return panel;
}

/* ---------- flyout ---------- */
static RECT anchor;
/* Where a window of this size sits next to the notification area: above a
   bottom taskbar, below a top one, beside a vertical one. `dx,dy` point away
   from the taskbar, for the opening slide. */
static void anchored(int width,int height,int *x,int *y,int *dx,int *dy){
 MONITORINFO mi={.cbSize=sizeof(mi)};GetMonitorInfoW(MonitorFromRect(&anchor,MONITOR_DEFAULTTONEAREST),&mi);
 RECT work=mi.rcWork,full=mi.rcMonitor;int gap=scale(12);
 int cx=(anchor.left+anchor.right)/2,cy=(anchor.top+anchor.bottom)/2;
 *dx=0;*dy=-1;
 if(work.left>full.left&&cx<work.left){*x=work.left+gap;*y=cy-height/2;*dx=1;*dy=0;}
 else if(work.right<full.right&&cx>work.right){*x=work.right-width-gap;*y=cy-height/2;*dx=-1;*dy=0;}
 else if(work.top>full.top&&cy<work.top){*x=cx-width/2;*y=work.top+gap;*dy=1;}
 else{*x=cx-width/2;*y=work.bottom-height-gap;}
 if(*x>work.right-width-gap)*x=work.right-width-gap;
 if(*x<work.left+gap)*x=work.left+gap;
 if(*y>work.bottom-height-gap)*y=work.bottom-height-gap;
 if(*y<work.top+gap)*y=work.top+gap;
}
/* Per-monitor DPI: windows are laid out at the scale of the monitor they
   open on, so nothing is stretched (and blurred) by Windows. */
static int monitor_dpi(HMONITOR m){
 typedef HRESULT (WINAPI *GetDpi)(HMONITOR,int,UINT*,UINT*);static GetDpi get;static int tried;
 if(!tried){tried=1;HMODULE shcore=LoadLibraryW(L"shcore.dll");if(shcore)get=(GetDpi)(void*)GetProcAddress(shcore,"GetDpiForMonitor");}
 UINT x=0,y=0;if(get&&SUCCEEDED(get(m,0,&x,&y))&&x)return (int)x;
 HDC screen=GetDC(NULL);int d=GetDeviceCaps(screen,LOGPIXELSY);ReleaseDC(NULL,screen);return d;
}
static void set_dpi(int value){
 if(value<=0||value==dpi)return;
 dpi=value;
 for(int i=0;i<64;i++)for(int j=0;j<3;j++)if(faces[i][j]){DeleteObject(faces[i][j]);faces[i][j]=NULL;}
 field_page=-1;   /* text fields are recreated with fonts for the new scale */
}
static void update_anchor(void){
 NOTIFYICONIDENTIFIER id={.cbSize=sizeof(id),.hWnd=owner,.uID=1};
 if(FAILED(Shell_NotifyIconGetRect(&id,&anchor))){POINT p;GetCursorPos(&p);anchor=(RECT){p.x,p.y,p.x+1,p.y+1};}
 HMONITOR mon=MonitorFromRect(&anchor,MONITOR_DEFAULTTONEAREST);set_dpi(monitor_dpi(mon));
 MONITORINFO mi={.cbSize=sizeof(mi)};GetMonitorInfoW(mon,&mi);
 planner.max_height=unscale(mi.rcWork.bottom-mi.rcWork.top)-32;
}

/* Opening and closing: a short fade with a slide away from the taskbar. */
enum { OPEN_MS=200, CLOSE_MS=140, SLIDE=14 };
static int anim_dir;          /* 1 opening, -1 closing, 0 idle */
static DWORD anim_start;
static int board_x,board_y,slide_x,slide_y;
static int full_x=-1,full_y=-1;   /* where the full window was left */
static int sizing;static POINT size_from;static RECT size_rect;   /* the edge being dragged, from where */
static void place_board(void){
 int width=scale(board_width()),height=scale(planner.height);
 if(trans_bits){float e=transition_ease();height=(int)(trans_from_height+(height-trans_from_height)*e);}
 if(planner.wide){   /* the full window: where it was left, or centred on the screen of the tray icon; it fades, without sliding */
  HMONITOR mon=MonitorFromRect(&anchor,MONITOR_DEFAULTTONEAREST);MONITORINFO mi={.cbSize=sizeof(mi)};GetMonitorInfoW(mon,&mi);
  if(full_x<0){full_x=(mi.rcWork.left+mi.rcWork.right-width)/2;full_y=(mi.rcWork.top+mi.rcWork.bottom-height)/2;}
  board_x=full_x;board_y=full_y;slide_x=slide_y=0;
 }else anchored(width,height,&board_x,&board_y,&slide_x,&slide_y);
 float t=1;
 if(anim_dir){t=(GetTickCount()-anim_start)/(float)(anim_dir>0?OPEN_MS:CLOSE_MS);if(t>1)t=1;if(anim_dir<0)t=1-t;}
 float ease=1-(1-t)*(1-t)*(1-t);
 int off=(int)((1-ease)*scale(SLIDE));
 SetWindowPos(board,planner.wide?HWND_NOTOPMOST:HWND_TOPMOST,board_x-slide_x*off,board_y-slide_y*off,width,height,SWP_NOACTIVATE);
 SetLayeredWindowAttributes(board,0,(BYTE)(opacity_step(planner.board_alpha)*ease),LWA_ALPHA);
 round_corners(board,width,height);
}
/* ---------- accessibility ---------- */
/* The board is drawn by hand, so every clickable part also gets a standard
   Win32 control of zero size. Narrator and NVDA read and press those, and
   Tab moves through them; the board draws the focus ring. */
enum { PROXY_BASE=600, DETAILS_PROXY=599 };
static HWND proxies[MAX_PARTS],details_proxy;
static bool rebuilding_proxies;
static WNDPROC button_proc;
static bool wheel_proxy(HWND w){int i=GetDlgCtrlID(w)-PROXY_BASE;return i>=0&&i<planner.count&&planner.parts[i].kind==WHEEL;}
static LRESULT CALLBACK proxy_proc(HWND w,UINT msg,WPARAM wp,LPARAM lp){
 if(msg==WM_GETDLGCODE&&(planner.page==MONTH||wheel_proxy(w)))return CallWindowProcW(button_proc,w,msg,wp,lp)|DLGC_WANTARROWS;
 if(msg==WM_KEYDOWN&&(wp==VK_UP||wp==VK_DOWN)&&wheel_proxy(w)){SendMessageW(board,WM_KEYDOWN,wp,lp);return 0;}
 if(msg==WM_GETDLGCODE&&planner.page==MONTH)return CallWindowProcW(button_proc,w,msg,wp,lp)|DLGC_WANTARROWS;
 if(msg==WM_KEYDOWN&&planner.page==MONTH&&(wp==VK_LEFT||wp==VK_RIGHT||wp==VK_UP||wp==VK_DOWN||wp==VK_PRIOR||wp==VK_NEXT||wp==VK_HOME)){
  SendMessageW(board,WM_KEYDOWN,wp,lp);return 0;}
 return CallWindowProcW(button_proc,w,msg,wp,lp);
}
static void sync_proxies(void){
 HWND focused=GetFocus();bool had_focus=false;
 for(int i=0;i<MAX_PARTS;i++)if(proxies[i]&&proxies[i]==focused)had_focus=true;
 if(details_proxy&&details_proxy==focused)had_focus=true;
 rebuilding_proxies=true;
 for(int i=0;i<MAX_PARTS;i++)if(proxies[i]){DestroyWindow(proxies[i]);proxies[i]=NULL;}
 if(details_proxy){DestroyWindow(details_proxy);details_proxy=NULL;}
 for(int i=0;i<planner.count;i++){
  if(!planner_focusable(i))continue;
  const Part *a=&planner.parts[i];int role=planner_role(i);
  DWORD style=WS_CHILD|WS_VISIBLE|WS_TABSTOP|BS_NOTIFY|(role==ROLE_CHECKBOX?BS_CHECKBOX:role==ROLE_RADIO?BS_RADIOBUTTON:BS_PUSHBUTTON);
  char label[512];wchar_t name[512];planner_label(i,label,sizeof(label));wide(label,name,512);
  HWND h=proxies[i]=CreateWindowExW(WS_EX_RTLREADING,L"BUTTON",name,style,scale(a->bounds.x),scale(a->bounds.y),0,0,board,(HMENU)(INT_PTR)(PROXY_BASE+i),instance,NULL);
  button_proc=(WNDPROC)SetWindowLongPtrW(h,GWLP_WNDPROC,(LONG_PTR)proxy_proc);
  if(role!=ROLE_BUTTON)SendMessageW(h,BM_SETCHECK,planner_checked(i)?BST_CHECKED:BST_UNCHECKED,0);
  if(a->kind==SWITCH&&!a->enabled)EnableWindow(h,FALSE);
 }
 if(planner.page==MONTH){
  static char text[RP_TEXT];static wchar_t value[RP_TEXT];planner_details_text(text,sizeof(text));wide(text,value,RP_TEXT);
  details_proxy=CreateWindowExW(WS_EX_RTLREADING,L"EDIT",value,WS_CHILD|WS_VISIBLE|WS_TABSTOP|ES_MULTILINE|ES_READONLY|ES_RIGHT,0,0,0,0,board,(HMENU)(INT_PTR)DETAILS_PROXY,instance,NULL);
 }
 rebuilding_proxies=false;
 if(had_focus){if(planner.focus>=0&&proxies[planner.focus])SetFocus(proxies[planner.focus]);else SetFocus(board);}
}
/* Fields paint as soon as they exist or change: give them the current page's brush first. */
/* The board under the fields is only needed by the multi-line feeds field, which shows through to it. */
static bool needs_field_brush(void){for(int i=0;i<planner.count;i++)if(planner.parts[i].kind==EDIT&&planner.parts[i].id==FEEDS_FIELD)return true;return false;}
static void renew_field_brush(void){
 if(!needs_field_brush()){field_brush_stale=false;return;}   /* one full paint less on every layout */
 HDC dc=GetDC(board);refresh_field_brush(dc);ReleaseDC(board,dc);
 for(int i=0;i<FIELD_COUNT;i++)if(fields[i])InvalidateRect(fields[i],NULL,TRUE);
}
static void board_layout(void){
 planner_layout(mask);field_brush_stale=true;
 if(hover_part>=planner.count)hover_part=-1;
 sync_fields();sync_proxies();place_board();
 renew_field_brush();
 InvalidateRect(board,NULL,FALSE);
 if(planner.marquee)SetTimer(board,9,40,NULL);else KillTimer(board,9);   /* scrolling titles */
 if(backdrop_moves())SetTimer(board,11,50,NULL);else KillTimer(board,11);   /* the moving backdrop */
}
static void animate(int dir){
 anim_dir=dir;anim_start=GetTickCount();SetTimer(board,1,10,NULL);place_board();
}
/* The board drawn at a size into a new pixel buffer. */
static uint32_t *render_board(int width,int height){
 HDC screen=GetDC(NULL);BITMAPINFO info={0};info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);info.bmiHeader.biWidth=width;info.bmiHeader.biHeight=-height;
 info.bmiHeader.biPlanes=1;info.bmiHeader.biBitCount=32;info.bmiHeader.biCompression=BI_RGB;
 void *bits=NULL;uint32_t *copy=NULL;HBITMAP bmp=CreateDIBSection(screen,&info,DIB_RGB_COLORS,&bits,NULL,0);
 if(bmp){HDC dc=CreateCompatibleDC(screen);HGDIOBJ old=SelectObject(dc,bmp);Canvas c={dc,{bits,width,height}};
  planner_paint(&c,theme(),-1);GdiFlush();
  copy=malloc((size_t)width*height*4);if(copy)memcpy(copy,bits,(size_t)width*height*4);
  SelectObject(dc,old);DeleteDC(dc);DeleteObject(bmp);}
 ReleaseDC(NULL,screen);return copy;
}
static void end_transition(void){free(trans_bits);free(trans_next);trans_bits=trans_next=NULL;}
/* The current frame, for the page transition. */
static void capture_transition(void){
 RECT rc;GetClientRect(board,&rc);if(rc.right<=0||rc.bottom<=0||!IsWindowVisible(board))return;
 HDC screen=GetDC(NULL);BITMAPINFO info={0};info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);info.bmiHeader.biWidth=rc.right;info.bmiHeader.biHeight=-rc.bottom;
 info.bmiHeader.biPlanes=1;info.bmiHeader.biBitCount=32;info.bmiHeader.biCompression=BI_RGB;
 void *bits=NULL;HBITMAP bmp=CreateDIBSection(screen,&info,DIB_RGB_COLORS,&bits,NULL,0);
 if(bmp){HDC dc=CreateCompatibleDC(screen);HGDIOBJ old=SelectObject(dc,bmp);Canvas c={dc,{bits,rc.right,rc.bottom}};
  planner_paint(&c,theme(),-1);GdiFlush();
  end_transition();trans_bits=malloc((size_t)rc.right*rc.bottom*4);
  if(trans_bits){memcpy(trans_bits,bits,(size_t)rc.right*rc.bottom*4);trans_w=rc.right;trans_h=rc.bottom;trans_from_height=rc.bottom;trans_start=GetTickCount();}
  SelectObject(dc,old);DeleteDC(dc);DeleteObject(bmp);}
 ReleaseDC(NULL,screen);
}
static void hide_board(void);
static void perform(int id){
 if(id==HIDE_BOARD){hide_board();return;}   /* the – at the top */
 for(int i=0;i<FIELD_COUNT;i++)read_field(i);
 int page=planner.page,step=planner.onboard_step;
 /* Anything that may change the page (or a step of the setup) gets a transition. */
 bool moves=(id>=TAB_MONTH&&id<=GO_BACK)||id==GO_SETTINGS||(id>=OPEN_CALENDARS&&id<=OPEN_FEEDS)||id==SAVE_FEEDS||id==OPEN_PRAYER||id==OPEN_CITIES||
  id==OPEN_FUN||(id>=ONB_NEXT&&id<=ONB_FINISH)||(id>=CITY_FIRST&&id<CITY_FIRST+CITY_COUNT);
 if(moves&&anim_dir==0)capture_transition();
 planner_action(desktop,id,mask);
 if(planner.feedback[0])SetTimer(board,13,FEEDBACK_MS,NULL);   /* the notice goes after a while */
 bool changed=planner.page!=page||planner.onboard_step!=step;
 if(!changed&&trans_bits)end_transition();
 if(planner.page!=page)hover_part=-1;
 if(!planner.wide&&!in_small(planner.page)){end_transition();full_window(1);return;}   /* the rest of the app is in the full window */
 board_layout();
 if(changed&&trans_bits){
  /* Forward (a tab further left, a deeper page, the next step) enters from the left, as the interface reads right to left. */
  trans_dir=planner.page>page||(planner.page==page&&planner.onboard_step>step)?1:-1;
  next_w=scale(board_width());next_h=scale(planner.height);trans_next=render_board(next_w,next_h);
  if(!trans_next)end_transition();else{trans_start=GetTickCount();SetTimer(board,2,10,NULL);}
 }
 if(planner.page!=page){
  for(int i=0;i<FIELD_COUNT;i++)if(fields[i]){SetFocus(fields[i]);return;}
  SetFocus(board);
 }
}
static void hidepop(void);
/* The full window: the same board, larger, as an ordinary window (in the taskbar and Alt+Tab, not above the others). */
static void board_style(bool full){
 LONG_PTR ex=GetWindowLongPtrW(board,GWL_EXSTYLE);
 ex=full?(ex&~(WS_EX_TOOLWINDOW|WS_EX_TOPMOST))|WS_EX_APPWINDOW:(ex&~WS_EX_APPWINDOW)|WS_EX_TOOLWINDOW|WS_EX_TOPMOST;
 SetWindowLongPtrW(board,GWL_EXSTYLE,ex);
}
static void full_window(int on){
 if(on&&planner.page==ONBOARD)return;
 bool was=IsWindowVisible(board);if(was&&!planner.wide)ShowWindow(board,SW_HIDE);   /* the small window gives way */
 planner.wide=on?1:0;board_style(on);field_page=-1;anim_dir=0;
 if(!on)return;
 update_anchor();hidepop();planner.mouse_x=planner.mouse_y=-1;
 anim_dir=1;anim_start=GetTickCount();board_layout();ShowWindow(board,SW_SHOW);SetForegroundWindow(board);SetTimer(board,1,10,NULL);
 for(int i=0;i<FIELD_COUNT;i++)if(fields[i]){SetFocus(fields[i]);return;}
 SetFocus(board);
}
static void open_board(int page){
 if(!in_small(page)){if(page!=planner.page)open_page(page);full_window(1);return;}   /* a section of the full window */
 bool visible=IsWindowVisible(board)&&anim_dir>=0;
 if(page!=planner.page)open_page(page);   /* the same page as before keeps what was on it */
 if(page==MONTH)planner.day=planner.day?planner.day:today();
 update_anchor();hidepop();
 planner.mouse_x=planner.mouse_y=-1;
 if(!visible)anim_dir=1,anim_start=GetTickCount();
 board_layout();ShowWindow(board,SW_SHOW);SetForegroundWindow(board);
 if(!visible)SetTimer(board,1,10,NULL);
 for(int i=0;i<FIELD_COUNT;i++)if(fields[i]){SetFocus(fields[i]);return;}
 SetFocus(board);
}
/* The page the tray icon opens: the calendar, or the first-run setup until it is done. */
static int home_page(void){return reopen_page();}
static void hide_board(void){
 if(IsWindowVisible(board)&&anim_dir>=0){hidden_at=GetTickCount();animate(-1);}
}

/* Rolls a date-picker column and animates it. */
static void roll(int i,int steps,int click_y){
 planner.now_ms=GetTickCount();
 if(click_y>=0)wheel_click(i,click_y);else wheel_roll(planner.parts[i].id,steps);
 board_layout();SetTimer(board,7,10,NULL);
}
static bool drag_active;static int drag_from;static float drag_rest;   /* dragging a date column */
static void track_mouse(HWND w,LPARAM lp){
 planner.mouse_x=unscale(GET_X_LPARAM(lp));planner.mouse_y=unscale(GET_Y_LPARAM(lp));
}
static LRESULT CALLBACK board_proc(HWND w,UINT msg,WPARAM wp,LPARAM lp){
 switch(msg){
 case WM_ERASEBKGND:return 1;
 case WM_PAINT:{PAINTSTRUCT ps;HDC dc=BeginPaint(w,&ps);paint_window(w,dc);EndPaint(w,&ps);return 0;}
 case WM_NCHITTEST:if(planner.wide){   /* the full window moves by its sidebar, and by the strip along its top */
  POINT pt={GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};ScreenToClient(w,&pt);int x=unscale(pt.x),y=unscale(pt.y);
  {RECT rc;GetClientRect(w,&rc);int e=scale(6),l=pt.x<e,r=pt.x>=rc.right-e,t=pt.y<e,b=pt.y>=rc.bottom-e;   /* its edges resize it */
   if(t&&l)return HTTOPLEFT;if(t&&r)return HTTOPRIGHT;if(b&&l)return HTBOTTOMLEFT;if(b&&r)return HTBOTTOMRIGHT;if(l)return HTLEFT;if(r)return HTRIGHT;if(t)return HTTOP;if(b)return HTBOTTOM;}
  if((x>=WIDTH||y<12)&&planner_hit(x,y)<0)return HTCAPTION;}
  break;
 case WM_ACTIVATE:
  /* A click elsewhere: closes the calendar if asked to; otherwise it stays, and closes itself after 90 seconds away. */
  if(LOWORD(wp)==WA_INACTIVE&&!dialog_open&&!planner.wide){if(planner.close_outside)hide_board();else SetTimer(w,12,90000,NULL);}   /* the full window stays, like any window */
  else if(LOWORD(wp)!=WA_INACTIVE)KillTimer(w,12);
  return 0;
 case WM_TIMER:
  if(wp==9){if(!planner.marquee||!IsWindowVisible(board)||trans_bits){if(!planner.marquee)KillTimer(w,9);}else InvalidateRect(w,NULL,FALSE);return 0;}
  if(wp==7){planner.now_ms=GetTickCount();InvalidateRect(w,NULL,FALSE);if(!wheel_animating())KillTimer(w,7);return 0;}
  if(wp==3){planner.caret_on=!planner.caret_on;InvalidateRect(w,NULL,FALSE);return 0;}
  if(wp==13){KillTimer(w,13);planner.feedback[0]=0;InvalidateRect(w,NULL,FALSE);return 0;}   /* «تاریخ کپی شد.» goes */
  if(wp==12){KillTimer(w,12);if(GetForegroundWindow()!=w){hide_board();idle_reset();}return 0;}
  if(wp==11){if(!IsWindowVisible(w)||!backdrop_moves())KillTimer(w,11);else if(!trans_bits)InvalidateRect(w,NULL,FALSE);return 0;}
  if(wp==2){
   place_board();InvalidateRect(w,NULL,FALSE);
   if(GetTickCount()-trans_start>=PAGE_MS){KillTimer(w,2);end_transition();place_board();InvalidateRect(w,NULL,FALSE);}
   return 0;
  }
  if(wp==1){
   DWORD length=anim_dir>0?OPEN_MS:CLOSE_MS;bool done=GetTickCount()-anim_start>=length;
   if(done&&anim_dir<0){KillTimer(w,1);anim_dir=0;ShowWindow(w,SW_HIDE);SetLayeredWindowAttributes(w,0,255,LWA_ALPHA);
    if(planner.wide){RECT r;GetWindowRect(w,&r);full_x=r.left;full_y=r.top;planner.wide=0;board_style(false);field_page=-1;}   /* closed: the tray icon opens the small one again */
    return 0;}
   place_board();
   if(done){KillTimer(w,1);anim_dir=0;place_board();}
  }
  return 0;
 case WM_NCLBUTTONDOWN:if(planner.wide&&wp>=HTLEFT&&wp<=HTBOTTOMRIGHT){   /* resizing, by hand: the board has no frame for Windows to size */
  sizing=(int)wp;GetCursorPos(&size_from);GetWindowRect(w,&size_rect);SetCapture(w);return 0;}
  break;
 case WM_CAPTURECHANGED:sizing=0;break;
 case WM_MOUSEMOVE:{
  if(sizing){POINT c;GetCursorPos(&c);int dx=c.x-size_from.x,dy=c.y-size_from.y;RECT r=size_rect;
   bool left=sizing==HTLEFT||sizing==HTTOPLEFT||sizing==HTBOTTOMLEFT,right=sizing==HTRIGHT||sizing==HTTOPRIGHT||sizing==HTBOTTOMRIGHT;
   bool top=sizing==HTTOP||sizing==HTTOPLEFT||sizing==HTTOPRIGHT,bottom=sizing==HTBOTTOM||sizing==HTBOTTOMLEFT||sizing==HTBOTTOMRIGHT;
   if(left)r.left+=dx;if(right)r.right+=dx;if(top)r.top+=dy;if(bottom)r.bottom+=dy;
   int mw=scale(MIN_FULL_WIDTH),mh=scale(MIN_FULL_HEIGHT),mx=scale(planner.max_height>0?planner.max_height:4000);
   if(r.right-r.left<mw){if(left)r.left=r.right-mw;else r.right=r.left+mw;}
   if(r.bottom-r.top<mh){if(top)r.top=r.bottom-mh;else r.bottom=r.top+mh;}
   if(r.bottom-r.top>mx){if(top)r.top=r.bottom-mx;else r.bottom=r.top+mx;}
   set_full_size(unscale(r.right-r.left),unscale(r.bottom-r.top));full_x=r.left;full_y=r.top;board_layout();UpdateWindow(w);return 0;}
  track_mouse(w,lp);
  /* Dragging a date column: the faster the drag, the more it rolls. */
  if((wp&MK_LBUTTON)&&pressed_part>=0&&pressed_part<planner.count&&planner.parts[pressed_part].kind==WHEEL){
   static int last_y;static DWORD last_t;int y=planner.mouse_y;DWORD now=GetTickCount();
   if(!drag_active){if(abs(y-drag_from)>4){drag_active=true;last_y=y;last_t=now;drag_rest=0;}}
   else{int dy=y-last_y;float speed=fabsf((float)dy)/(float)(now-last_t+1);float gain=speed>1.6f?3.f:speed>.7f?2.f:1.f;
    drag_rest+=dy*gain;int steps=(int)(drag_rest/(WHEEL_ROW*.6f));
    if(steps){drag_rest-=steps*WHEEL_ROW*.6f;roll(pressed_part,-steps,-1);}last_y=y;last_t=now;}
   return 0;}
  if(marquee_hover(planner.mouse_x,planner.mouse_y)){planner.now_ms=GetTickCount();planner.marquee_start=planner.now_ms;SetTimer(w,9,30,NULL);}
  int hit=planner_hit(planner.mouse_x,planner.mouse_y);
  hover_part=hit;InvalidateRect(w,NULL,FALSE);
  TRACKMOUSEEVENT t={sizeof(t),TME_LEAVE,w,0};TrackMouseEvent(&t);
  bool over_field=false;for(int i=0;i<planner.count;i++){const Part *a=&planner.parts[i];if(a->kind==EDIT&&!(a->flags&1)&&part_at(i,planner.mouse_x,planner.mouse_y))over_field=true;}
  SetCursor(LoadCursor(NULL,hit>=0?IDC_HAND:over_field?IDC_IBEAM:IDC_ARROW));return 0;}
 case WM_SETCURSOR:if(LOWORD(lp)==HTCLIENT&&(HWND)wp==w)return TRUE;break;
 case WM_MOUSELEAVE:hover_part=-1;planner.mouse_x=planner.mouse_y=-1;planner.marquee_part=-1;InvalidateRect(w,NULL,FALSE);return 0;
 case WM_LBUTTONDOWN:{
  int x=unscale(GET_X_LPARAM(lp)),y=unscale(GET_Y_LPARAM(lp));
  /* A click on a drawn field focuses its edit, with the cursor at the end. */
  for(int i=0;i<planner.count;i++){const Part *a=&planner.parts[i];
   if(a->kind==EDIT&&!(a->flags&1)&&part_at(i,x,y)){int slot=field_slot(a->id);
    if(slot>=0&&fields[slot]){SetFocus(fields[slot]);int n=GetWindowTextLengthW(fields[slot]);SendMessageW(fields[slot],EM_SETSEL,n,n);update_caret();return 0;}}}
  pressed_part=planner_hit(x,y);planner.focus=-1;planner.focus_id=0;SetFocus(w);update_caret();
  drag_active=false;drag_from=y;if(pressed_part>=0&&planner.parts[pressed_part].kind==WHEEL)SetCapture(w);
  return 0;}
 case WM_LBUTTONUP:{
  if(sizing){sizing=0;ReleaseCapture();save_plan();return 0;}
  if(GetCapture()==w)ReleaseCapture();
  int hit=planner_hit(unscale(GET_X_LPARAM(lp)),unscale(GET_Y_LPARAM(lp)));
  if(drag_active){drag_active=false;pressed_part=-1;return 0;}   /* a drag, not a click */
  if(hit>=0&&hit==pressed_part&&planner.parts[hit].kind==WHEEL)roll(hit,0,unscale(GET_Y_LPARAM(lp))+planner.scroll);
  else if(hit>=0&&hit==pressed_part)perform(planner.parts[hit].id);
  pressed_part=-1;return 0;}
 case WM_MOUSEWHEEL:{
  /* Over a date-picker column the wheel rolls it; notches add up for precise touchpads. */
  static int rest;POINT pt={GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};ScreenToClient(w,&pt);
  int x=unscale(pt.x),y=unscale(pt.y);
  for(int i=0;i<planner.count;i++)if(planner.parts[i].kind==WHEEL&&part_at(i,x,y)){
   rest+=GET_WHEEL_DELTA_WPARAM(wp);int steps=rest/WHEEL_DELTA;rest-=steps*WHEEL_DELTA;
   if(steps)roll(i,-steps,-1);return 0;}
  /* The wheel scrolls a long page; the month changes only with its buttons (and Page Up/Down). */
  if(scroll_by(-GET_WHEEL_DELTA_WPARAM(wp)*60/WHEEL_DELTA)){planner.marquee_part=-1;sync_fields();InvalidateRect(w,NULL,FALSE);}
  return 0;}
 case WM_GETDLGCODE:return DLGC_WANTARROWS;   /* arrows move between days */
 case WM_DPICHANGED:set_dpi(HIWORD(wp));board_layout();return 0;
 case WM_KEYDOWN:
  if(wp==VK_ESCAPE){hide_board();return 0;}
  if((wp==VK_UP||wp==VK_DOWN)&&planner.focus>=0&&planner.focus<planner.count&&planner.parts[planner.focus].kind==WHEEL){roll(planner.focus,wp==VK_DOWN?1:-1,-1);return 0;}
  if(planner.page==MONTH){
   int delta=wp==VK_LEFT?1:wp==VK_RIGHT?-1:wp==VK_DOWN?7:wp==VK_UP?-7:0;
   if(delta&&from_day(PERSIAN,planner.day+delta).y){planner.day+=delta;board_layout();return 0;}
   if(wp==VK_PRIOR||wp==VK_NEXT){perform(wp==VK_PRIOR?PREV_MONTH:NEXT_MONTH);return 0;}
   if(wp==VK_HOME){perform(TODAY_BTN);return 0;}
  }break;
 case WM_COMMAND:
  if(LOWORD(wp)>=PROXY_BASE&&LOWORD(wp)<PROXY_BASE+MAX_PARTS&&!rebuilding_proxies){
   int i=LOWORD(wp)-PROXY_BASE;if(i>=planner.count)return 0;
   if(HIWORD(wp)==BN_SETFOCUS){planner.focus=i;planner.focus_id=planner.parts[i].id;InvalidateRect(w,NULL,FALSE);}
   else if(HIWORD(wp)==BN_KILLFOCUS){if(planner.focus==i){planner.focus=-1;InvalidateRect(w,NULL,FALSE);}}
   else if(HIWORD(wp)==BN_CLICKED){planner.focus=i;planner.focus_id=planner.parts[i].id;perform(planner.parts[i].id);}
   return 0;
  }
  if(LOWORD(wp)==IDOK&&HIWORD(wp)==0){   /* Return, from the dialog manager */
   if(planner.focus>=0)perform(planner.parts[planner.focus].id);
   else{int id=planner_default_action();if(id)perform(id);}
   return 0;
  }
  if(LOWORD(wp)==IDCANCEL){hide_board();return 0;}
  if(HIWORD(wp)==EN_CHANGE&&!syncing){int slot=LOWORD(wp)-300;
   if(slot>=0&&slot<FIELD_COUNT&&GetPropW((HWND)lp,L"RoozPodRich")){rich_direction((HWND)lp,false);return 0;}   /* the note editor is read when it is used */
   if(slot>=0&&slot<FIELD_COUNT){
    size_t cap;const char *before=field_buffer(field_ids[slot],&cap);bool was_empty=!before||!before[0];
    read_field(slot);InvalidateRect((HWND)lp,NULL,TRUE);update_caret();
    const char *after=field_buffer(field_ids[slot],&cap);
    /* The placeholder lives in the board image the field shows through. */
    if(was_empty!=(!after||!after[0])){renew_field_brush();InvalidateRect(w,NULL,FALSE);}
    if(planner_field_changed(field_ids[slot])){planner_layout(mask);sync_fields();sync_proxies();place_board();renew_field_brush();InvalidateRect(w,NULL,FALSE);}}}
  return 0;
 case WM_CTLCOLOREDIT:{Palette p=theme();HDC dc=(HDC)wp;HWND field=(HWND)lp;
  /* Only the multi-line feeds field is visible: one flat colour taken from the board under it. */
  SetTextColor(dc,rgb(p.ink));int bg=field_background(field);
  POINT at={0,0};MapWindowPoints(field,board,&at,1);RECT fr;GetClientRect(field,&fr);
  int px=at.x+fr.right/2,py=at.y+fr.bottom/2;
  if(field_bits&&px>=0&&py>=0&&px<field_bits_w&&py<field_bits_h)bg=(int)(field_bits[(size_t)py*field_bits_w+px]&0xffffff);
  SetBkColor(dc,rgb(bg));SetDCBrushColor(dc,rgb(bg));return (LRESULT)GetStockObject(DC_BRUSH);}
 case WM_CLOSE:hide_board();return 0;
 }
 return DefWindowProcW(w,msg,wp,lp);
}

/* ---------- notifications ---------- */
enum { NOTICE_IN_MS=180, NOTICE_STAY_MS=8000, NOTICE_OUT_MS=400 };
static DWORD notice_start;
static void show_notice(void){
 update_anchor();
 int width=scale(NOTICE_WIDTH),h=scale(notice_page(&measure_canvas,notice_kind,notice_title,notice_detail,theme(),false)),x,y,dx,dy;
 anchored(width,h,&x,&y,&dx,&dy);
 if(IsWindowVisible(pop))hidepop();
 SetLayeredWindowAttributes(notice,0,0,LWA_ALPHA);
 SetWindowPos(notice,HWND_TOPMOST,x,y,width,h,SWP_NOACTIVATE|SWP_SHOWWINDOW);round_corners(notice,width,h);
 InvalidateRect(notice,NULL,FALSE);notice_start=GetTickCount();SetTimer(notice,1,10,NULL);
}
static LRESULT CALLBACK notice_proc(HWND w,UINT msg,WPARAM wp,LPARAM lp){
 switch(msg){
 case WM_ERASEBKGND:return 1;
 case WM_PAINT:{PAINTSTRUCT ps;HDC dc=BeginPaint(w,&ps);paint_window(w,dc);EndPaint(w,&ps);return 0;}
 case WM_MOUSEACTIVATE:return MA_NOACTIVATE;
 case WM_LBUTTONUP:KillTimer(w,1);ShowWindow(w,SW_HIDE);
  if(notice_snoozable(notice_kind)){
   int h=notice_page(&measure_canvas,notice_kind,notice_title,notice_detail,theme(),false);
   if(inside(snooze_box(h),unscale(GET_X_LPARAM(lp)),unscale(GET_Y_LPARAM(lp)))){snooze_notice(notice_title,notice_detail);return 0;}}
  open_board(home_page());return 0;   /* a new release shows its banner on the calendar */
 case WM_SETCURSOR:SetCursor(LoadCursor(NULL,IDC_HAND));return TRUE;
 case WM_TIMER:{
  DWORD t=GetTickCount()-notice_start;float a=1;
  if(t<NOTICE_IN_MS){float k=t/(float)NOTICE_IN_MS;a=1-(1-k)*(1-k);}
  else if(t>NOTICE_IN_MS+NOTICE_STAY_MS){float k=(t-NOTICE_IN_MS-NOTICE_STAY_MS)/(float)NOTICE_OUT_MS;if(k>=1){KillTimer(w,1);ShowWindow(w,SW_HIDE);return 0;}a=1-k*k;}
  /* Stay while the pointer rests on the card. */
  POINT p;RECT r;GetCursorPos(&p);GetWindowRect(w,&r);if(PtInRect(&r,p)&&t>NOTICE_IN_MS){notice_start=GetTickCount()-NOTICE_IN_MS;a=1;}
  SetLayeredWindowAttributes(w,0,(BYTE)(255*a),LWA_ALPHA);return 0;}
 }
 return DefWindowProcW(w,msg,wp,lp);
}

/* ---------- new releases ---------- */
/* Reads GitHub's public "latest release" reply on a worker thread. */
static DWORD WINAPI release_job(void *arg){
 (void)arg;char *body=calloc(1,65537);DWORD total=0;
 HINTERNET session=WinHttpOpen(L"RoozPod/" RP_VERSION_W,WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,NULL,NULL,0);
 if(session&&body){WinHttpSetTimeouts(session,15000,15000,15000,15000);
  HINTERNET conn=WinHttpConnect(session,L"api.github.com",INTERNET_DEFAULT_HTTPS_PORT,0);
  HINTERNET req=conn?WinHttpOpenRequest(conn,L"GET",L"/repos/da3m0nz/RoozPod/releases/latest",NULL,WINHTTP_NO_REFERER,WINHTTP_DEFAULT_ACCEPT_TYPES,WINHTTP_FLAG_SECURE):NULL;
  if(req&&WinHttpSendRequest(req,L"Accept: application/vnd.github+json\r\n",(DWORD)-1L,NULL,0,0,0)&&WinHttpReceiveResponse(req,NULL)){
   DWORD got=0;while(total<65536&&WinHttpReadData(req,body+total,65536-total,&got)&&got)total+=got;}
  if(req)WinHttpCloseHandle(req);if(conn)WinHttpCloseHandle(conn);}
 if(session)WinHttpCloseHandle(session);
 if(!body||!PostMessageW(owner,WM_APP+3,0,(LPARAM)body))free(body);
 return 0;
}
static void check_release(void){
 if(planner.no_update_check)return;
 HANDLE worker=CreateThread(NULL,0,release_job,NULL,0,NULL);if(worker)CloseHandle(worker);
}
/* «بررسی الآن»: the same check, even when automatic checks are off. */
static void check_update_now(void){HANDLE worker=CreateThread(NULL,0,release_job,NULL,0,NULL);if(worker)CloseHandle(worker);else planner.update_state=3;}
/* «نصب»: the new installer, downloaded to the temporary folder with its progress, then opened.
   The installer closes RoozPod, replaces it and offers to start it again. */
static DWORD WINAPI update_job(void *arg){
 (void)arg;wchar_t *path=calloc(MAX_PATH,sizeof(wchar_t));bool ok=false;
 if(path&&GetTempPathW(MAX_PATH,path)&&SUCCEEDED(StringCchCatW(path,MAX_PATH,L"RoozPod-Setup.exe"))){
  HINTERNET session=WinHttpOpen(L"RoozPod/" RP_VERSION_W,WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,NULL,NULL,0);
  if(session){WinHttpSetTimeouts(session,15000,15000,30000,60000);
   HINTERNET conn=WinHttpConnect(session,L"github.com",INTERNET_DEFAULT_HTTPS_PORT,0);
   HINTERNET req=conn?WinHttpOpenRequest(conn,L"GET",L"/da3m0nz/RoozPod/releases/latest/download/RoozPod-Windows-Setup.exe",NULL,WINHTTP_NO_REFERER,WINHTTP_DEFAULT_ACCEPT_TYPES,WINHTTP_FLAG_SECURE):NULL;
   if(req&&WinHttpSendRequest(req,NULL,0,NULL,0,0,0)&&WinHttpReceiveResponse(req,NULL)){
    DWORD status=0,size=0,count=sizeof(status);WinHttpQueryHeaders(req,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,NULL,&status,&count,NULL);
    count=sizeof(size);WinHttpQueryHeaders(req,WINHTTP_QUERY_CONTENT_LENGTH|WINHTTP_QUERY_FLAG_NUMBER,NULL,&size,&count,NULL);
    FILE *f=status==200?_wfopen(path,L"wb"):NULL;
    if(f){static char chunk[65536];DWORD got=0,total=0;int shown=-1;ok=true;
     for(;;){if(!WinHttpReadData(req,chunk,sizeof(chunk),&got)){ok=false;break;}if(!got)break;
      if(fwrite(chunk,1,got,f)!=got){ok=false;break;}total+=got;
      int percent=size?(int)((unsigned long long)total*100/size):0;if(percent!=shown){shown=percent;PostMessageW(owner,WM_APP+5,(WPARAM)percent,0);}}
     if(fclose(f)!=0||total<100000)ok=false;}
   }
   if(req)WinHttpCloseHandle(req);if(conn)WinHttpCloseHandle(conn);WinHttpCloseHandle(session);}
 }
 if(!PostMessageW(owner,WM_APP+6,ok,(LPARAM)path))free(path);
 return 0;
}
static void install_update(void){HANDLE worker=CreateThread(NULL,0,update_job,NULL,0,NULL);if(worker)CloseHandle(worker);else planner.update_state=5;}

/* ---------- notification area ---------- */
/* The tray icon with a coloured dot at its top right corner (a holiday, a reminder today). */
static HICON icon_with_dot(HICON base,int rgb){
 ICONINFO info;if(!GetIconInfo(base,&info))return NULL;HICON out=NULL;BITMAP bm;
 if(info.hbmColor&&GetObjectW(info.hbmColor,sizeof(bm),&bm)&&bm.bmWidth>0&&bm.bmWidth==bm.bmHeight&&bm.bmWidth<=256){
  int size=bm.bmWidth;BITMAPINFO bi={0};bi.bmiHeader.biSize=sizeof(bi.bmiHeader);bi.bmiHeader.biWidth=size;bi.bmiHeader.biHeight=-size;bi.bmiHeader.biPlanes=1;bi.bmiHeader.biBitCount=32;
  HDC dc=GetDC(NULL);void *bits=NULL;HBITMAP color=CreateDIBSection(dc,&bi,DIB_RGB_COLORS,&bits,NULL,0);
  if(color&&GetDIBits(dc,info.hbmColor,0,size,bits,&bi,DIB_RGB_COLORS)==size){   /* the icon's own pixels, alpha and all */
   uint32_t *px=(uint32_t*)bits;float r=size*.2f,cx=size-r-.5f,cy=r+.5f;
   for(int y=0;y<size;y++)for(int x=0;x<size;x++){float d=sqrtf((x+.5f-cx)*(x+.5f-cx)+(y+.5f-cy)*(y+.5f-cy));if(d>=r+1.5f)continue;
    uint32_t c=d<r?(uint32_t)rgb:0xffffffu;float a=d<r?1.f:(r+1.5f-d)/1.5f;   /* the dot, ringed in white */
    uint32_t o=px[y*size+x],res=0;for(int k=0;k<24;k+=8){float v=((c>>k)&255)*a+((o>>k)&255)*(1-a);res|=(uint32_t)(v+.5f)<<k;}
    unsigned oa=o>>24,na=(unsigned)(255*a+oa*(1-a));px[y*size+x]=res|(na<<24);}
   HBITMAP mask=CreateBitmap(size,size,1,1,NULL);ICONINFO ni={TRUE,0,0,mask,color};out=CreateIconIndirect(&ni);DeleteObject(mask);}
  if(color)DeleteObject(color);ReleaseDC(NULL,dc);}
 if(info.hbmColor)DeleteObject(info.hbmColor);if(info.hbmMask)DeleteObject(info.hbmMask);
 return out;
}
static void refresh(int force){
 int j=today(),dark=!setting(personalize,L"SystemUsesLightTheme",1);
 FeedJob *job=begin_feed(mask,j);
 if(job){HANDLE worker=CreateThread(NULL,0,fetch_job,job,0,NULL);if(worker)CloseHandle(worker);else finish_feed(job);}
 planner_tick(desktop,mask,time(NULL));if(weather_due()||history_due())fetch_weather();else if(air_due())fetch_air();
 if(sync_read(false)){save_plan();sync_stickies();if(IsWindowVisible(board))board_layout();}   /* changed on another computer */static time_t last_minute;time_t minute=time(NULL)/60;
 if(!force&&j==lastday&&lastdark==dark&&minute==last_minute)return;
 last_minute=minute;lastday=j;lastdark=dark;
 display_preferences(mask);day_snapshot(mask,snapshot);int day=from_day(PERSIAN,j).d;
 {HICON base=LoadIconW(instance,MAKEINTRESOURCEW(100+31*dark+(day?day:1)));int mark=icon_mark(mask);
  static HICON marked;if(marked){DestroyIcon(marked);marked=NULL;}
  if(mark)marked=icon_with_dot(base,mark);tray.hIcon=marked?marked:base;}
 Shell_NotifyIconW(NIM_MODIFY,&tray);
 if(IsWindowVisible(board))board_layout();
 InvalidateRect(pop,NULL,FALSE);
 redraw_widgets();   /* a new day, or new weather */
}
/* The hover card fades as soon as the pointer leaves the icon. */
enum { LINGER_MS=0, FADE_IN_MS=150, FADE_OUT_MS=140 };
static DWORD pop_start,pop_left;
static bool pop_fading;
enum { HOVER_DELAY_MS=2000 };
static bool hover_pending;
static bool menu_open;static DWORD menu_closed_at;
/* An icon in the hidden-icons flyout (the "^" button) is not on the taskbar:
   the card then goes beside that flyout instead of over it. */
static void clear_overflow(int width,int height,int *x,int *y){
 MONITORINFO mi={.cbSize=sizeof(mi)};GetMonitorInfoW(MonitorFromRect(&anchor,MONITOR_DEFAULTTONEAREST),&mi);
 RECT work=mi.rcWork;int gap=scale(10),cx=(anchor.left+anchor.right)/2,cy=(anchor.top+anchor.bottom)/2;
 POINT at={cx,cy};
 if(!PtInRect(&work,at))return;   /* on the taskbar: already right */
 HWND flyout=WindowFromPoint(at);flyout=flyout?GetAncestor(flyout,GA_ROOT):NULL;
 RECT f;if(!flyout||flyout==pop||!GetWindowRect(flyout,&f)||!PtInRect(&f,at))f=anchor;
 bool bottom=mi.rcMonitor.bottom-work.bottom>0,top=work.top-mi.rcMonitor.top>0;
 if(bottom||(!top&&cy>(work.top+work.bottom)/2)){   /* taskbar below: above the flyout */
  *y=f.top-height-gap;
  if(*y<work.top+gap){*y=f.bottom-height;*x=f.left-width-gap;if(*x<work.left+gap)*x=f.right+gap;}
 }else{                                             /* taskbar above: below the flyout */
  *y=f.bottom+gap;
  if(*y+height>work.bottom-gap){*y=f.top;*x=f.left-width-gap;if(*x<work.left+gap)*x=f.right+gap;}
 }
 if(*x>work.right-width-gap)*x=work.right-width-gap;
 if(*x<work.left+gap)*x=work.left+gap;
 if(*y<work.top+gap)*y=work.top+gap;
 if(*y>work.bottom-height-gap)*y=work.bottom-height-gap;
}
static void popup(void){
 if(IsWindowVisible(board)||menu_open||GetTickCount()-menu_closed_at<1000)return;
 update_anchor();
 int h=scale(hover_page(&measure_canvas,snapshot,theme(),false)),width=scale(WIDTH),x,y,dx,dy;
 anchored(width,h,&x,&y,&dx,&dy);
 if(dx==0)clear_overflow(width,h,&x,&y);
 SetLayeredWindowAttributes(pop,0,0,LWA_ALPHA);
 SetWindowPos(pop,HWND_TOPMOST,x,y,width,h,SWP_NOACTIVATE|SWP_SHOWWINDOW);round_corners(pop,width,h);
 InvalidateRect(pop,NULL,FALSE);pop_start=GetTickCount();pop_left=0;pop_fading=false;SetTimer(owner,3,10,NULL);SetTimer(owner,2,50,NULL);
}
static void hidepop(void){ShowWindow(pop,SW_HIDE);KillTimer(owner,2);KillTimer(owner,3);pop_fading=false;pop_left=0;}
static void trayadd(void){
 Shell_NotifyIconW(NIM_ADD,&tray);tray.uVersion=NOTIFYICON_VERSION_4;Shell_NotifyIconW(NIM_SETVERSION,&tray);refresh(1);
}
/* Right-click menu, drawn with Vazirmatn in the app's colours. The hover
   card stays away while it is open and for a moment after. */
/* Today's date heads the menu; the copy items put today's date on the clipboard. */
static char menu_today[160];
static struct {int id;const char *label;} menu_items[]={
 {20,menu_today},{0,NULL},
 {11,"پنجرهٔ کامل"},{1,"تقویم"},{4,"پیش رو"},{5,"یادآور تازه"},{2,"ابزار"},{6,"جست‌وجو"},{0,NULL},
 {7,"کپی تاریخ امروز"},{8,"کپی تاریخ عددی امروز"},{0,NULL},
 {3,"تنظیمات"},{10,"دریافت نسخهٔ تازه"},{0,NULL},{9,"خروج از روزپاد"}};
enum { MENU_ITEMS=sizeof(menu_items)/sizeof(menu_items[0]) };
static void context_menu(void){
 HMENU menu=CreatePopupMenu();
 {char date[128],buf[RP_TEXT],weekday[64]="";int j=today();summary(j,0,buf);sscanf(buf,"%63[^\n]",weekday);
  date_label(PERSIAN,j,0,date,sizeof(date));snprintf(menu_today,sizeof(menu_today),"%s %s",weekday,date);}
 for(int i=0;i<MENU_ITEMS;i++){
  MENUITEMINFOW m={.cbSize=sizeof(m),.fMask=MIIM_FTYPE|MIIM_ID|MIIM_DATA|MIIM_STATE,.wID=menu_items[i].id,.dwItemData=(ULONG_PTR)i};
  m.fType=MFT_OWNERDRAW|(menu_items[i].label?0:MFT_SEPARATOR);m.fState=menu_items[i].id==20?MFS_DISABLED:0;InsertMenuItemW(menu,i,TRUE,&m);
 }
 menu_open=true;hidepop();
 POINT p;GetCursorPos(&p);SetForegroundWindow(owner);
 int cmd=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_RIGHTALIGN|TPM_RIGHTBUTTON,p.x,p.y,0,owner,NULL);
 PostMessageW(owner,WM_NULL,0,0);DestroyMenu(menu);
 menu_open=false;menu_closed_at=GetTickCount();hidepop();
 if(cmd==9)DestroyWindow(owner);
 else if(cmd==7||cmd==8){char text[200];date_label(PERSIAN,today(),cmd==8,text,sizeof(text));clipboard_text(text);}
 else if(cmd==10)open_url(releases_url);
 else if(cmd==11){if(!planner.onboarded)open_board(ONBOARD);else{if(planner.page==ONBOARD)open_page(MONTH);full_window(1);}}   /* the full window */
 else if(cmd&&cmd!=20)open_board(!planner.onboarded?ONBOARD:cmd==1?MONTH:cmd==4?UPCOMING:cmd==5?NOTES:cmd==2?CONVERT:cmd==6?SEARCH:GENERAL);
}
static void measure_menu_item(MEASUREITEMSTRUCT *m){
 int i=(int)m->itemData;bool sep=i<0||i>=MENU_ITEMS||!menu_items[i].label;
 m->itemWidth=scale(196);m->itemHeight=scale(sep?9:i==0?30:32);
}
static void draw_menu_item(DRAWITEMSTRUCT *d){
 int i=(int)d->itemData;Palette p=theme();HDC dc=d->hDC;RECT r=d->rcItem;
 int base=mix_color(p.paper,p.glass&0xffffff,opacity_of(p.glass)/255.f);
 bool header=i>=0&&i<MENU_ITEMS&&menu_items[i].id==20;
 bool selected=(d->itemState&ODS_SELECTED)!=0&&!header,sep=i<0||i>=MENU_ITEMS||!menu_items[i].label;
 HBRUSH b=CreateSolidBrush(rgb(selected&&!sep?mix_color(base,p.accent,p.dark?.30f:.16f):base));FillRect(dc,&r,b);DeleteObject(b);
 if(sep){RECT line={r.left+scale(10),(r.top+r.bottom)/2,r.right-scale(10),(r.top+r.bottom)/2+1};
  HBRUSH e=CreateSolidBrush(rgb(mix_color(base,p.ink,.14f)));FillRect(dc,&line,e);DeleteObject(e);return;}
 wchar_t label[128];wide(menu_items[i].label,label,128);
 HGDIOBJ old=SelectObject(dc,face(header?FOOTNOTE:BODY,header?BOLD:REGULAR));SetBkMode(dc,TRANSPARENT);
 SetTextColor(dc,rgb(header?p.accent:menu_items[i].id==9?p.red:p.ink));
 RECT t={r.left+scale(12),r.top,r.right-scale(16),r.bottom};
 DrawTextW(dc,label,-1,&t,DT_RIGHT|DT_VCENTER|DT_SINGLELINE|DT_RTLREADING|DT_NOPREFIX);
 SelectObject(dc,old);
}
static LRESULT CALLBACK proc(HWND w,UINT m,WPARAM wp,LPARAM lp){
 if(recreated&&m==recreated&&w==owner){trayadd();return 0;}
 switch(m){
 case WM_APP+2:finish_feed((FeedJob*)lp);refresh(1);return 0;
 case WM_APP+4:fun_arrived((Download*)lp);refresh(1);if(IsWindowVisible(board))board_layout();return 0;
 case WM_APP+9:{char *body=(char*)lp;   /* the forecast (wp 0), then the air (wp 1) */
  if(!wp){weather_busy=false;if(body&&weather_arrived(body)){if(air_due())fetch_air();refresh(1);redraw_widgets();if(IsWindowVisible(board))board_layout();}}
  else if(wp==1){if(body&&air_arrived(body)){refresh(1);if(IsWindowVisible(board))board_layout();}else if(!body)air_failed();}
  else if(body&&history_arrived(history_asked,body)&&IsWindowVisible(board))board_layout();
  free(body);return 0;}
 case WM_HOTKEY:
  if(wp==2){if(!planner.onboarded)open_board(home_page());else if(planner.wide&&IsWindowVisible(board)&&anim_dir>=0)hide_board();else if(planner.wide){ShowWindow(board,SW_RESTORE);SetForegroundWindow(board);}else full_window(1);return 0;}   /* Ctrl+Alt+Shift+R: the full window */
  if(IsWindowVisible(board)&&anim_dir>=0)hide_board();else open_board(home_page());return 0;
 case WM_APP+3:{char *body=(char*)lp;if(release_checked(body))announce_update(desktop);free(body);if(IsWindowVisible(board))board_layout();return 0;}
 case WM_APP+5:planner.update_progress=(int)wp;if(IsWindowVisible(board))board_layout();return 0;
 case WM_APP+6:{wchar_t *path=(wchar_t*)lp;
  if(wp&&(INT_PTR)ShellExecuteW(NULL,L"open",path,NULL,NULL,SW_SHOWNORMAL)>32)planner.update_state=6;else planner.update_state=5;
  free(path);if(IsWindowVisible(board))board_layout();return 0;}
 case WM_ERASEBKGND:return 1;
 case WM_PAINT:if(w==pop){PAINTSTRUCT ps;HDC dc=BeginPaint(w,&ps);paint_window(w,dc);EndPaint(w,&ps);return 0;}break;
 case WM_NCHITTEST:if(w==pop)return HTTRANSPARENT;break;
 case WM_SETTINGCHANGE:if(w==owner){read_reduce_motion();field_brush_stale=true;refresh(1);if(IsWindowVisible(board))InvalidateRect(board,NULL,FALSE);}break;
 case WM_TIMER:
  if(wp==6){KillTimer(owner,6);hover_pending=false;
   NOTIFYICONIDENTIFIER id={.cbSize=sizeof(id),.hWnd=owner,.uID=1};RECT r;POINT p;GetCursorPos(&p);
   if(SUCCEEDED(Shell_NotifyIconGetRect(&id,&r))&&PtInRect(&r,p))popup();
   return 0;}
  if(wp==1)refresh(0);
  else if(wp==13){KillTimer(owner,13);if(!IsWindowVisible(board)){Canvas c={0};warm_backdrop(&c,theme(),mask);}}
  else if(wp==4){KillTimer(owner,4);check_release();SetTimer(owner,5,24*3600*1000,NULL);}
  else if(wp==5)check_release();
  else if(wp==10){KillTimer(owner,10);if(!planner.onboarded&&!IsWindowVisible(board))open_board(ONBOARD);}   /* first run */
  else if(wp==8){SetTimer(owner,8,30*60*1000,NULL);if(fun_due(mask))fetch_fun();}   /* the first after 30 s, then every half hour */
  else if(wp==3){
   float t=(GetTickCount()-pop_start)/(float)(pop_fading?FADE_OUT_MS:FADE_IN_MS);if(t>1)t=1;
   float a=pop_fading?1-t*t:1-(1-t)*(1-t);
   SetLayeredWindowAttributes(pop,0,(BYTE)(opacity_step(planner.hover_alpha)*a),LWA_ALPHA);
   if(t>=1){KillTimer(owner,3);if(pop_fading)hidepop();}
  }
  else{NOTIFYICONIDENTIFIER id={.cbSize=sizeof(id),.hWnd=owner,.uID=1};RECT r;POINT p;GetCursorPos(&p);
   bool over=SUCCEEDED(Shell_NotifyIconGetRect(&id,&r))&&PtInRect(&r,p);DWORD now=GetTickCount();
   if(over){pop_left=0;if(pop_fading){pop_fading=false;KillTimer(owner,3);SetLayeredWindowAttributes(pop,0,(BYTE)opacity_step(planner.hover_alpha),LWA_ALPHA);}}
   else if(!pop_left)pop_left=now;
   else if(!pop_fading&&now-pop_left>=LINGER_MS){pop_fading=true;pop_start=now;SetTimer(owner,3,10,NULL);}
  }
  return 0;
 case WM_MEASUREITEM:if(((MEASUREITEMSTRUCT*)lp)->CtlType==ODT_MENU){measure_menu_item((MEASUREITEMSTRUCT*)lp);return TRUE;}break;
 case WM_DRAWITEM:if(((DRAWITEMSTRUCT*)lp)->CtlType==ODT_MENU){draw_menu_item((DRAWITEMSTRUCT*)lp);return TRUE;}break;
 case TRAY:{int e=LOWORD(lp);
  if(e==WM_RBUTTONDOWN||e==WM_RBUTTONUP){hidepop();menu_closed_at=GetTickCount();}
  /* The hover card waits until the pointer has rested on the icon for two seconds. */
  if((e==NIN_POPUPOPEN||e==WM_MOUSEMOVE)&&!IsWindowVisible(pop)&&!hover_pending){hover_pending=true;SetTimer(owner,6,HOVER_DELAY_MS,NULL);}
  if(e==NIN_SELECT||e==NIN_KEYSELECT){
   hidepop();
   if(IsWindowVisible(board)&&anim_dir>=0)hide_board();
   else if(GetTickCount()-hidden_at>300)open_board(home_page());
   return 0;}
  if(e==WM_CONTEXTMENU){hidepop();hide_board();context_menu();}
  return 0;}
 case WM_DESTROY:if(w==owner){Shell_NotifyIconW(NIM_DELETE,&tray);PostQuitMessage(0);}return 0;
 }
 return DefWindowProcW(w,m,wp,lp);
}

static int page_named(const wchar_t *s){
 static const wchar_t *names[]={L"month",L"upcoming",L"search",L"notes",L"memos",L"convert",L"general",L"calendars",L"events",L"feeds",L"prayer",L"cities",L"fun",L"onboard",L"themes"};
 for(int i=0;i<PAGE_COUNT;i++)if(!wcscmp(s,names[i]))return i;return -1;
}
int WINAPI wWinMain(HINSTANCE h,HINSTANCE prev,LPWSTR cmd,int show){
 (void)prev;(void)show;instance=h;
 /* The manifest asks for per-monitor (v2) awareness; this covers a missing manifest. */
 {typedef BOOL (WINAPI *SetContext)(HANDLE);HMODULE user=GetModuleHandleW(L"user32.dll");
  SetContext set=user?(SetContext)(void*)GetProcAddress(user,"SetProcessDpiAwarenessContext"):NULL;
  if(!set||!set((HANDLE)-4))SetProcessDPIAware();}
 HDC screen=GetDC(NULL);dpi=GetDeviceCaps(screen,LOGPIXELSY);ReleaseDC(NULL,screen);
 HANDLE lock=CreateMutexW(NULL,TRUE,L"Local\\RoozPod.Tray");if(!lock||GetLastError()==ERROR_ALREADY_EXISTS)return 0;
 for(int i=0;i<3;i++){
  wchar_t *file=fontpath[i];GetModuleFileNameW(NULL,file,MAX_PATH);wchar_t *end=wcsrchr(file,L'\\');
  if(end&&SUCCEEDED(StringCchCopyW(end+1,MAX_PATH-(end+1-file),font_files[i])))AddFontResourceExW(file,FR_PRIVATE,NULL);
 }
 wchar_t atlaspath[MAX_PATH];GetModuleFileNameW(NULL,atlaspath,MAX_PATH);wchar_t *end=wcsrchr(atlaspath,L'\\');
 if(end&&SUCCEEDED(StringCchCopyW(end+1,MAX_PATH-(end+1-atlaspath),L"type.bin")))load_atlas(_wfopen(atlaspath,L"rb"));
 measure_canvas.dc=CreateCompatibleDC(NULL);measure=&measure_canvas;planner.paint_placeholders=true;planner.paint_fields=true;planner.mouse_x=planner.mouse_y=-1;
 mask=setting(feed_key,L"Display4",(setting(feed_key,L"Display",255)&255)|1792)&PREF_MASK;
 restore_plan();display_preferences(mask);restore_links();
 WNDCLASSW cls={.lpfnWndProc=proc,.hInstance=h,.hCursor=LoadCursor(NULL,IDC_ARROW),.lpszClassName=L"RoozPodWindow",.style=CS_DROPSHADOW};
 RegisterClassW(&cls);cls.lpszClassName=L"RoozPodHover";RegisterClassW(&cls);
 cls.lpfnWndProc=board_proc;cls.lpszClassName=L"RoozPodBoard";RegisterClassW(&cls);
 cls.lpfnWndProc=notice_proc;cls.lpszClassName=L"RoozPodNotice";RegisterClassW(&cls);
 cls.lpfnWndProc=sticky_proc;cls.lpszClassName=L"RoozPodSticky";cls.style=CS_DROPSHADOW|CS_DBLCLKS;RegisterClassW(&cls);
 cls.lpfnWndProc=widget_proc;cls.lpszClassName=L"RoozPodWidget";cls.style=CS_DROPSHADOW|CS_DBLCLKS;RegisterClassW(&cls);
 owner=CreateWindowW(L"RoozPodWindow",L"روزپاد",WS_OVERLAPPED,0,0,0,0,NULL,NULL,h,NULL);
 pop=CreateWindowExW(WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW|WS_EX_TRANSPARENT|WS_EX_LAYERED,L"RoozPodHover",L"",WS_POPUP,0,0,0,0,NULL,NULL,h,NULL);
 notice=CreateWindowExW(WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW|WS_EX_TOPMOST|WS_EX_LAYERED,L"RoozPodNotice",L"",WS_POPUP,0,0,0,0,NULL,NULL,h,NULL);
 board=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_TOPMOST|WS_EX_LAYERED|WS_EX_CONTROLPARENT,L"RoozPodBoard",L"روزپاد",WS_POPUP|WS_CLIPCHILDREN,0,0,0,0,owner,NULL,h,NULL);
 tray.cbSize=sizeof(tray);tray.hWnd=owner;tray.uID=1;tray.uFlags=NIF_MESSAGE|NIF_ICON|NIF_TIP;tray.uCallbackMessage=TRAY;
 StringCchCopyW(tray.szTip,128,L"روزپاد");tray.hIcon=LoadIconW(h,MAKEINTRESOURCEW(101));
 read_reduce_motion();apply_hotkey();load_fun_cache();
 SetTimer(owner,13,1500,NULL);   /* the backdrop painted ahead of the first opening */
 SetTimer(owner,8,30000,NULL);sync_stickies();sync_widget();
 recreated=RegisterWindowMessageW(L"TaskbarCreated");trayadd();SetTimer(owner,1,10000,NULL);SetTimer(owner,4,20000,NULL);   /* first release check after 20 s, then daily */
 /* "RoozPod.exe --show month" opens a page at launch, for screenshots and checks. */
 const wchar_t *flag=cmd?wcsstr(cmd,L"--show "):NULL;
 if(flag){int page=page_named(flag+7);if(page>=0)open_board(page);}
 else if(!planner.onboarded)SetTimer(owner,10,1500,NULL);
 MSG msg;
 while(GetMessageW(&msg,NULL,0,0)>0){
  /* Ctrl+1…6, Ctrl+, Ctrl+F, Ctrl+T, Ctrl+N inside the calendar, from a field too. */
  if(msg.message==WM_KEYDOWN&&GetKeyState(VK_CONTROL)<0&&GetKeyState(VK_MENU)>=0&&IsWindowVisible(board)&&(msg.hwnd==board||IsChild(board,msg.hwnd))){
   int key=msg.wParam==VK_OEM_COMMA?',':(int)msg.wParam;int id=shortcut_action(key);if(id){perform(id);continue;}}
  /* Tab, Return and Escape between the fields and the accessibility controls. */
  if(IsWindowVisible(board)&&(msg.hwnd==board||IsChild(board,msg.hwnd))&&IsDialogMessageW(board,&msg))continue;
  TranslateMessage(&msg);DispatchMessageW(&msg);
 }
 for(int i=0;i<64;i++)for(int j=0;j<3;j++)if(faces[i][j])DeleteObject(faces[i][j]);
 for(int i=0;i<3;i++)RemoveFontResourceExW(fontpath[i],FR_PRIVATE,NULL);
 CloseHandle(lock);return 0;
}
