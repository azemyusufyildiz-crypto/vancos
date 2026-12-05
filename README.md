# VancOs

<p align="center">
  <img src="docs/assets/vancos-banner.png" alt="VancOs banner" width="100%">
</p>

VancOs is an **ARM-first operating system experiment** derived from the PDOS source tree.

This GitHub repository is the **VancOs ARM** repo (active/default, ARM-only). The local x64 tree was backed up and removed from the workspace; any local hybrid tree is an **experimental** local reference only and must not be added to the GitHub ARM repo.

[English](README.md) | [Türkçe](README.tr.md)

## VancOs Variants (3 OS trees)

| Variant | Path (local workspace) | Status | Purpose |
|---|---|---|---|
| **VancOs ARM** | `vancos-dev` | **Active** | ARM64 toolchain/userland + `bootaa64.efi`. This is the main development repo. |
| **VancOs x64** | local backup removed | Backed up/removed | Local `../vancos-x64` was backed up then removed; not in the GitHub ARM repo. |
| **VancOs Hybrid** | `../vancos-hybrid` (local) | **Experimental** | Combined ARM+x64 local tree; not added to GitHub ARM repo, local experimental only. |

> Nothing was deleted without backup. Pre-split backup: `/data/data/com.termux/files/usr/tmp/opencode/vancos-dev-backup-before-x64-split-20261201-013008.tar.gz`.

> **Honest status summary**
> - **Active:** VancOs ARM (`bios`, `pcomm`, `uemacs`, `cc64`, `pdas`, `pdld`, SDK `hello`, `bootaa64.efi`, rootfs).
> - **Experimental:** `kernel/arm64` QEMU `virt` skeleton builds cleanly; on this Termux device `qemu-system-aarch64 11.1.3` smoke passes. PPI30 timer IRQ preemption, per-process TTBR0/ASID, static `ET_EXEC` `fork/wait/spawn/exec`, and Virtio-MMIO v1/v2 work in QEMU smoke; there is no stress/real ARM hardware validation.
> - **Not in this ARM-only repo:** x64 kernel/drivers/SMP/networking/ucabi bridge. The x64 local tree can be restored from backup; hybrid stays local/experimental only.
> - **No claim of a complete ARM OS.**

## What This Repo Is For

This repo is for:

- Building/running PDOS-like tools on ARM64
- Experimentally validating the AArch64 UEFI boot path
- Improving ARM userland and toolchain in small, testable steps
- Documenting real status honestly as a learning/experimental platform

This repo is **not** for:

- A production-ready operating system
- Claiming full hardware support
- Adding x64/hybrid code to this ARM-only GitHub repo

---

## Quick Start

### Requirements

Typical tools for the ARM side:

- `clang`
- `lld` / `ld.lld`
- `llvm-objcopy` / `objcopy`
- `make`
- `python3`
- `git`

Useful for inspection:

- `llvm-readelf` / `readelf` / `objdump`

### Build

```sh
# Default: ARM
./build.sh

# Explicit ARM
./build.sh --target arm

# Help
./build.sh --help
```

### Basic Tests

```sh
# ARM UEFI loader checks
./boot/test.sh

# ARM rootfs/userland checks
./rootfs/test.sh

# Experimental ARM64 kernel build + QEMU smoke
./kernel/arm64/build.sh
./kernel/arm64/test.sh
```

---

## Screenshot

<p align="center">
  <img src="docs/assets/vancos-arm64-qemu-smoke.png" alt="VancOs ARM64 QEMU smoke" width="720">
</p>

<sub>QEMU `virt/cortex-a57`, serial smoke: `spawnuser`, `execelf /bin/helloelf`, `ps`, `fork/wait`, PPI30 timer IRQ preemption (experimental). This image is a rendered serial smoke capture, not a real framebuffer screenshot.</sub>

---

## Architecture

```text
                        +---------------------------+
                        |      VancOs ARM Repo      |
                        +-------------+-------------+
                                      |
                         +------------v-------------+
                         |        ARM64 Side        |
                         | tools + UEFI loader      |
                         | + experimental kernel/arm64 |
                         +--------------------------+
```

