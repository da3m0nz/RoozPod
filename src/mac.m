/* RoozPod for macOS: menu bar extra with a hover card and a popover calendar
 * drawn with the shared design in planner.h. */
#import <Cocoa/Cocoa.h>
#import <CoreText/CoreText.h>
#import <QuartzCore/QuartzCore.h>
#include "feed_state.h"
#include "design.h"
struct Canvas {int unused;};
#define RP_VERSION_NS @RP_VERSION
static NSString *string(const char *s){return [NSString stringWithUTF8String:s]?:@"";}
static NSColor *color(int rgb){return [NSColor colorWithSRGBRed:((rgb>>16)&255)/255.0 green:((rgb>>8)&255)/255.0 blue:(rgb&255)/255.0 alpha:opacity_of(rgb)/255.0];}
static NSRect frame(Box b){return NSMakeRect(b.x,b.y,b.w,b.h);}
static NSFont *face(int size,int weight){
 NSString *name=weight==2?@"Doran-Bold":weight?@"Vazirmatn-Bold":@"Vazirmatn-Regular";
 return [NSFont fontWithName:name size:size]?:[NSFont systemFontOfSize:size weight:weight==1?NSFontWeightBold:NSFontWeightRegular];
}
static void fill(Canvas *c,Box b,int radius,int rgb){
 (void)c;if(!NSGraphicsContext.currentContext)return;
 [color(rgb) setFill];[[NSBezierPath bezierPathWithRoundedRect:frame(b) xRadius:radius yRadius:radius] fill];
}
static void stroke(Canvas *c,int x,int y,int x2,int y2,int rgb,int width){
 (void)c;if(!NSGraphicsContext.currentContext)return;
 NSBezierPath *p=[NSBezierPath new];p.lineWidth=width;p.lineCapStyle=NSLineCapStyleRound;[color(rgb) setStroke];
 [p moveToPoint:NSMakePoint(x,y)];[p lineToPoint:NSMakePoint(x2,y2)];[p stroke];
}
static void rim(Canvas *c,Box b,int radius,int rgb){
 (void)c;if(!NSGraphicsContext.currentContext)return;
 NSBezierPath *p=[NSBezierPath bezierPathWithRoundedRect:NSInsetRect(frame(b),.5,.5) xRadius:radius-.5 yRadius:radius-.5];
 p.lineWidth=1;[color(rgb) setStroke];[p stroke];
}
static void glow(Canvas *c,Box b,int radius,int cx,int cy,int reach,int rgb,bool ring){
 (void)c;CGContextRef ctx=NSGraphicsContext.currentContext.CGContext;if(!ctx)return;
 CGContextSaveGState(ctx);
 NSBezierPath *path=[NSBezierPath bezierPathWithRoundedRect:frame(b) xRadius:radius yRadius:radius];
 if(ring){
  NSBezierPath *inner=[NSBezierPath bezierPathWithRoundedRect:NSInsetRect(frame(b),1,1) xRadius:radius-1 yRadius:radius-1];
  [path appendBezierPath:inner];path.windingRule=NSWindingRuleEvenOdd;
 }
 [path addClip];
 NSColor *on=color(rgb),*off=[on colorWithAlphaComponent:0];
 NSGradient *g=[[NSGradient alloc] initWithColorsAndLocations:on,0.0,[on colorWithAlphaComponent:on.alphaComponent*.25],0.5,off,1.0,nil];
 [g drawFromCenter:NSMakePoint(cx,cy) radius:0 toCenter:NSMakePoint(cx,cy) radius:reach options:0];
 CGContextRestoreGState(ctx);
}
static int pixel_density(Canvas *c){
 (void)c;CGContextRef ctx=NSGraphicsContext.currentContext.CGContext;
 if(!ctx)return NSScreen.mainScreen.backingScaleFactor>1.4?2:1;   /* outside drawing: the screen's own density */
 return CGContextConvertSizeToDeviceSpace(ctx,CGSizeMake(1,1)).width>1.4?2:1;
}
static void image_pixels(Canvas *c,Box b,const uint32_t *pixels,int w,int h){
 (void)c;CGContextRef ctx=NSGraphicsContext.currentContext.CGContext;if(!ctx)return;
 CGColorSpaceRef space=CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
 CFDataRef data=CFDataCreate(NULL,(const UInt8*)pixels,(size_t)w*h*4);
 CGDataProviderRef src=CGDataProviderCreateWithCFData(data);CFRelease(data);
 CGImageRef img=CGImageCreate(w,h,8,32,w*4,space,kCGBitmapByteOrder32Little|kCGImageAlphaPremultipliedFirst,src,NULL,false,kCGRenderingIntentDefault);
 if(img){CGContextSaveGState(ctx);CGContextTranslateCTM(ctx,b.x,b.y+b.h);CGContextScaleCTM(ctx,1,-1);
  CGContextDrawImage(ctx,CGRectMake(0,0,b.w,b.h),img);CGContextRestoreGState(ctx);CGImageRelease(img);}
 CGDataProviderRelease(src);CGColorSpaceRelease(space);
}
#include "typography.h"
static void clip_begin(Canvas *c,Box b){(void)c;[NSGraphicsContext saveGraphicsState];NSRectClip(NSMakeRect(b.x,b.y,b.w,b.h));}
static void clip_end(Canvas *c){(void)c;[NSGraphicsContext restoreGraphicsState];}
static int text_width(Canvas *c,const char *s,int size,int weight){
 (void)c;int w=shared_width(s,size,weight);if(w>=0)return w;
 return (int)ceil([string(s) sizeWithAttributes:@{NSFontAttributeName:face(size,weight)}].width)+1;
}
static int type(Canvas *c,Box b,const char *s,int size,int bold,int rgb,int align,bool wrap){
 /* The ⌃ and ⌥ keys are not in Vazirmatn: such text goes to the system's own fonts. */
 if(!strstr(s,"\xe2\x8c\x83")&&!strstr(s,"\xe2\x8c\xa5")){int rendered=shared_type(c,b,s,size,bold,rgb,align,wrap);if(rendered>=0)return rendered;}
 NSMutableParagraphStyle *p=[NSMutableParagraphStyle new];p.baseWritingDirection=(text_direction?text_direction==1:all_latin(s))?NSWritingDirectionLeftToRight:NSWritingDirectionRightToLeft;   /* English reads left to right */
 p.alignment=align==CENTER?NSTextAlignmentCenter:align==LEADING?NSTextAlignmentRight:NSTextAlignmentLeft;
 p.lineBreakMode=wrap?NSLineBreakByWordWrapping:NSLineBreakByTruncatingTail;
 NSDictionary *attrs=@{NSFontAttributeName:face(size,bold),NSForegroundColorAttributeName:color(rgb),NSParagraphStyleAttributeName:p};
 NSString *str=string(s);NSStringDrawingOptions opts=NSStringDrawingUsesLineFragmentOrigin|NSStringDrawingUsesFontLeading;
 CGFloat h=ceil([str boundingRectWithSize:NSMakeSize(b.w,wrap?9999:b.h?b.h:9999) options:wrap?opts:0 attributes:attrs].size.height);
 if(b.h>0&&NSGraphicsContext.currentContext){
  NSRect r=NSMakeRect(b.x,b.y+(wrap?0:MAX(0,(b.h-h)/2)),b.w,wrap?MAX(h,b.h):h);
  [str drawWithRect:r options:opts|(wrap?0:NSStringDrawingTruncatesLastVisibleLine) attributes:attrs];
 }
 return (int)h;
}
#include "mac_feeds.h"
#include "planner.h"
#include "planner_actions.h"

