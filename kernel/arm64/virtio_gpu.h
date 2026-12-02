#ifndef VANCOS_ARM64_VIRTIO_GPU_H
#define VANCOS_ARM64_VIRTIO_GPU_H
int virtio_gpu_init(void);
void cmd_gpuinfo(void);
void cmd_gputest(void);
int virtio_gpu_active(void);
int virtio_gpu_scanout_active(void);
unsigned int virtio_gpu_fb_w(void);
unsigned int virtio_gpu_fb_h(void);
void virtio_gpu_fill_rect(unsigned int x, unsigned int y, unsigned int w, unsigned int h, unsigned int rgba);
void virtio_gpu_draw_text(unsigned int x, unsigned int y, const char *s, unsigned int fg, unsigned int bg);
void virtio_gpu_flush(void);
#endif