- **Historical two-target philosophy:** ARM-only or ARM+x64 Hybrid. This repo is ARM-only.
- **`.if` ELF64:** VancOs executables are `.if` ELF64 binary format; files use `.if` extension. Windows PE output is a separate `cc64 -exe` target.
- **Learning-focused:** Small working pieces and test scripts instead of big claims.
- **Honest documentation:** When something is said to work, the environment where it was validated is stated.

### Differences from PDOS

| Area | PDOS | VancOs |
|---|---|---|
| Target | Classic single-target distribution approach | Historically two targets; this repo is ARM-only |
| Executable format | Classic `.exe`-focused usage | `.if` ELF64; cc64 has a separate PE target |
| ARM64 side | - | Native build on Termux/aarch64 with `clang`/`ld` |
| x64 side | - | Not in this ARM-only repo; local backup/experimental trees only |
| Documentation | - | Honest status, limits, and test scope are explicit |

---

## Build Outputs

`build.sh --target arm` (default) builds the ARM side and puts outputs into rootfs:

- builds `pdpclib`
- builds `pcomm`, `bios`, `uemacs`, `cc64`
- builds `pdas`, `pdld` (if `makefile.native` exists)
- builds SDK `hello`
- produces `bootaa64.efi` via `boot/build.sh`
- copies outputs into `rootfs/`, including `rootfs/efi/bootaa64.efi`

| Output | Location | Description |
|---|---|---|
| `bootaa64.efi` | `boot/` | AArch64 UEFI application |
| `bios` | `generic/` / `rootfs/` | ARM64 BIOS component |
| `pcomm` | `generic/` / `rootfs/dos/` | Command processor |
| `cc64` | `cc64/` / `rootfs/dos/` | C compiler |
| `pdas` / `pdld` | `pdas/`, `pdld/`, `rootfs/dos/` | Assembler/linker |
| `kernel.if` | `kernel/arm64/` | Experimental ARM64 kernel ELF64 |
| `rootfs/` | repo root | Build output / test working area |

---

## Repository Layout

| Path | What’s inside |
|---|---|
| `boot/` | AArch64 UEFI loader (`efi_main.c`, `elf64.c`, `elf_jump.S`) |
| `kernel/arm64/` | Experimental AArch64 kernel (see `kernel/arm64/README.md`) |
| `cc64/` | cc64 compiler and backend code |
| `generic/` | Core tools like `bios`, `pcomm` |
| `memacs/` | `uemacs` |
| `pdas/` | Assembler |
| `pdld/` | Linker |
| `pdpclib/` | C runtime/library |
| `sdk/` | Example app/SDK |
| `rootfs/` | Build outputs and test root |
| `docs/assets/` | README images |

Not in this ARM-only repo: x64 artifacts live only in backups/local experimental trees; do not re-add to GitHub ARM repo without explicit decision.

---

## ARM64 Side

The ARM64 side is VancOs’s active native toolchain and AArch64 UEFI entry point.

### Main Components

| Component | Role | Status |
|---|---|---|
| `bios` | Basic BIOS/runtime environment component | Present in build/test flow |
| `pcomm` | Command processor | Present in build/test flow |
| `uemacs` | Text editor | Present in build/test flow |
| `cc64` | C compiler (including `-arm64`) | Present in build/test flow; backend limits exist |
| `pdas` | Assembler | Present in build flow |
| `pdld` | Linker | Present in build flow |
| SDK `hello` | Example application | Present in build flow |

### AArch64 UEFI Boot

`boot/bootaa64.efi` is a PE/COFF AArch64 UEFI application.

- Shared source: `boot/efi_main.c`
- Purpose: Load `\bios` (extensionless ELF) from ESP/FAT
- `boot/test.sh` validates ELF loader behavior and PE/COFF packaging

This is the UEFI loader path, separate from the experimental `kernel/arm64`
tree. It is **not** a full ARM64 kernel boot.

---

