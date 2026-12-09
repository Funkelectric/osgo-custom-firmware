from datetime import datetime
from pathlib import Path
import os

Import("env")

# Skip version bump on clean target
if "clean" not in COMMAND_LINE_TARGETS and not env.IsCleanTarget():
    project_dir = Path(env["PROJECT_DIR"])
    ver_file = project_dir / "version.txt"
    header_file = project_dir / "src" / "build_info.h"

    if os.environ.get("OSGO_VERSION_BUMPED") != "1":
        os.environ["OSGO_VERSION_BUMPED"] = "1"
        raw = ver_file.read_text().strip() if ver_file.exists() else "1.0.0"
        parts = raw.split(".")
        major = int(parts[0]) if len(parts) > 0 and parts[0].isdigit() else 1
        minor = int(parts[1]) if len(parts) > 1 and parts[1].isdigit() else 0
        patch = int(parts[2]) if len(parts) > 2 and parts[2].isdigit() else 0
        patch += 1
        new_ver = f"{major}.{minor}.{patch}"
        ver_file.write_text(new_ver + "\n")
    else:
        new_ver = ver_file.read_text().strip()

    date_str = datetime.now().strftime("%d/%m/%Y")
    header_content = (
        "#pragma once\n"
        "// Auto-generated on every PlatformIO build by scripts/bump_version.py\n"
        f'#define FW_VERSION_STR "v{new_ver}"\n'
        f'#define FW_BUILD_DATE  "{date_str}"\n'
    )
    header_file.write_text(header_content)
    print(f"[OSGO] Build version: v{new_ver} ({date_str})")
