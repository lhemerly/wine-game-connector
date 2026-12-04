#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <fcntl.h>
#include <inttypes.h>
#include <linux/uinput.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <sys/ioctl.h>
#include <time.h>
#include <unistd.h>
#include <X11/Xlib.h>
#include <X11/keysym.h>

#define N 6
#define TURN_NS 200000000L
#define START "<|action_start|>"
#define END "<|action_end|>"
#define SEP "<|action_sep|>"
#define CHAT_END "<|im_end|>"
enum { MAX_KEYS=259, CAP=MAX_KEYS+4 };
struct key { const char *alias; unsigned legacy, button, raw; KeySym symbol; };
static const struct key legacy[] = {
    {"W",KEY_W,0,0,XK_w},{"A",KEY_A,0,0,XK_a},{"S",KEY_S,0,0,XK_s},
    {"D",KEY_D,0,0,XK_d},{"Q",KEY_Q,0,0,XK_q},{"E",KEY_E,0,0,XK_e},
    {"Space",KEY_SPACE,0,0,XK_space},{"Shift",KEY_LEFTSHIFT,0,0,XK_Shift_L},
    {"Ctrl",KEY_LEFTCTRL,0,0,XK_Control_L},{"Up",KEY_UP,0,0,XK_Up},
    {"Down",KEY_DOWN,0,0,XK_Down},{"Left",KEY_LEFT,0,0,XK_Left},
    {"Right",KEY_RIGHT,0,0,XK_Right},{"LB",BTN_LEFT,1,0,NoSymbol},
    {"RB",BTN_RIGHT,3,0,NoSymbol},{"MB",BTN_MIDDLE,2,0,NoSymbol}
};
#define LEGACY_COUNT ((unsigned)(sizeof legacy/sizeof *legacy))
struct action { int motion[3]; unsigned used; struct key key[MAX_KEYS]; unsigned char held[N][MAX_KEYS]; };
struct batch { struct input_event events[CAP]; unsigned len; };

static int key_id(struct action *a,const char *name) {
    for (unsigned k=0;k<LEGACY_COUNT;k++) if (!strcmp(name,legacy[k].alias)) return (int)k;
    struct key key={0};
    if (!strncmp(name,"code:",5)) {
        const char *p=name+5;
        if (!isdigit((unsigned char)*p)) return -1;
        char *tail;
        errno=0;
        unsigned long v=strtoul(p,&tail,10);
        if (errno || *tail || v<8 || v>255) return -1;
        key.raw=(unsigned)v;
    } else {
        if (!strcmp(name,"Alt")) name="Alt_L";
        else if (!strcmp(name,"Esc")) name="Escape";
        else if (!strcmp(name,"Enter")) name="Return";
        else if (!strcmp(name,"Super")) name="Super_L";
        else if (!strcmp(name,"Meta")) name="Meta_L";
        char lower[2]={0};
        if (name[1]==0 && isupper((unsigned char)*name)) {
            lower[0]=(char)tolower((unsigned char)*name);
            name=lower;
        }
        key.symbol=XStringToKeysym(name);
        if (key.symbol==NoSymbol) return -1;
    }
    for (unsigned i=0;i<a->used;i++) {
        const struct key *k=&a->key[i];
        if (!k->button && k->symbol==key.symbol && k->raw==key.raw) return (int)i;
    }
    if (a->used==MAX_KEYS) return -1;
    a->key[a->used]=key;
    return (int)a->used++;
}

