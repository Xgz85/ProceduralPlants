#!/usr/bin/env python3
"""
Convert studio-generated photographic bark & isolated foliage-sprig images into
strictly seamless / alpha-matted 1024x1024 PBR RGBA8 PNG textures for ProceduralFoliageTree.

Outputs:
  Resources/Textures/Bark/T_Bark_<Style>_{Albedo,Normal,ORM}.png
  Resources/Textures/Foliage/T_Sprig_<Style>_{BC_A,NormalSSS,RoughAO}.png
  Plus visual contact sheets to verify seamless tiling and halo-free alpha cutouts.
"""

from __future__ import annotations

import argparse
import json
import os
import sys
from collections import deque
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFilter


def srgb_to_linear(c: np.ndarray) -> np.ndarray:
    c = np.clip(c, 0.0, 1.0)
    return np.where(c <= 0.04045, c / 12.92, np.power((c + 0.055) / 1.055, 2.4))


def linear_to_srgb(c: np.ndarray) -> np.ndarray:
    c = np.clip(c, 0.0, 1.0)
    return np.where(c <= 0.0031308, c * 12.92, 1.055 * np.power(c, 1.0 / 2.4) - 0.055)


def smoothstep(e0: float, e1: float, x: np.ndarray) -> np.ndarray:
    t = np.clip((x - e0) / max(1e-6, e1 - e0), 0.0, 1.0)
    return t * t * (3.0 - 2.0 * t)


def box_blur_periodic(arr: np.ndarray, radius: int) -> np.ndarray:
    """Fast exact periodic separable box blur (supports 2D or 3D HxWxC arrays)."""
    if radius <= 0:
        return arr.copy()
    k = 2 * radius + 1
    out = arr.astype(np.float32)
    # Horizontal pass via cumulative sum on padded wrap
    for axis in (1, 0):
        pad_width = [(0, 0)] * out.ndim
        pad_width[axis] = (radius, radius)
        padded = np.pad(out, pad_width, mode="wrap")
        cs = np.cumsum(padded, axis=axis, dtype=np.float64)
        zeros_shape = list(cs.shape)
        zeros_shape[axis] = 1
        cs = np.concatenate([np.zeros(zeros_shape, dtype=np.float64), cs], axis=axis)
        n = out.shape[axis]
        sl_hi = [slice(None)] * out.ndim
        sl_lo = [slice(None)] * out.ndim
        sl_hi[axis] = slice(k, k + n)
        sl_lo[axis] = slice(0, n)
        out = ((cs[tuple(sl_hi)] - cs[tuple(sl_lo)]) / float(k)).astype(np.float32)
    return out


def box_blur_clamped(arr: np.ndarray, radius: int) -> np.ndarray:
    if radius <= 0:
        return arr.copy()
    k = 2 * radius + 1
    out = arr.astype(np.float32)
    for axis in (1, 0):
        pad_width = [(0, 0)] * out.ndim
        pad_width[axis] = (radius, radius)
        padded = np.pad(out, pad_width, mode="edge")
        cs = np.cumsum(padded, axis=axis, dtype=np.float64)
        zeros_shape = list(cs.shape)
        zeros_shape[axis] = 1
        cs = np.concatenate([np.zeros(zeros_shape, dtype=np.float64), cs], axis=axis)
        n = out.shape[axis]
        sl_hi = [slice(None)] * out.ndim
        sl_lo = [slice(None)] * out.ndim
        sl_hi[axis] = slice(k, k + n)
        sl_lo[axis] = slice(0, n)
        out = ((cs[tuple(sl_hi)] - cs[tuple(sl_lo)]) / float(k)).astype(np.float32)
    return out


def gaussian_periodic(arr: np.ndarray, radius: int, passes: int = 3) -> np.ndarray:
    out = arr.astype(np.float32)
    r = max(1, int(round(radius / np.sqrt(passes))))
    for _ in range(passes):
        out = box_blur_periodic(out, r)
    return out


def gaussian_clamped(arr: np.ndarray, radius: int, passes: int = 3) -> np.ndarray:
    out = arr.astype(np.float32)
    r = max(1, int(round(radius / np.sqrt(passes))))
    for _ in range(passes):
        out = box_blur_clamped(out, r)
    return out


def crop_square_resize(img: Image.Image, size: int = 1024, trim_frac: float = 0.0) -> Image.Image:
    w, h = img.size
    side = min(w, h)
    if trim_frac > 0.0:
        side = int(round(side * (1.0 - 2.0 * trim_frac)))
    left = (w - side) // 2
    top = (h - side) // 2
    cropped = img.crop((left, top, left + side, top + side))
    return cropped.resize((size, size), Image.Resampling.LANCZOS)


