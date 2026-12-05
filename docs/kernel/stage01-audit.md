# VancOs ARM64 Kernel - Stage 01 Audit

Date: 2026-12-02
Scope: `kernel/arm64` (active ARM-only kernel path in this repo). Legacy/compat x64 paths were inspected only for repository awareness; Stage 01 work targets ARM64 kernel.

## Summary

Stage 01 goal is stabilization and process isolation. The current ARM64 kernel boots in QEMU and has experimental building blocks, but most isolation/security requirements are incomplete. This document records the pre-change audit baseline.

## Repository / Build / Test

| Area | Status | Evidence | Notes |
|---|---|---|---|
| Kernel source structure | Partially implemented | `kernel/arm64/*.c,h,S` | Flat structure; no `mm/`, `proc/`, `arch/` separation yet. |
| Build system | Partially implemented | `kernel/arm64/build.sh`, `kernel/arm64/linker.ld` | Simple clang+ld.lld script; builds kernel.if; no dedicated test targets. |
| QEMU smoke test | Partially implemented | `kernel/arm64/test.sh` | Boots and checks command presence; not a pass/fail isolation suite. |
| Docs | Missing | `docs/kernel/` absent before Stage 01 | Only README-level notes existed. |
| Kernel test suite | Missing | `tests/kernel/` absent before Stage 01 | No dedicated memory/process/ELF/isolation tests. |

## Boot / CPU / Exceptions

| Subsystem | Status | Evidence | Risk / Gap |
|---|---|---|---|
| ARM64 boot | Partially implemented | `boot.S`, `linker.ld` | CPU0 continues, others WFE; BSS zeroed; FP enabled. No memory map handoff from boot env. |
| Exception vectors | Partially implemented | `vectors.S` | 128-byte slots fixed; sync/irq share save/restore. No dedicated user fault recovery path. |
| Exception handling | Unsafe | `exception.c` | SVC handled; other sync exceptions dump and halt whole system; EL0 faults not isolated. |
| IRQ/timer/GIC | Partially implemented | `irq.c`, `gic.c`, `timer.c` | PPI30 preemption works in smoke tests; no stress/robustness evidence. |
| SMP | Experimental, smoke-tested | `smp.c`, `sched.c`, `boot.S` | CPU1-3 online, per-CPU current/idle, tasks scheduled from a shared locked table; no per-CPU runqueue/balancing, no secondary failure recovery. |

## Memory Management

| Subsystem | Status | Evidence | Risk / Gap |
|---|---|---|---|
| PMM | Unsafe/Minimal | `pmm.c`, `pmm.h` | Fixed 32MB arena at `0x41000000`, bitmap alloc/free, no reserved regions, no double-free detection, no stats beyond used/free, no bounds/ownership metadata. |
| MMU/VMM | Unsafe/Minimal | `mmu.c`, `mmu.h` | Identity map kernel 1GB block + device 2MB blocks + single shared L3 user window. No per-process address spaces, no unmap/permission-change API, no TLB maintenance for per-ASID, no page-table reclamation. |
| W^X enforcement | Partially implemented | `mmu.c` takes writable/executable args; `elf64.c` clears X when W | Not enforced globally by MMU API; existing mappings not audited; device/user/kernel policy incomplete. |
| Memory permissions | Unsafe | `mmu.c` | Kernel mapped as 1GB block EL1 RWX-ish normal block; no NX/kernel text separation; user pages share global L3 table. |
| Kernel heap | Partially implemented | `kheap.c` | Boundary-tag first-fit, coalesces, frees; static 1MB arena; no double-free poisoning/debug assertions, no guard/canaries, no OOM stats beyond counters. |

## Process / Scheduling / Syscalls

