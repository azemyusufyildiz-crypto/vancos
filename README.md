# VancOs

<p align="center">
  <img src="docs/assets/vancos-banner.png" alt="VancOs banner" width="100%">
</p>

VancOs is an **ARM-first operating system experiment** derived from the PDOS source tree.

This GitHub repository is the **VancOs ARM** repo (active/default, ARM-only). x64 yerel ağacı workspace'ten yedeklenip kaldırıldı; hybrid yerel ağaç varsa sadece **deneysel** yerel referanstır, GitHub ARM reposuna eklenmez.

## VancOs Variants (3 OS trees)

| Variant | Path (local workspace) | Status | Purpose |
|---|---|---|---|
| **VancOs ARM** | `vancos-dev` | **Active** | ARM64 toolchain/userland + `bootaa64.efi`. This is the main development repo. |
| **VancOs x64** | local backup removed | Yedeklenip silindi | Yerel `../vancos-x64` yedek alındıktan sonra silindi; GitHub ARM reposunda yok. |
| **VancOs Hybrid** | `../vancos-hybrid` (local) | **Deneysel** | Birleştirilmiş ARM+x64 yerel ağaç; GitHub ARM reposuna eklenmez, sadece deneysel yerel çalışma için tutulabilir. |

> Nothing was deleted without backup. Pre-split backup: `/data/data/com.termux/files/usr/tmp/opencode/vancos-dev-backup-before-x64-split-20261201-013008.tar.gz`.