/* ---------- platform services ---------- */
static NSURL *login_file(void){
 NSURL *lib=[[NSFileManager.defaultManager URLsForDirectory:NSLibraryDirectory inDomains:NSUserDomainMask] firstObject];
 return [[lib URLByAppendingPathComponent:@"LaunchAgents"] URLByAppendingPathComponent:@"io.github.da3m0nz.RoozPod.plist"];
}
static int startup(int enable){
 NSURL *url=login_file();NSFileManager *fm=NSFileManager.defaultManager;
 if(!enable)return [fm removeItemAtURL:url error:nil]||![fm fileExistsAtPath:url.path];
 if(![fm createDirectoryAtURL:[url URLByDeletingLastPathComponent] withIntermediateDirectories:YES attributes:nil error:nil])return 0;
 NSDictionary *job=@{@"Label":@"io.github.da3m0nz.RoozPod",@"ProgramArguments":@[NSBundle.mainBundle.executablePath],@"RunAtLoad":@YES};
 return [job writeToURL:url atomically:YES];
}
/* ---------- sync ---------- */
/* Reminders and notes in RoozPod-sync.txt in a cloud folder; the newer file wins. */
static NSString *sync_written=@"";static NSDate *sync_seen;
static NSURL *sync_file(void){return planner.sync_path[0]?[[NSURL fileURLWithPath:string(planner.sync_path)] URLByAppendingPathComponent:@"RoozPod-sync.txt"]:nil;}
static void sync_stamp(const char *what){char raw[160];time_t t=time(NULL);struct tm l=*localtime(&t);snprintf(raw,sizeof(raw),"%s ساعت %02d:%02d",what,l.tm_hour,l.tm_min);persian_text(raw,planner.sync_state,sizeof(planner.sync_state));}
static void sync_write(void){
 NSURL *url=sync_file();if(!planner.sync_on||!url)return;
 static char text[200000];sync_to_text(text,sizeof(text));NSString *s=string(text);if([s isEqualToString:sync_written])return;
 if(![s writeToURL:url atomically:YES encoding:NSUTF8StringEncoding error:nil]){snprintf(planner.sync_state,sizeof(planner.sync_state),"نوشتن در پوشه انجام نشد.");return;}
 sync_written=s;sync_seen=[NSFileManager.defaultManager attributesOfItemAtPath:url.path error:nil].fileModificationDate;sync_stamp("ذخیره شد");
}
static BOOL sync_read(BOOL merge){
 NSURL *url=sync_file();if(!planner.sync_on||!url)return NO;
 NSDate *at=[NSFileManager.defaultManager attributesOfItemAtPath:url.path error:nil].fileModificationDate;if(!at)return NO;
 if(!merge&&sync_seen&&[at isEqualToDate:sync_seen])return NO;sync_seen=at;
 NSString *s=[NSString stringWithContentsOfURL:url encoding:NSUTF8StringEncoding error:nil];if(!s||(!merge&&[s isEqualToString:sync_written]))return NO;
 if(merge)sync_merge(s.UTF8String?:"");else if(!sync_from_text(s.UTF8String?:""))return NO;
 sync_written=s;sync_stamp("به‌روز شد");return YES;
}
static int save_plan(void);static void sync_stickies(void);
/* 0: turned on or off (iCloud Drive found when no folder was chosen); 1: choose the folder. */
static void sync_now(int what){
 if(what==1){NSOpenPanel *panel=[NSOpenPanel openPanel];panel.canChooseDirectories=YES;panel.canChooseFiles=NO;panel.canCreateDirectories=YES;panel.message=@"پوشه‌ای در iCloud Drive، OneDrive یا Dropbox";
  [NSApp activateIgnoringOtherApps:YES];if([panel runModal]!=NSModalResponseOK)return;snprintf(planner.sync_path,sizeof(planner.sync_path),"%s",panel.URL.path.UTF8String?:"");}
 if(!planner.sync_on)return;
 if(!planner.sync_path[0]){NSString *cloud=[NSHomeDirectory() stringByAppendingPathComponent:@"Library/Mobile Documents/com~apple~CloudDocs"];
  NSString *dir=[[NSFileManager.defaultManager fileExistsAtPath:cloud]?cloud:[NSHomeDirectory() stringByAppendingPathComponent:@"Documents"] stringByAppendingPathComponent:@"RoozPod"];
  [NSFileManager.defaultManager createDirectoryAtPath:dir withIntermediateDirectories:YES attributes:nil error:nil];snprintf(planner.sync_path,sizeof(planner.sync_path),"%s",dir.UTF8String?:"");}
 sync_written=@"";if(sync_read(YES))sync_stickies();
 save_plan();
}
static int save_plan(void){
 NSUserDefaults *d=NSUserDefaults.standardUserDefaults;[d setInteger:planner.appearance forKey:@"appearance"];[d setBool:planner.alert forKey:@"meetingAlert"];
 [d setInteger:planner.city forKey:@"prayerCity"];[d setInteger:planner.method forKey:@"prayerMethod"];[d setInteger:planner.asr forKey:@"prayerAsr"];
 [d setBool:planner.prayer_off forKey:@"prayerHidden"];[d setBool:planner.azan forKey:@"prayerNotice"];[d setBool:planner.no_update_check forKey:@"noUpdateCheck"];
 [d setInteger:planner.board_alpha forKey:@"boardOpacity"];[d setInteger:planner.hover_alpha forKey:@"hoverOpacity"];[d setBool:planner.no_hotkey forKey:@"noHotkey"];[d setBool:planner.onboarded forKey:@"onboarded"];[d setBool:planner.still forKey:@"stillBackdrop"];[d setBool:planner.close_outside forKey:@"closeOutside"];[d setInteger:planner.widget forKey:@"desktopWidgets"];[d setInteger:planner.bar_extra forKey:@"menuBarExtra"];[d setBool:planner.no_weather forKey:@"noWeather"];[d setBool:planner.no_weather_alert forKey:@"noWeatherAlert"];[d setBool:planner.sync_on forKey:@"sync"];[d setObject:string(planner.sync_path) forKey:@"syncFolder"];sync_write();for(int k=0;k<3;k++){[d setInteger:planner.widget_x[k] forKey:[NSString stringWithFormat:k?@"desktopWidget%dX":@"desktopCalendarX",k]];[d setInteger:planner.widget_y[k] forKey:[NSString stringWithFormat:k?@"desktopWidget%dY":@"desktopCalendarY",k]];}[d setInteger:planner.clock2 forKey:@"clock2"];[d setInteger:planner.clock3 forKey:@"clock3"];[d setBool:planner.no_clocks forKey:@"hideClocks"];[d setInteger:planner.theme forKey:@"theme"];[d setInteger:planner.prayer_city forKey:@"prayerTimesCity"];
 [d setObject:[NSData dataWithBytes:reminders length:sizeof(reminders)] forKey:@"localReminders"];[d setObject:[NSData dataWithBytes:memos length:sizeof(memos)] forKey:@"notes"];[d setObject:[NSData dataWithBytes:memo_day length:sizeof(memo_day)] forKey:@"noteDays"];[d setObject:[NSData dataWithBytes:reminder_notes length:sizeof(reminder_notes)] forKey:@"reminderNotes"];return [d synchronize];
}
static void restore_plan(void){
 NSUserDefaults *d=NSUserDefaults.standardUserDefaults;planner.appearance=(int)MAX(0,[d integerForKey:@"appearance"])%3;planner.alert=[d boolForKey:@"meetingAlert"];
 planner.city=(int)MAX(0,[d integerForKey:@"prayerCity"])%CITY_COUNT;planner.method=(int)MAX(0,[d integerForKey:@"prayerMethod"])%METHOD_COUNT;planner.asr=(int)[d integerForKey:@"prayerAsr"]&1;
 planner.prayer_off=[d boolForKey:@"prayerHidden"];planner.azan=[d boolForKey:@"prayerNotice"];planner.no_update_check=[d boolForKey:@"noUpdateCheck"];
 planner.board_alpha=(int)[d integerForKey:@"boardOpacity"]&3;planner.hover_alpha=(int)[d integerForKey:@"hoverOpacity"]&3;planner.no_hotkey=[d boolForKey:@"noHotkey"];planner.onboarded=[d boolForKey:@"onboarded"];
 {NSNumber *file=[NSFileManager.defaultManager attributesOfItemAtPath:NSBundle.mainBundle.executablePath error:nil][NSFileSystemFileNumber];   /* the setup again after each install */
  long long now=file.longLongValue;if(now&&[d objectForKey:@"installedCopy"]&&[d integerForKey:@"installedCopy"]!=now)planner.onboarded=0;
  if(now&&!planner.onboarded)[d setInteger:(NSInteger)now forKey:@"installedCopy"];if(now&&![d objectForKey:@"installedCopy"])[d setInteger:(NSInteger)now forKey:@"installedCopy"];}
 planner.still=[d boolForKey:@"stillBackdrop"];planner.close_outside=[d boolForKey:@"closeOutside"];planner.widget=[d objectForKey:@"desktopWidgets"]?(int)[d integerForKey:@"desktopWidgets"]&7:[d boolForKey:@"desktopCalendar"];planner.bar_extra=(int)[d integerForKey:@"menuBarExtra"]%3;planner.no_weather=[d boolForKey:@"noWeather"];planner.no_weather_alert=[d boolForKey:@"noWeatherAlert"];planner.sync_on=[d boolForKey:@"sync"];snprintf(planner.sync_path,sizeof(planner.sync_path),"%s",[d stringForKey:@"syncFolder"].UTF8String?:"");for(int k=0;k<3;k++){planner.widget_x[k]=(int)[d integerForKey:[NSString stringWithFormat:k?@"desktopWidget%dX":@"desktopCalendarX",k]];planner.widget_y[k]=(int)[d integerForKey:[NSString stringWithFormat:k?@"desktopWidget%dY":@"desktopCalendarY",k]];}planner.clock2=(int)MAX(0,[d integerForKey:@"clock2"])%(CITY_COUNT+1);planner.clock3=(int)MAX(0,[d integerForKey:@"clock3"])%(CITY_COUNT+1);planner.no_clocks=[d boolForKey:@"hideClocks"];planner.theme=(int)MAX(0,[d integerForKey:@"theme"])%THEME_COUNT;ui_theme=planner.theme;planner.prayer_city=(int)MAX(0,[d integerForKey:@"prayerTimesCity"])%(CITY_COUNT+1);
 planner.login=[NSFileManager.defaultManager fileExistsAtPath:login_file().path];
 /* Open at login keeps working when the app moves (into /Applications/YoRHa Software, for example). */
 if(planner.login&&![[NSDictionary dictionaryWithContentsOfURL:login_file()][@"ProgramArguments"] isEqual:@[NSBundle.mainBundle.executablePath]])startup(1);
 NSData *data=[d dataForKey:@"localReminders"];if(data.length==sizeof(reminders))memcpy(reminders,data.bytes,sizeof(reminders));
 reminders_loaded();
 {NSData *notes=[d dataForKey:@"reminderNotes"];if(notes.length==sizeof(reminder_notes)){memcpy(reminder_notes,notes.bytes,sizeof(reminder_notes));for(int i=0;i<MAX_REMINDERS;i++)reminder_notes[i][sizeof(reminder_notes[0])-1]=0;}}   /* each reminder's note */
 {NSData *days=[d dataForKey:@"noteDays"];if(days.length==sizeof(memo_day))memcpy(memo_day,days.bytes,sizeof(memo_day));}   /* the day each note shows on */
 NSData *notes=[d dataForKey:@"notes"];if(notes.length==sizeof(memos)){memcpy(memos,notes.bytes,sizeof(memos));for(int i=0;i<MAX_MEMOS;i++){memos[i].text[MEMO_TEXT-1]=0;memos[i].color&=3;}}
}
static int clipboard_text(const char *s){NSPasteboard *pb=NSPasteboard.generalPasteboard;[pb clearContents];return [pb setString:string(s) forType:NSPasteboardTypeString];}
static bool paste_text(char *out,size_t n){NSString *t=[NSPasteboard.generalPasteboard stringForType:NSPasteboardTypeString];const char *u=t.UTF8String;out[0]=0;if(!u)return false;snprintf(out,n,"%s",u);return true;}   /* the copied text, for the tools */
static void notify_user(const char *kind,const char *title,const char *detail,int sound);
static void set_mask(unsigned value);
static int save_feeds(const char *urls){
 FeedList list;NSString *links=string(urls);
 if(!parse_feeds(urls,&list)||!store_links(links))return 0;
 use_feeds(&list);return 1;
}
static void open_url(const char *url){[NSWorkspace.sharedWorkspace openURL:[NSURL URLWithString:string(url)]];}
static void quit_app(void){[NSApp terminate:nil];}
/* A temporary file opened with its app: an .ics goes to Calendar (and iCloud). */
static void open_file(const char *name,const char *utf8){
 NSURL *url=[NSURL fileURLWithPath:[NSTemporaryDirectory() stringByAppendingPathComponent:string(name)]];
 if([string(utf8) writeToURL:url atomically:YES encoding:NSUTF8StringEncoding error:nil])[NSWorkspace.sharedWorkspace openURL:url];
}
/* Control-Option-R opens or closes the calendar from anywhere. Carbon's hot
   keys need no accessibility permission; the few declarations are written out
   here because Carbon's headers clash with names used by the shared code. */
typedef struct OpaqueEventHotKeyRef *EventHotKeyRef;
typedef struct OpaqueEventTargetRef *EventTargetRef;
typedef struct OpaqueEventHandlerCallRef *EventHandlerCallRef;
typedef struct OpaqueEventRef *EventRef;
typedef struct OpaqueEventHandlerRef *EventHandlerRef;
typedef struct {UInt32 signature,id;} EventHotKeyID;
typedef struct {UInt32 eventClass,eventKind;} EventTypeSpec;
typedef OSStatus (*EventHandlerUPP)(EventHandlerCallRef,EventRef,void*);
extern OSStatus RegisterEventHotKey(UInt32,UInt32,EventHotKeyID,EventTargetRef,UInt32,EventHotKeyRef*);
extern OSStatus UnregisterEventHotKey(EventHotKeyRef);
extern EventTargetRef GetApplicationEventTarget(void);
extern OSStatus InstallEventHandler(EventTargetRef,EventHandlerUPP,unsigned long,const EventTypeSpec*,void*,EventHandlerRef*);
extern OSStatus GetEventParameter(EventRef,UInt32,UInt32,UInt32*,unsigned long,unsigned long*,void*);
static OSStatus hotkey_pressed(EventHandlerCallRef h,EventRef e,void *u){
 (void)h;(void)u;EventHotKeyID key={0,1};GetEventParameter(e,'----','hkid',NULL,sizeof(key),NULL,&key);
 NSString *what=key.id==2?@"toggleFull":@"toggleBoard";   /* with Shift: the full window */
 dispatch_async(dispatch_get_main_queue(),^{[(id)NSApp.delegate performSelector:NSSelectorFromString(what)];});return noErr;
}
static void apply_hotkey(void){
 static EventHotKeyRef ref,full;static bool installed;
 if(!installed){EventTypeSpec t={'keyb',5 /* kEventHotKeyPressed */};InstallEventHandler(GetApplicationEventTarget(),hotkey_pressed,1,&t,NULL,NULL);installed=true;}
 if(ref){UnregisterEventHotKey(ref);ref=NULL;}
 if(full){UnregisterEventHotKey(full);full=NULL;}
 if(!planner.no_hotkey){RegisterEventHotKey(15 /* R */,0x1000|0x0800 /* control, option */,(EventHotKeyID){'RzPd',1},GetApplicationEventTarget(),0,&ref);
  RegisterEventHotKey(15,0x1000|0x0800|0x0200 /* and shift */,(EventHotKeyID){'RzPd',2},GetApplicationEventTarget(),0,&full);}
}
/* Open and save panels for the reminder backup. */
static int export_text(const char *utf8){
 NSSavePanel *panel=[NSSavePanel savePanel];panel.nameFieldStringValue=@"RoozPod-reminders.txt";
 [NSApp activateIgnoringOtherApps:YES];
 if([panel runModal]!=NSModalResponseOK)return 0;
 return [[NSData dataWithBytes:utf8 length:strlen(utf8)] writeToURL:panel.URL atomically:YES]?1:-1;
}
static int import_text(char *out,size_t cap){
 NSOpenPanel *panel=[NSOpenPanel openPanel];panel.canChooseDirectories=NO;panel.allowsMultipleSelection=NO;
 [NSApp activateIgnoringOtherApps:YES];
 if([panel runModal]!=NSModalResponseOK)return 0;
 NSData *data=[NSData dataWithContentsOfURL:panel.URL];if(!data)return -1;
 size_t n=MIN(data.length,cap-1);memcpy(out,data.bytes,n);out[n]=0;
 if(n>=3&&(unsigned char)out[0]==0xEF&&(unsigned char)out[1]==0xBB&&(unsigned char)out[2]==0xBF)memmove(out,out+3,n-2);
 return 1;
}
/* Entertainment calendar: downloaded from the repository's data branch and
   kept in Application Support so it is there without a connection. */
static NSURL *fun_file(void){
 NSURL *dir=[[NSFileManager.defaultManager URLsForDirectory:NSApplicationSupportDirectory inDomains:NSUserDomainMask].firstObject URLByAppendingPathComponent:@"RoozPod"];
 [NSFileManager.defaultManager createDirectoryAtURL:dir withIntermediateDirectories:YES attributes:nil error:nil];
 return [dir URLByAppendingPathComponent:@"entertainment.tsv"];
}
static void load_fun_cache(void){
 NSData *data=[NSData dataWithContentsOfURL:fun_file()];if(!data)return;
 if(entertainment_load(data.bytes,data.length)>=0){
  NSDate *when=[NSFileManager.defaultManager attributesOfItemAtPath:fun_file().path error:nil].fileModificationDate;
  if(when)planner.fun_time=(long long)when.timeIntervalSince1970;}
}
static void fetch_fun(void){
 if(planner.fun_busy)return;planner.fun_busy=1;
 NSMutableURLRequest *req=[NSMutableURLRequest requestWithURL:[NSURL URLWithString:string(fun_url)]];
 [req setValue:@"RoozPod/" RP_VERSION_NS forHTTPHeaderField:@"User-Agent"];
 NSURLSessionConfiguration *config=NSURLSessionConfiguration.ephemeralSessionConfiguration;config.timeoutIntervalForRequest=30;
 [[[NSURLSession sessionWithConfiguration:config] dataTaskWithRequest:req completionHandler:^(NSData *data,NSURLResponse *r,NSError *error){
  BOOL ok=!error&&data&&[(NSHTTPURLResponse*)r statusCode]==200&&data.length<=4*1024*1024;
  dispatch_async(dispatch_get_main_queue(),^{
   if(fun_received(ok?data.bytes:NULL,ok?data.length:0))[data writeToURL:fun_file() atomically:YES];
   [(id)NSApp.delegate performSelector:NSSelectorFromString(@"funArrived")];});
 }] resume];
}
/* ---------- sticky notes ---------- */
/* A pinned note is a small panel on the desktop: drag it anywhere, "×" takes it
   off, a double click opens it for editing. */