| Subsystem | Status | Evidence | Risk / Gap |
|---|---|---|---|
| Process/task model | Partially implemented | `sched.h`, `sched.c` | Task slots contain frame/stack/user pages/fds; missing PID lifecycle/parent-child/zombie/resource ownership/exit status/full cleanup. |
| Context switching | Partially implemented | `vectors.S`, `trap.h`, `sched.c` | Frame save/restore for GPR+ELR/SPSR/ESR/FAR/SP_EL0; FP/SIMD state not saved per task; no documented layout beyond trap.h. |
| Scheduler | Partially implemented | `sched.c`, `timer.c`, `irq.c` | Preemptive RR across online CPUs, sleep/yield/exit, per-CPU idle; no priority, per-CPU runqueues, work stealing or load balancing; light stats. |
| Syscall ABI | Unsafe/Incomplete | `syscall.c`, `syscall.h` | SVC dispatch exists; only basic syscalls; arg validation incomplete; no consistent errno ABI; no mmap/munmap/brk/gettime; old/new write compat hack. |
| User mode EL0 | Partially implemented | `sched.c`, `mmu.c`, `syscall.c` | spawnuser and ELF exec enter EL0; user VA window shared/global; no per-process TTBR0/ASID; no fault isolation. |

## ELF / FS / Userland

| Subsystem | Status | Evidence | Risk / Gap |
|---|---|---|---|
| ELF64 loader | Unsafe/Minimal | `elf64.c` | Validates basic magic/machine/type/phdr bounds; static ET_EXEC only; loads into shared user VA window; no overlap checks, no full alignment checks, no BSS semantics beyond memsz zero fill, no cleanup on failure, no user stack argc/argv/env layout. |
| RAMFS | Experimental | `fs.c` | In-memory tree with virtio snapshot v2 checksum; fixed node/path limits; no VFS layer, no permissions, no persistent storage beyond snapshot image. |
| FD model | Minimal | `sched.c`, `syscall.c` | Per-task fd table holds fs_node_t*; open/read/close minimal; no ownership/refcount; rm can create dangling fd risk; no errno/flags model. |

## Drivers / Display

| Subsystem | Status | Evidence | Risk / Gap |
|---|---|---|---|
| Virtio | Experimental | `virtio*.c` | Polling paths; limited error/timeout handling. |
| VancDisplay/GUI | Experimental | `vancdisplay.c`, `gui.c`, `wm.c` | Native scaffold; no IPC/shared buffer/security/isolation contract. |

## Highest-Priority Stage 01 Gaps

1. No per-process address-space isolation (shared L3 user window, global user mappings).
2. EL0 faults halt kernel (`exception.c`), violating user fault isolation.
3. PMM/MMU lack reserved-region tracking, robust map/unmap/permission APIs, and safety checks.
4. Syscall validation/ABI incomplete; missing required syscalls or stubs with clear not-implemented behavior.
5. ELF loader accepts minimal cases but lacks strong validation/cleanup/permission discipline.
6. No Stage 01 test suite/docs proving behavior.

## Planned Stage 01 Increment (realistic)

Given codebase size and safety constraints, Stage 01 will be implemented incrementally:

- Add audit/docs and test harness.
- Harden PMM/MMU APIs and add W^X/validation checks where feasible.
- Isolate EL0 synchronous faults to terminating current task (single-core, shared user VA window remains a documented limitation until per-process TTBR0/ASID lands).
- Improve syscall argument validation and add required syscall IDs/stubs with documented errors.
- Harden ELF loader validation and cleanup.
- Add QEMU-run kernel self-tests/smoke tests with explicit PASS/FAIL.

Items not fully solvable in this pass will be reported honestly as partial/not implemented.


## Update 2026-12-03 (post Stage 01/02 increments)

This section supersedes the baseline rows above where they conflict.

- Per-process user address spaces exist (`mmu_as_t`, TTBR0 + ASID bitmap). ASIDs are allocated/freed; `mmutest` proves same-VA isolation. SMP TLB shootdown and ASID generation/rollover hardening are still missing.
- EL0 synchronous faults terminate the offending task; the kernel remains alive in smoke tests.
- Syscall ABI returns `-errno`. Anonymous `mmap/munmap/brk` are implemented in a fixed 1MB user window with rollback/reclaim; `fork/exec/wait/spawn` remain `ENOSYS`.
- Failed ELF `PT_LOAD` paths roll back mapped pages and the ASID (`elftest` checks PMM and ASID counts). Full transaction/resource ownership and argv/env are still missing.
- `tests/kernel/run-smoke.sh` and `kernel/arm64/test.sh` now fail on missing PASS markers or an unexpected QEMU exit status instead of suppressing errors.
- Still open: UEFI-memory-map PMM, virtio IRQ-driven I/O/recovery, persistent VFS, SMP scheduler, real fork/exec/wait, VancDisplay IPC/client isolation.

