# ProceduralFoliageTree — UE 5.9 写实级四季程序化树木插件

面向 **Unreal Engine 5.9**（兼容 UE 5.5+ 现代管线）的双模块 C++ 插件（`ProceduralTreeRuntime` + `ProceduralTreeEditor` + `Shaders/` HLSL 函数库 + `Tests/` 纯 C++ 单元测试）。

---

## 核心特性

1. **双阶段“生成—实例化”严格解耦**
   - **Editor 生成与烘焙层**：`UTreeSpeciesDataAsset` + 随机种子在后台多线程生成高精度骨架、树皮/板根/枝领、叶序枝叶/花果、语义多级 LOD0–LOD4（或 UE 5.9 Nanite Foliage）、八面体 Impostor 与枝簇卡图集、简化胶囊碰撞体，并一键烘焙为标准 `UStaticMesh` 及变体池 `UTreeVariantPoolAsset`。
   - **Runtime 大规模实例化层**：零单树 `Tick`、零运行期网格重建、零单树 `ProceduralMeshComponent`；通过 UE 5.9 PCG 自定义节点与 HISM/ISM 批量实例化，结合全局 `UClimateSeasonSubsystem` → `MPC_ClimateSeason` 与 8 通道 `PID[0..7]` 在 GPU 端驱动四季、海拔温差、落叶、积雪与风场。

2. **植物学混合生长引擎**
   - **Space Colonization + 生物向性**：3D 空间哈希加速空间定殖 + 向光性（Phototropism）+ 向地性下垂与末梢微翘（Gravitropism & Tip Recovery）+ 内冠自修剪（Self-Pruning）+ 可选环境障碍避让（悬崖/墙体偏冠）。
   - **精确达芬奇管道模型（Pipe Model）**：$r_{\text{parent}}^p = \sum r_{\text{child}}^p$（截面积守恒误差 `< 1e-3`）。
   - **真实树干与枝叶**：多瓣板根（Root Flare / Buttress）+ 斜坡向下扎根裙边（杜绝浮空）+ 无缝柱面 UV + 分叉枝领平滑融合（Branch Collar Weld）+ 5 种真实叶序（互生/对生/轮生/137.5° 黄金角/松针簇）+ 双叶模（`OpaqueSolidLeaf` 实体叶零 Overdraw / `TightCutoutCard` 紧贴轮廓叶卡）+ 树冠半球法线柔化（Canopy Normal Transfer）。
   - 内置 4 套典型写实预设：**高大阔叶乔木（BroadleafOak）**、**古松/悬崖松（AncientPine）**、**盘根古榕（AncientBanyan）**、**枯枝/幼林（DeadwoodSapling）**。

3. **零跳变 LOD / 八面体 Impostor / UE 5.9 Nanite**
   - **Classic 模式**：LOD0（全细节）→ LOD1（内冠盲枝裁剪 + 外叶面积守恒补偿，实测面积保留 ~95%）→ LOD2（主干主枝 + 离屏烘焙 3D 交叉枝叶簇卡）→ LOD3（4 面交叉八面体 Impostor）/ LOD4（2 面八面体 Impostor），全材质强制启用 `DitheredLODTransition`。
   - **UE 5.9 Nanite Foliage 模式**：通过 `UStaticMesh::SetNaniteSettings` 支持 `ENaniteShapePreservation::Voxelize`（UE 5.9 实叶树推荐）与 `PreserveArea`。
   - **Impostor 四季同步**：烘焙输出的 `MaskSSS` 贴图 `R` 通道区分树皮/叶片/花果、`B` 通道保留物候次序，保证 5m 到 5km 远近四季、落叶与积雪完全同步无色差。

4. **大规模性能红线与 VSM 防护**
   - 所有 HISM/ISM 与 PCG Spawner 强制设置 `WorldPositionOffsetDisableDistance`（默认 `4000 cm`，受 `r.ProceduralTree.WPODisableDistance` 控制）与 `ShadowCacheInvalidationBehavior`，防止风场 WPO 触发 Virtual Shadow Maps 阴影页全图每帧失效。
   - Nanite 变体自动优选普通 `ISM`（GPU Scene 视锥+Hi-Z 剔除，零 HISM CPU 集群开销）；经典 LOD 变体使用 `HISM`（层级 BVH 视锥+遮挡剔除）。