static char *trim(char *p) {
    while (isspace((unsigned char)*p)) ++p;
    size_t n=strlen(p);
    while (n && isspace((unsigned char)p[n-1])) p[--n]=0;
    return p;
}
static int suffix(char *p,const char *s) {
    size_t n=strlen(p), m=strlen(s);
    if (n<m || strcmp(p+n-m,s)) return 0;
    p[n-m]=0;
    return 1;
}
static int parse(char *raw,struct action *a) {
    memcpy(a->key,legacy,sizeof legacy);
    a->used=LEGACY_COUNT;
    char *p=trim(raw);
    if (suffix(p,CHAT_END)) p=trim(p);
    if (strncmp(p,START,sizeof START-1) || !suffix(p,END)) return 0;
    p+=sizeof START-1;
    char *parts[N+1]={p};
    for (unsigned i=1;i<=N;i++) {
        char *e=strstr(parts[i-1],SEP);
        if (!e) return 0;
        *e=0; parts[i]=e+sizeof SEP-1;
    }
    if (strstr(parts[N],SEP)) return 0;
    char *save=NULL;
    char *s=strtok_r(parts[0]," \r\t\n",&save);
    for (unsigned i=0;i<3;i++) {
        if (!s) return 0;
        errno=0; char *end;
        long v=strtol(s,&end,10), lim=i==2?12:1024;
        if (errno || end==s || *end || v < -lim || v > lim) return 0;
        a->motion[i]=(int)v;
        s=strtok_r(NULL," \r\t\n",&save);
    }
    if (s) return 0;
    for (unsigned i=0;i<N;i++) {
        for (s=strtok_r(parts[i+1]," \r\t\n",&save);s;s=strtok_r(NULL," \r\t\n",&save)) {
            int k=key_id(a,s);
            if (k<0 || a->held[i][k]) return 0;
            a->held[i][k]=1;
        }
    }
    return 1;
}
static void push(struct batch *b,unsigned type,unsigned code,int value) {
    b->events[b->len++]=(struct input_event){.type=type,.code=code,.value=value};
}
static void build(const struct action *a,struct batch b[N+1]) {
    unsigned char prior[MAX_KEYS]={0};
    static const unsigned axis[]={REL_X,REL_Y,REL_WHEEL};
    for (int i=0;i<=N;i++) {
        for (unsigned k=0;k<a->used;k++) if (prior[k] && (i==N || !a->held[i][k]))
            push(&b[i],EV_KEY,k,0);
        for (unsigned k=0;k<a->used;k++) if (!prior[k] && i<N && a->held[i][k])
            push(&b[i],EV_KEY,k,1);
        if (i<N) for (unsigned j=0;j<3;j++) {
            int v=a->motion[j], d=(i+1)*v/N-i*v/N;
            if (d) push(&b[i],EV_REL,axis[j],d);
        }
        if (b[i].len) push(&b[i],EV_SYN,SYN_REPORT,0);
        if (i<N) memcpy(prior,a->held[i],sizeof prior);
    }
}
#include "sash-x11.h"

int main(int argc,char **argv) {
    int live=argc==5 && !strcmp(argv[1],"--x11");
    unsigned long id=0;
    if ((!live && argc!=1 && (argc!=2 || strcmp(argv[1],"--dry-run"))) ||
        (live && (!argv[2][0] || strncmp(argv[3],"0x",2) ||
                  !num(argv[3],16,0xffffffffUL,&id) || !id || !argv[4][0]))) {
        fputs("Usage: wine-input-adapter [--dry-run | --x11 DISPLAY XID CLASS]\n",stderr);
        return 2;
    }
    char raw[4097];
    size_t n=fread(raw,1,sizeof raw,stdin);
    if (ferror(stdin) || n==sizeof raw || memchr(raw,0,n)) goto invalid;
    raw[n]=0;
    struct action a={0};
    if (!parse(raw,&a)) goto invalid;
    struct batch b[N+1]={0};
    build(&a,b);
    if (live) return dispatch(argv[2],id,argv[4],&a,b);
    printf("decoded,%d,%d,%d\n",a.motion[0],a.motion[1],a.motion[2]);
    puts("offset_ns,type,linux_code,value");
    for (int i=0;i<=N;i++) for (unsigned j=0;j<b[i].len;j++) {
        const struct input_event *e=&b[i].events[j];
        unsigned type=e->type,code=e->code;
        if (type==EV_KEY) {
            const struct key *k=&a.key[code];
            if (k->legacy) code=k->legacy;
            else if (k->raw) {type=4;code=k->raw;}
            else {type=3;code=(unsigned)k->symbol;}
        }
        printf("%ld,%u,%u,%d\n",(long)(TURN_NS*(int64_t)i/N),type,code,e->value);
    }
    return ferror(stdout)?1:0;
invalid:
    fputs("Invalid or unsupported SASH action. No events sent.\n",stderr);
    return 2;
}
