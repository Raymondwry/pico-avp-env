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
@protocol UIApplicationDelegate
@end
@protocol UIWindowSceneDelegate
@end
@interface LaunchApp:NSObject <UIApplicationDelegate>
@end
@implementation LaunchApp
-(signed char)application:(id)application didFinishLaunchingWithOptions:(id)opts {
 if(fd>=0)dprintf(fd,"launch\n");
 return 1;
}
@end
@interface SceneApp:NSObject <UIWindowSceneDelegate>
@property(strong) UIWindow *window;
@end
@implementation SceneApp
-(void)scene:(id)s willConnectToSession:(id)session options:(id)opts {
 if(fd>=0)dprintf(fd,"scene\n");
 self.window=[[UIWindow alloc]initWithWindowScene:s];
 UIViewController *vc=[UIViewController new];
 UILabel *l=[UILabel new]; [l setNumberOfLines:0];
 [l setText:fd<0?@"USB unavailable":@"Scenery 1.1 • USB inventory\nScanning readable system environments…"];
 [vc setView:l]; [self.window setRootViewController:vc]; [self.window makeKeyAndVisible];
 [NSThread detachNewThreadSelector:@selector(scan:) toTarget:self withObject:0];
}
-(void)scan:(id)o { @autoreleasepool {
 if(fd<0)return;
 id roots[]={@"/System/Library",@"/private/var/MobileAsset/AssetsV2",@"/private/var/MobileAsset/Assets",@"/Applications"};
 for(int i=0;i<4;i++){
 id it=[[NSFileManager defaultManager] enumeratorAtPath:roots[i]];
 id rel; int count=0;
 while((rel=[it nextObject])) @autoreleasepool {
 count++;
 __attribute__((objc_precise_lifetime)) id full=[roots[i] stringByAppendingPathComponent:rel]; const char *p=[full UTF8String];
 unsigned long long size=[[it fileAttributes] fileSize];
 if(strcasestr(p,"environment")||strcasestr(p,"immersive")||strcasestr(p,"panorama")||strcasestr(p,"mountain")||strcasestr(p,"haleakala")||strcasestr(p,"yosemite")||size>50000000)
 dprintf(fd,"%llu\t%s\n",size,p);
 }
 dprintf(fd,"count=%d %s\n",count,[roots[i] UTF8String]);
 }
 dprintf(fd,"done\n");close(fd);fd=-1;
}}
@end
extern int UIApplicationMain(int,char**,id,id);
int main(int argc,char **argv){@autoreleasepool{ fd=socket(2,1,0);
 unsigned char addr[16]={16,2,0x71,0x33,127,0,0,1};
 if(connect(fd,addr,16)){close(fd);fd=-1;}
 if(fd>=0)dprintf(fd,"Scenery 2\n");
return UIApplicationMain(argc,argv,0,@"LaunchApp");}}
