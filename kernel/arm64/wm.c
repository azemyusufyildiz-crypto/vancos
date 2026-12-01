#include "wm.h"
#include "lib.h"
#include "kheap.h"

#define WM_MAX 4
#define WM_W 40
#define WM_H 10

typedef struct {
    int used;
    int id;
    char title[24];
    char buf[WM_H][WM_W+1];
    int cx, cy;
} wm_win_t;

static wm_win_t wins[WM_MAX];
static int wm_active = -1;
static int wm_next_id = 1;

static wm_win_t *find(int id){
    for(int i=0;i<WM_MAX;i++) if(wins[i].used && wins[i].id==id) return &wins[i];
    return 0;
}

void wm_init(void)
{
    kmemset(wins,0,sizeof(wins));
    wm_active = -1;
    wm_next_id = 1;
}

static void win_clear(wm_win_t *w)
{
    for(int y=0;y<WM_H;y++){ for(int x=0;x<WM_W;x++) w->buf[y][x]=' '; w->buf[y][WM_W]=0; }
    w->cx=0; w->cy=0;
}

static int wm_new(const char *title)
{
    for(int i=0;i<WM_MAX;i++){
        if(!wins[i].used){
            wins[i].used=1;
            wins[i].id=wm_next_id++;
            kmemset(wins[i].title,0,sizeof(wins[i].title));
            for(int j=0;j<23 && title[j];j++) wins[i].title[j]=title[j];
            win_clear(&wins[i]);
            wm_active = wins[i].id;
            return wins[i].id;
        }
    }
    return -1;
}

static void win_puts(wm_win_t *w, const char *s)
{
    while(*s){
        char c=*s++;
        if(c=='\n'){ w->cx=0; w->cy++; }
        else {
            if(w->cx>=WM_W){ w->cx=0; w->cy++; }
            if(w->cy>=WM_H){
                for(int y=1;y<WM_H;y++) for(int x=0;x<=WM_W;x++) w->buf[y-1][x]=w->buf[y][x];
                for(int x=0;x<WM_W;x++) w->buf[WM_H-1][x]=' ';
                w->buf[WM_H-1][WM_W]=0;
                w->cy=WM_H-1;
            }
            w->buf[w->cy][w->cx++]=c;
        }
    }
    if(w->cy>=WM_H) w->cy=WM_H-1;
}

static void wm_draw(int id)
{
    wm_win_t *w = find(id);
    if(!w){ kprintf("wm: no window %d\n", id); return; }
    kprintf("+");
    for(int x=0;x<WM_W;x++) kprintf("-");
    kprintf("+\n| %-*s |\n+", WM_W-2, w->title);
    for(int x=0;x<WM_W;x++) kprintf("-");
    kprintf("+\n");
    for(int y=0;y<WM_H;y++){
        kprintf("|%s|\n", w->buf[y]);
    }
    kprintf("+");
    for(int x=0;x<WM_W;x++) kprintf("-");
    kprintf("+\n");
}

void cmd_windows(void)
{
    int any=0;
    for(int i=0;i<WM_MAX;i++) if(wins[i].used){
        any=1;
        kprintf("[%d] %s%s\n", wins[i].id, wins[i].title, wins[i].id==wm_active?" (active)":"");
    }
    if(!any) kprintf("no windows\n");
}

void cmd_wm(const char *args)
{
    if(!args || !*args) {
        kprintf("wm: new <title> | list | draw <id> | focus <id> | write <id> <text> | close <id>\n");
        return;
    }
    if(kstarts(args,"new ")){
        int id = wm_new(args+4);
        if(id<0) kprintf("wm: no slots\n"); else kprintf("window %d created\n", id);
        return;
    }
    if(kstrcmp(args,"list")==0){ cmd_windows(); return; }
    if(kstarts(args,"draw ")){
        int id=0; const char *p=args+5; while(*p>='0'&&*p<='9'){ id=id*10+(*p-'0'); p++; }
        wm_draw(id); return;
    }
    if(kstarts(args,"focus ")){
        int id=0; const char *p=args+6; while(*p>='0'&&*p<='9'){ id=id*10+(*p-'0'); p++; }
        if(find(id)){ wm_active=id; kprintf("ok\n"); } else kprintf("wm: not found\n");
        return;
    }
    if(kstarts(args,"write ")){
        int id=0; const char *p=args+6; while(*p>='0'&&*p<='9'){ id=id*10+(*p-'0'); p++; }
        while(*p==' ') p++;
        wm_win_t *w=find(id); if(!w){ kprintf("wm: not found\n"); return; }
        win_puts(w,p); win_puts(w,"\n"); kprintf("ok\n"); return;
    }
    if(kstarts(args,"close ")){
        int id=0; const char *p=args+6; while(*p>='0'&&*p<='9'){ id=id*10+(*p-'0'); p++; }
        wm_win_t *w=find(id); if(!w){ kprintf("wm: not found\n"); return; }
        w->used=0; if(wm_active==id) wm_active=-1; kprintf("ok\n"); return;
    }
    kprintf("wm: unknown subcommand\n");
}
