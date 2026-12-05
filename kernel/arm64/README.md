# VancOs ARM64 Kernel (`kernel/arm64`)

Experimental AArch64 kernel tree for QEMU `virt`. Build target: .if
ELF64, entry `0x40080000`.

[English](README.md) | [Türkçe](README.tr.md)

## Status (honest)

- **Builds cleanly** with `clang --target=aarch64-unknown-none` + `ld.lld`.
- **QEMU smoke**: on this Termux device, `./kernel/arm64/build.sh` and `./kernel/arm64/test.sh` pass with `qemu-system-aarch64 11.1.3`.
- **Timer IRQ/preemption (experimental)**: `enable_irqs()` is on; CNTP PPI30 is enabled in GIC. Handler flow: `tval reload -> gic_eoi -> sched_tick/schedule`. Shell polling tick removed. QEMU smoke covers `spawn/sleep/spawnuser/execelf`; no stress/long-run or real ARM hardware validation.
- **ELF64 loader (experimental, minimal)**: `execelf` loads static `ET_EXEC` AArch64 segments from RAMFS; user stack is mapped as a separate RW+NX page. Loader policy: ELF64 little-endian/version and AArch64 `ET_EXEC` only; the entry point must be 4-byte aligned and lie inside a file-backed, executable `PT_LOAD` segment; RWX (`PF_W|PF_X`) segments are rejected outright (strict W^X, not silently de-Xed). `fork/wait/spawn/exec` works; `fork` copies every page (no COW) and `exec` replaces the image in place at fixed VA. No argv/env, relocation, or dynamic linker. Per-process TTBR0/ASID isolation and SMP TLB shootdown exist; the scheduler runs tasks on all online CPUs from a shared locked task table (per-CPU current task + idle task).
- **Stage 01/02 hardening (experimental, smoke-tested)**: PMM stats + invalid/double-free checks; MMU user map/unmap/address validation and W^X rejection; per-process user address spaces with a 16-bit generation/slot TTBR0/ASID scheme (generation rollover and wrap refusal while ASes are live are tested); SGI TLB shootdown for SMP ASID teardown (3 acks on 4 CPUs); EL0 sync faults terminate the offending task instead of halting the kernel; syscall ABI validation with `-errno` returns; anonymous `mmap/munmap/brk` inside a 1MB user window with rollback/reclaim tests; real `fork/wait/spawn/exec` for static `ET_EXEC` (fork copies every page, no COW; exec replaces the image in place at fixed VA; no argv/env); ELF64 loader validates magic/class/machine/version/phdr/bounds/alignment/overlap, entry-in-executable-segment and strict W^X; failed loads roll back pages/ASID. `elftest` covers malformed `filesz>memsz`, entry outside an executable segment, entry inside a non-executable segment, and an RWX segment. Missing: COW/demand paging, argv/env, guard pages, full resource ownership, per-CPU runqueue/load balancing.
- **VancFS v3 (experimental)**: custom persistent filesystem on virtio-blk mounted at `/mnt`; 1 KB blocks, primary+backup superblock, inode/data bitmaps, inode table, direct+single-indirect blocks, metadata redo journal, and mount-time journal replay + fsck. Not ext2/FAT; no permissions/uid-gid, symlinks, rename, hardlinks, or write-barrier/FUA crash guarantee.
- **No real ARM hardware test**.
- **Learning/experimental skeleton**; not a production OS. Virtio IRQ/timeout and RAMFS snapshot hardening are incomplete. SMP scheduling works in QEMU `-smp 4` smoke tests but has no load balancing and only light stress coverage.

## Implemented

