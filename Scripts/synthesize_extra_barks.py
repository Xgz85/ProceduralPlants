#!/usr/bin/env python3
"""
Derive 6 strictly seamless 1024x1024 photographic-grain bark source images from existing
real photographic bark images (for Ginkgo, Cypress, Acacia, Coconut Palm, Baobab, Coast Redwood).
Output images feed directly into process_botanical_textures.py to emit PBR Albedo/Normal/ORM maps.
"""

from __future__ import annotations

import argparse
from pathlib import Path

import numpy as np
from PIL import Image, ImageFilter


def load_rgb(path: Path, size: int = 1024) -> np.ndarray:
    im = Image.open(path).convert("RGB")
    w, h = im.size
    side = min(w, h)
    im = im.crop(((w - side) // 2, (h - side) // 2, (w + side) // 2, (h + side) // 2))
    im = im.resize((size, size), Image.Resampling.LANCZOS)
    return np.asarray(im, dtype=np.float32) / 255.0


def highpass_gray(rgb: np.ndarray, radius: int = 18) -> np.ndarray:
    lum = 0.2126 * rgb[:, :, 0] + 0.7152 * rgb[:, :, 1] + 0.0722 * rgb[:, :, 2]
    blur = np.asarray(
        Image.fromarray(np.round(np.clip(lum, 0, 1) * 255).astype(np.uint8), "L").filter(
            ImageFilter.GaussianBlur(radius=radius)
        ),
        dtype=np.float32,
    ) / 255.0
    return lum - blur


def periodic_noise(size: int, freq_x: int, freq_y: int, seed: int) -> np.ndarray:
    rng = np.random.default_rng(seed)
    grid = rng.random((freq_y, freq_x), dtype=np.float32)
    # Tile 3x3 before bicubic resize so wrap edges are exact & smooth!
    tiled = np.tile(grid, (3, 3))
    im = Image.fromarray(np.round(tiled * 255).astype(np.uint8), "L").resize((size * 3, size * 3), Image.Resampling.BICUBIC)
    arr = np.asarray(im, dtype=np.float32)[size:size * 2, size:size * 2] / 255.0
    return arr


def periodic_fbm(size: int, bx: int, by: int, octaves: int, seed: int) -> np.ndarray:
    out = np.zeros((size, size), dtype=np.float32)
    amp = 0.5
    norm = 0.0
    for o in range(octaves):
        out += amp * periodic_noise(size, bx * (2 ** o), by * (2 ** o), seed + o * 37)
        norm += amp
        amp *= 0.5
    return out / max(1e-5, norm)


def save_rgb(arr: np.ndarray, path: Path):
    path.parent.mkdir(parents=True, exist_ok=True)
    im = Image.fromarray(np.round(np.clip(arr, 0.0, 1.0) * 255.0).astype(np.uint8), "RGB")
    im.save(path, quality=96)
    print(f"[EXTRA_BARK] Wrote {path}")


def find_file(src_dir: Path, prefix: str) -> Path:
    matches = sorted(src_dir.glob(f"{prefix}*.jpg"))
    if not matches:
        raise FileNotFoundError(f"Could not find {prefix}*.jpg in {src_dir}")
    # Prefer v2 if present
    return matches[-1]


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--src-dir", required=True, help="Directory containing existing real bark JPGs")
    parser.add_argument("--out-dir", required=True, help="Output directory for derived bark JPGs")
    args = parser.parse_args()

    src_dir = Path(args.src_dir)
    out_dir = Path(args.out_dir)
    S = 1024

    oak = load_rgb(find_file(src_dir, "english_oak_bark_albedo_"), S)
    pine = load_rgb(find_file(src_dir, "pine_bark_albedo_"), S)
    banyan = load_rgb(find_file(src_dir, "banyan_bark_albedo_"), S)
    maple = load_rgb(find_file(src_dir, "acer_palmatum_bark_albedo_"), S)
    birch = load_rgb(find_file(src_dir, "silver_birch_bark_albedo_v2_"), S)
    dead = load_rgb(find_file(src_dir, "deadwood_snag_heartwood_albedo_"), S)

    yy, xx = np.mgrid[0:S, 0:S].astype(np.float32)
    u = xx / S
    v = yy / S

    # 1. GinkgoRidged: corky gray-brown deeply ridged interwoven vertical bark
    g_hp = highpass_gray(oak, 14)
    g_macro = periodic_fbm(S, 10, 4, 4, 101)
    ridge_wave = 0.5 + 0.5 * np.sin((u * 14.0 + (g_macro - 0.5) * 1.8) * 2.0 * np.pi)
    g_h = np.clip(0.45 * ridge_wave + 0.55 * (g_macro * 0.7 + (g_hp * 2.2 + 0.5) * 0.3), 0.0, 1.0)
    g_dark = np.asarray([0.23, 0.21, 0.18], dtype=np.float32)
    g_light = np.asarray([0.55, 0.52, 0.46], dtype=np.float32)
    g_col = g_dark[None, None, :] + (g_light - g_dark)[None, None, :] * g_h[:, :, None]
    g_col = np.clip(g_col * (1.0 + g_hp[:, :, None] * 1.15), 0.0, 1.0)
    save_rgb(g_col, out_dir / "bark_ginkgo.jpg")

    # 2. CypressShreddy: fine vertical peeling shreddy silver-gray-brown strips
    b_stretch = np.asarray(
        Image.fromarray(np.round(banyan * 255).astype(np.uint8)).resize((S, S * 2), Image.Resampling.BICUBIC)
    )[:S, :, :].astype(np.float32) / 255.0
    c_hp = highpass_gray(b_stretch, 10)
    c_fib = periodic_fbm(S, 28, 4, 4, 202)
    c_wide = periodic_fbm(S, 12, 3, 3, 209)
    strip = np.clip(0.55 * c_fib + 0.30 * c_wide + 0.15 * (c_hp * 2.6 + 0.5), 0.0, 1.0)
    c_dark = np.asarray([0.22, 0.19, 0.17], dtype=np.float32)
    c_mid = np.asarray([0.46, 0.41, 0.36], dtype=np.float32)
    c_hi = np.asarray([0.62, 0.58, 0.52], dtype=np.float32)
    c_col = np.where(
        strip[:, :, None] < 0.55,
        c_dark + (c_mid - c_dark) * (strip[:, :, None] / 0.55),
        c_mid + (c_hi - c_mid) * ((strip[:, :, None] - 0.55) / 0.45),
    )
    c_col = np.clip(c_col * (0.94 + 0.12 * dead[:, :, 0:1]) + c_hp[:, :, None] * 0.45, 0.0, 1.0)
    save_rgb(c_col, out_dir / "bark_cypress.jpg")

    # 3. AcaciaCracked: coarse dark charcoal-sepia organic fissured savanna bark (irregular warped plates, zero grid!)
    o_lum = 0.2126 * oak[:, :, 0] + 0.7152 * oak[:, :, 1] + 0.0722 * oak[:, :, 2]
    o_hp = highpass_gray(oak, 10)
    p_hp = highpass_gray(pine, 14)
    a_warp1 = periodic_fbm(S, 10, 6, 4, 303)
    a_warp2 = periodic_fbm(S, 6, 12, 4, 319)
    a_breaks = periodic_fbm(S, 18, 8, 3, 331)
    # Irregular jagged vertical furrows crossed occasionally by skewed bark cracks
    v_cracks = np.power(np.abs(np.sin((u * 13.0 + (a_warp1 - 0.5) * 2.8 + (a_warp2 - 0.5) * 1.4) * np.pi)), 0.55)
    h_cracks = np.power(np.abs(np.sin((v * 5.0 + (a_warp2 - 0.5) * 2.4 + u * 2.0) * np.pi)), 0.45)
    h_mask = np.clip((a_breaks - 0.42) * 3.0, 0.0, 1.0)
    crack = np.clip(v_cracks * (1.0 - (1.0 - h_cracks) * h_mask * 0.72), 0.0, 1.0)
    a_h = np.clip(0.46 * crack + 0.34 * o_lum + 0.20 * (o_hp * 2.4 + 0.5), 0.0, 1.0)
    a_dark = np.asarray([0.10, 0.08, 0.068], dtype=np.float32)
    a_light = np.asarray([0.39, 0.33, 0.27], dtype=np.float32)
    a_col = a_dark[None, None, :] + (a_light - a_dark)[None, None, :] * a_h[:, :, None]
    a_col = np.clip(a_col * (1.0 + (o_hp * 0.6 + p_hp * 0.5)[:, :, None]), 0.0, 1.0)
    save_rgb(a_col, out_dir / "bark_acacia.jpg")

    # 4. PalmRinged: pale tan-gray fibrous stem with crisp strictly-periodic horizontal leaf-scar rings!
    d_hp = highpass_gray(dead, 12)
    p_grain = periodic_fbm(S, 16, 16, 4, 404)
    p_fib = periodic_fbm(S, 36, 6, 3, 409)
    n_rings = 14.0
    ring_phase = (v * n_rings + (p_grain - 0.5) * 0.22) % 1.0
    # Rounded bright tan internode + sharper recessed dark ring scar groove at ring_phase ~ 0.10
    scar_groove = np.exp(-((ring_phase - 0.12) ** 2) / (2.0 * 0.045 ** 2))
    scar_lip = np.exp(-((ring_phase - 0.22) ** 2) / (2.0 * 0.055 ** 2))
    pm_h = np.clip(0.62 + 0.18 * scar_lip - 0.44 * scar_groove + 0.16 * (p_fib - 0.5) + d_hp * 0.65, 0.0, 1.0)
    pm_dark = np.asarray([0.24, 0.20, 0.16], dtype=np.float32)
    pm_light = np.asarray([0.62, 0.56, 0.47], dtype=np.float32)
    pm_col = pm_dark[None, None, :] + (pm_light - pm_dark)[None, None, :] * pm_h[:, :, None]
    # Add faint weathered tan-olive dust patches
    pm_col = np.clip(pm_col * (0.94 + 0.12 * p_grain[:, :, None]), 0.0, 1.0)
    save_rgb(pm_col, out_dir / "bark_palm.jpg")

    # 5. BaobabSmoothBottle: crisp smooth warm silvery-taupe elephant-skin dimpled bottle bark!
    m_hp_fine = highpass_gray(maple, 5)
    m_hp_mid = highpass_gray(maple, 14)
    bi_hp = highpass_gray(birch, 9)
    bo_macro = periodic_fbm(S, 6, 5, 4, 505)
    bo_dimple = periodic_fbm(S, 24, 18, 4, 509)
    bo_grain = periodic_fbm(S, 48, 36, 3, 521)
    # Subtle crisp elephant-skin creases + fine weathered stone-like micro-relief
    crease = np.exp(-((np.sin((v * 6.0 + (bo_macro - 0.5) * 1.8) * np.pi)) ** 2) / 0.055)
    bo_h = np.clip(
        0.58 + 0.22 * (bo_macro - 0.5) + 0.18 * (bo_dimple - 0.5) + 0.12 * (bo_grain - 0.5)
        - 0.22 * crease + 0.55 * m_hp_fine + 0.35 * m_hp_mid + 0.25 * bi_hp,
        0.0, 1.0,
    )
    bo_dark = np.asarray([0.36, 0.32, 0.28], dtype=np.float32)
    bo_light = np.asarray([0.69, 0.64, 0.59], dtype=np.float32)
    bo_col = bo_dark[None, None, :] + (bo_light - bo_dark)[None, None, :] * bo_h[:, :, None]
    bo_col = np.clip(bo_col, 0.0, 1.0)
    save_rgb(bo_col, out_dir / "bark_baobab.jpg")

    # 6. RedwoodCinnamon: thick fibrous reddish-cinnamon deeply furrowed giant Coast Redwood bark!
    rw_hp = highpass_gray(pine, 12)
    rw_fib = periodic_fbm(S, 22, 4, 4, 606)
    rw_furrow = 0.5 + 0.5 * np.sin((u * 9.0 + (rw_fib - 0.5) * 1.15) * 2.0 * np.pi)
    rw_h = np.clip(0.48 * np.power(rw_furrow, 0.72) + 0.36 * rw_fib + 0.16 * (rw_hp * 2.2 + 0.5), 0.0, 1.0)
    rw_dark = np.asarray([0.19, 0.075, 0.048], dtype=np.float32)
    rw_mid = np.asarray([0.48, 0.22, 0.135], dtype=np.float32)
    rw_hi = np.asarray([0.64, 0.33, 0.21], dtype=np.float32)
    rw_col = np.where(
        rw_h[:, :, None] < 0.55,
        rw_dark + (rw_mid - rw_dark) * (rw_h[:, :, None] / 0.55),
        rw_mid + (rw_hi - rw_mid) * ((rw_h[:, :, None] - 0.55) / 0.45),
    )
    rw_col = np.clip(rw_col * (1.0 + rw_hp[:, :, None] * 0.90), 0.0, 1.0)
    save_rgb(rw_col, out_dir / "bark_redwood.jpg")


if __name__ == "__main__":
    main()
