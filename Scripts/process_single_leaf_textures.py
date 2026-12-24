#!/usr/bin/env python3
"""
Process real shadowless studio macro single-leaf & single-blossom scans into
high-precision 1024x1024 PBR textures for UE 5.9 Nanite3DMicroCluster foliage.

Outputs:
  Resources/Textures/Foliage/T_Single_OakLeaf_{BC_A,NormalSSS,RoughAO}.png
    (dual-variant atlas: Left U=[0..0.5] mature dark oak, Right U=[0.5..1.0] young sunlit oak)
  Resources/Textures/Foliage/T_Single_SakuraBlossom_{BC_A,NormalSSS,RoughAO}.png
    (single centered open 5-petal Yoshino cherry blossom, zero trapped white holes)
  Resources/Textures/Foliage/T_Single_CherryLeaf_{BC_A,NormalSSS,RoughAO}.png
    (single young bronze-green doubly serrated Prunus x yedoensis leaf)

Plus a dark-slate verification contact sheet to visually audit alpha mats, normals & SSS.
"""

from __future__ import annotations

import argparse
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


def gaussian_clamped(arr: np.ndarray, radius: int, passes: int = 2) -> np.ndarray:
    out = arr.astype(np.float32)
    r = max(1, int(round(radius / np.sqrt(passes))))
    for _ in range(passes):
        out = box_blur_clamped(out, r)
    return out


def sobel_normal_from_height(height: np.ndarray, strength: float = 2.0) -> np.ndarray:
    p = np.pad(height.astype(np.float32), ((1, 1), (1, 1)), mode="edge")
    tl, tc, tr = p[:-2, :-2], p[:-2, 1:-1], p[:-2, 2:]
    ml, _,  mr = p[1:-1, :-2], p[1:-1, 1:-1], p[1:-1, 2:]
    bl, bc, br = p[2:, :-2], p[2:, 1:-1], p[2:, 2:]
    gx = (tr + 2.0 * mr + br) - (tl + 2.0 * ml + bl)
    gy = (bl + 2.0 * bc + br) - (tl + 2.0 * tc + tr)
    # DirectX-style green-down normal convention consistent with existing plugin textures
    nx = -gx * strength
    ny = -gy * strength
    nz = np.ones_like(nx)
    inv_len = 1.0 / np.sqrt(nx * nx + ny * ny + nz * nz + 1e-8)
    return np.stack([nx * inv_len * 0.5 + 0.5, ny * inv_len * 0.5 + 0.5, nz * inv_len * 0.5 + 0.5], axis=-1)


def flood_fill_white_bg(rgb_srgb: np.ndarray, lum_thresh: float = 0.945, sat_thresh: float = 0.055, min_c_thresh: float = 0.91, allow_interior_holes: bool = False) -> np.ndarray:
    """Strictly border-connected flood-fill for white/blush petals so zero interior pixels punch out."""
    h, w, _ = rgb_srgb.shape
    max_c = rgb_srgb.max(axis=-1)
    min_c = rgb_srgb.min(axis=-1)
    sat = (max_c - min_c) / np.maximum(1e-4, max_c)
    lum = 0.2126 * rgb_srgb[:, :, 0] + 0.7152 * rgb_srgb[:, :, 1] + 0.0722 * rgb_srgb[:, :, 2]

    is_bg = (lum >= lum_thresh) & (sat <= sat_thresh) & (min_c >= min_c_thresh)
    visited = np.zeros((h, w), dtype=bool)
    q = deque()
    for x in range(w):
        if is_bg[0, x]:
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
        pure_hole = (lum >= 0.968) & (sat <= 0.025) & (min_c >= 0.95)
        bg_mask = bg_mask | pure_hole

    bg_dil = np.asarray(
        Image.fromarray((bg_mask.astype(np.uint8) * 255), "L").filter(ImageFilter.MaxFilter(5)),
        dtype=np.float32,
    ) / 255.0
    near_bg = bg_dil > 0.5
    dist_w = np.sqrt(((1.0 - rgb_srgb) ** 2).mean(axis=-1))
    soft_a = smoothstep(0.022, 0.095, dist_w)
    # Keep pale blush petal edges crisp without eating delicate ivory tips
    alpha = np.where(bg_mask, 0.0, np.where(near_bg, np.clip(soft_a * 1.45, 0.0, 1.0), 1.0))
    # Fill tiny 1-2px enclosed holes strictly inside blossom if requested
    return alpha.astype(np.float32)