## Experimental ARM64 Kernel (`kernel/arm64`)

`kernel/arm64` is an experimental AArch64 kernel tree for QEMU `virt`.

### Honest Status

- Builds cleanly with `clang --target=aarch64-unknown-none` + `ld.lld`.
- On this Termux device, `./kernel/arm64/build.sh` and `./kernel/arm64/test.sh` pass with `qemu-system-aarch64 11.1.3`.
- PPI30 timer IRQ preemption is enabled experimentally in QEMU smoke; no stress/long-run or real ARM hardware validation.
- Minimal ELF64 loader (`execelf`) prints `ELF OK` in QEMU smoke; `SYS_EXEC` replaces a static `ET_EXEC` image in place. The loader requires a 4-byte-aligned entry inside a file-backed executable `PT_LOAD` and rejects RWX segments (strict W^X). There is no argv/env, relocation, or dynamic linker.
- **Stage 01/02 hardening (experimental, smoke-tested):** PMM stats + invalid/double-free checks; MMU user map/unmap/address validation and W^X rejection; per-process user address spaces with a 16-bit generation/slot TTBR0/ASID scheme (generation rollover and wrap refusal while ASes are live are smoke-tested); SGI TLB shootdown for SMP ASID teardown (3 acks on 4 CPUs); EL0 sync faults terminate the offending task instead of halting the kernel; syscall ABI validation with `-errno` returns; anonymous `mmap/munmap/brk` inside a 1MB user window with rollback and reclaim tests; real `fork/wait/spawn/exec` for static `ET_EXEC` (fork copies every page, no COW; exec replaces the image in place at fixed VA; no argv/env); ELF64 loader checks magic/class/machine/version/phdr/bounds/alignment/overlap, entry-in-executable-segment and strict W^X, and rolled-back failed loads are smoke-tested (`elftest` also rejects malformed/foreign-entry/RWX images); SMP runtime scheduling on all online CPUs from a shared locked task table (per-CPU current + idle task) with `tests/kernel/run-smp.sh` under `-smp 4`. Missing: COW/demand paging, argv/env, per-CPU runqueue/load balancing, guard pages, full resource ownership.
- **VancFS v3 (experimental persistent FS):** custom virtio-blk filesystem mounted at `/mnt` with primary+backup superblock, inode/data bitmaps, inode table, direct+single-indirect blocks, a metadata redo journal, and mount-time journal replay + fsck (dangling dirents, orphan reconnection to `/lost+found`, bitmap/link-count rebuild). `tests/kernel/run-vancfs-smp.sh` covers 4-CPU stress, dirty-journal replay, corruption repair and backup-superblock recovery. A failed journal target write leaves the journal dirty so the next mount retries it; a failed replay refuses the mount instead of silently continuing with missing metadata. Not ext2/FAT; no permissions, symlinks, rename, hardlinks, write barriers or production crash guarantee.
- Not a production OS; virtio/RAMFS/VancDisplay paths are best-effort/experimental.

### SMP runtime scheduler (details and validation)

- **Task model**: one IRQ-save-spinlock-protected table (`TASK_MAX=16`) with `running_on`, `is_idle` and `affinity`; every CPU has its own `current_id`, `need_switch`, current address space and idle task. Secondary CPUs run `mmu_cpu_init`, `gic_secondary_init`, `timer_cpu_start` and `sched_cpu_online` before entering the scheduler.
- **Safe switching**: `sched_resume` moves SP to the next task's persistent kernel stack and calls `sched_switch_complete` there; the outgoing task's `running_on` is cleared only after the switch finishes, preventing a cross-CPU stack-reuse race. `TASK_EXITING` keeps a task alive until its CPU has switched away so exit/reap is safe.
- **Time and shared state**: each CPU programs its own CNTP PPI30, while `timer_ticks()` reads the shared CNTPCT counter, so sleeps use one wall clock. PMM, kheap and ASID allocation use IRQ-save spinlocks; AS teardown uses asynchronous SGI TLB shootdown and is never called while holding a scheduler/MMU lock.
- **Console**: `kprintf` formats into a 512-byte local buffer and emits the whole line in one `uart_write` under a global console lock; the UART TX ring has its own lock. This fixed cross-CPU line interleaving and stale-ring replay that previously looked like a second boot. The `mmutest`/`mmaptest` diagnostics now mask IRQs around manual TTBR0 switches.
- **Build requirements**: `-mstrict-align` stays enabled; without it an unaligned 64-bit store in `sched_init` produced a data abort on QEMU. `-mgeneral-regs-only` is also required because the trap frame saves only `x0..x30`; without it the compiler may vectorize C code with SIMD/FP registers and a timer IRQ/context switch can corrupt a live vector. `build.sh` rejects a linked kernel containing SIMD/FP instructions.

