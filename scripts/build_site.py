#!/usr/bin/env python3
"""
Assemble the static VizardFM end-user website in build/site/ for Cloudflare Pages:
  build/site/
    index.html            Landing page + interactive 9-engine showcase + WebMIDI flasher
    flasher.js            M-UPGRADE USB-MIDI SysEx .fwsc flasher (ES module)
    _headers              Cloudflare Pages HTTP headers (WebMIDI/Audio Permissions-Policy)
    screenshots/*.png     Split Bench & native 240x240 TFT renders
    playground/index.html Self-contained BBS web app (from build/bbs.html)
    downloads/            Cloudflare-hosted .fwsc, .bin, fm1_install.py, SHA256SUMS.txt, latest.json
"""
import argparse
import datetime
import hashlib
import json
import os
import shutil
import sys
import urllib.request
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SITE_SRC = ROOT / "site"
SHOTS_SRC = ROOT / "docs" / "screenshots"
BBS_HTML = ROOT / "build" / "bbs.html"
OUT_DIR = ROOT / "build" / "site"


def sha256_file(path: Path) -> str:
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for chunk in iter(lambda: f.read(65536), b""):
            h.update(chunk)
    return h.hexdigest()


def try_fetch(url: str, dst: Path) -> bool:
    try:
        req = urllib.request.Request(url, headers={"User-Agent": "VizardFM-SiteBuilder/1.0"})
        with urllib.request.urlopen(req, timeout=15) as r:
            if r.status != 200:
                return False
            data = r.read()
            if not data:
                return False
            dst.write_bytes(data)
            return True
    except Exception:
        return False


