#import <Cocoa/Cocoa.h>
#import <CoreText/CoreText.h>
#include "feed_state.h"
#include "design.h"
struct Canvas {int unused;};
static NSString *string(const char *s){return [NSString stringWithUTF8String:s];}
static NSColor *color(int rgb){return [NSColor colorWithSRGBRed:((rgb>>16)&255)/255.0 green:((rgb>>8)&255)/255.0 blue:(rgb&255)/255.0 alpha:1];}
static NSRect frame(Box b){return NSMakeRect(b.x,b.y,b.w,b.h);}
static NSFont *face(int size,BOOL bold){
 return [NSFont fontWithName:bold?@"Vazirmatn-Bold":@"Vazirmatn-Regular" size:size];

}
static void fill(Canvas*c,Box b,int radius,int rgb){
 [color(rgb) setFill];[[NSBezierPath bezierPathWithRoundedRect:frame(b) xRadius:radius yRadius:radius] fill];
}
static void stroke(Canvas*c,int x,int y,int x2,int y2,int rgb,int width){
 NSBezierPath *p=[NSBezierPath new];p.lineWidth=width;p.lineCapStyle=NSLineCapStyleRound;[color(rgb) setStroke];
 [p moveToPoint:NSMakePoint(x,y)];[p lineToPoint:NSMakePoint(x2,y2)];[p stroke];
}
static int pixel_density(Canvas*c){return NSGraphicsContext.currentContext.CGContext && CGContextConvertSizeToDeviceSpace(NSGraphicsContext.currentContext.CGContext,CGSizeMake(1,1)).width>1.4?2:1;}
static void image_pixels(Canvas*c,Box b,const uint32_t *pixels,int w,int h){
 CGColorSpaceRef space=CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
 CFDataRef data=CFDataCreate(NULL,(const UInt8*)pixels,(size_t)w*h*4);
 CGDataProviderRef src=CGDataProviderCreateWithCFData(data);CFRelease(data);
 CGImageRef img=CGImageCreate(w,h,8,32,w*4,space,kCGBitmapByteOrder32Little|kCGImageAlphaPremultipliedFirst,src,NULL,false,kCGRenderingIntentDefault);
 if(img){CGContextRef ctx=NSGraphicsContext.currentContext.CGContext;CGContextSaveGState(ctx);
  CGContextTranslateCTM(ctx,b.x,b.y+b.h);CGContextScaleCTM(ctx,1,-1);
  CGContextDrawImage(ctx,CGRectMake(0,0,b.w,b.h),img);CGContextRestoreGState(ctx);CGImageRelease(img);}
 CGDataProviderRelease(src);CGColorSpaceRelease(space);
}
#include "typography.h"
static int type(Canvas*c,Box b,const char *s,int size,bool bold,int rgb,int align,bool wrap){
 int rendered=shared_type(c,b,s,size,bold,rgb,align,wrap);if(rendered>=0)return rendered;
 NSMutableParagraphStyle *p=[NSMutableParagraphStyle new];p.baseWritingDirection=NSWritingDirectionRightToLeft;
 p.alignment=align==CENTER?NSTextAlignmentCenter:align==LEADING?NSTextAlignmentRight:NSTextAlignmentLeft;
 p.lineBreakMode=wrap?NSLineBreakByWordWrapping:NSLineBreakByTruncatingTail;
 NSDictionary *attrs=@{NSFontAttributeName:face(size,bold),NSForegroundColorAttributeName:color(rgb),NSParagraphStyleAttributeName:p};
 NSString *str=string(s);NSStringDrawingOptions opts=NSStringDrawingUsesLineFragmentOrigin|NSStringDrawingUsesFontLeading;
 CGFloat h=ceil([str boundingRectWithSize:NSMakeSize(b.w,9999) options:opts attributes:attrs].size.height);
 if(b.h>0){NSRect r=NSMakeRect(b.x,b.y+(wrap?0:MAX(0,(b.h-h)/2)),b.w,MAX(h,b.h));
  [str drawWithRect:r options:opts attributes:attrs];}
 return (int)h;
}
@interface DateInput : NSTextField
@end
@implementation DateInput
-(BOOL)isFlipped{return YES;}
-(void)drawRect:(NSRect)r{
 if(self.currentEditor){[super drawRect:r];return;}
 BOOL dark=[[self.effectiveAppearance bestMatchFromAppearancesWithNames:@[NSAppearanceNameAqua,NSAppearanceNameDarkAqua]] isEqual:NSAppearanceNameDarkAqua];
 Canvas canvas={0};type(&canvas,box(0,0,306,32),self.stringValue.UTF8String,21,true,palette(dark).ink,CENTER,false);
}
@end
#include "mac_feeds.h"
#include "planner.h"
#include "planner_actions.h"
#include "mac_planner.h"
@class RoozPod;
@interface Sheet : NSView
@property(nonatomic,weak) RoozPod *controller;
@property(nonatomic) int page;
@end
@interface Window : NSWindow
@end
@implementation Window
-(BOOL)canBecomeKeyWindow{return YES;}
@end
@interface Hit : NSButton
@end
@implementation Hit
-(void)drawRect:(NSRect)r{
 if(self.window.firstResponder==self && self.window.keyWindow && self.window.firstResponder!=nil){
  [NSColor.keyboardFocusIndicatorColor setStroke];
  [[NSBezierPath bezierPathWithRoundedRect:NSInsetRect(self.bounds,2,2) xRadius:7 yRadius:7] stroke];
 }
}
@end
@interface RoozPod : NSObject <NSApplicationDelegate,NSTextFieldDelegate,NSMenuDelegate>{
 NSStatusItem *item; NSPanel *hover; NSTextField *input;
 NSWindow *board,*settings,*converter,*feeds,*eventList; NSTextView *feedInput,*eventText; NSMenu *menu;NSMutableArray<Hit *> *switches;
 unsigned mask;int lastDay,source;BOOL lastDark,menuOpen;char snapshot[RP_TEXT];
}
-(void)paint:(Sheet *)view;
@end
@implementation Sheet
-(BOOL)acceptsFirstResponder{return YES;}
-(BOOL)isFlipped{return YES;}
-(void)drawRect:(NSRect)rect{[self.controller paint:self];}
-(BOOL)mouseDownCanMoveWindow{return YES;}
-(void)mouseDown:(NSEvent*)e{if(self.page && [self convertPoint:e.locationInWindow fromView:nil].y<86)[self.window performWindowDragWithEvent:e];}
-(void)cancelOperation:(id)sender{[self.window close];}
@end
@implementation RoozPod
-(void)applyAppearance{
 NSApp.appearance=planner.appearance?[NSAppearance appearanceNamed:planner.appearance==1?NSAppearanceNameAqua:NSAppearanceNameDarkAqua]:nil;
}
-(void)statusClick:(id)sender{
 [self hideHover];
 if(NSApp.currentEvent.type==NSEventTypeRightMouseUp || (NSApp.currentEvent.modifierFlags&NSEventModifierFlagControl)){
  [menu popUpMenuPositioningItem:nil atLocation:NSMakePoint(0,-3) inView:item.button];return;
 }
 [self openBoard:MONTH];
}
-(void)openBoard:(int)page{
 set_page(page);
 if(!board){board=[[NSWindow alloc] initWithContentRect:NSMakeRect(0,0,WIDTH,660) styleMask:NSWindowStyleMaskTitled|NSWindowStyleMaskClosable backing:NSBackingStoreBuffered defer:NO];board.title=@"روزپاد";board.releasedWhenClosed=NO;
  Sheet *sheet=[self sheet:5 height:660];board.contentView=sheet;[board center];}
 [self layoutBoard];[NSApp activateIgnoringOtherApps:YES];[board makeKeyAndOrderFront:nil];
}
-(void)layoutBoard{
 for(NSView *v in board.contentView.subviews.copy)[v removeFromSuperview];
 planner_layout(mask);
 for(int i=0;i<planner.count;i++){Part *a=&planner.parts[i];NSRect b=frame(a->bounds);
  if(a->kind==BUTTON){Hit *hit=[[Hit alloc] initWithFrame:b];hit.bordered=NO;hit.title=@"";hit.tag=a->id;[hit setAccessibilityLabel:a->id==PREFS?@"تنظیمات":string(a->text)];hit.target=self;hit.action=@selector(boardAction:);[board.contentView addSubview:hit];}
  if(a->kind==EDIT){NSTextField *field=[[NSTextField alloc] initWithFrame:b];field.tag=100+a->id;field.font=face(15,NO);field.alignment=NSTextAlignmentRight;field.stringValue=string(a->id==TITLE_INPUT?draft_title:a->id==CLOCK_INPUT?draft_clock:a->text);[field setAccessibilityLabel:a->id==QUERY?@"جست‌وجو":a->id==CLOCK_INPUT?@"ساعت":@"عنوان"];[board.contentView addSubview:field];}
  if(a->kind==OUTPUT){NSScrollView *sc=[[NSScrollView alloc] initWithFrame:b];sc.hasVerticalScroller=YES;NSTextView *txt=[[NSTextView alloc] initWithFrame:NSMakeRect(0,0,b.size.width,b.size.height)];txt.editable=NO;txt.verticallyResizable=YES;txt.textContainer.widthTracksTextView=YES;txt.autoresizingMask=NSViewWidthSizable;txt.font=face(15,NO);txt.string=string(planner.result);txt.alignment=NSTextAlignmentRight;txt.baseWritingDirection=NSWritingDirectionRightToLeft;sc.documentView=txt;[board.contentView addSubview:sc];}
 }[board.contentView setNeedsDisplay:YES];
}
-(void)boardAction:(Hit *)hit{
 for(NSView *view in board.contentView.subviews)if([view isKindOfClass:NSTextField.class]){
  NSTextField *f=(NSTextField*)view;const char *s=f.stringValue.UTF8String;
  if(f.tag==100+QUERY)snprintf(planner.query,sizeof(planner.query),"%s",strlen(s)<sizeof(planner.query)?s:"");
  if(f.tag==100+TITLE_INPUT)snprintf(draft_title,sizeof(draft_title),"%s",strlen(s)<sizeof(draft_title)?s:"");
  if(f.tag==100+CLOCK_INPUT)snprintf(draft_clock,sizeof(draft_clock),"%s",strlen(s)<sizeof(draft_clock)?s:"");
 }
 planner_action(desktop,(int)hit.tag,mask);[self applyAppearance];[self layoutBoard];[self refresh:YES];
}
-(void)general:(id)sender{[self openBoard:GENERAL];}
-(void)openLegacy:(int)action{
 if(action==CONVERT_BTN){[self openConverter:nil];return;}
 settings_tab=action==EVENT_BTN;[settings close];settings=nil;[self openSettings:nil];
}
-(Sheet *)sheet:(int)page height:(int)height{
 Sheet *s=[[Sheet alloc] initWithFrame:NSMakeRect(0,0,WIDTH,height)];s.controller=self;s.page=page;
 s.wantsLayer=YES;s.layer.cornerRadius=16;s.layer.masksToBounds=YES;return s;
}
-(void)paint:(Sheet*)s{
 Canvas canvas={0};Palette p=palette([[s.effectiveAppearance bestMatchFromAppearancesWithNames:@[NSAppearanceNameAqua,NSAppearanceNameDarkAqua]] isEqual:NSAppearanceNameDarkAqua]);
 if(s.page==5)planner_paint(&canvas,p);
 if(s.page==FEEDS)feed_page(&canvas,p);
 if(s.page==HOVER)hover_page(&canvas,snapshot,p,true);
 if(s.page==SETTINGS)settings_page(&canvas,mask,p);
 if(s.page==CONVERTER){input.textColor=color(p.ink);converter_page(&canvas,source,input.stringValue.UTF8String,p);}
}
-(void)applicationDidFinishLaunching:(NSNotification *)note{
 for(NSString *name in @[@"Vazirmatn-Regular",@"Vazirmatn-Bold"]){
  NSURL *url=[[NSBundle mainBundle] URLForResource:name withExtension:@"ttf"];
  if(url)CTFontManagerRegisterFontsForURL((__bridge CFURLRef)url,kCTFontManagerScopeProcess,NULL);
 }
 NSURL *atlasURL=[NSBundle.mainBundle URLForResource:@"type" withExtension:@"bin"];if(atlasURL)load_atlas(fopen(atlasURL.fileSystemRepresentation,"rb"));
 NSUserDefaults *prefs=NSUserDefaults.standardUserDefaults;
 mask=[prefs objectForKey:@"display4"]?((unsigned)[prefs integerForKey:@"display4"]&PREF_MASK):([prefs objectForKey:@"display"]?((unsigned)[prefs integerForKey:@"display"]&255)|1792:ALL_OPTIONS);
 restore_plan();[self applyAppearance];display_preferences(mask);restore_links();
 item=[NSStatusBar.systemStatusBar statusItemWithLength:27];
 NSStatusBarButton *button=item.button;
 [button setAccessibilityLabel:@"روزپاد"];
 [button addTrackingArea:[[NSTrackingArea alloc] initWithRect:NSZeroRect options:NSTrackingInVisibleRect|NSTrackingActiveAlways|NSTrackingMouseEnteredAndExited owner:self userInfo:nil]];
 menu=[[NSMenu alloc] initWithTitle:@"روزپاد"];menu.delegate=self;
 for(NSArray *pair in @[@[@"⚙ تنظیمات عمومی",@"general:"],@[@"تبدیل تاریخ",@"openConverter:"],@[@"تنظیمات",@"openSettings:"],@[@"رویدادهای امروز",@"openEvents:"],@[@"خروج از روزپاد",@"quit:"]]){
  NSMenuItem *entry=[menu addItemWithTitle:pair[0] action:NSSelectorFromString(pair[1]) keyEquivalent:@""];entry.target=self;entry.attributedTitle=[[NSAttributedString alloc] initWithString:pair[0] attributes:@{NSFontAttributeName:face(15,NO)}];
 }
 button.target=self;button.action=@selector(statusClick:);[button sendActionOn:NSEventMaskLeftMouseUp|NSEventMaskRightMouseUp];
 hover=[[NSPanel alloc] initWithContentRect:NSMakeRect(0,0,WIDTH,100) styleMask:NSWindowStyleMaskBorderless|NSWindowStyleMaskNonactivatingPanel backing:NSBackingStoreBuffered defer:NO];
 hover.level=NSPopUpMenuWindowLevel;hover.opaque=NO;hover.backgroundColor=NSColor.clearColor;
 hover.hasShadow=YES;hover.ignoresMouseEvents=YES;hover.collectionBehavior=NSWindowCollectionBehaviorCanJoinAllSpaces|NSWindowCollectionBehaviorFullScreenAuxiliary;
 hover.contentView=[self sheet:HOVER height:100];
 [self refresh:YES];[NSTimer scheduledTimerWithTimeInterval:8 repeats:YES block:^(NSTimer *t){[self refresh:NO];}];
}
-(void)refresh:(BOOL)force{
 BOOL dark=[[item.button.effectiveAppearance bestMatchFromAppearancesWithNames:@[NSAppearanceNameAqua,NSAppearanceNameDarkAqua]] isEqual:NSAppearanceNameDarkAqua];
 int j=today();FeedJob *job=begin_feed(mask,j);if(job){
  [settings.contentView setNeedsDisplay:YES];dispatch_async(dispatch_get_global_queue(QOS_CLASS_UTILITY,0),^{fetch_job(job);dispatch_async(dispatch_get_main_queue(),^{finish_feed(job);[self refresh:YES];});});}
 planner_tick(desktop,mask,time(NULL));static time_t last_minute;time_t minute=time(NULL)/60;
 if(!force && lastDay==j && dark==lastDark && minute==last_minute)return;last_minute=minute;lastDay=j;lastDark=dark;
 int day=from_day(PERSIAN,j).d ?: 1;
 NSString *file=[NSString stringWithFormat:@"%d-%d",dark,day];NSURL *url=[[NSBundle mainBundle] URLForResource:file withExtension:@"png" subdirectory:@"icons"];
 NSImage *img=[[NSImage alloc] initWithContentsOfURL:url];img.size=NSMakeSize(18,18);item.button.image=img;
 display_preferences(mask);day_snapshot(mask,snapshot);if(eventText)eventText.string=string(snapshot);
 for(NSWindow *w in @[hover,settings?:hover,converter?:hover])[w.contentView setNeedsDisplay:YES];
 if(hover.visible)[self showHover];
}
-(void)showHover{
 if(menuOpen)return;Canvas c={0};int h=hover_page(&c,snapshot,palette(lastDark),false);
 NSStatusBarButton *b=item.button;NSRect anchor=[b.window convertRectToScreen:[b convertRect:b.bounds toView:nil]];
 NSRect screen=b.window.screen.frame;CGFloat x=MIN(MAX(NSMidX(anchor)-WIDTH/2,NSMinX(screen)+4),NSMaxX(screen)-WIDTH-4);
 [hover setFrame:NSMakeRect(x,NSMinY(anchor)-h-5,WIDTH,h) display:YES];[hover orderFrontRegardless];
}
-(void)mouseEntered:(NSEvent *)e{[NSObject cancelPreviousPerformRequestsWithTarget:self selector:@selector(showHover) object:nil];[self performSelector:@selector(showHover) withObject:nil afterDelay:.25];}
-(void)hideHover{[NSObject cancelPreviousPerformRequestsWithTarget:self selector:@selector(showHover) object:nil];[hover orderOut:nil];}
-(void)mouseExited:(NSEvent *)e{[self hideHover];}
-(void)menuWillOpen:(NSMenu *)m{menuOpen=YES;[self hideHover];}
-(void)menuDidClose:(NSMenu *)m{menuOpen=NO;}
-(NSWindow *)window:(int)page{
 int height=page==FEEDS?375:page==SETTINGS?SETTINGS_H:CONVERTER_H;
 Window *w=[[Window alloc] initWithContentRect:NSMakeRect(0,0,WIDTH,height) styleMask:NSWindowStyleMaskBorderless backing:NSBackingStoreBuffered defer:NO];
 w.title=page==FEEDS?@"تقویم‌های شخصی":page==SETTINGS?@"تنظیمات روزپاد":@"تبدیل تاریخ";w.releasedWhenClosed=NO;
 w.backgroundColor=NSColor.clearColor;w.opaque=NO;w.hasShadow=YES;w.contentView=[self sheet:page height:height];
 [self add:CLOSE to:w page:page title:@"بستن"];[w center];return w;
}
-(Hit *)add:(int)action to:(NSWindow*)w page:(int)page title:(NSString*)title{
 Hit *b=[[Hit alloc] initWithFrame:frame(action_box(page,action))];b.bordered=NO;b.title=@"";b.tag=action;
 [b setAccessibilityLabel:title];b.toolTip=nil;b.target=self;b.action=@selector(pressed:);[w.contentView addSubview:b];return b;
}
-(void)pressed:(Hit *)b{
 if(b.tag==CLOSE){[b.window close];return;}
 if(b.tag==TAB_CAL||b.tag==TAB_EVENTS){settings_tab=(b.tag==TAB_EVENTS);[settings close];settings=nil;[self openSettings:nil];return;}
 if(b.tag==SOURCES){[NSWorkspace.sharedWorkspace openURL:[NSURL URLWithString:@"https://github.com/da3m0nz/RoozPod/blob/main/SOURCES.md"]];return;}
 if(b.tag==CONNECT){[self openFeeds];return;}
 if(b.tag==SAVE_FEEDS){FeedList list;NSString *links=feedInput.string;
  if(!parse_feeds(links.UTF8String,&list)||!store_links(links)){NSAlert *a=[NSAlert new];a.messageText=@"ذخیره انجام نشد";a.informativeText=@"تا پنج نشانی HTTPS معتبر، هر کدام در یک سطر وارد کنید و دسترسی به دسته‌کلید مک را بررسی کنید.";[a runModal];return;}
  use_feeds(&list);[feeds close];[self refresh:YES];return;}
 if(b.tag>=SOURCE){[self setSource:(int)b.tag-SOURCE];return;}
 mask^=1u<<b.tag;[NSUserDefaults.standardUserDefaults setInteger:mask forKey:@"display4"];[self sync];[self refresh:YES];
}
-(void)sync{
 for(Hit *b in switches){b.enabled=!is_category((int)b.tag)||(mask&8);[b setAccessibilityValue:@((mask>>b.tag)&1)];}
}
-(void)openSettings:(id)sender{
 if(!settings){settings=[self window:SETTINGS];switches=[NSMutableArray new];
  [self add:TAB_CAL to:settings page:SETTINGS title:@"تقویم‌ها"];[self add:TAB_EVENTS to:settings page:SETTINGS title:@"رویدادها"];
  if(settings_tab){[self add:CONNECT to:settings page:SETTINGS title:@"اتصال تقویم شخصی"];[self add:SOURCES to:settings page:SETTINGS title:@"منابع رویدادها"];}
  for(int k=0;k<option_count();k++){int i=option_at(k);
   Hit *b=[self add:i to:settings page:SETTINGS title:string(setting_names[i])];[b setAccessibilityRole:NSAccessibilityCheckBoxRole];[switches addObject:b];
  }}
 [self sync];[NSApp activateIgnoringOtherApps:YES];[settings makeKeyAndOrderFront:nil];
}
-(void)openFeeds{
 if(!feeds){feeds=[self window:FEEDS];NSScrollView *scroll=[[NSScrollView alloc] initWithFrame:NSMakeRect(28,168,324,99)];scroll.hasVerticalScroller=YES;
  feedInput=[[NSTextView alloc] initWithFrame:scroll.bounds];feedInput.richText=NO;feedInput.automaticQuoteSubstitutionEnabled=NO;feedInput.font=face(14,NO);[feedInput setAccessibilityLabel:@"نشانی تقویم‌ها"];scroll.documentView=feedInput;[feeds.contentView addSubview:scroll];[self add:SAVE_FEEDS to:feeds page:FEEDS title:@"ذخیره و همگام‌سازی"];}
 NSMutableArray *urls=[NSMutableArray new];for(int i=0;i<saved_feeds.n;i++)[urls addObject:string(saved_feeds.url[i])];feedInput.string=[urls componentsJoinedByString:@"\n"];
 [NSApp activateIgnoringOtherApps:YES];[feeds makeKeyAndOrderFront:nil];
}
-(void)openEvents:(id)sender{
 if(!eventList){eventList=[[NSWindow alloc] initWithContentRect:NSMakeRect(0,0,400,450) styleMask:NSWindowStyleMaskTitled|NSWindowStyleMaskClosable|NSWindowStyleMaskResizable backing:NSBackingStoreBuffered defer:NO];eventList.releasedWhenClosed=NO;eventList.title=@"رویدادهای امروز";
  NSScrollView *scroll=[[NSScrollView alloc] initWithFrame:eventList.contentView.bounds];scroll.autoresizingMask=NSViewWidthSizable|NSViewHeightSizable;scroll.hasVerticalScroller=YES;
  eventText=[[NSTextView alloc] initWithFrame:scroll.bounds];eventText.editable=NO;eventText.font=face(16,NO);eventText.alignment=NSTextAlignmentRight;eventText.baseWritingDirection=NSWritingDirectionRightToLeft;eventText.textContainerInset=NSMakeSize(16,16);scroll.documentView=eventText;[eventList.contentView addSubview:scroll];[eventList center];}
 eventText.string=string(snapshot);[NSApp activateIgnoringOtherApps:YES];[eventList makeKeyAndOrderFront:nil];
}
-(void)setSource:(int)cal{
 int j=parse_date(source,input.stringValue.UTF8String);source=cal;char number[32];numeric_date(cal,j?j:today(),number);
 input.stringValue=string(number);[converter.contentView setNeedsDisplay:YES];
}
-(void)openConverter:(id)sender{
 if(!converter){converter=[self window:CONVERTER];
  for(int i=0;i<3;i++)[self add:SOURCE+i to:converter page:CONVERTER title:string(calnames[i])];
  input=[[DateInput alloc] initWithFrame:NSMakeRect(37,217,306,32)];input.bordered=NO;input.drawsBackground=NO;
  input.font=face(21,YES);input.alignment=NSTextAlignmentCenter;input.baseWritingDirection=NSWritingDirectionLeftToRight;
  input.focusRingType=NSFocusRingTypeNone;[input setAccessibilityLabel:@"سال / ماه / روز"];
  input.delegate=self;[converter.contentView addSubview:input];[self setSource:PERSIAN];
 }
 [NSApp activateIgnoringOtherApps:YES];[converter makeKeyAndOrderFront:nil];[converter makeFirstResponder:converter.contentView];
}
-(void)controlTextDidChange:(NSNotification*)n{[converter.contentView setNeedsDisplay:YES];}
-(void)quit:(id)sender{[NSApp terminate:nil];}
@end
static void open_legacy(int id){[(RoozPod*)NSApp.delegate openLegacy:id];}
int main(void){@autoreleasepool{NSApplication *app=[NSApplication sharedApplication];__attribute__((objc_precise_lifetime)) RoozPod *delegate=[RoozPod new];app.delegate=delegate;[app setActivationPolicy:NSApplicationActivationPolicyAccessory];[app run];(void)delegate;}return 0;}
