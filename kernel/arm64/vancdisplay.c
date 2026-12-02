#include "vancdisplay.h"
#include "virtio_gpu.h"
#include "fb_console.h"
#include "lib.h"
#include "uart.h"
#include "virtio_input.h"

/* Experimental scaffold - not a full Wayland replacement. */

static vd_surface_t surfaces[VD_MAX_SURFACES];
static vd_event_t evq[VD_MAX_EVENTS];
static unsigned ev_head, ev_tail, ev_count;
static uint32_t next_id = 1;
static int ready;

static void ev_push(vd_event_t e)
{
    if(ev_count >= VD_MAX_EVENTS) { ev_head = (ev_head + 1) % VD_MAX_EVENTS; ev_count--; }
    evq[ev_tail] = e; ev_tail = (ev_tail + 1) % VD_MAX_EVENTS; ev_count++;
}

void vd_init(void)
{
    for(int i=0;i<VD_MAX_SURFACES;i++) surfaces[i].used = 0;
    ev_head = ev_tail = ev_count = 0;
    ready = virtio_gpu_active();
    kprintf("vancdisplay: %s (experimental, not Wayland-compatible)\n", ready?"ready":"fb unavailable");
}

int vd_ready(void) { return ready; }

uint32_t vd_surface_create(int32_t x, int32_t y, uint32_t w, uint32_t h, uint32_t color)
{
    for(int i=0;i<VD_MAX_SURFACES;i++) if(!surfaces[i].used) {
        surfaces[i].used = 1;
        surfaces[i].id = next_id++;
        surfaces[i].x=x; surfaces[i].y=y; surfaces[i].w=w; surfaces[i].h=h;
        surfaces[i].color=color; surfaces[i].visible=1; surfaces[i].dirty=1;
        return surfaces[i].id;
    }
    return 0;
}

static vd_surface_t *find(uint32_t id)
{
    for(int i=0;i<VD_MAX_SURFACES;i++) if(surfaces[i].used && surfaces[i].id==id) return &surfaces[i];
    return (vd_surface_t*)0;
}

int vd_surface_commit(uint32_t id){ vd_surface_t *s=find(id); if(!s) return -1; s->dirty=1; vd_compose(); return 0; }
int vd_surface_damage(uint32_t id, int32_t x,int32_t y,uint32_t w,uint32_t h){ (void)x;(void)y;(void)w;(void)h; return vd_surface_commit(id); }
int vd_surface_move(uint32_t id, int32_t x, int32_t y){ vd_surface_t *s=find(id); if(!s) return -1; s->x=x; s->y=y; s->dirty=1; vd_compose(); return 0; }
int vd_surface_destroy(uint32_t id){ vd_surface_t *s=find(id); if(!s) return -1; s->used=0; vd_compose(); return 0; }

int vd_poll_event(vd_event_t *out)
{
    /* Minimal input hook: reuse virtio-input polling when available. */
    if(virtio_input_ready()) {
        unsigned short type, code; unsigned int val;
        if(virtio_input_get_event(&type,&code,&val)==0) {
            vd_event_t e; e.type=VD_EVT_KEY; e.code=code; e.value=val; e.x=0; e.y=0; ev_push(e);
        }
    }
    if(ev_count==0) return 0;
    *out = evq[ev_head]; ev_head=(ev_head+1)%VD_MAX_EVENTS; ev_count--; return 1;
}

void vd_compose(void)
{
    if(!virtio_gpu_active()) return;
    virtio_gpu_fill_rect(0,0, virtio_gpu_fb_w(), virtio_gpu_fb_h(), 0xFF101820u);
    for(int i=0;i<VD_MAX_SURFACES;i++) {
        vd_surface_t *s=&surfaces[i]; if(!s->used || !s->visible) continue;
        virtio_gpu_fill_rect((unsigned)s->x,(unsigned)s->y,s->w,s->h,s->color);
    }
    virtio_gpu_flush();
}

void cmd_vdinfo(void)
{
    kprintf("VancDisplay (EXPERIMENTAL, not Wayland)\n");
    kprintf("  ready: %d\n", ready);
    kprintf("  fb:    %ux%u\n", virtio_gpu_fb_w(), virtio_gpu_fb_h());
    for(int i=0;i<VD_MAX_SURFACES;i++) if(surfaces[i].used)
        kprintf("  surface %u: %dx%d @%d,%d color=%x dirty=%d\n",
            surfaces[i].id, surfaces[i].w, surfaces[i].h, surfaces[i].x, surfaces[i].y, surfaces[i].color, surfaces[i].dirty);
}

void cmd_vddemo(void)
{
    if(!virtio_gpu_active()) { kprintf("vd: no framebuffer\n"); return; }
    uint32_t a = vd_surface_create(40,40,200,120,0xFF2D6CDFu);
    uint32_t b = vd_surface_create(120,90,220,140,0xFF3CB371u);
    vd_compose();
    kprintf("vd: demo surfaces %u,%u composed\n", a,b);
}
