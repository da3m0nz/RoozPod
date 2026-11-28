static HWND board,controls[84];

static const wchar_t runkey[]=L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
static int save_plan(void){
 DWORD v=planner.appearance|(planner.alert<<8);
 return RegSetKeyValueW(HKEY_CURRENT_USER,feed_key,L"Planner",REG_DWORD,&v,sizeof(v))==ERROR_SUCCESS &&
 RegSetKeyValueW(HKEY_CURRENT_USER,feed_key,L"Reminders",REG_BINARY,reminders,sizeof(reminders))==ERROR_SUCCESS;
}
static int startup(int enable){
 if(!enable)return RegDeleteKeyValueW(HKEY_CURRENT_USER,runkey,L"RoozPod")==ERROR_SUCCESS;
 wchar_t path[32768],command[32770];DWORD n=GetModuleFileNameW(NULL,path,32768);
 if(!n||n>=32768||FAILED(StringCchPrintfW(command,32770,L"\"%s\"",path)))return 0;
 return RegSetKeyValueW(HKEY_CURRENT_USER,runkey,L"RoozPod",REG_SZ,command,(DWORD)((wcslen(command)+1)*sizeof(wchar_t)))==ERROR_SUCCESS;
}
static void restore_plan(void){
 DWORD n=sizeof(reminders),v=setting(feed_key,L"Planner",0);planner.appearance=(v&255)%3;planner.alert=(v>>8)&1;
 planner.login=RegGetValueW(HKEY_CURRENT_USER,runkey,L"RoozPod",RRF_RT_REG_SZ,NULL,NULL,NULL)==ERROR_SUCCESS;
 if(RegGetValueW(HKEY_CURRENT_USER,feed_key,L"Reminders",RRF_RT_REG_BINARY,NULL,reminders,&n)!=ERROR_SUCCESS||n!=sizeof(reminders))memset(reminders,0,sizeof(reminders));
}
static int clipboard_text(const char *s){
 wchar_t w[256];wide(s,w,256);size_t n=(wcslen(w)+1)*sizeof(wchar_t);HGLOBAL mem=GlobalAlloc(GMEM_MOVEABLE,n);
 if(!mem)return 0;void *ptr=GlobalLock(mem);if(!ptr){GlobalFree(mem);return 0;}memcpy(ptr,w,n);GlobalUnlock(mem);
 int ok=0;if(OpenClipboard(board)){if(EmptyClipboard())ok=SetClipboardData(CF_UNICODETEXT,mem)!=NULL;CloseClipboard();}if(!ok)GlobalFree(mem);return ok;
}
static void open_legacy(int id){settings_tab=id==EVENT_BTN;if(panel)DestroyWindow(panel);showpanel(id==CONVERT_BTN?CONVERTER:SETTINGS);}
static void notify_plan(const char *s){NOTIFYICONDATAW n=tray;n.uFlags=NIF_INFO;n.dwInfoFlags=NIIF_INFO;StringCchCopyW(n.szInfoTitle,64,L"روزپاد");wchar_t msg[1800];wide(s,msg,1800);StringCchCopyNW(n.szInfo,256,msg,255);Shell_NotifyIconW(NIM_MODIFY,&n);}
static Platform desktop={save_plan,startup,clipboard_text,open_legacy,notify_plan};
static void read_edit(HWND h,char *out,int cap){wchar_t val[256];GetWindowTextW(h,val,256);if(!WideCharToMultiByte(CP_UTF8,0,val,-1,out,cap,NULL,NULL))out[0]=0;}
static void board_layout(void){
 for(int i=0;i<80;i++)if(controls[i]){DestroyWindow(controls[i]);controls[i]=NULL;}
 planner_layout(mask);
 for(int i=0;i<planner.count;i++){Part *a=&planner.parts[i];Box b=a->bounds;if(a->kind==LABEL)continue;
  int btn=a->kind==BUTTON;DWORD flags=WS_CHILD|WS_VISIBLE|WS_TABSTOP|(btn?BS_OWNERDRAW:a->kind==OUTPUT?ES_READONLY|ES_MULTILINE|ES_AUTOVSCROLL|WS_VSCROLL|ES_RIGHT:ES_AUTOHSCROLL|ES_RIGHT);
  wchar_t label[1024];wide(a->id==PREFS?"تنظیمات":a->text,label,1024);
  HWND h=controls[i]=CreateWindowExW(0,btn?L"BUTTON":L"EDIT",label,flags,scale(b.x),scale(b.y),scale(b.w),scale(b.h),board,(HMENU)(INT_PTR)(1000+i),instance,NULL);
  SendMessageW(h,WM_SETFONT,(WPARAM)face(15,false),TRUE);
  if(!btn){put_lines(h,a->kind==OUTPUT?planner.result:a->id==TITLE_INPUT?draft_title:a->id==CLOCK_INPUT?draft_clock:a->text);SendMessageW(h,EM_SETLIMITTEXT,240,0);}
 }InvalidateRect(board,NULL,TRUE);
}
static LRESULT CALLBACK board_proc(HWND w,UINT msg,WPARAM wp,LPARAM lp){
 if(msg==WM_PAINT){PAINTSTRUCT ps;HDC dc=BeginPaint(w,&ps);Canvas c={dc};planner_paint(&c,theme());EndPaint(w,&ps);return 0;}
 if(msg==WM_CTLCOLORSTATIC||msg==WM_CTLCOLOREDIT){Palette p=theme();SetTextColor((HDC)wp,rgb(p.ink));SetBkColor((HDC)wp,rgb(p.card));SetDCBrushColor((HDC)wp,rgb(p.card));return (LRESULT)GetStockObject(DC_BRUSH);}
 if(msg==WM_DRAWITEM){DRAWITEMSTRUCT *s=(void*)lp;int i=s->CtlID-1000;if(i>=0&&i<planner.count){Box b=planner.parts[i].bounds;Canvas c={s->hDC};int state=SaveDC(c.dc);SetViewportOrgEx(c.dc,-scale(b.x),-scale(b.y),NULL);planner_paint(&c,theme());RestoreDC(c.dc,state);if(s->itemState&ODS_FOCUS)DrawFocusRect(c.dc,&s->rcItem);return TRUE;}}
 if(msg==WM_COMMAND && HIWORD(wp)==BN_CLICKED){int idx=LOWORD(wp)-1000;if(idx>=0&&idx<planner.count&&planner.parts[idx].kind==BUTTON){
  for(int i=0;i<planner.count;i++)if(planner.parts[i].kind==EDIT){int id=planner.parts[i].id;if(id==QUERY)read_edit(controls[i],planner.query,sizeof(planner.query));if(id==TITLE_INPUT)read_edit(controls[i],draft_title,sizeof(draft_title));if(id==CLOCK_INPUT)read_edit(controls[i],draft_clock,sizeof(draft_clock));}
  int id=planner.parts[idx].id;planner_action(desktop,id,mask);board_layout();refresh(1);return 0;}}
 if(msg==WM_CLOSE){ShowWindow(w,SW_HIDE);return 0;}return DefWindowProcW(w,msg,wp,lp);
}
static void open_board(int page){
 set_page(page);
 if(!board){WNDCLASSW c={.lpfnWndProc=board_proc,.hInstance=instance,.hCursor=LoadCursor(NULL,IDC_ARROW),.lpszClassName=L"RoozPodPlanner"};RegisterClassW(&c);
 RECT r={0,0,scale(WIDTH),scale(660)};DWORD style=WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU|WS_CLIPCHILDREN;AdjustWindowRect(&r,style,FALSE);board=CreateWindowW(c.lpszClassName,L"روزپاد",style,CW_USEDEFAULT,CW_USEDEFAULT,r.right-r.left,r.bottom-r.top,NULL,NULL,instance,NULL);}
 board_layout();ShowWindow(board,SW_SHOW);SetForegroundWindow(board);
}