static void sync_stickies(void);
static BOOL is_dark(NSAppearance *a);
@interface StickyView : NSView
@property int index;
@end
@implementation StickyView
-(BOOL)isFlipped{return YES;}
-(BOOL)acceptsFirstMouse:(NSEvent*)e{return YES;}
-(void)drawRect:(NSRect)r{Canvas c={0};sticky_page(&c,&memos[self.index],palette(is_dark(self.effectiveAppearance)),true);}
-(void)mouseDown:(NSEvent*)e{
 NSPoint p=[self convertPoint:e.locationInWindow fromView:nil];
 if(inside(sticky_close(),(int)p.x,(int)p.y))return;
 /* Links open, boxes tick; anywhere else drags the note. */
 Canvas c={0};sticky_page(&c,&memos[self.index],palette(is_dark(self.effectiveAppearance)),false);
 for(int k=0;k<rich_hit_count;k++)if(inside(rich_hits[k].at,(int)p.x,(int)p.y)){
  if(rich_hits[k].kind==0)open_url(rich_hits[k].url);else{toggle_box(memos[self.index].text,rich_hits[k].line);save_plan();sync_stickies();}
  return;}
 if(e.clickCount==2){int i=self.index;planner.memo_editing=i+1;snprintf(draft_memo,sizeof(draft_memo),"%s",memos[i].text);planner.memo_color=memos[i].color;planner.fields_dirty=true;
  [(id)NSApp.delegate performSelector:NSSelectorFromString(@"openMemos")];return;}
 [self.window performWindowDragWithEvent:e];
}
-(void)mouseUp:(NSEvent*)e{
 NSPoint p=[self convertPoint:e.locationInWindow fromView:nil];
 if(inside(sticky_close(),(int)p.x,(int)p.y)){memos[self.index].pinned=0;save_plan();sync_stickies();
  [(id)NSApp.delegate performSelector:NSSelectorFromString(@"funArrived")];}
}
@end
static NSPanel *stickies[MAX_MEMOS];
static void sync_stickies(void){
 for(int i=0;i<MAX_MEMOS;i++){
  bool want=memos[i].text[0]&&memos[i].pinned;
  if(!want){if(stickies[i]){[stickies[i] orderOut:nil];stickies[i]=nil;}continue;}
  Canvas c={0};int h=sticky_page(&c,&memos[i],palette(NO),false);
  if(!stickies[i]){
   NSPanel *p=[[NSPanel alloc] initWithContentRect:NSMakeRect(0,0,STICKY_WIDTH,h) styleMask:NSWindowStyleMaskBorderless|NSWindowStyleMaskNonactivatingPanel backing:NSBackingStoreBuffered defer:NO];
   p.releasedWhenClosed=NO;p.hasShadow=YES;p.opaque=NO;p.backgroundColor=NSColor.clearColor;p.level=NSNormalWindowLevel;p.hidesOnDeactivate=NO;
   p.collectionBehavior=NSWindowCollectionBehaviorCanJoinAllSpaces;
   StickyView *v=[[StickyView alloc] initWithFrame:NSMakeRect(0,0,STICKY_WIDTH,h)];v.index=i;v.wantsLayer=YES;v.layer.cornerRadius=16;v.layer.masksToBounds=YES;
   p.contentView=v;stickies[i]=p;
   [NSNotificationCenter.defaultCenter addObserverForName:NSWindowDidMoveNotification object:p queue:nil usingBlock:^(NSNotification *n){
    NSPoint o=p.frame.origin;if(memos[i].x!=(int)o.x||memos[i].y!=(int)o.y){memos[i].x=(int)o.x;memos[i].y=(int)o.y;save_plan();}}];
   if(!memos[i].x&&!memos[i].y){   /* first time: the top right of the screen, a little lower for each note */
    NSRect s=NSScreen.mainScreen.visibleFrame;int k=0;for(int j=0;j<i;j++)if(memos[j].pinned&&memos[j].text[0])k++;
    memos[i].x=(int)(NSMaxX(s)-STICKY_WIDTH-24-k*18);memos[i].y=(int)(NSMaxY(s)-h-24-k*28);}
  }
  [stickies[i] setFrame:NSMakeRect(memos[i].x,memos[i].y,STICKY_WIDTH,h) display:YES];
  stickies[i].contentView.frame=NSMakeRect(0,0,STICKY_WIDTH,h);stickies[i].contentView.needsDisplay=YES;
  [stickies[i] orderFront:nil];
 }
}
/* Bold, underline, strike, list or checklist on the note field's selection. */
static NSTextView *memo_view(void);
enum { MAC_FIELDS=11 };   /* the text fields a page can have */
/* ---------- the note editor ---------- */
/* Notes are kept with marks (**bold**, [words](https://…)); the editor shows them as formatting. */
static int memo_size=BODY;
static NSUInteger utf16_at(const char *utf8,int bytes){return [[NSString alloc] initWithBytes:utf8 length:(NSUInteger)bytes encoding:NSUTF8StringEncoding].length;}
/* The whole note's direction from its first letter, as in Telegram: Latin reads from the left. */
static NSParagraphStyle *note_paragraph(const char *text){
 NSMutableParagraphStyle *ps=[NSMutableParagraphStyle new];BOOL ltr=starts_latin(text);
 ps.alignment=ltr?NSTextAlignmentLeft:NSTextAlignmentRight;ps.baseWritingDirection=ltr?NSWritingDirectionLeftToRight:NSWritingDirectionRightToLeft;return ps;
}
static NSAttributedString *note_attributed(const char *markup,int ink){
 static char plain[MEMO_TEXT];static NoteRun runs[MAX_NOTE_RUNS];int n=note_runs(markup,plain,sizeof(plain),runs,MAX_NOTE_RUNS);boxes_shown(plain);
 NSMutableAttributedString *a=[[NSMutableAttributedString alloc] initWithString:string(plain) attributes:@{NSFontAttributeName:face(memo_size,NO),NSForegroundColorAttributeName:color(ink),NSParagraphStyleAttributeName:note_paragraph(plain)}];
 for(int k=0;k<n;k++){NSUInteger from=utf16_at(plain,runs[k].a),to=utf16_at(plain,runs[k].b);if(to<=from||to>a.length)continue;NSRange r=NSMakeRange(from,to-from);
  if(runs[k].style&RICH_BOLD)[a addAttribute:NSFontAttributeName value:face(memo_size,YES) range:r];
  if(runs[k].style&RICH_UNDER)[a addAttribute:NSUnderlineStyleAttributeName value:@(NSUnderlineStyleSingle) range:r];
  if(runs[k].style&RICH_STRIKE)[a addAttribute:NSStrikethroughStyleAttributeName value:@(NSUnderlineStyleSingle) range:r];
  if(runs[k].style&RICH_ITALIC)[a addAttribute:NSObliquenessAttributeName value:@(0.2) range:r];   /* Vazirmatn has no italic: slanted */
  if(runs[k].style&RICH_LINK){NSURL *u=[NSURL URLWithString:string(strncmp(runs[k].url,"www.",4)?runs[k].url:[NSString stringWithFormat:@"https://%s",runs[k].url].UTF8String)];if(u){[a addAttribute:NSLinkAttributeName value:u range:r];[a addAttribute:NSForegroundColorAttributeName value:NSColor.linkColor range:r];}}}
 for(NSUInteger i=0;i+1<a.length;i++)if((i==0||[a.string characterAtIndex:i-1]=='\n')&&[a.string characterAtIndex:i]=='-'&&[a.string characterAtIndex:i+1]==' ')[a replaceCharactersInRange:NSMakeRange(i,1) withString:@"\u2022"];   /* a list shows bullets */
 return a;
}
static BOOL bold_font(NSFont *f){return f&&([f.fontName isEqualToString:face(memo_size,YES).fontName]||([NSFontManager.sharedFontManager traitsOfFont:f]&NSBoldFontMask));}
/* The editor read back as a note with marks. */
static void note_store(NSTextView *t,char *out,size_t cap){
 NSMutableAttributedString *a=t.attributedString.mutableCopy;
 for(NSUInteger i=0;i+1<a.length;i++)if((i==0||[a.string characterAtIndex:i-1]=='\n')&&[a.string characterAtIndex:i]==0x2022&&[a.string characterAtIndex:i+1]==' ')[a replaceCharactersInRange:NSMakeRange(i,1) withString:@"-"];   /* bullets are kept as "- " */
 NSString *s=a.string;static char plain[MEMO_TEXT*2];snprintf(plain,sizeof(plain),"%s",s.UTF8String?:"");
 static NoteRun runs[MAX_NOTE_RUNS];__block int n=0;
 [a enumerateAttributesInRange:NSMakeRange(0,s.length) options:0 usingBlock:^(NSDictionary *at,NSRange r,BOOL *stop){
  int style=(bold_font(at[NSFontAttributeName])?RICH_BOLD:0)|([at[NSUnderlineStyleAttributeName] integerValue]?RICH_UNDER:0)|([at[NSStrikethroughStyleAttributeName] integerValue]?RICH_STRIKE:0)|([at[NSObliquenessAttributeName] doubleValue]>0.05?RICH_ITALIC:0);
  id link=at[NSLinkAttributeName];NSString *url=[link isKindOfClass:NSURL.class]?((NSURL*)link).absoluteString:[link isKindOfClass:NSString.class]?link:nil;
  if(url)style|=RICH_LINK;
  if(!style||n>=MAX_NOTE_RUNS)return;
  int from=(int)strlen([s substringToIndex:r.location].UTF8String?:""),to=(int)strlen([s substringToIndex:NSMaxRange(r)].UTF8String?:"");
  NoteRun *last=n?&runs[n-1]:NULL;
  if(last&&last->b==from&&last->style==style&&(!url||!strcmp(last->url,url.UTF8String?:""))){last->b=to;return;}
  runs[n].a=from;runs[n].b=to;runs[n].style=style;snprintf(runs[n].url,sizeof(runs[0].url),"%s",url?url.UTF8String?:"":"");n++;}];
 boxes_stored(plain);note_markup(plain,runs,n,out,cap);
}
/* Sets the note's direction when its first letter changes script. */
static void note_direction(NSTextView *t){
 const char *text=t.string.UTF8String?:"";NSParagraphStyle *ps=note_paragraph(text);
 if(t.string.length)[t.textStorage addAttribute:NSParagraphStyleAttributeName value:ps range:NSMakeRange(0,t.string.length)];
 NSMutableDictionary *typing=t.typingAttributes.mutableCopy;typing[NSParagraphStyleAttributeName]=ps;t.typingAttributes=typing;
}
/* Which format buttons are lit: the styles of what is typed next (or of the selection), and the line's list or checklist. */
static void memo_state(NSTextView *t){
 NSRange r=t.selectedRange;NSDictionary *at=r.length&&r.location<t.textStorage.length?[t.textStorage attributesAtIndex:r.location effectiveRange:NULL]:t.typingAttributes;
 int bits=(bold_font(at[NSFontAttributeName])?RICH_BOLD:0)|([at[NSUnderlineStyleAttributeName] integerValue]?RICH_UNDER:0)|([at[NSStrikethroughStyleAttributeName] integerValue]?RICH_STRIKE:0)|([at[NSObliquenessAttributeName] doubleValue]>0.05?RICH_ITALIC:0);
 NSString *s=t.string;if(r.location<=s.length){NSString *line=[s substringWithRange:[s paragraphRangeForRange:NSMakeRange(r.location,0)]];
  if([line hasPrefix:@"\u2022 "])bits|=32;else if([line hasPrefix:@"\u2610 "]||[line hasPrefix:@"\u2611 "])bits|=64;}
 if(bits!=planner.memo_format){planner.memo_format=bits;[(id)NSApp.delegate performSelector:NSSelectorFromString(@"layoutBoard")];}   /* the buttons are laid out lit or not */
}
static NSRange link_words;   /* the words a link is being added to */
/* Bold, underline, strike (on the selection, or on what is typed next), a list or checklist on the
   selected lines, and links: 5 remembers the selected words, 6 links them to the address typed. */
