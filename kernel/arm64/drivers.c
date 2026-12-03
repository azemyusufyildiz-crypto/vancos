#include "drivers.h"
#include "lib.h"
#include "virtio.h"

#define PL031_BASE 0x09010000UL
#define PL031_DR   (*(volatile unsigned int *)(PL031_BASE + 0x00))
#define PL031_MR   (*(volatile unsigned int *)(PL031_BASE + 0x04))
#define PL031_CR   (*(volatile unsigned int *)(PL031_BASE + 0x0C))

void rtc_init(void)
{
    /* PL031: enable if not enabled */
    PL031_CR = 1;
}

void cmd_rtc(void)
{
    unsigned int dr = PL031_DR;
    kprintf("PL031 RTC:\n");
    kprintf("  DR:  %u (0x%x)\n", dr, dr);
    kprintf("  MR:  0x%x\n", PL031_MR);
    kprintf("  CR:  0x%x\n", PL031_CR);
}

void cmd_date(void)
{
    unsigned int t = PL031_DR;
    /* Simple UTC breakdown (no leap second sophistication) */
    unsigned int sec = t % 60; t /= 60;
    unsigned int min = t % 60; t /= 60;
    unsigned int hour = t % 24; t /= 24;
    /* days since 1970-01-01 - rough Gregorian */
    unsigned long days = t;
    unsigned long year = 1970;
    while(1){
        unsigned long diy = (year%4==0 && (year%100!=0 || year%400==0)) ? 366 : 365;
        if(days < diy) break;
        days -= diy; year++;
    }
    static const unsigned short mdays[2][13] = {{0,31,59,90,120,151,181,212,243,273,304,334,365},{0,31,60,91,121,152,182,213,244,274,305,335,366}};
    int leap = (year%4==0 && (year%100!=0 || year%400==0)) ? 1 : 0;
    unsigned int month=1;
    for(int m=1;m<12;m++){ if(days < mdays[leap][m]) { month=m; break; } month=12; }
    unsigned int day = (unsigned int)(days - mdays[leap][month-1] + 1);
    kprintf("%lu-%02u-%02u %02u:%02u:%02u UTC (PL031)\n", year, month, day, hour, min, sec);
}

/* QEMU virt virtio-mmio: 32 slots at 0x0a000000, stride 0x200 */
#define VIRTIO_SLOTS 32

struct virtio_mmio {
    volatile unsigned int magic;
    volatile unsigned int version;
    volatile unsigned int device_id;
    volatile unsigned int vendor_id;
};

static const char *virtio_dev_name(unsigned int id)
{
    switch(id){
        case 0: return "invalid";
        case 1: return "net";
        case 2: return "block";
        case 3: return "console";
        case 4: return "rng";
        case 5: return "balloon";
        case 8: return "scsi";
        case 9: return "9p";
        case 16: return "gpu";
        case 18: return "input";
        default: return "unknown";
    }
}

void virtio_probe(void)
{
    int found=0;
    for(int i=0;i<VIRTIO_SLOTS;i++){
        unsigned long base = VIRTIO_MMIO_BASE + (unsigned long)i*VIRTIO_MMIO_STRIDE;
        volatile unsigned int *regs = (volatile unsigned int*)base;
        unsigned int magic = regs[0];      /* 0x74726976 */
        unsigned int version = regs[1];    /* 0x04 */
        unsigned int dev = regs[2];        /* 0x08 */
        unsigned int vendor = regs[3];     /* 0x0c */
        if(magic != 0x74726976) continue;
        if(dev == 0) continue;
        kprintf("virtio[%d] @ %lx: ver=%u dev=%u(%s) vendor=%x\n", i, base, version, dev, virtio_dev_name(dev), vendor);
        found++;
    }
    kprintf("virtio: %lu IRQs acknowledged\n", virtio_irq_count());
    if(!found) kprintf("virtio: no devices found\n");
}

void cmd_virtio(void)
{
    kprintf("Virtio-MMIO scan (QEMU virt):\n");
    virtio_probe();
}
