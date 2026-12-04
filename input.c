/* Single, targeted X11 control. No hooks, key logging, or seat-wide devices. */
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/extensions/XTest.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int num(const char *p, int base, unsigned long max, unsigned long *v) {
    char *end;
    if (!*p || *p=='-' || *p=='+' || *p==' ') return 0;
    errno=0;
    *v=strtoul(p,&end,base);
    return !errno && !*end && *v<=max;
}
static int check(Display *d, Window w, const char *klass) {
    Window focus;
    int revert;
    XClassHint hint={0};
    XWindowAttributes attr;
    XGetInputFocus(d,&focus,&revert);
    if (focus!=w || !XGetWindowAttributes(d,w,&attr) || attr.map_state!=IsViewable ||
        !XGetClassHint(d,w,&hint)) return 0;
    int ok=hint.res_class && !strcmp(hint.res_class,klass);
    if (hint.res_name) XFree(hint.res_name);
    if (hint.res_class) XFree(hint.res_class);
    return ok;
}
int main(int argc, char **argv) {
    unsigned long id,x=0,y=0,b=0;
    int clicking=argc==8 && !strcmp(argv[1],"click");
    if ((!clicking && (argc!=5 || strcmp(argv[1],"check"))) ||
        !argv[2][0] || strncmp(argv[3],"0x",2) || !num(argv[3],16,0xffffffffUL,&id) || !id ||
        !argv[4][0] || (clicking && (!num(argv[5],10,32767,&x) ||
        !num(argv[6],10,32767,&y) || !num(argv[7],10,3,&b) || !b))) {
        fputs("Usage: wine-game-x11 check DISPLAY XID WM_CLASS\n"
              "       wine-game-x11 click DISPLAY XID WM_CLASS X Y BUTTON\n",stderr);
        return 2;
    }
    Display *d=XOpenDisplay(argv[2]);
    if (!d) { fputs("Cannot open the requested X display.\n",stderr); return 1; }
    int ok=check(d,id,argv[4]);
    if (ok && clicking) {
        Window r=DefaultRootWindow(d), child;
        int px,py,cx,cy, width=DisplayWidth(d,DefaultScreen(d)), height=DisplayHeight(d,DefaultScreen(d));
        ok=XTranslateCoordinates(d,id,r,(int)x,(int)y,&px,&py,&child) &&
           px>=0 && py>=0 && px<width && py<height &&
           XTranslateCoordinates(d,r,r,px,py,&cx,&cy,&child) && child==id &&
           check(d,id,argv[4]);
        if (ok) {
            ok=XTestFakeMotionEvent(d,DefaultScreen(d),px,py,CurrentTime);
            XSync(d,False);
            if (ok && check(d,id,argv[4])) {
                ok=XTestFakeButtonEvent(d,(unsigned)b,True,CurrentTime);
                int release=XTestFakeButtonEvent(d,(unsigned)b,False,CurrentTime);
                ok=ok && release;
            } else ok=0;
        }
    }
    XSync(d,False);
    XCloseDisplay(d);
    if (!ok) fputs("Target window, focus, or coordinates did not pass the check.\n",stderr);
    return !ok;
}