Validation in this environment (`qemu-system-aarch64 11.1.3`, `virt/cortex-a57`, 256 MB, `-smp 4`):

| Command | Result |
|---|---|
| `./kernel/arm64/build.sh` | PASS, no warnings |
| `./kernel/arm64/test.sh` (1 CPU) | PASS |
| `./tests/kernel/run-smoke.sh` (1 CPU) | PASS |
| `./tests/kernel/run-smp.sh` (4 CPUs) | PASS, 5/5 consecutive runs |

`run-smp.sh` checks CPU1-3 online, `tlbshoot` with 3 acks, `asidtest`, cross-CPU demo tasks (`[k* cpu*]`), `forkwait` status 42, `spawntest`, `exectest`, and the absence of unexpected exceptions/halts.

Limits: no per-CPU runqueue, work stealing, IPI-based preemption or load balancing; no secondary-CPU failure recovery; QEMU-only smoke with no real hardware or long-run stress. COW/demand paging, argv/env, full IRQ-driven Virtio and VancDisplay IPC/client isolation are still open. VancFS is experimental: no write barriers/FUA, permissions, symlinks, rename, hardlinks or directory indexing.

Details: [`kernel/arm64/README.md`](kernel/arm64/README.md)

---

## cc64 Compiler

`cc64/` is the C compiler used in VancOs. Some parts are generated C, so large permanent changes should be made carefully.

### Supported/Validated Areas (ARM focus)

- Native build and rootfs test flow
- `-arm64 -s`: AArch64 assembly generation
- ARM64 backend tests via `rootfs/arm64test.sh`

### Limits

- `cc64.c` is generated: large structural fixes may require upstream source.
- ARM64: fixed frame assumptions, NaN float condition limits, no NEON/SIMD.
- PE/DLL/callback execution on real Windows was not validated in this environment.
- Old x64/Win64-specific cc64 test files are kept in x64 backup/local experimental tree, not in this ARM-only repo.

---

## Testing & Validation

| Command | Scope | Dependency |
|---|---|---|
| `./build.sh` | ARM build | clang/make/binutils |
| `./boot/test.sh` | AArch64 UEFI loader/PE checks | build outputs |
| `./rootfs/test.sh` | ARM rootfs tools, cc64 ARM64 backend | build outputs |
| `./kernel/arm64/build.sh` | Experimental ARM64 kernel build | clang/lld |
| `./kernel/arm64/test.sh` | ARM64 kernel QEMU smoke (SKIP if absent) | `qemu-system-aarch64` |
| `./tests/kernel/run-smoke.sh` | Stage 01/02 single-CPU smoke (SKIP if QEMU absent) | `qemu-system-aarch64` |
| `./tests/kernel/run-smp.sh` | ARM64 SMP smoke (`-smp 4`) | `qemu-system-aarch64` |
| `./tests/kernel/run-vfs.sh` | ARM64 VFS/procfs smoke | `qemu-system-aarch64` |
| `./tests/kernel/run-vancfs.sh` | VancFS 2-boot persistence smoke | `qemu-system-aarch64` |
| `./tests/kernel/run-vancfs-smp.sh` | VancFS journal/fsck + heavy SMP smoke (`-smp 4`) | `qemu-system-aarch64` |
| `./tests/kernel/run-vancfs-modern.sh` | Modern virtio-mmio v2 + VancFS smoke (`-smp 4`) | `qemu-system-aarch64` |