> **Honest status summary**
> - **Active:** VancOs ARM (`bios`, `pcomm`, `uemacs`, `cc64`, `pdas`, `pdld`, SDK, `bootaa64.efi`).
> - **x64 local:** yedek alındı ve workspace'ten silindi.
> - **Hybrid local:** deneysel olarak yerelde tutulabilir; GitHub ARM reposuna dahil edilmez.
> - It is not a production/daily-use OS.
> - Real ARM hardware validation is limited; most checks are build/static/host tests.
> - Gaps are not hidden; see [Known Limitations & Gaps](#known-limitations--gaps).

---

## Table of Contents

- [What Is VancOs?](#what-is-vancos)
- [Releases](#releases)
- [Architecture](#architecture)
- [Memory Model and PDOS Heritage](#memory-model-and-pdos-heritage)
- [Quick Start](#quick-start)
- [Build Targets](#build-targets)
- [Repository Layout](#repository-layout)
- [ARM64 Side](#arm64-side)
- [x86_64 Side](#x86_64-side)
- [Drivers & Hardware Support](#drivers--hardware-support)
- [SMP (Multicore)](#smp-multicore)
- [Networking](#networking)
- [A<->B Bridge / UCABI](#ab-bridge--ucabi)
- [cc64 Compiler](#cc64-compiler)
- [Testing & Validation](#testing--validation)
- [Known Limitations & Gaps](#known-limitations--gaps)
- [Suggested Focus](#suggested-focus)
- [Security / License Note](#security--license-note)
- [License](#license)

---

## What Is VancOs?

VancOs is inspired by PDOS but moves in a different direction:

- **Hybrid structure:** ARM64 tools + x86_64 kernel in the same repository.
- **Two release targets:** ARM-only or ARM+x64 Hybrid.
- **Extensionless ELF64:** VancOs executables are treated as extensionless ELF64; Windows PE output is a separate `cc64 -exe` target.
- **Learning-focused:** Small working pieces and test scripts instead of big claims.
- **Honest documentation:** When something is said to work, the environment where it was validated is stated.

### Differences from PDOS

| Area | PDOS | VancOs |
|---|---|---|
| Target | Classic single-target distribution approach | Two targets: ARM and Hybrid |
| Executable format | Classic `.exe`-focused usage | Extensionless ELF64; cc64 has a separate PE target |
| ARM64 side | - | Built natively on Termux/aarch64 with `clang`/`ld` |
| x64 side | - | PVH/QEMU path and real OVMF UEFI boot path |
| A<->B communication | - | `ucabi.h` wire ABI + `ucbridge` host shim + `pcomm bridge` |
| Disk/FS | - | FAT16 read/write/grow/LFN/dir/delete/defrag test flows |
| Scope | General-purpose distribution heritage | Learning/validation platform |

---

## Releases

VancOs ARM is the only target in this repository.

| Release | Command | Status | Contents |
|---|---|---|---|
| **VancOs ARM** | `./build.sh`<br>`./build.sh --target arm`<br>`./build-arm.sh` | **Active (default)** | `bios`, `pcomm`, `uemacs`, `cc64`, `pdas`, `pdld`, SDK `hello`, `bootaa64.efi`, rootfs |

This repo is ARM-only. x64 local tree was backed up and removed from workspace; hybrid local tree is experimental and not part of GitHub ARM repo.

---

## Screenshot

No current ARM64 QEMU screenshot is included yet; smoke test is text/serial based.

---

## Architecture

```text
                        +---------------------------+
                        |      VancOs ARM Repo      |
                        +-------------+-------------+
                                      |
                         +------------v-------------+
                         |        ARM64 Side        |
                         |   tools + UEFI loader    |
                         +------------+-------------+
                                      |
          +---------------------------+---------------------------+
          |           |           |           |          |        |
       bios        pcomm      uemacs       cc64      pdas/pdld   SDK
                                      |
                               bootaa64.efi
                                      |
                                 rootfs/efi
```

### Design Principles

1. **Small, verifiable steps:** Targeted change + test.
2. **ARM-first:** Default build and tests focus on ARM64.
3. **No silent deletion:** x64/hybrid yedeklendi; x64 yerel ağaç yedekten sonra silindi, hybrid yerel ağaç deneysel tutulabilir.
4. **Honest boundaries:** ARM userland/toolchain is active; full ARM kernel/OS is still incomplete.

---

## Memory Model and PDOS Heritage

This repo still carries PDOS/PDPCLIB heritage, including 16-bit memory model terminology in old sources.

- **PDOS/16-bit heritage:** `tiny/small/medium/large/huge` memory models appear in legacy PDPCLIB/BIOS/generic code. This is historical context, not the target VancOs ARM runtime model.
- **VancOs ARM current state:** ARM64 userland/tools built as native ELF64; `bootaa64.efi` loads an ELF payload via UEFI. A separate experimental kernel lives in `kernel/arm64` (MMU, PMM/heap, scheduler, EL0 SVC, virtio scaffolding), but it is not a production kernel and has no QEMU/runtime validation in this environment.
- **Important:** Do not confuse old 16-bit “small memory model” text in legacy sources with a modern ARM kernel design.

---

## Quick Start

### 1) Requirements

Typical Termux/aarch64 development environment:

- `clang`
- `ld.lld` / `lld`
- `make`
- `python3`
- `git`

Useful for inspection:

- `llvm-readelf` / `readelf` / `objdump`

### 2) Build

```sh
# Default: ARM
./build.sh

# Explicit ARM
./build.sh --target arm

# Help
./build.sh --help
```

### 3) Basic Tests

```sh
# ARM UEFI loader checks
./boot/test.sh

# ARM rootfs/userland checks
./rootfs/test.sh
```

---

## Build Targets

### What does the `arm` target do?

`build.sh --target arm` (default) builds the ARM side and puts outputs into rootfs:

- builds `pdpclib`
- builds `pcomm`, `bios`, `uemacs`, `cc64`
- builds `pdas`, `pdld` (if `makefile.native` exists)
- builds SDK `hello`
- produces `bootaa64.efi` via `boot/build.sh`
- copies outputs into `rootfs/`, including `rootfs/efi/bootaa64.efi`

### Important Build Outputs

| Output | Location | Description |
|---|---|---|
| `bootaa64.efi` | `boot/` | AArch64 UEFI application |
| `bios` | `generic/` / `rootfs/` | ARM64 BIOS component |
| `pcomm` | `generic/` / `rootfs/dos/` | Command processor |
| `cc64` | `cc64/` / `rootfs/dos/` | C compiler |
| `pdas` / `pdld` | `pdas/`, `pdld/`, `rootfs/dos/` | Assembler/linker |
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

### Main Test Commands

| Command | Scope | Dependency |
|---|---|---|
| `./build.sh` | ARM build | clang/make/binutils |
| `./boot/test.sh` | AArch64 UEFI loader/PE checks | build outputs |
| `./rootfs/test.sh` | ARM rootfs tools, cc64 ARM64 backend | build outputs |
| `./kernel/arm64/build.sh` | Experimental ARM64 kernel build | clang/lld |
| `./kernel/arm64/test.sh` | ARM64 kernel smoke (skips if QEMU absent) | `qemu-system-aarch64` |

### Validation Interpretation

- “Test passed” = the scenario covered by that script passed.
- It does not mean “works on real hardware”.
- It does not mean “full ARM OS exists”.
- VancOs README intentionally keeps this distinction.

---

## Known Limitations & Gaps

This list is intentionally detailed.

### ARM OS maturity

- **No production ARM64 kernel yet.** `kernel/arm64` is an experimental skeleton: it has an MMU, page/heap allocators, preemptive scheduler, EL0 SVC demo and best-effort virtio drivers, but it is not a complete OS.
- **No runtime validation here.** `qemu-system-aarch64` is missing on this device; `kernel/arm64/test.sh` skips with a reason. Virtio scanout/SMP/GUI/disk paths are unverified at runtime.
- **AArch64 UEFI boot is limited.** `bootaa64.efi` loads a small BIOS/ELF flow; it is separate from `kernel/arm64`.
- **Real hardware validation missing.** Most checks are static/host/build tests.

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
| **4** | **QEMU validation of `kernel/arm64`** | The experimental kernel builds but has no runtime smoke result here. | Turns scaffolding into verified behavior. |

**Recommendation:** Start with **#1 + #2**, then add **#3**, then **#4** on a host with `qemu-system-aarch64`. Do not pull x64/hybrid back into this repo; keep them local/experimental only.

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
