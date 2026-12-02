#include "virtio_gpu.h"
#include "virtio.h"
#include "lib.h"
#include "kheap.h"
#include "pmm.h"
#include "uart.h"

/* Virtio-GPU 2D: real scanout via control virtqueue when available,
 * with a software framebuffer fallback. No virgl/3D, no cursor queue. */

#define VGPU_CMD_GET_DISPLAY_INFO   0x0100u
#define VGPU_CMD_RESOURCE_CREATE_2D 0x0101u
#define VGPU_CMD_SET_SCANOUT        0x0103u
#define VGPU_CMD_RESOURCE_FLUSH     0x0104u
#define VGPU_CMD_TRANSFER_TO_HOST_2D 0x0105u
#define VGPU_CMD_RESOURCE_ATTACH_BACKING 0x0106u
#define VGPU_RESP_OK_NODATA         0x1100u
#define VGPU_RESP_OK_DISPLAY_INFO   0x1101u
#define VGPU_FORMAT_B8G8R8X8        2u
#define VGPU_RESOURCE_ID            1u

typedef struct {
    uint32_t type;
    uint32_t flags;
    uint64_t fence_id;
    uint32_t ctx_id;
    uint32_t padding;
} __attribute__((packed)) vgpu_hdr_t;

typedef struct { uint32_t x, y, width, height; } __attribute__((packed)) vgpu_rect_t;

typedef struct {
    vgpu_hdr_t hdr;
    uint32_t resource_id;
    uint32_t format;
    uint32_t width;
    uint32_t height;
} __attribute__((packed)) vgpu_create_2d_t;

typedef struct {
    vgpu_hdr_t hdr;
    uint32_t resource_id;
    uint32_t nr_entries;
    uint64_t addr;
    uint32_t length;
    uint32_t padding;
} __attribute__((packed)) vgpu_attach_t;

typedef struct {
    vgpu_hdr_t hdr;
    vgpu_rect_t r;
    uint32_t scanout_id;
    uint32_t resource_id;
} __attribute__((packed)) vgpu_scanout_t;

typedef struct {
    vgpu_hdr_t hdr;
    vgpu_rect_t r;
    uint64_t offset;
    uint32_t resource_id;
    uint32_t padding;
} __attribute__((packed)) vgpu_transfer_t;

typedef struct {
    vgpu_hdr_t hdr;
    vgpu_rect_t r;
    uint32_t resource_id;
    uint32_t padding;
} __attribute__((packed)) vgpu_flush_t;

typedef struct {
    vgpu_rect_t r;
    uint32_t enabled;
    uint32_t flags;
} __attribute__((packed)) vgpu_mode_t;

typedef struct {
    vgpu_hdr_t hdr;
    vgpu_mode_t modes[16];
} __attribute__((packed)) vgpu_display_resp_t;

static virtio_dev_t gpu_dev;
static virtqueue_t gpu_vq;
static int gpu_found;
static int gpu_ready;
static int scanout_ready;
static unsigned int *fb;
static unsigned int fb_w = 640, fb_h = 480, fb_pitch = 640;
static unsigned long fb_pages;
static void *fb_pa;

static unsigned char cmd_req[512] __attribute__((aligned(16)));
static unsigned char cmd_resp[512] __attribute__((aligned(16)));

int virtio_gpu_active(void) { return gpu_ready; }
int virtio_gpu_scanout_active(void) { return scanout_ready; }
unsigned int virtio_gpu_fb_w(void) { return fb_w; }
unsigned int virtio_gpu_fb_h(void) { return fb_h; }

static int gpu_cmd(unsigned int reqlen, unsigned int *resp_type)
{
    unsigned long addrs[2] = { (unsigned long)cmd_req, (unsigned long)cmd_resp };
    unsigned int lens[2] = { reqlen, 512 };
    unsigned short flags[2] = { 0, VQ_DESC_F_WRITE };

    kmemset(cmd_resp, 0, sizeof(cmd_resp));
    if(vq_add(&gpu_vq, addrs, lens, flags, 2, (unsigned int*)0) < 0) return -1;
    vq_notify(&gpu_vq, 0);
    if(vq_wait(&gpu_vq, (unsigned int*)0) != 0) return -2;
    if(resp_type) *resp_type = *(volatile unsigned int*)cmd_resp;
    return 0;
}

