#ifndef VANCOS_ARM64_VANCDISPLAY_H
#define VANCOS_ARM64_VANCDISPLAY_H

/* VancDisplay: EXPERIMENTAL Wayland-like native display protocol for VancOs.
 * NOT Wayland/libwayland compatible. Minimal scaffold only:
 * - fixed software framebuffer backend (virtio-gpu/fb)
 * - surface registry + damage/commit model
 * - input event queue hook points
 * Missing: real IPC protocol, shared memory objects, window manager policy,
 * GPU acceleration, security/permissions, client isolation. */

#include <stdint.h>

#define VD_MAX_SURFACES 8
#define VD_MAX_EVENTS 64

typedef enum { VD_EVT_NONE=0, VD_EVT_KEY=1, VD_EVT_POINTER=2, VD_EVT_CLOSE=3 } vd_event_type_t;

typedef struct {
    uint16_t type;
    uint16_t code;
    int32_t x, y;
    uint32_t value;
} vd_event_t;

typedef struct {
    int used;
    uint32_t id;
    int32_t x, y;
    uint32_t w, h;
    uint32_t color;
    int visible;
    int dirty;
} vd_surface_t;

void vd_init(void);
int vd_ready(void);
uint32_t vd_surface_create(int32_t x, int32_t y, uint32_t w, uint32_t h, uint32_t color);
int vd_surface_commit(uint32_t id);
int vd_surface_damage(uint32_t id, int32_t x, int32_t y, uint32_t w, uint32_t h);
int vd_surface_move(uint32_t id, int32_t x, int32_t y);
int vd_surface_destroy(uint32_t id);
int vd_poll_event(vd_event_t *out);
void vd_compose(void);
void cmd_vdinfo(void);
void cmd_vddemo(void);

#endif
