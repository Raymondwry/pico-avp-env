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
static int fd=-1,diag=-1;
#include "scan.h"
@protocol UIApplicationDelegate
@end
@protocol UIWindowSceneDelegate
@end
@interface LaunchApp:NSObject <UIApplicationDelegate>
@end
@implementation LaunchApp
-(signed char)application:(id)application didFinishLaunchingWithOptions:(id)opts {
 if(fd>=0)report(diag,"launch\n");
 return 1;
}
@end
extern int open(const char*,int,...), *__error(void);
extern long read(int,void*,unsigned long);
extern long long lseek(int,long long,int);
#define ROOT "/private/var/MobileAsset/AssetsV2/com_apple_MobileAsset_SystemEnvironmentAsset"
static int channel(int low){
 int s=socket(2,1,0);unsigned char a[16]={16,2,113,low,127,0,0,1};
 if(connect(s,a,16)){close(s);return -1;}return s;
}
static void crash(int sig){
 char msg[]="signal 00\n";msg[7]+=sig/10;msg[8]+=sig%10;
 write(diag,msg,10);signal(sig,SIG_DFL);
}
@interface Fault:NSObject
-(id)name;
-(id)reason;
@end
extern void NSSetUncaughtExceptionHandler(void(*)(Fault*));
static void exception(Fault *e){report(diag,"exception %s %s\n",[[e name] UTF8String],[[e reason] UTF8String]);}
static char buf[262144];
static int walk(const char *path,int depth){
 DIR *d=opendir(path);
 if(!d){report(diag,"directory error %d %s\n",*__error(),path);return 1;}
 struct dirent *e;int ok=1;
 while(ok&&(e=readdir(d))){
 if(e->d_name[0]=='.')continue;
 char p[1024];struct stat st;
 if(snprintf(p,sizeof p,"%s/%s",path,e->d_name)>=sizeof p||lstat(p,&st)){report(diag,"stat error %s\n",path);continue;}
 if(S_ISDIR(st.st_mode)){if(depth<30)ok=walk(p,depth+1);continue;}
 if(!S_ISREG(st.st_mode))continue;
 int f=open(p,0);
 if(f<0){report(diag,"open error %d %s\n",*__error(),p);continue;}
 long long n=st.st_size,off=0;
 report(fd,"%lld\t%s\n",n,p+sizeof(ROOT));
 int got=0;
 while(got<8){long k=read(fd,((char*)&off)+got,8-got);if(k<=0){ok=0;break;}got+=k;}
 if(off<0||off>n||lseek(f,off,0)!=off)ok=0;
 while(ok&&off<n){
 long k=read(f,buf,n-off>sizeof buf?sizeof buf:n-off);
 if(k<=0){report(diag,"read error %d %s\n",*__error(),p);ok=0;break;}
 for(long i=0;i<k;){long j=write(fd,buf+i,k-i);if(j<=0){ok=0;break;}i+=j;}
 off+=k;
 }
 close(f);
 }
 closedir(d);return ok;
}
@interface SceneApp:NSObject <UIWindowSceneDelegate>
@end
@implementation SceneApp
-(void)scene:(id)s willConnectToSession:(id)session options:(id)opts {
 report(diag,"scene connected\n");
}
-(void)scan:(id)o {
 fd=channel(53);
 if(fd<0){report(diag,"data connection failed\n");return;}
 report(fd,"EnvExport1\n");
 if(walk(ROOT,0)){report(fd,"DONE\n");report(diag,"scan ended\n");}
 else report(diag,"interrupted\n");
 close(fd);
}
@end
extern int UIApplicationMain(int,char**,id,id);
int main(int argc,char **argv){@autoreleasepool{
 signal(SIGPIPE,SIG_IGN);
 diag=channel(54);
 report(diag,"EnvExport 1\n");
 NSSetUncaughtExceptionHandler(exception);
 signal(SIGABRT,crash);signal(SIGSEGV,crash);signal(SIGBUS,crash);signal(SIGILL,crash);signal(SIGTRAP,crash);
 [NSThread detachNewThreadSelector:@selector(scan:) toTarget:[SceneApp new] withObject:0];
 return UIApplicationMain(argc,argv,0,@"LaunchApp");
}}