static int gpu_get_display_info(void)
{
    unsigned int resp_type = 0;
    vgpu_display_resp_t *r = (vgpu_display_resp_t*)cmd_resp;

    kmemset(cmd_req, 0, sizeof(cmd_req));
    ((vgpu_hdr_t*)cmd_req)->type = VGPU_CMD_GET_DISPLAY_INFO;
    if(gpu_cmd(sizeof(vgpu_hdr_t), &resp_type) != 0) return -1;
    if(resp_type != VGPU_RESP_OK_DISPLAY_INFO) return -2;
    if(!r->modes[0].enabled) return -3;

    unsigned int w = r->modes[0].r.width;
    unsigned int h = r->modes[0].r.height;
    if(w == 0 || h == 0 || w > 4096 || h > 4096) return -4;
    fb_w = w;
    fb_h = h;
    fb_pitch = w;
    return 0;
}

static int gpu_create_resources(void)
{
    unsigned int resp_type = 0;

    kmemset(cmd_req, 0, sizeof(cmd_req));
    vgpu_create_2d_t *c2d = (vgpu_create_2d_t*)cmd_req;
    c2d->hdr.type = VGPU_CMD_RESOURCE_CREATE_2D;
    c2d->resource_id = VGPU_RESOURCE_ID;
    c2d->format = VGPU_FORMAT_B8G8R8X8;
    c2d->width = fb_w;
    c2d->height = fb_h;
    if(gpu_cmd(sizeof(*c2d), &resp_type) != 0 || resp_type != VGPU_RESP_OK_NODATA) return -1;

    kmemset(cmd_req, 0, sizeof(cmd_req));
    vgpu_attach_t *att = (vgpu_attach_t*)cmd_req;
    att->hdr.type = VGPU_CMD_RESOURCE_ATTACH_BACKING;
    att->resource_id = VGPU_RESOURCE_ID;
    att->nr_entries = 1;
    att->addr = (uint64_t)(unsigned long)fb_pa;
    att->length = fb_w * fb_h * 4;
    if(gpu_cmd(sizeof(*att), &resp_type) != 0 || resp_type != VGPU_RESP_OK_NODATA) return -2;

    kmemset(cmd_req, 0, sizeof(cmd_req));
    vgpu_scanout_t *sc = (vgpu_scanout_t*)cmd_req;
    sc->hdr.type = VGPU_CMD_SET_SCANOUT;
    sc->r.width = fb_w;
    sc->r.height = fb_h;
    sc->scanout_id = 0;
    sc->resource_id = VGPU_RESOURCE_ID;
    if(gpu_cmd(sizeof(*sc), &resp_type) != 0 || resp_type != VGPU_RESP_OK_NODATA) return -3;
    return 0;
}

int virtio_gpu_init(void)
{
    gpu_found = 0;
    gpu_ready = 0;
    scanout_ready = 0;

    if(virtio_find(VIRTIO_ID_GPU, &gpu_dev) == 0) {
        gpu_found = 1;
        virtio_dump(&gpu_dev);
        if(virtio_dev_init(&gpu_dev, 1) == 0 &&
           virtio_queue_setup(&gpu_dev, 0, &gpu_vq) == 0) {
            virtio_dev_drv_ok(&gpu_dev);
        } else {
            gpu_found = 0;
            kprintf("virtio-gpu: control queue setup failed; software fb only\n");
        }
    }

    if(gpu_found && gpu_get_display_info() != 0) {
        kprintf("virtio-gpu: display-info failed; using 640x480\n");
        fb_w = 640; fb_h = 480; fb_pitch = 640;
    }

    fb_pages = (((unsigned long)fb_w * fb_h * 4UL) + 4095UL) / 4096UL;
    fb_pa = pmm_alloc_pages(fb_pages);
    if(!fb_pa) {
        kprintf("virtio-gpu: framebuffer allocation failed\n");
        return -1;
    }
    fb = (unsigned int*)fb_pa;
    kmemset(fb, 0, (size_t)(fb_w * fb_h * 4));
    gpu_ready = 1;
    kprintf("virtio-gpu: framebuffer %ux%u @ %lx (%lu pages)\n",
            fb_w, fb_h, (unsigned long)fb_pa, fb_pages);

    if(gpu_found) {
        int rc = gpu_create_resources();
        if(rc == 0) {
            scanout_ready = 1;
            virtio_gpu_flush();
            kprintf("virtio-gpu: real scanout active (control vq, mmio v%u)\n", gpu_dev.version);
        } else {
            kprintf("virtio-gpu: scanout setup failed (%d); software fb only\n", rc);
        }
    } else {
        kprintf("virtio-gpu: no device; software framebuffer only\n");
    }
    return 0;
}

