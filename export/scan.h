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
