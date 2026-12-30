#!/usr/bin/env python3
"""
Compile and execute the real firmware Dashboard renderer (src/dashboard.cpp)
on the host against a lightweight Arduino/EPD shim to generate pixel-exact
e-paper display preview PNGs in docs/.

Usage:
    ./scripts/render_previews.py
"""

import os
import subprocess
import tempfile
from PIL import Image, ImageOps


def main():
    repo_root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    shim_dir  = os.path.join(repo_root, "scripts", "preview_shim")
    inc_dir   = os.path.join(repo_root, "include")
    src_dir   = os.path.join(repo_root, "src")
    docs_dir  = os.path.join(repo_root, "docs")
    os.makedirs(docs_dir, exist_ok=True)

    with tempfile.TemporaryDirectory(prefix="ha_eink_preview_") as tmpdir:
        bin_path = os.path.join(tmpdir, "render_preview")
        cmd = [
            "g++", "-std=c++17", "-O2", "-Wall", "-Wextra",
            f"-I{shim_dir}",
            f"-I{inc_dir}",
            "-include", os.path.join(shim_dir, "epd_e2266js0c1.h"),
            os.path.join(shim_dir, "preview_main.cpp"),
            os.path.join(src_dir, "dashboard.cpp"),
            "-o", bin_path,
        ]
        subprocess.run(cmd, check=True)
        subprocess.run([bin_path, tmpdir], check=True)

        for name in ("preview_26", "preview_29"):
            ppm_path = os.path.join(tmpdir, f"{name}.ppm")
            png_path = os.path.join(docs_dir, f"{name}.png")
            img = Image.open(ppm_path)
            # Upscale 2x crisp nearest-neighbor so individual AA pixels remain sharp on HiDPI screens
            img = img.resize((img.width * 2, img.height * 2), Image.NEAREST)
            # Subtle 2px bezel frame so the warm e-paper white stands out on both light & dark themes
            img = ImageOps.expand(img, border=2, fill=(0x2C, 0x2F, 0x33))
            img.save(png_path, optimize=True)
            print(f"Wrote {png_path} ({img.width}x{img.height})")


if __name__ == "__main__":
    main()