void virtio_gpu_fill_rect(unsigned int x, unsigned int y, unsigned int w, unsigned int h, unsigned int rgba)
{
    if(!gpu_ready) return;
    for(unsigned int yy=y; yy<y+h && yy<fb_h; yy++)
        for(unsigned int xx=x; xx<x+w && xx<fb_w; xx++)
            fb[yy*fb_pitch+xx]=rgba;
}

static const unsigned char font5x7[96][5] = {
    {0,0,0,0,0},{0,0,0x5F,0,0},{0,7,0,7,0},{0x14,0x7F,0x14,0x7F,0x14},
    {0x24,0x2A,0x7F,0x2A,0x12},{0x23,0x13,8,0x64,0x62},{0x36,0x49,0x55,0x22,0x50},
    {0,5,3,0,0},{0,0x1C,0x22,0x41,0},{0,0x41,0x22,0x1C,0},{0x14,8,0x3E,8,0x14},
    {8,8,0x3E,8,8},{0,0x50,0x30,0,0},{8,8,8,8,8},{0,0x60,0x60,0,0},
    {0x20,0x10,8,4,2},{0x3E,0x51,0x49,0x45,0x3E},{0,0x42,0x7F,0x40,0},
    {0x42,0x61,0x51,0x49,0x46},{0x21,0x41,0x45,0x4B,0x31},{0x18,0x14,0x12,0x7F,0x10},
    {0x27,0x45,0x45,0x45,0x39},{0x3C,0x4A,0x49,0x49,0x30},{1,0x71,9,5,3},
    {0x36,0x49,0x49,0x49,0x36},{6,0x49,0x49,0x29,0x1E},{0,0x36,0x36,0,0},
    {0,0x56,0x36,0,0},{8,0x14,0x22,0x41,0},{0x14,0x14,0x14,0x14,0x14},
    {0,0x41,0x22,0x14,8},{2,1,0x51,9,6},{0x32,0x49,0x79,0x41,0x3E},
    {0x7E,0x11,0x11,0x11,0x7E},{0x7F,0x49,0x49,0x49,0x36},{0x3E,0x41,0x41,0x41,0x22},
    {0x7F,0x41,0x41,0x22,0x1C},{0x7F,0x49,0x49,0x49,0x41},{0x7F,9,9,9,1},
    {0x3E,0x41,0x49,0x49,0x7A},{0x7F,8,8,8,0x7F},{0,0x41,0x7F,0x41,0},
    {0x20,0x40,0x41,0x3F,1},{0x7F,8,0x14,0x22,0x41},{0x7F,0x40,0x40,0x40,0x40},
    {0x7F,2,0x0C,2,0x7F},{0x7F,4,8,0x10,0x7F},{0x3E,0x41,0x41,0x41,0x3E},
    {0x7F,9,9,9,6},{0x3E,0x41,0x51,0x21,0x5E},{0x7F,9,0x19,0x29,0x46},
    {0x46,0x49,0x49,0x49,0x31},{1,1,0x7F,1,1},{0x3F,0x40,0x40,0x40,0x3F},
    {0x1F,0x20,0x40,0x20,0x1F},{0x3F,0x40,0x38,0x40,0x3F},{0x63,0x14,8,0x14,0x63},
    {7,8,0x70,8,7},{0x61,0x51,0x49,0x45,0x43},{0,0x7F,0x41,0x41,0},
    {2,4,8,0x10,0x20},{0,0x41,0x41,0x7F,0},{4,2,1,2,4},{0x40,0x40,0x40,0x40,0x40},
    {0,1,2,4,0},{0x20,0x54,0x54,0x54,0x78},{0x7F,0x48,0x44,0x44,0x38},
    {0x38,0x44,0x44,0x44,0x20},{0x38,0x44,0x44,0x48,0x7F},{0x38,0x54,0x54,0x54,0x18},
    {8,0x7E,9,1,2},{0x0C,0x52,0x52,0x52,0x3E},{0x7F,8,4,4,0x78},
    {0,0x44,0x7D,0x40,0},{0x20,0x40,0x44,0x3D,0},{0x7F,0x10,0x28,0x44,0},
    {0,0x41,0x7F,0x40,0},{0x7C,4,0x18,4,0x78},{0x7C,8,4,4,0x78},
    {0x38,0x44,0x44,0x44,0x38},{0x7C,0x14,0x14,0x14,8},{8,0x14,0x14,0x18,0x7C},
    {0x7C,8,4,4,8},{0x48,0x54,0x54,0x54,0x20},{4,0x3F,0x44,0x40,0x20},
    {0x3C,0x40,0x40,0x20,0x7C},{0x1C,0x20,0x40,0x20,0x1C},{0x3C,0x40,0x30,0x40,0x3C},
    {0x44,0x28,0x10,0x28,0x44},{0x0C,0x50,0x50,0x50,0x3C},{0x44,0x64,0x54,0x4C,0x44},
    {0,8,0x36,0x41,0},{0,0,0x7F,0,0},{0,0x41,0x36,8,0},{0x10,8,8,0x10,8},{0,0,0,0,0}
};

