# VancOs ARM64 Kernel (`kernel/arm64`)

Experimental AArch64 kernel tree for QEMU `virt`. Build target: extensionless
ELF64, entry `0x40080000`.

## Status (honest)

- **Builds cleanly** with `clang --target=aarch64-unknown-none` + `ld.lld`.
- **QEMU smoke**: bu Termux cihazında `qemu-system-aarch64 11.1.3` ile `./kernel/arm64/test.sh` geçiyor (ver/help/poweroff/vdinfo akışı).
- **Önemli sınırlama**: 100Hz timer IRQ + UART/kprintf yolu QEMU’da IRQ storm oluşturuyor; bu nedenle `kernel_main` içinde `enable_irqs()` geçici kapalı. Preemptive timer IRQ/scheduler runtime aktif değil; `sched_tick`/preempt path’leri kodda var ama doğrulanmadı.
- **No real ARM hardware test** yapıldı.
- **Learning/experimental kernel skeleton**; üretim OS değil. Virtio scanout/SMP wake/GUI/disk snapshot best-effort, QEMU altında tam doğrulanmadı.

## Implemented

- Boot: EL1h (`SP_EL1`) boot path, BSS clear, VBAR vector table.
- Console: PL011 UART, `kprintf`, `klog`/`dmesg`.
- Exceptions: full 296-byte trap frame, accurate ESR/FAR/SP_EL0 save+restore,
  SVC dispatch, exception dump/halt.
- Syscalls: SVC ABI (`x0` number, `x1`-`x4` args, `x0` return):
  `write`, `exit`, `getpid`, `yield`, `sleep`, `meminfo`.
- MMU: identity map (device MMIO + normal RAM), MAIR/TCR/SCTLR, plus a small
  L3 user page table at `0x10000000` with EL0 code RO+X and stack RW+NX.
- Memory: physical page allocator (`pmm`, 32 MB arena) and real boundary-tag
  `kmalloc/kzalloc/kfree` with coalescing.
- Scheduler: preemptive round-robin driven by the CNTP 100 Hz timer IRQ;
  exception-frame context switch shared by EL1 kernel tasks and EL0 user
  tasks; `ps/spawn/spawnuser/sleep/yield`.
- EL0 tasks: `spawnuser` builds a tiny user code+stack image, maps user pages,
  enters EL0 and exercises getpid/exit via SVC.
- RAMFS/VFS: `ls/cat/write/append/mkdir/touch/rm/cd/pwd/stat` plus
  `fssave/fsload` snapshot to virtio-blk sector 1 (raw format, not a real
  on-disk filesystem).
- Virtio-MMIO: shared v1/v2 transport and split virtqueues
  (`virtio.c`) used by:
  - virtio-blk: sector read/write (`blkread`).
  - virtio-rng: real random bytes via virtqueue (`rng`).
  - virtio-gpu: display-info query, 2D resource/create/attach/scanout/
    transfer/flush; falls back to a software framebuffer when scanout setup
    fails (`gpuinfo/gputest/fbclear/fbtext`).
  - virtio-net: raw frame RX/TX probe (`netinfo/netrx/netsend`), no TCP/IP.
  - virtio-input: event queue poll (`input`).
- GUI: `gui` command runs a simple framebuffer event loop driven by
  virtio-input (ESC exits). It is not a complete window system.
- SMP: PSCI `CPU_ON` wakes CPU1-3 to per-CPU idle stacks (`smpstart/smpinfo`).
  The scheduler still runs only on CPU0.
- Diagnostics: `mem/hexdump/memtest`, `cpuinfo/uptime`, PL031 `rtc/date`,
  PSCI `reboot/poweroff`.

## VancDisplay (EXPERIMENTAL)

- `vancdisplay.c/h`: Wayland/libwayland uyumlu **değil**; VancOs native deneysel display scaffold.
- Mevcut: surface registry, damage/commit, basit compose/flush (virtio-gpu/fb), input hook noktası, `vdinfo/vddemo` shell komutları.
- Eksik: gerçek IPC protokolü, shared memory buffer, client isolation/permission, window manager policy, GPU acceleration, stabil API.

## Known gaps

- IRQ/preemption kapalı workaround nedeniyle timer-driven preemptive scheduling runtime aktif değil.
- No real ARM board validation.
- No ELF user program loader: `spawnuser` runs a hand-built demo image.
- Secondary CPUs are online but idle; no per-CPU runqueue, IPI or balancing.
- MMU is coarse (1 GB kernel block, one 2 MB user L3 region); no per-process
  address spaces, no demand paging, no full W^X policy for kernel text.
- Virtio drivers poll the used ring instead of using device IRQs; no virtio
  GPU 3D/cursor, no PCI virtio, no block partition table.
- `fssave/fsload` is a fixed-size raw snapshot, not ext4/FAT and not a journal.
- Networking has no TCP/IP stack; USB and audio drivers are absent.
- GUI event routing to `wm` windows is minimal.

## Build / Test

```sh
./kernel/arm64/build.sh
./kernel/arm64/test.sh   # SKIP when qemu-system-aarch64 is missing
```

Optional device smoke on a machine that has QEMU AArch64:

```sh
VANCOS_QEMU_EXTRA="-device virtio-gpu-device -device virtio-rng-device -device virtio-blk-device,drive=hd -drive file=disk.img,if=none,id=hd -device virtio-net-device -device virtio-mouse-device -device virtio-keyboard-device" \
  ./kernel/arm64/test.sh
```
