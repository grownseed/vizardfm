#!/usr/bin/env python3
"""
Packs the Browser-Based "Sister" (BBS) web app + end-user guide (docs/USER_GUIDE.md)
into a single self-contained gzipped HTML file (build/bbs.html.gz) and generates a
C byte-array header (src/net/bbs_assets.h) for FM-1 (B)'s XIP SPI flash HTTP server.
"""
import gzip
import html as html_lib
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
BBS_DIR = os.path.join(ROOT, "bbs")
SRC_DIR = os.path.join(BBS_DIR, "src")
DOCS_MD = os.path.join(ROOT, "docs", "USER_GUIDE.md")
OUT_GZ = os.path.join(ROOT, "build", "bbs.html.gz")
OUT_HTML = os.path.join(ROOT, "build", "bbs.html")
OUT_H = os.path.join(ROOT, "src", "net", "bbs_assets.h")

MODULES = [
    "protocol.js",
    "mediabunny.js",
    "scenes/eyesy.js",
    "scenes/scope.js",
    "scenes/atari.js",
    "scenes/lzx.js",
    "scenes/dx7.js",
    "scenes/horizon.js",
    "scenes/logo.js",
    "scenes/zenith.js",
    "scenes/talking_head.js",
    "renderer.js",
    "io.js",
    "app.js",
]

def render_inline_md(text: str) -> str:
    s = html_lib.escape(text, quote=False)
    s = re.sub(r"`([^`]+)`", r"<code>\1</code>", s)
    s = re.sub(r"\*\*([^*]+)\*\*", r"<strong>\1</strong>", s)
    s = re.sub(r"\*([^*]+)\*", r"<em>\1</em>", s)
    return s

def markdown_to_sections_html(md: str) -> str:
    """Convert docs/USER_GUIDE.md into searchable <section> HTML blocks."""
    lines = md.splitlines()
    out = ["<section>"]
    in_ul = False
    in_ol = False
    in_table = False

    def close_blocks():
        nonlocal in_ul, in_ol, in_table
        if in_ul:
            out.append("</ul>")
            in_ul = False
        if in_ol:
            out.append("</ol>")
            in_ol = False
        if in_table:
            out.append("</tbody></table>")
            in_table = False

    i = 0
    while i < len(lines):
        raw = lines[i]
        s = raw.strip()
        if not s:
            close_blocks()
            i += 1
            continue
        if s == "---":
            close_blocks()
            out.append("<hr>")
            i += 1
            continue
        if s.startswith("## "):
            close_blocks()
            out.append("</section><section>")
            out.append(f"<h2>{render_inline_md(s[3:])}</h2>")
            i += 1
            continue
        if s.startswith("# "):
            close_blocks()
            out.append(f"<h1>{render_inline_md(s[2:])}</h1>")
            i += 1
            continue
        if s.startswith("### "):
            close_blocks()
            out.append(f"<h3>{render_inline_md(s[4:])}</h3>")
            i += 1
            continue
        if s.startswith("|") and s.endswith("|"):
            cells = [c.strip() for c in s.strip("|").split("|")]
            if not in_table:
                close_blocks()
                out.append("<table><thead><tr>" + "".join(f"<th>{render_inline_md(c)}</th>" for c in cells) + "</tr></thead><tbody>")
                in_table = True
                # Skip separator row | :--- | ... |
                if i + 1 < len(lines) and re.match(r"^\|\s*:?-+", lines[i + 1].strip()):
                    i += 1
            else:
                out.append("<tr>" + "".join(f"<td>{render_inline_md(c)}</td>" for c in cells) + "</tr>")
            i += 1
            continue
        m_ol = re.match(r"^\d+\.\s+(.*)$", s)
        if m_ol:
            if in_ul or in_table:
                close_blocks()
            if not in_ol:
                out.append("<ol>")
                in_ol = True
            out.append(f"<li>{render_inline_md(m_ol.group(1))}</li>")
            i += 1
            continue
        if s.startswith("* ") or s.startswith("- "):
            if in_ol or in_table:
                close_blocks()
            if not in_ul:
                out.append("<ul>")
                in_ul = True
            out.append(f"<li>{render_inline_md(s[2:])}</li>")
            i += 1
            continue

        close_blocks()
        out.append(f"<p>{render_inline_md(s)}</p>")
        i += 1

    close_blocks()
    out.append("</section>")
    return "".join(out)

def strip_module_syntax(src: str) -> str:
    lines = []
    for line in src.splitlines():
        if line.strip().startswith("//"):
            continue
        lines.append(line)
    src = "\n".join(lines)
    src = re.sub(r"^\s*import\s+[\s\S]*?from\s+['\"][^'\"]+['\"];?\s*$", "", src, flags=re.MULTILINE)
    src = re.sub(r"^\s*export\s+", "", src, flags=re.MULTILINE)
    return src

def strip_inline_js_comments(line: str) -> str:
    """Safely strip trailing // comments without touching strings or regex/URLs."""
    in_q = None
    esc = False
    i = 0
    n = len(line)
    while i < n:
        ch = line[i]
        if esc:
            esc = False
            i += 1
            continue
        if in_q:
            if ch == "\\":
                esc = True
            elif ch == in_q:
                in_q = None
            i += 1
            continue
        if ch in ("'", '"', "`"):
            in_q = ch
            i += 1
            continue
        if ch == "/" and i + 1 < n and line[i + 1] == "/":
            # Avoid breaking regexes like /.../g if preceded by non-space/non-delim; safe when preceded by space/;/}/)
            if i == 0 or line[i - 1] in " \t;})],":
                return line[:i].rstrip()
        i += 1
    return line