static void format_memo(int kind){
 NSTextView *t=memo_view();if(!t)return;
 NSRange r=t.selectedRange;NSTextStorage *ts=t.textStorage;NSString *s=t.string;
 if(kind==7){   /* italic: slanted, on the selection or on what is typed next */
  NSDictionary *at=r.length?[ts attributesAtIndex:r.location effectiveRange:NULL]:t.typingAttributes;BOOL on=[at[NSObliquenessAttributeName] doubleValue]>0.05;
  if(r.length){[ts beginEditing];if(on)[ts removeAttribute:NSObliquenessAttributeName range:r];else [ts addAttribute:NSObliquenessAttributeName value:@(0.2) range:r];[ts endEditing];}
  else{NSMutableDictionary *typing=t.typingAttributes.mutableCopy;if(on)[typing removeObjectForKey:NSObliquenessAttributeName];else typing[NSObliquenessAttributeName]=@(0.2);t.typingAttributes=typing;}
 }
 else if(kind<3){
  NSString *key=kind==0?NSFontAttributeName:kind==1?NSUnderlineStyleAttributeName:NSStrikethroughStyleAttributeName;
  NSDictionary *at=r.length?[ts attributesAtIndex:r.location effectiveRange:NULL]:t.typingAttributes;
  BOOL on=kind==0?bold_font(at[NSFontAttributeName]):[at[key] integerValue]!=0;
  id value=kind==0?face(memo_size,!on):@(on?NSUnderlineStyleNone:NSUnderlineStyleSingle);
  if(r.length){[ts beginEditing];[ts addAttribute:key value:value range:r];[ts endEditing];}
  else{NSMutableDictionary *typing=t.typingAttributes.mutableCopy;typing[key]=value;t.typingAttributes=typing;}
 }
 else if(kind<5){   /* "- " or "[ ] " at the start of each selected line, or taken away */
  NSString *prefix=kind==3?@"\u2022 ":@"\u2610 ";NSRange lines=[s paragraphRangeForRange:r];
  NSMutableArray *starts=[NSMutableArray array];
  for(NSUInteger i=lines.location;i<NSMaxRange(lines)||i==lines.location;){[starts addObject:@(i)];NSRange p=[s paragraphRangeForRange:NSMakeRange(i,0)];if(NSMaxRange(p)<=i)break;i=NSMaxRange(p);if(i>=s.length)break;}
  [ts beginEditing];NSInteger shift=0;
  for(NSNumber *k in starts.reverseObjectEnumerator){NSUInteger at=k.unsignedIntegerValue;NSString *rest=[ts.string substringFromIndex:at];
   NSString *had=[rest hasPrefix:prefix]?prefix:(kind==4&&[rest hasPrefix:@"\u2611 "])?@"\u2611 ":nil;
   if(had){[ts replaceCharactersInRange:NSMakeRange(at,had.length) withString:@""];shift-=(NSInteger)had.length;}
   else{[ts replaceCharactersInRange:NSMakeRange(at,0) withAttributedString:[[NSAttributedString alloc] initWithString:prefix attributes:@{NSFontAttributeName:face(memo_size,NO),NSForegroundColorAttributeName:t.textColor?:NSColor.textColor}]];shift+=(NSInteger)prefix.length;}}
  [ts endEditing];
  NSInteger len=(NSInteger)r.length+shift;t.selectedRange=NSMakeRange(r.location,len>0?(NSUInteger)len:0);
 }
 else if(kind==5)link_words=r;
 else if(kind==6&&link_words.length&&NSMaxRange(link_words)<=ts.length){
  NSString *u=string(draft_link);if(!strncmp(draft_link,"www.",4))u=[@"https://" stringByAppendingString:u];
  NSURL *url=[NSURL URLWithString:u];if(url){[ts beginEditing];[ts addAttribute:NSLinkAttributeName value:url range:link_words];[ts addAttribute:NSForegroundColorAttributeName value:NSColor.linkColor range:link_words];[ts endEditing];}
  NSMutableDictionary *typing=t.typingAttributes.mutableCopy;[typing removeObjectForKey:NSLinkAttributeName];typing[NSForegroundColorAttributeName]=t.textColor?:NSColor.textColor;t.typingAttributes=typing;
  t.selectedRange=NSMakeRange(NSMaxRange(link_words),0);
 }
 note_store(t,draft_memo,sizeof(draft_memo));[t.window makeFirstResponder:t];memo_state(t);
}
/* The note editor: a click on a checklist's box ticks it; Return continues a list or checklist,
   and Return on an empty item ends it. */
@interface MemoTextView:NSTextView
@end
@implementation MemoTextView
-(void)replace:(NSRange)r with:(NSString*)x{if([self shouldChangeTextInRange:r replacementString:x]){[self.textStorage replaceCharactersInRange:r withString:x];[self didChangeText];}}
-(void)mouseDown:(NSEvent*)e{
 NSPoint pt=[self convertPoint:e.locationInWindow fromView:nil];NSPoint o=self.textContainerOrigin;pt.x-=o.x;pt.y-=o.y;
 NSLayoutManager *lm=self.layoutManager;NSString *s=self.string;
 if(s.length&&lm){NSUInteger g=[lm glyphIndexForPoint:pt inTextContainer:self.textContainer fractionOfDistanceThroughGlyph:NULL];NSUInteger i=[lm characterIndexForGlyphAtIndex:g];
  if(i<s.length){unichar c=[s characterAtIndex:i];
   NSRect box=[lm boundingRectForGlyphRange:NSMakeRange(g,1) inTextContainer:self.textContainer];
   if((c==0x2610||c==0x2611)&&(i==0||[s characterAtIndex:i-1]=='\n')&&NSPointInRect(pt,NSInsetRect(box,-4,-4))){
    [self replace:NSMakeRange(i,1) with:c==0x2610?@"☑":@"☐"];return;}}}
 [super mouseDown:e];
}
-(void)insertNewline:(id)sender{
 NSString *s=self.string;NSRange sel=self.selectedRange;NSRange p=[s paragraphRangeForRange:NSMakeRange(sel.location,0)];
 NSString *line=[s substringWithRange:p];if([line hasSuffix:@"\n"])line=[line substringToIndex:line.length-1];
 NSString *prefix=[line hasPrefix:@"\u2022 "]?@"\u2022 ":([line hasPrefix:@"☐ "]||[line hasPrefix:@"☑ "])?@"☐ ":nil;
 if(!prefix||sel.location<p.location+2){[super insertNewline:sender];return;}
 if(line.length<=2){[self replace:NSMakeRange(p.location,line.length) with:@""];return;}   /* an empty item: the list ends */
 [self insertText:[@"\n" stringByAppendingString:prefix] replacementRange:sel];
}
@end
/* «بررسی الآن», and «نصب»: the new installer package, downloaded to Downloads with its progress, then opened. */
static void check_update_now(void){[(id)NSApp.delegate performSelector:NSSelectorFromString(@"checkReleaseNow")];}
static void install_update(void){
 NSURL *url=[NSURL URLWithString:@"https://github.com/da3m0nz/RoozPod/releases/latest/download/RoozPod-macOS.pkg"];
 NSURL *target=[[NSFileManager.defaultManager URLsForDirectory:NSDownloadsDirectory inDomains:NSUserDomainMask].firstObject URLByAppendingPathComponent:@"RoozPod-macOS.pkg"];
 NSURLSessionDownloadTask *task=[NSURLSession.sharedSession downloadTaskWithURL:url completionHandler:^(NSURL *file,NSURLResponse *r,NSError *error){
  BOOL ok=!error&&file&&[(NSHTTPURLResponse*)r statusCode]==200;
  if(ok){[NSFileManager.defaultManager removeItemAtURL:target error:nil];ok=[NSFileManager.defaultManager moveItemAtURL:file toURL:target error:nil];}
  dispatch_async(dispatch_get_main_queue(),^{
   planner.update_state=ok&&[NSWorkspace.sharedWorkspace openURL:target]?6:5;
   [(id)NSApp.delegate performSelector:NSSelectorFromString(@"funArrived")];});
 }];
 [task resume];
 [NSTimer scheduledTimerWithTimeInterval:.3 repeats:YES block:^(NSTimer *t){
  if(planner.update_state!=4){[t invalidate];return;}
  if(task.countOfBytesExpectedToReceive>0)planner.update_progress=(int)(task.countOfBytesReceived*100/task.countOfBytesExpectedToReceive);
  [(id)NSApp.delegate performSelector:NSSelectorFromString(@"funArrived")];}];
}
/* ---------- the desktop widgets ---------- */
/* Small panels on the desktop, on the system's own glass, below windows like widgets: the month, today and
   its weather, the prayer times. Drag one anywhere; double-click it to open the calendar; Settings turns each off. */
@interface WidgetView : NSView
@property int kind;
@end
@implementation WidgetView
-(BOOL)isFlipped{return YES;}
-(BOOL)acceptsFirstMouse:(NSEvent*)e{return YES;}
-(void)drawRect:(NSRect)r{Canvas c={0};widget_page(&c,palette(is_dark(self.effectiveAppearance)),true,false,self.kind);}
-(void)mouseDown:(NSEvent*)e{
 if(e.clickCount==2){[(id)NSApp.delegate performSelector:NSSelectorFromString(self.kind==2?@"menuPrayer:":@"menuCalendar:") withObject:nil];return;}
 [self.window performWindowDragWithEvent:e];
}
@end
static NSPanel *widget_panels[3];
static void sync_widget(void){
 for(int k=0;k<3;k++){
  if(!(planner.widget&(1<<k))){if(widget_panels[k]){[widget_panels[k] orderOut:nil];widget_panels[k]=nil;}continue;}
  Canvas c={0};int w=widget_width(k),h=widget_page(&c,palette(NO),false,false,k);
  if(!widget_panels[k]){
   NSPanel *p=[[NSPanel alloc] initWithContentRect:NSMakeRect(0,0,w,h) styleMask:NSWindowStyleMaskBorderless|NSWindowStyleMaskNonactivatingPanel backing:NSBackingStoreBuffered defer:NO];
   p.releasedWhenClosed=NO;p.hasShadow=YES;p.opaque=NO;p.backgroundColor=NSColor.clearColor;p.hidesOnDeactivate=NO;
   p.level=kCGDesktopIconWindowLevel+1;   /* on the desktop, under the windows */
   p.collectionBehavior=NSWindowCollectionBehaviorCanJoinAllSpaces|NSWindowCollectionBehaviorStationary|NSWindowCollectionBehaviorIgnoresCycle;
   NSVisualEffectView *glass=[[NSVisualEffectView alloc] initWithFrame:NSMakeRect(0,0,w,h)];
   glass.material=NSVisualEffectMaterialPopover;glass.blendingMode=NSVisualEffectBlendingModeBehindWindow;glass.state=NSVisualEffectStateActive;
   glass.wantsLayer=YES;glass.layer.cornerRadius=20;glass.layer.masksToBounds=YES;
   WidgetView *v=[[WidgetView alloc] initWithFrame:glass.bounds];v.kind=k;v.autoresizingMask=NSViewWidthSizable|NSViewHeightSizable;[glass addSubview:v];
   p.contentView=glass;widget_panels[k]=p;
   [NSNotificationCenter.defaultCenter addObserverForName:NSWindowDidMoveNotification object:p queue:nil usingBlock:^(NSNotification *n){
    NSPoint o=p.frame.origin;if(planner.widget_x[k]!=(int)o.x||planner.widget_y[k]!=(int)o.y){planner.widget_x[k]=(int)o.x;planner.widget_y[k]=(int)o.y;save_plan();}}];
   if(!planner.widget_x[k]&&!planner.widget_y[k]){NSRect s=NSScreen.mainScreen.visibleFrame;int x=(int)NSMinX(s)+24;for(int i=0;i<k;i++)x+=widget_width(i)+16;
    planner.widget_x[k]=x;planner.widget_y[k]=(int)(NSMaxY(s)-h-24);}
  }
  [widget_panels[k] setFrame:NSMakeRect(planner.widget_x[k],planner.widget_y[k],w,h) display:YES];
  for(NSView *v in widget_panels[k].contentView.subviews)v.needsDisplay=YES;
  [widget_panels[k] orderFront:nil];}
}
/* ---------- the widgets of the macOS widget gallery (mac/widgets) ---------- */
/* What they show, written into the widget extension's own folder (it has no App Group, being signed
   ad hoc). The folder is there once a widget has run; until then there is nothing to write. */