def dilate_masked_rgb(arrays: list[np.ndarray], alpha: np.ndarray, passes: int = 24, valid_thresh: float = 0.85) -> list[np.ndarray]:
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
        for arr in outs:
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


def fit_isolated_to_rect(
    src_path: Path,
    dst_w: int,
    dst_h: int,
    anchor_bottom: bool,
    lum_thresh: float,
    sat_thresh: float,
    min_c_thresh: float,
    margin_frac: float = 0.04,
) -> tuple[np.ndarray, np.ndarray]:
    img = Image.open(src_path).convert("RGB")
    rgb_raw = np.asarray(img, dtype=np.float32) / 255.0
    alpha_raw = flood_fill_white_bg(
        rgb_raw,
        lum_thresh=lum_thresh,
        sat_thresh=sat_thresh,
        min_c_thresh=min_c_thresh,
        allow_interior_holes=False,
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
    if anchor_bottom:
        oy = dst_h - int(round(dst_h * 0.025)) - nh
    else:
        oy = (dst_h - nh) // 2
    oy = max(0, min(dst_h - nh, oy))
    canvas_rgb[oy:oy + nh, ox:ox + nw] = np.asarray(crop_rgb, dtype=np.float32) / 255.0
    canvas_a[oy:oy + nh, ox:ox + nw] = np.asarray(crop_a, dtype=np.float32) / 255.0

    # Despill semi-transparent white fringe so cutout borders never glow white
    fringe = (canvas_a > 0.02) & (canvas_a < 0.96)
    if fringe.any():
        a_f = np.maximum(0.32, canvas_a[fringe, None])
        canvas_rgb[fringe] = np.clip((canvas_rgb[fringe] - (1.0 - canvas_a[fringe, None])) / a_f, 0.0, 1.0)
    return canvas_rgb, canvas_a


def build_pbr_maps(
    rgb_srgb: np.ndarray,
    alpha: np.ndarray,
    kind: str,
    albedo_gain: float,
    sat_boost: float,
    normal_strength: float,
    sss_range: tuple[float, float],
    rough_range: tuple[float, float],
) -> tuple[np.ndarray, np.ndarray, np.ndarray, dict]:
    rgb_lin = srgb_to_linear(rgb_srgb)
    if sat_boost != 1.0:
        lum_tmp = (0.2126 * rgb_lin[:, :, 0] + 0.7152 * rgb_lin[:, :, 1] + 0.0722 * rgb_lin[:, :, 2])[:, :, None]
        rgb_lin = np.clip(lum_tmp + (rgb_lin - lum_tmp) * sat_boost, 0.0, 1.0)
    rgb_lin = np.clip(rgb_lin * albedo_gain, 0.0, 1.0)

    r, g, b = rgb_srgb[:, :, 0], rgb_srgb[:, :, 1], rgb_srgb[:, :, 2]
    luma_srgb = 0.2126 * r + 0.7152 * g + 0.0722 * b

    # Foreground-normalized local vein detail (NEVER bleeds #FFFFFF studio background into leaf edges!)
    fg_w = (alpha > 0.70).astype(np.float32)
    def masked_gauss(field: np.ndarray, rad: int) -> np.ndarray:
        num = gaussian_clamped(field * fg_w, radius=rad, passes=2)
        den = np.maximum(1e-4, gaussian_clamped(fg_w, radius=rad, passes=2))
        return num / den

    if kind == "sakura_blossom":
        # Entire flower (petals + throat + stamens) participates in spring blossom phenology role = 1.0
        leaf_mask = np.ones_like(alpha, dtype=np.float32)
        local_detail = np.clip((luma_srgb - masked_gauss(luma_srgb, rad=5)) * 2.1 + 0.5, 0.0, 1.0)
        ao = np.clip(0.84 + 0.16 * smoothstep(0.18, 0.85, luma_srgb), 0.78, 1.0)
        max_c = np.maximum(np.maximum(r, g), b)
        min_c = np.minimum(np.minimum(r, g), b)
        sat = (max_c - min_c) / np.maximum(1e-4, max_c)
        is_anther = (r > 0.65) & (g > 0.45) & (b < 0.35) & (sat > 0.42)
        rough = rough_range[1] - (rough_range[1] - rough_range[0]) * smoothstep(0.30, 0.90, luma_srgb)
        rough = np.where(is_anther, 0.88, rough)
    else:
        h = alpha.shape[0]
        yy = np.linspace(0.0, 1.0, h, dtype=np.float32)[:, None]
        is_petiole = (yy > 0.84) & (r >= g * 0.95) & (luma_srgb < 0.56)
        leaf_mask = np.where(is_petiole, 0.0, 1.0).astype(np.float32)
        leaf_mask = np.clip(gaussian_clamped(leaf_mask, radius=1, passes=1), 0.0, 1.0)
        local_detail = np.clip((luma_srgb - masked_gauss(luma_srgb, rad=6)) * 2.3 + 0.5, 0.0, 1.0)
        ao = np.clip(0.78 + 0.22 * smoothstep(0.12, 0.68, luma_srgb), 0.74, 1.0)
        rough = rough_range[1] - (rough_range[1] - rough_range[0]) * smoothstep(0.18, 0.72, luma_srgb)
        rough = rough * leaf_mask + 0.82 * (1.0 - leaf_mask)

    # Zero silhouette bevel: attenuate vein normal strictly inside eroded interior mask!
    eroded_fg = np.asarray(
        Image.fromarray(((alpha >= 0.98).astype(np.uint8) * 255), "L").filter(ImageFilter.MinFilter(11)),
        dtype=np.float32,
    ) / 255.0
    interior_w = np.clip(eroded_fg, 0.0, 1.0)
    height = 0.5 + (local_detail - 0.5) * interior_w
    normal_rgb = sobel_normal_from_height(height, strength=normal_strength)

    # Real botanical backlit SSS: thinner lamina & petals glow warmly; thick midrib/petiole transmits less!
    sss_lo, sss_hi = sss_range
    if kind == "sakura_blossom":
        sss = sss_lo + (sss_hi - sss_lo) * smoothstep(0.35, 0.92, luma_srgb)
    else:
        vein_thick = smoothstep(0.54, 0.78, local_detail)
        sss = (sss_hi - (sss_hi - sss_lo) * vein_thick) * leaf_mask + 0.04 * (1.0 - leaf_mask)
    sss = np.clip(sss, 0.04, 0.95)
    rough = np.clip(rough, 0.32, 0.92)

    # Dilate Albedo/RoughAO from solid foreground (alpha>=0.86), dilate Normal/SSS from strictly interior mask (zero rainbow edge bleed!)
    rgb_dil, rao_dil = dilate_masked_rgb(
        [
            rgb_lin,
            np.stack([ao, rough, leaf_mask], axis=-1),
        ],
        alpha,
        passes=26,
        valid_thresh=0.86,
    )
    (norm_dil,) = dilate_masked_rgb(
        [np.concatenate([normal_rgb, sss[:, :, None]], axis=-1)],
        eroded_fg,
        passes=28,
        valid_thresh=0.5,
    )

    ones = np.full((alpha.shape[0], alpha.shape[1], 1), 255, dtype=np.uint8)
    bc_a_u8 = np.concatenate([
        np.round(linear_to_srgb(np.clip(rgb_dil, 0.0, 1.0)) * 255.0).astype(np.uint8),
        np.round(np.clip(alpha, 0.0, 1.0) * 255.0).astype(np.uint8)[:, :, None],
    ], axis=-1)
    norm_sss_u8 = np.round(np.clip(norm_dil, 0.0, 1.0) * 255.0).astype(np.uint8)
    rough_ao_u8 = np.concatenate([np.round(np.clip(rao_dil, 0.0, 1.0) * 255.0).astype(np.uint8), ones], axis=-1)

    fg = alpha > 0.5
    mean_lin = rgb_lin[fg].mean(axis=0).tolist() if fg.any() else [0.1, 0.1, 0.1]
    mean_luma = float(0.2126 * mean_lin[0] + 0.7152 * mean_lin[1] + 0.0722 * mean_lin[2])
    # Count trapped zero-alpha holes surrounded inside bounding interior (rough sanity check)
    stats = {
        "cov_pct": float((alpha > 0.35).mean() * 100.0),
        "mean_lin": [round(x, 4) for x in mean_lin],
        "mean_luma": round(mean_luma, 4),
    }
    return bc_a_u8, norm_sss_u8, rough_ao_u8, stats


def save_set(out_dir: Path, prefix: str, bc_a: np.ndarray, norm_sss: np.ndarray, rough_ao: np.ndarray, stats: dict) -> None:
    out_dir.mkdir(parents=True, exist_ok=True)
    Image.fromarray(bc_a, "RGBA").save(out_dir / f"{prefix}_BC_A.png", optimize=True)
    Image.fromarray(norm_sss, "RGBA").save(out_dir / f"{prefix}_NormalSSS.png", optimize=True)
    Image.fromarray(rough_ao, "RGBA").save(out_dir / f"{prefix}_RoughAO.png", optimize=True)
    print(f"[SINGLE] {prefix:24s} cov={stats['cov_pct']:5.1f}% mean_lin={stats['mean_lin']} luma={stats['mean_luma']:.4f}")


def count_interior_holes(alpha: np.ndarray) -> int:
    """Count strictly enclosed zero-alpha pixels inside the flower/leaf silhouette."""
    h, w = alpha.shape
    bg = alpha < 0.25
    ext = np.zeros((h, w), dtype=bool)
    q = deque()
    for x in range(w):
        if bg[0, x]:
            ext[0, x] = True
            q.append((0, x))
        if bg[h - 1, x] and not ext[h - 1, x]:
            ext[h - 1, x] = True
            q.append((h - 1, x))
    for y in range(h):
        if bg[y, 0] and not ext[y, 0]:
            ext[y, 0] = True
            q.append((y, 0))
        if bg[y, w - 1] and not ext[y, w - 1]:
            ext[y, w - 1] = True
            q.append((y, w - 1))
    while q:
        cy, cx = q.popleft()
        if cy > 0 and not ext[cy - 1, cx] and bg[cy - 1, cx]:
            ext[cy - 1, cx] = True
            q.append((cy - 1, cx))
        if cy + 1 < h and not ext[cy + 1, cx] and bg[cy + 1, cx]:
            ext[cy + 1, cx] = True
            q.append((cy + 1, cx))
        if cx > 0 and not ext[cy, cx - 1] and bg[cy, cx - 1]:
            ext[cy, cx - 1] = True
            q.append((cy, cx - 1))
        if cx + 1 < w and not ext[cy, cx + 1] and bg[cy, cx + 1]:
            ext[cy, cx + 1] = True
            q.append((cy, cx + 1))
    trapped = bg & (~ext)
    return int(trapped.sum())


def make_contact_sheet(out_path: Path, entries: list[tuple[str, np.ndarray, np.ndarray, np.ndarray]]) -> None:
    tile = 384
    cols = 4
    rows = len(entries)
    sheet = Image.new("RGB", (tile * cols, tile * rows), (24, 30, 38))
    draw = ImageDraw.Draw(sheet)
    for r, (label, bc_a, norm_sss, rough_ao) in enumerate(entries):
        y = r * tile
        # Tile 0: Alpha composited on dark slate sky-blue background (spots white halos or holes immediately!)
        rgba = bc_a.astype(np.float32) / 255.0
        bg_col = np.array([0.12, 0.22, 0.34], dtype=np.float32)
        comp = rgba[:, :, :3] * rgba[:, :, 3:4] + bg_col * (1.0 - rgba[:, :, 3:4])
        t0 = Image.fromarray(np.round(np.clip(comp, 0.0, 1.0) * 255.0).astype(np.uint8), "RGB").resize((tile, tile), Image.Resampling.LANCZOS)
        t1 = Image.fromarray(norm_sss[:, :, :3], "RGB").resize((tile, tile), Image.Resampling.LANCZOS)
        t2 = Image.fromarray(np.repeat(norm_sss[:, :, 3:4], 3, axis=-1), "RGB").resize((tile, tile), Image.Resampling.LANCZOS)
        t3 = Image.fromarray(rough_ao[:, :, :3], "RGB").resize((tile, tile), Image.Resampling.LANCZOS)
        for c, im in enumerate((t0, t1, t2, t3)):
            sheet.paste(im, (c * tile, y))
        draw.text((8, y + 8), f"{label} | Cutout(DarkSky) | Normal | SSS | RoughAO", fill=(255, 240, 180))
    out_path.parent.mkdir(parents=True, exist_ok=True)
    sheet.save(out_path)
    print(f"[SHEET] Saved contact sheet -> {out_path}")


def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("--oak-mature", required=True)
    ap.add_argument("--oak-young", required=True)
    ap.add_argument("--sakura", required=True)
    ap.add_argument("--cherry-leaf", required=True)
    ap.add_argument("--out-dir", default="Resources/Textures/Foliage")
    ap.add_argument("--sheet", required=True)
    args = ap.parse_args()

    out_dir = Path(args.out_dir)

    # 1. Dual-variant 1024x1024 English White Oak leaf atlas (Left=Mature dark, Right=Young sunlit)
    oak_l_rgb, oak_l_a = fit_isolated_to_rect(Path(args.oak_mature), 512, 1024, True, 0.92, 0.075, 0.88, margin_frac=0.04)
    oak_r_rgb, oak_r_a = fit_isolated_to_rect(Path(args.oak_young),  512, 1024, True, 0.92, 0.075, 0.88, margin_frac=0.04)
    oak_rgb = np.concatenate([oak_l_rgb, oak_r_rgb], axis=1)
    oak_a = np.concatenate([oak_l_a, oak_r_a], axis=1)
    oak_bc, oak_ns, oak_ra, oak_st = build_pbr_maps(
        oak_rgb, oak_a, "leaf", albedo_gain=0.72, sat_boost=1.06,
        normal_strength=2.1, sss_range=(0.24, 0.88), rough_range=(0.38, 0.62)
    )
    oak_holes = count_interior_holes(oak_a)
    oak_st["holes"] = oak_holes
    print(f"  Oak holes={oak_holes}")
    save_set(out_dir, "T_Single_OakLeaf", oak_bc, oak_ns, oak_ra, oak_st)

    # 2. Single open 5-petal Yoshino Sakura blossom (strict border-only flood-fill preserves white blush petals!)
    sak_rgb, sak_a = fit_isolated_to_rect(Path(args.sakura), 1024, 1024, False, 0.962, 0.036, 0.948, margin_frac=0.04)
    sak_bc, sak_ns, sak_ra, sak_st = build_pbr_maps(
        sak_rgb, sak_a, "sakura_blossom", albedo_gain=0.95, sat_boost=1.18,
        normal_strength=1.55, sss_range=(0.55, 0.94), rough_range=(0.46, 0.66)
    )
    sak_holes = count_interior_holes(sak_a)
    sak_st["holes"] = sak_holes
    print(f"  Sakura holes={sak_holes}")
    save_set(out_dir, "T_Single_SakuraBlossom", sak_bc, sak_ns, sak_ra, sak_st)

    # 3. Single young bronze-green doubly serrated Japanese cherry leaf
    ch_rgb, ch_a = fit_isolated_to_rect(Path(args.cherry_leaf), 1024, 1024, True, 0.935, 0.065, 0.90, margin_frac=0.04)
    ch_bc, ch_ns, ch_ra, ch_st = build_pbr_maps(
        ch_rgb, ch_a, "leaf", albedo_gain=0.94, sat_boost=1.10,
        normal_strength=2.1, sss_range=(0.28, 0.90), rough_range=(0.36, 0.58)
    )
    ch_holes = count_interior_holes(ch_a)
    ch_st["holes"] = ch_holes
    print(f"  CherryLeaf holes={ch_holes}")
    save_set(out_dir, "T_Single_CherryLeaf", ch_bc, ch_ns, ch_ra, ch_st)

    make_contact_sheet(Path(args.sheet), [
        ("Single_OakLeaf_Dual", oak_bc, oak_ns, oak_ra),
        ("Single_SakuraBlossom", sak_bc, sak_ns, sak_ra),
        ("Single_CherryLeaf", ch_bc, ch_ns, ch_ra),
    ])


if __name__ == "__main__":
    main()