void virtio_gpu_draw_text(unsigned int x, unsigned int y, const char *s, unsigned int fg, unsigned int bg)
{
    if(!gpu_ready) return;
    while(*s){
        unsigned char c = (unsigned char)*s++;
        if(c < 32 || c > 127) c='?';
        const unsigned char *glyph = font5x7[c-32];
        for(int col=0; col<5; col++){
            unsigned char bits = glyph[col];
            for(int row=0; row<7; row++){
                unsigned int px=x+col, py=y+row;
                if(px<fb_w && py<fb_h) fb[py*fb_pitch+px] = (bits & (1<<row)) ? fg : bg;
            }
        }
        for(int row=0; row<7; row++){ unsigned int px=x+5, py=y+row; if(px<fb_w && py<fb_h) fb[py*fb_pitch+px]=bg; }
        x += 6;
    }
}

void virtio_gpu_flush(void)
{
    if(!scanout_ready) return;
    unsigned int resp_type = 0;

    kmemset(cmd_req, 0, sizeof(cmd_req));
    vgpu_transfer_t *tr = (vgpu_transfer_t*)cmd_req;
    tr->hdr.type = VGPU_CMD_TRANSFER_TO_HOST_2D;
    tr->r.width = fb_w;
    tr->r.height = fb_h;
    tr->offset = 0;
    tr->resource_id = VGPU_RESOURCE_ID;
    if(gpu_cmd(sizeof(*tr), &resp_type) != 0 || resp_type != VGPU_RESP_OK_NODATA) return;

    kmemset(cmd_req, 0, sizeof(cmd_req));
    vgpu_flush_t *fl = (vgpu_flush_t*)cmd_req;
    fl->hdr.type = VGPU_CMD_RESOURCE_FLUSH;
    fl->r.width = fb_w;
    fl->r.height = fb_h;
    fl->resource_id = VGPU_RESOURCE_ID;
    gpu_cmd(sizeof(*fl), &resp_type);
}

void cmd_gpuinfo(void)
{
    kprintf("GPU:\n");
    kprintf("  device:      %s\n", gpu_found ? "virtio-gpu found" : "not found");
    kprintf("  base:        %lx\n", gpu_found ? gpu_dev.base : 0UL);
    kprintf("  fb:          %lx (phys %lx)\n", (unsigned long)fb, (unsigned long)fb_pa);
    kprintf("  mode:        %ux%u\n", fb_w, fb_h);
    kprintf("  scanout:     %s\n", scanout_ready ? "real virtio-gpu" : "software only");
}

void cmd_gputest(void)
{
    if(!gpu_ready){ kprintf("gputest: no gpu fb\n"); return; }
    virtio_gpu_fill_rect(0,0,fb_w,fb_h,0xFF102030u);
    virtio_gpu_fill_rect(20,20,200,100,0xFF204060u);
    virtio_gpu_draw_text(30,30,"VancOs ARM64",0xFFFFFFFFu,0xFF204060u);
    virtio_gpu_draw_text(30,45,"scanout: " ,0xFFCCFFCCu,0xFF204060u);
    virtio_gpu_draw_text(95,45,scanout_ready?"real":"software",0xFFCCFFCCu,0xFF204060u);
    virtio_gpu_flush();
    kprintf("gputest: drew %ux%u framebuffer\n", fb_w, fb_h);
}
