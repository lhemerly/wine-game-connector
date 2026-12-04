#ifndef WINE_X11_TARGET_H
#define WINE_X11_TARGET_H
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
#endif
