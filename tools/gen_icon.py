"""Generate unique STORM PS4 PKG INSTALLER neon line-art icon, ICO, logo, PS4 sce_sys assets, and bg.png."""

from __future__ import annotations

import math
import struct
from io import BytesIO
from pathlib import Path

from PIL import Image
from playwright.sync_api import sync_playwright

ROOT = Path(__file__).resolve().parent.parent
PS4_DIR = ROOT / "STORM PS4 PKG INSTALLER"
SCE_SYS = PS4_DIR / "sce_sys"
PS4_ASSETS = PS4_DIR / "assets"
ROOT_ASSETS = ROOT / "assets"


def build_svg(*, rounded: bool = True, tray: bool = False) -> str:
    """Geometric PS4 console / install tray with subtle neon PS accents + central Electric Cyan STORM bolt."""
    if tray:
        rx_box, ry_box, sz_box, corner = 20, 20, 984, 196
        rim_w = 12.0
        scale = 1.12
        stroke_w = 18.0
        bolt_scale = 1.25
    else:
        rx_box, ry_box, sz_box, corner = 36, 36, 952, 190
        rim_w = 4.5
        scale = 1.0 if rounded else 1.04
        stroke_w = 12.0
        bolt_scale = 1.0

    # Angled PS4-style stacked slab + install slot + downward arrow tray
    ring_r = 376.0
    bolt_pts = "544,274 446,448 510,448 482,616 588,430 524,430"

    # PlayStation-inspired geometric glyph accents around ring (top-left triangle, top-right circle, bottom-left square, bottom-right cross)
    sym_svg = ""
    if not tray:
        sym_svg = '''
        <!-- Top-left Triangle -->
        <polygon points="222,226 248,270 196,270" fill="none" stroke="#34D399" stroke-width="8" stroke-linejoin="round" opacity="0.92"/>
        <!-- Top-right Circle -->
        <circle cx="802" cy="248" r="23" fill="none" stroke="#FB7185" stroke-width="8" opacity="0.92"/>
        <!-- Bottom-left Square -->
        <rect x="200" y="756" width="44" height="44" rx="4" fill="none" stroke="#C084FC" stroke-width="8" opacity="0.92"/>
        <!-- Bottom-right Cross -->
        <path d="M 782 758 L 822 798 M 822 758 L 782 798" fill="none" stroke="#38BDF8" stroke-width="8" stroke-linecap="round" opacity="0.92"/>'''

    # Octagonal armor frame inspired by PS4 Pro chassis
    oct_pts = []
    for deg in (-67.5, -22.5, 22.5, 67.5, 112.5, 157.5, 202.5, 247.5):
        rad = math.radians(deg)
        oct_pts.append((512 + ring_r * math.cos(rad), 512 + ring_r * math.sin(rad)))
    oct_d = "M " + " L ".join(f"{x:.1f} {y:.1f}" for x, y in oct_pts) + " Z"

    # Lower console bay + install tray
    tray_d = "M 284 612 L 284 696 Q 284 734 322 734 L 702 734 Q 740 734 740 696 L 740 612"
    base_line = "M 326 672 L 698 672"
    # Slanted PS4 slab flanks
    flank_l = "M 262 362 L 320 556 L 386 556"
    flank_r = "M 762 362 L 704 556 L 638 556"
    # Small downward install chevron into tray
    dl_chev = "M 456 610 L 512 658 L 568 610"

    if rounded:
        bg_block = f'''
  <g filter="url(#squircleShadow)">
    <rect x="{rx_box}" y="{ry_box}" width="{sz_box}" height="{sz_box}" rx="{corner}" ry="{corner}" fill="#060918"/>
  </g>'''
        clip_def = f'''
    <clipPath id="squircleClip">
      <rect x="{rx_box}" y="{ry_box}" width="{sz_box}" height="{sz_box}" rx="{corner}" ry="{corner}"/>
    </clipPath>'''
        clip_open = '<g clip-path="url(#squircleClip)">'
        clip_close = "</g>"
        rim_block = f'''
    <rect x="{rx_box + rim_w / 2:.2f}" y="{ry_box + rim_w / 2:.2f}"
          width="{sz_box - rim_w:.2f}" height="{sz_box - rim_w:.2f}"
          rx="{corner - rim_w / 2:.2f}" ry="{corner - rim_w / 2:.2f}"
          fill="none" stroke="url(#rimGrad)" stroke-width="{rim_w}" filter="url(#rimGlow)"/>'''
    else:
        bg_block = '<rect x="0" y="0" width="1024" height="1024" fill="#060918"/>'
        clip_def = ""
        clip_open = "<g>"
        clip_close = "</g>"
        rim_block = ""

    return f'''<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 1024 1024" width="1024" height="1024">
  <defs>
    <radialGradient id="topCyanGlow" cx="50%" cy="24%" r="50%">
      <stop offset="0%" stop-color="#00F0FF" stop-opacity="0.28"/>
      <stop offset="48%" stop-color="#0284C7" stop-opacity="0.12"/>
      <stop offset="100%" stop-color="#060918" stop-opacity="0"/>
    </radialGradient>
    <radialGradient id="midBlueGlow" cx="50%" cy="52%" r="45%">
      <stop offset="0%" stop-color="#2563EB" stop-opacity="0.26"/>
      <stop offset="55%" stop-color="#1E3A8A" stop-opacity="0.10"/>
      <stop offset="100%" stop-color="#060918" stop-opacity="0"/>
    </radialGradient>
    <radialGradient id="bottomPurpleGlow" cx="50%" cy="78%" r="48%">
      <stop offset="0%" stop-color="#D946EF" stop-opacity="0.26"/>
      <stop offset="48%" stop-color="#6D28D9" stop-opacity="0.12"/>
      <stop offset="100%" stop-color="#060918" stop-opacity="0"/>
    </radialGradient>
    <linearGradient id="neonVert" gradientUnits="userSpaceOnUse" x1="512" y1="136" x2="512" y2="888">
      <stop offset="0%" stop-color="#00F0FF"/>
      <stop offset="30%" stop-color="#0EA5E9"/>
      <stop offset="54%" stop-color="#3B82F6"/>
      <stop offset="76%" stop-color="#8B5CF6"/>
      <stop offset="100%" stop-color="#DF3BFF"/>
    </linearGradient>
    <linearGradient id="neonCore" gradientUnits="userSpaceOnUse" x1="512" y1="136" x2="512" y2="888">
      <stop offset="0%" stop-color="#C8FFFF"/>
      <stop offset="50%" stop-color="#93C5FD"/>
      <stop offset="100%" stop-color="#F5B8FF"/>
    </linearGradient>
    <linearGradient id="rimGrad" x1="0%" y1="0%" x2="0%" y2="100%">
      <stop offset="0%" stop-color="#00F0FF" stop-opacity="0.62"/>
      <stop offset="50%" stop-color="#3B82F6" stop-opacity="0.45"/>
      <stop offset="100%" stop-color="#DF3BFF" stop-opacity="0.62"/>
    </linearGradient>
    <linearGradient id="boltCyan" x1="20%" y1="0%" x2="80%" y2="100%">
      <stop offset="0%" stop-color="#AEFFFF"/>
      <stop offset="45%" stop-color="#22F8FF"/>
      <stop offset="100%" stop-color="#00D4FF"/>
    </linearGradient>
    <filter id="squircleShadow" x="-10%" y="-10%" width="120%" height="120%">
      <feDropShadow dx="0" dy="3" stdDeviation="6" flood-color="#000000" flood-opacity="0.60"/>
    </filter>
    <filter id="rimGlow" x="-8%" y="-8%" width="116%" height="116%">
      <feGaussianBlur in="SourceGraphic" stdDeviation="4" result="b"/>
      <feMerge><feMergeNode in="b"/><feMergeNode in="SourceGraphic"/></feMerge>
    </filter>
    <filter id="neonGlow" x="-35%" y="-35%" width="170%" height="170%">
      <feGaussianBlur in="SourceGraphic" stdDeviation="20" result="g1"/>
      <feGaussianBlur in="SourceGraphic" stdDeviation="7.5" result="g2"/>
      <feGaussianBlur in="SourceGraphic" stdDeviation="2.5" result="g3"/>
      <feMerge><feMergeNode in="g1"/><feMergeNode in="g2"/><feMergeNode in="g3"/><feMergeNode in="SourceGraphic"/></feMerge>
    </filter>
    <filter id="boltGlow" x="-60%" y="-60%" width="220%" height="220%">
      <feGaussianBlur in="SourceGraphic" stdDeviation="22" result="b1"/>
      <feGaussianBlur in="SourceGraphic" stdDeviation="8" result="b2"/>
      <feGaussianBlur in="SourceGraphic" stdDeviation="2.5" result="b3"/>
      <feMerge><feMergeNode in="b1"/><feMergeNode in="b2"/><feMergeNode in="b3"/><feMergeNode in="SourceGraphic"/></feMerge>
    </filter>
    {clip_def}
  </defs>
  {bg_block}
  {clip_open}
    <rect x="0" y="0" width="1024" height="1024" fill="url(#midBlueGlow)"/>
    <rect x="0" y="0" width="1024" height="1024" fill="url(#topCyanGlow)"/>
    <rect x="0" y="0" width="1024" height="1024" fill="url(#bottomPurpleGlow)"/>
    <g transform="translate(512,512) scale({scale:.3f}) translate(-512,-512)">
      <path d="{oct_d}" fill="#0A1332" fill-opacity="0.38"/>
      <g filter="url(#neonGlow)">
        <!-- Outer Octagonal Chassis Ring -->
        <path d="{oct_d}" fill="none" stroke="url(#neonVert)" stroke-width="{stroke_w:.1f}" stroke-linejoin="round"/>
        <path d="{oct_d}" fill="none" stroke="url(#neonCore)" stroke-width="{max(2.0, stroke_w * 0.25):.1f}" stroke-linejoin="round" opacity="0.48"/>

        <!-- PS4 Slanted Chassis Flanks + Install Tray -->
        <path d="{flank_l}" fill="none" stroke="url(#neonVert)" stroke-width="{stroke_w * 0.95:.1f}" stroke-linecap="round" stroke-linejoin="round"/>
        <path d="{flank_r}" fill="none" stroke="url(#neonVert)" stroke-width="{stroke_w * 0.95:.1f}" stroke-linecap="round" stroke-linejoin="round"/>
        <path d="{tray_d}" fill="none" stroke="url(#neonVert)" stroke-width="{stroke_w:.1f}" stroke-linecap="round" stroke-linejoin="round"/>
        <path d="{tray_d}" fill="none" stroke="url(#neonCore)" stroke-width="{max(2.0, stroke_w * 0.25):.1f}" stroke-linecap="round" stroke-linejoin="round" opacity="0.50"/>
        <path d="{base_line}" fill="none" stroke="url(#neonCore)" stroke-width="5.5" stroke-linecap="round" opacity="0.45"/>
        <path d="{dl_chev}" fill="none" stroke="#00F0FF" stroke-width="{stroke_w:.1f}" stroke-linecap="round" stroke-linejoin="round"/>

        <!-- Subtle PS Geometric Accents -->
        {sym_svg}
      </g>

      <!-- Central Electric Cyan STORM lightning bolt -->
      <g transform="translate(512,445) scale({bolt_scale:.3f}) translate(-512,-445)">
        <g filter="url(#boltGlow)">
          <polygon points="{bolt_pts}" fill="#00E5FF"/>
          <polygon points="{bolt_pts}" fill="url(#boltCyan)"/>
        </g>
        <polygon points="{bolt_pts}" fill="none" stroke="#C8FFFF" stroke-width="2.5" stroke-linejoin="round" opacity="0.85"/>
      </g>
    </g>
    {rim_block}
  {clip_close}
</svg>'''


