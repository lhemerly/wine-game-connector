#define _POSIX_C_SOURCE 200809L
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
#include <stdio.h>
#include <time.h>
int main(void) {
  Display *d=XOpenDisplay(NULL);
  if(!d) return 1;
  Window w=XCreateSimpleWindow(d,DefaultRootWindow(d),0,0,960,540,0,0,0);
  XClassHint h={.res_name="connector-fixture",.res_class="ConnectorFixture"};
  XSetClassHint(d,w,&h); XStoreName(d,w,"Wine connector smoke test");
  XSelectInput(d,w,ExposureMask|ButtonPressMask|ButtonReleaseMask|KeyPressMask|KeyReleaseMask);
  XMapRaised(d,w); XSync(d,0); printf("READY %s 0x%lx\n",DisplayString(d),w); fflush(stdout);
  GC gc=DefaultGC(d,0);
  for(unsigned i=0;i<2400;i++){
    while(XPending(d)){
      XEvent e; XNextEvent(d,&e);
      if(e.type==ButtonPress || e.type==ButtonRelease) {
        printf("EVENT %d %u %d %d\n",e.type,e.xbutton.button,e.xbutton.x,e.xbutton.y); fflush(stdout);
      } else if(e.type==KeyPress || e.type==KeyRelease) {
        const char *name=XKeysymToString(XLookupKeysym(&e.xkey,0));
        printf("KEY %s %s\n",e.type==KeyPress?"down":"up",name?name:"unknown"); fflush(stdout);
      }
    }
    XSetForeground(d,gc,0x102051UL);
    XFillRectangle(d,w,gc,0,0,960,540);
    XSetForeground(d,gc,0x20ffa0UL);
    XFillRectangle(d,w,gc,(i*4)%850,200,80,80);
    XFlush(d);
    struct timespec ts={0,16666667}; nanosleep(&ts,NULL);
  }
  XCloseDisplay(d); return 0;
}
