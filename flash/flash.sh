#!/usr/bin/env bash
# OSGO v002 One-Command Firmware Flasher (macOS & Linux)
# Flashes ATmega328P via avrdude, auto-detecting serial port and bootloader baud (57600 / 115200).
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
DEFAULT_HEX="${SCRIPT_DIR}/firmware.hex"
if [[ ! -f "${DEFAULT_HEX}" ]]; then
  DEFAULT_HEX="${SCRIPT_DIR}/../.pio/build/nanoatmega328/firmware.hex"
fi

HEX_FILE="${DEFAULT_HEX}"
PORT=""
BAUD="auto"
AUTO_YES=0
DRY_RUN=0

usage() {
  cat <<EOF
OSGO v002 Firmware Flasher (macOS / Linux)
Usage: $(basename "$0") [options]
  --hex <file>     Path to Intel .hex firmware (default: ${DEFAULT_HEX})
  --port <device>  Serial device (e.g. /dev/cu.usbserial-A5069RR4 or /dev/ttyUSB0)
  --baud <rate>    57600, 115200, or auto (default: auto)
  --yes, -y        Skip Eurorack ribbon confirmation prompt
  --dry-run        Detect tools and port without writing flash
  --help, -h       Show this help
EOF
}

while [[ $# -gt 0 ]]; do
  case "$1" in
    --hex)     HEX_FILE="$2"; shift 2 ;;
    --port)    PORT="$2"; shift 2 ;;
    --baud)    BAUD="$2"; shift 2 ;;
    --yes|-y)  AUTO_YES=1; shift ;;
    --dry-run) DRY_RUN=1; shift ;;
    --help|-h) usage; exit 0 ;;
    *) echo "Unknown option: $1" >&2; usage; exit 1 ;;
  esac
done

if [[ ! -f "${HEX_FILE}" ]]; then
  echo "ERROR: Firmware .hex file not found at: ${HEX_FILE}" >&2
  exit 1
fi

find_avrdude() {
  if command -v avrdude >/dev/null 2>&1; then
    command -v avrdude
    return 0
  fi
  local candidates=(
    "/opt/homebrew/bin/avrdude"
    "/usr/local/bin/avrdude"
    "${HOME}/.platformio/packages/tool-avrdude/bin/avrdude"
  )
  for c in "${candidates[@]}"; do
    if [[ -x "$c" ]]; then
      echo "$c"
      return 0
    fi
  done
  local ard
  ard=$(find "${HOME}/Library/Arduino15/packages/arduino/tools/avrdude" "${HOME}/.arduino15/packages/arduino/tools/avrdude" -name avrdude -type f 2>/dev/null | head -n 1 || true)
  if [[ -n "$ard" && -x "$ard" ]]; then
    echo "$ard"
    return 0
  fi
  return 1
}

find_avrdude_conf() {
  local bin="$1"
  local base_dir
  base_dir="$(cd "$(dirname "$bin")/.." && pwd)"
  local confs=(
    "${base_dir}/etc/avrdude.conf"
    "${base_dir}/avrdude.conf"
    "/opt/homebrew/etc/avrdude.conf"
    "/usr/local/etc/avrdude.conf"
    "/etc/avrdude.conf"
  )
  for cf in "${confs[@]}"; do
    if [[ -f "$cf" ]]; then
      echo "$cf"
      return 0
    fi
  done
  return 1
}

AVRDUDE_BIN="$(find_avrdude || true)"
if [[ -z "${AVRDUDE_BIN}" ]]; then
  echo "ERROR: avrdude was not found on this system." >&2
  if [[ "$(uname -s)" == "Darwin" ]]; then
    echo "Install it via Homebrew:  brew install avrdude" >&2
  else
    echo "Install it via apt/pacman/dnf:  sudo apt install avrdude" >&2
  fi
  echo "Or open flash_web.html in Chrome/Edge (zero-install WebSerial flasher)." >&2
  exit 1
fi

AVRDUDE_CONF="$(find_avrdude_conf "${AVRDUDE_BIN}" || true)"

detect_ports() {
  if [[ "$(uname -s)" == "Darwin" ]]; then
    ls -1 /dev/cu.usbserial* /dev/cu.wchusbserial* /dev/cu.SLAB_USBtoUART* /dev/cu.usbmodem* 2>/dev/null || true
  else
    ls -1 /dev/ttyUSB* /dev/ttyACM* 2>/dev/null || true
  fi
}

if [[ -z "${PORT}" ]]; then
  PORTS=()
  while IFS= read -r line; do
    [[ -n "$line" ]] && PORTS+=("$line")
  done < <(detect_ports)

  if [[ ${#PORTS[@]} -eq 0 ]]; then
    echo "ERROR: No Arduino Nano USB serial port detected." >&2
    echo "Connect OSGO v002 via USB (with Eurorack power ribbon disconnected) and retry, or pass --port <device>." >&2
    exit 1
  elif [[ ${#PORTS[@]} -eq 1 ]]; then
    PORT="${PORTS[0]}"
  else
    echo "Multiple serial ports detected:"
    for i in "${!PORTS[@]}"; do
      echo "  [$i] ${PORTS[$i]}"
    done
    read -r -p "Select port number [0]: " idx
    idx="${idx:-0}"
    PORT="${PORTS[$idx]}"
  fi
fi

echo "============================================================"
echo " OSGO v002 Firmware Flasher (Sarmiento Audio Bazar)"
echo "============================================================"
echo " Firmware : ${HEX_FILE}"
echo " Port     : ${PORT}"
echo " avrdude  : ${AVRDUDE_BIN}"
echo "============================================================"

if [[ ${AUTO_YES} -eq 0 && ${DRY_RUN} -eq 0 ]]; then
  echo ""
  echo "SAFETY CHECK: Confirm the Eurorack power ribbon cable is DISCONNECTED from OSGO."
  read -r -p "Press ENTER to start flashing (or Ctrl+C to abort)..."
fi

run_flash() {
  local rate="$1"
  local args=(-v -p atmega328p -c arduino -P "${PORT}" -b "${rate}" -D -U "flash:w:${HEX_FILE}:i")
  if [[ -n "${AVRDUDE_CONF}" ]]; then
    args=(-C "${AVRDUDE_CONF}" "${args[@]}")
  fi
  if [[ ${DRY_RUN} -eq 1 ]]; then
    echo "[dry-run] ${AVRDUDE_BIN} ${args[*]}"
    return 0
  fi
  "${AVRDUDE_BIN}" "${args[@]}"
}

if [[ "${BAUD}" == "auto" ]]; then
  echo "Trying classic Nano bootloader (57600 baud)..."
  if run_flash 57600; then
    echo ""
    echo "SUCCESS: OSGO v002 flashed and verified at 57600 baud!"
    exit 0
  fi
  echo ""
  echo "57600 baud did not sync. Retrying modern Optiboot bootloader (115200 baud)..."
  if run_flash 115200; then
    echo ""
    echo "SUCCESS: OSGO v002 flashed and verified at 115200 baud!"
    exit 0
  fi
  echo "ERROR: Upload failed at both 57600 and 115200 baud." >&2
  exit 1
else
  run_flash "${BAUD}"
  echo ""
  echo "SUCCESS: OSGO v002 flashed and verified at ${BAUD} baud!"
fi
