#define UNICODE
#define _UNICODE
#include <windows.h>
#include <shellapi.h>
#include <strsafe.h>
#include "core.h"
#define TRAY (WM_APP+1)
static HWND owner,panel,pop,checks[8],combo,field,result;
static HINSTANCE instance;
static HFONT font;
static NOTIFYICONDATAW tray;
static UINT recreated;
static int lastday,lastdark=-1,mode;
static unsigned mask=ALL_OPTIONS;
static HMENU menu;
static wchar_t hover[RP_TEXT],fontpath[MAX_PATH];
static int scale(int n){HDC dc=GetDC(NULL);int dpi=GetDeviceCaps(dc,LOGPIXELSY);ReleaseDC(NULL,dc);return MulDiv(n,dpi,96);}
static void wide(const char *s,wchar_t *w,int n){MultiByteToWideChar(CP_UTF8,0,s,-1,w,n);}
static DWORD setting(const wchar_t *path,const wchar_t *key,DWORD fallback){
 DWORD v,size=sizeof(v);
 return RegGetValueW(HKEY_CURRENT_USER,path,key,RRF_RT_REG_DWORD,NULL,&v,&size)==ERROR_SUCCESS?v:fallback;
}
static void refresh(int force){
 int j=today(),dark=!setting(L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",L"SystemUsesLightTheme",1);
 if(!force && j==lastday && dark==lastdark)return;
 lastday=j;lastdark=dark;
 char text[RP_TEXT];summary(j,mask,text);wide(text,hover,RP_TEXT);
 int day=from_day(PERSIAN,j).d;if(!day)day=1;
 tray.hIcon=LoadIconW(instance,MAKEINTRESOURCEW(100+31*dark+day));
 Shell_NotifyIconW(NIM_MODIFY,&tray);
 InvalidateRect(pop,NULL,TRUE);
}
static void popup(void){
 POINT p;GetCursorPos(&p);
 MONITORINFO mi={.cbSize=sizeof(mi)};GetMonitorInfoW(MonitorFromPoint(p,MONITOR_DEFAULTTONEAREST),&mi);
 int width=min(scale(385),mi.rcWork.right-mi.rcWork.left-8),pad=scale(15);
 HDC dc=GetDC(pop);HFONT old=SelectObject(dc,font);
 RECT r={0,0,width-2*pad,0};DrawTextW(dc,hover,-1,&r,DT_CALCRECT|DT_WORDBREAK|DT_NOPREFIX|DT_RTLREADING);
 SelectObject(dc,old);ReleaseDC(pop,dc);
 int h=min(r.bottom+pad*2,mi.rcWork.bottom-mi.rcWork.top);
 int x=max(mi.rcWork.left,min(p.x-width/2,mi.rcWork.right-width));
 int y=p.y-h-scale(12);if(y<mi.rcWork.top)y=min(mi.rcWork.bottom-h,p.y+scale(18));
 SetWindowPos(pop,HWND_TOPMOST,x,y,width,h,SWP_NOACTIVATE|SWP_SHOWWINDOW);
 SetTimer(owner,2,160,NULL);
}
static void hidepop(void){ShowWindow(pop,SW_HIDE);KillTimer(owner,2);}
static LRESULT CALLBACK popproc(HWND w,UINT m,WPARAM wp,LPARAM lp){
 if(m==WM_NCHITTEST)return HTTRANSPARENT;
 if(m==WM_PAINT){
  PAINTSTRUCT ps;HDC dc=BeginPaint(w,&ps);RECT r;GetClientRect(w,&r);
  FillRect(dc,&r,GetSysColorBrush(COLOR_WINDOW));FrameRect(dc,&r,GetSysColorBrush(COLOR_3DLIGHT));
  InflateRect(&r,-scale(15),-scale(15));SelectObject(dc,font);SetTextColor(dc,GetSysColor(COLOR_WINDOWTEXT));SetBkMode(dc,TRANSPARENT);
  wchar_t lines[RP_TEXT];StringCchCopyW(lines,RP_TEXT,hover);
  for(wchar_t *line=lines;line && r.top<r.bottom;){
   wchar_t *next=wcschr(line,L'\n');if(next)*next++=0;
   RECT row=r;const wchar_t *value=*line?line:L" ";
   DrawTextW(dc,value,-1,&row,DT_CALCRECT|DT_WORDBREAK|DT_NOPREFIX);
   SetTextColor(dc,*line==0x25cf?RGB(180,50,50):GetSysColor(COLOR_WINDOWTEXT));
   DrawTextW(dc,value,-1,&r,DT_RIGHT|DT_RTLREADING|DT_WORDBREAK|DT_NOPREFIX);
   r.top=row.bottom;line=next;
  }
  EndPaint(w,&ps);return 0;
 }
 return DefWindowProcW(w,m,wp,lp);
}
static HWND control(const wchar_t *cls,const wchar_t *label,DWORD flags,int x,int y,int width,int height,int id){
 HWND w=CreateWindowExW(0,cls,label,WS_CHILD|WS_VISIBLE|flags,scale(x),scale(y),scale(width),scale(height),panel,(HMENU)(INT_PTR)id,instance,NULL);
 SendMessageW(w,WM_SETFONT,(WPARAM)font,TRUE);return w;
}
static void calculate(void){
 wchar_t input[128],w[RP_TEXT];char s[512],out[RP_TEXT];GetWindowTextW(field,input,128);
 WideCharToMultiByte(CP_UTF8,0,input,-1,s,sizeof(s),NULL,NULL);
 convert((int)SendMessageW(combo,CB_GETCURSEL,0,0),s,out);wide(out,w,RP_TEXT);SetWindowTextW(result,w);
}
static void showpanel(int kind){
 hidepop();if(panel)DestroyWindow(panel);mode=kind;
 const int height=kind==1?355:238;
 RECT frame={0,0,scale(344),scale(height)};
 DWORD style=WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU;AdjustWindowRect(&frame,style,FALSE);
 panel=CreateWindowExW(WS_EX_APPWINDOW,L"RoozPodWindow",kind==1?L"تنظیمات روزپاد":L"تبدیل تاریخ",style,CW_USEDEFAULT,CW_USEDEFAULT,frame.right-frame.left,frame.bottom-frame.top,NULL,NULL,instance,NULL);
 if(kind==1){
  for(int i=0;i<8;i++){wchar_t label[128];wide(options[i],label,128);
   checks[i]=control(L"BUTTON",label,BS_AUTOCHECKBOX|BS_LEFTTEXT|BS_RIGHT|WS_TABSTOP,20,12+40*i,300,32,100+i);
   SendMessageW(checks[i],BM_SETCHECK,(mask>>i)&1,0);
   if(i>=4 && i<=6)EnableWindow(checks[i],!!(mask&8));
  }
 }else{
  control(L"STATIC",L"تقویم مبدأ",SS_RIGHT,182,15,140,27,0);
  combo=control(L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_TABSTOP,20,12,152,170,201);
  for(int i=0;i<3;i++){wchar_t name[32];wide(calnames[i],name,32);SendMessageW(combo,CB_ADDSTRING,0,(LPARAM)name);}
  SendMessageW(combo,CB_SETCURSEL,0,0);
  control(L"STATIC",L"سال / ماه / روز",SS_RIGHT,170,66,152,30,0);
  field=control(L"EDIT",L"",WS_BORDER|ES_CENTER|WS_TABSTOP|ES_AUTOHSCROLL,20,62,143,34,202);
  result=control(L"STATIC",L"",SS_RIGHT,15,120,305,108,0);
  Date d=from_day(PERSIAN,today());wchar_t val[32];StringCchPrintfW(val,32,L"%04d/%02d/%02d",d.y,d.m,d.d);
  for(wchar_t *p=val;*p;p++)if(*p>=L'0' && *p<=L'9')*p+=0x6f0-L'0';
  SetWindowTextW(field,val);calculate();
 }
 ShowWindow(panel,SW_SHOW);SetForegroundWindow(panel);
}
static void trayadd(void){
 Shell_NotifyIconW(NIM_ADD,&tray);tray.uVersion=NOTIFYICON_VERSION_4;
 Shell_NotifyIconW(NIM_SETVERSION,&tray);refresh(1);
}
static LRESULT CALLBACK proc(HWND w,UINT m,WPARAM wp,LPARAM lp){
 if(recreated && m==recreated && w==owner){trayadd();return 0;}
 switch(m){
 case WM_TIMER:
  if(wp==1)refresh(0);
  else{NOTIFYICONIDENTIFIER id={.cbSize=sizeof(id),.hWnd=owner,.uID=1};RECT r;POINT p;GetCursorPos(&p);
   if(FAILED(Shell_NotifyIconGetRect(&id,&r)) || !PtInRect(&r,p))hidepop();}
  return 0;
 case TRAY:{
  int event=LOWORD(lp);
  if(event==NIN_POPUPOPEN || event==WM_MOUSEMOVE){if(!IsWindowVisible(pop))popup();}
  if(event==NIN_POPUPCLOSE)hidepop();
  if(event==NIN_SELECT || event==NIN_KEYSELECT || event==WM_CONTEXTMENU){
   hidepop();POINT p;GetCursorPos(&p);SetForegroundWindow(owner);
   int cmd=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_RIGHTALIGN|TPM_RIGHTBUTTON,p.x,p.y,0,owner,NULL);
   PostMessageW(owner,WM_NULL,0,0);
   if(cmd==3)DestroyWindow(owner);else if(cmd)showpanel(cmd);
  }
  return 0;}
 case WM_COMMAND:
  if(w==panel && mode==1 && LOWORD(wp)>=100 && LOWORD(wp)<108 && HIWORD(wp)==BN_CLICKED){
   int i=LOWORD(wp)-100;mask^=1u<<i;DWORD v=mask;
   RegSetKeyValueW(HKEY_CURRENT_USER,L"Software\\RoozPod",L"Display",REG_DWORD,&v,sizeof(v));
   for(int k=4;k<=6;k++)EnableWindow(checks[k],!!(mask&8));refresh(1);
  }else if(w==panel && mode==2 && result && (HIWORD(wp)==EN_CHANGE || HIWORD(wp)==CBN_SELCHANGE))calculate();
  return 0;
 case WM_DESTROY:
  if(w==panel){panel=NULL;result=NULL;}
  if(w==owner){Shell_NotifyIconW(NIM_DELETE,&tray);PostQuitMessage(0);}return 0;
 }
 return DefWindowProcW(w,m,wp,lp);
}
int WINAPI wWinMain(HINSTANCE h,HINSTANCE prev,LPWSTR cmd,int show){
 instance=h;SetProcessDPIAware();
 HANDLE lock=CreateMutexW(NULL,TRUE,L"Local\\RoozPod.Tray");if(!lock || GetLastError()==ERROR_ALREADY_EXISTS)return 0;
 GetModuleFileNameW(NULL,fontpath,MAX_PATH);wchar_t *end=wcsrchr(fontpath,L'\\');
 if(end && (size_t)(end-fontpath)<MAX_PATH-18){StringCchCopyW(end+1,MAX_PATH-(end+1-fontpath),L"Vazirmatn.ttf");AddFontResourceExW(fontpath,FR_PRIVATE,NULL);}
 font=CreateFontW(-scale(16),0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Vazirmatn");
 mask=setting(L"Software\\RoozPod",L"Display",255)&255;
 WNDCLASSW cls={.lpfnWndProc=proc,.hInstance=h,.hCursor=LoadCursor(NULL,IDC_ARROW),.hbrBackground=GetSysColorBrush(COLOR_BTNFACE),.lpszClassName=L"RoozPodWindow"};RegisterClassW(&cls);
 cls.lpszClassName=L"RoozPodHover";cls.lpfnWndProc=popproc;RegisterClassW(&cls);
 owner=CreateWindowW(L"RoozPodWindow",L"روزپاد",WS_OVERLAPPED,0,0,0,0,NULL,NULL,h,NULL);
 pop=CreateWindowExW(WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW|WS_EX_TRANSPARENT,L"RoozPodHover",L"",WS_POPUP,0,0,0,0,NULL,NULL,h,NULL);
 menu=CreatePopupMenu();AppendMenuW(menu,MF_STRING,2,L"تبدیل تاریخ");AppendMenuW(menu,MF_STRING,1,L"تنظیمات");AppendMenuW(menu,MF_SEPARATOR,0,NULL);AppendMenuW(menu,MF_STRING,3,L"خروج از روزپاد");
 tray.cbSize=sizeof(tray);tray.hWnd=owner;tray.uID=1;tray.uFlags=NIF_MESSAGE|NIF_ICON|NIF_TIP;tray.uCallbackMessage=TRAY;
 StringCchCopyW(tray.szTip,128,L"روزپاد");tray.hIcon=LoadIconW(h,MAKEINTRESOURCEW(101));
 recreated=RegisterWindowMessageW(L"TaskbarCreated");trayadd();SetTimer(owner,1,10000,NULL);
 MSG msg;while(GetMessageW(&msg,NULL,0,0)>0){if(panel && IsDialogMessageW(panel,&msg))continue;TranslateMessage(&msg);DispatchMessageW(&msg);}
 DestroyMenu(menu);DeleteObject(font);RemoveFontResourceExW(fontpath,FR_PRIVATE,NULL);CloseHandle(lock);return 0;
}