def build_bg_svg(logo_data_uri: str | None = None) -> str:
    """1920x1080 STORM AURORA FLUID Midnight wallpaper for PS4 background/pic1/pic0."""
    logo_block = ""
    if logo_data_uri:
        logo_block = f'''
  <g opacity="0.24">
    <image href="{logo_data_uri}" x="1310" y="250" width="540" height="540"/>
  </g>'''
    return f'''<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 1920 1080" width="1920" height="1080">
  <defs>
    <linearGradient id="baseBg" x1="0%" y1="0%" x2="100%" y2="100%">
      <stop offset="0%" stop-color="#070511"/>
      <stop offset="48%" stop-color="#0D0B18"/>
      <stop offset="100%" stop-color="#11102A"/>
    </linearGradient>
    <radialGradient id="aurora1" cx="18%" cy="22%" r="48%">
      <stop offset="0%" stop-color="#8B5CF6" stop-opacity="0.34"/>
      <stop offset="60%" stop-color="#4C1D95" stop-opacity="0.10"/>
      <stop offset="100%" stop-color="#0D0B18" stop-opacity="0"/>
    </radialGradient>
    <radialGradient id="aurora2" cx="84%" cy="32%" r="45%">
      <stop offset="0%" stop-color="#06B6D4" stop-opacity="0.28"/>
      <stop offset="58%" stop-color="#0E7490" stop-opacity="0.08"/>
      <stop offset="100%" stop-color="#0D0B18" stop-opacity="0"/>
    </radialGradient>
    <radialGradient id="aurora3" cx="55%" cy="92%" r="52%">
      <stop offset="0%" stop-color="#D946EF" stop-opacity="0.18"/>
      <stop offset="65%" stop-color="#3B0764" stop-opacity="0.05"/>
      <stop offset="100%" stop-color="#0D0B18" stop-opacity="0"/>
    </radialGradient>
    <pattern id="grid" width="64" height="64" patternUnits="userSpaceOnUse">
      <path d="M 64 0 L 0 0 0 64" fill="none" stroke="#8B5CF6" stroke-width="0.6" opacity="0.08"/>
    </pattern>
  </defs>
  <rect width="1920" height="1080" fill="url(#baseBg)"/>
  <rect width="1920" height="1080" fill="url(#aurora1)"/>
  <rect width="1920" height="1080" fill="url(#aurora2)"/>
  <rect width="1920" height="1080" fill="url(#aurora3)"/>
  <rect width="1920" height="1080" fill="url(#grid)"/>
  <line x1="0" y1="115" x2="1920" y2="115" stroke="#06B6D4" stroke-width="1.5" opacity="0.35"/>
  {logo_block}
</svg>'''


