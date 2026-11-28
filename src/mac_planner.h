static NSURL *login_file(void){
 NSURL *lib=[[NSFileManager.defaultManager URLsForDirectory:NSLibraryDirectory inDomains:NSUserDomainMask] firstObject];
 return [[lib URLByAppendingPathComponent:@"LaunchAgents"] URLByAppendingPathComponent:@"io.github.da3m0nz.RoozPod.plist"];
}
static int startup(int enable){
 NSURL *url=login_file();NSFileManager *fm=NSFileManager.defaultManager;
 if(!enable)return [fm removeItemAtURL:url error:nil];
 if(![fm createDirectoryAtURL:[url URLByDeletingLastPathComponent] withIntermediateDirectories:YES attributes:nil error:nil])return 0;
 NSDictionary *job=@{@"Label":@"io.github.da3m0nz.RoozPod",@"ProgramArguments":@[NSBundle.mainBundle.executablePath],@"RunAtLoad":@YES};
 return [job writeToURL:url atomically:YES];
}
static int save_plan(void){
 NSUserDefaults *d=NSUserDefaults.standardUserDefaults;[d setInteger:planner.appearance forKey:@"appearance"];[d setBool:planner.alert forKey:@"meetingAlert"];
 [d setObject:[NSData dataWithBytes:reminders length:sizeof(reminders)] forKey:@"localReminders"];return [d synchronize];
}
static void restore_plan(void){
 NSUserDefaults *d=NSUserDefaults.standardUserDefaults;planner.appearance=(int)MAX(0,[d integerForKey:@"appearance"])%3;planner.alert=[d boolForKey:@"meetingAlert"];planner.login=[NSFileManager.defaultManager fileExistsAtPath:login_file().path];
 NSData *data=[d dataForKey:@"localReminders"];if(data.length==sizeof(reminders))memcpy(reminders,data.bytes,sizeof(reminders));
}
static int clipboard_text(const char *s){NSPasteboard *pb=NSPasteboard.generalPasteboard;[pb clearContents];return [pb setString:string(s) forType:NSPasteboardTypeString];}
static void notify_plan(const char *s){
 NSPanel *banner=[[NSPanel alloc] initWithContentRect:NSMakeRect(0,0,345,77) styleMask:NSWindowStyleMaskBorderless|NSWindowStyleMaskNonactivatingPanel backing:NSBackingStoreBuffered defer:NO];
 banner.level=NSFloatingWindowLevel;banner.hasShadow=YES;banner.releasedWhenClosed=NO;
 NSTextField *line=[NSTextField wrappingLabelWithString:string(s)];line.font=face(15,YES);line.alignment=NSTextAlignmentRight;line.frame=NSMakeRect(14,9,317,54);[banner.contentView addSubview:line];NSRect screen=NSScreen.mainScreen.visibleFrame;[banner setFrameTopLeftPoint:NSMakePoint(NSMaxX(screen)-359,NSMaxY(screen)-14)];[banner orderFrontRegardless];
 dispatch_after(dispatch_time(DISPATCH_TIME_NOW,8*NSEC_PER_SEC),dispatch_get_main_queue(),^{[banner close];});
}
static void open_legacy(int id);
static Platform desktop={save_plan,startup,clipboard_text,open_legacy,notify_plan};
