# 白鹭湾前哨、布局、界潮与正式资产 Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**目标**　制作一张融合多线战术的正式地图，覆盖四套人数布局，完成美术、音效与用户界面的生产和验收。

**架构**　关卡负责几何与地形标志，布局资产负责出生、资源和路网，权威模拟决定潮态与通行。视觉和音效读取同一套状态。样板通过后再批量生产。

**技术栈**　UE 编辑器、NavigationSystem、Niagara、UMG、Blender 与 Python、Git LFS、Unreal Insights。

**设计依据**　[战场设定](../specs/2026-12-26-maps.md) · [美术与工具](../specs/2026-12-26-art-production.md) · [游戏总纲](../specs/2026-12-26-game-design.md) · [技术架构](../specs/2026-12-26-technical-architecture.md) · [文档索引](../../README.md) · [总计划](2026-12-26-development-master.md)

## 全局约束

- UE 5.9、Win64、简体中文、单一 GardenOfRealms 运行时模块。遵循 本地 `AGENTS.md` 的目录、构建和测试规范。
- 2–5 席自由混战，真人与 AI 共享五个唯一文明名额。每方一座不可重建的固定核心。界潮只改变通路。
- 所有任务均为后续实施计划。路径相对项目根目录，`模块` 指 `Source/GardenOfRealms/`。代码任务使用该模块下的 Public 和 Private。蓝图、地图与模型用编辑器创建和移动。
- 每个任务先增加测试或验收场景，编译 Development Editor 后验证未满足行为，再实现并复测。下列断言为测试意图示例，变量由同任务夹具构造。编辑器控制台按用例全名运行，出现 0 条用例、编译失败或缺少证据不能记为通过。多人变更另查 PIE 两端。
- 阶段完成时记录环境、修订、结果与问题。提交前只暂存本任务内容，检查 `git diff --cached`。本地令牌、编辑器缓存和代理设置排除在外。

## 重点复核

- M01　同一屏幕坐标选错道路层，部队跨桥跳层或触发错误视野。
- M02　较少席位仍能取得未启用区域的富矿，一方起点被堵。
- M03　关门瞬间排队部队进入禁道，已进入者无法离开。
- M04　最后两方被道路或玩家建筑永久隔开。
- M05　同一文明只因出生点不同而稳定获得更快采集或进攻。
- M06　装卸点、炮口或吊耳错位。巨兽背架与工坊穿插，可迁工坊与固定核心形似。
- M07　换装后看不出兵种，阵亡动作卡住寻路，贴地移动误读为空军。
- M08　技能分批次数与研究不符，桥下收到桥面命中反馈，隐藏目标通过音效或尾迹暴露。

---

## 阶段拆分

M01 先提供 P2 使用的双人白鹭湾与内部五席测试场。M02–M05 在 P5 完成白鹭湾四套布局。M06 可从 P1 后开始试制，正式批量制作与 M07–M08 计入 P7。

| 关卡资产 | 内容负责人需要完成的地标 | 动态道路 |
|---|---|---|
| `Content/Maps/L_BAY` | 九拱桥、石堤与潮标、杉林候车厅、两岸环形广场、南侧山脊 | 桥下旧路 |

在 `Content/Data/Maps/` 维护 `DA_BAY_2` 至 `DA_BAY_5`。按[布局明细](../specs/2026-12-26-maps.md)填写出生次序，禁止只关闭多余出生点。

### M01　白鹭湾三路灰盒

**依赖**　R04、R08

**目标文件**　`模块/Public/Navigation/RealmRoadGraph.h` 与 `模块/Private/Navigation/RealmRoadGraph.cpp`、`Content/Maps/L_BAY`、`Content/Data/Maps/DA_BAY_2`、`Content/Data/Maps/DA_BAY_5`

**验收入口**　`Source/GardenOfRealms/Private/Tests/MapTests.cpp` 中的 `GardenOfRealms.Map.BayRoadLayers`

**接口**　`FRealmRoadHit FRealmRoadGraph::TraceLayer(const FRay& Ray, uint8 PreferredLayer) const`。

- [x] 1. 设置测试场景。九拱桥、旧路、候车厅和盐田四条路径的射线及桥下伏击者。关键断言为 `TestTrue(TEXT("Layer"), Surface.Layer != Underpass.Layer && !bVisibleAcrossDeck)`。
- [x] 2. 运行 `Automation RunTests GardenOfRealms.Map.BayRoadLayers`，确认用例已注册，在实现前复现风险。同一屏幕坐标选错道路层，部队跨桥跳层或触发错误视野。
- [x] 3. UE 编辑器中建灰盒，两端出生、近矿和中央矿按布局落位。错开入口，独立层号和通行连接。临时五席使用完整外环。
- [x] 4. 重建后再运行 `Automation RunTests GardenOfRealms.Map.BayRoadLayers`，确认用例通过并核对以下结果。地面大军过桥、小队走候车厅、桥下目标不受桥上探隐或空袭，露天出口恢复索敌。
- [x] 5. 留存输入、预期和实际结果。复核本次差异后按任务提交，建议主题为 `Build layered White Heron Bay blockout`。

### M02　编排全部出生与资源配置

**依赖**　M01、G03

**目标文件**　`模块/Public/Core/RealmLayout.h` 与 `模块/Private/Core/RealmLayout.cpp`、`Content/Data/Maps`、`Content/Maps/L_BAY`

**验收入口**　`Source/GardenOfRealms/Private/Tests/MapTests.cpp` 中的 `GardenOfRealms.Map.BayRoster`

**接口**　`bool URealmLayout::Resolve(FName MapId, uint8 SeatCount, FRealmLayoutData& OutLayout) const`。