def render_svg(page, svg: str, w: int = 2048, h: int = 2048) -> Image.Image:
    page.set_viewport_size({"width": w, "height": h})
    html = (
        "<!DOCTYPE html><html><head><meta charset='utf-8'>"
        f"<style>html,body{{margin:0;padding:0;background:transparent;overflow:hidden;}}"
        f"svg{{display:block;width:{w}px;height:{h}px;}}</style></head>"
        f"<body>{svg}</body></html>"
    )
    page.set_content(html)
    png_bytes = page.screenshot(type="png", omit_background=True)
    return Image.open(BytesIO(png_bytes)).convert("RGBA")


def build_ico(hi_res: Image.Image, tray_hi_res: Image.Image, out_ico: Path) -> None:
    sizes = [16, 20, 24, 32, 40, 48, 64, 128, 256]
    entries = []
    payloads = []
    offset = 6 + 16 * len(sizes)
    for s in sizes:
        src = tray_hi_res if s <= 24 else hi_res
        layer = src.resize((s, s), Image.Resampling.LANCZOS)
        buf = BytesIO()
        layer.save(buf, format="PNG", optimize=True)
        data = buf.getvalue()
        w_byte = 0 if s >= 256 else s
        h_byte = 0 if s >= 256 else s
        entries.append(struct.pack("<BBBBHHII", w_byte, h_byte, 0, 0, 1, 32, len(data), offset))
        payloads.append(data)
        offset += len(data)
    out_ico.write_bytes(struct.pack("<HHH", 0, 1, len(sizes)) + b"".join(entries) + b"".join(payloads))


