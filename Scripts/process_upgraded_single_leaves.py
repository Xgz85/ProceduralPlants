#!/usr/bin/env python3
"""
Process the 6 newly upgraded PURE REAL studio macro scans (Birch dual-variant,
Willow real+mirrored young variant, Huangshan Pine fascicle, Mediterranean Cypress
scale spray, Savanna Acacia bipinnate frond, Coast Redwood two-ranked needle spray)
into PBR RGBA8 PNG textures for UE 5.9 Nanite3DMicroCluster.

Reuses verified keying, PBR builders, and contact-sheet helpers from
process_all_single_leaves.py so previously verified Oak/Sakura/Maple/Ginkgo/
Banyan/Baobab/Spruce assets stay completely untouched!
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
OUT_DIR = Path("Resources/Textures/Foliage")


def make_young_chlorophyll_variant(rgb_srgb: np.ndarray, alpha: np.ndarray) -> tuple[np.ndarray, np.ndarray]:
    """Mirror a real macro leaf horizontally and shift gently toward sunlit young spring green."""
    rgb_f = rgb_srgb[:, ::-1, :].copy()
    a_f = alpha[:, ::-1].copy()
    fg = a_f > 0.05
    # Gentle warm yellow-green young-leaf chlorophyll shift (zero plastic flattening!)
    mul = np.array([1.22, 1.18, 0.78], dtype=np.float32)[None, None, :]
    rgb_shifted = np.clip(np.power(np.clip(rgb_f, 0.0, 1.0), 0.90) * mul, 0.0, 1.0)
    rgb_out = np.where(fg[:, :, None], rgb_shifted, rgb_f)
    return rgb_out, a_f


def main() -> None:
    entries = []

    # 1. Silver Birch — 1024x1024 REAL STUDIO MACRO DUAL-VARIANT (mature + young)
    bl_rgb, bl_a = batch.fit_photo_custom(
        ART / "silver_birch_leaf_scan_shadowless_1798162597196.jpg", 512, 1024, True,
        0.92, 0.065, 0.89, allow_interior_holes=False
    )
    br_rgb, br_a = batch.fit_photo_custom(
        ART / "silver_birch_leaf_betula_pendula_1798162575037.jpg", 512, 1024, True,
        0.92, 0.065, 0.89, allow_interior_holes=False
    )
    bi_rgb = np.concatenate([bl_rgb, br_rgb], axis=1)
    bi_a = np.concatenate([bl_a, br_a], axis=1)
    bi_bc, bi_ns, bi_ra, bi_st = batch.build_broadleaf_pbr_clean(
        bi_rgb, bi_a, albedo_gain=0.84, sat_boost=1.06,
        normal_strength=2.1, sss_range=(0.28, 0.90), rough_range=(0.36, 0.60)
    )
    bi_st["holes"] = base.count_interior_holes(bi_a)
    batch.assert_no_bad_maps("BirchLeaf", bi_bc, bi_ns, bi_ra)
    base.save_set(OUT_DIR, "T_Single_BirchLeaf", bi_bc, bi_ns, bi_ra, bi_st)
    entries.append(("BirchLeaf_DualRealPhoto", bi_bc, bi_ns, bi_ra))

    # 2. Weeping Willow — 1024x1024 REAL STUDIO MACRO (Left=Mature real scan, Right=Mirrored spring young variant of same real scan)
    wl_rgb, wl_a = batch.fit_photo_custom(
        ART / "weeping_willow_leaf_scan_clean_1798162591479.jpg", 512, 1024, True,
        0.92, 0.065, 0.89, allow_interior_holes=False
    )
    wr_rgb, wr_a = make_young_chlorophyll_variant(wl_rgb, wl_a)
    wi_rgb = np.concatenate([wl_rgb, wr_rgb], axis=1)
    wi_a = np.concatenate([wl_a, wr_a], axis=1)
    wi_bc, wi_ns, wi_ra, wi_st = batch.build_broadleaf_pbr_clean(
        wi_rgb, wi_a, albedo_gain=0.84, sat_boost=1.06,
        normal_strength=1.9, sss_range=(0.30, 0.88), rough_range=(0.38, 0.62)
    )
    wi_st["holes"] = base.count_interior_holes(wi_a)
    batch.assert_no_bad_maps("WillowLeaf", wi_bc, wi_ns, wi_ra)
    base.save_set(OUT_DIR, "T_Single_WillowLeaf", wi_bc, wi_ns, wi_ra, wi_st)
    entries.append(("WillowLeaf_DualRealPhoto", wi_bc, wi_ns, wi_ra))

    # 3. Huangshan / Japanese Pine Fascicle — 1024x1024 REAL STUDIO MACRO (chroma-aware gap clearing strips pale AO triangles between paired needles!)
    pf_rgb, pf_a = batch.fit_photo_custom(
        ART / "huangshan_pine_needle_cluster_1798162574114.jpg", 1024, 1024, True,
        0.84, 0.11, 0.79, strip_neutral_shadow=True, shadow_lum_thresh=0.70, shadow_sat_thresh=0.14, allow_interior_holes=True
    )
    # Remove any remaining neutral gray studio-AO pockets trapped tightly between paired pine needles
    p_r, p_g, p_b = pf_rgb[:, :, 0], pf_rgb[:, :, 1], pf_rgb[:, :, 2]
    p_max = pf_rgb.max(axis=-1)
    p_min = pf_rgb.min(axis=-1)
    p_sat = (p_max - p_min) / np.maximum(1e-4, p_max)
    p_lum = 0.2126 * p_r + 0.7152 * p_g + 0.0722 * p_b
    trapped_gap = (p_lum >= 0.74) & (p_sat <= 0.14) & ((p_g - 0.5 * (p_r + p_b)) < 0.035)
    pf_a = np.where(trapped_gap, 0.0, pf_a).astype(np.float32)
    pf_bc, pf_ns, pf_ra, pf_st = batch.build_conifer_pbr(
        pf_rgb, pf_a, albedo_gain=0.78, sat_boost=1.10,
        normal_strength=1.9, sss_range=(0.24, 0.68), rough_range=(0.40, 0.68)
    )
    batch.assert_no_bad_maps("PineFascicle", pf_bc, pf_ns, pf_ra)
    base.save_set(OUT_DIR, "T_Single_PineFascicle", pf_bc, pf_ns, pf_ra, pf_st)
    entries.append(("PineFascicle_RealPhoto", pf_bc, pf_ns, pf_ra))

    # 4. Mediterranean Cypress — 1024x1024 REAL STUDIO MACRO (chroma-aware gap clearing strips tiny interior white specks!)
    cy_rgb, cy_a = batch.fit_photo_custom(
        ART / "mediterranean_cypress_spray_clean_1798162598175.jpg", 1024, 1024, True,
        0.86, 0.10, 0.80, strip_neutral_shadow=True, shadow_lum_thresh=0.72, shadow_sat_thresh=0.12, allow_interior_holes=True
    )
    c_r, c_g, c_b = cy_rgb[:, :, 0], cy_rgb[:, :, 1], cy_rgb[:, :, 2]
    c_max = cy_rgb.max(axis=-1)
    c_min = cy_rgb.min(axis=-1)
    c_sat = (c_max - c_min) / np.maximum(1e-4, c_max)
    c_lum = 0.2126 * c_r + 0.7152 * c_g + 0.0722 * c_b
    cy_gap = (c_lum >= 0.76) & (c_sat <= 0.12) & ((c_g - 0.5 * (c_r + c_b)) < 0.03)
    cy_a = np.where(cy_gap, 0.0, cy_a).astype(np.float32)
    cy_bc, cy_ns, cy_ra, cy_st = batch.build_conifer_pbr(
        cy_rgb, cy_a, albedo_gain=0.82, sat_boost=1.08,
        normal_strength=2.1, sss_range=(0.20, 0.60), rough_range=(0.46, 0.72)
    )
    batch.assert_no_bad_maps("CypressSpray", cy_bc, cy_ns, cy_ra)
    base.save_set(OUT_DIR, "T_Single_CypressSpray", cy_bc, cy_ns, cy_ra, cy_st)
    entries.append(("CypressSpray_RealPhoto", cy_bc, cy_ns, cy_ra))

    # 5. Savanna Acacia — 1024x1024 REAL STUDIO MACRO (bipinnate lacy compound frond)
    ac_rgb, ac_a = batch.fit_photo_custom(
        ART / "acacia_bipinnate_leaf_scan_1798162585892.jpg", 1024, 1024, True,
        0.90, 0.085, 0.85, allow_interior_holes=True
    )
    ac_bc, ac_ns, ac_ra, ac_st = batch.build_conifer_pbr(
        ac_rgb, ac_a, albedo_gain=0.82, sat_boost=1.08,
        normal_strength=1.8, sss_range=(0.30, 0.84), rough_range=(0.38, 0.62)
    )
    batch.assert_no_bad_maps("AcaciaSpray", ac_bc, ac_ns, ac_ra)
    base.save_set(OUT_DIR, "T_Single_AcaciaSpray", ac_bc, ac_ns, ac_ra, ac_st)
    entries.append(("AcaciaSpray_RealPhoto", ac_bc, ac_ns, ac_ra))

    # 6. Coast Redwood — 1024x1024 REAL STUDIO MACRO (flat two-ranked glossy needle spray)
    rw_rgb, rw_a = batch.fit_photo_custom(
        ART / "coast_redwood_needle_spray_scan_final_1798162604940.jpg", 1024, 1024, True,
        0.90, 0.085, 0.85, allow_interior_holes=True
    )
    rw_bc, rw_ns, rw_ra, rw_st = batch.build_conifer_pbr(
        rw_rgb, rw_a, albedo_gain=0.82, sat_boost=1.08,
        normal_strength=2.0, sss_range=(0.24, 0.68), rough_range=(0.36, 0.62)
    )
    batch.assert_no_bad_maps("RedwoodSpray", rw_bc, rw_ns, rw_ra)
    base.save_set(OUT_DIR, "T_Single_RedwoodSpray", rw_bc, rw_ns, rw_ra, rw_st)
    entries.append(("RedwoodSpray_RealPhoto", rw_bc, rw_ns, rw_ra))

    base.make_contact_sheet(ART / "scratch" / "upgraded_single_leaves_sheet.png", entries)


if __name__ == "__main__":
    main()