- [x] 1. 设置测试场景。人数从 2 到 5 依次启用，额外校验 1 和 6。关键断言为 `TestTrue(TEXT("Layouts"), ValidLayouts == 4 && StrayMines == 0)`。
- [x] 2. 运行 `Automation RunTests GardenOfRealms.Map.BayRoster`，确认用例已注册，在实现前复现风险。较少席位仍能取得未启用区域的富矿，一方起点被堵。
- [x] 3. 配置各自出生环、禁建出口、近矿、扩张矿、中央富矿、林道与林地。按布局启停对象，资源、文明和出生位分别存储。
- [x] 4. 重建后再运行 `Automation RunTests GardenOfRealms.Map.BayRoster`，确认用例通过并核对以下结果。每个出生点都有两条独立进出方向，初始资源相同，王庭 U01 与 U12 在每套布局都有可用地形。
- [x] 5. 留存输入、预期和实际结果。复核本次差异后按任务提交，建议主题为 `Configure four balanced Bay layouts`。

[单图整合](../../Verification/P5.md#白鹭湾单图整合)以四套布局为准。[四套布局与永久道路](../../Verification/P5.md#四套布局与永久道路)已核对 14 个起点的双路、资源、出口与王庭林地效果。

### M03　界潮预警与关门疏散

**依赖**　M01、R04

**目标文件**　`模块/Public/Navigation/RealmTideSubsystem.h` 与 `模块/Private/Navigation/RealmTideSubsystem.cpp`、`模块/Public/Navigation/RealmNavigationSubsystem.h` 与 `模块/Private/Navigation/RealmNavigationSubsystem.cpp`、`Content/UI/WBP_TideWarning`

**验收入口**　`Source/GardenOfRealms/Private/Tests/TideTests.cpp` 中的 `GardenOfRealms.Tide.ExitAfterClose`

**接口**　`FRealmTideState URealmTideSubsystem::Evaluate(int64 Step) const`、`bool CanEnter(uint32 UnitId, uint32 EdgeId) const`。

- [x] 1. 设置测试场景。149、150、179、180、224、225 和 360 秒，路内外各一支队伍。关键断言为 `TestTrue(TEXT("Close"), !bNewEntry && bMayExit && bRerouted)`。
- [x] 2. 运行 `Automation RunTests GardenOfRealms.Tide.ExitAfterClose`，确认用例已注册，在实现前复现风险。关门瞬间排队部队进入禁道，已进入者无法离开。
- [x] 3. 按 20 Hz 推导潮态，预警 30 秒，开路 45 秒，周期 180 秒。只禁新进入，内侧继续至出口，外侧重算路径。每轮复测桥下旧路，山脊与石堤永久通行。
- [x] 4. 重建后再运行 `Automation RunTests GardenOfRealms.Tide.ExitAfterClose`，确认用例通过并核对以下结果。三声站钟和静音图标一致，闸口无掉头、驻守、错误捷径或穿越。
- [x] 5. 留存输入、预期和实际结果。复核本次差异后按任务提交，建议主题为 `Schedule tide entrances and safe exits`。

[白鹭湾首轮验证](../../Verification/P5.md)已覆盖时序、停驻疏散、反向指令和桥外改道，双人五席已核对两端开关。[双向车队](../../Verification/P5.md#m03-双向车队疏散)已验证每侧 6 辆车的疏散间距。[混编疏散](../../Verification/P5.md#m03-混编车队绕开出口车辆)已核对每侧两辆停驻车和快慢车混编。[抵岸选路](../../Verification/P5.md#m03-抵岸时选路与连续占位)已验证关路后车辆驶入和每岸连续 9 个占位。[抵岸后避让](../../Verification/P5.md#m03-抵岸后避让与闸口停车)已验证头车上岸后新增占位和闸口停车。[三声站钟和专用控件](../../Verification/P5.md#m03-三声站钟与桥下预警)已完成白鹭湾双人开声与静音复测。[单图整合](../../Verification/P5.md#白鹭湾单图整合)保留桥下旧路，整图 600 组路线及车队回归通过，[出口窄道疏散](../../Verification/P5.md#m03-白鹭湾出口窄道疏散)已验证每岸 4 辆持续占位。[两岸封路与恢复](../../Verification/P5.md#m03-两岸封路与恢复)已验证完全封锁时双向排队、让出空隙后依次撤离。

### M04　永久可达与建筑阻挡

**依赖**　M02、M03、R06

**目标文件**　`模块/Public/Navigation/RealmRoadGraph.h` 与 `模块/Private/Navigation/RealmRoadGraph.cpp`、`模块/Public/Buildings/RealmPlacement.h` 与 `模块/Private/Buildings/RealmPlacement.cpp`、`Content/Data/Maps`

**验收入口**　`Source/GardenOfRealms/Private/Tests/MapTests.cpp` 中的 `GardenOfRealms.Map.ReachableAllTides`

**接口**　`bool FRealmRoadGraph::CanReach(uint8 From, uint8 To, ERealmMobility Mobility, const FRealmTideState& Tide) const`。

- [x] 1. 设置测试场景。每套布局所有有序出生对、小型与大型地面和空中三类、五种潮态及边缘施工。关键断言为 `TestEqual(TEXT("Unreachable"), UnreachablePairs, 0)`。
- [x] 2. 运行 `Automation RunTests GardenOfRealms.Map.ReachableAllTides`，确认用例已注册，在实现前复现风险。最后两方被道路或玩家建筑永久隔开。
- [x] 3. 对常态、预警、奇偶开放、关闭过渡进行全图遍历。保护出入口和永久宽路。桥面和桥下分层，空军独立。
- [x] 4. 重建后再运行 `Automation RunTests GardenOfRealms.Map.ReachableAllTides`，确认用例通过并核对以下结果。共 600 组有序路线检查通过，临时道路全部关闭仍可到达任何核心。
- [x] 5. 留存输入、预期和实际结果。复核本次差异后按任务提交，建议主题为 `Protect permanent routes for all armies`。

[永久道路复测](../../Verification/P5.md#四套布局与永久道路)通过 600 组基础路线、80 条备用路线净空和 28 处转角施工检查。[建筑改道](../../Verification/P5.md#m04-沿途增建建筑后的改道)已验证地面单位在行进中绕行、空军直飞和双人施工后的实际移动。

### M05　资源与地理公平性

**依赖**　M04

**目标文件**　`模块/Public/Core/RealmLayout.h` 与 `模块/Private/Core/RealmLayout.cpp`、`Content/Data/Maps`、`Content/Maps`

**验收入口**　`Source/GardenOfRealms/Private/Tests/MapTests.cpp` 中的 `GardenOfRealms.Map.TravelFairness`

**接口**　`FRealmTravelMetrics MeasureLayout(const FRealmLayoutData& Layout, int32 Seed)`，由测试夹具采样。

- [x] 1. 设置测试场景。同型采集者、三次往返、相同部队、每个出生位和开放潮态。关键断言为 `TestTrue(TEXT("Fair"), HarvestSpread <= 0.05 && MarchSpread <= 0.10)`。
- [x] 2. 运行 `Automation RunTests GardenOfRealms.Map.TravelFairness`，确认用例已注册，在实现前复现风险。同一文明只因出生点不同而稳定获得更快采集或进攻。
- [x] 3. 记录近矿往返中位数和等价争夺区行军时间，差值除以均值，超标优先移动矿、路口或出生位置并复测。
- [x] 4. 重建后再运行 `Automation RunTests GardenOfRealms.Map.TravelFairness`，确认用例通过并核对以下结果。全部 4 份布局留有时间表和起始截图，再轮换文明检查异常地利。
- [x] 5. 留存输入、预期和实际结果。复核本次差异后按任务提交，建议主题为 `Balance starting travel and expansion routes`。

### M06　五件样板与导出校验

**工具已就绪**　Blender 5.3.1 已通过 FBX 往返测试。新启动的 Blender MCP 服务已通过交互式和独立命令行测试，可用于后台批处理，详见[工具实测记录](../specs/2026-12-26-art-production.md#blender-与-mcp-实测记录)。五件样板已通过 UE 导入、复导和白鹭湾实战验收。

**依赖**　G04、R01、M01 灰盒

**目标文件**　`ArtSource/Tools/export_realm.py`、`ArtSource/Samples`、`Content/Environment/Bay`、`Content/Civilizations/Federation`、`Content/Civilizations/Emerald`

**验收入口**　`Source/GardenOfRealms/Private/Tests/ArtTests.cpp` 中的 `GardenOfRealms.Art.FiveSamples`

**接口**　导出清单 `MeshKey、Source、Scale、Forward、Pivot、Socket、LOD、License`，导入后按键映射资产。

**样板交付**　使用[核心色板](../../Art/RealmStyleGuide.svg)与[五文明美术设定](../specs/2026-12-27-faction-art-direction.md)比对轮廓，按[动作表](../../Data/AnimationBriefs.csv)核对挂点。五件共用一个光照场景和三档机位。试制阶段由测试场景驱动动作，相关玩法完成后再用真实事件复测。

| 样板 | 分件与验证动作 | 验收截图或短片 |
|---|---|---|
| FED_U01 采晶车 | 轮组、悬挂、货斗与 `Cargo`。空载过坡、满载急停、靠站倾卸 | 轮底不滑、车身载重可辨、交付前不清空货斗 |
| FED_B07 模块工厂 | `Exit`、`AirExit`、`Crane`、`Relay`。吊臂退让、切换产线、无人机出舱、断电和堵口 | 常规线和重装线可辨，停产与失去加速有不同反馈 |
| EMR_U09 驮城巨兽 | `Workshop` 与左右绞索。先用按 B03 占地制作的简化工坊测试吊耳、收篷和背架 | 空载、装载、展开失败与成功四段连续画面，工坊始终只有一份可见实体 |
| EMR_B01 古树议厅 | 粗根、议席、林冠、出口。对照简化工坊，演示受损和核心熄灭 | 灰度下可认出固定核心，遮挡时仍能点选相邻单位 |
| 九拱桥单跨 | 独立桥面、桥荫、入口灯牌与下层旧路，20 个单位上下分流 | 切层前后、射线落点、上层受击与下层安全的对照画面 |

- [x] 1. 设置测试场景。FED_U01、FED_B07、EMR_U09、EMR_B01 及九拱桥单跨。关键断言为 `TestTrue(TEXT("Samples"), ValidSamples == 5 && MissingSockets == 0)`。
- [x] 2. 运行 `Automation RunTests GardenOfRealms.Art.FiveSamples`，确认用例已注册，在实现前复现风险。模型比例、正面、原点、骨骼或选择碰撞错误导致批量返工。
- [x] 3. 建立 Blender Python 导出规范，核验 1 米对应 100 UE 单位、+X 前向、+Z 向上。验证挂点、碰撞、形体和重复导入。保留概念稿与来源。
- [x] 4. 重建后再运行 `Automation RunTests GardenOfRealms.Art.FiveSamples`，确认用例通过并核对以下结果。按上表留存横向视野 45、100、180 米及灰度截图、动作短片和重导入前后差异。工坊迁营无穿插，桥面碰撞独立。
- [x] 5. 留存输入、预期和实际结果。复核本次差异后按任务提交，建议主题为 `Verify representative art samples`。

- [x] [联邦采晶车装卸](../../Verification/M06.md#m06-联邦采晶车装卸)已验证平地轮组行程、满载、靠站翻斗、入账和双人视角。
- [x] [联邦采晶车过桥与急停](../../Verification/M06.md#m06-联邦采晶车过桥与急停)已验证双向坡面接地、脊路与桥下分层、满载制动回稳、续运及单次入账，已留存实机短片。
- [x] [联邦模块工厂换线与无人机](../../Verification/M06.md#m06-联邦模块工厂换线与无人机)已验证两种产线、换线保留进度、断电撤销加速、堵口等待、无人机出舱和双人视角。
- [x] [联邦工厂实战镜头](../../Verification/M06.md#m06-联邦工厂实战镜头)已验证工厂和采晶车三档点选，留存常规线与重装线的彩色、灰度对照和双向换线、断电、堵口、放行短片。
- [x] [王庭驮城巨兽迁营](../../Verification/M06.md#m06-王庭驮城巨兽迁营)已验证双索装载、受阻回收、清障重试、原队列续产和双人视野，留存三档彩色、灰度截图及连续短片。
- [x] [王庭古树议厅](../../Verification/M06.md#m06-王庭古树议厅)已验证三档视野下遮挡点选、工坊灰度对照、受损与修复、核心熄灭、残留清理和双人出局视野。
- [x] [九拱桥单跨](../../Verification/M06.md#m06-九拱桥单跨)已验证 20 辆车双向分流、独立碰撞、同屏射线、切层点选和框选、桥面受击与桥下安全、双人入口灯色，已留存三档彩色与灰度截图和短片。

### M07　正式批量模型、动画和图标

**依赖**　M06、C08、M05

**目标文件**　`ArtSource/AssetRegister.csv`、`Content/Civilizations`、`Content/Environment`、`Content/Materials`、`Content/Animations`、`Content/UI/Icons`

**验收入口**　`Source/GardenOfRealms/Private/Tests/ArtTests.cpp` 中的 `GardenOfRealms.Art.ReleaseCoverage`

**接口**　由 G02 目录读取 `MeshKey` 和 `IconKey`，输出缺失、临时、无授权与无法加载四类列表。

**批量顺序**　先按[剪影图](../../Art/SilhouetteStudy.svg)为五方各做 U01、U02、U06、U08 和 B01，合计 25 个主体，复用 M06 的 FED_U01 和 EMR_B01。按[首轮评图](../specs/2026-12-27-faction-art-direction.md#首轮评图)用实机远景图分别检查功能和文明。余下 110 个主体含 M06 的 FED_B07 和 EMR_U09，按骨架分批并对照[同功能建筑](../specs/2026-12-27-faction-art-direction.md#同功能建筑对照)。九拱桥单跨归入环境模块。换上正式 EMR_B03 复测迁营，随后补白鹭湾地表、地标、界潮过渡和图标。使用[环境美术表](../specs/2026-12-26-art-production.md#白鹭湾环境美术)分区比对常态和开路状态。

- [x] 1. 设置测试场景。[完整目录、白鹭湾、打包后资产清单和缺失样本](../../Verification/M07.md#目录和缺失样本)。关键断言为 `TestTrue(TEXT("Art"), Models == 135 && BaseIcons == 195 && Missing == 0)`。
- [x] 2. 运行 `Automation RunTests GardenOfRealms.Art.ReleaseCoverage`，确认用例已注册，在实现前复现风险。有数据却无可见资产，打包遗漏软引用或遗留调试几何体。
- [ ] 3. 对照 135 行[动作表](../../Data/AnimationBriefs.csv)登记主体、骨架或机构、动作、挂点、伤损与退场。完成 195 个基础及研究图标、主动技能图和地标。每项登记源文件、许可、导出配置与对应 ID。
- [ ] 4. 重建后再运行 `Automation RunTests GardenOfRealms.Art.ReleaseCoverage`，确认用例通过并核对以下结果。全量加载无遗漏，按[识别测试](../specs/2026-12-26-animation-vfx.md#给验收人员的检查场景)核对 20 个样本、核心与工坊，检查正式迁营、图标缩放和白鹭湾地标。替换后 M04 与 M05 仍通过。
- [ ] 5. 留存输入、预期和实际结果。复核本次差异后按任务提交，建议主题为 `Complete final faction and map asset coverage`。

- [x] [联邦侦察车模型与扫描机构](../../Verification/M07.md#fed_u02-联邦侦察车)已验证四轮滚动、过桥、扫描开合、三档点选和同机双人侦察。首批主体已接入 3/25，盲辨待验。

- [x] [联邦侦察车受击与退场](../../Verification/M07.md#fed_u02-受击与退场)已验证天线弹颤、失速歪停、即时撤选、无碰撞清理、双方目击差异及丢失视野不误播。

- [x] [联邦磁轨战车模型与实战动作](../../Verification/M07.md#fed_u06-联邦磁轨战车)已验证履带差速、三档点选、蓄能中断与强化射击、受击和单机退场，以及同机双人蓄能可见范围。首批主体已接入 4/25。

- [x] [联邦攻城炮车模型与架炮](../../Verification/M07.md#fed_u08-联邦攻城炮车)已验证平地四脚外展、36 米目标开火、三档点选、受击与单机退场，以及同机双人生产、架炮、射程变化和收炮移动。首批主体已接入 5/25。

- [x] [联邦指挥站模型与侦察车出站](../../Verification/M07.md#fed_b01-联邦指挥站)已验证双轨灯、折臂出车、暂停与堵口、三档点选、受损和维修、单机核心击毁及同机双人生产信息隔离。联邦首批五件均已接入，首批合计 6/25。

- [x] [联邦首批帧时间](../../Verification/M07.md#联邦首批帧时间)已分别采样五个白鹭湾单机场景，并对照指挥站开启和关闭逐帧截图的开销。

- [x] [奥术议会浮游采晶仪](../../Verification/M07.md#arc_u01-浮游采晶仪)已验证双坡与桥下姿态、抬环采晶、满载停留、三档点选、旋匣交付、受击和单机退场，以及同机双人货物信息隔离。首批合计 7/25。

- [x] [星辉使魔模型与照明动作](../../Verification/M07.md#arc_u02-星辉使魔)已验证四足短跃、三档点选、照明张耳、受击和单机退场，同机双人核对可见动作和探测信息隔离。首批合计 8/25。

- [x] [符文魔像模型与符文甲](../../Verification/M07.md#arc_u06-符文魔像)已验证双足承重、三档点选、首击扣甲、合拳射击、单机退场，以及同机双人研究升级、护甲复位和视野隔离。首批合计 9/25。

- [x] [陨火法师模型和施法动作](../../Verification/M07.md#arc_u08-陨火法师)已验证浮台移动、袍边滞后、三档点选、双手举落、火核复位、攻城、单机退场及同机双人访客施法与房主视野隔离。首批合计 10/25。

- [x] [律典圣殿模型与使魔出场](../../Verification/M07.md#arc_b01-律典圣殿)已验证斜星仪、逐级亮阶、暂停与堵口、使魔朝向、三档点选、受损和维修、单机核心击毁及同机双人生产信息隔离。议会首批五件均已接入，首批合计 11/25。

- [x] [采灵傀儡模型与装卸](../../Verification/M07.md#tai_u01-采灵傀儡)已验证交替提膝、双手捧晶、满载前倾、三档点选、解扣倾卸、受击和单机退场，同机双人已核对货物及装卸信息隔离。首批合计 12/25。
- [x] [御风弟子模型与望气](../../Verification/M07.md#tai_u02-御风弟子)已验证疾跑时披肩翻起、三档点选、抬手望气、抛叶命中、受击和单机退场，同机双人已核对望气姿态及隐形目标的显隐。首批合计 13/25。
- [x] [金丹剑修模型与护体](../../Verification/M07.md#tai_u06-金丹剑修)已验证交替迈步、三档点选和状态条位置、金丹绕身、单剑命中、破盾扣血和单机退场，同机双人已核对训练、到期、再次开盾与视野隔离。首批合计 14/25。
- [x] [玄天剑炮模型与三列剑雨](../../Verification/M07.md#tai_u08-玄天剑炮)已验证坡面轮轴高度、三档点选、逐列发射与复位、普通齐射、受击和单机退场，同机双人已核对超距拒绝、重新指定落区与视野隔离。首批合计 15/25。

- [x] [太虚山门模型与御风弟子出门](../../Verification/M07.md#tai_b01-太虚山门)已验证檐铃和扫阶、暂停与堵口、出门朝向、三档独立点选、受损与维修、单机内塌熄冠和同机双人训练信息隔离。仙盟首批五件均已接入，首批合计 16/25。

- [x] [运晶驮队模型与双袋交付](../../Verification/M07.md#emr_u01-运晶驮队)已验证四足错步、双袋先后装载、满载三档点选、解扣交付、受击与单机伏地退场，同机双人已核对采运和货物信息隔离。首批合计 17/25。

- [x] [精灵斥候模型与鹰眼](../../Verification/M07.md#emr_u02-精灵斥候)已验证低身跳步、竖羽反隐、三档点选、短弓命中、受击与单机收弓退场。同机双人核对双方姿态、探测到期和冷却后再次施放。首批合计 18/25。
- [x] [铁甲巨熊模型与咆哮](../../Verification/M07.md#emr_u06-铁甲巨熊)已验证四足错步、三档点选、抬首减伤、前掌冲波、肩铠受击和单机伏地退场。同机双人核对施放、到期、再次施放与视野隐藏。首批合计 19/25。
- [x] [巨木投石兽模型与裂木弹](../../Verification/M07.md#emr_u08-巨木投石兽)已验证锁架慢步、三档点选、投臂回扣、连续两击的建筑伤害、受击错位和单机侧折退场。同机双人核对访客装填行进及房主视野隐藏。首批合计 20/25。
- [x] [引魂矿车模型与冥晶装载](../../Verification/M07.md#ngt_u01-引魂矿车)已验证双轮行进、三档点选、开盖收晶、满载减伤、翻匣交付和单机落匣熄灯。同机双人核对访客装卸及房主端进度隔离。首批合计 21/25。
- [x] [幽魂斥候模型与幽光](../../Verification/M07.md#ngt_u02-幽魂斥候)已验证贴地漂行、三档点选、提灯反隐、幽光弹命中、受击和单机收拢退场。同机双人核对双方提灯姿态、隐形目标显隐与再次施放。首批合计 22/25。
- [x] [黑甲骑士模型与黑甲守护](../../Verification/M07.md#ngt_u06-黑甲骑士)已验证四蹄错步、三档点选、合盾、倒钩骨刺、破盾和单机屈腿落灯。同机双人核对研究强化、到期复位与房主视野外隐藏。首批合计 23/25。
- [x] [腐蚀投石车模型与抛射](../../Verification/M07.md#ngt_u08-腐蚀投石车)已验证锁杆行进、三档点选、轮轴受击、抛罐、绞盘回卷和单机落灯。同机双人核对双方抛射动作、建筑扣血与腐蚀到期。首批合计 24/25。
- [x] [永夜皇庭模型与幽魂出站](../../Verification/M07.md#ngt_b01-永夜皇庭)已验证守名人翻页、双门开合、暂停与堵口、三档独立点选、受损与修复、三拱依次下沉和熄冠。同机双人确认生产预览只对归属方可见。首批主体已接入 25/25，远景盲辨待验。
- [x] [首批远景盲辨材料和计分工具](../../Verification/M07.md#首批远景盲辨材料)已通过实机采样和浏览器测试，五组共 130 张图。
- [ ] 收集独立评图者的首次成绩与误认配对，核对用途、文明、核心及兽背工坊。
- [x] [兽背工坊甲板挂点](../../Verification/M07.md#emr_b03-兽背工坊挂点)通过出口、双吊耳、受阻回收与重新展开测试。
- [x] [兽背工坊生产门帘](../../Verification/M07.md#emr_b03-兽背工坊挂点)通过生产、暂停、恢复、队列清空和白鹭湾实机迁营回归。
- [x] [联邦步枪兵静态主体](../../Verification/M07.md#fed_u03-联邦步枪兵)已验证队色、枪口挂点、三级 LOD 和白鹭湾五席远景。已登记主体 28/135。
- [x] [联邦步枪兵动作和联机退场](../../Verification/M07.md#fed_u03-动作和联机退场)已验证警戒、低姿短跑、抵肩点射、肩甲受击、跪地松枪、三档点选与同机双人视野隔离。
- [x] [联邦反重装步兵与防空导弹兵](../../Verification/M07.md#fed_u04-反重装步兵与-fed_u05-防空导弹兵)已验证单筒压肩退闩、双轨分目标发射、三档点选、受击退场和同机双人视野隔离。主体 30/135。
- [x] [联邦轮式护卫车](../../Verification/M07.md#fed_u07-联邦轮式护卫车)已验证外轮差速、车身下压、独立炮塔开火、轮拱受击、三档点选与同机双人前轮内折退场。主体 31/135。
- [x] [联邦工程无人机](../../Verification/M07.md#fed_u09-联邦工程无人机)已验证工厂出机、四旋翼悬停、飞行反倾、三档点选、双臂维修、受击与同机双人旋降退场。主体 32/135。
- [x] [联邦固定翼静态主体](../../Verification/M07.md#fed_u10-星隼战机与-fed_u11-重型轰炸机静态主体)已验证星隼后掠翼和轰炸机宽直翼、队色、导弹架及腹舱挂点与白鹭湾远景。主体 34/135。
- [x] [联邦固定翼动作和双人退场](../../Verification/M07.md#fed_u10-和-fed_u11-飞行动作)已验证压翼转向、追击收翼、对空发射、腹舱三次脱扣、三档点选、受击与同机双人视野隔离。
- [x] [联邦光学隐形机甲](../../Verification/M07.md#fed_u12-光学隐形机甲)已验证腕炮挂点、屈膝低行、光学板翻转、三档点选、反隐与开火显形、受击折跪和同机双人视野隔离。主体 35/135。
- [x] [联邦电磁干扰车](../../Verification/M07.md#fed_u13-电磁干扰车)已验证六轮接地、天线折低、三档点选、侧管开火、背盘竖起和三段导体接通、受击偏振、同机双人干扰姿态与退场视野隔离。主体 36/135。
- [x] [联邦泰岳重型机甲](../../Verification/M07.md#fed_u14-泰岳重型机甲)已验证髋部转向、重足交替落地、三档点选、肩炮与躯干后坐、开盾吸收和破盾外翻、屈膝倾覆与同机双人视野隔离。主体 37/135。

- [x] [联邦天穹级空天母舰](../../Verification/M07.md#fed_u15-天穹级空天母舰)已验证差速缓转、三档点选、上下炮分层跟踪、双舱放飞和回收、护航伤害边界、分段熄灯、倾斜退场与同机双人视野隔离。主体 38/135。

- [x] [联邦庭晶精炼站](../../Verification/M07.md#fed_b02-庭晶精炼站)已验证卸货与出车挂点、闸板接货和排气、堵口等待与出车、三档点选、料斗颤动和栈桥内折、同机双人生产信息隔离。主体 39/135。

- [x] [联邦兵营](../../Verification/M07.md#fed_b03-联邦兵营)已验证墙板与训练棚拼装、列队灯和靶板、双门顺序与暂停、堵口后三种步兵依次出站、三档点选、受击与倒塌清理、同机双人生产信息隔离。主体 40/135。

- [x] [联邦聚变供能站](../../Verification/M07.md#fed_b04-聚变供能站)已验证反应腔装配、双环反转、配电臂随回路转向与断联归中、三档点选、受击变暗与封合清理、同机双人回路信息隔离。主体 41/135。

- [x] [联邦哨戒炮台](../../Verification/M07.md#fed_b05-哨戒炮台)已验证炮架升起、巡扫与地面目标跟踪、三次后坐与复位、三档点选、受击震颤与炮口垂落、同机双人开火同步。主体 42/135。

- [x] [联邦科技中心](../../Verification/M07.md#fed_b06-科技中心)已验证中庭装配、待机巡扫、研究暂停与恢复、取消和完成时的标尺状态、三档点选、玻璃受损与标尺回收、同机双人研究信息隔离。主体 43/135。

- [x] [联邦空天基地](../../Verification/M07.md#fed_b08-空天基地)已验证机坪拼装、引导灯、库顶暂停与堵口等待、星隼和轰炸机放飞与翼尖净距、三档点选、受击关灯与导流板倒伏、同机双人生产信息隔离。主体 44/135。

- [x] [联邦天盾系统](../../Verification/M07.md#fed_b09-天盾系统)已验证弹架升起、雷达仰扫、只对空中目标交替发射、三档点选、受击偏斜与弹架回收、同机双人发射顺序。主体 45/135。

- [x] [联邦前进基地](../../Verification/M07.md#fed_b10-前进基地)已验证四脚展开、升桅环扫、三档点选、受击偏转与沿桅回缩、同机双人扩张地施工、己方建造圈及 12 米反隐边界。主体 46/135。

- [x] [联邦量子工程厂](../../Verification/M07.md#fed_b11-量子工程厂)已验证双框升降、磁夹同步与受损错位、暂停、取消和堵口、泰岳与母舰分流、三档点选、同机双人生产信息隔离。主体 47/135。

- [x] [联邦轨道中继器](../../Verification/M07.md#fed_b12-轨道中继器)已验证升桅展瓣、三档点选、充能对焦、施放复位、受损断光、内扣清理与重建充能，同机双人核对己方就绪动作和双方公共预警。联邦主体 27/27，五文明主体 48/135。

- [x] [议会元素学徒、破甲术士和追星法师](../../Verification/M07.md#arc_u03-元素学徒arc_u04-破甲术士与-arc_u05-追星法师)已验证三档独立点选、跑动握杖、雨幕抬掌、横划刻霜、举杖引雷、受击与松杖退场，同机双人核对施法和元素信息隔离。主体 51/135。

- [x] [议会闪电行者与治愈术士](../../Verification/M07.md#arc_u07-闪电行者与-arc_u09-治愈术士)已验证三档点选、闪电步距离与收腕、治疗边界及连线、受击翻页与垂刃合书退场，同机双人核对落点、生命和治疗线的可见范围。主体 53/135。

- [x] [议会空军静态资产](../../Verification/M07.md#议会空军静态资产)已导入风暴狮鹫与炽焰飞龙的整模和分件，验证三级细节、左右翼腕、尾部轮廓、队色槽和攻击挂点。

- [x] [风暴狮鹫与炽焰飞龙](../../Verification/M07.md#arc_u10-风暴狮鹫与-arc_u11-炽焰飞龙)已验证三档点选、翼拍和翼腕、疾风羽减速与龙息扇区、受击失衡和卷翼坠落。同机双人五席验证技能朝向、冷却可见范围和双方退场清理。主体 55/135。

- [x] [空间法师与大元素使](../../Verification/M07.md#arc_u12-空间法师与-arc_u13-大元素使)已验证双环瞬移、占用落点拒绝、禁锢边界、三晶聚合及折杖退场。同机双人五席核对落点、禁锢计时和施法信息可见范围。主体 57/135。

- [x] [议会石质双足静态资产](../../Verification/M07.md#议会石质双足静态资产)已导入守律巨像与奥术泰坦的整模和分件，验证三级细节、脚底高度、队色槽、巨盾和双冠环轮廓及装配挂点。

- [x] [守律巨像与奥术泰坦](../../Verification/M07.md#arc_u14-守律巨像与-arc_u15-奥术泰坦)已通过三档点选、重步与水平腰环、转盾投矛、星核推送、领域边界及沉降退场验收。同机双人五席复核领域姿态、私有计时与双方残骸清理。主体 59/135。

- [x] [水晶净化塔与奥术学院静态资产](../../Verification/M07.md#水晶净化塔与奥术学院静态资产)已导入两套整模和 17 个分件，验证三级细节、占地边界、队色槽及卸载和出兵挂点。
- [x] [水晶净化塔与奥术学院实战动作](../../Verification/M07.md#arc_b02-水晶净化塔与-arc_b03-奥术学院)已验证卸货、补充采晶仪、三门依次开启与三种法师出场、暂停与堵口、三档点选、晶柱碎裂和廊拱坍塌。同机双人五席复核生产信息隔离及双方残骸清理。主体 61/135。
- [x] [元素高塔与魔法棱塔静态资产](../../Verification/M07.md#元素高塔与魔法棱塔静态资产)已验证两套整模、18 个分件、三级细节、占地、队色槽、三面顶镜、棱晶和储能及出射挂点。
- [x] [元素高塔与魔法棱塔实战动作](../../Verification/M07.md#arc_b04-元素高塔与-arc_b05-魔法棱塔)已验证三镜切换、己方储能、对地短束、隐藏后熄灭、三档点选、受击复位和坍塌清理。同机双人五席复核储能隔离、双方可见效果及残骸。主体 63/135。
- [x] [律典图书馆与魔像工坊静态资产](../../Verification/M07.md#律典图书馆与魔像工坊静态资产)已验证两套整模和 23 个分件的三级细节、建筑占地、队色槽、环廊书轮、书脊、成对石手、吊环和生产出口。
- [x] [律典图书馆与魔像工坊实战动作](../../Verification/M07.md#arc_b06-律典图书馆与-arc_b07-魔像工坊)已验证研究加速与书签、取消、生产暂停、堵口交付、三档点选、受损和退场。同机双人五席复核研究与生产信息隔离、魔像出场和残骸清理。主体 65/135。
- [x] [浮空圣坛与雷暴尖塔静态资产](../../Verification/M07.md#浮空圣坛与雷暴尖塔静态资产)已验证两套整模和 17 个分件的三级细节、占地、队色槽、分层浮盘、风旗、双叉导体及空军出口和出射挂点。
- [x] [浮空圣坛与雷暴尖塔实战动作](../../Verification/M07.md#arc_b08-浮空圣坛与-arc_b09-雷暴尖塔)已验证生产暂停与取消、堵口放行、两种飞兽起飞、交替蓄电、对空放电、三档点选、受损和退场。同机双人五席复核生产信息隔离、飞兽位置同步、放电和残骸清理。主体 67/135。
- [x] [空间信标与高等奥术院静态资产](../../Verification/M07.md#空间信标与高等奥术院静态资产)已验证两套整模和 13 个分件的三级细节、占地、队色槽、开口竖环、探镜挂点、内外庭院、双扇门、分块悬石及地面出口。
- [x] [空间信标与高等奥术院实战动作](../../Verification/M07.md#arc_b10-空间信标与-arc_b11-高等奥术院)已验证探镜巡弧、悬石旋转与升降、暂停取消、堵口放行、守律巨像与泰坦出场、三档点选、受损及退场。同机双人五席复核生产信息隔离、部署与残骸清理。主体 69/135。
- [x] [群星观测台静态资产](../../Verification/M07.md#群星观测台静态资产)已验证整模和 10 个分件的三级细节、占地、队色槽、内外圆轨、俯仰支架、斜望筒、出射挂点、四块晶镜与独立批次标记。
- [x] [群星观测台实战动作](../../Verification/M07.md#arc_b12-群星观测台)已验证升起、追踪、锁定、三档点选、五批逐格熄灯、晶镜碎裂、筒身下垂和摧毁后末批命中。同机双人五席复核研究后六批预警、伤害、冷却隔离与残骸清理。主体 70/135。
- [x] [太虚三种步兵静态资产](../../Verification/M07.md#太虚三种步兵静态资产)已核对外门剑修、破罡剑修、御雷弟子的三个整模和 28 个分件，验证三级细节、队色、接地、刃宽、剑尖与双符挂点。
- [x] [太虚三种步兵实战动作](../../Verification/M07.md#太虚三种步兵实战动作)已验证三种步态、拔剑横切、双手直刺、双符收拢、三档点选、受击和退场。同机双人五席复核施法朝向、冷却隔离、破甲、空中减速和残骸清理。主体 73/135。
- [x] [御剑修士与青云剑卫静态资产](../../Verification/M07.md#御剑修士与青云剑卫静态资产)已验证两套整模与 15 个分件、三级细节、双脚贴合剑面、剑根挂点、地面单板和空中双翼。
- [x] [御剑修士与青云剑卫实战动作](../../Verification/M07.md#御剑修士与青云剑卫实战动作)通过贴坡、冲锋首击、双剑分击、凌云减伤、退场及同机双人视野验证。主体 75/135。
- [x] [灵药修士静态资产](../../Verification/M07.md#灵药修士静态资产)已验证整模与 12 个分件、三级细节、药囊、葫芦双腹轮廓和瓶口挂点。
- [x] [灵药修士实战动作](../../Verification/M07.md#灵药修士实战动作)已验证扶囊快跑、拔塞送丹、单次恢复 160 点、退场、三席视野隔离和同机双人表现。主体 76/135。
- [x] [天舟战舰静态资产](../../Verification/M07.md#天舟战舰静态资产)已验证整模与八个分件、三级细节、竖帆、艏炮净空、艏炮与舷炮挂点。
- [x] [天舟战舰实战动作](../../Verification/M07.md#天舟战舰实战动作)通过船首领转、尾舵回正、舷炮俯射、艏炮齐射、帆裂斜沉和同机双人视野验证。主体 77/135。
- [x] [遁影剑修静态资产](../../Verification/M07.md#遁影剑修静态资产)已验证整模与十个分件、三级细节、短斗篷、双手挂点及反手双刃轮廓。
- [x] [遁影剑修实战动作](../../Verification/M07.md#遁影剑修实战动作)已验证伏身收剑、破隐双掷、受击倒地及同机双人侦测和视野隔离。主体 78/135。
- [x] [阵法宗师静态资产](../../Verification/M07.md#阵法宗师静态资产)已验证整模与 12 个分件、三级细节、八角盘旋转净空、玉心挂点及托掌高度。
- [x] [阵法宗师实战动作](../../Verification/M07.md#阵法宗师实战动作)已验证平托旋盘、长袖后掠、翻盘、合掌举盘、碎片退场和同机双人视野。主体 79/135。
- [x] [化神剑尊静态资产](../../Verification/M07.md#化神剑尊静态资产)已验证整模及 11 个分件、三级细节、剑根和推掌挂点、垂剑净空及剑翼展开范围。
- [x] [化神剑尊实战动作](../../Verification/M07.md#化神剑尊实战动作)已验证巨剑悬停、双掌推剑、化神展翼、实际攻击间隔、插地退场和同机双人视野。主体 80/135。
- [x] [太古真龙静态资产](../../Verification/M07.md#太古真龙静态资产)已验证整模与 14 个分件、三级细节、九段曲脊、龙口挂点、分叉角与长须。
- [x] [太古真龙实战动作](../../Verification/M07.md#太古真龙实战动作)已验证龙首领转、曲脊随动、俯冲、吐息扇面、盘落及同机双人视野。主体 81/135。
- [x] [炼晶阁静态资产](../../Verification/M07.md#炼晶阁静态资产)已验证整模和 10 个分件、三级细节、占地、卸货及出兵挂点。
- [x] [炼晶阁实战动作](../../Verification/M07.md#炼晶阁实战动作)已验证背篓交接、提斗入炉与回落、出兵阻塞与放行、炉砖散落和同机双人视野。主体 82/135。
- [x] [弟子院静态资产](../../Verification/M07.md#弟子院静态资产)已验证整模与 9 个分件、三级细节、方院占地和出兵挂点。
- [x] [弟子院实战动作](../../Verification/M07.md#弟子院实战动作)已验证厢房合拢、木靶轻摇、剑架振起、三种弟子依次出列、暂停与阻塞、损毁和同机双人视野。主体 83/135。
- [x] [聚灵阵静态资产](../../Verification/M07.md#聚灵阵静态资产)已验证整模与 13 个分件、三级细节、圆台占地、闭关和结阵挂点。
- [x] [聚灵阵实战动作](../../Verification/M07.md#聚灵阵实战动作)已验证三碑升起、三阵切换、闭关与中断、玉轮碎落及双人视野隔离。主体 84/135。
- [x] [守山剑阵静态资产](../../Verification/M07.md#守山剑阵静态资产)已验证整模与 9 个分件、三级细节、矮台占地和剑尖挂点。

### M08　声音、特效与视觉可读性

**依赖**　M07、A04、A05、C08

**目标文件**　`Content/Audio`、`Content/Effects`、`Content/UI`、`Source/GardenOfRealms/GardenOfRealms.Build.cs`

**验收入口**　`Source/GardenOfRealms/Private/Tests/ArtTests.cpp` 中的 `GardenOfRealms.Art.ReadableWarnings`

**接口**　`FRealmPresentationEvent` 使用事件 ID、类别、路层、公开性、目标席位和发生步数过滤表现。

**表现交付**　按[能力表现表](../../Data/EffectBriefs.csv)逐项绑定。先接通范围与状态，再加粒子、音效和界面动效。按[五方交火](../specs/2026-12-26-animation-vfx.md#五方交火的形状和节拍)对照五种主战普攻和 A06，复测 EMR_A10 与 EMR_A17 叠加、ARC_T07 研究前后。随后录制[桥头交火](../specs/2026-12-26-animation-vfx.md#一场桥头交火)，再按[五种终极分镜](../../Art/UltimateStoryboards.svg)同场触发。覆盖换线加速、阵法失效、装载失败、同灯争抢、湿地反应、读档恢复及失去探隐。测试需区分动作已播放、命中已确认和状态已解除。

- [ ] 1. 设置测试场景。五文明技能同屏、低画质、静音、色觉辅助、不可见敌人。关键断言为 `TestTrue(TEXT("Warnings"), PublicVisualWarnings == Expected && HiddenEvents == 0)`。
- [ ] 2. 运行 `Automation RunTests GardenOfRealms.Art.ReadableWarnings`，确认用例已注册，在实现前复现风险。预警只靠声音或颜色，迷雾中出现不应看见的特效。
- [ ] 3. 接入 Niagara、武器与地表命中、环境循环声、三声站钟和五文明界面主题。视野过滤在生成声音、粒子、投影之前完成。限制重复语音，保留受袭、潮期和终极能力的文字、范围及图形提示。
- [ ] 4. 重建后再运行 `Automation RunTests GardenOfRealms.Art.ReadableWarnings`，确认用例通过并核对以下结果。86 项均有有效和无效条件记录。三种攻击有公开预警，两种支援无攻击警报。双端查桥面、桥下、迷雾和减弱动态效果。1080p 与 1440p 无裁切，三档镜头可读，混战无提示丢失并进入 Q05 性能采样。
- [ ] 5. 留存输入、预期和实际结果。复核本次差异后按任务提交，建议主题为 `Finish accessible battlefield feedback`。

## 计算口径

四套布局共 2×1 + 3×2 + 4×3 + 5×4 = 40 个不同起止的有序出生对。40 对 × 3 类移动 × 5 种潮态 = 600 组基础检查。桥下旧路关闭疏散另做回归。最终报告对照 [TestMatrix](../../Data/TestMatrix.csv) 记录地图修订。
