<div align="center">

# ProceduralFoliageTree（程序化植物与森林生态插件）

**面向 Unreal Engine 5.9+ 的写实树木、修仙/奇幻百米神树、纯 3D 程序化花卉与大规模四季森林生态 C++ 插件**

[English](README.md) | **简体中文**

[![Unreal Engine](https://img.shields.io/badge/Unreal%20Engine-5.9%2B-0E1128?logo=unrealengine&logoColor=white)](https://www.unrealengine.com/)
[![C++20](https://img.shields.io/badge/C%2B%2B-纯核心算法%20%2B%20UE%20双模块-00599C?logo=cplusplus&logoColor=white)](#架构总览)
[![Shaders](https://img.shields.io/badge/HLSL-植物角质层%20PBR%20%2B%20VSM%20防护-2E7D32)](#核心技术架构)
[![Tests](https://img.shields.io/badge/CTest-纯%20C%2B%2B%20单元测试-4CAF50)](#构建与单元测试)

<br/>

<img src="docs/images/08_mid_forest_ground_meadow.jpg" alt="林下地面视角与山地草地" width="100%"/>
<sub><i>UE 5.9 实机渲染：20,000 棵树山地森林地面人眼视角（真实 <code>ALandscape</code> + GPU 流式 <code>LandscapeGrassOutput</code> + 多树种 HISM 树冠与自然角质层叶面光学）。</i></sub>

</div>

---

## 核心亮点

- **36 种内置程序化植物原型（纯 C++ 几何内核，无需外部模型资产）**
  - **15 种写实世界树种**：阔叶橡树、黄山古松、盘根古榕（地表板根 + 垂直气生支柱根）、日本红枫、高山云杉、垂柳、多干白桦、春樱、银杏、意大利柱柏、非洲金合欢、椰子树、猴面包树、巨型红杉、风化枯木。
  - **4 款随机种子驱动的百米级修仙/奇幻超巨型神树**：**黄金圣树**、**太古建木通天神树**、**瑶池仙桃神树**、**苍穹星灵圣树**——支持大教堂级巨型根拱门、盘绕编织树干、树皮裂缝脉冲灵脉、垂挂光须与悬浮 HDR 灵珠。
  - **17 种零 Alpha 过绘纯 3D 程序化花卉（`BLEND_Opaque`）**：14 种写实与东方经典花卉（玫瑰、牡丹、郁金香、荷花、向日葵、百合、蝴蝶兰、牵牛花、铃兰、薰衣草、绣球花、雏菊、虞美人、彼岸花）+ **3 款修仙灵花**（**九瓣金莲**、**星辉幽兰**、**九幽彼岸灵花**）。
- **“离线生成烘焙 → 运行期大规模实例化”严格双阶段解耦**
  - **零单树 `Tick`**、零运行期网格重建、零单树 `ProceduralMeshComponent`。
  - 自动烘焙语义多级 `LOD0`–`LOD4`、UE 5.9 **Nanite Foliage / 3D 微叶簇**，以及带**水平树冠顶盖**的零 WPO 交叉八面体 Impostor（彻底解决高空俯瞰远景树像“一坨球”与同质化复制的问题）。
  - 全链路 **VSM（Virtual Shadow Maps）安全风场**：强制设置 `WorldPositionOffsetDisableDistance` 与 `ShadowCacheInvalidationBehavior`，结合全局 `MPC_ClimateSeason` 与 8 通道 `PID[0..7]` 在 GPU 端驱动四季物候、落叶、海拔积雪与阵风。
- **物理校准的植物角质层光学与程序化叶脉纹理（告别塑料反光）**
  - 接入 `TwoSidedSign` 分离叶片正反面（上表皮微蜡质角质层 vs 下表皮哑光气孔层）、空腔遮蔽调制 `Specular` + 正式接入 `AmbientOcclusion` 引脚、全树叶/花叶/草丛主材质开启 `bNormalCurvatureToRoughness = true` 及秋冬季干枯哑光演化。
  - 花株绿叶按科属拆分三套真实叶脉与解析法线浮雕：双子叶羽状侧脉 + 脉间叶肉微隆起 + Voronoi 网状细脉、单子叶平行脉、盾状荷叶 18+36 二叉辐射脉（超疏水天鹅绒 Lotus Effect）。
- **地面生态与开放世界地形管线**
  - 内置 4 生态带 `ALandscape` + GPU 流式 `LandscapeGrassOutput`，以及 HISM 灌草、林下蕨类、野花海、苔藓巨石与树根腐殖落叶衬景。

---

## 实机渲染效果展示

### 一、近景与地面视角（林间漫游、地面生态与单株神树）

<table>
  <tr>
    <td align="center" width="50%">
      <img src="docs/images/09_mid_sakura_willow_meadow.jpg" alt="垂柳、春樱、红枫与林下野花草坪" width="100%"/><br/>
      <b>垂柳、春樱、红枫与林下野花草坪</b><br/>
      <sub><i>多层地面生态衬景、斑驳树影与实时风场摇曳。</i></sub>
    </td>
    <td align="center" width="50%">
      <img src="docs/images/10_mid_banyan_roots_ferns.jpg" alt="盘根古榕板根气生根与林下蕨类" width="100%"/><br/>
      <b>盘根古榕板根 / 气生根与林下蕨类</b><br/>
      <sub><i>程序化 3D 地表蜿蜒板根、垂直气生支柱根与纵裂古树皮。</i></sub>
    </td>
  </tr>
  <tr>
    <td align="center" width="50%">
      <img src="docs/images/11_mid_mythic_golden_erdtree.jpg" alt="黄金圣树（120m 种子驱动近景）" width="100%"/><br/>
      <b>黄金圣树（120m 种子驱动近景）</b><br/>
      <sub><i>盘绕编织巨干、大教堂根拱、鎏金枝叶与漫天漂浮灵尘。</i></sub>
    </td>
    <td align="center" width="50%">
      <img src="docs/images/12_mid_mythic_jianmu_worldtree.jpg" alt="太古建木通天神树" width="100%"/><br/>
      <b>太古建木通天神树（层叠青玉祥云冠）</b><br/>
      <sub><i>多层青玉华盖树冠、树皮灵脉辉光与悬垂灵丝。</i></sub>
    </td>
  </tr>
</table>

---

### 二、特写与微距细节（Nanite 3D 单叶、纯几何花瓣与真实叶脉纹理）

<table>
  <tr>
    <td align="center" width="50%">
      <img src="docs/images/13_macro_oak_3d_foliage.jpg" alt="UE 5.9 Nanite 3D 橡树阔叶微距" width="100%"/><br/>
      <b>UE 5.9 Nanite 3D 橡树阔叶微距</b><br/>
      <sub><i>独立 3D 裂叶网格、叶脉法线起伏与逆光次表面透光。</i></sub>
    </td>
    <td align="center" width="50%">
      <img src="docs/images/14_macro_sakura_3d_blossoms.jpg" alt="UE 5.9 Nanite 3D 春樱五瓣花簇微距" width="100%"/><br/>
      <b>UE 5.9 Nanite 3D 春樱五瓣花簇微距</b><br/>
      <sub><i>春季繁茂 3D 樱花簇，随物候平滑过渡为盛夏翠绿樱叶。</i></sub>
    </td>
  </tr>
  <tr>
    <td align="center" width="50%">
      <img src="docs/images/15_macro_lotus_pond_velvet.jpg" alt="荷塘特写" width="100%"/><br/>
      <b>荷塘特写 — 尖瓣荷花与超疏水天鹅绒荷叶</b><br/>
      <sub><i>M3 螺旋尖瓣、锥形莲蓬、18+36 二叉辐射脉与零塑料感荷叶。</i></sub>
    </td>
    <td align="center" width="50%">
      <img src="docs/images/16_macro_rose_peony_optics.jpg" alt="玫瑰与牡丹微距" width="100%"/><br/>
      <b>高心螺旋丝绒玫瑰 & 褶皱丝绸牡丹微距</b><br/>
      <sub><i>内卷外翻玫瑰瓣、M2 边缘微分屈曲牡丹花瓣与双子叶羽状网脉叶片。</i></sub>
    </td>
  </tr>
  <tr>
    <td align="center" width="50%">
      <img src="docs/images/17_macro_sunflower_hydrangea.jpg" alt="向日葵与绣球花微距" width="100%"/><br/>
      <b>160 粒 Vogel 黄金角螺旋向日葵 & 多色绣球花</b><br/>
      <sub><i>真 3D 斐波那契花盘、羽状隆起绒毛心叶、纵棱花茎与 pH 渐变花球。</i></sub>
    </td>
    <td align="center" width="50%">
      <img src="docs/images/18_macro_morningglory_spiderlily.jpg" alt="牵牛花与彼岸花微距" width="100%"/><br/>
      <b>5 棱旋转喇叭牵牛花 & 彼岸花长花丝微距</b><br/>
      <sub><i>M4 极坐标放样无缝喇叭冠、强烈反卷绯红花被与纤细拱形长雄蕊。</i></sub>
    </td>
  </tr>
  <tr>
    <td align="center" width="50%">
      <img src="docs/images/19_macro_spirit_flowers_twilight.jpg" alt="3 款修仙灵花圣坛暮色特写" width="100%"/><br/>
      <b>3 款修仙灵花圣坛（暮色自发光特写）</b><br/>
      <sub><i>星辉幽兰、九瓣金莲（辐射金脉灵叶 + 悬浮灵露珠）与九幽彼岸灵花。</i></sub>
    </td>
    <td align="center" width="50%">
      <img src="docs/images/20_macro_mythic_cathedral_arch.jpg" alt="神树根拱特写" width="100%"/><br/>
      <b>超巨型神树 — 树皮灵脉根拱与悬浮灵珠特写</b><br/>
      <sub><i>巨型 3D 根拱门、树皮深缝脉冲灵脉与环绕星辉灵珠。</i></sub>
    </td>
  </tr>
</table>

---

### 三、远视角全景与四季生态（大规模山地森林、百花园与四季演变）

<table>
  <tr>
    <td align="center" width="50%">
      <img src="docs/images/00_hero_forest_panorama.jpg" alt="两万棵树多海拔山地森林全景" width="100%"/><br/>
      <b>20,000 棵树多海拔山地森林全景</b><br/>
      <sub><i>谷地橡树/红枫 → 中坡白桦 → 高山雪线云杉，1728m 真实地形无缝铺设。</i></sub>
    </td>
    <td align="center" width="50%">
      <img src="docs/images/01_wide_20k_forest_aerial.jpg" alt="2万树高空俯瞰视角" width="100%"/><br/>
      <b>2 万树高空俯瞰视角（<code>58°</code> 俯角）</b><br/>
      <sub><i>零 WPO 交叉八面体 Impostor + 水平冠顶平面与每树种 5 变体池，远景不糊球。</i></sub>
    </td>
  </tr>
  <tr>
    <td align="center" width="50%">
      <img src="docs/images/07_mid_forest_valley_lod.jpg" alt="秋谷中景 LOD 过渡" width="100%"/><br/>
      <b>秋谷俯瞰 — <code>LOD1 → LOD2 → LOD3</code> 无缝过渡</b><br/>
      <sub><i>单树色偏马赛克、非均匀宽高比缩放与自然倾斜消除森林“复制粘贴感”。</i></sub>
    </td>
    <td align="center" width="50%">
      <img src="docs/images/02_wide_flowers_garden_panorama.jpg" alt="百花园全景" width="100%"/><br/>
      <b>17 种写实花卉与修仙灵花百花园全景</b><br/>
      <sub><i>中央镜面荷塘、13 座植物学花坛、外围野花海与玄武岩灵花圣坛。</i></sub>
    </td>
  </tr>
  <tr>
    <td align="center" colspan="2">
      <img src="docs/images/03_wide_mythic_wonders_twilight.jpg" alt="4 款修仙奇幻超巨型神树暮色全景" width="100%"/><br/>
      <b>4 款修仙 / 奇幻百米级超巨型神树（暮色全景）</b><br/>
      <sub><i>苍穹星灵圣树 · 瑶池仙桃神树 · 太古建木通天神树 · 黄金圣树。</i></sub>
    </td>
  </tr>
</table>

<table>
  <tr>
    <td align="center" width="33.3%">
      <img src="docs/images/04_wide_seasons_summer.jpg" alt="盛夏" width="100%"/><br/>
      <b>盛夏（<code>22°C</code>）</b><br/>
      <sub><i>浓绿透光 SSS 枝叶</i></sub>
    </td>
    <td align="center" width="33.3%">
      <img src="docs/images/05_wide_seasons_autumn.jpg" alt="深秋" width="100%"/><br/>
      <b>深秋（<code>9°C</code>）</b><br/>
      <sub><i>斑驳红金渐变与干枯哑光</i></sub>
    </td>
    <td align="center" width="33.3%">
      <img src="docs/images/06_wide_seasons_winter.jpg" alt="寒冬" width="100%"/><br/>
      <b>寒冬（<code>-5°C</code>）</b><br/>
      <sub><i>落叶枯枝与常青挂雪</i></sub>
    </td>
  </tr>
</table>

---

## 架构总览

### 目录结构

```text
ProceduralPlants/
├── ProceduralFoliageTree.uplugin
├── CMakeLists.txt                       # 独立纯 C++ 构建与 CTest 单元测试工程
├── Shaders/Private/
│   ├── ProceduralFoliageTreeCommon.ush  # 公共数学、PID 解包与距离平滑衰减
│   ├── TreeWind.ush                     # VSM 安全主干/分枝/叶尖三级层级风场
│   ├── TreePhenologyClimate.ush         # 四季物候、海拔积雪、空腔 AO 与树叶角质层 PBR
│   ├── TreeOctahedralImpostor.ush       # 零 WPO 交叉 + 水平冠顶八面体 Impostor 着色器
│   ├── FlowerShading.ush                # 花瓣三段渐变、花脉、斑点、辐射荷叶脉与灵花发光
│   └── GroundEcology.ush                # 四季草丛、蕨类、野花与森林地表着色器
├── Source/
│   ├── ProceduralTreeRuntime/
│   │   ├── Public|Private/Core/         # 零 UE 依赖纯 C++ 内核（骨架、树木/花卉网格、
│   │   │                                # 八面体 Impostor 烘焙、1024PBR 纹理合成）
│   │   ├── Public|Private/Data/         # UTreeSpeciesDataAsset / UFlowerSpeciesDataAsset / VariantPool
│   │   ├── Public|Private/Climate/      # UClimateSeasonSubsystem → MPC_ClimateSeason
│   │   ├── Public|Private/PCG/          # PCG 撒点气候注入 & VSM 安全 HISM/ISM 生成节点
│   │   └── Public|Private/Runtime/      # TreeStaticMeshBuilder、ForestComponent、预算子系统
│   └── ProceduralTreeEditor/
│       ├── Public|Private/Baking/       # TreeAssetFactory、Exporter、FlowerAssetBuilder、
│       │                                # ProceduralTreeEditorLibrary（蓝图/Python 自动化接口）
│       ├── Public|Private/Benchmark/    # 2 万树森林与 Landscape/地面生态自动构建器
│       └── Public|Private/Preview|UI/   # AProceduralTreePreviewActor 与 Details 定制面板
├── Tests/TreeCoreTests.cpp              # 纯 C++ 自动化单元测试（全树种 + 全 17 种花卉）
├── Tools/PftExportMain.cpp              # 独立命令行无头网格导出工具
└── docs/images/                         # 展示截图资源
```

### 核心技术架构

| 模块 | 几何与算法方案 | 渲染与性能优化 |
| :--- | :--- | :--- |
| **树木系统（`TreeSkeletonGenerator` + `TreeMeshBuilder`）** | 空间定殖 + 生物向性 + Catmull-Rom 样条、达芬奇管道半径模型（$r_p^n = \sum r_c^n$）、多子冠叶云、3D 匍匐板根/气生支柱根、8 大植物建筑模型 + 4 大超巨型神树原型 | 语义多级 `LOD0`–`LOD4`、UE 5.9 Nanite 3D 微叶簇、带水平冠顶的零 WPO 交叉八面体 Impostor、自动简化胶囊碰撞体 |
| **花卉系统（`FlowerMeshBuilder`）** | **M1** 参数化双曲率杯状网格 · **M2** 边缘微分屈曲褶皱 · **M3** 黄金角对数螺旋嵌套与内卷外翻 · **M4** 极坐标喇叭/钟铃放样 · **M5** 两侧对称蝴蝶兰/三裂唇瓣 · **M6** Vogel 斐波那契花盘、锥形莲蓬、6 种花序与 6 种 3D 叶片 · **M7** 语义 `LOD0`/`LOD1`/`LOD2` 与多株花簇 | **100% 不透明（`BLEND_Opaque`）**、零 Alpha 裁剪过绘、`MSM_TwoSidedFoliage` 透光、零 Tick HISM 野花海 |
| **角质层光学与气候着色** | 纯 C++ 1024×1024 PBR 树皮/枝叶合成器、`TwoSidedSign` 正反叶面分离、空腔 AO 调制 `Specular` + `AmbientOcclusion`、`bNormalCurvatureToRoughness = true` | `MPC_ClimateSeason` 全局四季与积雪、8 通道 `PID[0..7]`、强制 `WPODisableDistance` 保护 VSM 阴影页缓存 |

---

## 顶点色与单实例通道（`PID`）速查

| 通道 | 树木树皮槽（Bark） | 树木枝叶/花果槽（Foliage） | 花卉花瓣/花叶槽（Flower） |
| :--- | :--- | :--- | :--- |
| `VertexColor.R` | 主干风摆权重（`0..1`） | 继承主干风摆权重 | 花茎风摆权重（`0..1`） |
| `VertexColor.G` | 分枝摆动权重（`0..1`） | 继承分枝摆动权重 | 花瓣/叶缘颤动权重（`0..1`） |
| `VertexColor.B` | 根颈苔藓遮罩（`1` 根 → `0` 上部） | 叶尖高频颤动（`0` 叶柄 → `1` 叶尖） | 花心/缝隙结构 AO（`0..1`） |
| `VertexColor.A` | 枝领/内冠 AO（`0..1`） | 单叶确定性变色与落叶次序（`0..1`） | 单瓣/小花色相随机哈希（`0..1`） |

| `PID` 索引 | 语义 | 说明 |
| :--- | :--- | :--- |
| `PID[0]` | `TreeColorSeed` | 单树色偏与明度多样性（`0..1`） |
| `PID[1]` | `WindPhaseOffset` | 单树阵风相位错峰（`0..2π`） |
| `PID[2]` | `LocalTempOffsetC` | 局部坡向/微气候温差（海拔直减在 GPU 按世界 Z 实时计算） |
| `PID[3]` | `PhenologyOffset` | 单树物候提前/滞后偏移（`-0.15..+0.15`） |
| `PID[4]` | `HealthVitality` | 枯荣健康度（`0` 枯萎 → `1` 繁茂，同时驱动干枯哑光粗糙度） |
| `PID[5]` | `SnowExposure` | 积雪暴露系数（`0..1`） |
| `PID[6]` | `NormalizedAge` | 树龄归一化（影响树干刚度与苔藓分布） |
| `PID[7]` | `BarkMossOverride` | 根部苔藓混合强度 |

---

## 快速上手（UE 5.9+ 编辑器）

1. **安装插件**：将本仓库复制/克隆到 UE 工程的 `Plugins/ProceduralFoliageTree` 目录并启用（依赖内置 `PCG` 与 `ProceduralMeshComponent` 插件）。
2. **一键初始化核心资产**：顶部菜单点击 **`Tools → Procedural Foliage Tree → 1. Initialize Core Tree Assets`**，自动合成并保存树皮/枝叶 PBR 贴图集、`MPC_ClimateSeason`、全部主材质及 19 套树木/神树 `UTreeSpeciesDataAsset` 预设。
3. **实时预览与烘焙**：拖入 `AProceduralTreePreviewActor`，自由切换树种、随机种子、季节日期、温度、积雪与风速，点击 **Bake High-Res StaticMesh + Impostor** 或 **Batch Generate Variant Pool** 导出标准资产。
4. **2 万棵山地森林与地面生态**：通过编辑器菜单或 Python 调用 `unreal.ProceduralTreeEditorLibrary.spawn_benchmark_forest(...)` + `build_benchmark_landscape_and_grass(...)` 一键生成带 `ALandscape` 与 GPU 草地的 20,000 棵树测试关卡。
5. **17 种花卉百花园**：通过蓝图或 Python 调用 `unreal.ProceduralTreeEditorLibrary.build_flowers_showcase_level(world, "/Game/ProceduralTrees")` 一键烘焙全部 17 种花卉并生成百花园与灵花圣坛关卡，或使用 `bake_flower_preset_mesh(...)` 单独烘焙任意花卉预设。

### 运行期性能与 VSM 调试控制台命令
```text
r.ProceduralTree.WPODisableDistance 4000
r.ProceduralTree.FreezeFarWindForVSM 1
r.ProceduralTree.SSSDisableDistance 6000
r.ProceduralTree.DetailNormalDisableDistance 3500
r.ProceduralTree.CullDistanceScale 1.0
```

---

## 构建与单元测试

### 纯 C++ 核心单元测试（CMake + CTest，无需启动 UE）
```bash
cmake -S . -B build_tests
cmake --build build_tests -j
ctest --test-dir build_tests --output-on-failure
```
覆盖全部树种骨架连续性、LOD0–LOD4 单调递减、八面体 Impostor 烘焙，以及全部 17 种程序化花卉（包围盒、有效法线、花苞与盛放卷曲差异及灵花灵珠槽位）。

### UE 5.9 插件全目标编译验证（UAT）
```bash
/path/to/UE_5.9/Engine/Build/BatchFiles/RunUAT.sh BuildPlugin \
  -Plugin="$(pwd)/ProceduralFoliageTree.uplugin" \
  -Package=/tmp/ProceduralFoliageTree_Staged \
  -TargetPlatforms=Linux -Rocket
```
