#!/usr/bin/env bash
# SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
# SPDX-License-Identifier: Apache-2.0
# Code-size report of proto/, codec/ and firmware/ for embedded instruction sets, compiled with -Os.
# These are instruction-set compile values, NOT measurements on a specific chip or firmware.
# Needs arm-none-eabi-gcc and riscv-none-elf-gcc on PATH. Usage: tools/size/size_report.sh
set -euo pipefail
cd "$(git rev-parse --show-toplevel)"
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT

report() { # report <label> <gcc> <size> <flags...>
  local label=$1 cc=$2 size=$3; shift 3
  local objs=()
  for src in proto/src/*.c codec/src/*.c dsp/src/*.c firmware/core/*.c firmware/security/*.c firmware/storage/*.c; do
    obj="$out/$label-$(basename "${src%.c}").o"
    "$cc" -std=c99 -Os -ffunction-sections -fdata-sections -Iproto/include -Icodec/include -Idsp/include \
      -Ifirmware/include -Ifirmware/config "$@" -c "$src" -o "$obj"
    objs+=("$obj")
  done
  echo "## $label ($("$cc" -dumpversion), -Os)"
  "$size" -t "${objs[@]}" | sed "s#$out/$label-##"
  echo
}

# Linked image: OHACP share of a minimal image calling every public device API (size_link.c),
# linked with --gc-sections against newlib-nano; bss is the device state (ohacp_dev_t).
link_report() { # link_report <label> <gcc> <size> <defines> <flags...>
  local label=$1 cc=$2 size=$3 defs=$4; shift 4
  local srcs=(proto/src/*.c codec/src/*.c dsp/src/*.c firmware/core/*.c firmware/security/*.c firmware/storage/*.c)
  local common=(-std=c99 -Os -ffunction-sections -fdata-sections -Iproto/include -Icodec/include
    -Idsp/include -Ifirmware/include -Ifirmware/config "$@" -Wl,--gc-sections --specs=nano.specs --specs=nosys.specs)
  # shellcheck disable=SC2086
  "$cc" "${common[@]}" $defs -DOHACP_SIZE_USE_DEV tools/size/size_link.c "${srcs[@]}" -o "$out/$label.elf"
  "$cc" "${common[@]}" tools/size/size_link.c -o "$out/$label-base.elf"
  read -r t1 d1 b1 _ < <("$size" "$out/$label.elf" | tail -1)
  read -r t0 d0 b0 _ < <("$size" "$out/$label-base.elf" | tail -1)
  echo "linked $label ${defs:-(default config)}: code $((t1 - t0)) B, data $((d1 - d0)) B, bss $((b1 - b0)) B"
}

report cortex-m0plus arm-none-eabi-gcc arm-none-eabi-size -mcpu=cortex-m0plus -mthumb
report cortex-m4 arm-none-eabi-gcc arm-none-eabi-size -mcpu=cortex-m4 -mthumb
report rv32imc riscv-none-elf-gcc riscv-none-elf-size -march=rv32imc -mabi=ilp32

echo "## Linked (OHACP share of a minimal image)"
link_report cortex-m0plus arm-none-eabi-gcc arm-none-eabi-size "" -mcpu=cortex-m0plus -mthumb
link_report cortex-m0plus arm-none-eabi-gcc arm-none-eabi-size "-DOHACP_CFG_SPOOL_BYTES=0" -mcpu=cortex-m0plus -mthumb
link_report cortex-m0plus arm-none-eabi-gcc arm-none-eabi-size "-DOHACP_CFG_SPOOL_BYTES=0 -DOHACP_CFG_AUDIO_RING_BYTES=2048 -DOHACP_CFG_LIVE_MSG_MAX=512 -DOHACP_CFG_MAX_SESSIONS=1 -DOHACP_CFG_BIND_SLOTS=2" -mcpu=cortex-m0plus -mthumb
link_report cortex-m0plus arm-none-eabi-gcc arm-none-eabi-size "-DOHACP_PROFILE_NANO" -mcpu=cortex-m0plus -mthumb
link_report cortex-m0plus arm-none-eabi-gcc arm-none-eabi-size "-DOHACP_PROFILE_NANO -DOHACP_AES_EXTERNAL -DOHACP_SIZE_PASSTHROUGH" -mcpu=cortex-m0plus -mthumb
link_report cortex-m0plus arm-none-eabi-gcc arm-none-eabi-size "-DOHACP_PROFILE_NANO -DOHACP_AES_EXTERNAL -DOHACP_SIZE_PASSTHROUGH -DOHACP_CFG_PCM_INPUT=0" -mcpu=cortex-m0plus -mthumb
link_report rv32imc riscv-none-elf-gcc riscv-none-elf-size "" -march=rv32imc -mabi=ilp32