def main() -> int:
    ap = argparse.ArgumentParser(description="Build static VizardFM site for Cloudflare Pages")
    ap.add_argument("--out", default=str(OUT_DIR))
    ap.add_argument("--downloads-dir", default="", help="Directory containing built .fwsc/.bin/fm1_install.py")
    ap.add_argument("--version", default=os.environ.get("VIZARD_VERSION", ""), help="Firmware version tag (e.g. v1.0.0)")
    ap.add_argument("--preserve-from-url", default=os.environ.get("CF_SITE_URL", ""),
                    help="Preserve existing live downloads/ from deployed site if no local .fwsc is built")
    args = ap.parse_args()

    out = Path(args.out).resolve()
    if not BBS_HTML.exists():
        print(f"ERROR: Missing {BBS_HTML} — run `make bbs` first", file=sys.stderr)
        return 1

    shutil.rmtree(out, ignore_errors=True)
    (out / "screenshots").mkdir(parents=True, exist_ok=True)
    (out / "playground").mkdir(parents=True, exist_ok=True)
    dl_dir = out / "downloads"
    dl_dir.mkdir(parents=True, exist_ok=True)

    # 1. index.html, flasher.js & media (showcase video + poster)
    base_url = args.preserve_from_url.strip().rstrip("/")
    index_html = (SITE_SRC / "index.html").read_text(encoding="utf-8")
    if base_url:
        index_html = index_html.replace(
            'content="./media/vizardfm-showcase-poster.jpg"',
            f'content="{base_url}/media/vizardfm-showcase-poster.jpg"',
        )
    flasher_ver = sha256_file(SITE_SRC / "flasher.js")[:10]
    index_html = index_html.replace("from './flasher.js'", f"from './flasher.js?v={flasher_ver}'")
    (out / "index.html").write_text(index_html, encoding="utf-8")
    shutil.copy2(SITE_SRC / "flasher.js", out / "flasher.js")
    media_src = SITE_SRC / "media"
    media_count = 0
    if media_src.is_dir():
        (out / "media").mkdir(parents=True, exist_ok=True)
        for mf in sorted(media_src.iterdir()):
            if mf.is_file():
                shutil.copy2(mf, out / "media" / mf.name)
                media_count += 1

    # 2. Screenshots
    shot_count = 0
    for png in sorted(SHOTS_SRC.glob("*.png")):
        shutil.copy2(png, out / "screenshots" / png.name)
        shot_count += 1

    # 3. Playground (self-contained BBS)
    shutil.copy2(BBS_HTML, out / "playground" / "index.html")

    # 4. Firmware Downloads (from explicit dir, build/fm1/, or preserved from live Cloudflare site)
    src_candidates = []
    if args.downloads_dir:
        src_candidates.append(Path(args.downloads_dir))
    src_candidates.append(ROOT / "build" / "fm1")

    copied_fwsc = None
    copied_bin = None
    copied_py = None
    version = args.version.strip()
    release_date = datetime.date.today().isoformat()

    for d in src_candidates:
        if not d.is_dir():
            continue
        if not copied_fwsc:
            fwscs = sorted(d.glob("*.fwsc"))
            if fwscs:
                shutil.copy2(fwscs[0], dl_dir / "vizard-latest.fwsc")
                copied_fwsc = dl_dir / "vizard-latest.fwsc"
        if not copied_bin:
            bins = sorted(list(d.glob("*-app.bin")) + list(d.glob("vizard.bin")))
            if bins:
                shutil.copy2(bins[0], dl_dir / "vizard-latest-app.bin")
                copied_bin = dl_dir / "vizard-latest-app.bin"
        if not copied_py and (d / "fm1_install.py").is_file():
            shutil.copy2(d / "fm1_install.py", dl_dir / "fm1_install.py")
            copied_py = dl_dir / "fm1_install.py"

    # If no local firmware was built (e.g. push to main), preserve currently live Cloudflare downloads
    if not copied_fwsc and base_url:
        tmp_manifest = dl_dir / "_prev_latest.json"
        if try_fetch(f"{base_url}/downloads/latest.json", tmp_manifest):
            try:
                prev = json.loads(tmp_manifest.read_text(encoding="utf-8"))
                if prev.get("fwscAvailable") and prev.get("fwscFile"):
                    if try_fetch(f"{base_url}/downloads/{prev['fwscFile']}", dl_dir / "vizard-latest.fwsc"):
                        copied_fwsc = dl_dir / "vizard-latest.fwsc"
                        version = version or prev.get("version", "")
                        release_date = prev.get("date", release_date)
                if prev.get("binAvailable"):
                    if try_fetch(f"{base_url}/downloads/vizard-latest-app.bin", dl_dir / "vizard-latest-app.bin"):
                        copied_bin = dl_dir / "vizard-latest-app.bin"
                if prev.get("installerAvailable"):
                    if try_fetch(f"{base_url}/downloads/fm1_install.py", dl_dir / "fm1_install.py"):
                        copied_py = dl_dir / "fm1_install.py"
            except Exception:
                pass
            tmp_manifest.unlink(missing_ok=True)

    # Generate SHA256SUMS.txt over whatever firmware files are present
    checksum_lines = []
    for p in (copied_fwsc, copied_bin, copied_py):
        if p and p.is_file():
            checksum_lines.append(f"{sha256_file(p)}  {p.name}")
    checksums_ok = False
    if checksum_lines:
        (dl_dir / "SHA256SUMS.txt").write_text("\n".join(checksum_lines) + "\n", encoding="utf-8")
        checksums_ok = True

    manifest = {
        "version": version or "dev",
        "date": release_date,
        "fwscAvailable": bool(copied_fwsc),
        "fwscFile": "vizard-latest.fwsc" if copied_fwsc else "",
        "fwscBytes": copied_fwsc.stat().st_size if copied_fwsc else 0,
        "fwscSha256": sha256_file(copied_fwsc) if copied_fwsc else "",
        "binAvailable": bool(copied_bin),
        "installerAvailable": bool(copied_py),
        "checksumsAvailable": checksums_ok,
    }
    (dl_dir / "latest.json").write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")

    # 5. Cloudflare Pages _headers (allow WebMIDI, Mic, System Audio cleanly + smart caching)
    headers_txt = (
        "/*\n"
        "  X-Content-Type-Options: nosniff\n"
        "  Referrer-Policy: strict-origin-when-cross-origin\n"
        "  Permissions-Policy: midi=(self), microphone=(self), display-capture=(self)\n\n"
        "/flasher.js\n"
        "  Cache-Control: public, max-age=0, must-revalidate\n\n"
        "/downloads/latest.json\n"
        "  Cache-Control: public, max-age=60\n\n"
        "/screenshots/*\n"
        "  Cache-Control: public, max-age=3600\n\n"
        "/media/*\n"
        "  Cache-Control: public, max-age=3600\n"
    )
    (out / "_headers").write_text(headers_txt, encoding="utf-8")

    print(
        f"Built static site in {out}: {shot_count} screenshots, {media_count} media files, playground BBS, "
        f"fwsc={'YES' if copied_fwsc else 'pending'}"
    )
    return 0


if __name__ == "__main__":
    sys.exit(main())