def minify_js_line(line: str) -> str:
    # Skip space-collapsing on lines containing regex literals (e.g. /foo bar/g)
    if re.search(r"[=(,\[!?:&|]\s*/[^/*]", line):
        return line
    out = []
    in_q = None
    esc = False
    i = 0
    n = len(line)
    while i < n:
        ch = line[i]
        if in_q:
            out.append(ch)
            if esc:
                esc = False
            elif ch == "\\":
                esc = True
            elif ch == in_q:
                in_q = None
            i += 1
            continue
        if ch in ("'", '"', "`"):
            in_q = ch
            out.append(ch)
            i += 1
            continue
        if ch in (" ", "\t"):
            while i < n and line[i] in (" ", "\t"):
                i += 1
            prev = out[-1] if out else ""
            nxt = line[i] if i < n else ""
            if prev and nxt and (prev.isalnum() or prev in "_$") and (nxt.isalnum() or nxt in "_$"):
                out.append(" ")
            elif prev in ("+", "-") and nxt == prev:
                out.append(" ")
            elif prev == "/" or nxt == "/":
                out.append(" ")
            continue
        if ch == "0" and i + 2 < n and line[i + 1] == "." and line[i + 2].isdigit():
            prev = out[-1] if out else ""
            if not (prev.isalnum() or prev in "_$."):
                i += 1
                continue
        out.append(ch)
        i += 1
    return "".join(out)


def minify_js(src: str) -> str:
    out = []
    buf = ""
    in_tmpl = False
    for raw_line in src.splitlines():
        if in_tmpl:
            out.append(raw_line)
            # Count unescaped backticks to detect end of multi-line template literal
            esc = False
            for ch in raw_line:
                if esc:
                    esc = False
                elif ch == "\\":
                    esc = True
                elif ch == "`":
                    in_tmpl = not in_tmpl
            continue
        s = strip_inline_js_comments(raw_line.strip()).strip()
        if not s:
            continue
        # Check whether this line opens an unclosed template literal
        opens_tmpl = False
        q = None
        esc = False
        for ch in s:
            if q:
                if esc:
                    esc = False
                elif ch == "\\":
                    esc = True
                elif ch == q:
                    q = None
            elif ch in ("'", '"', "`"):
                q = ch
        if q == "`":
            opens_tmpl = True
        if opens_tmpl:
            if buf:
                out.append(buf)
                buf = ""
            out.append(s)
            in_tmpl = True
        else:
            ml = minify_js_line(s)
            if buf and buf[-1] in ";{},([" and "`" not in buf and "`" not in ml and not ml.startswith(("//", "/*")):
                buf += ml
            else:
                if buf:
                    out.append(buf)
                buf = ml
    if buf:
        out.append(buf)
    return "\n".join(out)


def minify_html_chrome(html: str) -> str:
    html = re.sub(r"<!--(?!BBS_USER_GUIDE_HTML)[\s\S]*?-->", "", html)
    def min_css(m):
        c = re.sub(r"/\*[\s\S]*?\*/", "", m.group(1))
        c = re.sub(r"\s*([{}:;,>+~])\s*", r"\1", c)
        c = re.sub(r"\s+", " ", c)
        return "<style>" + c.strip() + "</style>"
    html = re.sub(r"<style>([\s\S]*?)</style>", min_css, html)
    html = "\n".join(line.strip() for line in html.splitlines() if line.strip())
    html = re.sub(r">\s+<", "><", html)
    return html

def main() -> int:
    with open(os.path.join(BBS_DIR, "index.html"), "r", encoding="utf-8") as f:
        html = minify_html_chrome(f.read())

    if os.path.exists(DOCS_MD):
        with open(DOCS_MD, "r", encoding="utf-8") as f:
            docs_html = markdown_to_sections_html(f.read())
        html = html.replace("<!--BBS_USER_GUIDE_HTML-->", docs_html)

    bundled_parts = ["(function(){'use strict';"]
    for mod in MODULES:
        with open(os.path.join(SRC_DIR, mod), "r", encoding="utf-8") as f:
            raw = f.read()
        bundled_parts.append(minify_js(strip_module_syntax(raw)))
    bundled_parts.append("})();")
    bundle_js = "\n".join(bundled_parts)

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

    hex_lines = []
    for i in range(0, len(gz_bytes), 16):
        chunk = gz_bytes[i:i+16]
        hex_lines.append("    " + ", ".join(f"0x{b:02X}u" for b in chunk) + ",")

    header = (
        "#ifndef FM1_BBS_ASSETS_H\n"
        "#define FM1_BBS_ASSETS_H\n\n"
        "#include <stdint.h>\n"
        "#include <stddef.h>\n\n"
        f"/* Auto-generated from bbs/ + docs/USER_GUIDE.md ({len(raw_bytes)} B raw -> {len(gz_bytes)} B gzip) */\n"
        f"static const size_t g_bbs_html_gz_len = {len(gz_bytes)}u;\n"
        "static const uint8_t g_bbs_html_gz[] = {\n"
        + "\n".join(hex_lines)
        + "\n};\n\n"
        "#endif /* FM1_BBS_ASSETS_H */\n"
    )
    with open(OUT_H, "w", encoding="utf-8") as f:
        f.write(header)

    print(f"Packed BBS (+User Guide): {len(raw_bytes)} B raw -> {len(gz_bytes)} B gzipped ({len(gz_bytes)/1024:.1f} kB)")
    if len(gz_bytes) > 96 * 1024:
        print("WARNING: Gzipped BBS exceeds 96 kB target!", file=sys.stderr)
        return 1
    return 0

if __name__ == "__main__":
    sys.exit(main())