static void write_widget_data(unsigned mask){
 NSString *dir=[NSHomeDirectory() stringByAppendingPathComponent:@"Library/Containers/io.github.da3m0nz.RoozPod.Widgets/Data"];
 BOOL folder=NO;if(![NSFileManager.defaultManager fileExistsAtPath:dir isDirectory:&folder]||!folder)return;
 static char json[1<<17];size_t n=widget_json(mask,json,sizeof(json));
 static NSData *written;NSData *data=[NSData dataWithBytes:json length:n];if([data isEqualToData:written])return;
 if([data writeToFile:[dir stringByAppendingPathComponent:@"widget.json"] atomically:YES])written=data;
}
/* ---------- weather ---------- */
/* The forecast from Open-Meteo; the answer is read on the main thread. */
static BOOL weather_busy;
static void fetch_air(void){   /* after the forecast: the air quality */
 char path[400];air_request(path,sizeof(path));
 NSURL *url=[NSURL URLWithString:[NSString stringWithFormat:@"https://%s%s",air_source_host(),path]];if(!url)return;
 [[NSURLSession.sharedSession dataTaskWithURL:url completionHandler:^(NSData *data,NSURLResponse *r,NSError *error){
  NSString *body=!error&&[(NSHTTPURLResponse*)r statusCode]==200&&data?[[NSString alloc] initWithData:data encoding:NSUTF8StringEncoding]:nil;
  dispatch_async(dispatch_get_main_queue(),^{if(body&&air_arrived(body.UTF8String?:""))[(id)NSApp.delegate performSelector:NSSelectorFromString(@"funArrived")];else if(!body)air_failed();});
 }] resume];
}
static void fetch_history(void){   /* this day in history, from Persian Wikipedia */
 if(!history_due())return;char path[600];history_request(path,sizeof(path));int day=history_asked;
 NSURL *url=[NSURL URLWithString:[NSString stringWithFormat:@"https://%s%s",history_host,path]];if(!url)return;
 [[NSURLSession.sharedSession dataTaskWithURL:url completionHandler:^(NSData *data,NSURLResponse *r,NSError *error){
  NSString *body=!error&&[(NSHTTPURLResponse*)r statusCode]==200&&data?[[NSString alloc] initWithData:data encoding:NSUTF8StringEncoding]:nil;
  dispatch_async(dispatch_get_main_queue(),^{if(body&&history_arrived(day,body.UTF8String?:""))[(id)NSApp.delegate performSelector:NSSelectorFromString(@"funArrived")];});
 }] resume];
}
static void fetch_weather(void){
 fetch_history();
 if(weather_busy||planner.no_weather||!weather_due())return;
 char path[400];weather_request(path,sizeof(path));
 NSURL *url=[NSURL URLWithString:[NSString stringWithFormat:@"https://%s%s",weather_host,path]];if(!url)return;
 weather_busy=YES;
 [[NSURLSession.sharedSession dataTaskWithURL:url completionHandler:^(NSData *data,NSURLResponse *r,NSError *error){
  NSString *body=!error&&[(NSHTTPURLResponse*)r statusCode]==200&&data?[[NSString alloc] initWithData:data encoding:NSUTF8StringEncoding]:nil;
  dispatch_async(dispatch_get_main_queue(),^{weather_busy=NO;
   if(body&&weather_arrived(body.UTF8String?:"")){if(air_due())fetch_air();sync_widget();[(id)NSApp.delegate performSelector:NSSelectorFromString(@"funArrived")];}});
 }] resume];
}
static void full_window(int on){if(on)[(id)NSApp.delegate performSelector:NSSelectorFromString(@"enterFull")];}   /* the full window */
static Platform desktop={save_plan,startup,clipboard_text,notify_user,set_mask,save_feeds,open_url,quit_app,apply_hotkey,export_text,import_text,fetch_fun,sync_stickies,format_memo,check_update_now,install_update,sync_widget,fetch_weather,open_file,sync_now,paste_text,full_window};
static NSTextView *memo_view(void){return [(id)NSApp.delegate performSelector:NSSelectorFromString(@"memoView")];}

static BOOL is_dark(NSAppearance *a){return [[a bestMatchFromAppearancesWithNames:@[NSAppearanceNameAqua,NSAppearanceNameDarkAqua]] isEqual:NSAppearanceNameDarkAqua];}

/* ---------- views ---------- */
@class RoozPod;
@interface Board : NSView <NSTextFieldDelegate,NSTextViewDelegate>
@property(nonatomic,weak) RoozPod *controller;
@property(nonatomic) int hover,pressed;
@property(nonatomic) CGFloat wheel;
@property BOOL dragging;@property CGFloat dragFrom,dragRest;
@end
@interface HoverCard : NSView
@end
@interface RoozPod : NSObject <NSApplicationDelegate,NSMenuDelegate,NSPopoverDelegate,NSWindowDelegate>{
@public
 NSStatusItem *item;NSPanel *hover;NSPopover *popover;Board *board;NSMenu *menu;
 NSWindow *fullWindow;   /* the full window, holding the same board when open */
 BOOL resizing;          /* the full window is being laid out for its new size */
 NSView *fields[MAC_FIELDS];int fieldPage;
 unsigned mask;int lastDay;BOOL lastDark,menuOpen;char snapshot[RP_TEXT];NSMenuItem *todayItem;
}
-(void)layoutBoard;
-(BOOL)shown;
-(void)closeBoard;
-(void)syncFields;
-(void)perform:(int)action;
-(void)refresh:(BOOL)force;
@end

static RoozPod *app_delegate(void){return (RoozPod*)NSApp.delegate;}
static Canvas measure_canvas;
static const int field_ids[]={QUERY_FIELD,TITLE_FIELD,CLOCK_FIELD,DATE_FIELD,FEEDS_FIELD,CITY_FIELD,MEMO_FIELD,LINK_FIELD,NOTE_FIELD,LOAN_FIELD,CHECK_FIELD};
_Static_assert(sizeof(field_ids)/sizeof(field_ids[0])==MAC_FIELDS,"one slot a field");

@implementation HoverCard
-(BOOL)isFlipped{return YES;}
-(void)drawRect:(NSRect)r{Canvas c={0};RoozPod *d=app_delegate();hover_page(&c,d->snapshot,palette(is_dark(self.effectiveAppearance)),true);}
@end

/* VoiceOver: the board is drawn by hand, so each clickable part is exposed
   as an accessibility element that can be read and pressed. */
@interface PartElement : NSAccessibilityElement
@property(nonatomic) int index;
@property(nonatomic,weak) Board *board;
@end
@implementation PartElement
-(BOOL)accessibilityPerformPress{
 if(self.index<planner.count)[self.board.controller perform:planner.parts[self.index].id];return YES;
}
-(BOOL)isAccessibilityFocused{return planner.focus==self.index;}
@end

@implementation Board
-(BOOL)isAccessibilityElement{return NO;}
-(NSAccessibilityRole)accessibilityRole{return NSAccessibilityGroupRole;}
-(NSArray*)accessibilityChildren{
 NSMutableArray *children=[NSMutableArray new];
 for(int i=0;i<planner.count;i++){
  if(!planner_focusable(i))continue;
  PartElement *e=[PartElement new];e.index=i;e.board=self;e.accessibilityParent=self;
  int role=planner_role(i);
  e.accessibilityRole=role==ROLE_CHECKBOX?NSAccessibilityCheckBoxRole:role==ROLE_RADIO?NSAccessibilityRadioButtonRole:NSAccessibilityButtonRole;
  char label[512];planner_label(i,label,sizeof(label));e.accessibilityLabel=string(label);
  if(role!=ROLE_BUTTON)e.accessibilityValue=@(planner_checked(i));
  if(planner.parts[i].kind==SWITCH&&!planner.parts[i].enabled)e.accessibilityEnabled=NO;
  e.accessibilityFrame=[self.window convertRectToScreen:[self convertRect:frame(planner.parts[i].bounds) toView:nil]];
  [children addObject:e];
 }
 if(planner.page==MONTH){
  static char text[RP_TEXT];planner_details_text(text,sizeof(text));
  NSAccessibilityElement *details=[NSAccessibilityElement accessibilityElementWithRole:NSAccessibilityStaticTextRole frame:[self.window convertRectToScreen:[self convertRect:self.bounds toView:nil]] label:@"جزئیات روز" parent:self];
  details.accessibilityValue=string(text);[children addObject:details];
 }
 for(NSView *v in self.subviews)[children addObject:v];   /* the text fields */
 return children;
}
-(BOOL)isFlipped{return YES;}
-(BOOL)acceptsFirstResponder{return YES;}
-(void)drawRect:(NSRect)r{Canvas c={0};planner.now_ms=(long)(CACurrentMediaTime()*1000);planner_paint(&c,palette(is_dark(self.effectiveAppearance)),self.hover);}
/* Rolls a date-picker column and repaints until its animation ends. */
-(void)roll:(int)i steps:(int)steps clickY:(int)y{
 planner.now_ms=(long)(CACurrentMediaTime()*1000);
 if(y>=0)wheel_click(i,y);else wheel_roll(planner.parts[i].id,steps);
 [self.controller layoutBoard];
 [NSTimer scheduledTimerWithTimeInterval:1/60.0 repeats:YES block:^(NSTimer *t){
  planner.now_ms=(long)(CACurrentMediaTime()*1000);self.needsDisplay=YES;if(!wheel_animating())[t invalidate];}];
}
-(void)updateTrackingAreas{
 for(NSTrackingArea *t in self.trackingAreas.copy)[self removeTrackingArea:t];
 [self addTrackingArea:[[NSTrackingArea alloc] initWithRect:NSZeroRect options:NSTrackingMouseMoved|NSTrackingMouseEnteredAndExited|NSTrackingActiveAlways|NSTrackingInVisibleRect owner:self userInfo:nil]];
 [super updateTrackingAreas];
}
-(int)hitAt:(NSEvent*)e{NSPoint p=[self convertPoint:e.locationInWindow fromView:nil];return planner_hit((int)p.x,(int)p.y);}
-(void)mouseMoved:(NSEvent*)e{NSPoint p=[self convertPoint:e.locationInWindow fromView:nil];planner.mouse_x=(int)p.x;planner.mouse_y=(int)p.y;
 planner.now_ms=(long)(CACurrentMediaTime()*1000);
 if(marquee_hover((int)p.x,(int)p.y)&&planner.marquee)   /* a long title: once to its end while the pointer stays */
  [NSTimer scheduledTimerWithTimeInterval:1/30.0 repeats:YES block:^(NSTimer *t){
   planner.now_ms=(long)(CACurrentMediaTime()*1000);self.needsDisplay=YES;if(!planner.marquee)[t invalidate];}];
 int h=[self hitAt:e];self.hover=h;self.needsDisplay=YES;
 [(h>=0?NSCursor.pointingHandCursor:NSCursor.arrowCursor) set];}
-(void)mouseExited:(NSEvent*)e{self.hover=-1;planner.mouse_x=planner.mouse_y=-1;planner.marquee_part=-1;self.needsDisplay=YES;[NSCursor.arrowCursor set];}
-(void)mouseDown:(NSEvent*)e{
 if(planner.wide){NSPoint pt=[self convertPoint:e.locationInWindow fromView:nil];   /* the full window moves by its top strip and its sidebar */
  if((pt.x>=WIDTH||pt.y<28)&&[self hitAt:e]<0){[self.window performWindowDragWithEvent:e];return;}}
 self.pressed=[self hitAt:e];planner.focus=-1;planner.focus_id=0;[self.window makeFirstResponder:self];
 self.dragging=NO;self.dragFrom=[self convertPoint:e.locationInWindow fromView:nil].y;self.dragRest=0;}
/* Dragging a date column: the faster the drag, the more it rolls. */
-(void)mouseDragged:(NSEvent*)e{
 if(self.pressed<0||self.pressed>=planner.count||planner.parts[self.pressed].kind!=WHEEL)return;
 CGFloat y=[self convertPoint:e.locationInWindow fromView:nil].y;
 if(!self.dragging){if(fabs(y-self.dragFrom)>4){self.dragging=YES;self.dragFrom=y;}return;}
 CGFloat dy=y-self.dragFrom,speed=fabs(e.deltaY);self.dragFrom=y;
 self.dragRest+=dy*(speed>14?3:speed>6?2:1);int steps=(int)(self.dragRest/(WHEEL_ROW*.6));
 if(steps){self.dragRest-=steps*WHEEL_ROW*.6;[self roll:self.pressed steps:-steps clickY:-1];}
}
-(void)mouseUp:(NSEvent*)e{int h=[self hitAt:e];
 if(self.dragging){self.dragging=NO;self.pressed=-1;return;}   /* a drag, not a click */
 if(h>=0&&h==self.pressed&&planner.parts[h].kind==WHEEL)[self roll:h steps:0 clickY:(int)[self convertPoint:e.locationInWindow fromView:nil].y+planner.scroll];
 else if(h>=0&&h==self.pressed)[self.controller perform:planner.parts[h].id];
 self.pressed=-1;}
