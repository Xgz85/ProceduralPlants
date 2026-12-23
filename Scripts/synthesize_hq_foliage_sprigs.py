#!/usr/bin/env python3
"""
High-detail full-color botanical sprig studio painter (pure Python/numpy/PIL).
Used for species sprigs when studio photographs aren't available:
  - Extracts real photographic bark grain from Resources/Textures/Bark/*.png for woody twigs!
  - Extracts real photographic leaf cuticle micro-grain from generated Oak/Spruce sprigs!
  - Renders 2048x2048 -> 1024x1024 isolated on pure white (#FFFFFF) so
    process_botanical_textures.py extracts crisp alpha, veins, normals, SSS, AO, and edge dilation.
"""

from __future__ import annotations

import argparse
import math
import os
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFilter


def load_bark_patch(bark_dir: Path, name: str, size: int = 512) -> np.ndarray:
    p = bark_dir / f"T_Bark_{name}_Albedo.png"
    if p.exists():
        return np.asarray(Image.open(p).convert("RGB").resize((size, size), Image.Resampling.LANCZOS), dtype=np.float32) / 255.0
    # Fallback dark brown bark
    return np.full((size, size, 3), [0.28, 0.20, 0.14], dtype=np.float32)


def extract_oak_leaf_grain(oak_jpg: Path, size: int = 512) -> np.ndarray:
    """Extract seamless high-frequency photographic green leaf lamina texture (zero-mean multiplier around 1.0)."""
    if not oak_jpg.exists():
        rng = np.random.default_rng(7)
        noise = rng.normal(0.0, 0.04, (size, size)).astype(np.float32)
        return np.clip(1.0 + noise, 0.85, 1.15)
    img = Image.open(oak_jpg).convert("RGB")
    arr = np.asarray(img, dtype=np.float32) / 255.0
    h, w, _ = arr.shape
    # Grab a clean leaf-rich crop and compute local luminance detail
    lum = 0.2126 * arr[:, :, 0] + 0.7152 * arr[:, :, 1] + 0.0722 * arr[:, :, 2]
    # Find tiles that are mostly green leaf
    best = None
    best_score = -1.0
    tile = 220
    for y in range(h // 6, h - tile - h // 6, 48):
        for x in range(w // 6, w - tile - w // 6, 48):
            patch = arr[y:y + tile, x:x + tile]
            g_dom = (patch[:, :, 1] - 0.5 * (patch[:, :, 0] + patch[:, :, 2])).mean()
            non_white = (patch.min(axis=-1) < 0.78).mean()
            score = float(g_dom * non_white)
            if non_white > 0.96 and score > best_score:
                best_score = score
                best = lum[y:y + tile, x:x + tile]
    if best is None:
        return np.ones((size, size), dtype=np.float32)
    pil_g = Image.fromarray(np.round(np.clip(best, 0, 1) * 255).astype(np.uint8), "L")
    blur = np.asarray(pil_g.filter(ImageFilter.GaussianBlur(radius=9)), dtype=np.float32) / 255.0
    hp = (best - blur)
    hp_im = Image.fromarray(np.round(np.clip(hp * 2.2 + 0.5, 0, 1) * 255).astype(np.uint8), "L").resize((size, size), Image.Resampling.BICUBIC)
    detail = np.asarray(hp_im, dtype=np.float32) / 255.0 - 0.5
    # Make tileable smoothly
    u = np.minimum(np.linspace(0, 1, size), 1 - np.linspace(0, 1, size))
    wx = np.clip(u / 0.15, 0, 1)[None, :]
    wy = np.clip(u / 0.15, 0, 1)[:, None]
    w2 = wx * wy
    rolled = np.roll(np.roll(detail, size // 2, axis=0), size // 2, axis=1)
    seam = detail * w2 + rolled * (1.0 - w2)
    return np.clip(1.0 + seam * 0.65, 0.76, 1.24).astype(np.float32)


def smoothstep(e0, e1, x: np.ndarray) -> np.ndarray:
    t = np.clip((x - e0) / np.maximum(1e-6, e1 - e0), 0.0, 1.0)
    return t * t * (3.0 - 2.0 * t)


def fbm2(h: int, w: int, seed: int, octaves: int = 4) -> np.ndarray:
    rng = np.random.default_rng(seed)
    out = np.zeros((h, w), dtype=np.float32)
    amp = 0.5
    norm = 0.0
    for o in range(octaves):
        gh = max(4, h // (2 ** (octaves - o + 2)))
        gw = max(4, w // (2 ** (octaves - o + 2)))
        grid = rng.random((gh, gw), dtype=np.float32)
        im = Image.fromarray(np.round(grid * 255).astype(np.uint8), "L").resize((w, h), Image.Resampling.BICUBIC)
        out += amp * (np.asarray(im, dtype=np.float32) / 255.0)
        norm += amp
        amp *= 0.5
    return out / max(1e-5, norm)


class BotanicalCanvas:
    def __init__(self, size: int = 1536):
        self.S = size
        self.rgb = np.ones((size, size, 3), dtype=np.float32)  # Pure white studio backdrop
        self.alpha = np.zeros((size, size), dtype=np.float32)

    def _bbox(self, cx: float, cy: float, r: float):
        x0 = max(0, int(math.floor(cx - r)))
        x1 = min(self.S, int(math.ceil(cx + r)) + 1)
        y0 = max(0, int(math.floor(cy - r)))
        y1 = min(self.S, int(math.ceil(cy + r)) + 1)
        return x0, x1, y0, y1

    def cast_soft_shadow(self, cx: float, cy: float, rx: float, ry: float, strength: float = 0.28):
        """Darken ONLY already-painted foliage/twig pixels underneath (never darken pure white backdrop!)."""
        r = max(rx, ry) * 1.15
        x0, x1, y0, y1 = self._bbox(cx, cy, r)
        if x0 >= x1 or y0 >= y1:
            return
        yy, xx = np.mgrid[y0:y1, x0:x1].astype(np.float32)
        d = np.sqrt(((xx - cx) / max(1.0, rx)) ** 2 + ((yy - cy) / max(1.0, ry)) ** 2)
        mask = np.clip(1.0 - smoothstep(0.15, 1.05, d), 0.0, 1.0)
        a_under = self.alpha[y0:y1, x0:x1]
        shade = 1.0 - strength * mask * a_under
        self.rgb[y0:y1, x0:x1] *= shade[:, :, None]

    def blend_patch(self, x0: int, x1: int, y0: int, y1: int, col: np.ndarray, cov: np.ndarray):
        cov = np.clip(cov, 0.0, 1.0)
        if cov.max() <= 0.002:
            return
        dst = self.rgb[y0:y1, x0:x1]
        self.rgb[y0:y1, x0:x1] = dst * (1.0 - cov[:, :, None]) + col * cov[:, :, None]
        self.alpha[y0:y1, x0:x1] = np.clip(self.alpha[y0:y1, x0:x1] + cov * (1.0 - self.alpha[y0:y1, x0:x1]), 0.0, 1.0)

    def draw_woody_twig(self, pts: list[tuple[float, float]], r_start: float, r_end: float, bark_tex: np.ndarray, tint=(0.90, 0.86, 0.82), seed: int = 1):
        """Draw tapered curved twig textured directly with real photographic bark pixels + cylindrical shading."""
        bt_h, bt_w, _ = bark_tex.shape
        tint_arr = np.asarray(tint, dtype=np.float32)[None, None, :]
        # Subdivide polyline smoothly
        dense = []
        for i in range(len(pts) - 1):
            ax, ay = pts[i]
            bx, by = pts[i + 1]
            dist = math.hypot(bx - ax, by - ay)
            steps = max(4, int(dist / 3.0))
            for k in range(steps):
                t = k / float(steps)
                dense.append((ax + (bx - ax) * t, ay + (by - ay) * t))
        dense.append(pts[-1])

        total = max(1, len(dense) - 1)
        for i in range(len(dense) - 1):
            t0 = i / float(total)
            t1 = (i + 1) / float(total)
            r0 = r_start + (r_end - r_start) * t0
            r1 = r_start + (r_end - r_start) * t1
            ax, ay = dense[i]
            bx, by = dense[i + 1]
            pad = max(r0, r1) + 2.5
            x0 = max(0, int(math.floor(min(ax, bx) - pad)))
            x1 = min(self.S, int(math.ceil(max(ax, bx) + pad)) + 1)
            y0 = max(0, int(math.floor(min(ay, by) - pad)))
            y1 = min(self.S, int(math.ceil(max(ay, by) + pad)) + 1)
            if x0 >= x1 or y0 >= y1:
                continue
            yy, xx = np.mgrid[y0:y1, x0:x1].astype(np.float32)
            abx, aby = bx - ax, by - ay
            len2 = max(1e-4, abx * abx + aby * aby)
            tt = np.clip(((xx - ax) * abx + (yy - ay) * aby) / len2, 0.0, 1.0)
            cx = ax + abx * tt
            cy = ay + aby * tt
            dx = xx - cx
            dy = yy - cy
            d = np.sqrt(dx * dx + dy * dy)
            rr = r0 + (r1 - r0) * tt
            cov = np.clip((rr + 0.8 - d) / 1.6, 0.0, 1.0)
            if cov.max() <= 0.01:
                continue
            inv_l = 1.0 / math.sqrt(len2)
            px, py = -aby * inv_l, abx * inv_l
            side = np.clip((dx * px + dy * py) / np.maximum(0.5, rr), -1.0, 1.0)
            cyl = np.sqrt(np.maximum(0.08, 1.0 - side * side))
            # Wrap photographic bark across circumference & along twig length
            u_b = ((side * 0.5 + 0.5 + (seed * 0.17)) % 1.0 * (bt_w - 1)).astype(np.int32)
            v_b = (((t0 + tt * (t1 - t0)) * 2.2 + (seed * 0.11)) % 1.0 * (bt_h - 1)).astype(np.int32)
            sample = bark_tex[v_b, u_b] * tint_arr
            # Soft studio cylindrical shading (subtle rim brightening + underside shading)
            shade = (0.58 + 0.44 * cyl) * (0.90 + 0.14 * (-side))
            col = np.clip(sample * shade[:, :, None], 0.0, 1.0)
            self.blend_patch(x0, x1, y0, y1, col, cov)

    def draw_leaf_blade(
        self,
        kind: str,
        bx: float,
        by: float,
        angle_rad: float,
        length_px: float,
        width_px: float,
        base_col: tuple[float, float, float],
        tip_col: tuple[float, float, float],
        vein_col: tuple[float, float, float],
        grain_tex: np.ndarray,
        curve: float = 0.0,
        seed: int = 1,
        shadow_strength: float = 0.24,
        sheen: float = 0.10,
    ):
        rng = np.random.default_rng(seed)
        dx, dy = math.cos(angle_rad), math.sin(angle_rad)
        px, py = -dy, dx

        # Soft shadow onto underlying leaves
        cx_s = bx + dx * length_px * 0.50
        cy_s = by + dy * length_px * 0.50
        if shadow_strength > 0.01:
            self.cast_soft_shadow(cx_s, cy_s, max(length_px, width_px) * 0.48, max(length_px, width_px) * 0.48, shadow_strength)

        rad = math.hypot(length_px, width_px) * 0.88 + 12.0
        x0, x1, y0, y1 = self._bbox(cx_s, cy_s, rad)
        if x0 >= x1 or y0 >= y1:
            return
        yy, xx = np.mgrid[y0:y1, x0:x1].astype(np.float32)
        rx = xx - bx
        ry = yy - by
        u = (rx * dx + ry * dy) / max(1.0, length_px)
        v = (rx * px + ry * py) / max(1.0, width_px * 0.5)
        vc = v - curve * np.clip(u, 0.0, 1.0) ** 2
        av = np.abs(vc)

        gt_h, gt_w = grain_tex.shape
        gx = ((xx.astype(np.int32) + seed * 37) % gt_w)
        gy = ((yy.astype(np.int32) + seed * 59) % gt_h)
        grain = grain_tex[gy, gx]

        if kind == "maple":
            # Authentic 7-lobe Japanese Maple (Acer palmatum) delicate palmate fan with deep sinuses & fine teeth!
            mpx = (u - 0.24) * 1.38
            mpy = vc * 1.04
            r = np.sqrt(mpx * mpx + mpy * mpy)
            ang = np.arctan2(mpy, mpx)
            lobe_ang = [0.0, 0.78, -0.78, 1.56, -1.56, 2.22, -2.22]
            lobe_len = [1.06, 0.94, 0.94, 0.74, 0.74, 0.44, 0.44]
            lobe_wid = [0.43, 0.40, 0.40, 0.37, 0.37, 0.34, 0.34]
            max_r = np.full_like(r, 0.24)
            vein = np.zeros_like(r)
            for la, ll, lw in zip(lobe_ang, lobe_len, lobe_wid):
                da = np.abs(ang - la)
                da = np.minimum(da, 2.0 * math.pi - da)
                na = da / lw
                profile = np.power(np.maximum(0.0, 1.0 - na * na), 1.05)
                # Fine double serration along acuminate maple lobes
                teeth = 1.0 + 0.065 * np.sin(r * 44.0 + la * 3.1) * smoothstep(0.24, 0.78, r) * (1.0 - smoothstep(0.84, 0.98, r))
                max_r = np.maximum(max_r, np.where(na < 1.0, ll * profile * teeth, 0.0))
                v_l = (1.0 - smoothstep(0.008, 0.032, da)) * (1.0 - smoothstep(ll * 0.72, ll * 0.95, r))
                sub_coord = r * 12.0 - da * 9.0
                sub_v = (1.0 - smoothstep(0.05, 0.16, np.abs(sub_coord - np.round(sub_coord)))) * np.where(na < 0.72, 1.0, 0.0) * smoothstep(0.22, 0.42, r)
                vein = np.maximum(vein, np.maximum(v_l * 0.78, sub_v * 0.24))
            sdf = max_r - r
            cov = np.clip(sdf * (length_px * 0.38) + 0.5, 0.0, 1.0)
            cov = np.where((r > 1.15) | (mpx < -0.45), 0.0, cov)
            edge_t = np.clip(r / np.maximum(0.05, max_r), 0.0, 1.0)
            grad_t = edge_t
            fold_shade = 1.0 + 0.08 * np.sin(ang * 7.0) * edge_t - 0.14 * (1.0 - smoothstep(0.0, 0.28, r))
        elif kind == "birch":
            # Crisp double-serrated diamond-ovate Silver Birch leaf
            su = np.clip(u, 0.001, 0.999)
            env = np.where(su < 0.34, np.power(su / 0.34, 0.58), np.power((1.0 - su) / 0.66, 0.90))
            teeth = 1.0 + 0.105 * np.abs(np.sin(su * math.pi * 10.5)) * smoothstep(0.14, 0.24, su) * (1.0 - smoothstep(0.86, 0.97, su))
            hw = env * teeth
            sdf = hw - av
            cov = np.clip(sdf * (width_px * 0.45) + 0.5, 0.0, 1.0)
            cov = np.where((u < 0.0) | (u > 1.0), 0.0, cov)
            mid_v = 1.0 - smoothstep(0.0, np.maximum(0.012, 0.042 * (1.0 - su * 0.6)), av)
            lat_c = su * 7.0 - av * 2.0
            lat_v = (1.0 - smoothstep(0.025, 0.11, np.abs(lat_c - np.round(lat_c)))) * smoothstep(0.08, 0.22, su) * (1.0 - smoothstep(0.75, 0.98, av / np.maximum(0.05, hw)))
            vein = np.maximum(mid_v * 0.85, lat_v * 0.38)
            edge_t = np.clip(av / np.maximum(0.05, hw), 0.0, 1.0)
            grad_t = su * 0.65 + edge_t * 0.35
            fold_shade = (0.94 + 0.12 * (vc < 0.0).astype(np.float32)) * (0.97 + 0.04 * np.cos(lat_c * 2.0 * math.pi))
        elif kind == "banyan":
            # Glossy broad elliptic tropical Ficus/Banyan leaf with crisp pale arcuate veins & drip tip
            su = np.clip(u, 0.001, 0.999)
            env = np.power(np.maximum(0.0, np.sin(su * math.pi)), 0.64)
            drip = np.where(su > 0.80, 1.0 - 0.48 * smoothstep(0.80, 0.96, su), 1.0)
            hw = env * drip
            sdf = hw - av
            cov = np.clip(sdf * (width_px * 0.45) + 0.5, 0.0, 1.0)
            cov = np.where((u < 0.0) | (u > 1.0), 0.0, cov)
            mid_v = 1.0 - smoothstep(0.0, 0.052 * (1.0 - su * 0.55) + 0.012, av)
            lat_c = su * 6.5 - av * av * 1.45 - av * 0.95
            lat_v = (1.0 - smoothstep(0.03, 0.13, np.abs(lat_c - np.round(lat_c)))) * smoothstep(0.08, 0.22, su) * (1.0 - smoothstep(0.80, 0.98, av / np.maximum(0.05, hw)))
            vein = np.maximum(mid_v, lat_v * 0.62)
            edge_t = np.clip(av / np.maximum(0.05, hw), 0.0, 1.0)
            grad_t = su * 0.55 + edge_t * 0.45
            # Waxy leaf highlight roll along curved upper lamina
            spec = sheen * np.exp(-((vc + 0.28) ** 2) / 0.16) * (1.0 - smoothstep(0.0, 0.18, su))
            fold_shade = 0.92 + 0.16 * (vc < 0.0).astype(np.float32) + spec - 0.12 * (1.0 - smoothstep(0.0, 0.22, su))
        elif kind == "willow":
            # Graceful long narrow lanceolate willow leaf with pale center midrib
            su = np.clip(u, 0.001, 0.999)
            hw = np.power(np.maximum(0.0, np.sin(su * math.pi)), 0.80) * (1.06 - 0.30 * su)
            sdf = hw - av
            cov = np.clip(sdf * (width_px * 0.50) + 0.5, 0.0, 1.0)
            cov = np.where((u < 0.0) | (u > 1.0), 0.0, cov)
            mid_v = 1.0 - smoothstep(0.0, 0.085 * (1.0 - su * 0.5), av)
            vein = mid_v
            edge_t = np.clip(av / np.maximum(0.05, hw), 0.0, 1.0)
            grad_t = su * 0.72 + edge_t * 0.28
            fold_shade = 0.92 + 0.14 * (1.0 - edge_t) * (0.6 + 0.4 * (vc < 0.0))
        elif kind == "ginkgo":
            # Iconic notched pleated fan leaf (Ginkgo biloba) with radiating dichotomous veins!
            su = np.clip(u, 0.001, 0.999)
            ang = np.arctan2(vc * 0.95, su)
            r = np.sqrt(su * su + (vc * 0.92) ** 2)
            # Fan spans ~±1.02 rad from narrow wedge base; curved wavy upper rim with classic central cleft notch!
            fan_ang = 0.98
            in_wedge = np.abs(ang) < fan_ang
            wave = 0.94 + 0.055 * np.sin(ang * 14.0)
            notch = 0.24 * np.exp(-((ang) ** 2) / (2.0 * 0.085 ** 2))
            max_r = wave - notch
            sdf_r = max_r - r
            sdf_a = (fan_ang - np.abs(ang)) * np.maximum(0.08, r) * 1.15
            sdf = np.minimum(sdf_r, sdf_a)
            cov = np.clip(sdf * (length_px * 0.42) + 0.5, 0.0, 1.0)
            cov = np.where((u < 0.0) | (~in_wedge & (sdf_a < -0.04)), 0.0, cov)
            # Subtle natural radiating dichotomous fan veins (never harsh paper pleats!)
            vein_freq = np.abs(np.sin(ang * 26.0))
            vein = (1.0 - smoothstep(0.04, 0.22, vein_freq)) * smoothstep(0.10, 0.28, r) * 0.16
            edge_t = np.clip(r / np.maximum(0.05, max_r), 0.0, 1.0)
            grad_t = edge_t
            fold_shade = 0.95 + 0.035 * np.sin(ang * 14.0) * edge_t + 0.04 * (vc < 0.0)
        elif kind == "redwood_needle":
            su = np.clip(u, 0.001, 0.999)
            hw = np.power(np.maximum(0.0, np.sin(np.power(su, 0.65) * math.pi)), 0.55) * (1.02 - 0.18 * su)
            sdf = hw - av
            cov = np.clip(sdf * (width_px * 0.55) + 0.5, 0.0, 1.0)
            cov = np.where((u < 0.0) | (u > 1.0), 0.0, cov)
            mid_v = 1.0 - smoothstep(0.0, 0.16, av)
            vein = mid_v * 0.36
            edge_t = np.clip(av / np.maximum(0.05, hw), 0.0, 1.0)
            grad_t = su * 0.72 + edge_t * 0.28
            fold_shade = 0.88 + 0.22 * (1.0 - edge_t) + 0.08 * (vc < 0.0)
        elif kind == "palm_leaflet":
            # Long graceful tapering pinnate coconut palm leaflet with crisp yellow-green central midrib
            su = np.clip(u, 0.001, 0.999)
            hw = np.sin(np.power(su, 0.62) * math.pi) * (1.05 - 0.25 * su)
            sdf = hw - av
            cov = np.clip(sdf * (width_px * 0.52) + 0.5, 0.0, 1.0)
            cov = np.where((u < 0.0) | (u > 1.0), 0.0, cov)
            mid_v = 1.0 - smoothstep(0.0, 0.14, av)
            vein = mid_v * 0.82
            edge_t = np.clip(av / np.maximum(0.05, hw), 0.0, 1.0)
            grad_t = su * 0.68 + edge_t * 0.32
            fold_shade = 0.92 + 0.16 * (vc < 0.0) - 0.10 * edge_t
        elif kind == "acacia_leaflet":
            # Tiny feathery airy oblong bipinnate leaflet
            su = np.clip(u, 0.001, 0.999)
            hw = np.power(np.maximum(0.0, np.sin(su * math.pi)), 0.52)
            sdf = hw - av
            cov = np.clip(sdf * (width_px * 0.52) + 0.5, 0.0, 1.0)
            cov = np.where((u < 0.0) | (u > 1.0), 0.0, cov)
            vein = (1.0 - smoothstep(0.0, 0.22, av)) * 0.32
            edge_t = np.clip(av / np.maximum(0.05, hw), 0.0, 1.0)
            grad_t = su * 0.6 + edge_t * 0.4
            fold_shade = 0.96 + 0.10 * (vc < 0.0)
        elif kind == "cherry_leaf":
            su = np.clip(u, 0.001, 0.999)
            env = np.power(np.maximum(0.0, np.sin(su * math.pi)), 0.78)
            teeth = 1.0 + 0.08 * np.abs(np.sin(su * math.pi * 13.0)) * smoothstep(0.10, 0.88, su)
            hw = env * teeth
            sdf = hw - av
            cov = np.clip(sdf * (width_px * 0.45) + 0.5, 0.0, 1.0)
            cov = np.where((u < 0.0) | (u > 1.0), 0.0, cov)
            mid_v = 1.0 - smoothstep(0.0, 0.055 * (1.0 - su * 0.5), av)
            lat_c = su * 8.0 - av * 2.0
            lat_v = (1.0 - smoothstep(0.04, 0.16, np.abs(lat_c - np.round(lat_c)))) * smoothstep(0.08, 0.24, su)
            vein = np.maximum(mid_v, lat_v * 0.55)
            edge_t = np.clip(av / np.maximum(0.05, hw), 0.0, 1.0)
            grad_t = su * 0.65 + edge_t * 0.35
            fold_shade = 0.94 + 0.14 * (vc < 0.0)
        else:
            return

        if cov.max() <= 0.01:
            return

        b_c = np.asarray(base_col, dtype=np.float32)[None, None, :]
        t_c = np.asarray(tip_col, dtype=np.float32)[None, None, :]
        v_c = np.asarray(vein_col, dtype=np.float32)[None, None, :]
        col = b_c + (t_c - b_c) * grad_t[:, :, None]
        # Blend crisp real photographic cellular texture
        col *= grain[:, :, None]
        # Veins & slight dark crevice border right next to veins
        col = col * (1.0 - vein[:, :, None] * 0.55) + v_c * (vein[:, :, None] * 0.55)
        col *= fold_shade[:, :, None]
        # Subtle organic dark edge rim / tiny tip aging
        edge_rim = smoothstep(0.84, 1.0, edge_t)
        col *= (1.0 - 0.12 * edge_rim)[:, :, None]

        # Gentle stochastic per-leaf speckle/mottling
        mottle = rng.uniform(0.95, 1.05)
        col = np.clip(col * mottle, 0.0, 1.0)
        self.blend_patch(x0, x1, y0, y1, col, cov)

    def draw_pine_needle(self, bx: float, by: float, angle_rad: float, length_px: float, width_px: float, col_base, col_tip, curve: float, seed: int):
        dx, dy = math.cos(angle_rad), math.sin(angle_rad)
        px, py = -dy, dx
        rad = length_px * 1.1 + 8.0
        cx = bx + dx * length_px * 0.5
        cy = by + dy * length_px * 0.5
        x0, x1, y0, y1 = self._bbox(cx, cy, rad)
        if x0 >= x1 or y0 >= y1:
            return
        yy, xx = np.mgrid[y0:y1, x0:x1].astype(np.float32)
        rx, ry = xx - bx, yy - by
        u = (rx * dx + ry * dy) / max(1.0, length_px)
        v = (rx * px + ry * py) - curve * length_px * np.clip(u, 0.0, 1.0) ** 2
        hw = width_px * 0.5 * np.where(u < 0.78, 1.0 - 0.16 * u, np.maximum(0.0, (1.0 - u) / 0.22))
        cov = np.clip((hw - np.abs(v)) + 0.55, 0.0, 1.0)
        cov = np.where((u < 0.0) | (u > 1.0), 0.0, cov)
        if cov.max() <= 0.01:
            return
        su = np.clip(u, 0.0, 1.0)
        side = np.clip(v / np.maximum(0.4, hw), -1.0, 1.0)
        cyl = 0.72 + 0.34 * np.sqrt(np.maximum(0.1, 1.0 - side * side))
        # Subtle brown papery sheath right at needle base
        sheath = 1.0 - smoothstep(0.02, 0.085, su)
        cb = np.asarray(col_base, dtype=np.float32)[None, None, :]
        ct = np.asarray(col_tip, dtype=np.float32)[None, None, :]
        cs = np.asarray([0.36, 0.24, 0.15], dtype=np.float32)[None, None, :]
        col = (cb + (ct - cb) * su[:, :, None]) * cyl[:, :, None]
        col = col * (1.0 - sheath[:, :, None] * 0.85) + cs * (sheath[:, :, None] * 0.85)
        self.blend_patch(x0, x1, y0, y1, np.clip(col, 0.0, 1.0), cov)

    def draw_sakura_blossom(self, cx: float, cy: float, radius: float, rot: float, squash_y: float = 1.0, blush_amt: float = 0.5, seed: int = 1):
        rng = np.random.default_rng(seed)
        self.cast_soft_shadow(cx, cy, radius * 0.92, radius * 0.92 * squash_y, 0.20)
        pad = radius * 1.18 + 6.0
        x0, x1, y0, y1 = self._bbox(cx, cy, pad)
        if x0 >= x1 or y0 >= y1:
            return
        yy, xx = np.mgrid[y0:y1, x0:x1].astype(np.float32)
        dx = xx - cx
        dy = (yy - cy) / max(0.45, squash_y)
        r = np.sqrt(dx * dx + dy * dy) / max(1.0, radius)
        ang = np.arctan2(dy, dx) + rot
        sector = ((ang + 20.0 * math.pi) % (2.0 * math.pi / 5.0)) / (2.0 * math.pi / 5.0)
        centered = np.abs(sector - 0.5) * 2.0  # 0 at midline, 1 at cleft
        # Realistic rounded sakura petal with crisp delicate apical notch!
        petal_prof = np.power(np.maximum(0.0, np.cos(centered * math.pi * 0.48)), 0.42)
        notch = 0.16 * np.exp(-(centered ** 2) * 32.0)
        max_r = 0.15 + 0.85 * petal_prof - notch
        sdf = max_r - r
        cov = np.clip(sdf * (radius * 0.55) + 0.5, 0.0, 1.0)
        if cov.max() <= 0.01:
            return

        # Soft organic silk petal translucency (gentle multi-frequency grain, zero striped clipart lines!)
        silk_a = 0.5 + 0.5 * np.sin(centered * math.pi * 6.0 + r * 2.2)
        silk_b = 0.5 + 0.5 * np.sin((ang * 13.0) + r * 7.5 + float(seed) * 1.7)
        petal_tex = 0.96 + 0.025 * silk_a + 0.015 * silk_b
        throat = 1.0 - smoothstep(0.05, 0.68, r)
        inner_crimson = 1.0 - smoothstep(0.0, 0.26, r)
        petal_cup = 0.93 + 0.09 * smoothstep(0.18, 0.86, r)
        petal_overlap_shadow = np.clip(1.0 - smoothstep(0.70, 1.0, centered) * 0.18, 0.80, 1.0)

        ivory = np.asarray([0.98, 0.94, 0.95], dtype=np.float32)
        blush = np.asarray([0.94, 0.72, 0.79], dtype=np.float32)
        rose = np.asarray([0.74, 0.28, 0.42], dtype=np.float32)
        outer = ivory * (1.0 - blush_amt * 0.48) + blush * (blush_amt * 0.48)
        col = outer[None, None, :] * (1.0 - throat[:, :, None] * 0.72) + blush[None, None, :] * (throat[:, :, None] * 0.72)
        col = col * (1.0 - inner_crimson[:, :, None] * 0.78) + rose[None, None, :] * (inner_crimson[:, :, None] * 0.78)
        col *= petal_tex[:, :, None] * petal_cup[:, :, None] * petal_overlap_shadow[:, :, None]
        col = np.clip(col * rng.uniform(0.94, 1.03), 0.0, 1.0)
        self.blend_patch(x0, x1, y0, y1, col, cov)

        # Delicate feathery curved stamen filaments + muted ochre-amber pollen anthers
        n_stamens = int(rng.integers(14, 22))
        for k in range(n_stamens):
            sa = (k / float(n_stamens)) * 2.0 * math.pi + rng.uniform(-0.14, 0.14)
            sr = radius * rng.uniform(0.22, 0.42)
            mx = cx + math.cos(sa + 0.08) * (sr * 0.55)
            my = cy + math.sin(sa + 0.08) * (sr * 0.55) * squash_y
            tx = cx + math.cos(sa) * sr
            ty = cy + math.sin(sa) * sr * squash_y
            self.draw_woody_twig([(cx, cy), (mx, my), (tx, ty)], max(0.7, radius * 0.009), max(0.45, radius * 0.006),
                                 np.full((4, 4, 3), [0.92, 0.68, 0.72], dtype=np.float32), tint=(1, 1, 1), seed=k)
            ar = max(1.1, radius * 0.022)
            ax0, ax1, ay0, ay1 = self._bbox(tx, ty, ar + 1.5)
            if ax0 < ax1 and ay0 < ay1:
                ayy, axx = np.mgrid[ay0:ay1, ax0:ax1].astype(np.float32)
                ad = np.sqrt((axx - tx) ** 2 + (ayy - ty) ** 2)
                ac = np.clip(ar + 0.5 - ad, 0.0, 1.0)
                acol = np.full((ay1 - ay0, ax1 - ax0, 3), [0.80, 0.56, 0.24], dtype=np.float32)
                self.blend_patch(ax0, ax1, ay0, ay1, acol, ac)

    def draw_sakura_bud(self, cx: float, cy: float, angle: float, length: float):
        dx, dy = math.cos(angle), math.sin(angle)
        px, py = -dy, dx
        rad = length * 0.8 + 4.0
        x0, x1, y0, y1 = self._bbox(cx + dx * length * 0.5, cy + dy * length * 0.5, rad)
        if x0 >= x1 or y0 >= y1:
            return
        yy, xx = np.mgrid[y0:y1, x0:x1].astype(np.float32)
        rx, ry = xx - cx, yy - cy
        u = (rx * dx + ry * dy) / max(1.0, length)
        v = (rx * px + ry * py) / max(1.0, length * 0.36)
        hw = np.sin(np.clip(u, 0.001, 0.999) * math.pi) ** 0.7
        cov = np.clip((hw - np.abs(v)) * length * 0.28 + 0.5, 0.0, 1.0)
        cov = np.where((u < 0) | (u > 1), 0.0, cov)
        calyx = 1.0 - smoothstep(0.24, 0.42, u)
        bud_col = np.asarray([0.86, 0.40, 0.54], dtype=np.float32)[None, None, :] * (1.0 - calyx[:, :, None]) \
            + np.asarray([0.36, 0.18, 0.16], dtype=np.float32)[None, None, :] * calyx[:, :, None]
        self.blend_patch(x0, x1, y0, y1, np.clip(bud_col, 0.0, 1.0), cov)

    def save_jpg(self, path: Path, out_size: int = 1024):
        im = Image.fromarray(np.round(np.clip(self.rgb, 0.0, 1.0) * 255.0).astype(np.uint8), "RGB")
        im = im.resize((out_size, out_size), Image.Resampling.LANCZOS)
        path.parent.mkdir(parents=True, exist_ok=True)
        im.save(path, quality=96)
        print(f"[SYNTH] Wrote {path}")


def sample_poly(pts, t: float):
    s = max(0.0, min(1.0, t)) * (len(pts) - 1)
    i = min(len(pts) - 2, int(math.floor(s)))
    f = s - i
    ax, ay = pts[i]
    bx, by = pts[i + 1]
    dx, dy = bx - ax, by - ay
    ang = math.atan2(dy, dx)
    return ax + dx * f, ay + dy * f, ang


def make_maple(out_path: Path, bark_dir: Path, grain: np.ndarray):
    c = BotanicalCanvas(1536)
    S = c.S
    bark = load_bark_patch(bark_dir, "SmoothMaple")
    rng = np.random.default_rng(404)
    main = [(S * 0.50, S * 0.98), (S * 0.49, S * 0.72), (S * 0.51, S * 0.45), (S * 0.49, S * 0.19)]
    l1 = [(S * 0.49, S * 0.70), (S * 0.32, S * 0.56), (S * 0.18, S * 0.40)]
    r1 = [(S * 0.50, S * 0.66), (S * 0.68, S * 0.52), (S * 0.82, S * 0.36)]
    l2 = [(S * 0.50, S * 0.48), (S * 0.36, S * 0.34), (S * 0.25, S * 0.20)]
    r2 = [(S * 0.51, S * 0.44), (S * 0.66, S * 0.30), (S * 0.77, S * 0.18)]

    for twig, rs, re, sd in [(main, 12, 4, 1), (l1, 8, 3, 2), (r1, 8, 3, 3), (l2, 6, 2.5, 4), (r2, 6, 2.5, 5)]:
        c.draw_woody_twig(twig, rs, re, bark, tint=(0.68, 0.34, 0.28), seed=sd)

    leaves = []
    for twig, cnt, sz_base, ang_spread in [
        (main, 10, 310, 0.90), (l1, 6, 270, 0.72), (r1, 6, 270, 0.72), (l2, 5, 250, 0.66), (r2, 5, 250, 0.66)
    ]:
        for i in range(cnt):
            t = 0.16 + 0.82 * (i / max(1, cnt - 1))
            px, py, ang = sample_poly(twig, t)
            side = -1.0 if (i % 2 == 0) else 1.0
            la = ang + (0.0 if (i == cnt - 1 and twig != main) else side * rng.uniform(0.45, ang_spread))
            sz = sz_base * rng.uniform(0.84, 1.12)
            # Rich Japanese Red Maple depth palette: deep wine-burgundy inside -> glowing crimson-scarlet outside!
            outer = min(1.0, max(0.0, t * 0.85 + rng.uniform(-0.1, 0.25)))
            bc = (0.24 + 0.20 * outer, 0.035 + 0.04 * outer, 0.03 + 0.02 * outer)
            tc = (0.50 + 0.24 * outer, 0.08 + 0.10 * outer, 0.04 + 0.03 * outer)
            vc = (0.42 + 0.14 * outer, 0.12 + 0.06 * outer, 0.07)
            leaves.append((outer + rng.uniform(0, 0.2), px, py, la, sz, bc, tc, vc, int(rng.integers(1, 9999))))

    leaves.sort(key=lambda x: x[0])
    for _, px, py, la, sz, bc, tc, vc, sd in leaves:
        # Delicate slender petiole joining twig to palmate base
        bx, by = px + math.cos(la) * sz * 0.15, py + math.sin(la) * sz * 0.15
        c.draw_woody_twig([(px, py), (bx, by)], 2.6, 1.8, bark, tint=(0.66, 0.20, 0.18), seed=sd)
        c.draw_leaf_blade("maple", bx, by, la, sz, sz * 1.10, bc, tc, vc, grain, curve=rng.uniform(-0.08, 0.08), seed=sd, shadow_strength=0.28)
    c.save_jpg(out_path)


def make_pine(out_path: Path, bark_dir: Path, _grain: np.ndarray):
    c = BotanicalCanvas(1536)
    S = c.S
    bark = load_bark_patch(bark_dir, "PlatedConifer")
    rng = np.random.default_rng(505)
    shoots = [
        ([(S * 0.50, S * 0.96), (S * 0.49, S * 0.72), (S * 0.50, S * 0.48)], 24, 12, 1),
        ([(S * 0.49, S * 0.74), (S * 0.34, S * 0.59), (S * 0.23, S * 0.49)], 17, 9, 2),
        ([(S * 0.50, S * 0.72), (S * 0.66, S * 0.58), (S * 0.78, S * 0.48)], 17, 9, 3),
        ([(S * 0.49, S * 0.58), (S * 0.39, S * 0.44)], 13, 8, 4),
        ([(S * 0.50, S * 0.56), (S * 0.62, S * 0.43)], 13, 8, 5),
    ]
    for pts, rs, re, sd in shoots:
        c.draw_woody_twig(pts, rs, re, bark, tint=(0.82, 0.72, 0.64), seed=sd)

    # Dense feathery tufts of 540+ razor-fine curved dark emerald/pine-green needles!
    tufts = [
        (0.23, 0.49, -0.55, 84), (0.34, 0.58, -0.35, 76),
        (0.78, 0.48, 0.55, 84), (0.66, 0.58, 0.35, 76),
        (0.39, 0.44, -0.22, 74), (0.62, 0.43, 0.22, 74),
        (0.50, 0.58, 0.0, 68), (0.50, 0.46, 0.0, 86),
    ]
    for idx, (tx, ty, bias, n_cnt) in enumerate(tufts):
        for n in range(n_cnt):
            frac = n / max(1, n_cnt - 1)
            ang = -math.pi * 0.5 + (frac - 0.5) * 2.85 + bias + rng.uniform(-0.14, 0.14)
            layer = rng.random()
            length = S * rng.uniform(0.18, 0.29) * (0.85 + 0.22 * layer)
            width = rng.uniform(4.2, 6.2)
            # Dark blue-green inner needle bases -> warmer olive-emerald young outer tips
            cb = (0.06 + 0.05 * layer, 0.15 + 0.09 * layer, 0.07 + 0.03 * layer)
            ct = (0.14 + 0.14 * layer, 0.28 + 0.18 * layer, 0.10 + 0.06 * layer)
            jx = S * (tx + rng.uniform(-0.022, 0.022))
            jy = S * (ty + rng.uniform(-0.022, 0.022))
            c.draw_pine_needle(jx, jy, ang, length, width, cb, ct, curve=rng.uniform(-0.14, 0.14), seed=idx * 100 + n)
    c.save_jpg(out_path)


def make_willow(out_path: Path, bark_dir: Path, grain: np.ndarray):
    # Drawn top-to-bottom drooping curtain (flip_v=True in process_botanical_textures.py maps top to V=0.98!)
    c = BotanicalCanvas(1536)
    S = c.S
    bark = load_bark_patch(bark_dir, "RopeyWillow")
    rng = np.random.default_rng(606)
    threads = [
        ([(S * 0.50, S * 0.02), (S * 0.48, S * 0.28), (S * 0.51, S * 0.56), (S * 0.49, S * 0.80), (S * 0.50, S * 0.97)], 8.5, 2.5, 34),
        ([(S * 0.48, S * 0.05), (S * 0.34, S * 0.30), (S * 0.30, S * 0.58), (S * 0.33, S * 0.86)], 6.5, 2.2, 26),
        ([(S * 0.51, S * 0.06), (S * 0.66, S * 0.32), (S * 0.70, S * 0.60), (S * 0.67, S * 0.88)], 6.5, 2.2, 26),
        ([(S * 0.36, S * 0.24), (S * 0.20, S * 0.50), (S * 0.18, S * 0.78)], 5.0, 2.0, 18),
        ([(S * 0.64, S * 0.26), (S * 0.80, S * 0.52), (S * 0.82, S * 0.79)], 5.0, 2.0, 18),
    ]
    for tid, (pts, rs, re, _) in enumerate(threads):
        c.draw_woody_twig(pts, rs, re, bark, tint=(0.62, 0.72, 0.36), seed=tid + 10)
    for tid, (pts, _, _, cnt) in enumerate(threads):
        for i in range(cnt):
            t = 0.03 + 0.94 * (i / max(1, cnt - 1))
            px, py, ang = sample_poly(pts, t)
            side = -1.0 if (i % 2 == 0) else 1.0
            la = ang + side * rng.uniform(0.18, 0.44)
            llen = S * rng.uniform(0.13, 0.19) * (1.0 - 0.18 * t)
            lwid = S * rng.uniform(0.026, 0.036)
            shade = rng.uniform(0.76, 1.14)
            bc = (0.21 * shade, 0.36 * shade, 0.11 * shade)
            tc = (0.34 * shade, 0.51 * shade, 0.16 * shade)
            vc = (0.42 * shade, 0.58 * shade, 0.22 * shade)
            c.draw_leaf_blade("willow", px, py, la, llen, lwid, bc, tc, vc, grain, curve=-side * 0.18, seed=tid * 100 + i, shadow_strength=0.16)
    c.save_jpg(out_path)


def make_birch(out_path: Path, bark_dir: Path, grain: np.ndarray):
    c = BotanicalCanvas(1536)
    S = c.S
    bark = load_bark_patch(bark_dir, "CherryLenticel")
    rng = np.random.default_rng(707)
    twigs = [
        ([(S * 0.50, S * 0.97), (S * 0.48, S * 0.68), (S * 0.52, S * 0.38), (S * 0.49, S * 0.12)], 9.5, 3.0, 14),
        ([(S * 0.48, S * 0.72), (S * 0.31, S * 0.55), (S * 0.18, S * 0.36)], 7.0, 2.5, 10),
        ([(S * 0.50, S * 0.62), (S * 0.68, S * 0.46), (S * 0.82, S * 0.28)], 7.0, 2.5, 10),
        ([(S * 0.50, S * 0.42), (S * 0.37, S * 0.25)], 5.2, 2.2, 7),
        ([(S * 0.51, S * 0.36), (S * 0.64, S * 0.20)], 5.2, 2.2, 7),
    ]
    for tid, (pts, rs, re, _) in enumerate(twigs):
        c.draw_woody_twig(pts, rs, re, bark, tint=(0.68, 0.56, 0.54), seed=tid + 20)
    for tid, (pts, _, _, cnt) in enumerate(twigs):
        for i in range(cnt):
            t = 0.14 + 0.83 * (i / max(1, cnt - 1))
            px, py, ang = sample_poly(pts, t)
            side = -1.0 if (i % 2 == 0) else 1.0
            la = ang + (0.0 if i == cnt - 1 else side * rng.uniform(0.42, 0.92))
            llen = S * rng.uniform(0.13, 0.17)
            lwid = llen * rng.uniform(0.72, 0.88)
            outer = 0.35 + 0.65 * t
            sh = rng.uniform(0.78, 1.15)
            bc = (0.22 * sh * outer, 0.38 * sh * outer, 0.12 * sh)
            tc = (0.36 * sh, 0.54 * sh, 0.17 * sh)
            vc = (0.44 * sh, 0.60 * sh, 0.23 * sh)
            bx, by = px + math.cos(la) * llen * 0.14, py + math.sin(la) * llen * 0.14
            c.draw_woody_twig([(px, py), (bx, by)], 2.2, 1.5, bark, tint=(0.68, 0.52, 0.36), seed=i)
            c.draw_leaf_blade("birch", bx, by, la, llen, lwid, bc, tc, vc, grain, curve=rng.uniform(-0.10, 0.10), seed=tid * 100 + i, shadow_strength=0.22)
    c.save_jpg(out_path)


def make_banyan(out_path: Path, bark_dir: Path, grain: np.ndarray):
    c = BotanicalCanvas(1536)
    S = c.S
    bark = load_bark_patch(bark_dir, "FibrousAncient")
    rng = np.random.default_rng(808)
    twigs = [
        ([(S * 0.50, S * 0.97), (S * 0.50, S * 0.64), (S * 0.48, S * 0.34), (S * 0.50, S * 0.14)], 18, 6, 12),
        ([(S * 0.50, S * 0.68), (S * 0.31, S * 0.52), (S * 0.19, S * 0.36)], 13, 5, 9),
        ([(S * 0.50, S * 0.62), (S * 0.69, S * 0.46), (S * 0.81, S * 0.31)], 13, 5, 9),
    ]
    for tid, (pts, rs, re, _) in enumerate(twigs):
        c.draw_woody_twig(pts, rs, re, bark, tint=(0.82, 0.78, 0.70), seed=tid + 30)
    for tid, (pts, _, _, cnt) in enumerate(twigs):
        for i in range(cnt):
            t = 0.18 + 0.80 * (i / max(1, cnt - 1))
            px, py, ang = sample_poly(pts, t)
            side = -1.0 if (i % 2 == 0) else 1.0
            la = ang + (0.0 if i == cnt - 1 else side * rng.uniform(0.45, 0.96))
            llen = S * rng.uniform(0.20, 0.25)
            lwid = llen * rng.uniform(0.56, 0.66)
            sh = rng.uniform(0.74, 1.15)
            bc = (0.16 * sh, 0.30 * sh, 0.10 * sh)
            tc = (0.24 * sh, 0.42 * sh, 0.14 * sh)
            vc = (0.38 * sh, 0.52 * sh, 0.21 * sh)
            bx, by = px + math.cos(la) * llen * 0.12, py + math.sin(la) * llen * 0.12
            c.draw_woody_twig([(px, py), (bx, by)], 4.0, 2.8, bark, tint=(0.74, 0.66, 0.50), seed=i)
            c.draw_leaf_blade("banyan", bx, by, la, llen, lwid, bc, tc, vc, grain, curve=rng.uniform(-0.10, 0.10), seed=tid * 100 + i, shadow_strength=0.28, sheen=0.14)
    c.save_jpg(out_path)


def make_sakura(out_path: Path, bark_dir: Path, grain: np.ndarray):
    c = BotanicalCanvas(1536)
    S = c.S
    bark = load_bark_patch(bark_dir, "CherryLenticel")
    rng = np.random.default_rng(909)
    main = [(S * 0.50, S * 0.97), (S * 0.49, S * 0.68), (S * 0.51, S * 0.40), (S * 0.50, S * 0.17)]
    l1 = [(S * 0.49, S * 0.72), (S * 0.32, S * 0.56), (S * 0.19, S * 0.40)]
    r1 = [(S * 0.50, S * 0.64), (S * 0.68, S * 0.48), (S * 0.81, S * 0.33)]
    for tid, (pts, rs, re) in enumerate([(main, 16, 5), (l1, 11, 4), (r1, 11, 4)]):
        c.draw_woody_twig(pts, rs, re, bark, tint=(0.82, 0.72, 0.70), seed=tid + 40)

    # Young spring bronze-green cherry leaves peeking behind blossoms
    leaf_pts = [
        (0.41, 0.73, -2.35), (0.59, 0.69, -0.78), (0.24, 0.49, -2.60),
        (0.76, 0.41, -0.52), (0.37, 0.34, -2.15), (0.63, 0.27, -0.95), (0.50, 0.16, -1.55),
    ]
    for i, (lx, ly, la) in enumerate(leaf_pts):
        c.draw_leaf_blade("cherry_leaf", S * lx, S * ly, la, S * 0.16, S * 0.085,
                          (0.24, 0.34, 0.13), (0.38, 0.50, 0.18), (0.46, 0.56, 0.24),
                          grain, curve=0.10, seed=900 + i, shadow_strength=0.22)

    # Unopened deep pink buds
    for i, (bx, by, ba) in enumerate([(0.20, 0.39, -2.2), (0.81, 0.32, -0.9), (0.36, 0.22, -1.9), (0.64, 0.19, -1.2), (0.51, 0.10, -1.57)]):
        c.draw_sakura_bud(S * bx, S * by, ba, S * 0.055)

    # 19 asymmetric 3D-angled Yoshino Sakura blossoms (varied tilt 0.50..0.96 so blossoms feel volumetric!)
    blossoms = [
        (0.49, 0.78, 0.102, 0.56), (0.33, 0.62, 0.112, 0.88), (0.66, 0.58, 0.108, 0.64),
        (0.20, 0.50, 0.102, 0.72), (0.45, 0.61, 0.114, 0.94), (0.78, 0.44, 0.098, 0.58),
        (0.26, 0.40, 0.110, 0.86), (0.38, 0.46, 0.112, 0.92), (0.58, 0.47, 0.106, 0.78),
        (0.71, 0.36, 0.104, 0.66), (0.46, 0.38, 0.116, 0.96), (0.16, 0.35, 0.090, 0.54),
        (0.35, 0.29, 0.108, 0.84), (0.61, 0.28, 0.110, 0.80), (0.50, 0.24, 0.112, 0.92),
        (0.76, 0.24, 0.094, 0.62), (0.29, 0.20, 0.096, 0.70), (0.55, 0.14, 0.104, 0.82),
        (0.42, 0.14, 0.092, 0.58),
    ]
    for i, (fx, fy, fr, sq) in enumerate(blossoms):
        c.draw_sakura_blossom(
            S * fx, S * fy, S * fr,
            rot=float(rng.uniform(0, 6.28)),
            squash_y=sq,
            blush_amt=float(rng.uniform(0.25, 0.85)),
            seed=1200 + i,
        )
    c.save_jpg(out_path)


def make_ginkgo(out_path: Path, bark_dir: Path, grain: np.ndarray):
    # Airy Ginkgo Biloba twig with distinct notched pleated fan leaves & open negative space!
    c = BotanicalCanvas(1536)
    S = c.S
    bark = load_bark_patch(bark_dir, "GinkgoRidged")
    rng = np.random.default_rng(1001)
    twigs = [
        ([(S * 0.50, S * 0.97), (S * 0.49, S * 0.68), (S * 0.51, S * 0.40), (S * 0.50, S * 0.16)], 12, 4.0, 7),
        ([(S * 0.49, S * 0.72), (S * 0.32, S * 0.56), (S * 0.20, S * 0.42)], 8.5, 3.0, 5),
        ([(S * 0.50, S * 0.62), (S * 0.68, S * 0.48), (S * 0.80, S * 0.34)], 8.5, 3.0, 5),
        ([(S * 0.51, S * 0.44), (S * 0.36, S * 0.28)], 6.5, 2.5, 3),
        ([(S * 0.50, S * 0.38), (S * 0.65, S * 0.24)], 6.5, 2.5, 3),
    ]
    for tid, (pts, rs, re, _) in enumerate(twigs):
        c.draw_woody_twig(pts, rs, re, bark, tint=(0.76, 0.68, 0.56), seed=tid + 50)
    for tid, (pts, _, _, cnt) in enumerate(twigs):
        for i in range(cnt):
            t = 0.22 + 0.76 * (i / max(1, cnt - 1))
            px, py, ang = sample_poly(pts, t)
            side = -1.0 if (i % 2 == 0) else 1.0
            la = ang + (0.0 if i == cnt - 1 else side * rng.uniform(0.45, 0.92))
            llen = S * rng.uniform(0.145, 0.195)
            lwid = llen * rng.uniform(1.12, 1.32)
            # Slender long Ginkgo petiole stem
            bx, by = px + math.cos(la) * llen * 0.28, py + math.sin(la) * llen * 0.28
            c.draw_woody_twig([(px, py), (bx, by)], 2.8, 1.8, bark, tint=(0.78, 0.76, 0.42), seed=i)
            sh = rng.uniform(0.84, 1.16)
            bc = (0.30 * sh, 0.44 * sh, 0.11 * sh)
            tc = (0.44 * sh, 0.58 * sh, 0.15 * sh)
            vc = (0.54 * sh, 0.66 * sh, 0.21 * sh)
            c.draw_leaf_blade("ginkgo", bx, by, la, llen, lwid, bc, tc, vc, grain, curve=rng.uniform(-0.04, 0.04), seed=tid * 100 + i, shadow_strength=0.22)
    c.save_jpg(out_path)


def make_cypress(out_path: Path, bark_dir: Path, _grain: np.ndarray):
    # Feathery upright Mediterranean Cypress scale-needle spray (deep blue-green rich branching plumes)
    c = BotanicalCanvas(1536)
    S = c.S
    bark = load_bark_patch(bark_dir, "CypressShreddy")
    rng = np.random.default_rng(1102)
    stems = [
        ([(S * 0.50, S * 0.97), (S * 0.49, S * 0.62), (S * 0.50, S * 0.08)], 12, 3.5),
        ([(S * 0.49, S * 0.82), (S * 0.33, S * 0.58), (S * 0.24, S * 0.30)], 8.5, 2.8),
        ([(S * 0.50, S * 0.76), (S * 0.67, S * 0.52), (S * 0.76, S * 0.26)], 8.5, 2.8),
        ([(S * 0.49, S * 0.60), (S * 0.36, S * 0.38), (S * 0.31, S * 0.16)], 6.5, 2.2),
        ([(S * 0.50, S * 0.56), (S * 0.64, S * 0.34), (S * 0.69, S * 0.14)], 6.5, 2.2),
        ([(S * 0.36, S * 0.62), (S * 0.20, S * 0.46), (S * 0.16, S * 0.32)], 5.5, 2.0),
        ([(S * 0.64, S * 0.56), (S * 0.80, S * 0.40), (S * 0.84, S * 0.26)], 5.5, 2.0),
    ]
    for tid, (pts, rs, re) in enumerate(stems):
        c.draw_woody_twig(pts, rs, re, bark, tint=(0.68, 0.56, 0.44), seed=tid + 60)
    for tid, (pts, _, _) in enumerate(stems):
        for i in range(48):
            t = 0.06 + 0.90 * (i / 47.0)
            px, py, ang = sample_poly(pts, t)
            side = -1.0 if (i % 2 == 0) else 1.0
            nlen = S * rng.uniform(0.068, 0.118) * (1.0 - 0.28 * t)
            nwid = rng.uniform(11.0, 16.5)
            na = ang + side * rng.uniform(0.30, 0.64)
            layer = rng.random()
            cb = (0.06 + 0.04 * layer, 0.17 + 0.07 * layer, 0.10 + 0.04 * layer)
            ct = (0.14 + 0.09 * layer, 0.31 + 0.11 * layer, 0.16 + 0.06 * layer)
            c.draw_pine_needle(px, py, na, nlen, nwid, cb, ct, curve=side * 0.10, seed=tid * 100 + i)
    c.save_jpg(out_path)


def make_acacia(out_path: Path, bark_dir: Path, grain: np.ndarray):
    # Airy Savanna Acacia bipinnate feathery spray (~17% coverage: fine sunlit lace with sky shining right through!)
    c = BotanicalCanvas(1536)
    S = c.S
    bark = load_bark_patch(bark_dir, "AcaciaCracked")
    rng = np.random.default_rng(1203)
    main = [(S * 0.50, S * 0.96), (S * 0.48, S * 0.64), (S * 0.52, S * 0.34), (S * 0.49, S * 0.08)]
    c.draw_woody_twig(main, 9.5, 3.0, bark, tint=(0.76, 0.68, 0.58), seed=71)

    pinnae = [
        (0.18, -1.0, 0.28), (0.22, 1.0, 0.27),
        (0.34, -1.0, 0.34), (0.38, 1.0, 0.33),
        (0.50, -1.0, 0.35), (0.54, 1.0, 0.34),
        (0.66, -1.0, 0.31), (0.70, 1.0, 0.30),
        (0.80, -1.0, 0.25), (0.84, 1.0, 0.24),
        (0.92, -1.0, 0.17), (0.94, 1.0, 0.16),
    ]
    for pid, (t, side, plen_f) in enumerate(pinnae):
        px, py, ang = sample_poly(main, t)
        pa = ang + side * rng.uniform(0.72, 0.98)
        ex = px + math.cos(pa) * S * plen_f
        ey = py + math.sin(pa) * S * plen_f
        rachis = [(px, py), ((px + ex) * 0.5 + side * 8, (py + ey) * 0.5), (ex, ey)]
        c.draw_woody_twig(rachis, 3.4, 1.6, bark, tint=(0.66, 0.72, 0.34), seed=pid + 80)
        n_pairs = 15
        for j in range(n_pairs):
            jt = 0.06 + 0.90 * (j / float(n_pairs - 1))
            qx, qy, qang = sample_poly(rachis, jt)
            for s2 in (-1.0, 1.0):
                la = qang + s2 * rng.uniform(0.95, 1.25)
                ll = S * rng.uniform(0.044, 0.060) * (1.0 - 0.25 * jt)
                lw = ll * 0.40
                sh = rng.uniform(0.84, 1.18)
                bc = (0.24 * sh, 0.39 * sh, 0.12 * sh)
                tc = (0.38 * sh, 0.54 * sh, 0.17 * sh)
                vc = (0.44 * sh, 0.60 * sh, 0.22 * sh)
                c.draw_leaf_blade("acacia_leaflet", qx, qy, la, ll, lw, bc, tc, vc, grain, curve=0.0, seed=pid * 100 + j * 2 + (1 if s2 > 0 else 0), shadow_strength=0.08)
    c.save_jpg(out_path)


def make_palm_frond(out_path: Path, bark_dir: Path, grain: np.ndarray):
    # Tall pinnate Coconut Palm frond: petiole base anchored at bottom (y=0.98*S) -> tapering tip at top (y=0.03*S)
    c = BotanicalCanvas(1536)
    S = c.S
    bark = load_bark_patch(bark_dir, "PalmRinged")
    rng = np.random.default_rng(1304)
    rachis = [(S * 0.50, S * 0.98), (S * 0.50, S * 0.65), (S * 0.50, S * 0.32), (S * 0.50, S * 0.04)]
    c.draw_woody_twig(rachis, 20.0, 4.5, bark, tint=(0.62, 0.72, 0.32), seed=90)
    n_pairs = 27
    for i in range(n_pairs):
        t = 0.09 + 0.89 * (i / float(n_pairs - 1))
        px, py, ang = sample_poly(rachis, t)
        # Widest graceful arch mid-frond, cleanly tapering near base & apex
        env = math.sin(math.pow(min(1.0, max(0.05, t)), 0.72) * math.pi)
        llen = S * (0.14 + 0.32 * env) * rng.uniform(0.92, 1.08)
        lwid = S * rng.uniform(0.020, 0.027) * (0.65 + 0.35 * env)
        for side in (-1.0, 1.0):
            # Sweep slightly forward toward tip (ang = -pi/2)
            sweep = (1.18 - 0.55 * t) * side + rng.uniform(-0.06, 0.06)
            la = ang + sweep
            sh = rng.uniform(0.80, 1.18)
            bc = (0.17 * sh, 0.35 * sh, 0.09 * sh)
            tc = (0.31 * sh, 0.50 * sh, 0.14 * sh)
            vc = (0.45 * sh, 0.60 * sh, 0.21 * sh)
            c.draw_leaf_blade("palm_leaflet", px, py, la, llen, lwid, bc, tc, vc, grain, curve=side * 0.22, seed=i * 10 + (1 if side > 0 else 0), shadow_strength=0.14, sheen=0.12)
    c.save_jpg(out_path)


def make_baobab(out_path: Path, bark_dir: Path, grain: np.ndarray):
    # Stout Baobab twig carrying airy digitate 5-leaflet palmate compound clusters
    c = BotanicalCanvas(1536)
    S = c.S
    bark = load_bark_patch(bark_dir, "BaobabSmoothBottle")
    rng = np.random.default_rng(1405)
    main = [(S * 0.50, S * 0.96), (S * 0.49, S * 0.66), (S * 0.50, S * 0.36)]
    l1 = [(S * 0.49, S * 0.70), (S * 0.30, S * 0.52)]
    r1 = [(S * 0.50, S * 0.64), (S * 0.70, S * 0.46)]
    for tid, (pts, rs, re) in enumerate([(main, 16, 7), (l1, 11, 6), (r1, 11, 6)]):
        c.draw_woody_twig(pts, rs, re, bark, tint=(0.76, 0.72, 0.68), seed=tid + 95)

    clusters = [(0.30, 0.52, -2.0), (0.70, 0.46, -1.1), (0.50, 0.36, -1.57), (0.46, 0.60, -2.2), (0.54, 0.54, -0.9)]
    for cid, (cx, cy, base_a) in enumerate(clusters):
        px, py = S * cx, S * cy
        for k in range(5):
            la = base_a + (k - 2) * 0.56 + rng.uniform(-0.10, 0.10)
            llen = S * rng.uniform(0.14, 0.18) * (1.0 if k == 2 else (0.90 if abs(k - 2) == 1 else 0.72))
            lwid = llen * 0.48
            sh = rng.uniform(0.80, 1.15)
            bc = (0.19 * sh, 0.35 * sh, 0.10 * sh)
            tc = (0.31 * sh, 0.50 * sh, 0.14 * sh)
            vc = (0.42 * sh, 0.58 * sh, 0.21 * sh)
            c.draw_leaf_blade("banyan", px, py, la, llen, lwid, bc, tc, vc, grain, curve=rng.uniform(-0.08, 0.08), seed=cid * 31 + k, shadow_strength=0.20, sheen=0.12)
    c.save_jpg(out_path)


def make_redwood(out_path: Path, bark_dir: Path, grain: np.ndarray):
    # Coast Redwood flat two-ranked linear needle sprays on warm cinnamon shoots!
    c = BotanicalCanvas(1536)
    S = c.S
    bark = load_bark_patch(bark_dir, "RedwoodCinnamon")
    rng = np.random.default_rng(1506)
    stems = [
        ([(S * 0.50, S * 0.96), (S * 0.50, S * 0.52), (S * 0.50, S * 0.08)], 12, 3.5),
        ([(S * 0.50, S * 0.78), (S * 0.30, S * 0.62), (S * 0.18, S * 0.48)], 8.5, 2.5),
        ([(S * 0.50, S * 0.72), (S * 0.70, S * 0.56), (S * 0.82, S * 0.42)], 8.5, 2.5),
        ([(S * 0.50, S * 0.54), (S * 0.34, S * 0.38), (S * 0.24, S * 0.24)], 7.0, 2.2),
        ([(S * 0.50, S * 0.48), (S * 0.66, S * 0.32), (S * 0.76, S * 0.20)], 7.0, 2.2),
    ]
    for tid, (pts, rs, re) in enumerate(stems):
        c.draw_woody_twig(pts, rs, re, bark, tint=(0.86, 0.60, 0.44), seed=tid + 105)
    for tid, (pts, _, _) in enumerate(stems):
        n_pairs = 18 if tid == 0 else 13
        for i in range(n_pairs):
            t = 0.08 + 0.88 * (i / float(n_pairs - 1))
            px, py, ang = sample_poly(pts, t)
            taper = 1.0 - 0.38 * t
            for side in (-1.0, 1.0):
                la = ang + side * rng.uniform(0.90, 1.18)
                ll = S * 0.088 * taper * rng.uniform(0.86, 1.12)
                lw = S * 0.015
                sh = rng.uniform(0.76, 1.16)
                bc = (0.09 * sh, 0.22 * sh, 0.08 * sh)
                tc = (0.18 * sh, 0.36 * sh, 0.12 * sh)
                vc = (0.28 * sh, 0.46 * sh, 0.18 * sh)
                c.draw_leaf_blade("redwood_needle", px, py, la, ll, lw, bc, tc, vc, grain, curve=side * 0.05, seed=tid * 100 + i * 2 + (1 if side > 0 else 0), shadow_strength=0.14)
    c.save_jpg(out_path)
def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--bark-dir", required=True)
    parser.add_argument("--oak-jpg", required=True)
    parser.add_argument("--out-dir", required=True)
    parser.add_argument("--only-new", action="store_true")
    args = parser.parse_args()

    bark_dir = Path(args.bark_dir)
    out_dir = Path(args.out_dir)
    grain = extract_oak_leaf_grain(Path(args.oak_jpg))

    if not args.only_new:
        make_maple(out_dir / "sprig_maple.jpg", bark_dir, grain)
        make_pine(out_dir / "sprig_pine.jpg", bark_dir, grain)
        make_willow(out_dir / "sprig_willow.jpg", bark_dir, grain)
        make_birch(out_dir / "sprig_birch.jpg", bark_dir, grain)
        make_banyan(out_dir / "sprig_banyan.jpg", bark_dir, grain)
        make_sakura(out_dir / "sprig_sakura.jpg", bark_dir, grain)

    make_ginkgo(out_dir / "sprig_ginkgo.jpg", bark_dir, grain)
    make_cypress(out_dir / "sprig_cypress.jpg", bark_dir, grain)
    make_acacia(out_dir / "sprig_acacia.jpg", bark_dir, grain)
    make_palm_frond(out_dir / "sprig_palm.jpg", bark_dir, grain)
    make_baobab(out_dir / "sprig_baobab.jpg", bark_dir, grain)
    make_redwood(out_dir / "sprig_redwood.jpg", bark_dir, grain)


if __name__ == "__main__":
    main()