- **Boot**: EL1h (`SP_EL1`), BSS clear, VBAR vector table.
- **Console**: PL011 UART, `kprintf`, `klog`/`dmesg`.
- **Exceptions/SVC**: 296-byte trap frame, ESR/FAR/SP_EL0 save/restore, SVC dispatch. Unknown EL0 SVC terminates task (experimental hardening).
- **Syscall ABI** (`x0` number, `x1-x4` args, `x0` return): `write`, `exit`, `getpid`, `yield`, `sleep`, `meminfo`, `open/close/read`, `mmap/munmap/brk`, `gettime`, `fork/wait/spawn/exec`.
- **MMU**: identity map for device MMIO + normal RAM, MAIR/TCR/SCTLR; small L3 user page table at `0x10000000`, EL0 code RO+X, stack RW+NX.
- **Memory**: PMM (32 MB arena) and boundary-tag `kmalloc/kzalloc/kfree` with coalescing.
- **Scheduler**: CNTP 100 Hz PPI30 IRQ preemptive tick/schedule (experimental). Exception-frame context switch shared by EL1 kernel and EL0 user tasks; `ps/spawn/spawnuser/sleep/yield`. Tasks are scheduled on all online CPUs from one spinlock-protected task table; each CPU has its own `current` task and idle task. No per-CPU runqueue or load balancing.
- **EL0/ELF64**: `spawnuser` runs a tiny demo image through the EL0 SVC flow. `execelf /bin/helloelf` loads a static ET_EXEC AArch64 ELF from RAMFS, maps user stack, runs `ic iallu`, enters EL0. `/bin/forktest` forks, waits, and reaps child status 42; `/bin/spawntest` and `/bin/exectest` smoke the spawn/exec paths.
- **RAMFS/VFS**: `ls/cat/write/append/mkdir/touch/rm/cd/pwd/stat` + `fssave/fsload` (virtio-blk sector 1, raw snapshot; not a real FS).
- **Virtio-MMIO**: v1/v2 transport and split virtqueues. Modern (v2) devices must offer and accept `VIRTIO_F_VERSION_1` (bit 32) before `FEATURES_OK`; other optional features stay off. blk/rng/gpu/net/input best-effort; rng/blk IRQ ack + timer timeout/recover, but no full IRQ-driven multi-queue path.
- **GUI/VancDisplay**: `gui` simple framebuffer event loop; VancDisplay is not Wayland-compatible, experimental native scaffold (`vdinfo/vddemo/vdmove/vdclose/vdfocus`).
- **SMP**: PSCI `CPU_ON` wakes CPU1-3; each secondary runs `mmu_cpu_init` + GIC/timer init and enters the scheduler. `smpstart`/`smpinfo`/`sched_print_cpus`; SGI TLB shootdown is broadcast to secondaries. Verified in `tests/kernel/run-smp.sh` (`-smp 4`).
- **Diagnostics**: `mem/hexdump/memtest`, `cpuinfo/uptime`, PL031 `rtc/date`, PSCI `reboot/poweroff`.

## VancDisplay (EXPERIMENTAL)

- `vancdisplay.c/h`: **not** Wayland/libwayland compatible.
- Present: surface registry, damage/commit, simple z-order/focus/visible/event queue, compose/flush, virtio-input poll hook, `vdinfo/vddemo/vdmove/vdclose/vdfocus`.
- Missing: real IPC, shared memory buffers, client isolation/permission, full WM policy, GPU acceleration, stable API.

## Stage 01/02 hardening (current pass)

- **PMM**: allocation stats, invalid/double-free detection, range pre-validation before `pmm_free_pages`.
- **MMU**: `mmu_map_user_page` returns errors; W^X rejected; `mmu_unmap_user_page`, `mmu_user_page_present`, `mmu_user_addr_valid(write-aware)`, `mmu_get_info`.
- **Address spaces**: initial per-process user `L0/L1/L2/L3`, TTBR0+ASID switch on schedule, ELF load in isolated AS, `mmu_as_destroy` cleanup on task exit. Smoke-tested; not a full isolation proof.
- **Exceptions**: EL0 synchronous faults are dumped and terminate the offending task; kernel halts only on fatal/non-isolatable paths.
- **Syscalls**: negative `-errno` returns, user pointer/path validation via MMU, `SYS_GETTIME`, anonymous `SYS_MMAP`/`SYS_MUNMAP`/`SYS_BRK` in the heap window, real `fork/wait/spawn/exec`.
- **ELF64**: validates ELF64/class/machine/type/phentsize/phnum/overflow/OOB/entry/alignment/overlap/PT_LOAD; static ET_EXEC only.
- **Tests/docs**: `tests/kernel/run-smoke.sh` (single-CPU, includes unmapped EL0 read -> task terminated), `tests/kernel/run-smp.sh` (`-smp 4`, PSCI online + cross-CPU scheduling/fork/exec), `docs/kernel/stage01-audit.md`.

