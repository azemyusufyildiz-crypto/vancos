#include "gui.h"
#include "lib.h"
#include "virtio_gpu.h"
#include "virtio_input.h"
#include "sched.h"

/* Small framebuffer event loop: polls virtio-input and updates the screen.
 * This is a GUI shell, not a full window system: WM<->event routing is still
 * limited (see kernel/arm64/README.md). */

void gui_run(void)
{
    if(!virtio_gpu_active()) { kprintf("gui: no framebuffer\n"); return; }
    if(!virtio_input_ready()) { kprintf("gui: no virtio-input device\n"); return; }

    unsigned int mx = 320, my = 240;
    char line[96];

    virtio_gpu_fill_rect(0, 0, 640, 480, 0xFF101820u);
    virtio_gpu_draw_text(8, 8, "VancOs ARM64 event loop", 0xFFFFFFFFu, 0xFF101820u);
    virtio_gpu_draw_text(8, 24, "move mouse / press key, ESC to exit", 0xFFA0D0FFu, 0xFF101820u);
    virtio_gpu_flush();
    kprintf("gui: event loop started (ESC via virtio-input exits)\n");

    for(;;) {
        unsigned short type=0, code=0;
        unsigned int value=0;
        if(virtio_input_get_event(&type, &code, &value) == 0) {
            if(type == 1 && code == 1 && value == 1) { /* KEY_ESC */
                kprintf("gui: ESC received, exiting\n");
                break;
            }
            if(type == 2) { /* EV_REL: code 0 = X, 1 = Y */
                int delta = (int)value;
                if(code == 0 && delta > -200 && delta < 200) mx += (unsigned int)delta;
                if(code == 1 && delta > -200 && delta < 200) my += (unsigned int)delta;
                if(mx > 632) mx = 632;
                if(my > 472) my = 472;
            }
            kmemset(line, 0, sizeof(line));
            line[0] = 'e';
            line[1] = 'v';
            line[2] = ':';
            line[3] = ' ';
            unsigned long n = 4;
            unsigned short v[3] = { type, code, (unsigned short)(value & 0xFFFFu) };
            for(int i=0;i<3;i++) {
                unsigned short x = v[i];
                int digits = 0;
                char tmp[6];
                if(x == 0) tmp[digits++] = '0';
                while(x) { tmp[digits++] = (char)('0' + (x % 10u)); x /= 10u; }
                while(digits > 0 && n < sizeof(line)-2) line[n++] = tmp[--digits];
                if(i < 2 && n < sizeof(line)-2) line[n++] = '/';
            }
            virtio_gpu_fill_rect(8, 48, 320, 8, 0xFF101820u);
            virtio_gpu_draw_text(8, 48, line, 0xFFCCFFCCu, 0xFF101820u);
            virtio_gpu_fill_rect(mx, my, 8, 8, 0xFFFF8040u);
            virtio_gpu_flush();
        }
        sched_yield();
    }
}
