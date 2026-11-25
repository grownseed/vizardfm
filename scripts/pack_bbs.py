#!/usr/bin/env python3
"""
Packs the Browser-Based "Sister" (BBS) web app into a single self-contained
gzipped HTML file (build/bbs.html.gz) and generates a C byte-array header
(src/net/bbs_assets.h) for FM-1 (B)'s XIP SPI flash HTTP server.
"""
import gzip
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
BBS_DIR = os.path.join(ROOT, "bbs")
SRC_DIR = os.path.join(BBS_DIR, "src")
OUT_GZ = os.path.join(ROOT, "build", "bbs.html.gz")
OUT_HTML = os.path.join(ROOT, "build", "bbs.html")
OUT_H = os.path.join(ROOT, "src", "net", "bbs_assets.h")

# Ordered ES modules to bundle into a single classic inline script (zero external requests)
MODULES = [
    "protocol.js",
    "mediabunny.js",
    "renderer.js",
    "io.js",
    "app.js",
]

def strip_module_syntax(src: str) -> str:
    # Remove single-line // comments (outside strings/urls like http://)
    lines = []
    for line in src.splitlines():
        s = line.strip()
        if s.startswith("//"):
            continue
        lines.append(line)
    src = "\n".join(lines)
    # Remove ES import statements (single or multi-line)
    src = re.sub(r"^\s*import\s+[\s\S]*?from\s+['\"][^'\"]+['\"];?\s*$", "", src, flags=re.MULTILINE)
    # Strip 'export ' prefix while preserving declarations
    src = re.sub(r"^\s*export\s+", "", src, flags=re.MULTILINE)
    return src

def minify_js(src: str) -> str:
    out = []
    for line in src.splitlines():
        s = line.strip()
        if not s:
            continue
        out.append(s)
    return "\n".join(out)

def main() -> int:
    with open(os.path.join(BBS_DIR, "index.html"), "r", encoding="utf-8") as f:
        html = f.read()

    bundled_parts = ["(function(){'use strict';"]
    for mod in MODULES:
        with open(os.path.join(SRC_DIR, mod), "r", encoding="utf-8") as f:
            raw = f.read()
        bundled_parts.append(minify_js(strip_module_syntax(raw)))
    bundled_parts.append("})();")
    bundle_js = "\n".join(bundled_parts)

    # Replace external module script tag with inlined bundle
    tag = '<script type="module" src="./src/app.js"></script>'
    if tag not in html:
        print("ERROR: Could not find app.js script tag in bbs/index.html", file=sys.stderr)
        return 1
    packed_html = html.replace(tag, f"<script>\n{bundle_js}\n</script>")

    os.makedirs(os.path.dirname(OUT_GZ), exist_ok=True)
    os.makedirs(os.path.dirname(OUT_H), exist_ok=True)

    raw_bytes = packed_html.encode("utf-8")
    with open(OUT_HTML, "wb") as f:
        f.write(raw_bytes)

    gz_bytes = gzip.compress(raw_bytes, compresslevel=9, mtime=0)
    with open(OUT_GZ, "wb") as f:
        f.write(gz_bytes)

    # Emit C header for XIP SPI flash
    hex_lines = []
    for i in range(0, len(gz_bytes), 16):
        chunk = gz_bytes[i:i+16]
        hex_lines.append("    " + ", ".join(f"0x{b:02X}u" for b in chunk) + ",")

    header = (
        "#ifndef FM1_BBS_ASSETS_H\n"
        "#define FM1_BBS_ASSETS_H\n\n"
        "#include <stdint.h>\n"
        "#include <stddef.h>\n\n"
        f"/* Auto-generated from bbs/ ({len(raw_bytes)} B raw -> {len(gz_bytes)} B gzip) */\n"
        f"static const size_t g_bbs_html_gz_len = {len(gz_bytes)}u;\n"
        "static const uint8_t g_bbs_html_gz[] = {\n"
        + "\n".join(hex_lines)
        + "\n};\n\n"
        "#endif /* FM1_BBS_ASSETS_H */\n"
    )
    with open(OUT_H, "w", encoding="utf-8") as f:
        f.write(header)

    print(f"Packed BBS: {len(raw_bytes)} B raw -> {len(gz_bytes)} B gzipped ({len(gz_bytes)/1024:.1f} kB)")
    if len(gz_bytes) > 45 * 1024:
        print("WARNING: Gzipped BBS exceeds 45 kB target!", file=sys.stderr)
        return 1
    return 0

if __name__ == "__main__":
    sys.exit(main())