## Update 2026-12-03 (fork/wait/spawn/exec + ASID/SMP + Virtio)

This section supersedes the earlier update where they conflict. Evidence: `kernel/arm64/build.sh`, `kernel/arm64/test.sh`, `tests/kernel/run-smoke.sh`, plus manual QEMU runs listed below.

- **Process lifecycle**: `SYS_FORK` clones the caller's AS with `mmu_as_clone`, returns 0 in the child, and the child exits with a status. `SYS_WAIT` blocks in one-tick retries, reaps only the caller's children, and copies the exit status to user memory. `sched_exit_current(status)` stores a zombie status and wakes a matching parent. `/bin/forktest` prints `forkwait-child`/`forkwait-parent` and the parent exits with the reaped status; `ps` shows `status=42`.
- **Spawn/exec**: `SYS_SPAWN` loads a static `ET_EXEC` ELF into a fresh AS and starts it as a child. `SYS_EXEC` replaces the current image in place at its fixed VAs, destroys the old AS, and reinitializes the live frame. `/bin/spawntest` and `/bin/exectest` pass in both smoke scripts. Limits: no argv/env, no relocations, no dynamic linker, fixed-VA `ET_EXEC` only, fork copies every page (no COW).
- **Loader preemption safety**: the ELF loader now maps into an explicit `mmu_as_t` instead of switching TTBR0, so a timer IRQ that schedules another task mid-load cannot redirect mappings into the wrong AS. `SYS_EXEC` commits the AS swap with interrupts masked.
- **ASID generation/rollover**: 16-bit ASIDs are split into an 8-bit generation and an 8-bit slot. A full generation rotates to untouched bitmap bits; wrap is refused while any AS is live. `asidtest` makes 256 ASes and reports `made=256 start_gen=1 gen=2 live_before_free=256 live_after=0`; repeated runs advance the generation.
- **SMP TLB shootdown**: `mmu_as_destroy` invalidates the ASID and broadcasts SGI 0 to online secondaries. With `smpstart` + `-smp 4`, `tlbshoot` reports 3 acks and `asidtest` still passes. At that point the scheduler was still CPU0-only and secondary CPUs stayed idle (superseded by the next section).
- **Virtio-MMIO**: legacy v1 (`GuestPageSize=0x028`, `QueueAlign=0x03c`, `QueuePFN=0x040`) and modern v2 (queue select/max/num/ready/desc/avail/used) layouts are handled, with a two-page resident ring, IRQ INTID `48+slot`, and `virtio-rng`/`virtio-blk` timeout+recover. `virtio` reports acknowledged IRQs; `rngreset` passes on v1 and with `-global virtio-mmio.force-legacy=false`.
- **Console atomicity**: `kprintf` masks DAIF while formatting a line, so timer-driven task switches no longer interleave partial lines (this previously broke smoke-string matching).
- **Still open**: SMP scheduler/runqueues, COW/demand paging, argv/env and dynamic linking, persistent VFS (RAMFS remains; `fssave/fsload` is a raw virtio-blk snapshot), full IRQ-driven Virtio with fault injection, and VancDisplay IPC/shared buffers/client isolation/stable API. VancDisplay is still not Wayland-compatible.

## Update 2026-12-03 (SMP runtime scheduler)

This section supersedes the "scheduler is CPU0-only" statements above. Evidence: `kernel/arm64/build.sh`, `kernel/arm64/test.sh`, `tests/kernel/run-smoke.sh`, and `tests/kernel/run-smp.sh` (`-smp 4`).

