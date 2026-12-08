#!/usr/bin/env bash
# Builds the Paradise program (Cortex-M3, Thumb). Needs clang, ld.lld and llvm-objcopy.
# Usage: firmware/build.sh [output.bin]   (default: build/firmware/tama_hid.bin)
set -euo pipefail

here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
out="${1:-${here}/../build/firmware/tama_hid.bin}"
work="$(mktemp -d)"
trap 'rm -rf "${work}"' EXIT

find_tool() {
    local name="$1" candidate
    for candidate in "${name}" "${name}"-[0-9]* /usr/lib/llvm-*/bin/"${name}"; do
        if command -v "${candidate}" >/dev/null 2>&1; then
            command -v "${candidate}"
            return 0
        fi
    done
    echo "${name} not found. Run scripts/install_dependensies.sh" >&2
    return 1
}

clang_bin="$(find_tool clang)"
lld_bin="$(find_tool ld.lld)"
objcopy_bin="$(find_tool llvm-objcopy)"

mkdir -p "$(dirname "${out}")"
"${clang_bin}" --target=thumbv7m-none-eabi -mcpu=cortex-m3 -mthumb -ffreestanding -nostdlib -Os -fno-common -Wall \
    -c "${here}/tama_hid.c" -o "${work}/tama_hid.o"
"${lld_bin}" -T "${here}/link.ld" --no-rosegment "${work}/tama_hid.o" -o "${work}/tama_hid.elf"
"${objcopy_bin}" -O binary "${work}/tama_hid.elf" "${out}"

# the image is loaded into a 64 KB window
size="$(stat -c %s "${out}")"
if [ "${size}" -gt 65536 ]; then
    echo "tama_hid.bin is ${size} bytes, the limit is 65536" >&2
    exit 1
fi
echo "done: ${out} (${size} bytes)"
