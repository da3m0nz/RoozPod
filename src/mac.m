#import <Cocoa/Cocoa.h>
#import <CoreText/CoreText.h>
#include "core.h"

static NSString *string(const char *s){return [NSString stringWithUTF8String:s];}
static NSFont *font(CGFloat size){return [NSFont fontWithName:@"Vazirmatn" size:size] ?: [NSFont systemFontOfSize:size];}
static NSTextField *label(NSString *text, NSRect frame){
 NSTextField *v=[NSTextField wrappingLabelWithString:text];v.frame=frame;v.font=font(15);
 v.alignment=NSTextAlignmentRight;v.baseWritingDirection=NSWritingDirectionRightToLeft;return v;
}
@interface RoozPod : NSObject <NSApplicationDelegate,NSTextFieldDelegate,NSMenuDelegate>{
 NSStatusItem *item; NSPanel *hover; NSTextField *hoverLabel,*input,*result;
 NSWindow *settings,*converter; NSPopUpButton *source; NSMutableArray *switches;
 NSMenu *menu; unsigned mask; int lastDay; BOOL lastDark,menuOpen;
}
@end
@implementation RoozPod
-(void)applicationDidFinishLaunching:(NSNotification *)note{
 NSURL *url=[[NSBundle mainBundle] URLForResource:@"Vazirmatn" withExtension:@"ttf"];
 if(url)CTFontManagerRegisterFontsForURL((__bridge CFURLRef)url,kCTFontManagerScopeProcess,NULL);
 NSUserDefaults *prefs=NSUserDefaults.standardUserDefaults;
 [prefs registerDefaults:@{@"display":@255}];mask=(unsigned)[prefs integerForKey:@"display"]&255;
 item=[NSStatusBar.systemStatusBar statusItemWithLength:27];
 NSStatusBarButton *button=item.button;
 [button setAccessibilityLabel:@"روزپاد"];
 [button addTrackingArea:[[NSTrackingArea alloc] initWithRect:NSZeroRect options:NSTrackingInVisibleRect|NSTrackingActiveAlways|NSTrackingMouseEnteredAndExited owner:self userInfo:nil]];
 menu=[[NSMenu alloc] initWithTitle:@"روزپاد"];menu.delegate=self;
 for(NSArray *pair in @[@[@"تبدیل تاریخ",@"openConverter:"],@[@"تنظیمات",@"openSettings:"],@[@"خروج از روزپاد",@"quit:"]]){
  NSMenuItem *entry=[menu addItemWithTitle:pair[0] action:NSSelectorFromString(pair[1]) keyEquivalent:@""];entry.target=self;
 }
 item.menu=menu;
 hover=[[NSPanel alloc] initWithContentRect:NSMakeRect(0,0,340,100) styleMask:NSWindowStyleMaskBorderless|NSWindowStyleMaskNonactivatingPanel backing:NSBackingStoreBuffered defer:NO];
 hover.level=NSPopUpMenuWindowLevel;hover.opaque=NO;hover.backgroundColor=NSColor.clearColor;
 hover.hasShadow=YES;hover.ignoresMouseEvents=YES;hover.collectionBehavior=NSWindowCollectionBehaviorCanJoinAllSpaces|NSWindowCollectionBehaviorFullScreenAuxiliary;
 NSVisualEffectView *bg=[[NSVisualEffectView alloc] initWithFrame:hover.contentView.bounds];
 bg.material=NSVisualEffectMaterialPopover;bg.state=NSVisualEffectStateActive;bg.wantsLayer=YES;bg.layer.cornerRadius=12;bg.layer.masksToBounds=YES;
 hover.contentView=bg;hoverLabel=label(@"",NSMakeRect(14,12,312,76));[bg addSubview:hoverLabel];
 [self refresh:YES];[NSTimer scheduledTimerWithTimeInterval:8 repeats:YES block:^(NSTimer *t){[self refresh:NO];}];
}
-(void)refresh:(BOOL)force{
 BOOL dark=[[item.button.effectiveAppearance bestMatchFromAppearancesWithNames:@[NSAppearanceNameAqua,NSAppearanceNameDarkAqua]] isEqual:NSAppearanceNameDarkAqua];
 int j=today();if(!force && lastDay==j && dark==lastDark)return;lastDay=j;lastDark=dark;
 int day=from_day(PERSIAN,j).d ?: 1;
 NSString *file=[NSString stringWithFormat:@"%d-%d",dark,day];NSURL *url=[[NSBundle mainBundle] URLForResource:file withExtension:@"png" subdirectory:@"icons"];
 NSImage *img=[[NSImage alloc] initWithContentsOfURL:url];img.size=NSMakeSize(18,18);item.button.image=img;
 char out[RP_TEXT];summary(j,mask,out);
 NSMutableAttributedString *styled=[[NSMutableAttributedString alloc] initWithString:string(out)];
 NSMutableParagraphStyle *style=[[NSMutableParagraphStyle alloc] init];style.alignment=NSTextAlignmentRight;style.baseWritingDirection=NSWritingDirectionRightToLeft;style.lineSpacing=3;
 [styled addAttributes:@{NSFontAttributeName:font(15),NSForegroundColorAttributeName:NSColor.labelColor,NSParagraphStyleAttributeName:style} range:NSMakeRange(0,styled.length)];
 NSRange holiday=[styled.string rangeOfString:@"● تعطیل رسمی"];if(holiday.location!=NSNotFound)[styled addAttribute:NSForegroundColorAttributeName value:NSColor.systemRedColor range:holiday];
 hoverLabel.attributedStringValue=styled;if(hover.visible)[self showHover];
}
-(void)showHover{
 if(menuOpen)return;
 NSStatusBarButton *b=item.button;NSRect anchor=[b.window convertRectToScreen:[b convertRect:b.bounds toView:nil]];
 NSRect screen=b.window.screen.frame;
 CGFloat width=340,h=ceil([hoverLabel.cell cellSizeForBounds:NSMakeRect(0,0,width-32,10000)].height)+30;
 CGFloat x=MIN(MAX(NSMidX(anchor)-width/2,NSMinX(screen)+4),NSMaxX(screen)-width-4);
 [hover setFrame:NSMakeRect(x,NSMinY(anchor)-h-5,width,h) display:YES];
 hoverLabel.frame=NSMakeRect(16,15,width-32,h-30);[hover orderFrontRegardless];
}
-(void)mouseEntered:(NSEvent *)e{[NSObject cancelPreviousPerformRequestsWithTarget:self selector:@selector(showHover) object:nil];[self performSelector:@selector(showHover) withObject:nil afterDelay:.25];}
-(void)hideHover{[NSObject cancelPreviousPerformRequestsWithTarget:self selector:@selector(showHover) object:nil];[hover orderOut:nil];}
-(void)mouseExited:(NSEvent *)e{[self hideHover];}
-(void)menuWillOpen:(NSMenu *)m{menuOpen=YES;[self hideHover];}
-(void)menuDidClose:(NSMenu *)m{menuOpen=NO;}
-(NSWindow *)window:(NSString *)title height:(int)h{
 NSWindow *w=[[NSWindow alloc] initWithContentRect:NSMakeRect(0,0,340,h) styleMask:NSWindowStyleMaskTitled|NSWindowStyleMaskClosable backing:NSBackingStoreBuffered defer:NO];
 w.title=title;w.releasedWhenClosed=NO;[w center];return w;
}
-(void)openSettings:(id)sender{
 if(!settings){
  settings=[self window:@"تنظیمات روزپاد" height:350];switches=[NSMutableArray new];
  for(int i=0;i<8;i++){
   int y=308-i*41;[settings.contentView addSubview:label(string(options[i]),NSMakeRect(85,y,232,28))];
   NSSwitch *s=[[NSSwitch alloc] initWithFrame:NSMakeRect(22,y,45,26)];s.tag=i;s.target=self;s.action=@selector(toggle:);s.state=(mask>>i)&1;
   [s setAccessibilityLabel:string(options[i])];[switches addObject:s];[settings.contentView addSubview:s];
  }
 }
 [self enableGroups];[NSApp activateIgnoringOtherApps:YES];[settings makeKeyAndOrderFront:nil];
}
-(void)enableGroups{for(int i=4;i<=6;i++)[(NSSwitch *)switches[i] setEnabled:!!(mask&8)];}
-(void)toggle:(NSSwitch *)s{
 mask^=1u<<s.tag;[NSUserDefaults.standardUserDefaults setInteger:mask forKey:@"display"];[self enableGroups];[self refresh:YES];
}
-(void)openConverter:(id)sender{
 if(!converter){
  converter=[self window:@"تبدیل تاریخ" height:221];
  [converter.contentView addSubview:label(@"تقویم مبدأ",NSMakeRect(183,174,132,25))];
  source=[[NSPopUpButton alloc] initWithFrame:NSMakeRect(20,174,140,28) pullsDown:NO];[source addItemsWithTitles:@[@"شمسی",@"میلادی",@"قمری"]];source.font=font(14);source.target=self;source.action=@selector(calculate:);[converter.contentView addSubview:source];
  [converter.contentView addSubview:label(@"سال / ماه / روز",NSMakeRect(183,124,132,26))];
  input=[[NSTextField alloc] initWithFrame:NSMakeRect(22,124,138,28)];input.font=font(15);input.alignment=NSTextAlignmentCenter;input.baseWritingDirection=NSWritingDirectionLeftToRight;input.delegate=self;
  Date d=from_day(PERSIAN,today());NSString *v=[NSString stringWithFormat:@"%04d/%02d/%02d",d.y,d.m,d.d];
  for(int n=0;n<10;n++){unichar digit=0x6f0+n;v=[v stringByReplacingOccurrencesOfString:[NSString stringWithFormat:@"%d",n] withString:[NSString stringWithCharacters:&digit length:1]];}
  input.stringValue=v;[converter.contentView addSubview:input];
  result=label(@"",NSMakeRect(20,15,295,79));[converter.contentView addSubview:result];[self calculate:nil];
 }
 [NSApp activateIgnoringOtherApps:YES];[converter makeKeyAndOrderFront:nil];
}
-(void)controlTextDidChange:(NSNotification *)n{[self calculate:nil];}
-(void)calculate:(id)sender{char text[RP_TEXT];convert((int)source.indexOfSelectedItem,input.stringValue.UTF8String,text);result.stringValue=string(text);}
-(void)quit:(id)sender{[NSApp terminate:nil];}
@end
int main(void){@autoreleasepool{NSApplication *app=[NSApplication sharedApplication];__attribute__((objc_precise_lifetime)) RoozPod *delegate=[RoozPod new];app.delegate=delegate;[app setActivationPolicy:NSApplicationActivationPolicyAccessory];[app run];(void)delegate;}return 0;}
