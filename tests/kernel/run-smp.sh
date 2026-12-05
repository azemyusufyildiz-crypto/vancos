#!/bin/bash
# ARM64 SMP smoke test: PSCI CPU_ON, per-CPU scheduling, cross-CPU fork/exec.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
. "$ROOT/tests/kernel/lib.sh"
K="$ROOT/kernel/arm64/kernel.if"
QEMU="${QEMU:-qemu-system-aarch64}"
TMP="$(vancos_tmpdir)" || exit 1
OUT="$TMP/out.txt"
LAST_RC=0
trap 'if [ "${KEEP_LOG:-0}" = 1 ]; then echo "log kept: $OUT"; else rm -rf "$TMP"; fi' EXIT

if ! command -v "$QEMU" >/dev/null 2>&1; then echo "SKIP: qemu missing"; exit 0; fi
(cd "$ROOT/kernel/arm64" && ./build.sh >/dev/null)

CMDS=$(cat <<'CMD'

smpstart
smpinfo
spawn
spawn
spawn
spawnuser
spawnuser
sleep 400
ps
tlbshoot
asidtest
execelf /bin/forktest
sleep 500
execelf /bin/spawntest
sleep 500
execelf /bin/exectest
sleep 500
ps
poweroff
CMD
)
set +e
printf '%s\n' "$CMDS" | timeout 55 "$QEMU" -machine virt -cpu cortex-a57 \
    -smp 4 -m 256M -nographic -no-reboot -kernel "$K" \
    -device virtio-rng-device -monitor none -serial stdio > "$OUT" 2>&1
LAST_RC=$?
set -e
vancos_qemu_rc_note "$LAST_RC" "$OUT" || vancos_fail "qemu did not shut down cleanly" "$OUT" "$LAST_RC"

pass(){ echo "PASS: $1"; }
fail(){ vancos_fail "$1" "$OUT" "${LAST_RC:-}"; }
need(){ vancos_need "$1" "$OUT" "${LAST_RC:-}"; }

need "VancOs ARM64 kernel"
need "smp: CPU1 online"
need "smp: CPU2 online"
need "smp: CPU3 online"
need "SMP online mask: 0x000000000000000f"
need "spawned kernel task"
need "spawned EL0 task"
need "tlbshoot: PASS (3 acks)"
need "asidtest: PASS"
need "forkwait-child"
need "forkwait-parent"
need "forktest ppid=0 status=42"
need "spawn-done"
need "exec: pid="

# The demo tasks must have actually run on more than one physical CPU.
cpus=$(grep -oE '\[k[0-9]+ cpu[0-9]+\]' "$OUT" | grep -oE 'cpu[0-9]+' | sort -u | wc -l)
if [ "$cpus" -ge 2 ]; then pass "demo tasks ran on $cpus CPUs"; else fail "demo tasks only observed on $cpus CPU(s)"; fi

if grep -Fq "System halted." "$OUT"; then fail "kernel halted"; fi
if grep -Fq "exec-fail" "$OUT"; then fail "exec did not replace the image"; fi
if grep -Fq "*** EXCEPTION ***" "$OUT"; then fail "unexpected kernel/user exception"; fi

echo "SMP smoke: PASS"