- **Per-CPU scheduler**: the shared task table is protected by an IRQ-save spinlock; each CPU keeps its own `current_id`, `need_switch` and current address space, and each CPU has its own idle task. `TASK_MAX` is 16, with `running_on`, `is_idle` and `affinity` fields. Secondary CPUs run `mmu_cpu_init` + `gic_secondary_init` + `timer_cpu_start` + `sched_cpu_online` before entering the scheduler.
- **Safe cross-CPU switches**: `sched_switch_complete` runs on the new stack after `sched_resume`; `running_on` is only cleared once the old CPU has fully switched away. Each task slot keeps a persistent kernel stack, avoiding a cross-CPU stack-reuse race.
- **Exit/reap**: `TASK_EXITING` is an intermediate state so a task that is still running on another CPU is not freed or reused; reaping happens only after the switch completes.
- **Per-CPU time**: each CPU programs its own CNTP PPI30; `timer_ticks()` uses the shared CNTPCT counter so sleeps use a common wall clock. Per-CPU IRQ counts are statistics only.
- **SMP-safe allocators/MMU**: `pmm.c`, `kheap.c`, and the ASID allocator use IRQ-save spinlocks; AS teardown uses asynchronous SGI TLB shootdown and is never called while holding a scheduler/MMU spinlock.
- **Console**: `kprintf` formats into a local buffer and emits the whole line through one `console_lock`-protected `uart_write`; the UART TX ring has its own lock. This removes the cross-CPU interleaving/stale-ring replay that previously looked like a second boot.
- **Verification**: `tests/kernel/run-smp.sh` checks CPU1-3 online, `tlbshoot` with 3 acks, `asidtest`, cross-CPU demo tasks (`[k* cpu*]`), `forkwait` status 42, `spawntest`, `exectest`, and absence of unexpected exceptions. The script passed 5 consecutive runs after the console fix; single-CPU smoke still passes.
- **Still open**: no per-CPU runqueue, work stealing, IPI-based preemption or load balancing; no secondary-CPU failure recovery; COW/demand paging, argv/env, a real persistent disk filesystem, full IRQ-driven Virtio, and VancDisplay IPC/client isolation remain open.

## Update 2026-12-04 (VFS foundation)

- **VFS layer**: `vfs.c/h` provides mount table, path normalization, `lookup/open/read/write/mkdir/unlink/readdir/stat`, and per-file vnode operations. Old `fs_*` API remains as a compatibility shim over VFS for existing kernel/ELF/shell callers.
- **Backends**: `ramfs.c` mounts at `/` and seeds `/dev /proc /tmp /etc /home /bin /mnt` and test ELFs; `procfs.c` mounts at `/proc` with generated `cpuinfo/meminfo/uptime/mounts/ps`.
- **Block layer**: `block.c/h` is a small block-device registration/read/write abstraction; virtio-blk is the intended backend, with the old raw snapshot path still used by `fssave/fsload`.
- **Validation**: `build.sh` clean, `test.sh` PASS, `run-smoke.sh` PASS, `run-vfs.sh` PASS (mounts, `/proc`, file create/read/append/stat/rm, fssave/fsload, ELFs present), `run-smp.sh` PASS.
- **Still open**: a real on-disk filesystem (FAT/ext-like) with journal/integrity beyond raw snapshot, permissions/uid/gid, fd-backed `open/read/write` syscalls for userland beyond the current minimal fd table, mount of persistent virtio-blk as root/home, and VFS locking for concurrent mutation.

## Update 2026-12-05 (VancFS v3 journal/fsck + heavy SMP)

Evidence: `kernel/arm64/build.sh`, `kernel/arm64/test.sh`, `tests/kernel/run-smoke.sh`, `tests/kernel/run-smp.sh`, `tests/kernel/run-vancfs.sh`, `tests/kernel/run-vancfs-smp.sh` (`-smp 4`). All PASS on this device.

