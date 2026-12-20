#!/bin/sh
set -u
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
fail=0

check_forbidden() {
    label=$1; shift
    pattern=$1; shift
    if rg -n "$pattern" "$@" --glob '*.h' --glob '*.cpp'; then
        echo "ERROR: forbidden dependency in $label"
        fail=1
    fi
}

check_forbidden apps '#include[[:space:]]*"(core|drivers|services|platform)/|pocketos/(internal|platform)\.h' "$ROOT/src/apps"
check_forbidden services '#include[[:space:]]*"platform/|pocketos/platform\.h' "$ROOT/src/services"
check_forbidden vm '#include[[:space:]]*"(core|drivers|services|platform|pocketos)/' "$ROOT/src/vm"
check_forbidden abi 'std::|#include[[:space:]]*<(string|vector|array|memory)>' "$ROOT/src/abi"

[ "$fail" -eq 0 ] || exit 1
echo "PocketOS dependency boundaries: PASS"
