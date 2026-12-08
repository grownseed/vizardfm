#!/usr/bin/env python3
"""
Build a real, flashable M-VAVE FM-1 firmware package (build/fm1/vizard.fwsc)
using JieLi's Linux pi32v2 Clang toolchain + hugelton/felucca-bsp (MPL-2.0) +
the 3 Apache-2.0 boot/config blobs from JieLi's fw-AC79_AIoT_SDK.

Outputs in build/fm1/:
  - vizard.fwsc   Flashable M-VAVE FM-1 firmware package (USB-MIDI / Web installer)
  - vizard.bin    Raw XIP application binary (0x02000120)
  - ota.bin       RAM M-UPGRADE update loader binary
"""
import argparse
import os
import re
import shutil
import struct
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "build" / "fm1"

APP_XIP = 0x02000120
LOADER_LOAD = 0x01C0A800
LOADER_NAME = b"usb_hid_ota.bin"
PRODUCT_ID = "FM-1_5891"
CHIP_KEY = "0x980F"

VIZARD_C_SRCS = [
    "src/platform/fm1/vizard_libc.c",
    "src/core/protocol.c",
    "src/viz/palettes.c",
    "src/viz/gfx.c",
    "src/viz/scenes/scene_logo.c",
    "src/viz/scenes/scene_eyesy.c",
    "src/viz/scenes/scene_scope.c",
    "src/viz/scenes/scene_atari.c",
    "src/viz/scenes/scene_lzx.c",
    "src/viz/scenes/scene_dx7.c",
    "src/viz/scenes/scene_horizon.c",
    "src/viz/scenes/scene_zenith.c",
    "src/viz/scenes/scene_talking_head.c",
    "src/viz/scenes/scene_preview.c",
    "src/viz/scenes.c",
    "src/viz/renderer.c",
    "src/viz/splash.c",
    "src/viz/qr_code.c",
    "src/ui/hw_ui.c",
    "src/storage/flash_store.c",
    "src/dsp/audio_fft.c",
    "src/usb/midi_uart_parser.c",
    "src/usb/usb_device_viz.c",
    "src/usb/usb_host_fm1.c",
    "src/net/wifi_manager.c",
    "src/net/http_ws_server.c",
    "src/net/mini_tcp.c",
    "src/net/usb_ncm_net.c",
    "src/app/fm1_viz_app.c",
    "src/platform/fm1/vizard_fm1.c",
]


def find_compiler_rt(tc: Path):
    """Locate pi32v2 libcompiler-rt archives shipped with the JieLi toolchain."""
    found = []
    for pat in ("*compiler-rt*.a", "*compiler_rt*.a"):
        for p in tc.rglob(pat):
            rel = str(p.relative_to(tc)).replace("\\", "/")
            if "pi32v2" in rel:
                found.append(p)

    def rank(p: Path):
        rel = str(p.relative_to(tc)).replace("\\", "/").lower()
        is_lto = 1 if ("lto" in rel or "bc" in rel) else 0
        is_hard = 1 if ("hard" in rel or "fpu" in rel) else 0
        if "/r1/" in rel:
            cpu = 0
        elif "/r3/" in rel:
            cpu = 2
        elif re.search(r"/r\d+/", rel):
            cpu = 3
        else:
            cpu = 1
        return (is_lto, is_hard, cpu, len(rel), rel)

    return sorted(set(found), key=rank)


def link_vizard_elf(ld: Path, clang_flags, app_dir: Path, asm_objs, c_objs, tc: Path, app_elf: Path):
    ld_script = str(ROOT / "src" / "platform" / "fm1" / "vizard_fm1.ld")
    base_cmd = [str(ld), "--gc-sections", "-T", ld_script, *asm_objs, *c_objs]

    # Tier 1: link against JieLi's own pi32v2 libcompiler-rt.a if an ELF archive matches
    last_err = ""
    for rt_lib in find_compiler_rt(tc):
        cmd = [*base_cmd, "--start-group", str(rt_lib), "--end-group", "-o", str(app_elf)]
        r = subprocess.run(cmd, cwd=ROOT, capture_output=True, text=True)
        if r.returncode == 0:
            print(f"      linked compiler-rt: {rt_lib.relative_to(tc)}")
            return
        last_err = r.stdout + r.stderr

    # Tier 2: compile & link freestanding pure-integer IEEE-754 soft-float fallback
    softfp_src = ROOT / "src" / "platform" / "fm1" / "vizard_softfp.c"
    softfp_obj = app_dir / "src_platform_fm1_vizard_softfp.c.o"
    run([*clang_flags, "-c", str(softfp_src), "-o", str(softfp_obj)])
    cmd = [*base_cmd, str(softfp_obj), "-o", str(app_elf)]
    r = subprocess.run(cmd, cwd=ROOT, capture_output=True, text=True)
    if r.returncode == 0:
        print("      linked freestanding IEEE-754 soft-float runtime (vizard_softfp.c)")
        return

    sys.stderr.write(f"CMD FAILED: {' '.join(cmd)}\n")
    if last_err:
        sys.stderr.write(f"(Previous compiler-rt attempt error:\n{last_err})\n")
    sys.stderr.write(r.stdout + r.stderr)
    sys.exit(r.returncode)