- **VancFS v3 layout**: 1 KB blocks; block 0 primary superblock, block 1 backup superblock, inode bitmap, data bitmap, inode table, journal (header + 32 slots), then data. 128-byte inodes (`_Static_assert`-checked) and 64-byte dirents; direct + single-indirect block addressing. Mounted at `/mnt` on virtio-blk; `/` remains RAMFS.
- **Metadata journal**: `journal_begin` marks the journal dirty and bumps the sequence; `journal_stage` writes slot data first, then the header (magic/seq/slot magic/target/checksum); `journal_commit` validates slot checksums and replays them to their targets. The journal is cleared only after *every* target write succeeds; a partial replay leaves it dirty for the next mount to retry, and a failed replay makes mount refuse rather than continue with missing metadata (see the later journal-durability update). A full journal commits the current batch and starts a new one. Mount replays a dirty journal before fsck. `vancfs_write/truncate/create/unlink` check `journal_begin`/`journal_commit` (and metadata write) return values; failures are propagated to the caller.
- **fsck**: loads the inode table and bitmaps, validates inode types and block pointers (bounds + duplicate-block detection), validates dirents (dangling/duplicate/empty names), ensures `.`/`..`, computes reachability from root, reconnects unreachable inodes to `/lost+found` (directories before files), rebuilds bitmaps, link counts and free counters, and writes metadata back through the journal. Primary-superblock checksum failure falls back to the backup superblock; `vancfs_probe` accepts a valid backup so boot does not reformat.
- **SMP safety**: all VancFS metadata mutation takes one IRQ-save spinlock; inode state is refreshed under that lock; virtio-blk IO is serialized by a global IRQ-save lock.
- **Tests**: `run-vancfs-smp.sh` uses 9 boots under `-smp 4`: format + two 4-worker stress rounds, reboot persistence/append, dirty-journal replay, corruption injection (dangling dirent + orphan inode), fsck repair + `/lost+found` + idempotent second fsck, primary-superblock loss + backup recovery, final clean mount. `vancfs.stress N` runs concurrent kernel VFS workers doing create/write/read/verify/unlink in per-worker directories and then asserts fsck is clean.
- **Still open**: no write barriers/FUA/`fsync`, no power-loss guarantee, no permissions/uid-gid, symlinks, rename, hardlinks or directory indexing; journal is small and fsck is experimental; all VancFS operations serialize on one lock (no parallel FS throughput); persistent FS is `/mnt` only, root stays RAMFS; userland FS syscall surface remains minimal.

## Update 2026-12-05 (modern virtio-mmio v2 feature negotiation)

- **Bug fixed**: `virtio_dev_init()` used to accept zero driver features. Modern (v2) virtio-mmio devices require `VIRTIO_F_VERSION_1` (bit 32, bit 0 of feature word 1); the driver now reads both feature words, refuses a v2 device that does not offer it, and writes only that bit back before `FEATURES_OK`. Legacy v1 devices still accept zero features.
- **Diagnostics**: `virtio_dump` selects and prints both feature words (`features=hi:lo`).
- **Validation**: `tests/kernel/run-vancfs-modern.sh` boots with `-global virtio-mmio.force-legacy=false` under `-smp 4`, verifies `ver=2`, `virtio-blk: ready (mmio v2`, format/mount, 4-worker stress and clean fsck across a reboot. Legacy `run-vancfs.sh`, `run-vancfs-smp.sh`, `test.sh`, `run-smoke.sh`, `run-smp.sh` and `run-vfs.sh` still PASS.
- **Still open**: optional features (indirect descriptors, event idx, multiqueue, IOMMU/ACCESS_PLATFORM) are not negotiated; virtio is still polled/best-effort and QEMU-only.

## Update 2026-12-05 (ELF64 loader validation hardening)

- **Entry validation**: `elf_load_into` now requires `e_entry` to be 4-byte aligned and to lie inside a file-backed (`p_filesz`), executable (`PF_X`) `PT_LOAD` segment. An entry in BSS, data, a non-executable segment, or outside every segment is rejected (`-21`) before EL0. The old check only verified the 1 MB user VA window.
- **Strict W^X**: `load_segment` rejects `PF_W|PF_X` segments with `-20` instead of silently clearing the execute bit. This makes the policy explicit: RWX images are malformed/untrusted and never mapped.
- **Header validation**: added `EI_DATA` little-endian, `EI_VERSION`, and `e_version` checks alongside the existing magic/class/machine/`ET_EXEC`/phdr bounds/alignment checks.
- **Tests**: `cmd_elftest` now runs four negative images — `filesz>memsz`, entry outside all segments, entry inside an RW segment, and an RWX segment — and verifies every load is rejected with no page or ASID leak. `test.sh` and `run-smoke.sh` PASS.
- **Stress diagnostics**: `vancfs.stress` now reports failure classes (`create/write/readopen/readval/unlink`). The intermittent `readval` failure was traced to SIMD/FP vectorization in the kernel (see the 2026-12-05 harness update); it was not a VancFS data corruption. This remains a QEMU smoke, not proof of race freedom.
- **Still open**: no argv/env/relocation/dynamic linker, no guard pages, no COW/demand paging; the loader still relies on the kernel identity alias for cache maintenance and does not implement a general ELF transaction/ownership model.