## SMP runtime scheduler (current pass)

- `smpstart` wakes CPU1-3 through PSCI `CPU_ON`. Each secondary calls `mmu_cpu_init`, `gic_secondary_init`, `timer_cpu_start` and `sched_cpu_online`, then joins the same scheduler as CPU0. `smpinfo` shows the online mask; `sched_print_cpus()` dumps each CPU's current task.
- One IRQ-save-spinlock-protected task table (`TASK_MAX=16`) is shared by all CPUs; each CPU has its own `current_id`, `need_switch`, current AS and idle task. `running_on`, `is_idle` and `affinity` track task placement.
- `sched_resume` moves SP to the next task's persistent kernel stack and calls `sched_switch_complete` there. The old task's `running_on` is cleared only after that, avoiding a cross-CPU stack-reuse race. `TASK_EXITING` keeps a task alive until its CPU finishes switching away.
- Each CPU programs its own CNTP PPI30. `timer_ticks()` uses the shared CNTPCT counter, so sleeps use a common wall clock; per-CPU IRQ counts are statistics only.
- PMM, kheap and ASID allocation use IRQ-save spinlocks. AS teardown uses asynchronous SGI TLB shootdown and is never called while a scheduler/MMU lock is held.
- `kprintf` formats into a 512-byte local buffer and emits one `uart_write` under a global console lock; the UART TX ring has its own lock. This removed cross-CPU line interleaving and stale-ring replay (which looked like a second boot). `mmutest`/`mmaptest` mask IRQs around manual TTBR0 switches.
- `-mstrict-align` is required in `build.sh`; without it an unaligned 64-bit store in `sched_init` caused a QEMU data abort. `-mgeneral-regs-only` is required too: the trap frame saves only `x0..x30`, so SIMD/FP registers are not preserved across IRQ/context switches; `build.sh` fails if the linked kernel contains SIMD/FP instructions.

Validation on this device (`qemu-system-aarch64 11.1.3`, `virt/cortex-a57`, 256 MB):

| Command | Result |
|---|---|
| `./build.sh` | PASS, no warnings |
| `./test.sh` (1 CPU) | PASS |
| `../../tests/kernel/run-smoke.sh` (1 CPU) | PASS |
| `../../tests/kernel/run-smp.sh` (`-smp 4`) | PASS, 5/5 consecutive runs |
| `../../tests/kernel/run-vfs.sh` (1 CPU) | PASS |
| `../../tests/kernel/run-vancfs.sh` | PASS (2-boot persistence) |
| `../../tests/kernel/run-vancfs-smp.sh` (`-smp 4`) | PASS (9 boots: stress, journal replay, fsck repair, backup superblock) |
| `../../tests/kernel/run-vancfs-modern.sh` (`-smp 4`, `force-legacy=false`) | PASS (v2 transport + VIRTIO_F_VERSION_1) |

`run-smp.sh` verifies CPU1-3 online, `tlbshoot` 3 acks, `asidtest`, demo tasks on multiple CPUs (`[k* cpu*]`), `forkwait` status 42, `spawntest`, `exectest`, and no unexpected exception/halt.

Not proven: real ARM hardware, long-run/stress, per-CPU runqueues/work stealing/IPI preemption/load balancing, secondary-CPU failure recovery.

## VancFS v3 (experimental)