def main() -> None:
    import base64

    ROOT_ASSETS.mkdir(parents=True, exist_ok=True)
    SCE_SYS.mkdir(parents=True, exist_ok=True)
    PS4_ASSETS.mkdir(parents=True, exist_ok=True)

    icon_svg = build_svg(rounded=True, tray=False)
    tray_svg = build_svg(rounded=True, tray=True)
    logo_svg = build_svg(rounded=False, tray=False)

    with sync_playwright() as p:
        try:
            browser = p.chromium.launch(channel="msedge")
        except Exception:
            browser = p.chromium.launch()
        page = browser.new_page(viewport={"width": 2048, "height": 2048}, device_scale_factor=1)
        hi_res = render_svg(page, icon_svg, 2048, 2048)
        tray_hi_res = render_svg(page, tray_svg, 2048, 2048)
        logo_hi_res = render_svg(page, logo_svg, 2048, 2048)

        logo_512 = logo_hi_res.resize((512, 512), Image.Resampling.LANCZOS)
        buf_logo = BytesIO()
        logo_512.save(buf_logo, format="PNG", optimize=True)
        logo_b64 = "data:image/png;base64," + base64.b64encode(buf_logo.getvalue()).decode("ascii")

        bg_img = render_svg(page, build_bg_svg(None), 1920, 1080)
        pic1_img = render_svg(page, build_bg_svg(logo_b64), 1920, 1080)
        browser.close()

    hi_res.resize((1024, 1024), Image.Resampling.LANCZOS).save(ROOT_ASSETS / "icon.png", format="PNG", optimize=True)
    logo_512.save(ROOT / "logo.png", format="PNG", optimize=True)
    build_ico(hi_res, tray_hi_res, ROOT_ASSETS / "AppIcon.ico")

    # PS4 requires RGB 24-bit PNG (no alpha channel) for sce_sys/icon0.png (512x512) and pic0/pic1 (1920x1080)
    logo_512.convert("RGB").save(SCE_SYS / "icon0.png", format="PNG", optimize=True)
    pic1_img.convert("RGB").save(SCE_SYS / "pic1.png", format="PNG", optimize=True)
    pic1_img.convert("RGB").resize((1000, 560), Image.Resampling.LANCZOS).save(SCE_SYS / "pic0.png", format="PNG", optimize=True)
    bg_img.convert("RGB").save(PS4_ASSETS / "bg.png", format="PNG", optimize=True)

    print("STORM PS4 PKG INSTALLER icons & PS4 sce_sys assets generated successfully.")


if __name__ == "__main__":
    main()
