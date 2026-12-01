#ifndef VANCOS_ARM64_VIRTIO_INPUT_H
#define VANCOS_ARM64_VIRTIO_INPUT_H
int virtio_input_init(void);
int virtio_input_ready(void);
int virtio_input_get_event(unsigned short *type, unsigned short *code,
                           unsigned int *value);
void cmd_input(void);
#endif
