#!/usr/bin/env python3
"""
Process studio-photo ground ecology scans into 1024x1024 PBR RGBA8 PNG textures
under Resources/Textures/Ground/:
  - T_Ground_MeadowGrass_{Albedo,Normal,ORM}.png    (seamless tileable turf)
  - T_Ground_ForestMulch_{Albedo,Normal,ORM}.png    (seamless tileable root humus/moss)
  - T_Ground_MossGranite_{Albedo,Normal,ORM}.png    (seamless tileable boulder/stone rock)
  - T_Ground_GrassTuft_{BC_A,NormalSSS,RoughAO}.png (cutout meadow grass clump w/ seedheads)
  - T_Ground_FernFrond_{BC_A,NormalSSS,RoughAO}.png (cutout Dryopteris sword fern frond)
  - T_Ground_Wildflower_{BC_A,NormalSSS,RoughAO}.png (cutout daisy + buttercup wildflower tuft)
"""

from __future__ import annotations

from pathlib import Path
import sys

import numpy as np
from PIL import Image

sys.path.insert(0, str(Path(__file__).resolve().parent))
import process_single_leaf_textures as base
import process_all_single_leaves as batch


ART = Path("/home/xg/.gemini/antigravity/brain/b98b8a93-e7dc-407f-bfd8-1cff079fe833")
OUT_DIR = Path("Resources/Textures/Ground")