- **Layout**: block 0 superblock, block 1 backup superblock, inode bitmap, data bitmap, inode table, journal (header + 32 slots), then data. 1 KB blocks, 128-byte inodes, 64-byte dirents, direct + single-indirect addressing.
- **Journal (metadata redo log)**: `journal_begin` marks the journal dirty and bumps the sequence; `journal_stage` writes slot data first, then the header (magic/seq/slot magic/target/checksum); `journal_commit` validates each slot checksum and replays it to its target. It clears the journal only after every target write succeeds: a partial replay stays dirty for the next mount to retry, and mount refuses instead of continuing with missing metadata. Mount replays a dirty journal before fsck. Journal overflow commits and starts a new batch. `vancfs.debug_failcommit` injects one target-write failure for the test.
- **fsck**: loads inode table and bitmaps into memory, validates inode types and block pointers (bounds + duplicate-block detection), validates dirents (dangling/duplicate/empty names), ensures `.`/`..`, computes reachability from root, reconnects unreachable inodes to `/lost+found` (directories before files), rebuilds bitmaps, link counts and free counters, and writes metadata back through the journal. If the primary superblock checksum is bad, mount falls back to the backup superblock.
- **Commands**: `mkfs.vancfs`, `vancfs.mount`, `fsck.vancfs`/`fsck`, `vancfs.stress N` (concurrent kernel VFS workers), `vancfs.debug_dirty`, `vancfs.debug_corrupt`, `vancfs.debug_badsb`.
- **Validation**: `tests/kernel/run-vancfs.sh` (4 boots: persistence, append/remove, injected commit failure + journal replay) and `tests/kernel/run-vancfs-smp.sh` (9 boots, `-smp 4`) PASS: 4-CPU VFS/VancFS stress, dirty-journal replay, corruption injection (dangling dirent + orphan inode), fsck repair + `/lost+found`, idempotent second fsck, and primary-superblock loss + backup recovery.
- **Limits**: all VancFS operations serialize on one IRQ-save spinlock; no write barriers/FUA, `fsync`, rename, hardlink, symlink, permissions or directory indexing; journal is small (32 slots) and fsck is experimental, not a production checker.

## Known gaps

- Per-process TTBR0/ASID isolation is **experimental**; generation/slot and SMP TLB shootdown are smoke-tested, not a full proof. Missing: COW/demand paging, cross-process memory access proof tests, guard pages, shared-memory primitives.
- PPI30 IRQ preemption works in QEMU smoke; missing stress/long-run, GIC/timer edge-case coverage, and real ARM hardware validation.
- The ELF loader does not switch TTBR0 (it maps into an explicit AS), so timer preemption during load cannot mix address spaces.
- ELF64 loader is minimal: static ET_EXEC only, no argv/env/relocation/dynamic linker; `fork/wait/spawn/exec` exist (fork is a full copy, no COW). RWX segments are rejected; a non-executable entry or an entry outside every file-backed executable `PT_LOAD` is refused before EL0. Failed PT_LOAD rolls back mapped pages and the ASID in the smoke test, but full transaction/resource ownership is not implemented.
- Secondary CPUs are online and schedule tasks, but there is no per-CPU runqueue, work stealing, IPI-based preemption or load balancing. A crashed/hung secondary is not recovered.
- MMU is coarse (1 GB kernel block, 2 MB user L3); no demand paging or COW.
- Virtio drivers poll used ring; no device IRQ, no GPU 3D/cursor, no PCI virtio, no block partition table.
- VancFS is experimental: metadata redo journal without write barriers/FUA, single global writer lock, small journal, and a home-grown fsck. No permissions/uid-gid, symlinks, rename, hardlinks or directory indexing. `fssave/fsload` remains a legacy raw snapshot.
- `fssave/fsload` is a raw fixed snapshot; no magic/version/checksum hardening.
- No TCP/IP, USB, audio. GUI/VancDisplay event routing and policy are minimal.

## Build / Test

```sh
./kernel/arm64/build.sh
./kernel/arm64/test.sh   # SKIP when qemu-system-aarch64 is missing
```

Optional device smoke:

```sh
VANCOS_QEMU_EXTRA="-device virtio-gpu-device -device virtio-rng-device -device virtio-blk-device,drive=hd -drive file=disk.img,if=none,id=hd -device virtio-net-device -device virtio-mouse-device -device virtio-keyboard-device" \
  ./kernel/arm64/test.sh
```

The full QEMU harness (portable temp dirs, QEMU exit-code checks, failure logs and per-script scope) is documented in [`tests/kernel/README.md`](../../tests/kernel/README.md).
