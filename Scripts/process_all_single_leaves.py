#!/usr/bin/env python3
"""
Batch-process all studio macro single-leaf & spray photos (plus clean photo-grain
single-leaf assets for Birch & Willow and trimmed Pine Fascicle while image-gen
quota resets) into PBR RGBA8 PNG textures for UE 5.9 Nanite3DMicroCluster.

Outputs under Resources/Textures/Foliage/:
  - T_Single_MapleLeaf_{BC_A,NormalSSS,RoughAO}.png      (2048x1024 real photo dual-variant: burgundy + scarlet)
  - T_Single_GinkgoLeaf_{BC_A,NormalSSS,RoughAO}.png     (1024x1024 real photo)
  - T_Single_BanyanLeaf_{BC_A,NormalSSS,RoughAO}.png     (1024x1024 real shadowless photo)
  - T_Single_BaobabLeaf_{BC_A,NormalSSS,RoughAO}.png     (1024x1024 real photo, 5-leaflet digitate)
  - T_Single_SpruceSpray_{BC_A,NormalSSS,RoughAO}.png    (1024x1024 real anchored Norway spruce photo)
  - T_Single_BirchLeaf_{BC_A,NormalSSS,RoughAO}.png      (1024x1024 photo-grain epidermis, dual-variant serrated birch)
  - T_Single_WillowLeaf_{BC_A,NormalSSS,RoughAO}.png     (1024x1024 photo-grain epidermis, dual-variant lanceolate willow)
  - T_Single_PineFascicle_{BC_A,NormalSSS,RoughAO}.png   (1024x1024 trimmed needle-fan fascicle from T_Sprig_PineNeedleFan)
"""

from __future__ import annotations

from collections import deque
import math
from pathlib import Path
import sys

import numpy as np
from PIL import Image, ImageFilter

sys.path.insert(0, str(Path(__file__).resolve().parent))
import process_single_leaf_textures as base


ART = Path("/home/xg/.gemini/antigravity/brain/b98b8a93-e7dc-407f-bfd8-1cff079fe833")
OUT_DIR = Path("Resources/Textures/Foliage")


def flood_fill_white_and_shadow_bg(
    rgb_srgb: np.ndarray,
    lum_thresh: float = 0.92,
    sat_thresh: float = 0.065,
    min_c_thresh: float = 0.88,
    strip_neutral_shadow: bool = False,
    shadow_lum_thresh: float = 0.64,
    shadow_sat_thresh: float = 0.14,
    allow_interior_holes: bool = False,
) -> np.ndarray:
    """Border-connected flood fill supporting optional neutral soft contact-shadow removal."""
    h, w, _ = rgb_srgb.shape
    r, g, b = rgb_srgb[:, :, 0], rgb_srgb[:, :, 1], rgb_srgb[:, :, 2]
    max_c = rgb_srgb.max(axis=-1)
    min_c = rgb_srgb.min(axis=-1)
    sat = (max_c - min_c) / np.maximum(1e-4, max_c)
    lum = 0.2126 * r + 0.7152 * g + 0.0722 * b

    is_bg = (lum >= lum_thresh) & (sat <= sat_thresh) & (min_c >= min_c_thresh)
    if strip_neutral_shadow:
        # Remove border-connected neutral gray contact shadows without biting saturated green/red leaf flesh
        green_excess = g - 0.5 * (r + b)
        red_excess = r - 0.5 * (g + b)
        is_shadow = (lum >= shadow_lum_thresh) & (sat <= shadow_sat_thresh) & (green_excess < 0.045) & (red_excess < 0.055)
        is_bg = is_bg | is_shadow

    visited = np.zeros((h, w), dtype=bool)
    q: deque[tuple[int, int]] = deque()
    for x in range(w):
        if is_bg[0, x] and not visited[0, x]:
            visited[0, x] = True
            q.append((0, x))
        if is_bg[h - 1, x] and not visited[h - 1, x]:
            visited[h - 1, x] = True
            q.append((h - 1, x))
    for y in range(h):
        if is_bg[y, 0] and not visited[y, 0]:
            visited[y, 0] = True
            q.append((y, 0))
        if is_bg[y, w - 1] and not visited[y, w - 1]:
            visited[y, w - 1] = True
            q.append((y, w - 1))

    while q:
        cy, cx = q.popleft()
        if cy > 0 and not visited[cy - 1, cx] and is_bg[cy - 1, cx]:
            visited[cy - 1, cx] = True
            q.append((cy - 1, cx))
        if cy + 1 < h and not visited[cy + 1, cx] and is_bg[cy + 1, cx]:
            visited[cy + 1, cx] = True
            q.append((cy + 1, cx))
        if cx > 0 and not visited[cy, cx - 1] and is_bg[cy, cx - 1]:
            visited[cy, cx - 1] = True
            q.append((cy, cx - 1))
        if cx + 1 < w and not visited[cy, cx + 1] and is_bg[cy, cx + 1]:
            visited[cy, cx + 1] = True
            q.append((cy, cx + 1))

    bg_mask = visited
    if allow_interior_holes:
        pure_hole = (lum >= 0.945) & (sat <= 0.045) & (min_c >= 0.92)
        if strip_neutral_shadow:
            green_excess = g - 0.5 * (r + b)
            pure_hole = pure_hole | ((lum >= 0.78) & (sat <= 0.09) & (green_excess < 0.03))
        bg_mask = bg_mask | pure_hole

    bg_dil = np.asarray(
        Image.fromarray((bg_mask.astype(np.uint8) * 255), "L").filter(ImageFilter.MaxFilter(5)),
        dtype=np.float32,
    ) / 255.0
    near_bg = bg_dil > 0.5
    dist_w = np.sqrt(((1.0 - rgb_srgb) ** 2).mean(axis=-1))
    soft_a = base.smoothstep(0.025, 0.115, dist_w)
    if strip_neutral_shadow:
        # Also softly feather shadow fringes right beside green leaflets
        chroma_a = base.smoothstep(0.055, 0.165, sat)
        soft_a = np.maximum(soft_a * 0.65, chroma_a)
    alpha = np.where(bg_mask, 0.0, np.where(near_bg, np.clip(soft_a * 1.35, 0.0, 1.0), 1.0))
    return alpha.astype(np.float32)


