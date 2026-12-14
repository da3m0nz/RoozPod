/* The «ابزار» tab's own logic, apart from the interface so it can be tested on its own:
   checking Iranian numbers (national ID, bank card, Sheba, mobile), tidying Persian text,
   and instalments. Nothing here touches the network. */
#ifndef ROOZPOD_TOOLS_H
#define ROOZPOD_TOOLS_H
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "banks.h"

/* ---------- UTF-8 <-> code points ---------- */
static int utf8_decode(const char *s,uint32_t *out,int max){
 int n=0;const unsigned char *p=(const unsigned char*)s;
 while(*p&&n<max){uint32_t c=*p++;
  if(c>=0xf0&&p[0]&&p[1]&&p[2]){c=((c&7)<<18)|((p[0]&63)<<12)|((p[1]&63)<<6)|(p[2]&63);p+=3;}
  else if(c>=0xe0&&p[0]&&p[1]){c=((c&15)<<12)|((p[0]&63)<<6)|(p[1]&63);p+=2;}
  else if(c>=0xc0&&p[0]){c=((c&31)<<6)|(p[0]&63);p+=1;}
  out[n++]=c;}
 return n;
}
static size_t utf8_encode(const uint32_t *c,int n,char *out,size_t cap){
 size_t w=0;
 for(int i=0;i<n;i++){char b[4];int k;uint32_t u=c[i];
  if(u<0x80){b[0]=(char)u;k=1;}else if(u<0x800){b[0]=(char)(0xc0|u>>6);b[1]=(char)(0x80|(u&63));k=2;}
  else if(u<0x10000){b[0]=(char)(0xe0|u>>12);b[1]=(char)(0x80|((u>>6)&63));b[2]=(char)(0x80|(u&63));k=3;}
  else{b[0]=(char)(0xf0|u>>18);b[1]=(char)(0x80|((u>>12)&63));b[2]=(char)(0x80|((u>>6)&63));b[3]=(char)(0x80|(u&63));k=4;}
  if(w+(size_t)k+1>cap)break;memcpy(out+w,b,(size_t)k);w+=(size_t)k;}
 out[w]=0;return w;
}

/* ---------- Persian text ---------- */
static bool persian_letter(uint32_t c){return (c>=0x0621&&c<=0x064a)||(c>=0x0671&&c<=0x06d3)||c==0x06cc||c==0x06a9||c==0x06af||c==0x067e||c==0x0686||c==0x0698;}
/* Digits written in Persian (1), or in Latin (0); Arabic-Indic digits count as Persian. */
static size_t convert_digits(const char *in,char *out,size_t cap,int persian){
 static uint32_t c[8192];int n=utf8_decode(in,c,8192);
 for(int i=0;i<n;i++){
  if(persian&&c[i]>='0'&&c[i]<='9')c[i]=0x06f0+(c[i]-'0');
  else if(!persian&&c[i]>=0x06f0&&c[i]<=0x06f9)c[i]='0'+(c[i]-0x06f0);
  else if(c[i]>=0x0660&&c[i]<=0x0669)c[i]=persian?0x06f0+(c[i]-0x0660):'0'+(c[i]-0x0660);}
 return utf8_encode(c,n,out,cap);
}
/* Tidies Persian text: Persian ی and ک for the Arabic letters, Persian digits for the Arabic ones,
   one space between words, no space before a mark and one after it, and the half space in
   «می‌»، «نمی‌»، «‌ها» and «‌های». Returns how many things it changed. */
static int clean_persian(const char *in,char *out,size_t cap){
 static uint32_t c[8192],o[8192];int n=utf8_decode(in,c,8192),m=0,changes=0;
 for(int i=0;i<n;i++){uint32_t u=c[i];
  if(u==0x064a||u==0x0649){u=0x06cc;changes++;}else if(u==0x0643){u=0x06a9;changes++;}
  else if(u>=0x0660&&u<=0x0669){u=0x06f0+(u-0x0660);changes++;}
  c[i]=u;}
 for(int i=0;i<n;i++){uint32_t u=c[i];
  if(u==' '||u=='\t'){   /* runs of spaces */
   int j=i;while(j+1<n&&(c[j+1]==' '||c[j+1]=='\t'))j++;
   bool mark=j+1<n&&(c[j+1]==0x060c||c[j+1]==0x061b||c[j+1]==0x061f||c[j+1]=='.'||c[j+1]=='!'||c[j+1]==':'||c[j+1]==')'||c[j+1]==0xbb);
   bool edge=m==0||o[m-1]=='\n'||j+1>=n||c[j+1]=='\n';
   if(mark||edge){changes++;i=j;continue;}
   /* «می رود» → «می‌رود», «کتاب ها» → «کتاب‌ها» */
   int s=m;while(s>0&&persian_letter(o[s-1]))s--;
   bool mi=(m-s==2&&o[s]==0x0645&&o[s+1]==0x06cc)||(m-s==3&&o[s]==0x0646&&o[s+1]==0x0645&&o[s+2]==0x06cc);
   bool ha=false;if(m-s>=2&&j+2<n&&c[j+1]==0x0647&&c[j+2]==0x0627){int e=j+3;if(e<n&&c[e]==0x06cc)e++;ha=e>=n||!persian_letter(c[e]);}
   if((mi&&j+1<n&&persian_letter(c[j+1]))||ha){o[m++]=0x200c;changes++;i=j;continue;}
   if(j>i)changes++;
   o[m++]=' ';i=j;continue;}
  o[m++]=u;
  /* one space after a Persian comma or semicolon followed by a letter */
  if((u==0x060c||u==0x061b)&&i+1<n&&c[i+1]!=' '&&c[i+1]!='\n'&&persian_letter(c[i+1])){o[m++]=' ';changes++;}
 }
 utf8_encode(o,m,out,cap);return changes;
}

