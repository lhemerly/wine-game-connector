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

#define N 6
#define TURN_NS 200000000L
#define START "<|action_start|>"
#define END "<|action_end|>"
#define SEP "<|action_sep|>"
#define CHAT_END "<|im_end|>"
static const struct { const char *name; unsigned code; } keys[] = {
    {"W",KEY_W},{"A",KEY_A},{"S",KEY_S},{"D",KEY_D},{"Q",KEY_Q},{"E",KEY_E},
    {"Space",KEY_SPACE},{"Shift",KEY_LEFTSHIFT},{"Ctrl",KEY_LEFTCTRL},
    {"Up",KEY_UP},{"Down",KEY_DOWN},{"Left",KEY_LEFT},{"Right",KEY_RIGHT},
    {"LB",BTN_LEFT},{"RB",BTN_RIGHT},{"MB",BTN_MIDDLE}
};
#define KEYS ((unsigned)(sizeof keys / sizeof *keys))
#define CAP (KEYS+4)
struct action { int motion[3]; uint32_t held[N]; };
struct batch { struct input_event events[CAP]; unsigned len; };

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
            unsigned k=0;
            while (k<KEYS && strcmp(keys[k].name,s)) ++k;
            if (k==KEYS || (a->held[i]&(UINT32_C(1)<<k))) return 0;
            a->held[i]|=UINT32_C(1)<<k;
        }
    }
    return 1;
}
static void push(struct batch *b,unsigned type,unsigned code,int value) {
    b->events[b->len++]=(struct input_event){.type=type,.code=code,.value=value};
}
static void build(const struct action *a,struct batch b[N+1]) {
    uint32_t prior=0;
    static const unsigned axis[]={REL_X,REL_Y,REL_WHEEL};
    for (int i=0;i<=N;i++) {
        uint32_t next=i<N?a->held[i]:0;
        for (unsigned k=0;k<KEYS;k++) if (((prior&~next)>>k)&1) push(&b[i],EV_KEY,keys[k].code,0);
        for (unsigned k=0;k<KEYS;k++) if (((next&~prior)>>k)&1) push(&b[i],EV_KEY,keys[k].code,1);
        if (i<N) for (unsigned j=0;j<3;j++) {
            int v=a->motion[j], d=(i+1)*v/N-i*v/N;
            if (d) push(&b[i],EV_REL,axis[j],d);
        }
        if (b[i].len) push(&b[i],EV_SYN,SYN_REPORT,0);
        prior=next;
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
    if (live) return dispatch(argv[2],id,argv[4],b);
    printf("decoded,%d,%d,%d\n",a.motion[0],a.motion[1],a.motion[2]);
    puts("offset_ns,type,linux_code,value");
    for (int i=0;i<=N;i++) for (unsigned j=0;j<b[i].len;j++) {
        const struct input_event *e=&b[i].events[j];
        printf("%ld,%u,%u,%d\n",(long)(TURN_NS*(int64_t)i/N),e->type,e->code,e->value);
    }
    return ferror(stdout)?1:0;
invalid:
    fputs("Invalid or unsupported SASH action. No events sent.\n",stderr);
    return 2;
}
