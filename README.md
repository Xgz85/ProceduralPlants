<div align="center">

# ProceduralFoliageTree (ProceduralPlants)

**Botanically Realistic Trees, Xianxia/Fantasy Colossal Wonder Trees, Procedural Flowers & Large-Scale Seasonal Forest Ecosystem for Unreal Engine 5.9+**

**English** | [简体中文](README_zh.md)

[![Unreal Engine](https://img.shields.io/badge/Unreal%20Engine-5.9%2B-0E1128?logo=unrealengine&logoColor=white)](https://www.unrealengine.com/)
[![C++20](https://img.shields.io/badge/C%2B%2B-Pure%20Core%20%2B%20UE%20Plugin-00599C?logo=cplusplus&logoColor=white)](#architecture)
[![Shaders](https://img.shields.io/badge/HLSL-Botanical%20PBR%20%2B%20VSM%20Safe-2E7D32)](#multi-method-procedural-geometry-engines)
[![Tests](https://img.shields.io/badge/CTest-Pure%20C%2B%2B%20Unit%20Tests-4CAF50)](#building--unit-tests)

<br/>

<img src="docs/images/08_mid_forest_ground_meadow.jpg" alt="Ground-Level Forest Floor & Meadow" width="100%"/>
<sub><i>Ground-level view inside the 20,000-tree mountain forest (<code>ALandscape</code> + GPU <code>LandscapeGrassOutput</code> + multi-species HISM canopies + physically calibrated leaf optics), rendered live in Unreal Engine 5.9.</i></sub>

</div>

---

## Highlights

- **36 Procedural Botanical Archetypes (Pure C++ Core, Zero External Meshes Required)**
  - **15 Realistic Trees**: Broadleaf Oak, Ancient Pine, Ancient Banyan (buttress & aerial prop roots), Japanese Maple, Alpine Spruce, Weeping Willow, Silver Birch, Sakura Cherry, Ginkgo Biloba, Columnar Cypress, African Acacia, Coconut Palm, Baobab, Giant Redwood, and Gnarled Deadwood.
  - **4 Seed-Driven Colossal Wonder Trees (100m+ World Landmarks)**: Golden Sacred Erdtree, Xianxia Jianmu World Tree, Immortal Spirit Peach Tree, and Astral Spirit World Tree—complete with cathedral root arches, braided trunks, luminous bark-fissure meridians, hanging light tendrils, and orbiting HDR spirit orbs.
  - **17 Pure-3D Procedural Flowers (Zero Alpha Overdraw, `BLEND_Opaque`)**: 14 realistic/Eastern classics (Rose, Peony, Tulip, Sacred Lotus, Sunflower, Oriental Lily, Moth Orchid, Morning Glory, Lily of the Valley, Lavender, Hydrangea, Oxeye Daisy, Silk Poppy, Red Spider Lily) + **3 Xianxia Luminous Spirit Flowers** (Nine-Petal Golden Spirit Lotus, Starlight Spirit Orchid, Netherworld Spirit Lily).
- **Strict Two-Stage "Generate-and-Bake → Large-Scale Runtime Instancing" Architecture**
  - **Zero per-tree `Tick`**, zero runtime mesh reconstruction, zero per-tree `ProceduralMeshComponent`.
  - Automated multi-LOD (`LOD0`–`LOD4`) baking, UE 5.9 **Nanite Foliage / 3D Micro-Clusters**, and **zero-WPO 3D crossed octahedral impostors** with horizontal top-crown aerial caps (eliminates distant "sphere blob" artifacts from steep overhead angles).
  - VSM-safe hierarchical wind WPO (`WorldPositionOffsetDisableDistance` + `ShadowCacheInvalidationBehavior`), 8-channel `PID[0..7]` per-instance variation, and global `MPC_ClimateSeason` driving spring bloom, summer lushness, autumn gradients, winter deciduous leaf drop, and altitude-aware snow accumulation.
- **Physically Calibrated Botanical Cuticle Optics & Procedural Leaf Venation**
  - `TwoSidedSign` adaxial/abaxial separation (waxy upper cuticle vs. matte stomatal leaf underside), cavity-occluded `Specular` + wired `AmbientOcclusion`, `bNormalCurvatureToRoughness = true` anti-aliasing, and autumn foliage drying.
  - Family-authentic procedural flower leaf venation & analytical normal relief: dicot pinnate veins + quilted mesophyll pillows + Voronoi tertiary net-veins, monocot parallel ribs, and 18+36 bifurcating radial lotus pad veins (superhydrophobic Lotus Effect).
- **Ground Ecology & Open-World Landscape Pipeline**
  - Procedural 4-biome `ALandscape` + GPU-streamed `LandscapeGrassOutput`, plus HISM meadows, ferns, wildflowers, boulders, root-collar litter, and mulch masks.

---

## Visual Showcase

### 1. Ground-Level & Near Views

<table>
  <tr>
    <td align="center" width="50%">
      <img src="docs/images/09_mid_sakura_willow_meadow.jpg" alt="Weeping Willow, Sakura & Maple over Meadow" width="100%"/><br/>
      <b>Weeping Willow, Sakura & Maple over Meadow</b><br/>
      <sub><i>Multi-layer ground ecology with wildflowers, dappled shadows & wind-reactive canopies.</i></sub>
    </td>
    <td align="center" width="50%">
      <img src="docs/images/10_mid_banyan_roots_ferns.jpg" alt="Ancient Banyan Buttress/Aerial Roots & Woodland Ferns" width="100%"/><br/>
      <b>Ancient Banyan Roots & Woodland Ferns</b><br/>
      <sub><i>Sculpted 3D surface roots, vertical aerial prop roots, fissured bark & understory ferns.</i></sub>
    </td>
  </tr>
  <tr>
    <td align="center" width="50%">
      <img src="docs/images/11_mid_mythic_golden_erdtree.jpg" alt="Golden Sacred Erdtree (120m Seed-Driven Hero)" width="100%"/><br/>
      <b>Golden Sacred Erdtree (120m Seed-Driven Hero)</b><br/>
      <sub><i>Braided monumental trunk, cathedral root arches, gilded foliage & drifting spirit motes.</i></sub>
    </td>
    <td align="center" width="50%">
      <img src="docs/images/12_mid_mythic_jianmu_worldtree.jpg" alt="Xianxia Jianmu World Tree" width="100%"/><br/>
      <b>Xianxia Jianmu World Tree</b><br/>
      <sub><i>Layered jade cloud canopy with glowing bark-fissure meridians & hanging spirit tendrils.</i></sub>
    </td>
  </tr>
</table>

---

### 2. Close-Up & Macro Details (Nanite 3D Leaves, Pure-3D Flowers & Botanical Venation)

<table>
  <tr>
    <td align="center" width="50%">
      <img src="docs/images/13_macro_oak_3d_foliage.jpg" alt="Nanite 3D Broadleaf Oak Foliage Macro" width="100%"/><br/>
      <b>Nanite 3D Broadleaf Oak Foliage Macro</b><br/>
      <sub><i>Individual 3D lobed oak leaves with veined relief & translucent backlit SSS.</i></sub>
    </td>
    <td align="center" width="50%">
      <img src="docs/images/14_macro_sakura_3d_blossoms.jpg" alt="Nanite 3D Spring Sakura Blossoms Macro" width="100%"/><br/>
      <b>Nanite 3D Spring Sakura Blossoms Macro</b><br/>
      <sub><i>Clustered 3D five-petal cherry blossoms transitioning smoothly to green summer leaves.</i></sub>
    </td>
  </tr>
  <tr>
    <td align="center" width="50%">
      <img src="docs/images/15_macro_lotus_pond_velvet.jpg" alt="Sacred Lotus Pond Macro" width="100%"/><br/>
      <b>Sacred Lotus Pond — Superhydrophobic Velvet Pads</b><br/>
      <sub><i>M3 spiral pointed petals, conical seedpod & 18+36 bifurcating radial lotus pad veins.</i></sub>
    </td>
    <td align="center" width="50%">
      <img src="docs/images/16_macro_rose_peony_optics.jpg" alt="Spiral Velvet Rose & Ruffled Silk Peony Macro" width="100%"/><br/>
      <b>Spiral Velvet Rose & Ruffled Silk Peony Macro</b><br/>
      <sub><i>High-centered involute Rose petals, M2 buckled Peony silk & reticulated pinnate foliage.</i></sub>
    </td>
  </tr>
  <tr>
    <td align="center" width="50%">
      <img src="docs/images/17_macro_sunflower_hydrangea.jpg" alt="Sunflower & Hydrangea Macro" width="100%"/><br/>
      <b>Vogel 160-Seed Sunflower & Multi-Hue Hydrangea</b><br/>
      <sub><i>3D Fibonacci seed disc, quilted pinnate heart leaves, fluted stems & pH-shifted globes.</i></sub>
    </td>
    <td align="center" width="50%">
      <img src="docs/images/18_macro_morningglory_spiderlily.jpg" alt="Morning Glory & Red Spider Lily Macro" width="100%"/><br/>
      <b>5-Rib Trumpet Morning Glory & Red Spider Lily</b><br/>
      <sub><i>M4 polar revolution trumpet loft & recurved crimson tepals with gossamer filaments.</i></sub>
    </td>
  </tr>
  <tr>
    <td align="center" width="50%">
      <img src="docs/images/19_macro_spirit_flowers_twilight.jpg" alt="3 Xianxia Luminous Spirit Flowers" width="100%"/><br/>
      <b>3 Xianxia Luminous Spirit Flowers (Twilight Glow)</b><br/>
      <sub><i>Starlight Spirit Orchid, Nine-Petal Golden Spirit Lotus & Netherworld Spirit Lily.</i></sub>
    </td>
    <td align="center" width="50%">
      <img src="docs/images/20_macro_mythic_cathedral_arch.jpg" alt="Colossal Wonder Tree Meridian Root Arch" width="100%"/><br/>
      <b>Colossal Wonder Tree — Meridian Root Arch Close-Up</b><br/>
      <sub><i>3D braided cathedral root arches with pulsing bark-fissure meridians & floating orbs.</i></sub>
    </td>
  </tr>
</table>

---

### 3. Wide & Distant Views (20k Forest Panoramas, Botanical Garden & Four Seasons)

<table>
  <tr>
    <td align="center" width="50%">
      <img src="docs/images/00_hero_forest_panorama.jpg" alt="20,000-Tree Multi-Altitude Mountain Forest Panorama" width="100%"/><br/>
      <b>20,000-Tree Multi-Altitude Mountain Forest Panorama</b><br/>
      <sub><i>4-species elevation biomes (Oak/Maple → Birch → Alpine Spruce) with altitude snowline.</i></sub>
    </td>
    <td align="center" width="50%">
      <img src="docs/images/01_wide_20k_forest_aerial.jpg" alt="20k Forest Steep Aerial View" width="100%"/><br/>
      <b>20k Forest — Steep Aerial View (<code>58°</code> Elevation)</b><br/>
      <sub><i>Zero-WPO octahedral impostors with horizontal top-crown aerial cap & 5 variants/species.</i></sub>
    </td>
  </tr>
  <tr>
    <td align="center" width="50%">
      <img src="docs/images/07_mid_forest_valley_lod.jpg" alt="20k Forest Valley Seamless LOD Transition" width="100%"/><br/>
      <b>Autumn Valley Overlook — Seamless <code>LOD1 → LOD2 → LOD3</code></b><br/>
      <sub><i>Per-instance hue/value mosaic & non-uniform aspect scaling eliminate forest repetition.</i></sub>
    </td>
    <td align="center" width="50%">
      <img src="docs/images/02_wide_flowers_garden_panorama.jpg" alt="Botanical & Xianxia Spirit Flower Garden Panorama" width="100%"/><br/>
      <b>Botanical & Xianxia Spirit Flower Garden (17 Species)</b><br/>
      <sub><i>Central lotus pond, 13 botanical beds, wildflower meadow & dark basalt Spirit Sanctuary.</i></sub>
    </td>
  </tr>
  <tr>
    <td align="center" colspan="2">
      <img src="docs/images/03_wide_mythic_wonders_twilight.jpg" alt="4 Colossal Xianxia / Fantasy Wonder Trees Twilight Panorama" width="100%"/><br/>
      <b>4 Colossal Xianxia / Fantasy Wonder Trees (100m+ Twilight Panorama)</b><br/>
      <sub><i>Astral Spirit World Tree · Immortal Spirit Peach · Xianxia Jianmu World Tree · Golden Sacred Erdtree.</i></sub>
    </td>
  </tr>
</table>

<table>
  <tr>
    <td align="center" width="33.3%">
      <img src="docs/images/04_wide_seasons_summer.jpg" alt="Summer" width="100%"/><br/>
      <b>Summer (<code>22°C</code>)</b><br/>
      <sub><i>Lush backlit SSS foliage</i></sub>
    </td>
    <td align="center" width="33.3%">
      <img src="docs/images/05_wide_seasons_autumn.jpg" alt="Autumn" width="100%"/><br/>
      <b>Autumn (<code>9°C</code>)</b><br/>
      <sub><i>Dappled gold & crimson drying</i></sub>
    </td>
    <td align="center" width="33.3%">
      <img src="docs/images/06_wide_seasons_winter.jpg" alt="Winter" width="100%"/><br/>
      <b>Winter (<code>-5°C</code>)</b><br/>
      <sub><i>Deciduous leaf drop & snowpack</i></sub>
    </td>
  </tr>
</table>

---

## Architecture

### Modular Layout

```text
ProceduralPlants/
├── ProceduralFoliageTree.uplugin
├── CMakeLists.txt                       # Standalone pure-C++ build & CTest harness
├── Shaders/Private/
│   ├── ProceduralFoliageTreeCommon.ush  # Shared math, PID unpacking & distance fades
│   ├── TreeWind.ush                     # VSM-safe hierarchical trunk/branch/leaf wind WPO
│   ├── TreePhenologyClimate.ush         # Seasons, altitude snow, cavity AO & leaf cuticle PBR
│   ├── TreeOctahedralImpostor.ush       # Zero-WPO 3D crossed + aerial-cap octahedral impostor
│   ├── FlowerShading.ush                # 3-stop petal pigments, veins, speckles, Lotus pads & spirit glow
│   └── GroundEcology.ush                # Seasonal grass, fern, wildflower & forest-floor shading
├── Source/
│   ├── ProceduralTreeRuntime/
│   │   ├── Public|Private/Core/         # Pure-C++ UE-free kernels (TreeSkeleton, TreeMesh, FlowerMesh,
│   │   │                                # OctahedralImpostorBaker, BotanicalTextureSynthesizer)
│   │   ├── Public|Private/Data/         # UTreeSpeciesDataAsset, UFlowerSpeciesDataAsset, UTreeVariantPoolAsset
│   │   ├── Public|Private/Climate/      # UClimateSeasonSubsystem -> MPC_ClimateSeason
│   │   ├── Public|Private/PCG/          # PCG Scatter & VSM-safe HISM/ISM Spawner nodes
│   │   └── Public|Private/Runtime/      # TreeStaticMeshBuilder, ForestComponent, BudgetSubsystem
│   └── ProceduralTreeEditor/
│       ├── Public|Private/Baking/       # TreeAssetFactory, TreeStaticMeshExporter, FlowerAssetBuilder,
│       │                                # ProceduralTreeEditorLibrary (Blueprint & Python automation API)
│       ├── Public|Private/Benchmark/    # 20k Forest Builder & GroundEcology/Landscape Builder
│       └── Public|Private/Preview|UI/   # AProceduralTreePreviewActor & Details Customizations
├── Tests/TreeCoreTests.cpp              # Pure-C++ automated unit tests (all tree & 17 flower presets)
├── Tools/PftExportMain.cpp              # Standalone headless CLI exporter
└── docs/images/                         # Showcase screenshots
```

### Multi-Method Procedural Geometry Engines

| System | Geometric Methods | Optimization & Rendering |
| :--- | :--- | :--- |
| **Trees (`TreeSkeletonGenerator` + `TreeMeshBuilder`)** | Space Colonization + Biotropism + Catmull-Rom splines, Da Vinci pipe-model radii ($r_p^n = \sum r_c^n$), multi-lobe sub-crowns, 3D surface & aerial prop roots, 8 botanical architecture models + 4 colossal wonder archetypes | Semantic `LOD0`–`LOD4`, UE 5.9 Nanite 3D micro-clusters, zero-WPO crossed octahedral impostors with horizontal aerial cap, automatic capsule collision |
| **Flowers (`FlowerMeshBuilder`)** | **M1** Parametric dual-curvature cupped grid · **M2** Differential edge buckling/ruffles · **M3** Golden-angle logarithmic spiral & involute roll · **M4** Polar trumpet/bell loft · **M5** Bilateral zygomorphic orchid & labellum · **M6** Vogel Fibonacci seed disc, lotus seedpod, 6 inflorescences & 6 3D leaf styles · **M7** Semantic `LOD0`/`LOD1`/`LOD2` + multi-plant clumps | **100% Opaque (`BLEND_Opaque`)**, zero alpha cutout overdraw, `MSM_TwoSidedFoliage`, zero-Tick HISM meadows |
| **Botanical Cuticle Optics & Climate Shading** | Procedural 1024×1024 bark/leaf PBR synthesizer (`FBotanicalTextureSynthesizer`), `TwoSidedSign` adaxial/abaxial split, cavity-occluded `Specular` + `AmbientOcclusion`, `bNormalCurvatureToRoughness = true` | GPU-driven seasons & snow via `MPC_ClimateSeason`, 8-channel `PID[0..7]`, strict VSM shadow-cache preservation (`WPODisableDistance`) |

---

## Vertex Color & Per-Instance Custom Data (`PID`) Reference

| Channel | Tree Bark Slot | Tree Foliage / Blossom Slot | Flower Petal / Leaf Slots |
| :--- | :--- | :--- | :--- |
| `VertexColor.R` | Trunk sway weight (`0..1`) | Inherited trunk sway | Stem wind sway weight (`0..1`) |
| `VertexColor.G` | Branch sway weight (`0..1`) | Inherited branch sway | Petal/leaf edge flutter (`0..1`) |
| `VertexColor.B` | Root-collar moss mask (`1` root → `0` top) | Leaf-tip flutter (`0` petiole → `1` tip) | Crevice / structural AO (`0..1`) |
| `VertexColor.A` | Branch-collar / canopy AO (`0..1`) | Deterministic phenology/leaf-drop order (`0..1`) | Per-petal/floret hue hash (`0..1`) |

| `PID` Index | Parameter | Description |
| :--- | :--- | :--- |
| `PID[0]` | `TreeColorSeed` | Per-instance foliage/bark tint & value diversity (`0..1`) |
| `PID[1]` | `WindPhaseOffset` | Desynchronized gust phase (`0..2π`) |
| `PID[2]` | `LocalTempOffsetC` | Microclimate temperature offset (combined with world-Z altitude lapse rate in GPU) |
| `PID[3]` | `PhenologyOffset` | Per-tree seasonal lead/lag offset (`-0.15..+0.15`) |
| `PID[4]` | `HealthVitality` | Tree vitality (`0` dead/sparse → `1` lush; also drives dry leaf roughness) |
| `PID[5]` | `SnowExposure` | Snow accumulation exposure factor (`0..1`) |
| `PID[6]` | `NormalizedAge` | Normalized age (trunk stiffness & moss progression) |
| `PID[7]` | `BarkMossOverride` | Per-instance moss intensity multiplier |

---

## Quick Start (Unreal Engine 5.9+)

### 1. Install Plugin
Copy or clone this repository into your Unreal project's `Plugins/ProceduralFoliageTree` directory and enable the plugin (requires built-in `PCG` and `ProceduralMeshComponent` plugins).

### 2. Initialize Assets & Preview in Editor
- **Core Trees & Presets**: `Tools → Procedural Foliage Tree → 1. Initialize Core Tree Assets` (synthesizes PBR bark/foliage atlases, `MPC_ClimateSeason`, master materials, and all 19 tree/wonder `UTreeSpeciesDataAsset` presets).
- **Interactive Preview**: Place `AProceduralTreePreviewActor` in any level to iterate on species, random seeds, season day, temperature, wind, and snow in real time, then click **Bake High-Res StaticMesh + Impostor** or **Batch Generate Variant Pool**.
- **20,000-Tree Mountain Forest Benchmark**: Call `Tools → Procedural Foliage Tree → Spawn 20,000-Tree Benchmark Forest` (or Python `unreal.ProceduralTreeEditorLibrary.spawn_benchmark_forest(...)` + `build_benchmark_landscape_and_grass(...)`).
- **17-Species Botanical & Spirit Flower Showcase**: Call Blueprint/Python `unreal.ProceduralTreeEditorLibrary.build_flowers_showcase_level(world, "/Game/ProceduralTrees")` or bake any preset with `bake_flower_preset_mesh(...)`.

### 3. Runtime Performance & VSM Console Variables
```text
r.ProceduralTree.WPODisableDistance 4000
r.ProceduralTree.FreezeFarWindForVSM 1
r.ProceduralTree.SSSDisableDistance 6000
r.ProceduralTree.DetailNormalDisableDistance 3500
r.ProceduralTree.CullDistanceScale 1.0
```

---

## Building & Unit Tests

### Pure-C++ Core Unit Tests (CMake + CTest, No UE Required)
```bash
cmake -S . -B build_tests
cmake --build build_tests -j
ctest --test-dir build_tests --output-on-failure
```
Validates deterministic skeleton generation, branch continuity, LOD0–LOD4 monotonic reduction, octahedral impostor baking, and all 17 procedural flower species (geometry bounds, normals, bud-vs-bloom curling, and Spirit Flower aura slots).

### Unreal Engine 5.9 Plugin Build (UAT)
```bash
/path/to/UE_5.9/Engine/Build/BatchFiles/RunUAT.sh BuildPlugin \
  -Plugin="$(pwd)/ProceduralFoliageTree.uplugin" \
  -Package=/tmp/ProceduralFoliageTree_Staged \
  -TargetPlatforms=Linux -Rocket
```