/* ---------- Iranian numbers ---------- */
/* The digits (and Latin letters) of what was typed: Persian digits become Latin, spaces and dashes go. */
static void plain_digits(const char *in,char *out,size_t cap){
 char tmp[512];convert_digits(in,tmp,sizeof(tmp),0);size_t w=0;
 for(const char *q=tmp;*q&&w+1<cap;q++){char ch=*q;if(ch>='a'&&ch<='z')ch=(char)(ch-32);if((ch>='0'&&ch<='9')||(ch>='A'&&ch<='Z'))out[w++]=ch;}
 out[w]=0;
}
static bool national_id_valid(const char *d){
 if(strlen(d)!=10)return false;bool same=true;for(int i=1;i<10;i++)if(d[i]!=d[0])same=false;if(same)return false;
 int sum=0;for(int i=0;i<9;i++)sum+=(d[i]-'0')*(10-i);int r=sum%11,check=d[9]-'0';
 return r<2?check==r:check==11-r;
}
static bool card_valid(const char *d){   /* the Luhn check */
 if(strlen(d)!=16)return false;int sum=0;
 for(int i=0;i<16;i++){int x=d[i]-'0';if(i%2==0){x*=2;if(x>9)x-=9;}sum+=x;}
 return sum%10==0;
}
static const char *card_bank(const char *d){for(size_t i=0;i<sizeof(card_banks)/sizeof(card_banks[0]);i++)if(!strncmp(d,card_banks[i].prefix,6))return card_banks[i].name;return NULL;}
/* "IR" and 24 digits, checked as ISO 13616 does: the first four moved to the end, letters as numbers, mod 97 is 1. */
static bool sheba_valid(const char *d){
 if(strlen(d)!=26||d[0]!='I'||d[1]!='R')return false;
 for(int i=2;i<26;i++)if(d[i]<'0'||d[i]>'9')return false;
 char r[40];snprintf(r,sizeof(r),"%s1827%c%c",d+4,d[2],d[3]);   /* I=18, R=27 */
 int mod=0;for(const char *q=r;*q;q++)mod=(mod*10+(*q-'0'))%97;
 return mod==1;
}
static const char *sheba_bank(const char *d){for(size_t i=0;i<sizeof(sheba_banks)/sizeof(sheba_banks[0]);i++)if(!strncmp(d+4,sheba_banks[i].code,3))return sheba_banks[i].name;return NULL;}
static const char *mobile_operator(const char *d){   /* 09xx… */
 if(strlen(d)!=11||d[0]!='0'||d[1]!='9')return NULL;int p=(d[2]-'0')*10+(d[3]-'0');
 if((p>=10&&p<=19)||(p>=90&&p<=94))return "همراه اول";
 if((p>=0&&p<=5)||p==30||(p>=33&&p<=39)||p==41)return "ایرانسل";
 if(p>=20&&p<=22)return "رایتل";
 if(p==32)return "تالیا";
 if(p==98)return "شاتل موبایل";
 if(p==99)return "اپراتور مجازی";
 return NULL;
}
/* What was typed, recognised and checked: "کارت بانکی ـ درست ـ بانک ملت", or why not. */
typedef struct {const char *kind,*detail;bool known,ok;} Checked;
static Checked check_number(const char *typed){
 char d[64];plain_digits(typed,d,sizeof(d));size_t n=strlen(d);Checked c={0};
 if(!n)return c;c.known=true;
 if(n==26&&d[0]=='I'){c.kind="شبا";c.ok=sheba_valid(d);c.detail=c.ok?sheba_bank(d):NULL;}
 else if(n==24){char ir[32];snprintf(ir,sizeof(ir),"IR%s",d);c.kind="شبا";c.ok=sheba_valid(ir);c.detail=c.ok?sheba_bank(ir):NULL;}
 else if(n==16){c.kind="کارت بانکی";c.ok=card_valid(d);c.detail=card_bank(d);}
 else if(n==11&&d[0]=='0'&&d[1]=='9'){c.kind="موبایل";c.detail=mobile_operator(d);c.ok=c.detail!=NULL;}
 else if(n==10){c.kind="کد ملی";c.ok=national_id_valid(d);}
 else c.known=false;
 return c;
}

/* ---------- instalments ---------- */
/* The same payment each month (annuity), for an amount at a yearly rate (percent) over months. */
static double monthly_payment(double amount,double rate,int months){
 if(months<=0)return 0;double r=rate/1200;
 return r<=0?amount/months:amount*r/(1-pow(1+r,-months));
}
#endif