def run(cmd, cwd=ROOT):
    r = subprocess.run(cmd, cwd=cwd, capture_output=True, text=True)
    if r.returncode != 0:
        sys.stderr.write(f"CMD FAILED: {' '.join(map(str, cmd))}\n")
        sys.stderr.write(r.stdout + r.stderr)
        sys.exit(r.returncode)
    if r.stderr.strip():
        sys.stderr.write(r.stderr)
    return r.stdout


def crc16_ccitt_zero(data: bytes) -> int:
    c = 0
    for b in data:
        c ^= b << 8
        for _ in range(8):
            c = ((c << 1) ^ 0x1021) if (c & 0x8000) else (c << 1)
        c &= 0xFFFF
    return c


def lz4_block_compress(src: bytes) -> bytes:
    """Self-contained LZ4 raw block encoder (per LZ4 block specification)."""
    n = len(src)
    out = bytearray()
    ht = {}
    anchor = 0
    i = 0
    limit = n - 12

    def emit_ext(val: int):
        while val >= 255:
            out.append(255)
            val -= 255
        out.append(val)

    while i < limit:
        k = src[i:i + 4]
        prev = ht.get(k)
        ht[k] = i
        if prev is None or (i - prev) > 65535 or src[prev:prev + 4] != k:
            i += 1
            continue
        mlen = 4
        while (i + mlen) < (n - 5) and src[prev + mlen] == src[i + mlen]:
            mlen += 1
        lit_len = i - anchor
        token = (min(lit_len, 15) << 4) | min(mlen - 4, 15)
        out.append(token)
        if lit_len >= 15:
            emit_ext(lit_len - 15)
        out.extend(src[anchor:i])
        offset = i - prev
        out.append(offset & 0xFF)
        out.append((offset >> 8) & 0xFF)
        if (mlen - 4) >= 15:
            emit_ext((mlen - 4) - 15)
        i += mlen
        anchor = i

    lit_len = n - anchor
    out.append(min(lit_len, 15) << 4)
    if lit_len >= 15:
        emit_ext(lit_len - 15)
    out.extend(src[anchor:])
    return bytes(out)


def wrap_ota_loader(image: bytes) -> bytes:
    """Wrap raw RAM loader.bin into JLFS LZ4-block ota.bin expected by AC79 SPL."""
    def jlfs_hdr(dcrc, a, b, attr, name):
        body = struct.pack("<HIIBBH16s", dcrc, a, b, attr, 0, 0, name)
        return struct.pack("<H", crc16_ccitt_zero(body)) + body

    blocks = bytearray()
    for off in range(0, len(image), 4096):
        chunk = image[off:off + 4096]
        comp = lz4_block_compress(chunk)
        if len(comp) > 4096:
            raise SystemExit(f"ota loader block {off // 4096} exceeded 4096 B after LZ4")
        blocks += struct.pack("<II", len(comp), len(chunk)) + comp
    inner = jlfs_hdr(crc16_ccitt_zero(image), len(image), LOADER_LOAD, 0, LOADER_NAME)
    body = inner + bytes(blocks)
    return jlfs_hdr(crc16_ccitt_zero(body), 0x20, len(body), 0x41, LOADER_NAME) + body


def detect_version() -> str:
    """Resolve release version (without leading 'v') from env or latest git tag."""
    for env_key in ("VIZARD_VERSION", "GITHUB_REF_NAME", "GITEA_REF_NAME"):
        val = os.environ.get(env_key, "").strip()
        if env_key == "VIZARD_VERSION" and val:
            val = val[1:] if val.startswith("v") else val
            if re.match(r"^[0-9A-Za-z._-]{1,12}$", val):
                return val
        elif re.match(r"^v[0-9][0-9A-Za-z._-]{0,11}$", val):
            return val[1:]
    try:
        out = subprocess.check_output(
            ["git", "-c", "safe.directory=*", "describe", "--tags", "--abbrev=0"],
            cwd=str(ROOT), stderr=subprocess.DEVNULL, text=True,
        ).strip()
        if out.startswith("v"):
            out = out[1:]
        if re.match(r"^[0-9A-Za-z._-]{1,12}$", out):
            return out
    except Exception:
        pass
    return "1.0.0"