### Validation Interpretation

- “Test passed” = the scenario covered by that script passed.
- It does not mean “works on real hardware”.
- It does not mean “full ARM OS exists”.
- VancOs README intentionally keeps this distinction.
- The kernel test harness picks a writable temp dir from `$TMPDIR`, `$PREFIX/tmp`, then `/tmp`; it does not hard-code a Termux path. QEMU exit status is checked (a timeout is accepted only after `PSCI: system_off`), and a failed run keeps its full log and prints fault markers plus the last 160 lines.
- Harness details, environment variables and per-script scope: [`tests/kernel/README.md`](tests/kernel/README.md).

---

## Known Limitations & Gaps

This list is intentionally detailed.

### ARM OS maturity

- **No production ARM64 kernel yet.** `kernel/arm64` is an experimental skeleton: MMU, page/heap allocators, preemptive multi-CPU scheduler, EL0 SVC/ELF demo and best-effort virtio drivers, but not a complete OS.
- **No real hardware validation.** QEMU smoke is useful but not sufficient.
- **AArch64 UEFI boot is limited.** `bootaa64.efi` loads a small BIOS/ELF flow; separate from `kernel/arm64`.
- **ELF64 loader is minimal.** Static `ET_EXEC`; no argv/env/relocation/dynamic linker. `fork/wait/spawn/exec` exist; `fork` copies every page (no COW) and `exec` replaces the image at a fixed VA. W^X is strict (RWX segments are rejected), the entry must be inside a file-backed executable `PT_LOAD`, per-process TTBR0/ASID are applied, and failed PT_LOAD is smoke-tested for page/ASID rollback.

### Toolchain / userland

- **cc64 limits.** Generated C, ARM64 backend gaps (NEON/SIMD, frame/NaN edge cases).
- **PDOS legacy complexity.** Old memory-model terminology and platform ifdefs remain in legacy code.
- **Test scope is still narrow.** More runtime/boot smoke tests are needed where QEMU AArch64 is available.

### Split-out x64/hybrid

- **x64 kernel, drivers, SMP, networking, ucabi bridge are not in this ARM-only repo.** x64 local tree was backed up and removed from workspace.
- If those areas are needed again, restore from backup into a separate local tree; do not merge into this ARM-only GitHub repo.

---

## Suggested Focus

| Priority | Focus | Why | Expected payoff |
|---:|---|---|---|
| **1** | **ARM build/test reliability** | ARM is the only target in this repo now. | Fast iteration, fewer regressions. |
| **2** | **ARM userland/toolchain quality** | `bios/pcomm/uemacs/cc64/pdas/pdld` are the main deliverables. | More usable ARM release. |
| **3** | **AArch64 boot smoke tests** | Add QEMU AArch64+OVMF smoke tests where available; skip with reason otherwise. | Real confidence beyond static checks. |
| **4** | **QEMU validation of `kernel/arm64`** | Experimental kernel is growing; edge cases and stress remain. | Verified behavior, not just scaffolding. |

**Recommendation:** Start with **#1 + #2**, then add **#3**, then **#4**. Do not pull x64/hybrid back into this repo; keep them local/experimental only.

---

## Security / License Note

VancOs source code may be visible; that does not automatically mean every use is permitted.

- **Individuals:** Have broad usage rights under VOKL-1.0.
- **Companies/organizations:** Written permission is required outside unmodified use.
- VOKL-1.0 is not an OSI-approved open source license.
- This section is not legal advice; the binding text is the `LICENSE` file.

---

## License

This repository is licensed under the **VancOs Special Use License (VOKL-1.0)** in [`LICENSE`](LICENSE).

Short summary:

- Individuals may use, modify, distribute, and sell the software.
- Companies may use the software only in unmodified form.
- Companies need written permission for code/changes/derivative products.
- Source visibility does not grant companies additional license rights.

Repository: <https://github.com/azemyusufyildiz-crypto/vancos>