def make_seamless_tile_pbr(
    src_path: Path,
    res: int = 1024,
    albedo_gain: float = 0.88,
    sat_boost: float = 1.05,
    normal_strength: float = 2.6,
    rough_range: tuple[float, float] = (0.68, 0.94),
    ao_range: tuple[float, float] = (0.64, 1.0),
) -> tuple[np.ndarray, np.ndarray, np.ndarray]:
    """Ensure exact toroidal edge-seamlessness via soft cosine cross-blend + build PBR Normal & ORM."""
    im = Image.open(src_path).convert("RGB").resize((res, res), Image.Resampling.LANCZOS)
    rgb = np.asarray(im, dtype=np.float32) / 255.0

    # Gentle half-offset toroidal blend only near borders (10% margin) to guarantee zero seam artifacts!
    rolled = np.roll(np.roll(rgb, res // 2, axis=0), res // 2, axis=1)
    y = np.linspace(0.0, 1.0, res, dtype=np.float32)
    x = np.linspace(0.0, 1.0, res, dtype=np.float32)
    # 1 near center, 0 right at edges -> smooth seam-free wrap
    wy = np.sin(np.clip(y / 0.14, 0.0, 1.0) * np.pi * 0.5) * np.sin(np.clip((1.0 - y) / 0.14, 0.0, 1.0) * np.pi * 0.5)
    wx = np.sin(np.clip(x / 0.14, 0.0, 1.0) * np.pi * 0.5) * np.sin(np.clip((1.0 - x) / 0.14, 0.0, 1.0) * np.pi * 0.5)
    w = (wy[:, None] * wx[None, :])[:, :, None]
    rgb_s = rgb * w + rolled * (1.0 - w)

    # Convert to linear, apply subtle albedo calibration
    rgb_lin = base.srgb_to_linear(rgb_s)
    lum_tmp = (0.2126 * rgb_lin[:, :, 0] + 0.7152 * rgb_lin[:, :, 1] + 0.0722 * rgb_lin[:, :, 2])[:, :, None]
    rgb_lin = np.clip((lum_tmp + (rgb_lin - lum_tmp) * sat_boost) * albedo_gain, 0.0, 1.0)
    rgb_out = base.linear_to_srgb(rgb_lin)

    luma = 0.2126 * rgb_s[:, :, 0] + 0.7152 * rgb_s[:, :, 1] + 0.0722 * rgb_s[:, :, 2]
    # Periodic toroidal normal from wrapped luma
    pad = 1
    lp = np.pad(luma, ((pad, pad), (pad, pad)), mode="wrap")
    tl, tc, tr = lp[:-2, :-2], lp[:-2, 1:-1], lp[:-2, 2:]
    ml, _,  mr = lp[1:-1, :-2], lp[1:-1, 1:-1], lp[1:-1, 2:]
    bl, bc, br = lp[2:, :-2], lp[2:, 1:-1], lp[2:, 2:]
    gx = (tr + 2.0 * mr + br) - (tl + 2.0 * ml + bl)
    gy = (bl + 2.0 * bc + br) - (tl + 2.0 * tc + tr)
    nx, ny, nz = -gx * normal_strength, -gy * normal_strength, np.ones_like(gx)
    inv_l = 1.0 / np.sqrt(nx * nx + ny * ny + nz * nz + 1e-8)
    normal = np.stack([nx * inv_l * 0.5 + 0.5, ny * inv_l * 0.5 + 0.5, nz * inv_l * 0.5 + 0.5], axis=-1)

    ao = ao_range[0] + (ao_range[1] - ao_range[0]) * base.smoothstep(0.08, 0.62, luma)
    rough = rough_range[1] - (rough_range[1] - rough_range[0]) * base.smoothstep(0.14, 0.68, luma)
    metal = np.zeros_like(ao)

    ones = np.full((res, res, 1), 255, dtype=np.uint8)
    albedo_u8 = np.concatenate([np.round(np.clip(rgb_out, 0.0, 1.0) * 255.0).astype(np.uint8), ones], axis=-1)
    normal_u8 = np.concatenate([np.round(np.clip(normal, 0.0, 1.0) * 255.0).astype(np.uint8), ones], axis=-1)
    orm_u8 = np.concatenate([
        np.round(np.clip(np.stack([ao, rough, metal], axis=-1), 0.0, 1.0) * 255.0).astype(np.uint8),
        ones,
    ], axis=-1)
    return albedo_u8, normal_u8, orm_u8


def save_tile(prefix: str, albedo: np.ndarray, normal: np.ndarray, orm: np.ndarray) -> None:
    OUT_DIR.mkdir(parents=True, exist_ok=True)
    Image.fromarray(albedo, "RGBA").save(OUT_DIR / f"{prefix}_Albedo.png", optimize=True)
    Image.fromarray(normal, "RGBA").save(OUT_DIR / f"{prefix}_Normal.png", optimize=True)
    Image.fromarray(orm, "RGBA").save(OUT_DIR / f"{prefix}_ORM.png", optimize=True)
    print(f"[TILE] {prefix} saved (1024x1024 seamless)")


def make_contact_sheet(entries_tiles: list, entries_cutouts: list, out_path: Path) -> None:
    tw = 384
    rows = len(entries_tiles) + len(entries_cutouts)
    canvas = Image.new("RGB", (tw * 4, tw * rows), (24, 28, 34))
    y = 0
    for name, alb, nrm, orm in entries_tiles:
        # Preview 2x2 tiled albedo to prove ZERO seams!
        al_im = Image.fromarray(alb[:, :, :3], "RGB").resize((tw // 2, tw // 2), Image.Resampling.LANCZOS)
        t2 = Image.new("RGB", (tw, tw))
        for ry in (0, tw // 2):
            for rx in (0, tw // 2):
                t2.paste(al_im, (rx, ry))
        canvas.paste(t2, (0, y))
        canvas.paste(Image.fromarray(alb[:, :, :3], "RGB").resize((tw, tw)), (tw, y))
        canvas.paste(Image.fromarray(nrm[:, :, :3], "RGB").resize((tw, tw)), (tw * 2, y))
        canvas.paste(Image.fromarray(orm[:, :, :3], "RGB").resize((tw, tw)), (tw * 3, y))
        y += tw
    for name, bc, ns, ra in entries_cutouts:
        bg = np.array([32, 58, 92], dtype=np.float32)
        a = (bc[:, :, 3:4].astype(np.float32) / 255.0)
        comp = np.round(bc[:, :, :3].astype(np.float32) * a + bg * (1.0 - a)).astype(np.uint8)
        canvas.paste(Image.fromarray(comp, "RGB").resize((tw, tw)), (0, y))
        canvas.paste(Image.fromarray(ns[:, :, :3], "RGB").resize((tw, tw)), (tw, y))
        sss = np.repeat(ns[:, :, 3:4], 3, axis=-1)
        canvas.paste(Image.fromarray(sss, "RGB").resize((tw, tw)), (tw * 2, y))
        canvas.paste(Image.fromarray(ra[:, :, :3], "RGB").resize((tw, tw)), (tw * 3, y))
        y += tw
    out_path.parent.mkdir(parents=True, exist_ok=True)
    canvas.save(out_path, optimize=True)
    print(f"[SHEET] Saved -> {out_path}")


def main() -> None:
    tiles = []
    cutouts = []

    mg_a, mg_n, mg_o = make_seamless_tile_pbr(
        ART / "meadow_grass_albedo_v2_1798434147981.jpg",
        res=1024, albedo_gain=0.92, sat_boost=1.06, normal_strength=2.8, rough_range=(0.68, 0.92)
    )
    save_tile("T_Ground_MeadowGrass", mg_a, mg_n, mg_o)
    tiles.append(("MeadowGrass", mg_a, mg_n, mg_o))

    fm_a, fm_n, fm_o = make_seamless_tile_pbr(
        ART / "forest_floor_humus_albedo_1798434134735.jpg",
        res=1024, albedo_gain=0.95, sat_boost=1.05, normal_strength=3.4, rough_range=(0.76, 0.96)
    )
    save_tile("T_Ground_ForestMulch", fm_a, fm_n, fm_o)
    tiles.append(("ForestMulch", fm_a, fm_n, fm_o))

    # Optional mossy granite rock texture (if generated)
    rock_matches = sorted(ART.glob("*granite*.jpg")) + sorted(ART.glob("*moss*stone*.jpg")) + sorted(ART.glob("*rock*.jpg"))
    if rock_matches:
        rk_a, rk_n, rk_o = make_seamless_tile_pbr(
            rock_matches[-1],
            res=1024, albedo_gain=0.90, sat_boost=1.04, normal_strength=3.6, rough_range=(0.62, 0.90)
        )
        save_tile("T_Ground_MossGranite", rk_a, rk_n, rk_o)
        tiles.append(("MossGranite", rk_a, rk_n, rk_o))

    # Grass tuft cutout (strip white gaps between blades & delicate seedheads!)
    gt_rgb, gt_a = batch.fit_photo_custom(
        ART / "meadow_grass_tuft_clump_v2_1798434155883.jpg", 1024, 1024, True,
        0.88, 0.09, 0.83, strip_neutral_shadow=True, shadow_lum_thresh=0.76, shadow_sat_thresh=0.11,
        allow_interior_holes=True, margin_frac=0.015
    )
    gt_bc, gt_ns, gt_ra, gt_st = batch.build_conifer_pbr(
        gt_rgb, gt_a, albedo_gain=0.88, sat_boost=1.08,
        normal_strength=1.9, sss_range=(0.30, 0.86), rough_range=(0.42, 0.68)
    )
    batch.assert_no_bad_maps("GrassTuft", gt_bc, gt_ns, gt_ra)
    base.save_set(OUT_DIR, "T_Ground_GrassTuft", gt_bc, gt_ns, gt_ra, gt_st)
    cutouts.append(("GrassTuft", gt_bc, gt_ns, gt_ra))

    # Sword fern frond cutout
    ff_rgb, ff_a = batch.fit_photo_custom(
        ART / "sword_fern_frond_scan_1798434135142.jpg", 1024, 1024, True,
        0.90, 0.085, 0.85, strip_neutral_shadow=True, shadow_lum_thresh=0.74, shadow_sat_thresh=0.12,
        allow_interior_holes=True, margin_frac=0.025
    )
    ff_bc, ff_ns, ff_ra, ff_st = batch.build_conifer_pbr(
        ff_rgb, ff_a, albedo_gain=0.82, sat_boost=1.08,
        normal_strength=2.1, sss_range=(0.24, 0.78), rough_range=(0.36, 0.60)
    )
    batch.assert_no_bad_maps("FernFrond", ff_bc, ff_ns, ff_ra)
    base.save_set(OUT_DIR, "T_Ground_FernFrond", ff_bc, ff_ns, ff_ra, ff_st)
    cutouts.append(("FernFrond", ff_bc, ff_ns, ff_ra))

    # Optional wildflower clump cutout (border-connected flood fill ONLY so pure white daisy petals stay 100% solid!)
    wf_path = ART / "meadow_herb_clump_scan_shadowless_1798434214539.jpg"
    if wf_path.exists():
        wf_rgb, wf_a = batch.fit_photo_custom(
            wf_path, 1024, 1024, True,
            0.982, 0.028, 0.968, strip_neutral_shadow=False,
            allow_interior_holes=False, margin_frac=0.025
        )
        # Clear pure-#FFFFFF trapped background gaps between crisscrossing lower green stems while preserving ALL white daisy petals!
        # Detect bright yellow daisy/buttercup centers and protect a 90px halo around every flower head.
        w_r, w_g, w_b = wf_rgb[:, :, 0], wf_rgb[:, :, 1], wf_rgb[:, :, 2]
        w_max = wf_rgb.max(axis=-1)
        w_min = wf_rgb.min(axis=-1)
        w_sat = (w_max - w_min) / np.maximum(1e-4, w_max)
        w_lum = 0.2126 * w_r + 0.7152 * w_g + 0.0722 * w_b
        is_flower_center = (w_r > 0.78) & (w_g > 0.62) & (w_b < 0.35) & (w_sat > 0.55)
        flower_halo = base.gaussian_clamped(is_flower_center.astype(np.float32), radius=52, passes=2) > 0.008
        trapped_stem_gap = (~flower_halo) & (w_lum >= 0.965) & (w_sat <= 0.032) & (w_min >= 0.945)
        # Also remove pale neutral edge halo on the 1-2px gaps between lower stems
        wf_a = np.where(trapped_stem_gap, 0.0, wf_a).astype(np.float32)
        wf_bc, wf_ns, wf_ra, wf_st = batch.build_conifer_pbr(
            wf_rgb, wf_a, albedo_gain=0.86, sat_boost=1.08,
            normal_strength=1.8, sss_range=(0.30, 0.85), rough_range=(0.40, 0.66)
        )
        batch.assert_no_bad_maps("Wildflower", wf_bc, wf_ns, wf_ra)
        base.save_set(OUT_DIR, "T_Ground_Wildflower", wf_bc, wf_ns, wf_ra, wf_st)
        cutouts.append(("Wildflower", wf_bc, wf_ns, wf_ra))

    make_contact_sheet(tiles, cutouts, ART / "scratch" / "ground_ecology_sheet.png")


if __name__ == "__main__":
    main()