def make_seamless_variance_preserving(rgb_lin: np.ndarray, blend_width: float = 0.16) -> np.ndarray:
    """
    Create strictly periodic tileable texture via cosine diamond cross-blend with a 50% rolled copy
    plus variance preservation so transition zone never loses crisp bark sharpness.
    """
    h, w, _ = rgb_lin.shape
    rolled = np.roll(np.roll(rgb_lin, h // 2, axis=0), w // 2, axis=1)

    # Distance from nearest image border [0..0.5]
    uy = np.minimum(np.linspace(0.0, 1.0, h, endpoint=False), 1.0 - np.linspace(0.0, 1.0, h, endpoint=False))
    ux = np.minimum(np.linspace(0.0, 1.0, w, endpoint=False), 1.0 - np.linspace(0.0, 1.0, w, endpoint=False))
    wx = smoothstep(0.0, blend_width, ux)[None, :]
    wy = smoothstep(0.0, blend_width, uy)[:, None]
    w_orig = (wx * wy)[:, :, None]

    mean = rgb_lin.mean(axis=(0, 1), keepdims=True)
    # Variance-preserving linear combination around mean
    denom = np.sqrt(np.maximum(1e-4, w_orig * w_orig + (1.0 - w_orig) * (1.0 - w_orig)))
    blended = mean + ((rgb_lin - mean) * w_orig + (rolled - mean) * (1.0 - w_orig)) / denom
    # Softly clamp extreme variance spikes at corners
    return np.clip(blended, 0.0, 1.0).astype(np.float32)


def sobel_normal_from_height(height: np.ndarray, strength: float, periodic: bool = True) -> np.ndarray:
    mode = "wrap" if periodic else "edge"
    hp = np.pad(height.astype(np.float32), ((1, 1), (1, 1)), mode=mode)
    h00, h10, h20 = hp[:-2, :-2], hp[:-2, 1:-1], hp[:-2, 2:]
    h01, h21 = hp[1:-1, :-2], hp[1:-1, 2:]
    h02, h12, h22 = hp[2:, :-2], hp[2:, 1:-1], hp[2:, 2:]

    # UE / DirectX tangent space: +X = +U (right), +Y = +V (down), +Z = out
    dx = (h20 + 2.0 * h21 + h22) - (h00 + 2.0 * h01 + h02)
    dy = (h02 + 2.0 * h12 + h22) - (h00 + 2.0 * h10 + h20)

    nx = -dx * strength
    ny = -dy * strength
    nz = np.ones_like(nx)
    inv_len = 1.0 / np.maximum(1e-6, np.sqrt(nx * nx + ny * ny + nz * nz))
    return np.stack([nx * inv_len * 0.5 + 0.5, ny * inv_len * 0.5 + 0.5, nz * inv_len * 0.5 + 0.5], axis=-1)


def process_bark(src_path: Path, style_name: str, out_dir: Path, cfg: dict, res: int = 1024) -> dict:
    img = Image.open(src_path).convert("RGB")
    img = crop_square_resize(img, res, trim_frac=cfg.get("trim", 0.02))
    rgb_srgb = np.asarray(img, dtype=np.float32) / 255.0
    rgb_lin = srgb_to_linear(rgb_srgb)

    # 1. Gentle periodic de-lighting (remove macro illumination gradient without killing bark colors)
    macro = gaussian_periodic(rgb_lin, radius=res // 8, passes=2)
    target_mean = rgb_lin.mean(axis=(0, 1), keepdims=True)
    delit = rgb_lin - (macro - target_mean) * cfg.get("delight", 0.65)
    delit = np.clip(delit, 0.0, 1.0)

    # 2. Variance-preserving seamless toroidal tiling
    seamless = make_seamless_variance_preserving(delit, blend_width=cfg.get("blend_width", 0.16))

    # Mild exposure/saturation calibration so photographic bark looks natural in UE5 Lumen sunlight
    gain = float(cfg.get("albedo_gain", 1.0))
    seamless = np.clip(seamless * gain, 0.0, 1.0)

    # 3. Multi-scale height field from linear luminance (crevices dark -> low, ridges bright -> high)
    luma = 0.2126 * seamless[:, :, 0] + 0.7152 * seamless[:, :, 1] + 0.0722 * seamless[:, :, 2]
    # Invert slightly if birch has dark thin lenticels sitting lower than white papery bark (already works!)
    lo, hi = np.percentile(luma, [2.0, 98.0])
    h_norm = np.clip((luma - lo) / max(1e-4, hi - lo), 0.0, 1.0)
    h_smooth = gaussian_periodic(h_norm, radius=3, passes=2)
    h_macro = gaussian_periodic(h_norm, radius=14, passes=2)
    height = np.clip(h_norm * 0.42 + h_smooth * 0.36 + h_macro * 0.22, 0.0, 1.0)

    # 4. Crisp periodic Sobel normal map
    norm_strength = float(cfg.get("normal_strength", 4.2))
    normal_rgb = sobel_normal_from_height(height, strength=norm_strength, periodic=True)

    # 5. Balanced ORM: R = CavityAO (never crushed black), G = Roughness, B = Height/Ridge
    cavity = np.clip(height - h_macro + 0.5, 0.0, 1.0)
    ao = np.clip(0.54 + 0.46 * (0.65 * height + 0.35 * cavity), 0.48, 1.0)
    rough_lo, rough_hi = cfg.get("rough_range", (0.76, 0.95))
    rough = rough_hi - (rough_hi - rough_lo) * smoothstep(0.15, 0.85, height)
    # Add fine micro-roughness grain
    rough = np.clip(rough + (h_norm - h_smooth) * 0.08, 0.45, 0.98)

    out_dir.mkdir(parents=True, exist_ok=True)
    alpha_full = np.full((res, res, 1), 255, dtype=np.uint8)

    albedo_u8 = np.concatenate([np.round(linear_to_srgb(seamless) * 255.0).astype(np.uint8), alpha_full], axis=-1)
    normal_u8 = np.concatenate([np.round(np.clip(normal_rgb, 0.0, 1.0) * 255.0).astype(np.uint8), alpha_full], axis=-1)
    orm_u8 = np.concatenate([
        np.round(ao * 255.0).astype(np.uint8)[:, :, None],
        np.round(rough * 255.0).astype(np.uint8)[:, :, None],
        np.round(height * 255.0).astype(np.uint8)[:, :, None],
        alpha_full,
    ], axis=-1)

    p_alb = out_dir / f"T_Bark_{style_name}_Albedo.png"
    p_nrm = out_dir / f"T_Bark_{style_name}_Normal.png"
    p_orm = out_dir / f"T_Bark_{style_name}_ORM.png"
    Image.fromarray(albedo_u8, "RGBA").save(p_alb, optimize=True)
    Image.fromarray(normal_u8, "RGBA").save(p_nrm, optimize=True)
    Image.fromarray(orm_u8, "RGBA").save(p_orm, optimize=True)

    mean_lin = seamless.mean(axis=(0, 1)).tolist()
    print(f"[BARK] {style_name:18s} -> mean_lin=({mean_lin[0]:.3f}, {mean_lin[1]:.3f}, {mean_lin[2]:.3f}) saved 3 maps")
    return {"style": style_name, "mean_lin": mean_lin, "albedo": p_alb}


def extract_white_bg_alpha(rgb_srgb: np.ndarray, bg_thresh: float = 0.88, soft_band: float = 0.14) -> np.ndarray:
    """
    Flood-fill background mask from image borders so bright white highlights INSIDE petals (e.g. Sakura!)
    are preserved solid while white background (including enclosed gaps in pine needles) keys out cleanly!
    """
    h, w, _ = rgb_srgb.shape
    max_c = rgb_srgb.max(axis=-1)
    min_c = rgb_srgb.min(axis=-1)
    sat = (max_c - min_c) / np.maximum(1e-4, max_c)
    lum = 0.2126 * rgb_srgb[:, :, 0] + 0.7152 * rgb_srgb[:, :, 1] + 0.0722 * rgb_srgb[:, :, 2]

    # Candidate neutral bright background pixels
    is_bg_cand = (lum > bg_thresh) & (sat < 0.095)

    # 1. Border-connected flood fill (captures exterior background without touching white flower interiors)
    visited = np.zeros((h, w), dtype=bool)
    q = deque()
    for x in range(w):
        if is_bg_cand[0, x]:
            visited[0, x] = True
            q.append((0, x))
        if is_bg_cand[h - 1, x]:
            visited[h - 1, x] = True
            q.append((h - 1, x))
    for y in range(h):
        if is_bg_cand[y, 0] and not visited[y, 0]:
            visited[y, 0] = True
            q.append((y, 0))
        if is_bg_cand[y, w - 1] and not visited[y, w - 1]:
            visited[y, w - 1] = True
            q.append((y, w - 1))

    while q:
        cy, cx = q.popleft()
        if cy > 0 and not visited[cy - 1, cx] and is_bg_cand[cy - 1, cx]:
            visited[cy - 1, cx] = True
            q.append((cy - 1, cx))
        if cy + 1 < h and not visited[cy + 1, cx] and is_bg_cand[cy + 1, cx]:
            visited[cy + 1, cx] = True
            q.append((cy + 1, cx))
        if cx > 0 and not visited[cy, cx - 1] and is_bg_cand[cy, cx - 1]:
            visited[cy, cx - 1] = True
            q.append((cy, cx - 1))
        if cx + 1 < w and not visited[cy, cx + 1] and is_bg_cand[cy, cx + 1]:
            visited[cy, cx + 1] = True
            q.append((cy, cx + 1))

    # 2. Also key out pure near-white interior gaps (holes between twigs/needles) that are VERY white & neutral
    pure_white_hole = (lum > max(0.955, bg_thresh + 0.06)) & (sat < 0.032) & (min_c > 0.935)
    bg_mask = visited | pure_white_hole

    # 3. Distance to white for smooth antialiased feather on edge band touching bg_mask
    bg_dilated = np.asarray(
        Image.fromarray((bg_mask.astype(np.uint8) * 255), "L").filter(ImageFilter.MaxFilter(5)),
        dtype=np.float32,
    ) / 255.0
    near_bg = bg_dilated > 0.5

    # Per-pixel color distance from pure white (1,1,1)
    dist_white = np.sqrt(((1.0 - rgb_srgb) ** 2).mean(axis=-1))
    soft_alpha = smoothstep(0.035, max(0.06, soft_band), dist_white)

    alpha = np.where(bg_mask, 0.0, np.where(near_bg, np.minimum(1.0, soft_alpha * 1.15), 1.0))
    return alpha.astype(np.float32)


def dilate_masked_rgb(arrays: list[np.ndarray], alpha: np.ndarray, passes: int = 18, valid_thresh: float = 0.82) -> list[np.ndarray]:
    """Fast vectorized multi-pass border dilation from pure interior pixels (eliminates white halos around cutout leaves!)."""
    valid = alpha >= valid_thresh
    outs = [a.copy().astype(np.float32) for a in arrays]
    for _ in range(passes):
        if valid.all():
            break
        v_f = valid.astype(np.float32)
        v_pad = np.pad(v_f, ((1, 1), (1, 1)), mode="edge")
        cnt = np.zeros_like(v_f)
        for dy in (-1, 0, 1):
            for dx in (-1, 0, 1):
                if dx == 0 and dy == 0:
                    continue
                cnt += v_pad[1 + dy:1 + dy + v_f.shape[0], 1 + dx:1 + dx + v_f.shape[1]]
        fillable = (~valid) & (cnt > 0.0)
        if not fillable.any():
            break
        for i, arr in enumerate(outs):
            a_pad = np.pad(arr * v_f[:, :, None], ((1, 1), (1, 1), (0, 0)), mode="edge")
            acc = np.zeros_like(arr)
            for dy in (-1, 0, 1):
                for dx in (-1, 0, 1):
                    if dx == 0 and dy == 0:
                        continue
                    acc += a_pad[1 + dy:1 + dy + v_f.shape[0], 1 + dx:1 + dx + v_f.shape[1], :]
            arr[fillable] = acc[fillable] / cnt[fillable, None]
        valid[fillable] = True
    return outs


def process_sprig(src_path: Path, style_name: str, out_dir: Path, cfg: dict, res: int = 1024) -> dict:
    img = Image.open(src_path).convert("RGB")
    if cfg.get("flip_v", False):
        img = img.transpose(Image.Transpose.FLIP_TOP_BOTTOM)

    rgb_raw = np.asarray(crop_square_resize(img, res, trim_frac=0.0), dtype=np.float32) / 255.0

    # Auto-crop to tight bounding box around non-background foreground while keeping bottom stem anchored!
    alpha_full = extract_white_bg_alpha(rgb_raw, bg_thresh=cfg.get("bg_thresh", 0.87), soft_band=cfg.get("soft_band", 0.14))
    fg_y, fg_x = np.where(alpha_full > 0.45)
    if fg_y.size > 100:
        x0, x1 = int(fg_x.min()), int(fg_x.max())
        y0, y1 = int(fg_y.min()), int(fg_y.max())
        pad_x = int((x1 - x0) * 0.04)
        pad_y = int((y1 - y0) * 0.03)
        x0 = max(0, x0 - pad_x)
        x1 = min(res - 1, x1 + pad_x)
        y0 = max(0, y0 - pad_y)
        y1 = min(res - 1, y1 + int(res * 0.015))
        bw, bh = x1 - x0 + 1, y1 - y0 + 1
        # Place foreground centered horizontally and anchored cleanly near bottom (V=0.97)
        target_side = max(bw, bh)
        scale = (res * 0.94) / max(1.0, float(target_side))
        nw = max(1, min(res, int(round(bw * scale))))
        nh = max(1, min(res, int(round(bh * scale))))
        canvas_rgb = np.ones((res, res, 3), dtype=np.float32)
        canvas_a = np.zeros((res, res), dtype=np.float32)
        crop_rgb = Image.fromarray(np.round(rgb_raw[y0:y1 + 1, x0:x1 + 1] * 255.0).astype(np.uint8), "RGB").resize((nw, nh), Image.Resampling.LANCZOS)
        crop_a = Image.fromarray(np.round(alpha_full[y0:y1 + 1, x0:x1 + 1] * 255.0).astype(np.uint8), "L").resize((nw, nh), Image.Resampling.LANCZOS)
        ox = (res - nw) // 2
        oy = res - int(res * 0.025) - nh
        oy = max(0, min(res - nh, oy))
        canvas_rgb[oy:oy + nh, ox:ox + nw] = np.asarray(crop_rgb, dtype=np.float32) / 255.0
        canvas_a[oy:oy + nh, ox:ox + nw] = np.asarray(crop_a, dtype=np.float32) / 255.0
        rgb_srgb = canvas_rgb
        alpha = canvas_a
    else:
        rgb_srgb = rgb_raw
        alpha = alpha_full

    # Aggressive white background despill on semi-transparent boundary pixels (eliminates white halos around cutout leaves!)
    fringe = (alpha > 0.02) & (alpha < 0.96)
    if fringe.any():
        a_f = np.maximum(0.35, alpha[fringe, None])
        unmixed = np.clip((rgb_srgb[fringe] - (1.0 - alpha[fringe, None])) / a_f, 0.0, 1.0)
        rgb_srgb[fringe] = unmixed

    rgb_lin = srgb_to_linear(rgb_srgb)

    # Gentle chlorophyll saturation calibration + exposure gain (prevents pale sage wash under bright ACES sunlight!)
    gain = float(cfg.get("albedo_gain", 1.0))
    sat_boost = float(cfg.get("sat_boost", 1.0))
    if sat_boost != 1.0:
        lum_tmp = (0.2126 * rgb_lin[:, :, 0] + 0.7152 * rgb_lin[:, :, 1] + 0.0722 * rgb_lin[:, :, 2])[:, :, None]
        rgb_lin = np.clip(lum_tmp + (rgb_lin - lum_tmp) * sat_boost, 0.0, 1.0)
    rgb_lin = np.clip(rgb_lin * gain, 0.0, 1.0)

    # Classify woody twig vs leaf/needle/petal (so autumn & spring seasonal shifts keep twigs brown bark!)
    r, g, b = rgb_srgb[:, :, 0], rgb_srgb[:, :, 1], rgb_srgb[:, :, 2]
    max_c = np.maximum(np.maximum(r, g), b)
    min_c = np.minimum(np.minimum(r, g), b)
    sat = (max_c - min_c) / np.maximum(1e-4, max_c)
    lum_lin = 0.2126 * rgb_lin[:, :, 0] + 0.7152 * rgb_lin[:, :, 1] + 0.0722 * rgb_lin[:, :, 2]

    kind = cfg.get("kind", "green")
    if kind == "sakura":
        # Pink/white petals and tender green leaves = foliage/blossom; dark brown mahogany twigs = stem (0)
        is_bright_petal = (max_c > 0.56)
        is_green_leaf = (g > r * 1.05) & (g > b * 1.05)
        leaf_mask = np.where(is_bright_petal | is_green_leaf, 1.0, 0.0).astype(np.float32)
    elif kind == "maple_red":
        # Rich crimson/scarlet maple leaves (high red saturation) vs dark brown woody twig (low sat & dark)
        is_crimson = (r > g * 1.28) & (r > 0.16) & (sat > 0.24)
        leaf_mask = smoothstep(0.0, 1.0, np.where(is_crimson, 1.0, 0.0)).astype(np.float32)
    else:
        # Green foliage/needles vs dark brownish woody stems
        green_excess = g - 0.5 * (r + b)
        # Keep leaves even in dark shadows if green channel dominates
        is_woody = (r > g * 1.04) & (g > b * 0.90) & (max_c < 0.58)
        leaf_mask = np.where(is_woody | ((green_excess < 0.015) & (lum_lin < 0.06)), 0.0, 1.0).astype(np.float32)

    # Smooth leaf_mask slightly inside foreground
    leaf_mask = np.clip(gaussian_clamped(leaf_mask, radius=1, passes=1), 0.0, 1.0)

    # Compute clean botanical vein relief normal strictly inside opaque foreground (zero alpha-edge plastic bevel rim!)
    luma_srgb = 0.2126 * r + 0.7152 * g + 0.0722 * b
    local_detail = np.clip((luma_srgb - gaussian_clamped(luma_srgb, radius=7, passes=2)) * 1.85 + 0.5, 0.0, 1.0)
    # Soften detail right at alpha borders so Sobel never produces a neon outline halo
    interior_w = smoothstep(0.65, 0.96, alpha)
    height = 0.5 + (local_detail - 0.5) * interior_w
    normal_rgb = sobel_normal_from_height(height, strength=float(cfg.get("normal_strength", 2.1)), periodic=False)

    # Calibrated SSS thickness: thin petals/leaves high, thicker needles moderate, woody twigs near-zero
    sss_lo, sss_hi = cfg.get("sss_range", (0.50, 0.88))
    # Brighter/thinner leaf parts transmit more light
    sss = (sss_lo + (sss_hi - sss_lo) * smoothstep(0.05, 0.75, luma_srgb)) * leaf_mask + 0.05 * (1.0 - leaf_mask)
    sss = np.clip(sss, 0.04, 0.95)

    # Leaf Self-AO: natural depth occlusion in shadowed inner cluster regions
    ao_blur = gaussian_clamped(alpha * np.clip(0.3 + 0.7 * luma_srgb, 0.0, 1.0), radius=26, passes=2)
    ao = np.clip(0.56 + 0.44 * np.clip(ao_blur * 1.45, 0.0, 1.0), 0.52, 1.0)

    # Natural matte-waxy botanical roughness (stops giant bright white specular card glare!)
    r_lo, r_hi = cfg.get("rough_range", (0.54, 0.76))
    rough = r_hi - (r_hi - r_lo) * smoothstep(0.15, 0.85, luma_srgb)
    rough = rough * leaf_mask + 0.88 * (1.0 - leaf_mask)
    rough = np.clip(rough, 0.42, 0.95)

    # Dilate all RGB/normal/roughness channels cleanly from pure interior pixels (alpha >= 0.84) into fringes & transparent border!
    rgb_dil, norm_dil, rao_dil = dilate_masked_rgb(
        [
            rgb_lin,
            np.concatenate([normal_rgb, sss[:, :, None]], axis=-1),
            np.stack([ao, rough, leaf_mask], axis=-1),
        ],
        alpha,
        passes=22,
        valid_thresh=0.84,
    )

    # Separate normal RGB & SSS alpha so we pack accurately
    alpha_full = np.full((res, res, 1), 255, dtype=np.uint8)
    bc_a_u8 = np.concatenate([
        np.round(linear_to_srgb(np.clip(rgb_dil, 0.0, 1.0)) * 255.0).astype(np.uint8),
        np.round(np.clip(alpha, 0.0, 1.0) * 255.0).astype(np.uint8)[:, :, None],
    ], axis=-1)
    norm_sss_u8 = np.round(np.clip(norm_dil, 0.0, 1.0) * 255.0).astype(np.uint8)
    rough_ao_u8 = np.concatenate([np.round(np.clip(rao_dil, 0.0, 1.0) * 255.0).astype(np.uint8), alpha_full], axis=-1)

    out_dir.mkdir(parents=True, exist_ok=True)
    p_bc = out_dir / f"T_Sprig_{style_name}_BC_A.png"
    p_ns = out_dir / f"T_Sprig_{style_name}_NormalSSS.png"
    p_ra = out_dir / f"T_Sprig_{style_name}_RoughAO.png"
    Image.fromarray(bc_a_u8, "RGBA").save(p_bc, optimize=True)
    Image.fromarray(norm_sss_u8, "RGBA").save(p_ns, optimize=True)
    Image.fromarray(rough_ao_u8, "RGBA").save(p_ra, optimize=True)

    # Measure average linear leaf-only RGB/luma for hue-preserving seasonal shader math
    leaf_pixels = (alpha > 0.5) & (leaf_mask > 0.5)
    if leaf_pixels.any():
        avg_rgb = rgb_lin[leaf_pixels].mean(axis=0).tolist()
        avg_luma = float(0.2126 * avg_rgb[0] + 0.7152 * avg_rgb[1] + 0.0722 * avg_rgb[2])
    else:
        avg_rgb = [0.1, 0.15, 0.06]
        avg_luma = 0.13
    cov_pct = float((alpha > 0.35).mean() * 100.0)
    print(f"[SPRIG] {style_name:18s} -> coverage={cov_pct:4.1f}% avg_leaf_lin=({avg_rgb[0]:.3f}, {avg_rgb[1]:.3f}, {avg_rgb[2]:.3f}) luma={avg_luma:.3f}")
    return {"style": style_name, "avg_leaf_lin": avg_rgb, "avg_leaf_luma": avg_luma, "coverage_pct": cov_pct, "bc_a": p_bc}


def build_bark_contact_sheet(results: list[dict], out_path: Path):
    tile = 224
    cols = 5
    rows = (len(results) + cols - 1) // cols
    sheet = Image.new("RGB", (cols * tile * 2, rows * tile * 2), (24, 24, 24))
    draw = ImageDraw.Draw(sheet)
    for i, r in enumerate(results):
        im = Image.open(r["albedo"]).convert("RGB").resize((tile, tile), Image.Resampling.LANCZOS)
        gx = (i % cols) * tile * 2
        gy = (i // cols) * tile * 2
        # Tile 2x2 to visually prove seamless periodic wrap!
        for dy in (0, tile):
            for dx in (0, tile):
                sheet.paste(im, (gx + dx, gy + dy))
        draw.rectangle([gx + 4, gy + 4, gx + 190, gy + 28], fill=(0, 0, 0))
        draw.text((gx + 10, gy + 10), r["style"], fill=(255, 255, 255))
    out_path.parent.mkdir(parents=True, exist_ok=True)
    sheet.save(out_path)


def build_sprig_contact_sheet(results: list[dict], out_path: Path):
    tile = 280
    cols = 5
    rows = (len(results) + cols - 1) // cols
    sheet = Image.new("RGB", (cols * tile, rows * tile), (70, 96, 128))
    draw = ImageDraw.Draw(sheet)
    for i, r in enumerate(results):
        gx = (i % cols) * tile
        gy = (i // cols) * tile
        # Checkerboard backing so alpha edges & white halos are immediately visible!
        for cy in range(0, tile, 20):
            for cx in range(0, tile, 20):
                col = (54, 72, 96) if ((cx // 20 + cy // 20) % 2 == 0) else (84, 106, 134)
                draw.rectangle([gx + cx, gy + cy, gx + cx + 19, gy + cy + 19], fill=col)
        im = Image.open(r["bc_a"]).convert("RGBA").resize((tile, tile), Image.Resampling.LANCZOS)
        sheet.paste(im, (gx, gy), im)
        draw.rectangle([gx + 4, gy + 4, gx + 195, gy + 28], fill=(0, 0, 0))
        draw.text((gx + 10, gy + 10), f"{r['style']} ({r['coverage_pct']:.0f}%)", fill=(255, 255, 255))
    out_path.parent.mkdir(parents=True, exist_ok=True)
    sheet.save(out_path)


BARK_CONFIGS = {
    "FissuredBroadleaf": {"normal_strength": 4.8, "rough_range": (0.78, 0.96), "albedo_gain": 1.05, "delight": 0.65},
    "PlatedConifer":     {"normal_strength": 4.6, "rough_range": (0.76, 0.95), "albedo_gain": 1.05, "delight": 0.65},
    "PeelingBirch":      {"normal_strength": 2.6, "rough_range": (0.58, 0.88), "albedo_gain": 0.92, "delight": 0.50},
    "FibrousAncient":    {"normal_strength": 4.4, "rough_range": (0.76, 0.94), "albedo_gain": 1.05, "delight": 0.65},
    "CherryLenticel":    {"normal_strength": 3.0, "rough_range": (0.52, 0.78), "albedo_gain": 1.05, "delight": 0.60},
    "SmoothMaple":       {"normal_strength": 3.0, "rough_range": (0.64, 0.84), "albedo_gain": 1.02, "delight": 0.60},
    "ScalySpruce":       {"normal_strength": 4.6, "rough_range": (0.78, 0.95), "albedo_gain": 1.08, "delight": 0.65},
    "RopeyWillow":       {"normal_strength": 4.8, "rough_range": (0.80, 0.96), "albedo_gain": 1.05, "delight": 0.65},
    "WeatheredDeadwood":  {"normal_strength": 4.6, "rough_range": (0.76, 0.95), "albedo_gain": 0.96, "delight": 0.60},
    "GinkgoRidged":       {"normal_strength": 4.8, "rough_range": (0.78, 0.96), "albedo_gain": 1.00, "delight": 0.55},
    "CypressShreddy":     {"normal_strength": 4.2, "rough_range": (0.76, 0.95), "albedo_gain": 1.02, "delight": 0.55},
    "AcaciaCracked":      {"normal_strength": 5.0, "rough_range": (0.80, 0.96), "albedo_gain": 1.06, "delight": 0.55},
    "PalmRinged":         {"normal_strength": 4.0, "rough_range": (0.72, 0.92), "albedo_gain": 0.96, "delight": 0.45},
    "BaobabSmoothBottle": {"normal_strength": 2.4, "rough_range": (0.64, 0.84), "albedo_gain": 0.96, "delight": 0.45},
    "RedwoodCinnamon":    {"normal_strength": 5.0, "rough_range": (0.78, 0.96), "albedo_gain": 1.04, "delight": 0.55},
}

SPRIG_CONFIGS = {
    "OakLobed":           {"kind": "green",     "bg_thresh": 0.87, "soft_band": 0.14, "rough_range": (0.56, 0.76), "sss_range": (0.48, 0.82), "albedo_gain": 0.72, "sat_boost": 1.28},
    "MaplePalmate":       {"kind": "maple_red", "bg_thresh": 0.87, "soft_band": 0.15, "rough_range": (0.54, 0.74), "sss_range": (0.54, 0.88), "albedo_gain": 0.96, "sat_boost": 1.06},
    "PineNeedleFan":      {"kind": "green",     "bg_thresh": 0.85, "soft_band": 0.18, "rough_range": (0.58, 0.80), "sss_range": (0.34, 0.62), "albedo_gain": 0.88, "sat_boost": 1.26},
    "SpruceNeedleSpray":  {"kind": "green",     "bg_thresh": 0.85, "soft_band": 0.18, "rough_range": (0.58, 0.80), "sss_range": (0.30, 0.56), "albedo_gain": 0.46, "sat_boost": 1.38},
    "WillowHangingFrond": {"kind": "green",     "bg_thresh": 0.86, "soft_band": 0.16, "rough_range": (0.54, 0.76), "sss_range": (0.52, 0.86), "albedo_gain": 0.92, "sat_boost": 1.22, "flip_v": True},
    "BirchSerrated":      {"kind": "green",     "bg_thresh": 0.86, "soft_band": 0.15, "rough_range": (0.52, 0.74), "sss_range": (0.54, 0.88), "albedo_gain": 0.92, "sat_boost": 1.16},
    "BanyanLaurel":       {"kind": "green",     "bg_thresh": 0.87, "soft_band": 0.14, "rough_range": (0.48, 0.68), "sss_range": (0.42, 0.72), "albedo_gain": 0.96, "sat_boost": 1.14},
    "SakuraBlossom":      {"kind": "sakura",    "bg_thresh": 0.90, "soft_band": 0.10, "rough_range": (0.58, 0.78), "sss_range": (0.60, 0.90), "albedo_gain": 0.86, "sat_boost": 1.12},
    "GinkgoFan":          {"kind": "green",     "bg_thresh": 0.86, "soft_band": 0.15, "rough_range": (0.52, 0.74), "sss_range": (0.58, 0.90), "albedo_gain": 0.92, "sat_boost": 1.24},
    "CypressScale":       {"kind": "green",     "bg_thresh": 0.85, "soft_band": 0.18, "rough_range": (0.58, 0.80), "sss_range": (0.30, 0.56), "albedo_gain": 0.86, "sat_boost": 1.28},
    "AcaciaBipinnate":    {"kind": "green",     "bg_thresh": 0.86, "soft_band": 0.16, "rough_range": (0.54, 0.76), "sss_range": (0.48, 0.80), "albedo_gain": 0.92, "sat_boost": 1.20},
    "PalmFrond":          {"kind": "green",     "bg_thresh": 0.86, "soft_band": 0.16, "rough_range": (0.46, 0.68), "sss_range": (0.46, 0.78), "albedo_gain": 0.94, "sat_boost": 1.22},
    "BaobabCompound":     {"kind": "green",     "bg_thresh": 0.86, "soft_band": 0.15, "rough_range": (0.50, 0.70), "sss_range": (0.46, 0.78), "albedo_gain": 0.94, "sat_boost": 1.18},
    "RedwoodFlat":        {"kind": "green",     "bg_thresh": 0.85, "soft_band": 0.18, "rough_range": (0.58, 0.78), "sss_range": (0.34, 0.62), "albedo_gain": 0.88, "sat_boost": 1.28},
}


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--manifest", required=True, help="JSON mapping bark/sprig style names to source PNG paths")
    parser.add_argument("--out-root", required=True, help="Plugin Resources/Textures directory")
    parser.add_argument("--preview-dir", default="", help="Optional dir for contact sheets")
    parser.add_argument("--res", type=int, default=1024)
    args = parser.parse_args()

    with open(args.manifest, "r", encoding="utf-8") as f:
        manifest = json.load(f)

    out_root = Path(args.out_root)
    bark_results = []
    for style, path in manifest.get("bark", {}).items():
        if path and os.path.exists(path):
            bark_results.append(process_bark(Path(path), style, out_root / "Bark", BARK_CONFIGS.get(style, {}), args.res))
        else:
            print(f"[WARN] Missing bark source for {style}: {path}", file=sys.stderr)

    sprig_results = []
    for style, path in manifest.get("sprig", {}).items():
        if path and os.path.exists(path):
            sprig_results.append(process_sprig(Path(path), style, out_root / "Foliage", SPRIG_CONFIGS.get(style, {}), args.res))
        else:
            print(f"[WARN] Missing sprig source for {style}: {path}", file=sys.stderr)

    if args.preview_dir:
        pdir = Path(args.preview_dir)
        if bark_results:
            build_bark_contact_sheet(bark_results, pdir / "v3_bark_contact_sheet.png")
        if sprig_results:
            build_sprig_contact_sheet(sprig_results, pdir / "v3_sprig_contact_sheet.png")

    meta_path = out_root / "texture_metadata.json"
    meta = {
        "bark": {r["style"]: {"mean_lin": r["mean_lin"]} for r in bark_results},
        "sprig": {r["style"]: {"avg_leaf_lin": r["avg_leaf_lin"], "avg_leaf_luma": r["avg_leaf_luma"]} for r in sprig_results},
    }
    with open(meta_path, "w", encoding="utf-8") as f:
        json.dump(meta, f, indent=2)
    print(f"Wrote metadata to {meta_path}")


if __name__ == "__main__":
    main()