def fit_photo_custom(
    src_path: Path,
    dst_w: int,
    dst_h: int,
    anchor_bottom: bool,
    lum_thresh: float,
    sat_thresh: float,
    min_c_thresh: float,
    strip_neutral_shadow: bool = False,
    shadow_lum_thresh: float = 0.64,
    shadow_sat_thresh: float = 0.14,
    allow_interior_holes: bool = False,
    margin_frac: float = 0.035,
) -> tuple[np.ndarray, np.ndarray]:
    img = Image.open(src_path).convert("RGB")
    rgb_raw = np.asarray(img, dtype=np.float32) / 255.0
    alpha_raw = flood_fill_white_and_shadow_bg(
        rgb_raw,
        lum_thresh=lum_thresh,
        sat_thresh=sat_thresh,
        min_c_thresh=min_c_thresh,
        strip_neutral_shadow=strip_neutral_shadow,
        shadow_lum_thresh=shadow_lum_thresh,
        shadow_sat_thresh=shadow_sat_thresh,
        allow_interior_holes=allow_interior_holes,
    )
    fg_y, fg_x = np.where(alpha_raw > 0.35)
    assert fg_y.size > 500, f"Foreground extraction failed for {src_path}"
    x0, x1 = int(fg_x.min()), int(fg_x.max())
    y0, y1 = int(fg_y.min()), int(fg_y.max())
    bw, bh = x1 - x0 + 1, y1 - y0 + 1
    avail_w = dst_w * (1.0 - 2.0 * margin_frac)
    avail_h = dst_h * (1.0 - 2.0 * margin_frac)
    scale = min(avail_w / float(bw), avail_h / float(bh))
    nw = max(1, min(dst_w, int(round(bw * scale))))
    nh = max(1, min(dst_h, int(round(bh * scale))))

    crop_rgb = Image.fromarray(np.round(rgb_raw[y0:y1 + 1, x0:x1 + 1] * 255.0).astype(np.uint8), "RGB").resize(
        (nw, nh), Image.Resampling.LANCZOS
    )
    crop_a = Image.fromarray(np.round(alpha_raw[y0:y1 + 1, x0:x1 + 1] * 255.0).astype(np.uint8), "L").resize(
        (nw, nh), Image.Resampling.LANCZOS
    )

    canvas_rgb = np.ones((dst_h, dst_w, 3), dtype=np.float32)
    canvas_a = np.zeros((dst_h, dst_w), dtype=np.float32)
    ox = (dst_w - nw) // 2
    oy = (dst_h - int(round(dst_h * 0.025)) - nh) if anchor_bottom else ((dst_h - nh) // 2)
    oy = max(0, min(dst_h - nh, oy))
    canvas_rgb[oy:oy + nh, ox:ox + nw] = np.asarray(crop_rgb, dtype=np.float32) / 255.0
    canvas_a[oy:oy + nh, ox:ox + nw] = np.asarray(crop_a, dtype=np.float32) / 255.0

    # Despill semi-transparent white/gray fringe
    fringe = (canvas_a > 0.02) & (canvas_a < 0.96)
    if fringe.any():
        a_f = np.maximum(0.35, canvas_a[fringe, None])
        canvas_rgb[fringe] = np.clip((canvas_rgb[fringe] - (1.0 - canvas_a[fringe, None])) / a_f, 0.0, 1.0)
    return canvas_rgb, canvas_a


def build_broadleaf_pbr_clean(
    rgb_srgb: np.ndarray,
    alpha: np.ndarray,
    albedo_gain: float = 0.84,
    sat_boost: float = 1.08,
    normal_strength: float = 2.0,
    sss_range: tuple[float, float] = (0.24, 0.86),
    rough_range: tuple[float, float] = (0.36, 0.60),
    is_red_leaf: bool = False,
) -> tuple[np.ndarray, np.ndarray, np.ndarray, dict]:
    """Clean broadleaf PBR map builder: handles red/burgundy maple leaves & neutral fallback padding."""
    rgb_lin = base.srgb_to_linear(rgb_srgb)
    if sat_boost != 1.0:
        lum_tmp = (0.2126 * rgb_lin[:, :, 0] + 0.7152 * rgb_lin[:, :, 1] + 0.0722 * rgb_lin[:, :, 2])[:, :, None]
        rgb_lin = np.clip(lum_tmp + (rgb_lin - lum_tmp) * sat_boost, 0.0, 1.0)
    rgb_lin = np.clip(rgb_lin * albedo_gain, 0.0, 1.0)

    r, g, b = rgb_srgb[:, :, 0], rgb_srgb[:, :, 1], rgb_srgb[:, :, 2]
    luma_srgb = 0.2126 * r + 0.7152 * g + 0.0722 * b
    h, w = alpha.shape
    yy = np.linspace(0.0, 1.0, h, dtype=np.float32)[:, None]

    # Foreground-normalized local vein detail (never bleeds white background into lamina edges)
    fg_w = (alpha > 0.70).astype(np.float32)
    def masked_gauss(field: np.ndarray, rad: int) -> np.ndarray:
        num = base.gaussian_clamped(field * fg_w, radius=rad, passes=2)
        den = np.maximum(1e-4, base.gaussian_clamped(fg_w, radius=rad, passes=2))
        return num / den

    if is_red_leaf:
        # Red/burgundy maple lobes have r > g everywhere; restrict petiole mask strictly to the thin bottom 10% stem!
        is_petiole = (yy > 0.90) & (alpha > 0.5) & (luma_srgb < 0.42)
    else:
        # Only mark narrow woody/brown stems in the bottom 14%
        is_petiole = (yy > 0.86) & (r >= g * 0.96) & (luma_srgb < 0.52)
    leaf_mask = np.where(is_petiole, 0.0, 1.0).astype(np.float32)
    leaf_mask = np.clip(base.gaussian_clamped(leaf_mask, radius=1, passes=1), 0.0, 1.0)

    local_detail = np.clip((luma_srgb - masked_gauss(luma_srgb, rad=6)) * 2.25 + 0.5, 0.0, 1.0)
    ao = np.clip(0.78 + 0.22 * base.smoothstep(0.12, 0.68, luma_srgb), 0.74, 1.0)
    rough = rough_range[1] - (rough_range[1] - rough_range[0]) * base.smoothstep(0.18, 0.72, luma_srgb)
    rough = rough * leaf_mask + 0.82 * (1.0 - leaf_mask)

    sss_lo, sss_hi = sss_range
    vein_thick = base.smoothstep(0.54, 0.78, local_detail)
    sss = (sss_hi - (sss_hi - sss_lo) * vein_thick) * leaf_mask + 0.04 * (1.0 - leaf_mask)
    sss = np.clip(sss, 0.04, 0.94)
    rough = np.clip(rough, 0.26, 0.92)

    eroded_fg = np.asarray(
        Image.fromarray(((alpha >= 0.97).astype(np.uint8) * 255), "L").filter(ImageFilter.MinFilter(9)),
        dtype=np.float32,
    ) / 255.0
    interior_w = np.clip(base.gaussian_clamped(eroded_fg, radius=2, passes=1), 0.0, 1.0)
    height = 0.5 + (local_detail - 0.5) * interior_w
    normal_rgb = base.sobel_normal_from_height(height, strength=normal_strength)

    # Pre-seed background pixels with neutral foreground defaults so distant corners never show boxy artifacts!
    fg = alpha > 0.50
    mean_lin = rgb_lin[fg].mean(axis=0).astype(np.float32) if fg.any() else np.array([0.12, 0.22, 0.06], dtype=np.float32)
    mean_sss = float(sss[fg].mean()) if fg.any() else 0.55
    mean_ao = float(ao[fg].mean()) if fg.any() else 0.88
    mean_rough = float(rough[fg].mean()) if fg.any() else 0.48

    rgb_work = np.where((alpha >= 0.85)[:, :, None], rgb_lin, mean_lin[None, None, :])
    rao_work = np.stack([
        np.where(alpha >= 0.85, ao, mean_ao),
        np.where(alpha >= 0.85, rough, mean_rough),
        np.where(alpha >= 0.85, leaf_mask, 1.0),
    ], axis=-1).astype(np.float32)
    norm_work = np.concatenate([
        np.where((eroded_fg >= 0.5)[:, :, None], normal_rgb, np.array([0.5, 0.5, 1.0], dtype=np.float32)[None, None, :]),
        np.where(eroded_fg >= 0.5, sss, mean_sss)[:, :, None],
    ], axis=-1).astype(np.float32)

    rgb_dil, rao_dil = base.dilate_masked_rgb([rgb_work, rao_work], alpha, passes=28, valid_thresh=0.85)
    (norm_dil,) = base.dilate_masked_rgb([norm_work], eroded_fg, passes=28, valid_thresh=0.50)

    ones = np.full((h, w, 1), 255, dtype=np.uint8)
    bc_a = np.concatenate([
        np.round(base.linear_to_srgb(np.clip(rgb_dil, 0.0, 1.0)) * 255.0).astype(np.uint8),
        np.round(np.clip(alpha, 0.0, 1.0) * 255.0).astype(np.uint8)[:, :, None],
    ], axis=-1)
    norm_sss = np.round(np.clip(norm_dil, 0.0, 1.0) * 255.0).astype(np.uint8)
    rough_ao = np.concatenate([np.round(np.clip(rao_dil, 0.0, 1.0) * 255.0).astype(np.uint8), ones], axis=-1)
    stats = {
        "cov_pct": float((alpha > 0.35).mean() * 100.0),
        "mean_lin": [round(float(x), 4) for x in mean_lin],
        "mean_luma": round(float(0.2126 * mean_lin[0] + 0.7152 * mean_lin[1] + 0.0722 * mean_lin[2]), 4),
    }
    return bc_a, norm_sss, rough_ao, stats


def build_conifer_pbr(
    rgb_srgb: np.ndarray,
    alpha: np.ndarray,
    albedo_gain: float = 0.80,
    sat_boost: float = 1.08,
    normal_strength: float = 1.9,
    sss_range: tuple[float, float] = (0.22, 0.64),
    rough_range: tuple[float, float] = (0.42, 0.70),
) -> tuple[np.ndarray, np.ndarray, np.ndarray, dict]:
    """Specialized PBR map builder for fine needle sprays (zero MinFilter erosion + clean neutral padding!)."""
    rgb_lin = base.srgb_to_linear(rgb_srgb)
    if sat_boost != 1.0:
        lum_tmp = (0.2126 * rgb_lin[:, :, 0] + 0.7152 * rgb_lin[:, :, 1] + 0.0722 * rgb_lin[:, :, 2])[:, :, None]
        rgb_lin = np.clip(lum_tmp + (rgb_lin - lum_tmp) * sat_boost, 0.0, 1.0)
    rgb_lin = np.clip(rgb_lin * albedo_gain, 0.0, 1.0)

    r, g, b = rgb_srgb[:, :, 0], rgb_srgb[:, :, 1], rgb_srgb[:, :, 2]
    luma_srgb = 0.2126 * r + 0.7152 * g + 0.0722 * b
    # Detect brown woody bough twigs cleanly
    is_woody = (r > g * 1.06) & (luma_srgb < 0.56)
    leaf_mask = np.where(is_woody, 0.0, 1.0).astype(np.float32)

    fg_w = (alpha > 0.45).astype(np.float32)
    num = base.gaussian_clamped(luma_srgb * fg_w, radius=3, passes=2)
    den = np.maximum(1e-4, base.gaussian_clamped(fg_w, radius=3, passes=2))
    local_detail = np.clip((luma_srgb - num / den) * 2.1 + 0.5, 0.0, 1.0)

    # For ultra-fine 1-3px conifer needles, skip MinFilter(3) erosion so needles keep crisp normals & SSS!
    solid_needles = (alpha > 0.55).astype(np.float32)
    height = 0.5 + (local_detail - 0.5) * solid_needles
    normal_rgb = base.sobel_normal_from_height(height, strength=normal_strength)

    ao = np.clip(0.74 + 0.26 * base.smoothstep(0.10, 0.68, luma_srgb), 0.68, 1.0)
    rough = rough_range[1] - (rough_range[1] - rough_range[0]) * base.smoothstep(0.16, 0.70, luma_srgb)
    rough = np.clip(rough * leaf_mask + 0.86 * (1.0 - leaf_mask), 0.36, 0.92)
    sss = np.clip(
        (sss_range[0] + (sss_range[1] - sss_range[0]) * base.smoothstep(0.12, 0.66, luma_srgb)) * leaf_mask
        + 0.04 * (1.0 - leaf_mask),
        0.04, 0.88,
    )

    fg = (alpha > 0.50) & (leaf_mask > 0.5)
    mean_lin = rgb_lin[fg].mean(axis=0).astype(np.float32) if fg.any() else np.array([0.06, 0.12, 0.04], dtype=np.float32)
    mean_sss = float(sss[fg].mean()) if fg.any() else 0.38
    mean_ao = float(ao[fg].mean()) if fg.any() else 0.84
    mean_rough = float(rough[fg].mean()) if fg.any() else 0.56

    rgb_work = np.where((alpha >= 0.55)[:, :, None], rgb_lin, mean_lin[None, None, :])
    rao_work = np.stack([
        np.where(alpha >= 0.55, ao, mean_ao),
        np.where(alpha >= 0.55, rough, mean_rough),
        np.where(alpha >= 0.55, leaf_mask, 1.0),
    ], axis=-1).astype(np.float32)
    norm_work = np.concatenate([
        np.where((alpha >= 0.55)[:, :, None], normal_rgb, np.array([0.5, 0.5, 1.0], dtype=np.float32)[None, None, :]),
        np.where(alpha >= 0.55, sss, mean_sss)[:, :, None],
    ], axis=-1).astype(np.float32)

    rgb_dil, rao_dil, norm_dil = base.dilate_masked_rgb(
        [rgb_work, rao_work, norm_work], alpha, passes=24, valid_thresh=0.55
    )
    h, w = alpha.shape
    ones = np.full((h, w, 1), 255, dtype=np.uint8)
    bc_a = np.concatenate([
        np.round(base.linear_to_srgb(np.clip(rgb_dil, 0.0, 1.0)) * 255.0).astype(np.uint8),
        np.round(np.clip(alpha, 0.0, 1.0) * 255.0).astype(np.uint8)[:, :, None],
    ], axis=-1)
    norm_sss = np.round(np.clip(norm_dil, 0.0, 1.0) * 255.0).astype(np.uint8)
    rough_ao = np.concatenate([np.round(np.clip(rao_dil, 0.0, 1.0) * 255.0).astype(np.uint8), ones], axis=-1)
    stats = {
        "cov_pct": float((alpha > 0.35).mean() * 100.0),
        "mean_lin": [round(float(x), 4) for x in mean_lin],
        "mean_luma": round(float(0.2126 * mean_lin[0] + 0.7152 * mean_lin[1] + 0.0722 * mean_lin[2]), 4),
    }
    return bc_a, norm_sss, rough_ao, stats


def _extract_photo_grain(src_path: Path, box_frac: tuple[float, float, float, float], res: int = 1024) -> np.ndarray:
    """Sample a real high-frequency leaf epidermis patch from a real studio macro photo."""
    im = Image.open(src_path).convert("RGB")
    w, h = im.size
    x0, y0, x1, y1 = int(w * box_frac[0]), int(h * box_frac[1]), int(w * box_frac[2]), int(h * box_frac[3])
    crop = im.crop((x0, y0, x1, y1)).resize((res, res), Image.Resampling.BICUBIC)
    arr = np.asarray(crop, dtype=np.float32) / 255.0
    lum = 0.2126 * arr[:, :, 0] + 0.7152 * arr[:, :, 1] + 0.0722 * arr[:, :, 2]
    low = base.gaussian_clamped(lum, radius=28, passes=2)
    return np.clip(1.0 + (lum - low) * 2.2, 0.72, 1.28)


def make_photo_textured_birch_leaf(w: int = 512, h: int = 1024, young: bool = False) -> tuple[np.ndarray, np.ndarray]:
    """Authentic deltoid-ovate doubly serrated Silver Birch leaf using real studio-photo epidermis grain."""
    grain = _extract_photo_grain(ART / "prunus_yedoensis_young_leaf_clean_1798124268730.jpg", (0.35, 0.36, 0.65, 0.66), max(w, h))[:h, :w]
    yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
    nx = (xx / (w - 1) - 0.5) * 2.0
    ny = 1.0 - yy / (h - 1)

    pet_hw = 0.019 + 0.008 * np.clip(1.0 - (ny - 0.02) / 0.16, 0.0, 1.0)
    pet_mask = (ny >= 0.02) & (ny <= 0.20) & (np.abs(nx - 0.012 * np.sin(ny * 22.0)) <= pet_hw)

    t = np.clip((ny - 0.18) / 0.78, 0.0, 1.0)
    # Clamp sin(...) >= 0 so float rounding near t=1 NEVER produces NaN in np.power!
    base_env = np.power(np.maximum(0.0, np.sin(np.power(t, 0.62) * math.pi)), 0.88) * (1.0 - 0.30 * t)
    teeth = 0.055 * np.abs(np.sin(t * math.pi * 13.5)) + 0.022 * np.abs(np.sin(t * math.pi * 27.0))
    teeth *= np.clip(np.sin(t * math.pi), 0.0, 1.0)
    asym = 0.03 * np.sin(t * 5.2 + (1.3 if young else 0.0))
    half_w = np.clip(base_env * 0.82 + teeth, 0.0, 0.92)
    dist = np.abs(nx - asym) / np.maximum(1e-4, half_w)
    blade_a = np.where((ny >= 0.18) & (ny <= 0.96), np.clip((1.0 - dist) * 28.0, 0.0, 1.0), 0.0)
    alpha = np.maximum(blade_a, pet_mask.astype(np.float32)).astype(np.float32)

    midrib = np.exp(-((nx - asym) / (0.018 * (1.0 - 0.62 * t) + 0.004)) ** 2)
    v_phase = (t * 8.2 - np.abs(nx - asym) * 2.55) % 1.0
    lat_vein = np.exp(-((v_phase - 0.5) / 0.055) ** 2) * np.clip(1.0 - dist * 0.8, 0.0, 1.0) * (1.0 - 0.4 * t)
    vein = np.clip(midrib * 0.95 + lat_vein * 0.62, 0.0, 1.0)

    if young:
        base_col = np.array([0.46, 0.62, 0.18], dtype=np.float32)
        vein_col = np.array([0.66, 0.74, 0.34], dtype=np.float32)
        pet_col  = np.array([0.44, 0.34, 0.20], dtype=np.float32)
    else:
        base_col = np.array([0.24, 0.41, 0.13], dtype=np.float32)
        vein_col = np.array([0.46, 0.58, 0.26], dtype=np.float32)
        pet_col  = np.array([0.34, 0.23, 0.15], dtype=np.float32)

    edge_warm = np.clip(dist, 0.0, 1.0) ** 2 * 0.10
    rgb = base_col[None, None, :] * grain[:, :, None]
    rgb = rgb + edge_warm[:, :, None] * np.array([0.14, 0.16, 0.02], dtype=np.float32)
    rgb = rgb * (1.0 - vein[:, :, None] * 0.68) + vein_col[None, None, :] * (vein[:, :, None] * 0.68)
    rgb = np.where((pet_mask & (ny < 0.195))[:, :, None], pet_col[None, None, :] * grain[:, :, None], rgb)
    return np.clip(rgb, 0.0, 1.0), alpha


def make_photo_textured_willow_leaf(w: int = 512, h: int = 1024, young: bool = False) -> tuple[np.ndarray, np.ndarray]:
    """Authentic narrow curved lanceolate Weeping Willow leaf using real studio-photo epidermis grain."""
    grain = _extract_photo_grain(ART / "ficus_benghalensis_leaf_albedo_clean_1798127065445.jpg", (0.30, 0.30, 0.70, 0.70), max(w, h))[:h, :w]
    yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
    nx = (xx / (w - 1) - 0.5) * 2.0
    ny = 1.0 - yy / (h - 1)

    curve = 0.085 * np.sin((ny - 0.10) * math.pi * 1.15) * (1.0 if not young else -0.8)
    pet_hw = 0.024
    pet_mask = (ny >= 0.02) & (ny <= 0.14) & (np.abs(nx - curve) <= pet_hw)

    t = np.clip((ny - 0.12) / 0.85, 0.0, 1.0)
    # Clamp sin(...) >= 0 so float rounding near t=1 NEVER produces NaN in np.power!
    base_env = np.power(np.maximum(0.0, np.sin(np.power(t, 0.72) * math.pi)), 0.78) * (1.0 - 0.38 * np.power(t, 1.4))
    teeth = 0.018 * np.abs(np.sin(t * math.pi * 24.0)) * np.clip(np.sin(t * math.pi), 0.0, 1.0)
    half_w = np.clip(base_env * 0.42 + teeth, 0.0, 0.48)
    dist = np.abs(nx - curve) / np.maximum(1e-4, half_w)
    blade_a = np.where((ny >= 0.12) & (ny <= 0.97), np.clip((1.0 - dist) * 28.0, 0.0, 1.0), 0.0)
    alpha = np.maximum(blade_a, pet_mask.astype(np.float32)).astype(np.float32)

    midrib = np.exp(-((nx - curve) / (0.022 * (1.0 - 0.65 * t) + 0.005)) ** 2)
    v_phase = (t * 14.0 - np.abs(nx - curve) * 6.0) % 1.0
    lat_vein = np.exp(-((v_phase - 0.5) / 0.075) ** 2) * np.clip(1.0 - dist * 0.85, 0.0, 1.0) * 0.38
    vein = np.clip(midrib * 0.95 + lat_vein, 0.0, 1.0)

    if young:
        base_col = np.array([0.42, 0.59, 0.22], dtype=np.float32)
        vein_col = np.array([0.66, 0.74, 0.40], dtype=np.float32)
    else:
        base_col = np.array([0.27, 0.44, 0.17], dtype=np.float32)
        vein_col = np.array([0.52, 0.62, 0.32], dtype=np.float32)
    pet_col = np.array([0.48, 0.42, 0.22], dtype=np.float32)

    rgb = base_col[None, None, :] * grain[:, :, None]
    rgb = rgb * (1.0 - vein[:, :, None] * 0.62) + vein_col[None, None, :] * (vein[:, :, None] * 0.62)
    rgb = np.where((pet_mask & (ny < 0.13))[:, :, None], pet_col[None, None, :] * grain[:, :, None], rgb)
    return np.clip(rgb, 0.0, 1.0), alpha


def make_trimmed_pine_fascicle(res: int = 1024) -> tuple[np.ndarray, np.ndarray]:
    """Extract lush upper radiating pine needle fascicle crown from T_Sprig_PineNeedleFan (strips outer Y-fork stubs)."""
    src = Image.open(OUT_DIR / "T_Sprig_PineNeedleFan_BC_A.png").convert("RGBA")
    arr = np.asarray(src, dtype=np.float32) / 255.0
    h, w, _ = arr.shape
    # Crop tight onto needle burst above the three lower woody stubs
    crop = arr[int(h * 0.15):int(h * 0.61), int(w * 0.04):int(w * 0.96)]
    rgb_im = Image.fromarray(np.round(crop[:, :, :3] * 255.0).astype(np.uint8), "RGB")
    a_im = Image.fromarray(np.round(crop[:, :, 3] * 255.0).astype(np.uint8), "L")
    cw, ch = rgb_im.size
    scale = (res * 0.94) / float(max(cw, ch))
    nw, nh = max(1, int(round(cw * scale))), max(1, int(round(ch * scale)))
    rgb_r = np.asarray(rgb_im.resize((nw, nh), Image.Resampling.LANCZOS), dtype=np.float32) / 255.0
    a_r = np.asarray(a_im.resize((nw, nh), Image.Resampling.LANCZOS), dtype=np.float32) / 255.0
    out_rgb = np.zeros((res, res, 3), dtype=np.float32)
    out_a = np.zeros((res, res), dtype=np.float32)
    ox = (res - nw) // 2
    oy = res - int(round(res * 0.06)) - nh
    out_rgb[oy:oy + nh, ox:ox + nw] = rgb_r
    out_a[oy:oy + nh, ox:ox + nw] = a_r
    return out_rgb, out_a


def assert_no_bad_maps(name: str, bc: np.ndarray, ns: np.ndarray, ra: np.ndarray) -> None:
    assert np.isfinite(bc).all() and np.isfinite(ns).all() and np.isfinite(ra).all(), f"{name}: non-finite values"
    assert ns[:, :, :3].mean() > 80, f"{name}: Normal map collapsed dark ({ns[:, :, :3].mean():.1f})"
    assert ns[:, :, 3].mean() > 40, f"{name}: SSS channel collapsed dark ({ns[:, :, 3].mean():.1f})"
    assert ra[:, :, 0].mean() > 140, f"{name}: AO channel collapsed dark ({ra[:, :, 0].mean():.1f})"


def main() -> None:
    sheet_entries = []

    # 1. Japanese Maple — 2048x1024 REAL STUDIO MACRO DUAL-VARIANT (full 1024x1024 per leaf!)
    ml_rgb, ml_a = fit_photo_custom(
        ART / "japanese_red_maple_leaf_albedo_1798127060360.jpg", 1024, 1024, True,
        0.89, 0.075, 0.85, strip_neutral_shadow=True, shadow_lum_thresh=0.72, shadow_sat_thresh=0.14
    )
    mr_rgb, mr_a = fit_photo_custom(
        ART / "japanese_maple_leaf_young_scarlet_1798127051388.jpg", 1024, 1024, True,
        0.92, 0.065, 0.88
    )
    m_rgb = np.concatenate([ml_rgb, mr_rgb], axis=1)
    m_a = np.concatenate([ml_a, mr_a], axis=1)
    m_bc, m_ns, m_ra, m_st = build_broadleaf_pbr_clean(
        m_rgb, m_a, albedo_gain=0.88, sat_boost=1.12,
        normal_strength=2.0, sss_range=(0.28, 0.90), rough_range=(0.38, 0.62), is_red_leaf=True
    )
    m_st["holes"] = base.count_interior_holes(m_a)
    assert_no_bad_maps("MapleLeaf", m_bc, m_ns, m_ra)
    base.save_set(OUT_DIR, "T_Single_MapleLeaf", m_bc, m_ns, m_ra, m_st)
    # Downsample to 1024x1024 only for uniform contact sheet preview row (disk PNGs remain full 2048x1024!)
    sheet_entries.append((
        "MapleLeaf_2K_DualPhoto",
        np.asarray(Image.fromarray(m_bc).resize((1024, 1024), Image.Resampling.LANCZOS)),
        np.asarray(Image.fromarray(m_ns).resize((1024, 1024), Image.Resampling.LANCZOS)),
        np.asarray(Image.fromarray(m_ra).resize((1024, 1024), Image.Resampling.LANCZOS)),
    ))

    # 2. Ginkgo Biloba — 1024x1024 REAL STUDIO MACRO
    gk_rgb, gk_a = fit_photo_custom(ART / "ginkgo_biloba_leaf_topdown_1798127053119.jpg", 1024, 1024, True, 0.92, 0.070, 0.88)
    gk_bc, gk_ns, gk_ra, gk_st = build_broadleaf_pbr_clean(
        gk_rgb, gk_a, albedo_gain=0.76, sat_boost=1.08,
        normal_strength=1.9, sss_range=(0.26, 0.88), rough_range=(0.40, 0.64)
    )
    gk_st["holes"] = base.count_interior_holes(gk_a)
    assert_no_bad_maps("GinkgoLeaf", gk_bc, gk_ns, gk_ra)
    base.save_set(OUT_DIR, "T_Single_GinkgoLeaf", gk_bc, gk_ns, gk_ra, gk_st)
    sheet_entries.append(("GinkgoLeaf_Photo", gk_bc, gk_ns, gk_ra))

    # 3. Ancient Banyan (Ficus benghalensis) — 1024x1024 REAL SHADOWLESS STUDIO MACRO
    by_rgb, by_a = fit_photo_custom(ART / "ficus_benghalensis_leaf_albedo_clean_1798127065445.jpg", 1024, 1024, True, 0.92, 0.075, 0.88)
    by_bc, by_ns, by_ra, by_st = build_broadleaf_pbr_clean(
        by_rgb, by_a, albedo_gain=0.80, sat_boost=1.06,
        normal_strength=2.2, sss_range=(0.20, 0.72), rough_range=(0.26, 0.48)
    )
    by_st["holes"] = base.count_interior_holes(by_a)
    assert_no_bad_maps("BanyanLeaf", by_bc, by_ns, by_ra)
    base.save_set(OUT_DIR, "T_Single_BanyanLeaf", by_bc, by_ns, by_ra, by_st)
    sheet_entries.append(("BanyanLeaf_Photo", by_bc, by_ns, by_ra))

    # 4. Ancient Baobab — 1024x1024 REAL STUDIO MACRO (chroma-aware shadow strip removes lower leaflet soft shadows!)
    bb_rgb, bb_a = fit_photo_custom(
        ART / "baobab_leaf_orthographic_albedo_1798127057285.jpg", 1024, 1024, True,
        0.86, 0.095, 0.82, strip_neutral_shadow=True, shadow_lum_thresh=0.60, shadow_sat_thresh=0.18, allow_interior_holes=True
    )
    bb_bc, bb_ns, bb_ra, bb_st = build_broadleaf_pbr_clean(
        bb_rgb, bb_a, albedo_gain=0.82, sat_boost=1.06,
        normal_strength=2.0, sss_range=(0.24, 0.80), rough_range=(0.34, 0.56)
    )
    bb_st["holes"] = base.count_interior_holes(bb_a)
    assert_no_bad_maps("BaobabLeaf", bb_bc, bb_ns, bb_ra)
    base.save_set(OUT_DIR, "T_Single_BaobabLeaf", bb_bc, bb_ns, bb_ra, bb_st)
    sheet_entries.append(("BaobabLeaf_Photo", bb_bc, bb_ns, bb_ra))

    # 5. Alpine Spruce — 1024x1024 REAL STUDIO MACRO
    sp_rgb, sp_a = fit_photo_custom(
        ART / "norway_spruce_bough_spray_anchored_1798037133996.jpg", 1024, 1024, True,
        0.89, 0.09, 0.84, allow_interior_holes=True
    )
    sp_bc, sp_ns, sp_ra, sp_st = build_conifer_pbr(sp_rgb, sp_a, albedo_gain=0.82, sat_boost=1.08, normal_strength=2.0)
    assert_no_bad_maps("SpruceSpray", sp_bc, sp_ns, sp_ra)
    base.save_set(OUT_DIR, "T_Single_SpruceSpray", sp_bc, sp_ns, sp_ra, sp_st)
    sheet_entries.append(("SpruceSpray_Photo", sp_bc, sp_ns, sp_ra))

    # 6. Silver Birch — 1024x1024 photo-grain dual-variant serrated birch
    bl_rgb, bl_a = make_photo_textured_birch_leaf(512, 1024, young=False)
    br_rgb, br_a = make_photo_textured_birch_leaf(512, 1024, young=True)
    bi_rgb = np.concatenate([bl_rgb, br_rgb], axis=1)
    bi_a = np.concatenate([bl_a, br_a], axis=1)
    bi_bc, bi_ns, bi_ra, bi_st = build_broadleaf_pbr_clean(
        bi_rgb, bi_a, albedo_gain=0.86, sat_boost=1.04,
        normal_strength=1.9, sss_range=(0.28, 0.90), rough_range=(0.38, 0.62)
    )
    assert_no_bad_maps("BirchLeaf", bi_bc, bi_ns, bi_ra)
    base.save_set(OUT_DIR, "T_Single_BirchLeaf", bi_bc, bi_ns, bi_ra, bi_st)
    sheet_entries.append(("BirchLeaf_DualGrain", bi_bc, bi_ns, bi_ra))

    # 7. Weeping Willow — 1024x1024 photo-grain dual-variant lanceolate willow
    wl_rgb, wl_a = make_photo_textured_willow_leaf(512, 1024, young=False)
    wr_rgb, wr_a = make_photo_textured_willow_leaf(512, 1024, young=True)
    wi_rgb = np.concatenate([wl_rgb, wr_rgb], axis=1)
    wi_a = np.concatenate([wl_a, wr_a], axis=1)
    wi_bc, wi_ns, wi_ra, wi_st = build_broadleaf_pbr_clean(
        wi_rgb, wi_a, albedo_gain=0.86, sat_boost=1.04,
        normal_strength=1.7, sss_range=(0.30, 0.88), rough_range=(0.40, 0.64)
    )
    assert_no_bad_maps("WillowLeaf", wi_bc, wi_ns, wi_ra)
    base.save_set(OUT_DIR, "T_Single_WillowLeaf", wi_bc, wi_ns, wi_ra, wi_st)
    sheet_entries.append(("WillowLeaf_DualGrain", wi_bc, wi_ns, wi_ra))

    # 8. Ancient Pine Fascicle — 1024x1024 trimmed radiating needle burst
    pf_rgb, pf_a = make_trimmed_pine_fascicle(1024)
    pf_bc, pf_ns, pf_ra, pf_st = build_conifer_pbr(pf_rgb, pf_a, albedo_gain=0.88, sat_boost=1.06, normal_strength=1.7)
    assert_no_bad_maps("PineFascicle", pf_bc, pf_ns, pf_ra)
    base.save_set(OUT_DIR, "T_Single_PineFascicle", pf_bc, pf_ns, pf_ra, pf_st)
    sheet_entries.append(("PineFascicle_Trimmed", pf_bc, pf_ns, pf_ra))

    base.make_contact_sheet(ART / "scratch" / "all_single_leaves_sheet.png", sheet_entries)


if __name__ == "__main__":
    main()
