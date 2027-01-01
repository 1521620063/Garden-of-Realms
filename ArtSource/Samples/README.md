# M06 样板来源

[造型参考](Garden-M06-Studies.png) 于 2026 年 12 月 27 日用 PixelWeave 的 codex-images、gpt-image-2.5 生成。输入仅为下方文字。图中车轮数量和部分建筑比例与设定有差异，三维样板以六轮、2 米施工格和动作表为准。图稿只作内部造型参考，未用作游戏贴图。发布前按 Q08 复核使用范围。

## 输入

Original production concept sheet for the tactical game Garden of Realms. One coherent landscape page with exactly FIVE separate full-body subjects arranged with generous air on a warm bone-white background. 3/4 elevated isometric view, tactile sculpted miniature style, crisp beveled forms, controlled tiny hand-painted details, unified upper-left sunlight, light grey grounding shadows. No writing or labels, no UI, no characters or people. Left column upper: short wide six-wheel crystal mining truck, cool porcelain white faceted cab, dark titanium underframe, orange structural rails, broad tilting square hopper of mint crystals, one claw. Left lower: matching rectangular two-rail orbital modular factory, parallel white blade-like side housings, dark vents, orange overhead travelling gantry carrying white hook, separate raised drone skylight and relay strip. Right upper: original friendly but immense brown quadruped pack beast, thick articulated legs, bony forehead shield, moss fur mane, high broad wooden cargo saddle with paired winches, rolled leaf-green awning and gold ritual knotwork, a dangling wooden bowl. Right lower: ancient fixed council tree rooted around a circular stone council platform, seven amber seats, huge flared roots, asymmetric separated lobed green crowns, small wooden gable-roofed branch houses. Across central gap a single monumental arch span with dark blue stone voussoirs, cream parapets with brass lamps, railway bridge deck running away from viewer and a marked lower path under its arch. Each can be identified at a thumbnail by striking species-specific silhouette and mechanical logic. All designs completely original.

## 三维源文件

项目内原创试制，作者为《万象之庭》项目组与 Codex。五件网格、骨架、代理、材质和动作均由同目录上一级的 Tools 脚本生成。未使用第三方模型。Blender 单位比例 0.01，脚本输入为米，构造时乘 100。源坐标 +X 朝前、+Z 朝上。FBX 使用 Y Forward、Z Up 并保留厘米比例，UE 导入时转换场景坐标。静态样板在 blend 内按运动件分开，FBX 合并为一个网格并带 UCX 选择代理和 SOCKET 标记。巨兽使用 21 骨刚性分区蒙皮，三个挂点作为骨骼保留。UV 采用每面独立分格，适合验证纯色材质。正式纹理仍需重排 UV。

[清单](Samples.json)给出 Blender 源文件、导入目录、输出尺寸和调色板。静态三级 LOD 的简化比例为 1、0.52、0.23，屏幕尺寸阈值为 1、0.22、0.08。巨兽用 UE 的骨骼网格简化器生成三级，表中比例为初始目标。简化品质与跳变仍待正式资产实测。

## 联邦采晶车实战分件

使用 `ArtSource/Tools/export_hauler.py` 在后台 Blender 中导出 Hauler 下的五个 FBX。几何来自同目录 realm_federation.py 的 hauler 和脚本内的原创晶块，沿用样板的单位、朝向、色板、三级 LOD 和许可。Chassis 原点在地面中心，Arm 使用抓臂根部，Hopper 使用货斗底部中心，Wheel 使用轮心，Crystals 使用载荷基点。UE 导入命令沿用下方 import_realm.py 并追加 `-RealmHaulerParts`，写入 `/Game/Civilizations/Federation/Hauler`。整车试制网格继续用于静态尺寸和挂点核验。

## 联邦模块工厂实战分件

后台 Blender 运行 `ArtSource/Tools/export_factory.py`，导出 Factory 下的九个 FBX。厂房、门架、左右舱门和指示灯来自 realm_federation.py 的 factory，窄夹、宽钩、红白拦杆和四旋翼无人机由分件脚本生成，均沿用本项目色板和许可。实战按施工格调整模型朝向和水平尺寸，车门对应 +Y 出兵方向。下方 UE 导入命令追加 `-RealmFactoryParts`，写入 `/Game/Civilizations/Federation/Factory`，分件共用三级 LOD 配置。整厂样板继续用于四个挂点核验。

## 王庭迁营实战分件

后台 Blender 运行 `ArtSource/Tools/export_workshop.py`，在 Workshop 下导出滑橇平台、棚架、篷布、折梯、生产卷帘、帘底横杆、系绳、卷篷和绞索九个原创 FBX。下方 UE 导入命令追加 `-RealmWorkshopParts`，写入 `/Game/Civilizations/Emerald/Workshop`。平台以 8×6 米占地的地面中心为原点，梯以铰链为原点，绳沿 +Z 延伸 1 米。分件沿用本项目色板、三级 LOD 和许可。战场用 EMR_U09_Mesh 的 Workshop、Winch_L 和 Winch_R 驱动载荷和双索，吊耳位于平台局部坐标 (0, ±272, 136) 厘米。

## 王庭古树议厅实战分件

后台 Blender 运行 `ArtSource/Tools/export_council.py`，按 realm_emerald.py 的原创 council 模型在 Council 下导出 14 个 FBX。根台包含枝屋，五片林冠绕主枝分叉处转动，七个议席与信标共用环心。下方 UE 导入命令追加 `-RealmCouncilParts`，写入 `/Game/Civilizations/Emerald/Council`。沿用样板色板、许可和三级 LOD，战场旋转 −90° 使根阶朝向核心的 −Y 出口。整树样板用于 Exit 和 Beacon 挂点核验。