-(void)scrollWheel:(NSEvent*)e{
 NSPoint p=[self convertPoint:e.locationInWindow fromView:nil];
 for(int i=0;i<planner.count;i++)if(planner.parts[i].kind==WHEEL&&part_at(i,(int)p.x,(int)p.y)){
  /* Natural scrolling: moving the content up shows the next value, as on iOS. */
  self.wheel+=e.scrollingDeltaY*(e.hasPreciseScrollingDeltas?1:12);
  int steps=(int)(self.wheel/(WHEEL_ROW*.8));if(steps){self.wheel-=steps*WHEEL_ROW*.8;[self roll:i steps:-steps clickY:-1];}
  if(e.phase==NSEventPhaseEnded||e.momentumPhase==NSEventPhaseEnded)self.wheel=0;
  return;}
 /* The wheel scrolls a long page; the month changes only with its buttons (and Page Up/Down). */
 if(scroll_by(-(int)(e.scrollingDeltaY*(e.hasPreciseScrollingDeltas?1:16)))){planner.marquee_part=-1;[self.controller syncFields];self.needsDisplay=YES;}
}
-(void)keyDown:(NSEvent*)e{
 unichar k=e.charactersIgnoringModifiers.length?[e.charactersIgnoringModifiers characterAtIndex:0]:0;
 if(k==27){[self.controller closeBoard];return;}
 /* Tab and Shift-Tab move the focus ring; Space and Return press the part. */
 if(k=='\t'||k==NSBackTabCharacter||k==25){planner_focus_step((e.modifierFlags&NSEventModifierFlagShift)||k!='\t'?-1:1);self.needsDisplay=YES;return;}
 if((k==NSUpArrowFunctionKey||k==NSDownArrowFunctionKey)&&planner.focus>=0&&planner.focus<planner.count&&planner.parts[planner.focus].kind==WHEEL){
  [self roll:planner.focus steps:k==NSDownArrowFunctionKey?1:-1 clickY:-1];return;}
 if((k==' '||k=='\r'||k==3)&&planner.focus>=0){[self.controller perform:planner.parts[planner.focus].id];return;}
 if(planner.page==MONTH){
  int delta=k==NSLeftArrowFunctionKey?1:k==NSRightArrowFunctionKey?-1:k==NSDownArrowFunctionKey?7:k==NSUpArrowFunctionKey?-7:0;
  if(delta&&from_day(PERSIAN,planner.day+delta).y){planner.day+=delta;[self.controller layoutBoard];return;}
  if(k==NSPageUpFunctionKey||k==NSPageDownFunctionKey){[self.controller perform:k==NSPageUpFunctionKey?PREV_MONTH:NEXT_MONTH];return;}
  if(k==NSHomeFunctionKey){[self.controller perform:TODAY_BTN];return;}
 }
 [super keyDown:e];
}
-(BOOL)performKeyEquivalent:(NSEvent*)e{   /* ⌘1…6, ⌘, ⌘F ⌘T ⌘N */
 if((e.modifierFlags&NSEventModifierFlagCommand)&&!(e.modifierFlags&(NSEventModifierFlagOption|NSEventModifierFlagControl))&&e.charactersIgnoringModifiers.length){
  /* A menu bar app has no Edit menu, so the text editing keys are sent here: ⌘A ⌘C ⌘V ⌘X ⌘Z ⇧⌘Z. */
  if([self.window.firstResponder isKindOfClass:NSText.class]){
   unichar c=[e.charactersIgnoringModifiers.lowercaseString characterAtIndex:0];BOOL shift=(e.modifierFlags&NSEventModifierFlagShift)!=0;
   SEL action=c=='a'?@selector(selectAll:):c=='c'?@selector(copy:):c=='v'?@selector(paste:):c=='x'?@selector(cut:):c=='z'?(shift?@selector(redo:):@selector(undo:)):NULL;
   if(action&&[NSApp sendAction:action to:nil from:self])return YES;}
  int id=shortcut_action([e.charactersIgnoringModifiers characterAtIndex:0]);if(id){[self.controller perform:id];return YES;}}
 return [super performKeyEquivalent:e];
}
-(void)cancelOperation:(id)sender{[self.controller closeBoard];}
-(void)storeField:(NSView*)v{
 for(int i=0;i<MAC_FIELDS;i++)if(self.controller->fields[i]==v){
  size_t cap;char *dst=field_buffer(field_ids[i],&cap);if(!dst)return;
  if(field_ids[i]==MEMO_FIELD&&[v isKindOfClass:NSScrollView.class]){NSTextView *t=((NSScrollView*)v).documentView;note_direction(t);note_store(t,dst,cap);return;}
  if([v isKindOfClass:NSTextField.class]&&((NSTextField*)v).alignment!=NSTextAlignmentCenter&&(field_ids[i]==TITLE_FIELD||field_ids[i]==QUERY_FIELD||field_ids[i]==NOTE_FIELD)){   /* typed text takes its side from its first letter */
   NSTextField *f=(NSTextField*)v;BOOL ltr=starts_latin(f.stringValue.UTF8String?:"");
   f.alignment=ltr?NSTextAlignmentLeft:NSTextAlignmentRight;f.baseWritingDirection=ltr?NSWritingDirectionLeftToRight:NSWritingDirectionRightToLeft;}
  NSString *s=[v isKindOfClass:NSScrollView.class]?((NSTextView*)((NSScrollView*)v).documentView).string:((NSTextField*)v).stringValue;
  const char *u=s.UTF8String?:"";if(strlen(u)<cap)memcpy(dst,u,strlen(u)+1);
  if(planner_field_changed(field_ids[i]))[self.controller layoutBoard];
 }
}
-(void)controlTextDidChange:(NSNotification*)n{[self storeField:n.object];}
-(void)textDidChange:(NSNotification*)n{[self storeField:((NSTextView*)n.object).enclosingScrollView];}
-(void)textViewDidChangeSelection:(NSNotification*)n{NSTextView *t=n.object;if([t isKindOfClass:MemoTextView.class])memo_state(t);}   /* the format buttons follow the cursor */
-(void)fieldReturn:(id)sender{int id=planner_default_action();if(id)[self.controller perform:id];}
@end

@interface NoticeCard : NSView
@property(nonatomic,copy) NSString *kind,*title,*detail;
@end
@implementation NoticeCard
-(BOOL)isFlipped{return YES;}
-(void)drawRect:(NSRect)r{Canvas c={0};notice_page(&c,self.kind.UTF8String,self.title.UTF8String,self.detail.UTF8String,palette(is_dark(self.effectiveAppearance)),true);}
-(void)mouseUp:(NSEvent*)e{[self.window orderOut:nil];
 if(notice_snoozable(self.kind.UTF8String)){NSPoint p=[self convertPoint:e.locationInWindow fromView:nil];
  if(inside(snooze_box((int)self.bounds.size.height),(int)p.x,(int)p.y)){snooze_notice(self.title.UTF8String,self.detail.UTF8String);return;}}
 if([self.kind isEqual:@"نسخهٔ تازه"])[(id)NSApp.delegate performSelector:NSSelectorFromString(@"menuCalendar:") withObject:nil];   /* the banner on the calendar */
 else [(id)NSApp.delegate performSelector:NSSelectorFromString(@"menuCalendar:") withObject:nil];}
@end
/* Notifications are RoozPod cards below the menu bar: fade in, stay eight
   seconds, fade out. Clicking one opens the calendar. */
static void notify_user(const char *kind,const char *title,const char *detail,int sound){
 static NSPanel *banner;static NoticeCard *card;static int generation;
 Canvas c={0};int h=notice_page(&c,kind,title,detail,palette(NO),false);
 if(!banner){
  banner=[[NSPanel alloc] initWithContentRect:NSMakeRect(0,0,NOTICE_WIDTH,h) styleMask:NSWindowStyleMaskBorderless|NSWindowStyleMaskNonactivatingPanel backing:NSBackingStoreBuffered defer:NO];
  banner.level=NSFloatingWindowLevel;banner.hasShadow=YES;banner.releasedWhenClosed=NO;banner.opaque=NO;banner.backgroundColor=NSColor.clearColor;
  banner.collectionBehavior=NSWindowCollectionBehaviorCanJoinAllSpaces|NSWindowCollectionBehaviorFullScreenAuxiliary;
  card=[[NoticeCard alloc] initWithFrame:NSMakeRect(0,0,NOTICE_WIDTH,h)];card.wantsLayer=YES;card.layer.cornerRadius=16;card.layer.masksToBounds=YES;
  banner.contentView=card;
 }
 card.kind=string(kind);card.title=string(title);card.detail=string(detail?detail:"");
 NSRect screen=NSScreen.mainScreen.visibleFrame;
 [banner setFrame:NSMakeRect(NSMaxX(screen)-NOTICE_WIDTH-12,NSMaxY(screen)-h-10,NOTICE_WIDTH,h) display:YES];
 card.frame=NSMakeRect(0,0,NOTICE_WIDTH,h);card.needsDisplay=YES;
 banner.alphaValue=0;[banner orderFrontRegardless];
 [NSAnimationContext runAnimationGroup:^(NSAnimationContext *ctx){ctx.duration=.18;banner.animator.alphaValue=1;} completionHandler:nil];
 if(sound)[[NSSound soundNamed:@"Glass"] play];
 int mine=++generation;
 dispatch_after(dispatch_time(DISPATCH_TIME_NOW,8*NSEC_PER_SEC),dispatch_get_main_queue(),^{
  if(mine!=generation)return;
  [NSAnimationContext runAnimationGroup:^(NSAnimationContext *ctx){ctx.duration=.4;banner.animator.alphaValue=0;} completionHandler:^{if(mine==generation)[banner orderOut:nil];}];
 });
}
static void set_mask(unsigned value){
 RoozPod *d=app_delegate();d->mask=value&PREF_MASK;
 [NSUserDefaults.standardUserDefaults setInteger:d->mask forKey:@"display4"];display_preferences(d->mask);[d refresh:YES];
}

