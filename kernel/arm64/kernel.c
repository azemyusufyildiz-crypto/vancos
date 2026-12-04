#include "uart.h"
#include "lib.h"
#include "gic.h"
#include "timer.h"
#include "kheap.h"
#include "pmm.h"
#include "mmu.h"
#include "fs.h"
#include "vfs.h"
#include "block.h"
#include "ramfs.h"
#include "procfs.h"
#include "vancfs.h"
#include "sched.h"
#include "wm.h"
#include "klog.h"
#include "drivers.h"
#include "virtio_blk.h"
#include "virtio_rng.h"
#include "virtio_net.h"
#include "virtio_input.h"
#include "diag.h"
#include "syscall.h"
#include "virtio_gpu.h"
#include "fb_console.h"
#include "smp.h"
#include "vancdisplay.h"

void shell_run(void);

static inline void enable_irqs(void) { __asm__ volatile("msr daifclr, #2" ::: "memory"); }

void kernel_main(void)
{
    klog_init();
    uart_init();
    kprintf("\nVancOs ARM64 kernel 0.10-arm64-dev\n");
    kprintf("PL011 UART @ 0x09000000\n");
    kprintf("Init: heap...\n");
    kheap_init();
    kprintf("Init: PMM...\n");
    pmm_init();
    kprintf("Init: VFS/ramfs...\n");
    fs_init();
    kprintf("Init: /proc...\n");
    vfs_mount("/proc", &procfs_fs_ops, 0);
    kprintf("Init: scheduler...\n");
    sched_init();
    smp_init();
    kprintf("Init: MMU...\n");
    mmu_init();
    kprintf("Init: wm...\n");
    wm_init();
    kprintf("Init: GICv2...\n");
    gic_init();
    kprintf("Init: timer (100Hz)...\n");
    timer_init(100);
    kprintf("Init: RTC...\n");
    rtc_init();
    kprintf("Init: enable IRQs...\n");
    enable_irqs(); /* UART TX ring buffer makes timer IRQ logging safer */
    kprintf("Init: virtio probe...\n");
    virtio_probe();
    kprintf("Init: virtio-blk...\n");
    virtio_blk_init();
    kprintf("Init: vancfs (/mnt)...\n");
    {
        extern const vfs_fs_ops_t vancfs_fs_ops;
        extern int vancfs_probe(block_dev_t *dev);
        extern int vancfs_format(block_dev_t *dev);
        block_dev_t *bd = block_first();
        if(bd && vancfs_probe(bd) == 0) {
            if(vfs_mount("/mnt", &vancfs_fs_ops, bd->name) == 0) kprintf("vancfs: mounted /mnt from %s\n", bd->name);
            else kprintf("vancfs: mount failed\n");
        } else if(bd) {
            kprintf("vancfs: no fs on %s, formatting...\n", bd->name);
            if(vancfs_format(bd) == 0 && vfs_mount("/mnt", &vancfs_fs_ops, bd->name) == 0)
                kprintf("vancfs: formatted and mounted /mnt\n");
            else kprintf("vancfs: format/mount failed\n");
        } else {
            kprintf("vancfs: no block device\n");
        }
    }
    kprintf("Init: virtio-rng...\n");
    virtio_rng_init();
    kprintf("Init: virtio-net...\n");
    virtio_net_init();
    kprintf("Init: virtio-input...\n");
    virtio_input_init();
    kprintf("Init: syscall ABI...\n");
    syscall_init();
    kprintf("Init: virtio-gpu...\n");
    virtio_gpu_init();
    kprintf("Init: fb console...\n");
    fb_console_init();
    kprintf("Init: vancdisplay (experimental)...\n");
    vd_init();
    kprintf("Ready. Type 'help'.\n\n");
    shell_run();
}
