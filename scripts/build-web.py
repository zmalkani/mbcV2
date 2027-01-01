"""Run from the project root with PlatformIO and esptool 4 installed."""
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys

boards = {"cyd": "CYD ILI9341", "cyd-st7789": "CYD ST7789", "devkit": "DevKit ILI9341"}
version = subprocess.check_output(["git", "rev-parse", "--short", "HEAD"], text=True).strip()
core = Path(os.environ.get("PLATFORMIO_CORE_DIR", Path.home() / ".platformio"))
boot_app = core / "packages/framework-arduinoespressif32/tools/partitions/boot_app0.bin"
site = Path("dist")
shutil.copytree("web", site, dirs_exist_ok=True)
for board, name in boards.items():
    subprocess.run(["pio", "run", "-e", board], check=True)
    build = Path(".pio/build") / board
    binary = site / f"{board}-{version}.bin"
    subprocess.run([
        sys.executable, "-m", "esptool", "--chip", "esp32", "merge_bin",
        "-o", binary, "--flash_mode", "dio", "--flash_freq", "40m", "--flash_size", "4MB",
        "0x1000", build / "bootloader.bin", "0x8000", build / "partitions.bin",
        "0xe000", boot_app, "0x10000", build / "firmware.bin"
    ], check=True)
    image = binary.read_bytes()
    if image[0x1000] != 0xe9 or image[0x10000:] != (build / "firmware.bin").read_bytes():
        raise ValueError(f"Unexpected merged image layout for {board}")
    manifest = {
        "name": f"MBC v2 · {name}", "version": version,
        "new_install_prompt_erase": True, "new_install_improv_wait_time": 0,
        "builds": [{"chipFamily": "ESP32", "parts": [{"path": binary.name, "offset": 0}]}]
    }
    (site / f"{board}.json").write_text(json.dumps(manifest, indent=2))
