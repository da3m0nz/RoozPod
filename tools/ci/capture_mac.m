/* CI helper, injected into RoozPod: saves the popover of every page as PNG. */
#import <Cocoa/Cocoa.h>
#import <objc/message.h>
static NSArray *names;
static void save(int i){
 id d=NSApp.delegate;NSPopover *pop=[d valueForKey:@"popover"];NSView *v=pop.contentViewController.view;
 NSString *path=[NSString stringWithFormat:@"mac-%@-%@.png",names[i%10],i>=10?@"dark":@"light"];
 NSBitmapImageRep *rep=[v bitmapImageRepForCachingDisplayInRect:v.bounds];[v cacheDisplayInRect:v.bounds toBitmapImageRep:rep];
 [[rep representationUsingType:NSBitmapImageFileTypePNG properties:@{}] writeToFile:path atomically:YES];
}
static void show(int i){
 id d=NSApp.delegate;static const int pages[]={0,1,2,3,4,5,6,8,13,14};   /* 1 «پیش رو», 4 notes, 13 the first-run setup, 14 themes */
 NSApp.appearance=[NSAppearance appearanceNamed:i>=10?NSAppearanceNameDarkAqua:NSAppearanceNameAqua];
 ((void(*)(id,SEL,int))objc_msgSend)(d,NSSelectorFromString(@"openBoard:"),pages[i%10]);
 NSPopover *pop=[d valueForKey:@"popover"];pop.appearance=NSApp.appearance;pop.contentViewController.view.appearance=NSApp.appearance;
 dispatch_after(dispatch_time(DISPATCH_TIME_NOW,NSEC_PER_SEC),dispatch_get_main_queue(),^{save(i);if(i==19)exit(0);show(i+1);});
}
__attribute__((constructor)) static void start(void){
 names=@[@"month",@"upcoming",@"search",@"notes",@"memos",@"convert",@"general",@"events",@"onboard",@"themes"];
 dispatch_after(dispatch_time(DISPATCH_TIME_NOW,3*NSEC_PER_SEC),dispatch_get_main_queue(),^{show(0);});
}
