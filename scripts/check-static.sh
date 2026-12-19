#!/usr/bin/env bash
set -euo pipefail

# Inspect the target without executing it on the build host.
export LC_ALL=C
headers=$("$1" -p "$3")
case "$2" in
    Linux)
        if [[ $headers != *"file format elf"* || $headers =~ [[:space:]](NEEDED|INTERP)[[:space:]] ]]; then
            echo "Expected a static ELF executable without a dynamic loader or shared libraries: $3" >&2
            exit 1
        fi ;;
    Windows)
        if [[ $headers != *"file format pei-"* || $headers != *"DLL Name:"* ]]; then
            echo "Cannot verify PE imports for $3" >&2
            exit 1
        fi
        # shellcheck source=scripts/windows-imports.sh
        source "$(dirname -- "$0")/windows-imports.sh"
        failed=0
        while read -r label name dll; do
            [[ $label == DLL && $name == Name: ]] || continue
            if ! is_system_dll "$dll"; then
                echo "Unexpected DLL import: $dll" >&2
                failed=1
            fi
        done <<< "$headers"
        exit "$failed" ;;
    *) echo "Unsupported target: $2" >&2; exit 2 ;;
esac