## Update 2026-12-05 (test harness portability + SIMD/FP and virtio wait fixes)

- **Portable test temp dirs**: `tests/kernel/lib.sh` adds `vancos_tmpdir()`, which uses `$TMPDIR` when writable, then Termux `$PREFIX/tmp`, then `/tmp`. No `/data/data/com.termux/...` path is hard-coded in the test scripts.
- **QEMU return codes are no longer suppressed**: tests run QEMU with `-monitor none -serial stdio`, capture the exit status, and treat non-zero as a failure (a 124 timeout is accepted only when `PSCI: system_off` was actually seen). On failure the harness prints the exit status, kernel fault markers, the last 160 log lines, and keeps the full log (`log kept: ...`).
- **Host-side sleeps removed**: QEMU now exits on guest poweroff, so tests no longer need `( ...; sleep N )` to hold the pipe open.
- **SIMD/FP bug fixed**: the kernel was compiled without `-mgeneral-regs-only`, so the compiler vectorized `vancfs.stress` checks with `q`/`v` registers. The trap frame saves only `x0..x30`; a timer IRQ/context switch could therefore corrupt a live vector and produce a false `readval` failure. `build.sh` now passes `-mgeneral-regs-only` and rejects a linked kernel containing SIMD/FP instructions. This was a real kernel bug, not just a flaky test.
- **`fssave` dot-entry recursion fixed**: `count_nodes_vfs()` and `fs_save_walk()` did not skip `.` and `..`. On the mounted VancFS they followed those entries recursively until the path limit (about 285 nodes instead of 19), issuing a large number of block reads and making `fssave` appear to hang. Both walks now skip `.` and `..`; `fssave`/`fsload` complete reliably.
- **Virtio wait hardened**: `vq_wait`/`vq_trywait` and queue recovery used `wfe`. When a caller held the block lock with IRQs masked, a missed completion event could sleep the CPU indefinitely. They now poll with `yield`; the existing 200 ms/20 ms CNTPCT timeouts still bound the wait. This is defensive: the observed `fssave` hang was the dot-entry recursion above, not the wait itself.
- **Still open**: these are QEMU-only smoke tests; no soak/fuzz/race injection, and virtio remains polled/best-effort.

## Update 2026-12-05 (journal commit durability)

- **Bug fixed**: `journal_commit()` used to clear `sb.journal_state` even when a slot read/checksum check or a target write failed. A partially applied transaction could therefore lose its recovery record, and the next mount could continue with missing metadata. This was the most serious VancFS integrity hole found so far.
- **New behavior**: replay validates the header (`magic`/`state`/`count`), requires every staged slot to be valid, and applies each target. `journal_state`/`journal_count` are cleared only after all target writes succeed. Any failure returns an error and leaves the journal dirty so the next mount retries the same idempotent metadata writes. `vancfs_mount()` and `vancfs_fsck_on_dev()` refuse to mount/repair when replay fails instead of silently continuing; fsck's own commit failure is reported as fatal.
- **Test hook**: `vancfs.debug_failcommit` injects one target-write failure. `run-vancfs.sh` now fails a create commit, powers off, and checks that the next boot reports a dirty journal, replays it, and that the staged file exists only because the journal survived. The old code would have dropped the transaction and lost the file.
- **Stress timeout**: `vancfs.stress` waits up to ~60 s (was ~20 s) for its 4 workers, because synchronous virtio I/O behind one global VancFS lock is slow under four CPUs and the old limit sat right on the normal runtime. On timeout it prints `ps` and skips fsck instead of running fsck while workers may still mutate the filesystem (that race produced spurious "repaired" results).
- **Validation**: `build.sh` no warnings; `test.sh`, `run-smoke.sh`, `run-smp.sh`, `run-vfs.sh`, `run-vancfs.sh`, `run-vancfs-modern.sh` and three consecutive `run-vancfs-smp.sh` runs PASS.
- **Still open**: the journal still has no write barrier/FUA, no `fsync`, a 32-slot fixed log, and no checksum over the superblock target beyond the existing slot checksum; it protects metadata ordering, not power loss. Refusing a mount on replay failure is conservative and can require manual recovery; there is no offline repair tool yet.