## 九拱桥实战分件

在 Blender 后台运行 [export_span.py](../Tools/export_span.py)。桥面与桥拱取自项目原创 [realm_bay.py](../Tools/realm_bay.py)，旧路沿白鹭湾路网折向两岸，入口灯牌独立制作。四个 FBX 放在 [Span](Span/)，共用桥心地面原点，灯牌以立柱底部为原点。在下方 UE 导入命令加 `-RealmBridgeParts`，输出到 `/Game/Environment/Bay/Span`。战场将桥面沿 Y 放大至 28 米，桥拱绕 Z 旋转 90°，两个独立查询盒对应桥面和旧路平直段。开路时按住 Alt 查看旧路。见[实机复测](../../Docs/Verification/M06.md#m06-九拱桥单跨)。

## 复现

以下命令在工程根目录执行，重新生成会覆盖同名样板。UE 使用独立编辑器进程，先关闭同一工作目录的编辑器。需要 Blender 5.3 和 UE 5.9。短片编码工具使用带 Pillow 与 imageio-ffmpeg 的 Python 环境和本机微软雅黑。视频无声。

```powershell
$blender = 'C:/Program Files/Blender Foundation/Blender 5.3/blender.exe'
$editor = 'D:/Epic Games/UE_5.9/Engine/Binaries/Win64/UnrealEditor-Cmd.exe'
$project = (Resolve-Path GardenOfRealms.uproject).Path
$out = (New-Item -ItemType Directory -Force Saved/ArtSamples).FullName
& $blender --background --factory-startup --python-exit-code 1 --python ArtSource/Tools/export_realm.py
& $editor $project "-ExecutePythonScript=$PWD/ArtSource/Tools/import_realm.py" -unattended -d3d12 -RenderOffscreen -nosound -nop4 -NoLiveCoding "-ini:Engine:[ConsoleVariables]:Interchange.FeatureFlags.Import.FBX=False"
& $blender --background --factory-startup --python-exit-code 1 --python ArtSource/Tools/sample_studio.py -- $out
& $blender --background --factory-startup --python-exit-code 1 --python ArtSource/Tools/sample_motion.py -- $out
python ArtSource/Tools/studio_grayscale.py $out
python ArtSource/Tools/encode_motion.py $out
```

## 动作、分件和图标追溯

从[动作索引](../../Docs/Verification/M07-ActionIndex.csv)按 ObjectId 找到[动作说明](../../Docs/Data/AnimationBriefs.csv)的机构、动作、伤损、退场和挂点。Runtime 和 Test 是仓库相对路径，Evidence 为 [M06](../../Docs/Verification/M06.md) 或 [M07](../../Docs/Verification/M07.md) 中的验收小节。共用机构可以对应同一份代码或同一组实测。

| 对象 | 来源与配置 |
|---|---|
| 135 个主体 | [登记表](../AssetRegister.csv)的 Key 对应动作表的 MeshKey。Source 指向工程原创 blend。用同目录 JSON 中的 MeshKey 匹配配置，早期五件查 [Samples.json](Samples.json) 的 Meshes。Socket 为挂点，Pivots 或 MovingParts 指定分件，Bones 记录驮城巨兽骨架。Samples.json 中的采晶车、模块工厂、古树议厅及桥跨另查本页的分件说明。整模与分件采用所属 JSON 的许可、单位、坐标和 LOD 比例，导入用 [import_realm.py](../Tools/import_realm.py)。 |
| 九组白鹭湾地标 | 桥跨查 Samples.json 的 BAY_BridgeSpan 和 Span 分件。其余八组按 BayStation、BayCauseway、BaySalt、BayRidge、BayPlaza、BayForest、BayShutter、BayTrain 查同名目录与 JSON，Source、License 和 Folder 记录源文件、许可和目标目录。整模用于审图，实战使用分件。 |
| 地表与队色 | [绘制工具](../Tools/export_bay_surface.py)输出 BaySurface 下 Meadow、Paving、Ripple、Shingle 四张 1024² RGB 原创遮罩。[导入配置](../Tools/build_bay_surface.py)按 T_Bay_ 名称关联纹理，使用线性遮罩。finishes 和 markers 按 MI_ 后缀分别登记 13 种地表、6 种信号色。 |
| 266 张指令图标 | 按登记表的 OwnerId 和 Key 查原创 PNG 与许可。[主体](../Tools/render_roster_icons.py)、[研究](../Tools/draw_research_icons.py)、[主动能力](../Tools/draw_ability_icons.py)分别生成 135、60、71 张。[导入配置](../Tools/import_command_icons.py)使用 64² RGBA、sRGB、UI 组、双线性过滤，禁用流送和 mip。 |

在工程根目录用装有 Pillow 的 Python 运行 `python ArtSource/Tools/test_art_register.py`。只读检查业务表、登记表、导出描述、分件、图标和验收索引。编辑器另跑 `Automation RunTests GardenOfRealms.Art.SourceFiles`，核对实际导入文件路径与 UE 记录的内容校验值。验证副本需要包含完整的 FBX、图标和地表遮罩。重导后检查整模与分件挂点，尤其是棱塔的 Muzzle 和列车的 Coach、Tail。
