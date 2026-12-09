#!/usr/bin/env python3
"""Package a self-contained cross-platform OSGO v002 release bundle (.zip + .tar.gz + .hex)."""
from pathlib import Path
import shutil
import tarfile
import zipfile

ROOT = Path(__file__).resolve().parent.parent
VER = (ROOT / "version.txt").read_text().strip()
TAG = f"v{VER}"
HEX_SRC = ROOT / ".pio" / "build" / "nanoatmega328" / "firmware.hex"
DIST = ROOT / "dist"
STAGE = DIST / f"osgo-firmware-{TAG}"

if not HEX_SRC.exists():
    raise SystemExit(f"Missing built firmware: {HEX_SRC}")

if DIST.exists():
    shutil.rmtree(DIST)
STAGE.mkdir(parents=True)

hex_bytes = HEX_SRC.read_text()
hex_name = f"osgo-firmware-{TAG}.hex"

# Copy firmware under both generic and versioned names
(STAGE / "firmware.hex").write_text(hex_bytes)
shutil.copy2(HEX_SRC, DIST / hex_name)

# Copy CLI flashers
for name in ("flash.sh", "flash.bat", "flash.ps1"):
    dst = STAGE / name
    shutil.copy2(ROOT / "flash" / name, dst)
    if name == "flash.sh":
        dst.chmod(0o755)

# Embed firmware into flash_web.html so it works offline via local server or GitHub Pages
web_html = (ROOT / "flash" / "flash_web.html").read_text()
web_html = web_html.replace("__EMBEDDED_HEX_NAME__", hex_name)
web_html = web_html.replace("__EMBEDDED_HEX_DATA__", hex_bytes.strip())
(STAGE / "flash_web.html").write_text(web_html)

(STAGE / "README_FLASH.txt").write_text(
    f"OSGO v002 Custom Firmware {TAG} — Sarmiento Audio Bazar\n"
    "========================================================\n\n"
    "SAFETY FIRST:\n"
    "  Always unplug the Eurorack power ribbon cable BEFORE connecting USB!\n\n"
    "1) macOS / Linux (Terminal):\n"
    "   ./flash.sh\n"
    "   (Requires avrdude: 'brew install avrdude' on macOS, 'sudo apt install avrdude' on Debian/Ubuntu)\n\n"
    "2) Windows 10/11:\n"
    "   Double-click flash.bat (auto-detects COM port & bootloader 57600/115200).\n\n"
    "3) Zero-Install Web Browser (Win / Mac / Linux in Chrome or Edge):\n"
    "   Run 'python3 -m http.server 8000' inside this folder and open http://localhost:8000/flash_web.html\n"
)

zip_path = DIST / f"osgo-firmware-{TAG}-win-mac-linux.zip"
with zipfile.ZipFile(zip_path, "w", zipfile.ZIP_DEFLATED) as zf:
    for p in sorted(STAGE.rglob("*")):
        zf.write(p, p.relative_to(DIST))

tgz_path = DIST / f"osgo-firmware-{TAG}-win-mac-linux.tar.gz"
with tarfile.open(tgz_path, "w:gz") as tf:
    tf.add(STAGE, arcname=STAGE.name)

print("Packaged release artifacts in", DIST)
for p in sorted(DIST.iterdir()):
    if p.is_file():
        print(" -", p.name, p.stat().st_size, "bytes")
