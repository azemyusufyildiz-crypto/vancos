# VancOs ARM64 Kernel (kernel/arm64)

Minimal/experimental AArch64 kernel for QEMU `virt` (`-machine virt -cpu cortex-a57 -nographic -kernel kernel.elf`).

## Status (honest)

- **Boots on QEMU virt** in theory (ELF64 AArch64, entry 0x40080000). This Termux environment has **no `qemu-system-aarch64`**, so runtime smoke is skipped.
- **Not a finished OS**. Many subsystems are scaffolds/best-effort.

## Implemented
- Boot: `boot.S`, linker, BSS clear, VBAR vectors.
- UART: PL011 console.
- klog: 4KB ring, `dmesg`.
- Heap: 1MB static bump allocator (`kmalloc/kzalloc`, `kfree` no-op).
- MMU: identity map 0x00000000-0x3FFFFFFF device, 0x40000000-0x7FFFFFFF normal, MAIR/TCR/TTBR0/SCTLR M+C+I.
- GICv2 + CNTP timer 100Hz IRQ.
- RAMFS: minimal in-memory fs (`ls/cat/write/append/mkdir/touch/rm/cd/pwd/stat`).
- Tasks: cooperative scheduler, `ctx_switch`, `ps/spawn/sleep/yield`.
- WM: text window buffers over UART (`wm/windows`).
- Drivers: PL031 RTC/date; virtio-mmio scan; virtio-blk legacy v1 best-effort (v2 reported unsupported); virtio-rng probe only; virtio-gpu probe + software 640x480 framebuffer + 5x7 text/fbconsole.
- Syscall: SVC EC=0x15 dispatch scaffold; `syscall` test command; EL0 user task not implemented.
- Shell commands: see `help`.

## Known gaps
- No EL0 user processes / real syscall ABI / process isolation.
- No preemptive scheduler / SMP.
- MMU map is coarse 1GB blocks; no user pages, no W^X, no allocator-backed paging.
- kfree no-op; no proper VM/PMM.
- Virtio drivers are minimal: blk only legacy v1, rng/gpu scanout not fully implemented.
- No persistent filesystem, networking, USB, real GUI scanout.
- Needs QEMU smoke tests on a machine with `qemu-system-aarch64`.

## Build / Test
```sh
./kernel/arm64/build.sh
./kernel/arm64/test.sh   # skips if qemu-system-aarch64 missing
```
