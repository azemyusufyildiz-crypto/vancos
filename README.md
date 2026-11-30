# VancOs

<p align="center">
  <img src="docs/assets/vancos-banner.png" alt="VancOs banner" width="100%">
</p>

VancOs is a **hybrid operating system experiment and learning platform** derived from the PDOS source tree.

This repository does **not** claim to be a finished operating system. The goal is to keep ARM64 and x86_64 work in the same tree and improve the boot flow, kernel fundamentals, drivers, syscall ABI, and toolchain in **small, testable steps**.

> **Honest status summary**
> - Working pieces exist: ARM64 toolchain, x64 kernel, UEFI loaders, FAT16/disk, basic networking/audio, initial SMP, and the ucabi bridge.
> - It is not a production/daily-use OS.
> - Most validation runs under QEMU/OVMF; real hardware coverage is limited.
> - Gaps are not hidden; see [Known Limitations & Gaps](#known-limitations--gaps).

---

## Table of Contents

- [What Is VancOs?](#what-is-vancos)
- [Releases](#releases)
- [Screenshot](#screenshot-qemu-x64)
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

VancOs can be built for two targets. The default target is **Hybrid**.

| Release | Command | Contents | When to use |
|---|---|---|---|
| **VancOs ARM** | `./build.sh --target arm`<br>`./build-arm.sh` | `bios`, `pcomm`, `uemacs`, `cc64`, `pdas`, `pdld`, SDK `hello`, `bootaa64.efi`, rootfs | ARM64 toolchain, AArch64 UEFI experiments, faster/focused builds |
| **VancOs Hybrid** | `./build.sh --target hybrid`<br>`./build-hybrid.sh` | ARM target + x64 `kernel.elf`, `bootx64.efi`, x64-bin, x64-compiler, QEMU/OVMF compat, ucabi | x64 kernel, drivers, SMP, disk, networking, audio, OVMF, ABI tests |

### Release Selection Guide

- **Only working on ARM tools/side:** `arm`.
- **Working on x64 kernel, drivers, syscalls, SMP, networking, disk, OVMF:** `hybrid`.
- **Validating the full README/test flow:** `hybrid` + `kernel/compat/test.sh`.

---

## Screenshot (QEMU x64)

<p align="center">
  <img src="docs/assets/vancos-x64-screen.png" alt="VancOs x64 QEMU screenshot" width="100%">
</p>

This image was captured with QEMU monitor `screendump` during a `qemu-system-x86_64 -kernel kernel/x64/kernel.elf ...` run.

- **Environment:** QEMU x86_64
- **Kernel:** `kernel/x64/kernel.elf`
- **What it means:** The kernel can produce visual output in QEMU
- **What it does not mean:** The same behavior is guaranteed on real hardware

---

## Architecture

<p align="center">
  <img src="docs/assets/vancos-architecture.png" alt="VancOs architecture" width="100%">
</p>

### High-Level Flow

```text
                        +---------------------------+
                        |        VancOs Repo        |
                        +-------------+-------------+
                                      |
                 +--------------------+--------------------+
                 |                                         |
        +--------v---------+                      +--------v---------+
        |    ARM64 Side    |                      |   x86_64 Side    |
        |  (A / tools)     |                      |  (B / kernel)    |
        +--------+---------+                      +--------+---------+
                 |                                         |
      bios/pcomm/uemacs/cc64                    kernel.elf + bootx64.efi
      pdas/pdld/sdk/bootaa64.efi                 user ELF + drivers
                 |                                         |
                 +--------------------+--------------------+
                                      |
                             +--------v---------+
                             |  UCABI / Bridge  |
                             |  wire ABI + shim |
                             +------------------+
```

### Design Principles

1. **Small, verifiable steps:** Targeted change + test instead of large refactors.
2. **Separate targets:** ARM-only build should work without carrying hybrid load.
3. **Shared ABI:** A and B speak the same syscall numbers/wire format.
4. **Honest boundaries:** The host shim is not real kernel transport; drivers are capable but not complete.

---

## Memory Model and PDOS Heritage

This section clarifies the “small memory model” term inherited from PDOS in the VancOs context.

### PDOS/16-bit heritage (small memory model)

PDOS and PDPCLIB carry the 16-bit x86 **memory model** concept: `tiny`, `small`, `medium`, `compact`, `large`, `huge`, etc. In these models, code/data pointer behavior (16/32-bit far/near) changes.

- **Small memory model (16-bit):** Typically code and data are in separate segments; each is accessed with 16-bit offsets within a segment (roughly 64K code + 64K data assumption). PDOS/PDPCLIB sources explicitly show segment/pointer assumptions for `tiny/small/medium`.
- **Tiny/COM-like:** Code+data+stack are placed more tightly in the same segment.
- **Large/Huge:** Far pointers/segment calculations are needed for larger code/data; this heritage appears in `exeload.c`, DOS startup, and some makefiles.

This heritage is still visible in old PDPCLIB/BIOS/generic files in the repo root; it is **not the modern VancOs x64 kernel memory model**.

### Current VancOs x64 kernel memory model

The VancOs x86_64 kernel does not use 16-bit segment memory models; it uses **64-bit long mode + virtual addressing**.

| Layer | Model | Notes |
|---|---|---|
| **x64 user process** | Per-process virtual window + separate `CR3` | 4 process slots, each with a `0x200000` physical window; `vbase` 1MB range |
| **User stack** | Fixed offset | `USTACK_OFF = 0x7F000` |
| **User heap (`brk`)** | Simple growing boundary | `HEAP_OFF = 0x10000` start; no advanced VMA |
| **Kernel stack** | Fixed physical top + stride | `KSTACK0_TOP = 0x1D0000`; separate slots for BSP processes and AP |
| **Kernel heap** | 64 KiB static `.bss` | `kmalloc/kfree`, 16B alignment, boundary-tag, first-fit, coalescing, spinlock |
| **Physical/mapping** | Simple window mapping | Not a full VMM/paging manager; current design is test-oriented |

### Why “small memory model” can be confusing

The same repository contains two different meanings:

1. **PDOS/16-bit small memory model** — old x86 segment/pointer model (heritage).
2. **VancOs small/fixed memory layout** — intentionally small/fixed layouts like 64 KiB kernel heap, 4 process slots, 1MB virtual window.

In VancOs docs, if “small memory model” does not mean the 16-bit far/near segment model, it should be read as **“small/fixed memory layout”**.

---

## Quick Start

### 1) Requirements

Typical Termux/aarch64 development environment:

- `clang`
- `ld.lld` / `lld`
- `make`
- `python3`
- `git`

For hybrid/x64 tests:

- `qemu-system-x86_64`
- OVMF firmware files (scripts look in known locations)
- `mtools` (useful for FAT16 image/disk tests)
- `llvm-readelf` / `readelf` / `objdump` (debug/inspection)

> Note: If `qemu-system-aarch64` is missing on this device, AArch64 OVMF tests cannot be run.

### 2) Build

```sh
# Default: Hybrid
./build.sh

# ARM only
./build.sh --target arm

# Hybrid only
./build.sh --target hybrid

# Help
./build.sh --help
```

Short wrappers:

```sh
./build-arm.sh
./build-hybrid.sh
```

### 3) Basic Tests

```sh
# UEFI image/boot components
./boot/test.sh

# Rootfs tools, cc64, pdas/pdld, ucabi, ARM64 tests
./rootfs/test.sh

# x64 kernel + OVMF + drivers + SMP + networking + audio + ucabi
./kernel/compat/test.sh
```

### 4) Useful Individual Tests

```sh
# Real OVMF boot
./kernel/compat/ovmf.sh

# OVMF GOP/VNC
./kernel/compat/ovmfvnc.sh

# SMP/AP
./kernel/compat/x64ap.sh

# ATA/FAT16
./kernel/compat/x64diskboot.sh

# PCI/NE2000/TCP socket
./kernel/compat/x64net.sh

# SB16 PCM
./kernel/compat/x64audio.sh

# UCABI/bridge
./compat/ucabi.sh
```

---

## Build Targets

### What does the `arm` target do?

`build.sh --target arm` builds the ARM side and puts outputs into rootfs:

- builds `pdpclib`
- builds `pcomm`, `bios`, `uemacs`, `cc64`
- builds `pdas`, `pdld` (if `makefile.native` exists)
- builds SDK `hello`
- produces `bootaa64.efi` via `boot/build.sh`
- copies `bios`, `pcomm`, `hello`, `uefi/bootaa64.efi` into rootfs

**Skipped:** `kernel/x64-bin`, `kernel/x64-compiler`, `kernel/x64`, x64 compatibility test flow.

### What does the `hybrid` target do?

In addition to `arm` steps:

- `kernel/x64-bin/build.sh`
- prepares `compat/` + `kernel/compat/` under `rootfs/compat`
- `kernel/x64-compiler/build.sh`
- `kernel/x64/build.sh` and `kernel/x64/efi_build.sh`
- places `bootaa64.efi`, `bootx64.efi`, `kernel.elf` into rootfs/efi
- runs `kernel/compat/uefi.sh` for twin UEFI/kernel validation

### Important Build Outputs

| Output | Location | Description |
|---|---|---|
| `bootaa64.efi` | `boot/` | AArch64 UEFI application |
| `bootx64.efi` | `kernel/x64/` | x86_64 UEFI application |
| `kernel.elf` | `kernel/x64/` | x64 kernel (ELF64) |
| `bios` | `generic/` / `rootfs/` | ARM64 BIOS component |
| `pcomm` | `generic/` / `rootfs/` | Command processor |
| `cc64` | `cc64/` | C compiler |
| `rootfs/` | repo root | Build output / test working area |

---

## Repository Layout

| Path | What’s inside |
|---|---|
| `boot/` | AArch64 UEFI loader (`efi_main.c`, `elf64.c`, `elf_jump.S`) |
| `kernel/x64/` | x64 kernel, drivers, user programs, linker script, disk tools |
| `kernel/x64-bin/` | Simple x64 binaries/examples |
| `kernel/x64-compiler/` | x64 compiler tool/demo running on ARM |
| `kernel/compat/` | QEMU/OVMF/VNC/SMP/disk/net/audio test scripts |
| `compat/` | UCABI wire format, bridge, tests |
| `cc64/` | cc64 compiler and backend code |
| `generic/` | Core tools like `bios`, `pcomm` |
| `memacs/` | `uemacs` |
| `pdas/` | Assembler |
| `pdld/` | Linker |
| `pdpclib/` | C runtime/library |
| `sdk/` | Example app/SDK |
| `rootfs/` | Build outputs and test root |
| `docs/assets/` | README images |

---

## ARM64 Side

The ARM64 side is VancOs’s native toolchain and AArch64 UEFI entry point.

### Main Components

| Component | Role | Status |
|---|---|---|
| `bios` | Basic BIOS/runtime environment component | Present in build/test flow |
| `pcomm` | Command processor; can run ucabi via `bridge` | Present in build/test flow |
| `uemacs` | Text editor | Present in build/test flow |
| `cc64` | C compiler (including `-arm64`) | Present in build/test flow; some backend limits |
| `pdas` | Assembler | Present in build flow |
| `pdld` | Linker | Present in build flow |
| SDK `hello` | Example application | Present in build flow |

### AArch64 UEFI Boot

`boot/bootaa64.efi` is a PE/COFF AArch64 UEFI application.

- Shared source: `boot/efi_main.c`
- Machine: AArch64/UEFI flow
- Purpose: Load `\bios` (extensionless ELF) from ESP/FAT
- Target filename is selected by `UCA_BOOT_FILE`

`kernel/x64/efi_main.c` uses the same shared loader for `\kernel` and x86_64 machine.

### Limitation of ARM-only Target

The ARM-only target intentionally skips x64 kernel/driver/OVMF/ucabi test flows. This is not a bug; it is target separation. Use `hybrid` if you need hybrid features.

---

## x86_64 Side

The x86_64 side is VancOs’s “B” kernel and experimental OS kernel. Kernel sources are under `kernel/x64/`.

### Boot Paths

| Path | How | Where validated |
|---|---|---|
| **PVH / Direct kernel** | `qemu-system-x86_64 -kernel kernel/x64/kernel.elf ...` | `kernel/compat/x64*` tests |
| **UEFI / OVMF** | `bootx64.efi` loads `\kernel` ELF from ESP, passes GOP info | `kernel/compat/ovmf.sh`, `ovmfvnc.sh` |

### Memory and Runtime Model (summary)

Key constants from `kernel/x64/kernel.c`:

| Area | Value/Meaning |
|---|---|
| User region | `0x400000 .. 0x800000` |
| Process slots | 4 user processes |
| User page span | `0x200000` physical window per process |
| User stack offset | `USTACK_OFF = 0x7F000` |
| Heap start (`brk`) | `HEAP_OFF = 0x10000` |
| Kernel stack base | `KSTACK0_TOP = 0x1D0000` (arranged to avoid BSS collision) |

### Kernel Heap

- 64 KiB fixed `.bss` area
- 16-byte aligned `kmalloc/kfree`
- Boundary-tag + first-fit + coalescing
- Simple spinlock
- Boot self-test: `HEAP OK: kmalloc/kfree reuse`

This is not an advanced virtual memory manager; it is designed for small in-kernel allocations.

### Process and Isolation

- ELF64 user program loading
- Per-process `CR3`/virtual window
- `fork`, `exec`, `wait`, `brk`
- PIE ASLR (virtual base slots)
- User `#PF` causes process termination (isolation instead of kernel panic)
- `exit` path closes fd/sock and wakes waiters

> Memory note: the user window is not aggressively `kmemzero`’d during exit because that path was sensitive to CR3/mapping. Cleanup/reuse is left to the next exec/load flow.

### Syscall Table (x64 kernel)

Numbers are shared with `compat/ucabi.h`. Not every number has the same scope in every CPU context.

| No | Syscall | BSP x64 kernel | AP | Notes |
|---:|---|---:|---:|---|
| 1 | `write` | Yes | Yes | stdout/stderr serial+screen; fd/socket writes |
| 3 | `getpid` | Yes | Yes | AP returns its special slot identity |
| 4 | `gettick` | Yes | Yes | BSP tick / AP IPI tick |
| 5 | `brk` | Yes | Limited/No | Simple heap growth |
| 6 | `fork` | Yes | No | User process fork |
| 7 | `exec` | Yes | No | ELF from RAM fs or FAT16 |
| 8 | `wait` | Yes | No | Child exit code |
| 9 | `open` | Yes | No | RAM fs/disk |
| 10 | `read` | Yes | No | File/socket |
| 11 | `close` | Yes | No | fd/socket |
| 12 | `lseek` | Yes | No | Simple seek |
| 13 | `create` | Yes | No | New FAT16 file |
| 14 | `screen_write` | Yes | Yes | VGA text |
| 15 | `screen_clear` | Yes | Yes | VGA clear |
| 16 | `screen_color` | Yes | Yes | VGA attr |
| 17 | `beep` | Yes | Yes | PC speaker |
| 18 | `mouse_read` | Yes | No | PS/2 mouse |
| 19 | `mkdir` | Yes | No | FAT16 dir |
| 20 | `unlink` | Yes | No | FAT16 delete |
| 21 | `rmdir` | Yes | No | FAT16 empty dir delete |
| 22 | `defrag` | Yes | No | Simple FAT16 defrag |
| 23-28 | `shm/ipc` | Not in kernel | No | Modeled in ucabi/bridge host shim |
| 29 | `socket` | Yes | No | AF_INET/SOCK_STREAM |
| 30 | `connect` | Yes | No | TCP connect |
| 31 | `send` | Yes | No | TCP send |
| 32 | `recv` | Yes | No | TCP recv |
| 60 | `exit` | Yes | Yes | Process/AP exit |
| 240 | `ping` | Bridge/ABI | - | ucabi test/bridge semantics |

> “Yes” rows apply to the scenarios covered by passing tests; they do not imply full POSIX/Windows semantics.

---

## Drivers & Hardware Support

| Component | Status | Scope | Limit |
|---|---|---|---|
| **VGA text** | Working | 80x25, scrolling, cursor, color attr | Not a graphical UI |
| **UEFI GOP framebuffer** | Partial | 1024x768x32, 8x16 bitmap text drawing, pixel readback | No full font atlas, window manager, compositing |
| **PS/2 keyboard** | Working | TR-Q, UTF-8 Turkish chars, VNC keysym compatibility | Not all layouts |
| **PS/2 mouse** | Working | Packet read, reverse-video cursor | No advanced gesture/scroll protocols |
| **PC speaker** | Working | `beep(freq,ms)` | Simple tone |
| **SB16** | Partial | DSP, ISA DMA5, 16-bit PCM, IRQ5 ack | No recording, mixer, stereo, DSP effects |
| **ATA PIO + FAT16** | Working | open/create/read/write/close/lseek, grow, LFN, mkdir/unlink/rmdir/defrag | Not a modern FS/journaling |
| **PCI + NE2000** | Partial | PCI scan, NE2000 ISA, ARP/IPv4/UDP, single TCP client | Single card/single flow assumptions |
| **USB** | Missing | - | No driver |

---

## SMP (Multicore)

SMP support is at an “experimental but validated start” level.

### What works

- BSP starts AP with LAPIC INIT/SIPI.
- AP: 16-bit -> 32-bit -> 64-bit trampoline.
- AP has its own GDT/TSS/IDT/syscall MSR/CR3 structure.
- AP runs `aphello` in ring3.
- AP syscall scope: `write/getpid/gettick/exit` + `screen_write/screen_clear/screen_color/beep`.
- BSP IPI tick counter and AP user exit are validated by `kernel/compat/x64ap.sh`.

### Intentional limits

- No disk/FAT16, networking, fork/exec/wait/brk on AP.
- AP is not a fully integrated general-purpose scheduler like BSP.
- LAPIC timer did not reliably fire in this QEMU environment, so ticks come from BSP IPI.
- This is not a “full SMP OS” claim.

---

## Networking

The x64 network stack is small and test-oriented.

### Supported

- PCI config scan
- NE2000 ISA (`0x300`)
- ARP
- IPv4
- UDP
- Single-session TCP client
- Socket syscall ABI: `socket`, `connect`, `send`, `recv`, `close`

### Validated scenario

`kernel/compat/x64net.sh`:

- QEMU socket netdev
- ARP request/response
- UDP ping/pong
- TCP connect/echo

### Missing

- DHCP
- DNS
- TCP server
- Retransmit/windowing
- Multiple sockets/concurrent connection management
- Real NIC variety
- OS-internal VNC server (current VNC is on the QEMU side)

---

## A<->B Bridge / UCABI

`compat/ucabi.h` and `compat/ucbridge.c` provide a shared syscall/wire contract between ARM64 tools and the x64 side.

### Wire Format

| Structure | Size | Fields |
|---|---:|---|
| `ucabi_req` | 48 B | `magic`, `version`, `op`, `flags`, `seq`, `arg1..arg4`, `len`, `crc32`, `reserved` |
| `ucabi_resp` | 24 B | `magic`, `version`, `op`, `flags`, `seq`, `status`, `len`, `crc32`, `reserved` |

- Little-endian
- `magic = 'UCAB'`
- `version = 2`
- CRC32 check
- Monotonic `seq` check

### What the bridge does

`ucbridge` is a **host shim**:

- stdin/stdout: 48/24-byte frames + payload
- stderr: diagnostics
- can be used from `pcomm bridge`

Modeled:

- Virtual `fork` / `exec(name,len,pid)` / `wait(pid)` / `exit(code,pid)`
- Bridge fd table (0/1/2 host passthrough; file fds owned by bridge)
- SHM: `shm_create/write/read/destroy`
- IPC: `ipc_send/recv` + `to/from` filters
- File operations: through host filesystem

### What the bridge is not

- Not real B-kernel transport
- Not real context switch/scheduler
- Not real kernel fd/pid namespace
- Not real shared-memory/IPC kernel objects

This distinction matters: ucabi is for protocol/tool integration; it is not proof that “two kernels are fully integrated and running together”.

---

## cc64 Compiler

`cc64/` is the C compiler used in VancOs. Some parts are generated C, so large permanent changes should be made carefully.

### Supported/Validated Areas

- Native build and rootfs test flow
- `-arm64 -s`: AArch64 assembly generation
- Scalar FP, constant tables, int<->float conversions (within ARM64 backend scope)
- PE32+ import table and calculated import directory size
- Unknown import: warning + `kernel32.dll` fallback instead of fatal
- `-arm64` with `-exe/-obj/-run/-c` is rejected independently of flag order
- Win64 callback/x64 float code generation is tested at assembly/import level

### Limits

- `cc64.c` is generated: large structural fixes may require upstream source.
- Win64 callback ABI is incomplete: XMM6-15, rbp preservation, global stack/overflow, thread-safety limits.
- ARM64: fixed frame assumptions, NaN float conditions, no NEON/SIMD.
- PE/DLL/callback execution on real Windows was not validated in this Termux/QEMU environment.

---

## Testing & Validation

### Main Test Commands

| Command | Scope | Dependency |
|---|---|---|
| `./build.sh --target arm` | ARM-only build | clang/make/binutils |
| `./build.sh --target hybrid` | Full hybrid build | + x64/QEMU tools |
| `./boot/test.sh` | UEFI image/component test | build outputs |
| `./rootfs/test.sh` | rootfs tools, cc64, ARM64 backend, ucabi | build outputs |
| `./kernel/compat/test.sh` | x64 kernel, OVMF, GOP, SMP, VNC, disk, net, audio, ucabi | QEMU/OVMF |

### Compat Test Matrix

| Script | Focus |
|---|---|
| `kernel/compat/uefi.sh` | A/B UEFI/kernel twin validation |
| `kernel/compat/ovmf.sh` | Real OVMF UEFI boot |
| `kernel/compat/ovmfvnc.sh` | GOP framebuffer/VNC readback |
| `kernel/compat/x64run.sh` | x64 user-mode execution |
| `kernel/compat/x64longboot.sh` | PVH -> long mode ELF boot |
| `kernel/compat/x64ap.sh` | SMP AP ring3 + IPI |
| `kernel/compat/x64vnc.sh` | QEMU VNC screen/keyboard/mouse |
| `kernel/compat/x64diskboot.sh` | ATA PIO + FAT16 |
| `kernel/compat/x64net.sh` | PCI/NE2000 + ARP/IPv4/UDP/TCP socket |
| `kernel/compat/x64audio.sh` | SB16 DSP + DMA5 + IRQ5 |
| `compat/ucabi.sh` | UCABI wire/protocol/bridge/numbering compatibility |

### Validation Interpretation

- “Test passed” = the scenario covered by that script passed.
- It does not mean “works on real hardware”.
- It does not mean “full driver support exists”.
- VancOs README intentionally keeps this distinction.

---

## Known Limitations & Gaps

This list is intentionally detailed.

### Hardware / Boot

- **No real hardware testing.** x64 OVMF was validated in QEMU; AArch64 OVMF could not be run on this device because `qemu-system-aarch64` is missing.
- **AArch64 UEFI kernel boot is incomplete.** `bootaa64.efi` targets a small BIOS/ELF payload flow; full ARM64 kernel boot via UEFI is not present.
- **Graphics are basic.** GOP has 8x16 bitmap text; no full font atlas, window manager, or compositing.

### Kernel / Memory / SMP

- **AP syscall scope is limited.** No disk/FAT16, networking, fork/exec/wait/brk on AP.
- **AP scheduler is not fully integrated.** AP is not a general-purpose BSP-equivalent scheduler.
- **Timer model is QEMU-specific in practice.** LAPIC timer did not reliably fire in this QEMU environment; BSP IPI ticks are used.
- **Kernel heap is fixed at 64 KiB.** No advanced VMM/VMA/separate user heap manager.
- **Exit cleanup is minimum-safe.** Not full resource lifetime management.

### Drivers

- **USB:** missing.
- **SB16:** PCM playback exists; recording/mixer/stereo/effects missing.
- **Networking:** NE2000 + ARP/IPv4/UDP + single TCP client; DHCP/DNS/TCP server/retransmit/windowing/multiple sockets missing.
- **Disk:** FAT16-focused; no journaling/modern FS.

### A<->B / ABI

- **`ucbridge` is a host shim.** Not real B-kernel transport/context switch.
- **Bridge fd/pid/SHM/IPC are not real kernel objects.** They are protocol models.

### cc64

- **Win64 callback ABI incomplete.**
- **ARM64 NEON/SIMD missing;** frame/NaN condition limits exist.
- **Real Windows PE/DLL/callback execution not validated** in this environment.
- **`cc64.c` is generated C;** large permanent fixes may require upstream source.

---

## Suggested Focus

If the goal is to make VancOs meaningfully stronger (not just bigger), focus in this order:

| Priority | Focus | Why | Expected payoff |
|---:|---|---|---|
| **1** | **SMP/process model hardening** | SMP currently works in a narrow demo scope; AP syscalls/scheduler/resource lifecycle are limited. | Makes the kernel more real: safer process lifecycle, clearer CPU roles, fewer hidden traps. |
| **2** | **Memory management basics (VMA/brk/guard/user heap)** | Fixed 64 KiB kernel heap + simple brk + process windows are enough for tests but fragile for growth. | Enables richer user programs and safer isolation. |
| **3** | **Filesystem/disk robustness** | FAT16 already works; next value is robustness, error handling, and clearer VFS-like boundaries. | Better persistence and less corruption/debug pain. |
| **4** | **Networking realism** | Current stack proves TCP socket ABI, but lacks DHCP/DNS/retransmit/multi-socket. | Moves from demo networking to usable networking. |
| **5** | **A<->B real transport design (careful, staged)** | ucbridge is useful but explicitly a host shim; replacing it is large. | Real hybrid-kernel story, but only after kernel/process basics are solid. |
| **6** | **cc64 backend improvements (targeted)** | Useful, but generated code and ABI complexity make it expensive. | Better compiler capability; best done in narrow, testable slices. |
| **7** | **Graphics/USB/audio expansion** | Visible, but can consume lots of effort before core OS reliability improves. | Better demos; lower core-OS leverage than 1-4. |

**Recommendation:** Focus on **#1 SMP/process lifecycle + #2 memory management basics** first. They improve kernel correctness and unlock other work. Avoid jumping straight into “real A<->B kernel transport” or big cc64 rewrites before process/memory boundaries are solid.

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
