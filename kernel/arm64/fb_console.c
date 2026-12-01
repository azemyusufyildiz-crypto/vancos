#include "fb_console.h"
#include "virtio_gpu.h"
#include "lib.h"

static unsigned int cx, cy;
static const unsigned int ROWS=60; /* 480/8 approx */

void fb_console_init(void){ cx=0; cy=0; }

void cmd_fbclear(void)
{
    if(!virtio_gpu_active()){ kprintf("fbclear: no gpu\n"); return; }
    virtio_gpu_fill_rect(0,0,640,480,0xFF101820u);
    cx=0; cy=0;
    kprintf("fb cleared\n");
}

void cmd_fbtext(const char *args)
{
    if(!virtio_gpu_active()){ kprintf("fbtext: no gpu\n"); return; }
    while(*args==' ') args++;
    if(!*args){ kprintf("fbtext: usage: fbtext <text>\n"); return; }
    virtio_gpu_draw_text(8+cx*6, 8+cy*8, args, 0xFFE0E0E0u, 0xFF101820u);
    virtio_gpu_flush();
    cy++;
    if(cy>=ROWS){ cmd_fbclear(); }
    kprintf("ok\n");
}
