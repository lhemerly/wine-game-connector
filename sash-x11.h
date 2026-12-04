#ifndef WINE_SASH_X11_H
#define WINE_SASH_X11_H
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
#include <X11/extensions/XTest.h>
#include "x11-target.h"

static volatile sig_atomic_t stopping;
static int xerror;
static void stop_action(int sig) { (void)sig; stopping=1; }
static int record_error(Display *d, XErrorEvent *e) { (void)d; (void)e; xerror=1; return 0; }
static int64_t ns_now(void) {
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC,&ts)) return -1;
    return (int64_t)ts.tv_sec*INT64_C(1000000000)+ts.tv_nsec;
}
static int sleep_until(int64_t at) {
    struct timespec ts={(time_t)(at/INT64_C(1000000000)),(long)(at%INT64_C(1000000000))};
    int rc;
    do {
        if (stopping) return 0;
        rc=clock_nanosleep(CLOCK_MONOTONIC,TIMER_ABSTIME,&ts,NULL);
    } while (rc==EINTR);
    return !rc && !stopping;
}
struct binding { unsigned code, xcode; int button; };
static int send_edge(Display *d, struct binding key,int down) {
    return key.button ? XTestFakeButtonEvent(d,key.xcode,down,CurrentTime) :
                        XTestFakeKeyEvent(d,key.xcode,down,CurrentTime);
}
static int dispatch(const char *display,Window win,const char *klass,const struct batch *batch) {
    static const KeySym symbols[]={XK_w,XK_a,XK_s,XK_d,XK_q,XK_e,XK_space,XK_Shift_L,XK_Control_L,
                                   XK_Up,XK_Down,XK_Left,XK_Right,0,0,0};
    _Static_assert(sizeof symbols/sizeof *symbols == KEYS,"key mapping size");
    struct binding bindings[KEYS]={0};
    unsigned held=0;
    struct sigaction sa={.sa_handler=stop_action};
    sigemptyset(&sa.sa_mask);
    if (sigaction(SIGTERM,&sa,NULL) || sigaction(SIGINT,&sa,NULL)) { perror("sigaction"); return 1; }
    Display *d=XOpenDisplay(display);
    if (!d) { fputs("Cannot open target X11 display.\n",stderr); return 1; }
    XSetErrorHandler(record_error);
    int ev,err,major,minor;
    int ok=XTestQueryExtension(d,&ev,&err,&major,&minor) && check(d,win,klass) && !xerror;
    for (unsigned k=0;ok && k<KEYS;k++) {
        bindings[k].code=keys[k].code;
        bindings[k].button=!symbols[k];
        if (!symbols[k]) bindings[k].xcode=keys[k].code==BTN_LEFT?1U:keys[k].code==BTN_RIGHT?3U:2U;
        else bindings[k].xcode=XKeysymToKeycode(d,symbols[k]);
        ok=bindings[k].xcode!=0;
    }
    int64_t start=ns_now();
    if (start<0) ok=0;
    for (unsigned i=0;ok && i<=N;i++) {
        int64_t at=start+TURN_NS*(int64_t)i/N;
        if (!sleep_until(at) || !check(d,win,klass) || xerror || stopping) {ok=0;break;}
        int64_t now=ns_now();
        if (now<at || now-at>25000000) {ok=0;break;}
        int dx=0,dy=0,wheel=0;
        for (unsigned j=0;ok && j<batch[i].len;j++) {
            const struct input_event *e=&batch[i].events[j];
            if (e->type==EV_REL) {
                if (e->code==REL_X) dx=e->value;
                else if (e->code==REL_Y) dy=e->value;
                else if (e->code==REL_WHEEL) wheel=e->value;
            } else if (e->type==EV_KEY) {
                unsigned k=0;
                while (k<KEYS && bindings[k].code!=e->code) k++;
                if (k==KEYS) {ok=0;break;}
                if (e->value) held|=1U<<k;
                if (send_edge(d,bindings[k],e->value)) {
                    if (!e->value) held&=~(1U<<k);
                } else ok=0;
            }
        }
        if (ok && (dx || dy)) ok=XTestFakeRelativeMotionEvent(d,dx,dy,CurrentTime);
        unsigned button=wheel>0?4:5;
        for (int j=0;ok && j<abs(wheel);j++) {
            int press=XTestFakeButtonEvent(d,button,True,CurrentTime);
            int release=XTestFakeButtonEvent(d,button,False,CurrentTime);
            ok=press && release;
        }
        XSync(d,False);
        if (xerror) ok=0;
    }
    for (unsigned k=0;k<KEYS;k++) if ((held>>k)&1U) (void)send_edge(d,bindings[k],0);
    XSync(d,False);
    XCloseDisplay(d);
    if (!ok || xerror) fputs("Action stopped: target focus, timing, or X11 delivery check failed.\n",stderr);
    return !ok || xerror;
}
#endif
