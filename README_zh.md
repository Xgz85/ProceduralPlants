# ProceduralFoliageTree — UE 5.9 写实级四季程序化树木插件

面向 **Unreal Engine 5.9**（兼容 UE 5.5+ 现代管线）的双模块 C++ 插件（`ProceduralTreeRuntime` + `ProceduralTreeEditor` + `Shaders/` HLSL 函数库 + `Tests/` 纯 C++ 单元测试）。

---

## 核心特性

1. **双阶段“生成—实例化”严格解耦**
   - **Editor 生成与烘焙层**：`UTreeSpeciesDataAsset` + 随机种子在后台多线程生成高精度骨架、树皮/板根/枝领、叶序枝叶/花果、语义多级 LOD0–LOD4（或 UE 5.9 Nanite Foliage）、八面体 Impostor 与枝簇卡图集、简化胶囊碰撞体，并一键烘焙为标准 `UStaticMesh` 及变体池 `UTreeVariantPoolAsset`。
   - **Runtime 大规模实例化层**：零单树 `Tick`、零运行期网格重建、零单树 `ProceduralMeshComponent`；通过 UE 5.9 PCG 自定义节点与 HISM/ISM 批量实例化，结合全局 `UClimateSeasonSubsystem` → `MPC_ClimateSeason` 与 8 通道 `PID[0..7]` 在 GPU 端驱动四季、海拔温差、落叶、积雪与风场。

2. **植物学混合生长引擎（v2.0 写实架构与 9 大真实树种）**
   - **8 种植物学树型建筑模型（Botanical Architecture Models）**：`DeliquescentSpreading`（宽冠阔叶）、`TieredCloudPine`（迎客松/古松层叠云片）、`ExcurrentWhorlConifer`（高山云杉尖塔轮生）、`PendulousWeeping`（垂柳瀑布帘幕）、`MultiStemClump`（多干白桦丛生）、`BanyanAerialProp`（古榕气生支柱根与大板根）、`VaseOrnamental`（花瓶形红枫/樱花）、`GnarledDeadwood`（苍劲枯木）。
   - **空间定殖 + 生物向性 + Catmull-Rom 枝干平滑**：多子冠叶云（Multi-Lobe Sub-Crowns）、3D 蜿蜒地表匍匐板根（Surface Roots）、古榕垂直气生根（Aerial Prop Roots）、垂柳下垂枝条、精确达芬奇管道模型（$r_{\text{parent}}^p = \sum r_{\text{child}}^p$）与障碍避让偏冠。
   - **零外部美术依赖的纯 C++ 1024×1024 PBR 纹理合成器（`FBotanicalTextureSynthesizer`）**：
     - **4 套无缝周期树皮 PBR 贴图集**（Albedo + DirectX 法线 + ORM/Height）：纵裂阔叶皮、鳞片松柏皮、白桦横纹皮孔剥落皮、扭曲古木纤维皮；
     - **8 套 2×2 MSAA + 10-pass 边缘扩张叶序枝条贴图集**（BaseColor+Alpha + 叶脉法线+SSS 厚度 + Roughness/AO/木质枝干遮罩）：五裂橡叶枝、五裂鸡爪枫、松针扇簇、云杉羽针、垂柳悬垂枝、锯齿白桦枝、榕树革质叶、五瓣樱花簇；
     - 搭配 `ELeafGeometryMode::BotanicalSprigCluster` 3D 双曲面交叉枝条扇叶与内冠 AO，彻底告别廉价纯色几何片。
   - **内置 9 套真实世界树种预设**：**高大阔叶橡树（BroadleafOak）**、**黄山古松（AncientPine）**、**盘根古榕（AncientBanyan）**、**风化枯木（DeadwoodSapling）**、**日本红枫（JapaneseMaple）**、**高山云杉（AlpineSpruce）**、**垂柳（WeepingWillow）**、**多干白桦（SilverBirch）**、**春樱（SakuraCherry）**。

3. **零跳变语义 LOD / 零 WPO 八面体 Impostor / UE 5.9 Nanite**
   - **Classic 模式（严格保留每级语义网格与 SectionInfoMap 材质槽）**：LOD0（全精细 3D 枝叶与板根）→ LOD1（内冠盲枝裁剪 + 外叶面积守恒补偿，实测面积保留 ~95%）→ LOD2（简化骨架 + 离屏烘焙 3D 交叉枝叶簇卡）→ LOD3 / LOD4（**零 WPO 双正交 4 面交叉八面体 Impostor**，结合 `SampleGrad` + `NeverStream` + 视角中缝平滑淡出与背面 UV 翻转，保证 5m 到 1.65km 任意距离 1:1 接地贴合且零 VSM 阴影缓存失效）。
   - **UE 5.9 Nanite Foliage 模式**：通过 `UStaticMesh::SetNaniteSettings` 支持 `ENaniteShapePreservation::Voxelize` 与 `PreserveArea`。
   - **物理物候与四季动态演变**：树皮裂缝 3D FBM 苔藓、团块积雪、独立高速深度/阴影落叶裁剪节点（`PFT_EvaluateFoliageOpacityMask`）：春季樱花盛放、夏季浓绿透光 SSS、秋季红金渐变、寒冬落叶树 100% 落叶露出挂雪 3D 枯枝而松柏常青积雪。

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
2. 在编辑器顶部菜单点击 **Tools → Procedural Foliage Tree → 1. Initialize Core Tree Assets**，一键自动合成并保存 4 套 1024×1024 无缝树皮 PBR 贴图集、8 套 1024×1024 植物学枝叶/针叶/樱花贴图集、`MPC_ClimateSeason`、4 套主材质与全部 **9 套预设 `UTreeSpeciesDataAsset`**。
3. 拖入 `AProceduralTreePreviewActor`，选择 9 大树种预设，实时拖动参数、种子、季节日期、温度与积雪滑块预览效果；点击 **Bake High-Res StaticMesh + Impostor** 或 **Batch Generate Variant Pool** 一键导出资产。
4. 在 PCG 图中串联 **`Procedural Tree Scatter & Climate Enrich`** → **`Procedural Tree HISM/ISM Spawner (VSM-Safe)`**，绑定烘焙好的 `UTreeVariantPoolAsset` 即可大规模铺设开放世界森林。
5. 点击 **Tools → Procedural Foliage Tree → 2/3. Spawn 20,000-Tree Benchmark Forest** 一键构建 **4 物种多海拔生态带 2 万棵山地森林**（谷地橡树/红枫 → 中坡多干白桦 → 高山雪峰云杉，附带程序化森林地表 PBR 材质），配合以下控制台命令验收性能：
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
