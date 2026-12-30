#include <dirent.h>
#include <sys/stat.h>
#include <stdio.h>
#include <string.h>
#include <signal.h>
#include <stdarg.h>
extern long write(int,const void*,unsigned long);
static void report(int sock,const char *fmt,...){
 char buf[1200];va_list args;va_start(args,fmt);
 int n=vsnprintf(buf,sizeof buf,fmt,args);va_end(args);
 if(n>0&&n<sizeof buf)write(sock,buf,n);
}
static int total=0;
static void walk(const char *root,int depth){
 if(depth>30||total>=350000)return;
 DIR *dir=opendir(root);
 if(depth==0)report(fd,"root %s %s\n",root,dir?"open":"unavailable");
 if(!dir)return;
 struct dirent *e;
 while(total<350000 && (e=readdir(dir))){
 if(e->d_name[0]=='.')continue;
 char path[1024];
 if(snprintf(path,sizeof path,"%s/%s",root,e->d_name)>=sizeof path)continue;
 struct stat st;
 if(lstat(path,&st)||S_ISLNK(st.st_mode))continue;
 total++;
 if((depth==0 && S_ISDIR(st.st_mode))||strcasestr(path,"environment")||strcasestr(path,"immersive")||strcasestr(path,"panorama")||strcasestr(path,"haleakala")||strcasestr(path,"yosemite")||st.st_size>50000000)
 report(fd,"%lld\t%s\n",(long long)st.st_size,path);
 if(S_ISDIR(st.st_mode))walk(path,depth+1);
 }
 closedir(dir);
}
