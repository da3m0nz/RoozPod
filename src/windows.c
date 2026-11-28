#define UNICODE
#define _UNICODE
#include <windows.h>
#include <windowsx.h>
#include <shellapi.h>
#include <strsafe.h>
#include "feed_state.h"
#include "design.h"
#define TRAY (WM_APP+1)
struct Canvas {HDC dc;};
static HWND owner,panel,pop,field,hit[64];
static HINSTANCE instance;
static NOTIFYICONDATAW tray;
static UINT recreated;
static HMENU menu;
static unsigned mask=ALL_OPTIONS;
static int lastday,lastdark=-1,mode,source,dpi=96;
static char snapshot[RP_TEXT],input[520];
static HFONT faces[64][2];
static wchar_t fontpath[2][MAX_PATH];
static int scale(int n){return MulDiv(n,dpi,96);}
static COLORREF rgb(int n){return RGB((n>>16)&255,(n>>8)&255,n&255);}
static void wide(const char *s,wchar_t *w,int n){MultiByteToWideChar(CP_UTF8,0,s,-1,w,n);}
static HFONT face(int size,bool bold){
 HFONT *f=&faces[size][bold];
 if(!*f)*f=CreateFontW(-scale(size),0,0,0,bold?700:400,0,0,0,DEFAULT_CHARSET,OUT_TT_PRECIS,0,ANTIALIASED_QUALITY,0,L"Vazirmatn");
 return *f;
}
static RECT rect(Box b){return (RECT){scale(b.x),scale(b.y),scale(b.x+b.w),scale(b.y+b.h)};}
static void fill(Canvas *c,Box b,int radius,int color){
 HDC dc=c->dc;RECT r=rect(b);
 HBRUSH brush=CreateSolidBrush(rgb(color));
 if(radius){HGDIOBJ pen=SelectObject(dc,GetStockObject(NULL_PEN)),old=SelectObject(dc,brush);
  RoundRect(dc,r.left,r.top,r.right+1,r.bottom+1,scale(2*radius),scale(2*radius));SelectObject(dc,old);SelectObject(dc,pen);}
 else FillRect(dc,&r,brush);DeleteObject(brush);
}
static void stroke(Canvas*c,int x,int y,int x2,int y2,int color,int width){
 HPEN p=CreatePen(PS_SOLID,scale(width),rgb(color));HGDIOBJ old=SelectObject(c->dc,p);
 MoveToEx(c->dc,scale(x),scale(y),NULL);LineTo(c->dc,scale(x2),scale(y2));SelectObject(c->dc,old);DeleteObject(p);
}
static int pixel_density(Canvas*c){return dpi>=144?2:1;}
static void image_pixels(Canvas*c,Box b,const uint32_t *pixels,int w,int h){
 BITMAPINFO info={0};info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);info.bmiHeader.biWidth=w;info.bmiHeader.biHeight=-h;
 info.bmiHeader.biPlanes=1;info.bmiHeader.biBitCount=32;info.bmiHeader.biCompression=BI_RGB;
 HDC dc=CreateCompatibleDC(c->dc);void *bits=NULL;HBITMAP bm=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&bits,NULL,0);
 if(bm){memcpy(bits,pixels,(size_t)w*h*4);HGDIOBJ old=SelectObject(dc,bm);
  BLENDFUNCTION blend={AC_SRC_OVER,0,255,AC_SRC_ALPHA};GdiAlphaBlend(c->dc,scale(b.x),scale(b.y),scale(b.w),scale(b.h),dc,0,0,w,h,blend);
  SelectObject(dc,old);DeleteObject(bm);}DeleteDC(dc);
}
#include "typography.h"
static int type(Canvas*c,Box b,const char *s,int size,bool bold,int color,int align,bool wrap){
 int rendered=shared_type(c,b,s,size,bold,color,align,wrap);if(rendered>=0)return rendered;
 wchar_t text[2048];wide(s,text,2048);HDC dc=c->dc;HGDIOBJ old=SelectObject(dc,face(size,bold));
 UINT flags=DT_NOPREFIX|DT_RTLREADING|(align==CENTER?DT_CENTER:align==LEADING?DT_RIGHT:DT_LEFT);
 flags|=wrap?DT_WORDBREAK:DT_SINGLELINE;RECT r=rect(b),m=r;DrawTextW(dc,text,-1,&m,flags|DT_CALCRECT);
 if(b.h){SetBkMode(dc,TRANSPARENT);SetTextColor(dc,rgb(color));
  DrawTextW(dc,text,-1,&r,flags|(wrap?0:DT_VCENTER|DT_END_ELLIPSIS));}
 SelectObject(dc,old);return MulDiv(m.bottom-m.top,96,dpi);
}
#include "win_feeds.h"
#include "planner.h"
#include "planner_actions.h"
static void refresh(int);
static void showpanel(int);
static void put_lines(HWND,const char *);
static DWORD setting(const wchar_t *path,const wchar_t *key,DWORD fallback){
 DWORD v,size=sizeof(v);
 return RegGetValueW(HKEY_CURRENT_USER,path,key,RRF_RT_REG_DWORD,NULL,&v,&size)==ERROR_SUCCESS?v:fallback;
}
static Palette theme(void){return palette(planner.appearance?planner.appearance==2:!setting(L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",L"AppsUseLightTheme",1));}
#include "win_planner.h"
static void paint_page(Canvas*c,HWND w){
 if(mode==FEEDS&&w==panel)feed_page(c,theme());
 else if(mode==EVENT_LIST&&w==panel){fill(c,box(0,0,WIDTH,445),0,theme().paper);header(c,"رویدادهای امروز",theme());}
 else if(w==pop)hover_page(c,snapshot,theme(),true);
 else if(mode==SETTINGS)settings_page(c,mask,theme());
 else converter_page(c,source,input,theme());
}
static void redraw(void){
 if(panel)RedrawWindow(panel,NULL,NULL,RDW_INVALIDATE|RDW_ALLCHILDREN);
 InvalidateRect(pop,NULL,FALSE);
}
static void put_lines(HWND w,const char *utf8){
 wchar_t value[RP_TEXT],lines[RP_TEXT*2];wide(utf8,value,RP_TEXT);int k=0;
 for(int i=0;value[i];i++){if(value[i]==L'\n')lines[k++]=L'\r';lines[k++]=value[i];}lines[k]=0;SetWindowTextW(w,lines);
}
static void refresh(int force){
 int j=today(),dark=!setting(L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",L"SystemUsesLightTheme",1);
 FeedJob *job=begin_feed(mask,j);if(job){HANDLE worker=CreateThread(NULL,0,fetch_job,job,0,NULL);if(worker)CloseHandle(worker);else finish_feed(job);redraw();}
 planner_tick(desktop,mask,time(NULL));static time_t last_minute;time_t minute=time(NULL)/60;
 if(!force && j==lastday && lastdark==dark && minute==last_minute)return;last_minute=minute;lastday=j;lastdark=dark;
 display_preferences(mask);day_snapshot(mask,snapshot);if(panel&&mode==EVENT_LIST&&field)put_lines(field,snapshot);int day=from_day(PERSIAN,j).d;
 tray.hIcon=LoadIconW(instance,MAKEINTRESOURCEW(100+31*dark+(day?day:1)));
 Shell_NotifyIconW(NIM_MODIFY,&tray);redraw();
}
static void rounded(HWND w,int width,int h){
 HRGN r=CreateRoundRectRgn(0,0,width+1,h+1,scale(24),scale(24));if(!SetWindowRgn(w,r,TRUE))DeleteObject(r);
}
static void popup(void){
 POINT p;GetCursorPos(&p);MONITORINFO mi={.cbSize=sizeof(mi)};GetMonitorInfoW(MonitorFromPoint(p,MONITOR_DEFAULTTONEAREST),&mi);
 Canvas c={GetDC(pop)};int h=scale(hover_page(&c,snapshot,theme(),false));ReleaseDC(pop,c.dc);
 int width=scale(WIDTH),x=max(mi.rcWork.left,min(p.x-width/2,mi.rcWork.right-width));
 int y=p.y-h-scale(12);if(y<mi.rcWork.top)y=min(mi.rcWork.bottom-h,p.y+scale(18));
 rounded(pop,width,h);SetWindowPos(pop,HWND_TOPMOST,x,y,width,h,SWP_NOACTIVATE|SWP_SHOWWINDOW);
 InvalidateRect(pop,NULL,FALSE);SetTimer(owner,2,160,NULL);
}
static void hidepop(void){ShowWindow(pop,SW_HIDE);KillTimer(owner,2);}
static void set_source(int value){
 int j=parse_date(source,input);source=value;numeric_date(source,j?j:today(),input);wchar_t val[36];wide(input,val,36);
 SetWindowTextW(field,val);redraw();
}
static void addbutton(int action,const char *name){
 Box b=action_box(mode,action);wchar_t label[128];wide(name,label,128);
 hit[action]=CreateWindowExW(0,L"BUTTON",label,WS_CHILD|WS_VISIBLE|WS_TABSTOP|BS_OWNERDRAW,scale(b.x),scale(b.y),scale(b.w),scale(b.h),panel,(HMENU)(INT_PTR)(100+action),instance,NULL);
}
static void syncbuttons(void){for(int i=0;i<13;i++)if(hit[i]&&is_category(i))EnableWindow(hit[i],(mask&8)!=0);}
static WNDPROC edit_proc;
static LRESULT CALLBACK date_edit(HWND w,UINT msg,WPARAM wp,LPARAM lp){
 if((msg==WM_PAINT||msg==WM_PRINTCLIENT)&&GetFocus()!=w){
  PAINTSTRUCT ps;HDC dc=msg==WM_PAINT?BeginPaint(w,&ps):(HDC)wp;
  Canvas c={dc};Palette p=theme();Box b=box(0,0,306,32);fill(&c,b,0,p.card);type(&c,b,input,21,true,p.ink,CENTER,false);
  if(msg==WM_PAINT)EndPaint(w,&ps);return 0;
 }
 LRESULT r=CallWindowProcW(edit_proc,w,msg,wp,lp);
 if(msg==WM_KILLFOCUS||msg==WM_SETFOCUS)InvalidateRect(w,NULL,FALSE);return r;
}
static void showpanel(int kind){
 hidepop();if(panel && mode==kind){SetForegroundWindow(panel);return;}
 if(panel)DestroyWindow(panel);mode=kind;memset(hit,0,sizeof(hit));
 int height=scale(kind==FEEDS?375:kind==EVENT_LIST?445:kind==SETTINGS?SETTINGS_H:CONVERTER_H),width=scale(WIDTH);
 POINT p;GetCursorPos(&p);MONITORINFO mi={.cbSize=sizeof(mi)};GetMonitorInfoW(MonitorFromPoint(p,MONITOR_DEFAULTTONEAREST),&mi);
 RECT r=mi.rcWork;panel=CreateWindowExW(WS_EX_APPWINDOW,L"RoozPodWindow",kind==FEEDS?L"تقویم‌های شخصی":kind==EVENT_LIST?L"رویدادهای امروز":kind==SETTINGS?L"تنظیمات روزپاد":L"تبدیل تاریخ",WS_POPUP|WS_CLIPCHILDREN|WS_SYSMENU,r.left+(r.right-r.left-width)/2,r.top+(r.bottom-r.top-height)/2,width,height,NULL,NULL,instance,NULL);
 rounded(panel,width,height);addbutton(CLOSE,"بستن");
 if(kind==SETTINGS){addbutton(TAB_CAL,"تقویم‌ها");addbutton(TAB_EVENTS,"رویدادها");for(int k=0;k<option_count();k++){int i=option_at(k);addbutton(i,setting_names[i]);}if(settings_tab){addbutton(CONNECT,"اتصال تقویم شخصی");addbutton(SOURCES,"منابع رویدادها");}syncbuttons();}
 else if(kind==FEEDS||kind==EVENT_LIST){
  int manager=kind==FEEDS;
  field=CreateWindowExW(manager?0:WS_EX_RTLREADING,L"EDIT",L"",WS_CHILD|WS_VISIBLE|WS_TABSTOP|WS_VSCROLL|ES_MULTILINE|ES_AUTOVSCROLL|ES_WANTRETURN|(manager?0:ES_READONLY|ES_RIGHT),scale(manager?27:18),scale(manager?169:100),scale(manager?326:344),scale(manager?99:326),panel,(HMENU)301,instance,NULL);
  SendMessageW(field,WM_SETFONT,(WPARAM)face(manager?14:16,false),TRUE);
  if(manager){char urls[MAX_FEEDS*(URL_BYTES+2)]="";for(int i=0;i<saved_feeds.n;i++){size_t n=strlen(urls);snprintf(urls+n,sizeof(urls)-n,"%s%s",i?"\n":"",saved_feeds.url[i]);}
   put_lines(field,urls);SendMessageW(field,EM_SETLIMITTEXT,MAX_FEEDS*URL_BYTES,0);addbutton(SAVE_FEEDS,"ذخیره و همگام‌سازی");}else put_lines(field,snapshot);
 }
 else{
  for(int i=0;i<3;i++)addbutton(SOURCE+i,calnames[i]);input[0]=0;
  field=CreateWindowExW(0,L"EDIT",L"",WS_CHILD|WS_VISIBLE|WS_TABSTOP|ES_CENTER|ES_AUTOHSCROLL,scale(37),scale(217),scale(306),scale(32),panel,(HMENU)300,instance,NULL);
  edit_proc=(WNDPROC)SetWindowLongPtrW(field,GWLP_WNDPROC,(LONG_PTR)date_edit);
  SendMessageW(field,WM_SETFONT,(WPARAM)face(21,true),TRUE);SendMessageW(field,EM_SETLIMITTEXT,70,0);set_source(PERSIAN);
 }
 ShowWindow(panel,SW_SHOW);SetForegroundWindow(panel);
}
static void trayadd(void){
 Shell_NotifyIconW(NIM_ADD,&tray);tray.uVersion=NOTIFYICON_VERSION_4;Shell_NotifyIconW(NIM_SETVERSION,&tray);refresh(1);
}
static void buffer(HWND w,HDC target){
 RECT r;GetClientRect(w,&r);HDC dc=CreateCompatibleDC(target);HBITMAP bmp=CreateCompatibleBitmap(target,r.right,r.bottom);
 HGDIOBJ old=SelectObject(dc,bmp);Canvas c={dc};paint_page(&c,w);
 BitBlt(target,0,0,r.right,r.bottom,dc,0,0,SRCCOPY);SelectObject(dc,old);DeleteObject(bmp);DeleteDC(dc);
}
static LRESULT CALLBACK proc(HWND w,UINT m,WPARAM wp,LPARAM lp){
 if(recreated && m==recreated && w==owner){trayadd();return 0;}
 switch(m){
 case WM_APP+2:finish_feed((FeedJob*)lp);refresh(1);return 0;
 case WM_ERASEBKGND:return 1;
 case WM_PRINTCLIENT:if(w==panel||w==pop){buffer(w,(HDC)wp);return 0;}break;
 case WM_PAINT:if(w==panel||w==pop){PAINTSTRUCT ps;HDC dc=BeginPaint(w,&ps);buffer(w,dc);EndPaint(w,&ps);return 0;}break;
 case WM_NCHITTEST:
  if(w==pop)return HTTRANSPARENT;
  if(w==panel){POINT p={GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};ScreenToClient(w,&p);if(p.y<scale(87)&&p.x>scale(58))return HTCAPTION;}break;
 case WM_SETTINGCHANGE:if(w==owner)refresh(1);break;
 case WM_MEASUREITEM:{MEASUREITEMSTRUCT *s=(void*)lp;if(s->CtlType==ODT_MENU){s->itemWidth=scale(170);s->itemHeight=scale(37);return TRUE;}break;}
 case WM_DRAWITEM:{
  DRAWITEMSTRUCT *s=(void*)lp;Canvas c={s->hDC};
  if(s->CtlType==ODT_MENU){
   Palette p=theme();RECT r=s->rcItem;int save=SaveDC(c.dc);SetViewportOrgEx(c.dc,r.left,r.top,NULL);
   Box b=box(0,0,MulDiv(r.right-r.left,96,dpi),MulDiv(r.bottom-r.top,96,dpi));
   fill(&c,b,0,(s->itemState&ODS_SELECTED)?p.tint:p.card);b.w-=14;
   type(&c,b,s->itemID==5?"⚙ تنظیمات عمومی":s->itemID==1?"تقویم‌ها و رویدادها":s->itemID==2?"تبدیل تاریخ":s->itemID==4?"رویدادهای امروز":"خروج از روزپاد",15,false,p.ink,LEADING,false);
   RestoreDC(c.dc,save);return TRUE;
  }
  if(w==panel&&s->CtlType==ODT_BUTTON){
   int id=s->CtlID-100;Box b=action_box(mode,id);int saved=SaveDC(c.dc);
   SetViewportOrgEx(c.dc,-scale(b.x),-scale(b.y),NULL);paint_page(&c,panel);RestoreDC(c.dc,saved);
   if((s->itemState&ODS_FOCUS)&&!(s->itemState&ODS_NOFOCUSRECT)){RECT r=s->rcItem;InflateRect(&r,-2,-2);DrawFocusRect(c.dc,&r);}
   return TRUE;
  }break;}
 case WM_CTLCOLOREDIT:{Palette p=theme();SetTextColor((HDC)wp,rgb(p.ink));SetBkColor((HDC)wp,rgb(p.card));SetDCBrushColor((HDC)wp,rgb(p.card));return (LRESULT)GetStockObject(DC_BRUSH);}
 case WM_TIMER:
  if(wp==1)refresh(0);
  else{NOTIFYICONIDENTIFIER id={.cbSize=sizeof(id),.hWnd=owner,.uID=1};RECT r;POINT p;GetCursorPos(&p);
   if(FAILED(Shell_NotifyIconGetRect(&id,&r)) || !PtInRect(&r,p))hidepop();}return 0;
 case TRAY:{int e=LOWORD(lp);
  if((e==NIN_POPUPOPEN||e==WM_MOUSEMOVE)&&!IsWindowVisible(pop))popup();
  if(e==NIN_POPUPCLOSE)hidepop();
  if(e==NIN_SELECT||e==NIN_KEYSELECT){hidepop();open_board(MONTH);return 0;}
  if(e==WM_CONTEXTMENU){
   hidepop();POINT p;GetCursorPos(&p);SetForegroundWindow(owner);
   int cmd=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_RIGHTALIGN|TPM_RIGHTBUTTON,p.x,p.y,0,owner,NULL);PostMessageW(owner,WM_NULL,0,0);
   if(cmd==3)DestroyWindow(owner);else if(cmd==5)open_board(GENERAL);else if(cmd)showpanel(cmd==4?EVENT_LIST:cmd);
  }return 0;}
 case WM_COMMAND:if(w==panel){
  int id=LOWORD(wp)-100;
  if(LOWORD(wp)==300&&HIWORD(wp)==EN_CHANGE){wchar_t val[128];GetWindowTextW(field,val,128);WideCharToMultiByte(CP_UTF8,0,val,-1,input,sizeof(input),NULL,NULL);InvalidateRect(panel,NULL,FALSE);}
  else if(id==CLOSE||LOWORD(wp)==IDCANCEL)DestroyWindow(panel);
  else if(id==TAB_CAL||id==TAB_EVENTS){settings_tab=id==TAB_EVENTS;DestroyWindow(panel);showpanel(SETTINGS);}
  else if(id==CONNECT)showpanel(FEEDS);
  else if(id==SOURCES)ShellExecuteW(NULL,L"open",L"https://github.com/da3m0nz/RoozPod/blob/main/SOURCES.md",NULL,NULL,SW_SHOWNORMAL);
  else if(id==SAVE_FEEDS && mode==FEEDS){
   wchar_t value[MAX_FEEDS*URL_BYTES+1];char urls[MAX_FEEDS*(URL_BYTES+2)+1];FeedList list;
   GetWindowTextW(field,value,MAX_FEEDS*URL_BYTES+1);
   if(!WideCharToMultiByte(CP_UTF8,0,value,-1,urls,sizeof(urls),NULL,NULL)||!parse_feeds(urls,&list)||!store_links(urls))MessageBoxW(panel,L"تا پنج نشانی HTTPS معتبر، هر کدام در یک سطر وارد کنید.",L"ذخیره انجام نشد",MB_OK|MB_ICONINFORMATION);
   else{use_feeds(&list);settings_tab=1;showpanel(SETTINGS);refresh(1);}
  }
  else if(HIWORD(wp)==BN_CLICKED && mode==SETTINGS && id>=0 && id<13){
   mask^=1u<<id;DWORD v=mask;RegSetKeyValueW(HKEY_CURRENT_USER,L"Software\\RoozPod",L"Display4",REG_DWORD,&v,sizeof(v));syncbuttons();refresh(1);
  }else if(HIWORD(wp)==BN_CLICKED && mode==CONVERTER&&id>=SOURCE&&id<SOURCE+3)set_source(id-SOURCE);
  return 0;}break;
 case WM_DESTROY:if(w==panel){panel=NULL;field=NULL;}if(w==owner){Shell_NotifyIconW(NIM_DELETE,&tray);PostQuitMessage(0);}return 0;
 }
 return DefWindowProcW(w,m,wp,lp);
}
int WINAPI wWinMain(HINSTANCE h,HINSTANCE prev,LPWSTR cmd,int show){
 instance=h;SetProcessDPIAware();HDC screen=GetDC(NULL);dpi=GetDeviceCaps(screen,LOGPIXELSY);ReleaseDC(NULL,screen);
 HANDLE lock=CreateMutexW(NULL,TRUE,L"Local\\RoozPod.Tray");if(!lock||GetLastError()==ERROR_ALREADY_EXISTS)return 0;
 for(int i=0;i<2;i++){
  wchar_t *file=fontpath[i];GetModuleFileNameW(NULL,file,MAX_PATH);wchar_t *end=wcsrchr(file,L'\\');
  if(end&&SUCCEEDED(StringCchCopyW(end+1,MAX_PATH-(end+1-file),i?L"Vazirmatn-Bold.ttf":L"Vazirmatn-Regular.ttf")))AddFontResourceExW(file,FR_PRIVATE,NULL);
 }
 wchar_t atlaspath[MAX_PATH];GetModuleFileNameW(NULL,atlaspath,MAX_PATH);wchar_t *end=wcsrchr(atlaspath,L'\\');
 if(end&&SUCCEEDED(StringCchCopyW(end+1,MAX_PATH-(end+1-atlaspath),L"type.bin")))load_atlas(_wfopen(atlaspath,L"rb"));
 mask=setting(L"Software\\RoozPod",L"Display4",(setting(L"Software\\RoozPod",L"Display",255)&255)|1792)&PREF_MASK;restore_plan();display_preferences(mask);restore_links();
 WNDCLASSW cls={.lpfnWndProc=proc,.hInstance=h,.hCursor=LoadCursor(NULL,IDC_ARROW),.lpszClassName=L"RoozPodWindow",.style=CS_DROPSHADOW};RegisterClassW(&cls);
 cls.lpszClassName=L"RoozPodHover";RegisterClassW(&cls);
 owner=CreateWindowW(L"RoozPodWindow",L"روزپاد",WS_OVERLAPPED,0,0,0,0,NULL,NULL,h,NULL);
 pop=CreateWindowExW(WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW|WS_EX_TRANSPARENT,L"RoozPodHover",L"",WS_POPUP,0,0,0,0,NULL,NULL,h,NULL);
 menu=CreatePopupMenu();AppendMenuW(menu,MF_OWNERDRAW,5,NULL);AppendMenuW(menu,MF_OWNERDRAW,2,NULL);AppendMenuW(menu,MF_OWNERDRAW,1,NULL);AppendMenuW(menu,MF_OWNERDRAW,4,NULL);AppendMenuW(menu,MF_OWNERDRAW,3,NULL);
 tray.cbSize=sizeof(tray);tray.hWnd=owner;tray.uID=1;tray.uFlags=NIF_MESSAGE|NIF_ICON|NIF_TIP;tray.uCallbackMessage=TRAY;
 StringCchCopyW(tray.szTip,128,L"روزپاد");tray.hIcon=LoadIconW(h,MAKEINTRESOURCEW(101));
 recreated=RegisterWindowMessageW(L"TaskbarCreated");trayadd();SetTimer(owner,1,10000,NULL);
 MSG msg;while(GetMessageW(&msg,NULL,0,0)>0){if(board&&IsWindowVisible(board)&&IsDialogMessageW(board,&msg))continue;if(panel&&IsDialogMessageW(panel,&msg))continue;TranslateMessage(&msg);DispatchMessageW(&msg);}
 DestroyMenu(menu);for(int i=0;i<64;i++)for(int j=0;j<2;j++)if(faces[i][j])DeleteObject(faces[i][j]);
 for(int i=0;i<2;i++)RemoveFontResourceExW(fontpath[i],FR_PRIVATE,NULL);CloseHandle(lock);return 0;
}
