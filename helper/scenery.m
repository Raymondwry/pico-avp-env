typedef struct {double x,y,w,h;} Rect;
@interface NSObject
+(id)alloc;
+(id)new;
-(id)init;
@end
@interface UIWindow:NSObject
-(id)initWithWindowScene:(id)s;
-(void)setRootViewController:(id)v;
-(void)makeKeyAndVisible;
@end
@interface UIViewController:NSObject
-(void)setView:(id)v;
@end
@interface UILabel:NSObject
-(void)setText:(id)t;
-(void)setNumberOfLines:(int)n;
@end
@interface NSThread:NSObject
+(void)detachNewThreadSelector:(SEL)s toTarget:(id)t withObject:(id)o;
@end
@interface NSFileManager:NSObject
+(id)defaultManager;
-(id)enumeratorAtPath:(id)p;
-(id)nextObject;
-(id)stringByAppendingPathComponent:(id)c;
-(const char*)UTF8String;
-(id)fileAttributes;
-(unsigned long long)fileSize;
@end
extern void NSLog(id,...);
extern int socket(int,int,int), connect(int,void*,unsigned), close(int),dprintf(int,const char*,...),access(const char*,int);
extern char *strcasestr(const char*,const char*);
static int fd=-1;
#include "scan.h"
@protocol UIApplicationDelegate
@end
@protocol UIWindowSceneDelegate
@end
@interface LaunchApp:NSObject <UIApplicationDelegate>
@end
@implementation LaunchApp
-(signed char)application:(id)application didFinishLaunchingWithOptions:(id)opts {
 if(fd>=0)report(fd,"launch\n");
 return 1;
}
@end
@interface SceneApp:NSObject <UIWindowSceneDelegate>
@property(strong) UIWindow *window;
@end
@implementation SceneApp
-(void)scene:(id)s willConnectToSession:(id)session options:(id)opts {
 if(fd>=0)report(fd,"scene\n");
 self.window=[[UIWindow alloc]initWithWindowScene:s];
 UIViewController *vc=[UIViewController new];
 [self.window setRootViewController:vc];
 if(fd>=0)report(fd,"controller ready\n");
 [self.window makeKeyAndVisible];
}
-(void)scan:(id)o {
 if(fd<0)return;
 walk("/System/Library/AssetsV2",0);
 walk("/private/var/MobileAsset/AssetsV2",0);
 walk("/System/Library/PrivateFrameworks",0);
 walk("/Applications",0);
 report(fd,"done %d\n",total);
}
@end
extern int UIApplicationMain(int,char**,id,id);
int main(int argc,char **argv){@autoreleasepool{ fd=socket(2,1,0);
 unsigned char addr[16]={16,2,0x71,0x33,127,0,0,1};
 if(connect(fd,addr,16)){close(fd);fd=-1;}
 signal(SIGPIPE,SIG_IGN);
 if(fd>=0){
 report(fd,"Scenery 3\n");
 DIR *d=opendir("/System/Library");
 if(d){struct dirent *e;while((e=readdir(d)))report(fd,"entry %s\n",e->d_name);closedir(d);}
 report(fd,"starting worker\n");
 [NSThread detachNewThreadSelector:@selector(scan:) toTarget:[SceneApp new] withObject:0];
 }
return UIApplicationMain(argc,argv,0,@"LaunchApp");}}
