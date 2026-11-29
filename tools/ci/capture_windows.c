/* CI helper: runs RoozPod and saves the flyout of every page as BMP files. */
#include <stdio.h>
#define wWinMain roozpod_main
#include "../../src/windows.c"
#undef wWinMain
static void take(HWND w,const char *name){
 RECT r;GetWindowRect(w,&r);int width=r.right-r.left,height=r.bottom-r.top;if(width<=0||height<=0)exit(3);
 HDC screen=GetDC(NULL),dc=CreateCompatibleDC(screen);
 BITMAPINFO info={0};info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);info.bmiHeader.biWidth=width;info.bmiHeader.biHeight=height;
 info.bmiHeader.biPlanes=1;info.bmiHeader.biBitCount=32;void *pixels;HBITMAP bitmap=CreateDIBSection(screen,&info,DIB_RGB_COLORS,&pixels,NULL,0);
 HGDIOBJ old=SelectObject(dc,bitmap);PrintWindow(w,dc,2);GdiFlush();
 BITMAPFILEHEADER header={0};header.bfType=0x4d42;header.bfOffBits=sizeof(header)+sizeof(BITMAPINFOHEADER);header.bfSize=header.bfOffBits+4*width*height;
 FILE *f=fopen(name,"wb");fwrite(&header,sizeof(header),1,f);fwrite(&info.bmiHeader,sizeof(BITMAPINFOHEADER),1,f);fwrite(pixels,4,width*height,f);fclose(f);
 SelectObject(dc,old);DeleteObject(bitmap);DeleteDC(dc);ReleaseDC(NULL,screen);
}
static const int pages[]={MONTH,UPCOMING,SEARCH,NOTES,MEMOS,CONVERT,GENERAL,EVENTS,ONBOARD,THEMES};
static const char *names[]={"month","upcoming","search","notes","memos","convert","general","events","onboard","themes"};
enum { N=10 };
static void CALLBACK capture(HWND w,UINT m,UINT_PTR id,DWORD ticks){
 static int step=-1;
 if(step<0)KillTimer(owner,10);   /* no first-run setup opening by itself between captures */
 printf("capture step %d\n",step+1);fflush(stdout);
 if(step>=0&&step<2*N){char name[64];snprintf(name,sizeof(name),"win-%s-%s.bmp",names[step%N],step>=N?"dark":"light");take(board,name);}
 step++;
 if(step==2*N){planner.appearance=1;hide_board();return;}
 if(step==2*N+1){popup();return;}
 if(step==2*N+2){take(pop,"win-hover-light.bmp");hidepop();notify_user("یادآور","تمدید بیمهٔ خودرو","۷ آذر ۱۴۰۵ · ساعت ۰۹:۰۰ · هر سال",0);return;}
 if(step==2*N+3){take(notice,"win-notice-light.bmp");planner.appearance=2;notify_user("۱۰ دقیقه تا قرار بعدی","جلسهٔ هفتگی تیم طراحی","ساعت ۱۴:۳۰",0);return;}
 if(step==2*N+4){take(notice,"win-notice-dark.bmp");exit(0);}
 planner.appearance=step>=N?2:1;
 if(pages[step%N]==SEARCH)snprintf(planner.query,sizeof(planner.query),"یلدا");
 open_board(pages[step%N]);
}
int WINAPI wWinMain(HINSTANCE h,HINSTANCE prev,LPWSTR cmd,int show){SetTimer(NULL,0,900,capture);return roozpod_main(h,prev,cmd,show);}