def main() -> int:
    ap = argparse.ArgumentParser(description="Build flashable Vizard .fwsc for M-VAVE FM-1")
    ap.add_argument("--toolchain", default=os.environ.get("JIELI_TOOLCHAIN", "/opt/jieli/toolchain"))
    ap.add_argument("--bsp", default=os.environ.get("FELUCCA_BSP", "/opt/felucca-bsp"))
    ap.add_argument("--sdk", default=os.environ.get("WL82_SDK_DIR", os.environ.get("AC79_SDK", "/opt/wl82_sdk")))
    ap.add_argument("--product", default=PRODUCT_ID)
    args = ap.parse_args()

    tc = Path(args.toolchain).resolve()
    bsp = Path(args.bsp).resolve()
    sdk = Path(args.sdk).resolve()

    clang = tc / "pi32v2" / "bin" / "clang"
    ld = tc / "pi32v2" / "bin" / "ld"
    objcopy = tc / "common" / "bin" / "objcopy"
    objdump = tc / "common" / "bin" / "objdump"

    for p in (clang, ld, objcopy, objdump):
        if not p.exists():
            raise SystemExit(f"ERROR: Missing JieLi toolchain tool: {p}")
    for rel in ("cpu/wl82/tools/uboot.boot", "cpu/wl82/tools/cfg_tool.bin", "cpu/wl82/tools/cfg/eq_cfg_hw.bin"):
        if not (sdk / rel).exists():
            raise SystemExit(f"ERROR: Missing JieLi AC79 SDK file: {sdk / rel}")
    if not (bsp / "tools" / "fm1pkg.py").exists():
        raise SystemExit(f"ERROR: Missing felucca-bsp at {bsp}")
    if "usb_ncm_ready" not in (bsp / "chip" / "usb.c").read_text(errors="ignore"):
        raise SystemExit(
            f"ERROR: felucca-bsp at {bsp} is too old (missing FELUCCA_NCM / usb_ncm_ready). "
            "Update felucca-bsp to commit fdd709f or newer (e.g. rebuild docker/Dockerfile.wl82)."
        )

    OUT.mkdir(parents=True, exist_ok=True)
    ldr_dir = OUT / "loader"
    app_dir = OUT / "app"
    ldr_dir.mkdir(parents=True, exist_ok=True)
    app_dir.mkdir(parents=True, exist_ok=True)

    cc_base = [str(clang), "-target", "pi32v2", "-Os", "-ffunction-sections", "-fno-builtin"]
    bsp_inc = [f"-I{bsp / 'chip'}", f"-I{bsp / 'boards' / 'fm1'}"]

    # 1. Build RAM M-UPGRADE update loader -> build/fm1/ota.bin
    print("[1/3] Building M-UPGRADE OTA loader (ota.bin)...")
    run([str(clang), "-target", "pi32v2", "-c", str(bsp / "loader" / "crt0_ldr.S"), "-o", str(ldr_dir / "crt0_ldr.o")])
    run([*cc_base, "-Wall", "-Wno-unused-function", *bsp_inc,
         "-c", str(bsp / "loader" / "loader.c"), "-o", str(ldr_dir / "loader.o")])
    ldr_elf = ldr_dir / "loader.elf"
    run([str(ld), "--gc-sections", "-e", "_start", "-T", str(bsp / "loader" / "loader.ld"),
         str(ldr_dir / "crt0_ldr.o"), str(ldr_dir / "loader.o"), "-o", str(ldr_elf)])
    ldr_bin = ldr_dir / "loader.bin"
    run([str(objcopy), "-O", "binary", "-j", ".text", str(ldr_elf), str(ldr_bin)])
    ota_bytes = wrap_ota_loader(ldr_bin.read_bytes())
    ota_path = OUT / "ota.bin"
    ota_path.write_bytes(ota_bytes)
    print(f"      ota.bin: {len(ota_bytes)} bytes")

    # 2. Build Vizard bare-metal FM-1 app -> build/fm1/vizard.bin
    version = detect_version()
    print(f"[2/3] Compiling Vizard FM-1 firmware v{version} (vizard.bin)...")
    asm_objs = []
    for name in ("crt0.S", "fm1_vec.S", "fm1_isr.S", "fm1_cpu1.S"):
        obj = app_dir / f"{Path(name).stem}.o"
        asm_cmd = [str(clang), "-target", "pi32v2", "-DFM1_CPU1_USTACK_BYTES=4096", "-c", str(bsp / "chip" / name), "-o", str(obj)]
        run(asm_cmd)
        asm_objs.append(str(obj))

    # Provide ble_rf_tables.h expected by felucca-bsp's fm1_ble_rf.h
    rf_tbl_src = bsp / "chip" / "ble_rf_tables_v15.h"
    if rf_tbl_src.exists():
        shutil.copy2(rf_tbl_src, app_dir / "ble_rf_tables.h")

    c_flags = [
        *cc_base, "-std=c11", "-Wall", "-Wno-unused-function",
        "-DFM1_TARGET_FM1_BAREMETAL=1",
        f'-DFM1_VIZ_VERSION_STR="{version}"',
        f'-DFELUCCA_ID="{args.product}"',
        f"-I{app_dir}",
        "-Isrc/platform/fm1/freestanding",
        "-Isrc/platform/fm1/wifi",
        "-Isrc/platform/fm1/ble",
        "-Isrc",
        *bsp_inc,
    ]
    c_objs = []
    for rel in VIZARD_C_SRCS:
        src_p = ROOT / rel
        obj = app_dir / (rel.replace("/", "_") + ".o")
        run([*c_flags, "-c", str(src_p), "-o", str(obj)])
        c_objs.append(str(obj))

    app_elf = app_dir / "vizard.elf"
    link_vizard_elf(ld, c_flags, app_dir, asm_objs, c_objs, tc, app_elf)

    text_bin = app_dir / "text.bin"
    data_bin = app_dir / "data.bin"
    rt_bin = app_dir / "rt.bin"
    run([str(objcopy), "-O", "binary", "-j", ".text", str(app_elf), str(text_bin)])
    run([str(objcopy), "-O", "binary", "-j", ".data", str(app_elf), str(data_bin)])
    run([str(objcopy), "-O", "binary", "-j", ".ram_text", str(app_elf), str(rt_bin)])

    syms = run([str(objdump), "-t", str(app_elf)])
    def sym_addr(name: str) -> int:
        m = re.search(rf"^([0-9a-f]+)\s+.*\s{name}$", syms, re.M)
        if not m:
            raise SystemExit(f"ERROR: Symbol {name} missing in vizard.elf")
        return int(m.group(1), 16)

    start = sym_addr("_start")
    if start != APP_XIP:
        raise SystemExit(f"ERROR: _start={start:#x}, expected {APP_XIP:#x}")
    rt_load = sym_addr("_rt_load")
    data_load = sym_addr("_data_load")
    wifi_dma_end = sym_addr("_wifi_dma_end")
    if wifi_dma_end > 0x01C20000:
        raise SystemExit(f"ERROR: .wifi_dma ends at {wifi_dma_end:#x}, must be <= 0x01C20000 (FM1_WIFI_DMA_TOP)")
    print(f"      .wifi_dma end: {wifi_dma_end:#x} (OK < 0x01c20000)")

    img = bytearray(text_bin.read_bytes())
    for at, part in sorted([(rt_load, rt_bin.read_bytes()), (data_load, data_bin.read_bytes())]):
        if part:
            off = at - APP_XIP
            if off < len(img):
                raise SystemExit(f"ERROR: Section overlap at {at:#x} (len={len(img):#x})")
            img += b"\xff" * (off - len(img)) + part
    img += b"\xff" * (-len(img) % 4)

    app_bin_path = OUT / "vizard.bin"
    app_bin_path.write_bytes(img)
    print(f"      vizard.bin: {len(img)} bytes (slot max 581,564 B)")

    # 3. Package flashable .fwsc using felucca-bsp/tools/fm1pkg.py
    print("[3/3] Packaging flashable vizard.fwsc...")
    fwsc_path = OUT / "vizard.fwsc"
    out_log = run([
        sys.executable, str(bsp / "tools" / "fm1pkg.py"),
        str(app_bin_path), str(ota_path), str(fwsc_path),
        "--product", args.product, "--key", CHIP_KEY, "--sdk", str(sdk),
    ])
    print(out_log.strip())

    # Copy USB-MIDI flasher & required Apache-2.0 / MPL-2.0 notices alongside package
    for src_f, dst_name in [
        (bsp / "tools" / "fm1_install.py", "fm1_install.py"),
        (bsp / "LICENSES" / "Apache-2.0.txt", "LICENSE-AC79-SDK-Apache-2.0.txt"),
        (bsp / "LICENSE", "LICENSE-felucca-bsp-MPL-2.0.txt"),
        (bsp / "NOTICE", "NOTICE-felucca-bsp.txt"),
    ]:
        if src_f.exists():
            shutil.copy2(src_f, OUT / dst_name)

    return 0


if __name__ == "__main__":
    sys.exit(main())
