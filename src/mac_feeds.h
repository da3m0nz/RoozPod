#import <Security/Security.h>
static NSDictionary *feed_key(void){
 return @{(__bridge id)kSecClass:(__bridge id)kSecClassGenericPassword,(__bridge id)kSecAttrService:@"io.github.da3m0nz.RoozPod.ical",(__bridge id)kSecAttrAccount:@"subscriptions"};
}
static void restore_links(void){
 NSMutableDictionary *q=[feed_key() mutableCopy];q[(__bridge id)kSecReturnData]=@YES;CFTypeRef result=NULL;
 if(SecItemCopyMatching((__bridge CFDictionaryRef)q,&result)==errSecSuccess){
  NSData *data=CFBridgingRelease(result);NSString *s=[[NSString alloc] initWithData:data encoding:NSUTF8StringEncoding];FeedList l;
  if(s&&parse_feeds(s.UTF8String,&l))use_feeds(&l);
 }
}
static BOOL store_links(NSString *s){
 NSDictionary *q=feed_key();if(!s.length){OSStatus v=SecItemDelete((__bridge CFDictionaryRef)q);return v==errSecSuccess||v==errSecItemNotFound;}
 NSDictionary *attrs=@{(__bridge id)kSecValueData:[s dataUsingEncoding:NSUTF8StringEncoding]};
 OSStatus v=SecItemUpdate((__bridge CFDictionaryRef)q,(__bridge CFDictionaryRef)attrs);
 if(v==errSecItemNotFound){NSMutableDictionary *add=[q mutableCopy];[add addEntriesFromDictionary:attrs];v=SecItemAdd((__bridge CFDictionaryRef)add,NULL);}
 return v==errSecSuccess;
}
@interface FeedRedirect : NSObject<NSURLSessionTaskDelegate>
@end
@implementation FeedRedirect
-(void)URLSession:(NSURLSession*)session task:(NSURLSessionTask*)task willPerformHTTPRedirection:(NSHTTPURLResponse*)response newRequest:(NSURLRequest*)request completionHandler:(void(^)(NSURLRequest*))completion{
 completion([request.URL.scheme.lowercaseString isEqual:@"https"]?request:nil);
}
@end
static void fetch_job(FeedJob *j){
 NSURLSessionConfiguration *config=NSURLSessionConfiguration.ephemeralSessionConfiguration;
 config.timeoutIntervalForRequest=15;config.timeoutIntervalForResource=30;config.HTTPCookieStorage=nil;config.URLCredentialStorage=nil;
 NSURLSession *session=[NSURLSession sessionWithConfiguration:config delegate:[FeedRedirect new] delegateQueue:nil];
 for(int i=0;i<j->list.n;i++){@autoreleasepool{
  NSURL *url=[NSURL URLWithString:[NSString stringWithUTF8String:j->list.url[i]]];if(!url)continue;
  dispatch_semaphore_t done=dispatch_semaphore_create(0);
  NSURLSessionDownloadTask *task=[session downloadTaskWithURL:url completionHandler:^(NSURL *file,NSURLResponse *response,NSError *error){
   if(!error && file && [(NSHTTPURLResponse*)response statusCode]==200){
    NSNumber *size=nil;[file getResourceValue:&size forKey:NSURLFileSizeKey error:nil];
    if(size&&size.unsignedLongLongValue<=FEED_LIMIT){
     NSData *body=[NSData dataWithContentsOfURL:file];if(body)j->ok[i]=feed_records(body.bytes,body.length,j->from,j->until,j->rows[i]);
    }
   }dispatch_semaphore_signal(done);
  }];[task resume];dispatch_semaphore_wait(done,DISPATCH_TIME_FOREVER);
 }}[session finishTasksAndInvalidate];
}
