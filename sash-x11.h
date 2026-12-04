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
struct binding { unsigned xcode; int button, modifier; };
static int send_edge(Display *d, struct binding key,int down) {
    return key.button ? XTestFakeButtonEvent(d,key.xcode,down,CurrentTime) :
                        XTestFakeKeyEvent(d,key.xcode,down,CurrentTime);
}
static int dispatch(const char *display,Window win,const char *klass,const struct action *a,
                    const struct batch *batch) {
    struct binding bindings[MAX_KEYS]={0};
    unsigned char held[MAX_KEYS]={0},needed[MAX_KEYS]={0};
    for (unsigned i=0;i<N;i++) for (unsigned k=0;k<a->used;k++) needed[k]|=a->held[i][k];
    struct sigaction sa={.sa_handler=stop_action};
    sigemptyset(&sa.sa_mask);
    if (sigaction(SIGTERM,&sa,NULL) || sigaction(SIGINT,&sa,NULL)) { perror("sigaction"); return 1; }
    Display *d=XOpenDisplay(display);
    if (!d) { fputs("Cannot open target X11 display.\n",stderr); return 1; }
    XSetErrorHandler(record_error);
    int ev,err,major,minor;
    int ok=XTestQueryExtension(d,&ev,&err,&major,&minor) && check(d,win,klass) && !xerror;
    int low=0,high=0;
    unsigned char seen[256]={0}, modifiers[256]={0};
    XModifierKeymap *map=NULL;
    if (ok) {
        XDisplayKeycodes(d,&low,&high);
        map=XGetModifierMapping(d);
        if (!map) ok=0;
        else for (int i=0;i<8*map->max_keypermod;i++) modifiers[map->modifiermap[i]]=1;
    }
    for (unsigned k=0;ok && k<a->used;k++) {
        if (!needed[k]) continue;
        const struct key *key=&a->key[k];
        if (key->button) {
            bindings[k]=(struct binding){key->button,1,0};
            continue;
        }
        unsigned c=key->raw?key->raw:XKeysymToKeycode(d,key->symbol);
        if (!c || c<(unsigned)low || c>(unsigned)high || c>255 || seen[c]) {
            fputs("Keyboard mapping is missing or aliases the same physical key.\n",stderr);
            ok=0; break;
        }
        seen[c]=1;
        bindings[k]=(struct binding){c,0,modifiers[c]};
    }
    if (map) XFreeModifiermap(map);
    int64_t start=ns_now();
    if (start<0) ok=0;
    for (unsigned i=0;ok && i<=N;i++) {
        int64_t at=start+TURN_NS*(int64_t)i/N;
        if (!sleep_until(at) || !check(d,win,klass) || xerror || stopping) {ok=0;break;}
        int64_t now=ns_now();
        if (now<at || now-at>25000000) {ok=0;break;}
        int dx=0,dy=0,wheel=0;
        /* Release non-modifiers first, then press modifiers before other keys. */
        for (unsigned phase=0;ok && phase<4;phase++) for (unsigned j=0;ok && j<batch[i].len;j++) {
            const struct input_event *e=&batch[i].events[j];
            if (e->type!=EV_KEY) continue;
            unsigned k=e->code;
            unsigned order=e->value?(bindings[k].modifier?2U:3U):(bindings[k].modifier?1U:0U);
            if (phase!=order) continue;
            if (e->value) held[k]=1;
            if (send_edge(d,bindings[k],e->value)) {
                if (!e->value) held[k]=0;
            } else ok=0;
        }
        for (unsigned j=0;j<batch[i].len;j++) {
            const struct input_event *e=&batch[i].events[j];
            if (e->type!=EV_REL) continue;
            if (e->code==REL_X) dx=e->value;
            else if (e->code==REL_Y) dy=e->value;
            else if (e->code==REL_WHEEL) wheel=e->value;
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
    for (int mod=0;mod<=1;mod++) for (unsigned k=0;k<a->used;k++)
        if (held[k] && bindings[k].modifier==mod) (void)send_edge(d,bindings[k],0);
    XSync(d,False);
    XCloseDisplay(d);
    if (!ok || xerror) fputs("Action stopped: target focus, timing, or X11 delivery check failed.\n",stderr);
    return !ok || xerror;
}
#endif
