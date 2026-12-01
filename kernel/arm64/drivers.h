#ifndef VANCOS_ARM64_DRIVERS_H
#define VANCOS_ARM64_DRIVERS_H

void rtc_init(void);
void cmd_rtc(void);
void cmd_date(void);
void virtio_probe(void);
void cmd_virtio(void);

#endif
