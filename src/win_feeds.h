#include <winhttp.h>
#include <wincrypt.h>
static const wchar_t feed_key[]=L"Software\\RoozPod";
static int store_links(const char *s){
 if(!s[0]){LSTATUS v=RegDeleteKeyValueW(HKEY_CURRENT_USER,feed_key,L"Subscriptions");return v==ERROR_SUCCESS||v==ERROR_FILE_NOT_FOUND;}
 DATA_BLOB plain={(DWORD)strlen(s)+1,(BYTE*)s},sealed={0};if(!CryptProtectData(&plain,L"RoozPod",NULL,NULL,NULL,CRYPTPROTECT_UI_FORBIDDEN,&sealed))return 0;
 LSTATUS v=RegSetKeyValueW(HKEY_CURRENT_USER,feed_key,L"Subscriptions",REG_BINARY,sealed.pbData,sealed.cbData);LocalFree(sealed.pbData);return v==ERROR_SUCCESS;
}
static void restore_links(void){
 DWORD n=0;if(RegGetValueW(HKEY_CURRENT_USER,feed_key,L"Subscriptions",RRF_RT_REG_BINARY,NULL,NULL,&n)!=ERROR_SUCCESS||!n||n>64000)return;
 BYTE *buf=malloc(n);if(!buf)return;DATA_BLOB plain={0};
 if(RegGetValueW(HKEY_CURRENT_USER,feed_key,L"Subscriptions",RRF_RT_REG_BINARY,NULL,buf,&n)==ERROR_SUCCESS){
  DATA_BLOB sealed={n,buf};
  if(CryptUnprotectData(&sealed,NULL,NULL,NULL,NULL,CRYPTPROTECT_UI_FORBIDDEN,&plain)){FeedList l;
   if(plain.cbData && !plain.pbData[plain.cbData-1] && parse_feeds((char*)plain.pbData,&l))use_feeds(&l);
   SecureZeroMemory(plain.pbData,plain.cbData);LocalFree(plain.pbData);}
 }free(buf);
}
static int download_feed(HINTERNET session,FeedJob *j,int i){
 wchar_t url[URL_BYTES],host[256]={0},path[URL_BYTES]={0},extra[URL_BYTES]={0};wide(j->list.url[i],url,URL_BYTES);
 URL_COMPONENTS u={.dwStructSize=sizeof(u),.lpszHostName=host,.dwHostNameLength=256,.lpszUrlPath=path,.dwUrlPathLength=URL_BYTES,.lpszExtraInfo=extra,.dwExtraInfoLength=URL_BYTES};
 if(!WinHttpCrackUrl(url,0,0,&u)||u.nScheme!=INTERNET_SCHEME_HTTPS)return 0;
 if(FAILED(StringCchCatW(path,URL_BYTES,extra)))return 0;
 HINTERNET conn=WinHttpConnect(session,host,u.nPort,0);if(!conn)return 0;
 HINTERNET req=WinHttpOpenRequest(conn,L"GET",path,NULL,WINHTTP_NO_REFERER,WINHTTP_DEFAULT_ACCEPT_TYPES,WINHTTP_FLAG_SECURE);
 char *bytes=NULL;int ok=0;
 if(req){DWORD policy=WINHTTP_OPTION_REDIRECT_POLICY_DISALLOW_HTTPS_TO_HTTP;
  WinHttpSetOption(req,WINHTTP_OPTION_REDIRECT_POLICY,&policy,sizeof(policy));
  DWORD features=WINHTTP_DISABLE_COOKIES|WINHTTP_DISABLE_AUTHENTICATION;WinHttpSetOption(req,WINHTTP_OPTION_DISABLE_FEATURE,&features,sizeof(features));
  if(WinHttpSendRequest(req,NULL,0,NULL,0,0,0)&&WinHttpReceiveResponse(req,NULL)){
   DWORD status=0,count=sizeof(status);WinHttpQueryHeaders(req,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,NULL,&status,&count,NULL);
   if(status==200){bytes=malloc(FEED_LIMIT+1);DWORD n=0,got=0;if(bytes)while(n<=FEED_LIMIT){
    DWORD room=FEED_LIMIT+1-n;if(!WinHttpReadData(req,bytes+n,min(room,16384),&got))break;
    if(!got){ok=feed_records(bytes,n,j->from,j->until,j->rows[i]);break;}n+=got;
   }}
  }WinHttpCloseHandle(req);
 }free(bytes);WinHttpCloseHandle(conn);return ok;
}
static DWORD WINAPI fetch_job(void *arg){
 FeedJob *j=arg;HINTERNET session=WinHttpOpen(L"RoozPod/1.0",WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,NULL,NULL,0);
 if(session){WinHttpSetTimeouts(session,15000,15000,15000,15000);
  for(int i=0;i<j->list.n;i++)j->ok[i]=download_feed(session,j,i);WinHttpCloseHandle(session);}
 if(!PostMessageW(owner,WM_APP+2,0,(LPARAM)j))free(j);return 0;
}