---

## 顶点色 & PID 通道速查

| 通道 | Bark（树皮槽） | Foliage / Blossom（枝叶花果槽） |
|---|---|---|
| `VertexColor.R` | 主干风摆权重 (`0..1`) | 继承主干风摆权重 |
| `VertexColor.G` | 分枝摆动权重 (`0..1`) | 继承分枝摆动权重 |
| `VertexColor.B` | 根颈苔藓遮罩 (`1=根 -> 0=上部`) | 叶片末梢高频颤动权重 (`0=叶柄 -> 1=叶尖`) |
| `VertexColor.A` | 枝领/内冠 AO (`0..1`) | 单叶确定性变色与落叶次序 (`0..1`) |

| PID 索引 | 语义 | 说明 |
|---|---|---|
| `PID[0]` | `TreeColorSeed` | 单树色偏/明度微调 (`0..1`) |
| `PID[1]` | `WindPhaseOffset` | 单树阵风相位错峰 (`0..2π`) |
| `PID[2]` | `LocalTempOffsetC` | 局部坡向/微气候温差（海拔直减由世界 Z 在 GPU 实时计算） |
| `PID[3]` | `PhenologyOffset` | 单树物候提前/滞后偏移 (`-0.15..+0.15`) |
| `PID[4]` | `HealthVitality` | 枯荣健康度 (`0=枯枝, 1=繁茂`) |
| `PID[5]` | `SnowExposure` | 积雪暴露系数 (`0..1`) |
| `PID[6]` | `NormalizedAge` | 树龄归一化（影响刚度与苔藓） |
| `PID[7]` | `BarkMossOverride` | 根部苔藓混合强度 |

---

## 快速上手（UE 5.9 Editor）

1. 将本目录复制到工程的 `Plugins/ProceduralFoliageTree` 并启用插件（依赖引擎内置 `PCG` 与 `ProceduralMeshComponent`）。
2. 在编辑器顶部菜单点击 **Tools → Procedural Foliage Tree → 1. Initialize Core Tree Assets**，一键生成 `MPC_ClimateSeason`、4 套主材质与 4 套预设 `UTreeSpeciesDataAsset`。
3. 拖入 `AProceduralTreePreviewActor`，选择树种预设，实时拖动参数、种子、季节日期、温度与积雪滑块预览效果；点击 **Bake High-Res StaticMesh + Impostor** 或 **Batch Generate Variant Pool** 一键导出资产。
4. 在 PCG 图中串联 **`Procedural Tree Scatter & Climate Enrich`** → **`Procedural Tree HISM/ISM Spawner (VSM-Safe)`**，绑定烘焙好的 `UTreeVariantPoolAsset` 即可大规模铺设开放世界森林。
5. 点击 **Tools → Procedural Foliage Tree → 2/3. Spawn 20,000-Tree Benchmark Forest** 一键构建多海拔 2 万棵压测森林，配合以下控制台命令验收性能：
   - `stat unit` / `stat rhi` / `stat nanite` / `stat shadowrendering`
   - `r.Shadow.Virtual.ShowStats 1`（验证远景树 VSM 阴影页保持高缓存命中）
   - `r.ProceduralTree.WPODisableDistance 4000`
   - `r.ProceduralTree.FreezeFarWindForVSM 1`
   - `r.ProceduralTree.SSSDisableDistance 6000`
   - `r.ProceduralTree.DetailNormalDisableDistance 3500`
   - `r.ProceduralTree.CullDistanceScale 1.0`

---

## 构建与自动化单元测试

### 纯 C++ 核心算法单元测试（CMake + CTest）
```bash
cmake -S . -B build_tests
cmake --build build_tests -j
ctest --test-dir build_tests --output-on-failure
```

### UE 5.9.0 插件全目标编译验证
```bash
/home/xg/Apps/Linux_Unreal_Engine_5.9.0/Engine/Build/BatchFiles/RunUAT.sh BuildPlugin \
  -Plugin="$(pwd)/ProceduralFoliageTree.uplugin" \
  -Package=/tmp/ProceduralFoliageTree_Staged \
  -TargetPlatforms=Linux -Rocket
```
