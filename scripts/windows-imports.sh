#!/usr/bin/env bash
# Shared by the static check and the portable Windows packager.
mapfile -t system_patterns < "$(dirname -- "${BASH_SOURCE[0]}")/windows-system.txt"
is_system_dll() {
    local pattern
    for pattern in "${system_patterns[@]}"; do
        # Intentional glob matching for Windows API sets.
        # shellcheck disable=SC2053
        [[ ${1,,} == $pattern ]] && return 0
    done
    return 1
}
