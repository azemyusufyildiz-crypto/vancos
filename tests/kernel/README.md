# VancOs ARM64 kernel test harness

These scripts boot `kernel/arm64/kernel.if` under `qemu-system-aarch64` and
check the serial log. They are **QEMU smoke tests**, not real-hardware or
long-run stress validation.

## Requirements

- `qemu-system-aarch64`
- `timeout`, `dd`, `grep`, `bash`
- `clang` and `ld.lld` for `kernel/arm64/build.sh`
- A writable temporary directory

If QEMU is missing, every script prints `SKIP: qemu missing` and exits 0.

## Common behavior (`lib.sh`)

All scripts source `tests/kernel/lib.sh`.

- `vancos_tmpdir()` picks the first writable directory from `$TMPDIR`,
  `$PREFIX/tmp`, then `/tmp`. No Termux-specific path is hard-coded.
- QEMU runs with `-monitor none -serial stdio`, so the guest's `poweroff`
  ends QEMU and its exit status can be checked.
- A non-zero QEMU status fails the test. A `timeout` status 124 is accepted
  only when the log contains `PSCI: system_off`; otherwise it is reported as
  a possible hang.
- On failure, the script prints the QEMU status, fault markers, and the last
  160 log lines, and keeps the full log (`log kept: ...`).
- Set `KEEP_LOG=1` to keep the log even when the test passes.

Useful variables:

| Variable | Meaning |
|---|---|
| `QEMU` | QEMU binary (default `qemu-system-aarch64`) |
| `TMPDIR` | Preferred temporary-directory root |
| `KEEP_LOG=1` | Keep the temporary log and disk image after a run |

## Scripts

| Script | CPUs | What it covers |
|---|---|---|
| `run-smoke.sh` | 1 | Stage 01/02 smoke: MMU, PMM, syscalls, ELF, negative ELF tests, VFS/procfs basics |
| `run-smp.sh` | 4 | CPU online, TLB shootdown, ASID, cross-CPU tasks, `fork/wait/spawn/exec` |
| `run-vfs.sh` | 1 | VFS/ramfs/procfs, file operations, `fssave`/`fsload` |
| `run-vancfs.sh` | 1 | VancFS format, mount, write, reboot persistence, injected commit failure + journal replay |
| `run-vancfs-modern.sh` | 4 | Modern virtio-mmio v2, `VIRTIO_F_VERSION_1`, VancFS stress/fsck |
| `run-vancfs-smp.sh` | 4 | Nine boots: VancFS stress, journal replay, fsck repair, backup superblock recovery |

`kernel/arm64/test.sh` is the smaller kernel smoke test; it uses the same
helpers.

## Running

From the repository root:

```sh
./kernel/arm64/build.sh
./kernel/arm64/test.sh
./tests/kernel/run-smoke.sh
./tests/kernel/run-smp.sh
./tests/kernel/run-vfs.sh
./tests/kernel/run-vancfs.sh
./tests/kernel/run-vancfs-modern.sh
./tests/kernel/run-vancfs-smp.sh
```

`run-vancfs-smp.sh` is the longest test (nine QEMU boots, up to 90 seconds
per boot).

## Pass criteria and limits

A script prints `PASS` only for the scenarios it checks. It does not prove:

- real ARM hardware behavior,
- freedom from races or long-run stability,
- production filesystem durability (VancFS has no write barriers/FUA),
- full POSIX/Unix semantics.

See [`docs/kernel/stage01-audit.md`](../../docs/kernel/stage01-audit.md) for
the current hardening notes and known gaps.
