#!/bin/bash
# Shared helpers for VancOs ARM64 QEMU tests.
# Sourced by tests/kernel/*.sh and kernel/arm64/test.sh.

# Portable temp dir: $TMPDIR if writable, then Termux $PREFIX/tmp, then /tmp.
# No distribution-specific path is hard-coded.
vancos_tmpdir() {
    local base
    for base in "${TMPDIR:-}" "${PREFIX:+$PREFIX/tmp}" /tmp; do
        [ -n "$base" ] || continue
        [ -d "$base" ] && [ -w "$base" ] || continue
        mktemp -d "$base/vancos.XXXXXX" 2>/dev/null && return 0
    done
    echo "ERROR: no writable temporary directory (set TMPDIR)" >&2
    return 1
}

# QEMU must exit 0 after guest poweroff. 124 means timeout; accept it only if
# the guest really reached PSCI system_off (older QEMU may not exit).
vancos_qemu_rc_note() {
    local rc="$1" out="$2"
    if [ "$rc" -eq 0 ]; then
        return 0
    fi
    if [ "$rc" -eq 124 ]; then
        if [ -f "$out" ] && grep -Fq "PSCI: system_off" "$out"; then
            echo "NOTE: qemu timed out after guest poweroff (PSCI system_off)" >&2
            return 0
        fi
        echo "ERROR: qemu timed out (status 124): guest did not power off; possible hang" >&2
    else
        echo "ERROR: qemu exited with status $rc" >&2
    fi
    return 1
}

# Print a useful failure report and keep the temp log for inspection.
vancos_fail() {
    local msg="$1" out="${2:-}" rc="${3:-}"
    KEEP_LOG=1
    echo "FAIL: $msg"
    if [ -n "$rc" ]; then
        case "$rc" in
            0)   echo "  qemu: exited normally" ;;
            124) echo "  qemu: timeout (status 124)" ;;
            *)   echo "  qemu: exited with status $rc" ;;
        esac
    fi
    if [ -n "$out" ] && [ -f "$out" ]; then
        local markers
        markers=$(grep -En "PANIC|panic|Exception|EXCEPTION|System halted|BUG:|kernel fault" "$out" 2>/dev/null | tail -8 || true)
        if [ -n "$markers" ]; then
            echo "  fault markers:"
            printf '%s\n' "$markers" | sed 's/^/    /'
        fi
        echo "  --- last 160 lines: $out ---"
        tail -160 "$out"
        echo "  --- end ---"
    fi
    exit 1
}

vancos_need() {
    local needle="$1" out="$2" rc="${3:-}"
    if grep -Fq "$needle" "$out"; then
        echo "PASS: $needle"
    else
        vancos_fail "missing expected output: $needle" "$out" "$rc"
    fi
}

vancos_need_n() {
    local needle="$1" out="$2" want="${3:-1}" rc="${4:-}" n
    n=$(grep -Fc "$needle" "$out" || true)
    if [ "$n" -ge "$want" ]; then
        echo "PASS: $needle (x$n)"
    else
        vancos_fail "expected '$needle' at least $want times, got $n" "$out" "$rc"
    fi
}