@implementation RoozPod
-(void)applyAppearance{
 NSApp.appearance=planner.appearance?[NSAppearance appearanceNamed:planner.appearance==1?NSAppearanceNameAqua:NSAppearanceNameDarkAqua]:nil;
 popover.appearance=NSApp.appearance;
}
-(void)syncFields{
 if(fieldPage!=planner.page){for(int i=0;i<MAC_FIELDS;i++){[fields[i] removeFromSuperview];fields[i]=nil;}fieldPage=planner.page;}
 Palette p=palette(is_dark(board.effectiveAppearance));
 for(int i=0;i<MAC_FIELDS;i++){
  const Part *a=NULL;for(int k=0;k<planner.count;k++)if(planner.parts[k].kind==EDIT&&planner.parts[k].id==field_ids[i])a=&planner.parts[k];
  if(!a){[fields[i] removeFromSuperview];fields[i]=nil;continue;}
  size_t cap;const char *value=field_buffer(a->id,&cap);
  if(!fields[i]){
   if(a->flags&1){
    NSScrollView *scroll=[[NSScrollView alloc] initWithFrame:frame(a->bounds)];scroll.hasVerticalScroller=YES;scroll.drawsBackground=NO;scroll.borderType=NSNoBorder;
    NSTextView *text=[[(a->id==MEMO_FIELD?MemoTextView.class:NSTextView.class) alloc] initWithFrame:scroll.bounds];text.richText=a->id==MEMO_FIELD;text.importsGraphics=NO;text.automaticQuoteSubstitutionEnabled=NO;text.automaticLinkDetectionEnabled=NO;text.allowsUndo=YES;text.linkTextAttributes=@{NSForegroundColorAttributeName:NSColor.linkColor,NSUnderlineStyleAttributeName:@(NSUnderlineStyleSingle),NSCursorAttributeName:NSCursor.pointingHandCursor};
    text.drawsBackground=NO;text.font=face(a->size,NO);text.delegate=board;text.autoresizingMask=NSViewWidthSizable;
    if(a->id==MEMO_FIELD){memo_size=a->size;[text.textStorage setAttributedString:note_attributed(value?value:"",p.ink)];}else text.string=string(value?value:"");
    if(a->id==MEMO_FIELD){text.alignment=NSTextAlignmentRight;text.baseWritingDirection=NSWritingDirectionRightToLeft;
     NSMutableParagraphStyle *ps=[NSMutableParagraphStyle new];ps.alignment=NSTextAlignmentRight;ps.baseWritingDirection=NSWritingDirectionRightToLeft;
     [text setValue:[[NSAttributedString alloc] initWithString:string(a->text) attributes:@{NSFontAttributeName:face(a->size,NO),NSForegroundColorAttributeName:NSColor.placeholderTextColor,NSParagraphStyleAttributeName:ps}] forKey:@"placeholderAttributedString"];}
    [text setAccessibilityLabel:a->id==MEMO_FIELD?@"متن یادداشت":@"نشانی تقویم‌ها"];scroll.documentView=text;fields[i]=scroll;
   }else{
    NSTextField *f=[[NSTextField alloc] initWithFrame:frame(a->bounds)];
    f.bordered=NO;f.bezeled=NO;f.drawsBackground=NO;f.focusRingType=NSFocusRingTypeNone;f.font=face(a->size,a->bold);
    f.alignment=a->align==CENTER?NSTextAlignmentCenter:NSTextAlignmentRight;
    f.baseWritingDirection=a->id==QUERY_FIELD||a->id==TITLE_FIELD||a->id==CITY_FIELD||a->id==NOTE_FIELD?NSWritingDirectionRightToLeft:NSWritingDirectionLeftToRight;
    f.placeholderString=string(a->text);f.stringValue=string(value?value:"");f.delegate=board;f.target=board;f.action=@selector(fieldReturn:);
    f.cell.scrollable=YES;f.cell.usesSingleLineMode=YES;[f setAccessibilityLabel:string(a->text)];fields[i]=f;
   }
   [board addSubview:fields[i]];
  }
  else if(planner.fields_dirty){
   if([fields[i] isKindOfClass:NSTextField.class])((NSTextField*)fields[i]).stringValue=string(value?value:"");
   else if(a->id==MEMO_FIELD)[((NSTextView*)((NSScrollView*)fields[i]).documentView).textStorage setAttributedString:note_attributed(value?value:"",p.ink)];
   else ((NSTextView*)((NSScrollView*)fields[i]).documentView).string=string(value?value:"");
  }
  {Box b=on_screen((int)(a-planner.parts));   /* follows the scroll; hidden under the tabs */
   NSRect r=frame(b);
   if([fields[i] isKindOfClass:NSTextField.class]){   /* a text field draws its line at the top: give it one line's height, centred in its box */
    CGFloat lh=ceil([((NSTextField*)fields[i]).cell cellSize].height);if(lh>0){r.origin.y+=floor((r.size.height-lh)/2);r.size.height=lh;}}
   fields[i].frame=r;fields[i].hidden=(planner.fixed&&planner.scroll>0&&b.y<BAR_HEIGHT)||b.y+b.h>planner.height;}
  if([fields[i] isKindOfClass:NSTextField.class])((NSTextField*)fields[i]).textColor=color(p.ink);
  else{NSTextView *t=((NSScrollView*)fields[i]).documentView;
   if(a->id==MEMO_FIELD){if(t.string.length){NSTextStorage *ts=t.textStorage;[ts addAttribute:NSForegroundColorAttributeName value:color(p.ink) range:NSMakeRange(0,t.string.length)];
     [ts enumerateAttribute:NSLinkAttributeName inRange:NSMakeRange(0,ts.length) options:0 usingBlock:^(id v,NSRange r,BOOL *stop){if(v)[ts addAttribute:NSForegroundColorAttributeName value:NSColor.linkColor range:r];}];}   /* links stay blue */
    NSMutableDictionary *typing=t.typingAttributes.mutableCopy;typing[NSForegroundColorAttributeName]=color(p.ink);t.typingAttributes=typing;}
   else t.textColor=color(p.ink);}
 }
 planner.fields_dirty=false;
}
-(void)layoutBoard{
 /* A click elsewhere closes the calendar only if asked to; otherwise it stays (and closes itself after 90 s away). */
 popover.behavior=planner.close_outside?NSPopoverBehaviorTransient:NSPopoverBehaviorApplicationDefined;
 planner.reduce_motion=NSWorkspace.sharedWorkspace.accessibilityDisplayShouldReduceMotion;
 planner_layout(mask);
 if(board.hover>=planner.count)board.hover=-1;
 NSSize size=NSMakeSize(board_width(),planner.height);
 if(planner.wide){if(!NSEqualSizes(fullWindow.contentView.frame.size,size))[fullWindow setContentSize:size];[board setFrame:NSMakeRect(0,0,size.width,size.height)];}
 else if(!NSEqualSizes(popover.contentSize,size)){popover.contentSize=size;[board setFrameSize:size];}
 [self syncFields];board.needsDisplay=YES;
 NSAccessibilityPostNotification(board,NSAccessibilityLayoutChangedNotification);
 /* Scrolling titles: repaint about 25 times a second while some are shown. */
 static NSTimer *marquee;
 if(planner.marquee&&!marquee)marquee=[NSTimer scheduledTimerWithTimeInterval:.04 repeats:YES block:^(NSTimer *t){
  if(!planner.marquee){[t invalidate];marquee=nil;return;}if([self shown])self->board.needsDisplay=YES;}];
 /* The moving backdrop: about 20 frames a second while the calendar is open. */
 static NSTimer *motion;
 if(backdrop_moves()&&!motion)motion=[NSTimer scheduledTimerWithTimeInterval:.05 repeats:YES block:^(NSTimer *t){
  if(!backdrop_moves()||![self shown]){[t invalidate];motion=nil;return;}self->board.needsDisplay=YES;}];
}
-(void)focusFirstField{
 for(int i=0;i<MAC_FIELDS;i++)if(fields[i]){
  NSView *v=[fields[i] isKindOfClass:NSScrollView.class]?((NSScrollView*)fields[i]).documentView:fields[i];
  [board.window makeFirstResponder:v];return;}
 [board.window makeFirstResponder:board];
}
-(void)perform:(int)action{
 if(action==HIDE_BOARD){[self closeBoard];return;}   /* the – at the top, or the full window's close */
 int page=planner.page;
 planner_action(desktop,action,mask);
 if(planner.page!=page){   /* cross-fade between pages; the popover eases its size */
  board.wantsLayer=YES;CATransition *fade=[CATransition animation];fade.type=kCATransitionFade;fade.duration=.2;
  fade.timingFunction=[CAMediaTimingFunction functionWithName:kCAMediaTimingFunctionEaseOut];[board.layer addAnimation:fade forKey:@"page"];
 }
 [self applyAppearance];[self layoutBoard];[self applyOpacity];
 if(!planner.wide&&!in_small(planner.page)){[self enterFull];return;}   /* the rest of the app is in the full window */
 if(planner.page!=page){board.hover=-1;[self focusFirstField];}
 if(action>=BAR_FIRST&&action<BAR_FIRST+3)[self refresh:YES];   /* the menu bar text, now */
 if(planner.feedback[0]){[NSObject cancelPreviousPerformRequestsWithTarget:self selector:@selector(clearFeedback) object:nil];[self performSelector:@selector(clearFeedback) withObject:nil afterDelay:FEEDBACK_MS/1000.0];}
}
-(void)clearFeedback{planner.feedback[0]=0;if([self shown])[self layoutBoard];}   /* «تاریخ کپی شد.» goes */
-(BOOL)shown{return popover.shown||(planner.wide&&fullWindow.visible);}
-(void)closeBoard{if(planner.wide)[fullWindow performClose:nil];else [popover performClose:nil];}
/* The full window: the board moves from the popover into an ordinary window (in the Dock and ⌘Tab while open), and back when it closes. */
-(void)enterFull{
 if(planner.page==ONBOARD||planner.wide)return;
 popover.animates=NO;[popover close];popover.animates=YES;[self hideHover];   /* at once: its board moves to the window */
 if(!fullWindow){
  fullWindow=[[NSWindow alloc] initWithContentRect:NSMakeRect(0,0,FULL_WIDTH,FULL_HEIGHT) styleMask:NSWindowStyleMaskTitled|NSWindowStyleMaskClosable|NSWindowStyleMaskMiniaturizable|NSWindowStyleMaskResizable|NSWindowStyleMaskFullSizeContentView backing:NSBackingStoreBuffered defer:NO];
  fullWindow.titlebarAppearsTransparent=YES;fullWindow.titleVisibility=NSWindowTitleHidden;fullWindow.title=@"روزپاد";fullWindow.releasedWhenClosed=NO;fullWindow.delegate=self;
  fullWindow.contentMinSize=NSMakeSize(MIN_FULL_WIDTH,MIN_FULL_HEIGHT);
  [fullWindow center];[fullWindow setFrameAutosaveName:@"RoozPodFull"];}
 {NSSize size=[fullWindow contentRectForFrameRect:fullWindow.frame].size;set_full_size((int)size.width,(int)size.height);}   /* the size it was left at */
 planner.wide=1;fieldPage=-1;
 planner.max_height=(int)(fullWindow.screen?:NSScreen.mainScreen).visibleFrame.size.height-40;
 fullWindow.contentView=board;board.hover=-1;
 [self layoutBoard];
 [NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];
 [fullWindow makeKeyAndOrderFront:nil];[NSApp activateIgnoringOtherApps:YES];[fullWindow makeFirstResponder:board];[self focusFirstField];
}
-(void)windowDidResize:(NSNotification*)n{   /* dragging its edges: the pages fill the new size */
 if(n.object!=fullWindow||!planner.wide||resizing)return;
 NSSize size=[fullWindow contentRectForFrameRect:fullWindow.frame].size;
 if((int)size.width==full_w&&(int)size.height==full_h)return;
 set_full_size((int)size.width,(int)size.height);resizing=YES;[self layoutBoard];resizing=NO;
}
-(void)toggleFull{   /* Control-Option-Shift-R */
 if(!planner.onboarded){[self openBoard:ONBOARD];return;}
 if(planner.wide&&fullWindow.visible&&fullWindow.keyWindow){[self closeBoard];return;}
 if(planner.wide){[fullWindow makeKeyAndOrderFront:nil];[NSApp activateIgnoringOtherApps:YES];return;}
 [self enterFull];
}
-(void)windowWillClose:(NSNotification*)n{
 if(n.object!=fullWindow)return;
 planner.wide=0;fieldPage=-1;fullWindow.contentView=[NSView new];
 popover.contentViewController.view=board;   /* back in the popover for the next click on the icon */
 [NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory];
}
-(void)applyOpacity{board.window.alphaValue=opacity_step(planner.board_alpha)/255.0;}
-(void)openBoard:(int)page{
 [self hideHover];
 planner.max_height=(int)(item.button.window.screen?:NSScreen.mainScreen).visibleFrame.size.height-70;
 if(planner.page!=page)open_page(page);   /* the same page as before keeps what was on it */
 if(!in_small(page)){[self enterFull];return;}   /* a section of the full window */
 [self layoutBoard];
 if(planner.wide){[fullWindow makeKeyAndOrderFront:nil];[NSApp activateIgnoringOtherApps:YES];[self focusFirstField];return;}   /* the full window is open: bring it forward */
 if(!popover.shown)[popover showRelativeToRect:item.button.bounds ofView:item.button preferredEdge:NSRectEdgeMinY];
 [self applyOpacity];
 [NSApp activateIgnoringOtherApps:YES];[popover.contentViewController.view.window makeKeyWindow];[self focusFirstField];
}
-(void)statusClick:(id)sender{
 [self hideHover];
 if(NSApp.currentEvent.type==NSEventTypeRightMouseUp||(NSApp.currentEvent.modifierFlags&NSEventModifierFlagControl)){
  [popover performClose:nil];[menu popUpMenuPositioningItem:nil atLocation:NSMakePoint(0,-3) inView:item.button];return;
 }
 if([self shown])[self closeBoard];else [self openBoard:reopen_page()];
}
-(void)menuFull:(id)s{if(!planner.onboarded){[self openBoard:ONBOARD];return;}[self enterFull];}
-(void)menuCalendar:(id)s{[self openBoard:planner.onboarded?MONTH:ONBOARD];}
-(void)menuUpcoming:(id)s{[self openBoard:planner.onboarded?UPCOMING:ONBOARD];}
-(void)menuNotes:(id)s{[self openBoard:planner.onboarded?NOTES:ONBOARD];}
-(void)menuSearch:(id)s{[self openBoard:planner.onboarded?SEARCH:ONBOARD];}
-(void)menuCopyText:(id)s{char t[200];date_label(PERSIAN,today(),0,t,sizeof(t));clipboard_text(t);}
-(void)menuCopyNumber:(id)s{char t[200];date_label(PERSIAN,today(),1,t,sizeof(t));clipboard_text(t);}
-(void)menuReleases:(id)s{open_url(releases_url);}
-(void)toggleBoard{if([self shown])[self closeBoard];else [self openBoard:reopen_page()];}
-(void)menuConvert:(id)s{[self openBoard:CONVERT];}
-(void)menuPrayer:(id)s{[self openBoard:PRAYER];}
-(void)menuSettings:(id)s{[self openBoard:GENERAL];}
-(void)quit:(id)s{[NSApp terminate:nil];}
-(void)applicationDidFinishLaunching:(NSNotification *)note{
 for(NSString *name in @[@"Vazirmatn-Regular",@"Vazirmatn-Bold",@"Doran-Bold"]){
  NSURL *url=[[NSBundle mainBundle] URLForResource:name withExtension:@"ttf"];
  if(url)CTFontManagerRegisterFontsForURL((__bridge CFURLRef)url,kCTFontManagerScopeProcess,NULL);
 }
 NSURL *atlasURL=[NSBundle.mainBundle URLForResource:@"type" withExtension:@"bin"];if(atlasURL)load_atlas(fopen(atlasURL.fileSystemRepresentation,"rb"));
 measure=&measure_canvas;planner.mouse_x=planner.mouse_y=-1;
 NSUserDefaults *prefs=NSUserDefaults.standardUserDefaults;
 mask=[prefs objectForKey:@"display4"]?((unsigned)[prefs integerForKey:@"display4"]&PREF_MASK):([prefs objectForKey:@"display"]?((unsigned)[prefs integerForKey:@"display"]&255)|1792:ALL_OPTIONS);
 restore_plan();display_preferences(mask);restore_links();apply_hotkey();
 fieldPage=-1;
 board=[[Board alloc] initWithFrame:NSMakeRect(0,0,WIDTH,500)];board.controller=self;board.hover=-1;board.pressed=-1;
 NSViewController *vc=[NSViewController new];vc.view=board;
 popover=[NSPopover new];popover.contentViewController=vc;popover.behavior=NSPopoverBehaviorTransient;popover.animates=YES;popover.delegate=self;
 [self applyAppearance];
 {__block NSTimer *away;   /* 90 seconds in another app: the calendar closes itself */
  [NSNotificationCenter.defaultCenter addObserverForName:NSApplicationDidResignActiveNotification object:nil queue:nil usingBlock:^(NSNotification *n){
   [away invalidate];away=nil;if(![self shown]||planner.close_outside)return;
   away=[NSTimer scheduledTimerWithTimeInterval:90 repeats:NO block:^(NSTimer *t){away=nil;if(!NSApp.active&&[self shown]){[self->popover performClose:nil];idle_reset();}}];}];
  [NSNotificationCenter.defaultCenter addObserverForName:NSApplicationDidBecomeActiveNotification object:nil queue:nil usingBlock:^(NSNotification *n){[away invalidate];away=nil;}];}

 item=[NSStatusBar.systemStatusBar statusItemWithLength:NSSquareStatusItemLength];
 NSStatusBarButton *button=item.button;[button setAccessibilityLabel:@"روزپاد"];
 [button addTrackingArea:[[NSTrackingArea alloc] initWithRect:NSZeroRect options:NSTrackingInVisibleRect|NSTrackingActiveAlways|NSTrackingMouseEnteredAndExited owner:self userInfo:nil]];
 menu=[[NSMenu alloc] initWithTitle:@"روزپاد"];menu.delegate=self;menu.userInterfaceLayoutDirection=NSUserInterfaceLayoutDirectionRightToLeft;
 /* Today's date heads the menu (filled in when it opens), then pages, copying today's date, and the rest. */
 todayItem=[menu addItemWithTitle:@"" action:nil keyEquivalent:@""];todayItem.enabled=NO;[menu addItem:NSMenuItem.separatorItem];
 for(NSArray *pair in @[@[@"پنجرهٔ کامل",@"menuFull:"],@[@"تقویم",@"menuCalendar:"],@[@"پیش رو",@"menuUpcoming:"],@[@"یادآور تازه",@"menuNotes:"],@[@"ابزار",@"menuConvert:"],@[@"جست‌وجو",@"menuSearch:"],@[@"-",@""],
   @[@"کپی تاریخ امروز",@"menuCopyText:"],@[@"کپی تاریخ عددی امروز",@"menuCopyNumber:"],@[@"-",@""],
   @[@"تنظیمات…",@"menuSettings:"],@[@"دریافت نسخهٔ تازه",@"menuReleases:"],@[@"-",@""],@[@"خروج از روزپاد",@"quit:"]]){
  if([pair[0] isEqual:@"-"]){[menu addItem:NSMenuItem.separatorItem];continue;}
  NSMenuItem *entry=[menu addItemWithTitle:pair[0] action:NSSelectorFromString(pair[1]) keyEquivalent:[pair[1] isEqual:@"quit:"]?@"q":@""];entry.target=self;
  entry.attributedTitle=[[NSAttributedString alloc] initWithString:pair[0] attributes:@{NSFontAttributeName:face(14,0)}];
 }
 button.target=self;button.action=@selector(statusClick:);[button sendActionOn:NSEventMaskLeftMouseUp|NSEventMaskRightMouseUp];

 hover=[[NSPanel alloc] initWithContentRect:NSMakeRect(0,0,WIDTH,100) styleMask:NSWindowStyleMaskBorderless|NSWindowStyleMaskNonactivatingPanel backing:NSBackingStoreBuffered defer:NO];
 hover.level=NSPopUpMenuWindowLevel;hover.opaque=NO;hover.backgroundColor=NSColor.clearColor;
 hover.hasShadow=YES;hover.ignoresMouseEvents=YES;hover.collectionBehavior=NSWindowCollectionBehaviorCanJoinAllSpaces|NSWindowCollectionBehaviorFullScreenAuxiliary;
 HoverCard *card=[[HoverCard alloc] initWithFrame:NSMakeRect(0,0,WIDTH,100)];card.wantsLayer=YES;card.layer.cornerRadius=16;card.layer.masksToBounds=YES;hover.contentView=card;

 [self refresh:YES];[NSTimer scheduledTimerWithTimeInterval:8 repeats:YES block:^(NSTimer *t){[self refresh:NO];}];
 dispatch_after(dispatch_time(DISPATCH_TIME_NOW,(int64_t)(1.5*NSEC_PER_SEC)),dispatch_get_main_queue(),^{   /* the backdrop painted ahead of the first opening */
  if(![self shown]){Canvas c={0};warm_backdrop(&c,palette(is_dark(self->item.button.effectiveAppearance)),self->mask);}});
 /* Look for a newer release 20 seconds after launch, then daily. */
 dispatch_after(dispatch_time(DISPATCH_TIME_NOW,20*NSEC_PER_SEC),dispatch_get_main_queue(),^{[self checkRelease];});
 [NSTimer scheduledTimerWithTimeInterval:24*3600 repeats:YES block:^(NSTimer *t){[self checkRelease];}];
 /* The entertainment calendar: 30 seconds after launch, then checked every half hour. */
 load_fun_cache();sync_stickies();sync_widget();
 dispatch_after(dispatch_time(DISPATCH_TIME_NOW,30*NSEC_PER_SEC),dispatch_get_main_queue(),^{if(fun_due(self->mask))fetch_fun();});
 [NSTimer scheduledTimerWithTimeInterval:1800 repeats:YES block:^(NSTimer *t){if(fun_due(self->mask))fetch_fun();}];
 /* "RoozPod --show month" opens a page at launch, for screenshots and checks. */
 NSArray *args=NSProcessInfo.processInfo.arguments;NSUInteger at=[args indexOfObject:@"--show"];
 if(at!=NSNotFound&&at+1<args.count){
  NSArray *names=@[@"month",@"upcoming",@"search",@"notes",@"memos",@"convert",@"general",@"calendars",@"events",@"feeds",@"prayer",@"cities",@"fun",@"onboard",@"themes"];
  NSUInteger page=[names indexOfObject:args[at+1]];
  if(page!=NSNotFound)dispatch_async(dispatch_get_main_queue(),^{[self openBoard:(int)page];});
 }else if(!planner.onboarded)   /* first run: the setup opens by itself */
  dispatch_after(dispatch_time(DISPATCH_TIME_NOW,(int64_t)(1.5*NSEC_PER_SEC)),dispatch_get_main_queue(),^{if(![self shown])[self openBoard:ONBOARD];});
}
-(void)openMemos{[self openBoard:MEMOS];}
-(NSTextView*)memoView{for(int i=0;i<MAC_FIELDS;i++)if(field_ids[i]==MEMO_FIELD&&[fields[i] isKindOfClass:NSScrollView.class])return ((NSScrollView*)fields[i]).documentView;return nil;}
-(void)funArrived{[self refresh:YES];if([self shown])[self layoutBoard];}
-(void)checkRelease{
 if(planner.no_update_check)return;
 [self checkReleaseNow];
}
-(void)checkReleaseNow{
 NSMutableURLRequest *req=[NSMutableURLRequest requestWithURL:[NSURL URLWithString:string(releases_api)]];
 [req setValue:@"application/vnd.github+json" forHTTPHeaderField:@"Accept"];[req setValue:@"RoozPod/" RP_VERSION_NS forHTTPHeaderField:@"User-Agent"];
 NSURLSessionConfiguration *config=NSURLSessionConfiguration.ephemeralSessionConfiguration;config.timeoutIntervalForRequest=15;
 [[[NSURLSession sessionWithConfiguration:config] dataTaskWithRequest:req completionHandler:^(NSData *data,NSURLResponse *r,NSError *error){
  NSString *body=data&&!error?[[NSString alloc] initWithData:data encoding:NSUTF8StringEncoding]:@"";
  dispatch_async(dispatch_get_main_queue(),^{if(release_checked(body.UTF8String?:""))announce_update(desktop);if([self shown])[self layoutBoard];});
 }] resume];
}
-(void)refresh:(BOOL)force{
 BOOL dark=is_dark(item.button.effectiveAppearance);
 int j=today();FeedJob *job=begin_feed(mask,j);
 if(job)dispatch_async(dispatch_get_global_queue(QOS_CLASS_UTILITY,0),^{fetch_job(job);dispatch_async(dispatch_get_main_queue(),^{finish_feed(job);[self refresh:YES];});});
 planner_tick(desktop,mask,time(NULL));if(weather_due()||history_due())fetch_weather();else if(air_due())fetch_air();
 if(sync_read(NO)){save_plan();sync_stickies();if([self shown])[self layoutBoard];}   /* changed on another computer */static time_t last_minute;time_t minute=time(NULL)/60;
 if(!force&&lastDay==j&&dark==lastDark&&minute==last_minute)return;
 last_minute=minute;lastDay=j;lastDark=dark;
 if(planner.widget)sync_widget();   /* a new day, or new weather */
 int day=from_day(PERSIAN,j).d?:1;
 /* One icon on the Mac, light or dark menu bar alike: a white tile with a black number, as other menu bar apps. */
 NSURL *url=[[NSBundle mainBundle] URLForResource:[NSString stringWithFormat:@"1-%d",day] withExtension:@"png" subdirectory:@"icons"];
 NSImage *img=[[NSImage alloc] initWithContentsOfURL:url];img.size=NSMakeSize(20,20);
 int mark=icon_mark(mask);   /* a dot at the top right: red on a holiday, blue for a reminder today */
 if(mark){NSImage *base=img;img=[NSImage imageWithSize:NSMakeSize(20,20) flipped:NO drawingHandler:^BOOL(NSRect r){
   [base drawInRect:r];NSRect dot=NSMakeRect(13.5,13.5,6,6);[NSColor.whiteColor setFill];[[NSBezierPath bezierPathWithOvalInRect:NSInsetRect(dot,-1,-1)] fill];
   [color(mark) setFill];[[NSBezierPath bezierPathWithOvalInRect:dot] fill];return YES;}];}
 item.button.image=img;
 {char text[160];bar_text(text,sizeof(text));   /* beside the icon: the second clock or the next prayer time */
  item.length=*text?NSVariableStatusItemLength:NSSquareStatusItemLength;item.button.title=*text?string(text):@"";item.button.imagePosition=*text?NSImageLeading:NSImageOnly;
  item.button.font=[NSFont monospacedDigitSystemFontOfSize:13 weight:NSFontWeightRegular];}
 display_preferences(mask);day_snapshot(mask,snapshot);write_widget_data(mask);
 if([self shown])[self layoutBoard];
 hover.contentView.needsDisplay=YES;if(hover.visible)[self showHover];
}
-(void)showHover{
 if(menuOpen||[self shown])return;
 Canvas c={0};int h=hover_page(&c,snapshot,palette(lastDark),false);
 NSStatusBarButton *b=item.button;NSRect anchor=[b.window convertRectToScreen:[b convertRect:b.bounds toView:nil]];
 NSRect screen=b.window.screen.frame;CGFloat x=MIN(MAX(NSMidX(anchor)-WIDTH/2,NSMinX(screen)+4),NSMaxX(screen)-WIDTH-4);
 [hover setFrame:NSMakeRect(x,NSMinY(anchor)-h-6,WIDTH,h) display:YES];
 if(!hover.visible){hover.alphaValue=0;[hover orderFrontRegardless];[NSAnimationContext runAnimationGroup:^(NSAnimationContext *ctx){ctx.duration=.15;hover.animator.alphaValue=opacity_step(planner.hover_alpha)/255.0;} completionHandler:nil];}
}
-(void)mouseEntered:(NSEvent *)e{
 [NSObject cancelPreviousPerformRequestsWithTarget:self selector:@selector(fadeHover) object:nil];
 [NSObject cancelPreviousPerformRequestsWithTarget:self selector:@selector(showHover) object:nil];
 if(hover.visible){hover.animator.alphaValue=opacity_step(planner.hover_alpha)/255.0;return;}
 [self performSelector:@selector(showHover) withObject:nil afterDelay:2];   /* only when the pointer rests on the icon */
}
/* The hover card fades as soon as the pointer leaves the icon. */
-(void)fadeHover{
 if(!hover.visible)return;
 [NSAnimationContext runAnimationGroup:^(NSAnimationContext *ctx){ctx.duration=.14;hover.animator.alphaValue=0;}
  completionHandler:^{if(hover.alphaValue<.01)[hover orderOut:nil];}];
}
-(void)hideHover{[NSObject cancelPreviousPerformRequestsWithTarget:self selector:@selector(showHover) object:nil];[NSObject cancelPreviousPerformRequestsWithTarget:self selector:@selector(fadeHover) object:nil];[hover orderOut:nil];}
-(void)mouseExited:(NSEvent *)e{
 [NSObject cancelPreviousPerformRequestsWithTarget:self selector:@selector(showHover) object:nil];
 [self fadeHover];
}
-(void)menuWillOpen:(NSMenu *)m{menuOpen=YES;[self hideHover];
 char date[128],buf[RP_TEXT],weekday[64]="",line[200];int j=today();summary(j,0,buf);sscanf(buf,"%63[^\n]",weekday);date_label(PERSIAN,j,0,date,sizeof(date));snprintf(line,sizeof(line),"%s %s",weekday,date);
 todayItem.attributedTitle=[[NSAttributedString alloc] initWithString:string(line) attributes:@{NSFontAttributeName:face(13,1),NSForegroundColorAttributeName:NSColor.secondaryLabelColor}];}
-(void)menuDidClose:(NSMenu *)m{menuOpen=NO;}
-(void)popoverDidClose:(NSNotification *)n{board.hover=-1;}
@end

int main(void){
 @autoreleasepool{
  NSApplication *app=[NSApplication sharedApplication];
  __attribute__((objc_precise_lifetime)) RoozPod *delegate=[RoozPod new];app.delegate=delegate;
  [app setActivationPolicy:NSApplicationActivationPolicyAccessory];[app run];(void)delegate;
 }
 return 0;
}
