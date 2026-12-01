#include "virtio_input.h"
#include "virtio.h"
#include "lib.h"
#include "uart.h"

/* Minimal virtio-input event reader (keyboard/mouse events, no config parsing). */

typedef struct {
    unsigned short type;
    unsigned short code;
    unsigned int value;
} __attribute__((packed)) input_event_t;

static virtio_dev_t input_dev;
static virtqueue_t input_vq;
static int input_ready;
static input_event_t event_buf __attribute__((aligned(16)));

int virtio_input_init(void)
{
    input_ready = 0;
    if(virtio_find(VIRTIO_ID_INPUT, &input_dev) != 0) return -1;
    virtio_dump(&input_dev);
    if(virtio_dev_init(&input_dev, 1) != 0) return -2;
    if(virtio_queue_setup(&input_dev, 0, &input_vq) != 0) return -3;
    virtio_dev_drv_ok(&input_dev);
    input_ready = 1;
    kprintf("virtio-input: ready (mmio v%u, event queue)\n", input_dev.version);
    return 0;
}

int virtio_input_ready(void) { return input_ready; }

int virtio_input_get_event(unsigned short *type, unsigned short *code,
                           unsigned int *value)
{
    if(!input_ready) return -1;

    kmemset(&event_buf, 0, sizeof(event_buf));
    unsigned long addr = (unsigned long)&event_buf;
    unsigned int len = sizeof(event_buf);
    unsigned short flags = VQ_DESC_F_WRITE;
    unsigned int used = 0;

    if(vq_add(&input_vq, &addr, &len, &flags, 1, (unsigned int*)0) < 0) return -2;
    vq_notify(&input_vq, 0);
    if(vq_trywait(&input_vq, &used) != 0) return -3;

    if(type) *type = event_buf.type;
    if(code) *code = event_buf.code;
    if(value) *value = event_buf.value;
    return 0;
}

void cmd_input(void)
{
    unsigned short type=0, code=0;
    unsigned int value=0;
    int rc = virtio_input_get_event(&type, &code, &value);
    if(rc != 0) { kprintf("input: no event (%d)\n", rc); return; }
    kprintf("input event: type=%u code=%u value=%d\n",
            type, code, (int)value);
}
