#!/usr/bin/env bash
# Reproduce the RC2 host evidence where LLVM is unavailable. The original
# release scripts prefer clang. Suppress only the clang-specific driver flag
# and GCC's existing compact-RC1-format indentation warning.
set -eu
args=()
for arg in "$@"; do
    case "$arg" in -Wno-unused-command-line-argument) ;; *) args+=("$arg");; esac
done
exec "${GXX:-g++}" -Wno-misleading-indentation "${args[@]}"
