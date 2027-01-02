# 《万象之庭》完整开发总计划 Implementation Plan

> **2027-01-02 排期变更**　先执行[八区大地图 O1–O6](2027-01-02-open-eight.md)，地图验收前暂停其他开发与测试。OPEN 取代白鹭湾，取消界潮和跨河限制。下文涉及 BAY 的任务与结果仅供历史追溯。

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**目标**　完成八区大地图五文明单机与局域网会战，全部功能、正式资产、平衡和稳定性验收后一次发布。

**架构**　以单一 UE 运行时模块承载权威规则。先完成一个可从菜单打到结算的双文明内部版本，用五个独立 ID 同步验证席位与性能，再扩充内容。每个阶段只承诺表中明确的验收范围。

**技术栈**　UE 5.9、C++、Enhanced Input、UMG、NavigationSystem、Niagara、OnlineSubsystemNull、Automation、Gauntlet、Git LFS、Blender。

**设计依据**　[游戏总纲](../specs/2026-12-26-game-design.md) · [文明设定](../specs/2026-12-26-civilizations.md) · [数据字典](../specs/2026-12-26-units-buildings.md) · [战场设定](../specs/2026-12-26-maps.md) · [技术架构](../specs/2026-12-26-technical-architecture.md) · [美术与工具](../specs/2026-12-26-art-production.md) · [文档索引](../../README.md)

## 全局约束

- UE 5.9、Win64、简体中文、单一 GardenOfRealms 运行时模块。遵循 本地 `AGENTS.md` 的目录、构建和测试规范。
- 2–5 席自由混战，真人与 AI 共享五个唯一文明名额。每方一座不可重建的固定核心。新图地面路线常开。
- 按下列依赖实施。路径相对项目根目录，`模块` 指 `Source/GardenOfRealms/`。代码任务使用该模块下的 Public 和 Private。蓝图、地图与模型用编辑器创建和移动。
- 每个任务先增加测试或验收场景，编译 Development Editor 后验证未满足行为，再实现并复测。下列断言为测试意图示例，变量由同任务夹具构造。编辑器控制台按用例全名运行，出现 0 条用例、编译失败或缺少证据不能记为通过。多人变更另查 PIE 两端。
- 阶段完成时记录环境、修订、结果与问题。提交前只暂存本任务内容，检查 `git diff --cached`。本地令牌、编辑器缓存和代理设置排除在外。

## 重点复核

- G01　测试过滤器存在但没有发现任何项目用例。
- G02　单位引用其他文明工厂、循环前置或缺失能力。
- G03　两名真人、真人与 AI 或存档可能带入相同文明。
- G04　多人检出只有 LFS 指针或误带本地令牌。
- G05　编辑器依赖临时关卡导致打包版本找不到启动地图。

---

## 里程碑和资源预算

**当前进度**　[P0 工程](../../Verification/P0.md)、[P1 操作](../../Verification/P1.md)和 [P2 白鹭湾首局](../../Verification/P2.md)已有验收记录。内部开发包支持联邦与王庭双人单机会战、白鹭湾 2–5 席局域网会战。[五件美术样板](../../Verification/M06.md)已完成试制、导入复测与白鹭湾实战验收。[P3 局域网](../../Verification/P3.md)已在同机验证房间、加载、席位视野、掉线接管和五进程连续重开 20 次，跨设备测试待完成。[P4 文明玩法](../../Verification/P4.md)已通过议会元素反应、太虚仙盟培养与阵法、永夜帝国魂灯回收与重塑的专项测试。双人 PIE 已验证三阵切换及魂灯入库、取消和再出兵。C06 已验收 75 种单位与 60 种设施的主职和运行路径。双人 PIE 已验证空军生产、移动和治疗。C07 已验证三时代、60 项研究的队列、五方经济线、五项生命上限研究，五方军事线和防御线。研究面板已开放 60/60 项，联邦、议会和王庭的终极能力研究已通过专项测试。C08 已验证五方侦察、三种主动隐形和七项机动与临时防御技能，以及短点射、化神、三种空中减速、碎甲、四项武器被动技能、六项范围技能、三项持续效果、雷翼扑击、断骨、龙息、天舟齐射、地毯轰炸、剑雨、真龙吐息、骨龙吐息、联邦架炮、三种同层冲刺、锁定齐射、林间齐射和夜幕。86 项能力已验证通用指令拒绝场景，并整理了[技能效果测试表](../../Verification/AbilityCoverage.csv)。[能力栏](../../Verification/P4.md#c08单选能力栏和设施状态)已接入 86 项能力，双人 PIE 已验证侦察施放和设施倒计时。单机已验证三种攻击型终极能力重叠预警与镜头外方向。五席同一步施放已核对预警隔离、恢复和五次重塑。已验证五方终极设施重建后重新充能及永夜取消重塑只返还一次。双人 PIE 已核对鹰骑士盘旋和万物复苏的独立到期与敌我可见信息。五方终极能力栏已核对研究效果，议会六批陨石已通过双人 PIE。王庭迁营、生命泉涌、元素储备与闭关结阵已验证研究提示。五文明采集者已显示研究后的运量和本趟货物，永夜增容已通过双人 PIE。联邦工厂已显示供电与产线叠加速率，双人 PIE 已对照研究前后的换线时间。五席终极能力同放时已验证施法方出局后清除后续预警，保留同一步命中。永夜投石车在两批陨石之间攻破议会核心的五席实测已通过。[五席攻城终局](../../Verification/P4.md#c08五席攻城终局)已验证王庭出局后收回指挥权、永夜独胜及战报出局顺序。双人 PIE 已核对[单位技能说明](../../Verification/P4.md#c08单位技能效果与研究升级)中的反隐、符文甲和元素禁锢。联邦锁定齐射已验证误点提示及立即重试。闪电步已验证桥面拒绝跨层及双人超距重试。双人 PIE 已核对闪电步、御剑冲锋和梦魇冲锋的落点距离和冷却预览。双人实测已确认太虚只强化首击、永夜只对沿途首个敌军追加 45 点伤害。三种冲刺已提示同层可见地面单位占用，双人 PIE 已验证梦魇冲锋改点重试。已验证地毯轰炸的投弹顺序和剑雨的同区三轮提示。剑雨已验证 32 米边界和访客超距改点。已核对 71 项可下令技能的基础费用、计时和反制提示。[联邦与议会](../../Verification/P4.md#c08联邦与议会的炮车布阵和断电)已核对两种出生位的湿地连锁和断电补车。[联邦与太虚](../../Verification/P4.md#c08联邦炮车与太虚闭关)已核对前置工厂供电和阵眼闭关的时间窗口。[炮台截击](../../Verification/P4.md#c08联邦炮台截击王庭迁营)和[清灯守矿](../../Verification/P4.md#c08联邦清灯与守矿)已通过，[议会三组对抗](../../Verification/P4.md#c08议会陨火与太虚阵法)已核对阵法、迁营和清灯，[其余三组](../../Verification/P4.md#c08太虚闭关与王庭前线补给)已验证前线补给、精锐补员和绕行突袭。十组文明局部对抗共 66 场通过。[混合地表](../../Verification/P4.md#c08议会出局时清除混合地表)已修复议会出局后残留减速和地表提示。[双人地表同步](../../Verification/P4.md#c08双人混合地表同步与出局清理)已在同机五席 PIE 验证。[五席攻城](../../Verification/P4.md#c08五席攻城预警帧间隔)已留存预警帧间隔和连续性记录。[双人五席混合攻城](../../Verification/P4.md#c08双人五席混合攻城)已验证同机主客端的区域提示与地表清理。[斥候反隐标记](../../Verification/P4.md#c08斥候反隐标记)已接入五方，议会已留存双人实测画面。[隐形与探测提示](../../Verification/P4.md#c08隐形与探测提示)已验证反隐生效和到期。[光学隐形与开火显形](../../Verification/P4.md#c08光学隐形与开火显形)已核对双方状态和伤害。[机甲模型复测](../../Verification/P4.md#c08光学隐形机甲模型复测)已核对双方隐形与开火后的可见性。[议会地表图标](../../Verification/P4.md#c08议会地表图标)已通过同机双人视野和清理复测。[桥面和坡道地表提示](../../Verification/P4.md#c08桥面和坡道地表提示)已通过同机双人复测。[桥下雨幕与桥面干霜](../../Verification/P4.md#c08桥下雨幕与桥面干霜)已通过同机双人复测。[白鹭湾单图整合](../../Verification/P5.md#白鹭湾单图整合)统一了单机与局域网的四套布局。[白鹭湾界潮](../../Verification/P5.md)已验证定时开关、桥内疏散和桥外改道。双向各 6 辆采集车已通过疏散间距测试。已验证混编车队绕开出口停驻车辆。关路后驶入和原有 9 条路线被占用的疏散测试已通过。已验证头车抵岸后的动态避让和闸口停车。[三声站钟与桥下预警](../../Verification/P5.md#m03-三声站钟与桥下预警)已通过白鹭湾双人开声和静音复测。[第三辆车上岸后横向来车](../../Verification/P5.md#m03-第三辆车上岸后的横向来车)已通过双人复测。[基地禁建出口](../../Verification/P5.md#m02-基地禁建出口)保留四套布局的禁建出口。[四套布局与永久道路](../../Verification/P5.md#四套布局与永久道路)已通过 600 组路线和 80 条备用路线净空检查。[出口窄道疏散](../../Verification/P5.md#m03-白鹭湾出口窄道疏散)已通过双人复测。[两岸封路与恢复](../../Verification/P5.md#m03-两岸封路与恢复)已通过 12 辆混编车和同机双人五席复测。[建筑改道](../../Verification/P5.md#m04-沿途增建建筑后的改道)已通过四套布局和双人五席复测。[出生公平性](../../Verification/P5.md#m05-出生点公平性)已通过五文明、14 个起点和开闭潮共 140 组实测。P5 的 M01–M05 均已验收。[P6 的 A03](../../Verification/P6.md)已通过五文明三档难度的 15 组策略测试，[A04](../../Verification/P6.md#a04-白鹭湾预览与电脑难度)已验收单机与局域网开局、百科、战斗界面及[五文明状态栏和快捷键](../../Verification/P6.md#a04-五文明状态栏和快捷键)。[A05](../../Verification/P6.md#a05-视觉辅助)已验收本地选项、输入焦点、单机暂停、联机菜单和视觉辅助。[A06](../../Verification/P6.md#a06-五席复杂状态恢复) 已验收单机保存、备份和整局恢复。联机版本为 63，单机模拟规则版本为 52，内容版本为 3。[C08 全量能力](../../Verification/P4.md#c08-逐项技能验收与定向提示)已验收 86 项效果与指令。[C07](../../Verification/P4.md#c07-五文明整局研究恢复) 已验收五文明三时代、60 项研究与整局恢复。[A07](../../Verification/P6.md#a07-战报和重开) 已验收战报、单机重开与局域网回房。P7 已完成 M06。M07 已接入 135 个主体、195 张基础与研究图标、71 张主动技能图和白鹭湾地标，已核对[动作和导入源文件](../../Verification/M07.md#动作与导入源文件核对)并验证[两席实包单机](../../Verification/M07.md#白鹭湾独立包单机与读档)。[正式地表远景盲辨](../../Verification/M07.md#白鹭湾正式地表远景盲辨材料)待真人首次作答。复选框只在验收证据齐备后勾选。全程个人主导，AI 辅助，先估人日再根据实际产率修订。

| 阶段 | 交付与任务 | 放行条件 | 人日 |
|---|---|---|---:|
| P0 | 本文 G01–G05，工程、数据、工具与测试基线 | 规则能读、错误能报、空白开发包可启动 | 10–20 |
| P1 | [基础操作 R01–R04](2026-12-26-rts-foundation.md) | 镜头、选择、编队、命令与集群通行可验 | 30–50 |
| P2 | [完整首局 R05–R10](2026-12-26-rts-foundation.md)，并完成 M01、C01、C04、A01、A02 基础版本 | 联邦和王庭交换出生位能打完一局，五席与 400 单位独立压测 | 50–80 |
| P3 | [局域网 L01–L07](2026-12-26-multiplayer.md) | 真机建房，2–5 席具备唯一性、结算与接管 | 40–70 |
| P4 | [文明 C01–C08](2026-12-26-civilization-development.md) | 75 单位、60 建筑、60 研究、86 能力记录全部有效 | 85–140 |
| P5 | [地图 M01–M05](2026-12-26-map-development.md) | 白鹭湾四种人数全部可达，资源公平 | 45–75 |
| P6 | [体验 A01–A07](2026-12-26-ai-development.md) | 三档 AI、菜单、设置、百科、存读档与结算可独立使用 | 45–75 |
| P7 | [美术 M06–M08](2026-12-26-map-development.md) | 135 份动作说明、86 份能力表现、白鹭湾环境和声音逐项验收，三档镜头、静音与低画质可辨 | 300–600 |
| P8 | [测试 Q01–Q08](2026-12-26-testing-release.md) | 自动化、多机、性能、平衡与干净环境验收 | 65–110 |
| **总计** | **完整 Win64 版本** | **内部检查点不对外分批发行** | **670–1,220** |

早期引用的专项任务只计一次。P2 计入初版，P4–P7 对应补齐、迭代和正式验收。测试从 P0 开始，P8 集中做全量回归。按每年 220 个有效工作日折算约 3–5.5 个全职人年，未计等待设备或外部授权的日历时间。没有承诺上线日期。

### 美术制作顺序

在 P1 选定斜俯视机位与角色比例。P2 用灰盒检验采集、火力方向、桥上桥下和工坊迁移，同时试制 M06 五件样板。P4 将主动、被动与文明机制的事件逐项对照[能力表现表](../../Data/EffectBriefs.csv)。P5 分图验证界潮和道路标志，P6 接入静音、色觉辅助与减少动态效果选项。

P7 对照[五文明美术设定](../specs/2026-12-27-faction-art-direction.md)、[造型色板](../../Art/RealmStyleGuide.svg)和[动作表](../../Data/AnimationBriefs.csv)，先评 25 个代表性主体的远景剪影，再补齐单位、建筑、图标与场景。按[动画与特效设计](../specs/2026-12-26-animation-vfx.md)交付声音和特效。每批保留短片、远景灰度图、来源和性能采样。复用动作与效果按实际制作量计入原预算，样板通过后根据工时更新估算。P8 复测五方同时发动终极与 400 单位混战。

### 依赖与复核顺序

首次开发的建议顺序为 G01–G05 → R01–R05 → R08 → R06、R07、R09 → M01 → C01、C04 基础机制 → A01、A02 基础行为 → R10。R08 的视野接口先于施工校验，M01 的灰盒用于验证上下层。在 P2 结束时只验收本阶段试验范围，后续专项仍须按正式资产和全部地图重验。

1. P0 确认工程可编译、数据有一致身份。P1 完成镜头与命令后可开始五件资产样板，优先确认占地和轮廓。
2. P2 的白鹭湾灰盒先使用永久路和可手动切换的旧路。基础 AI 会采集、生产、进攻和守核心。只使用本阶段已经可用的兵种，另外三文明用互异占位数据测试容量。禁止借用重复文明绕过校验。
3. 首局后记录工程、模型、动画、关卡和修复分别消耗的人日，按剩余件数乘实测每件时间更新估算。若性能不足，先查导航、动画和同步。任何降低人数、单位量或取消地图的调整需要重新确认范围。
4. 五人连接验证完成后，P4 和 P5 可按共同数据定义并行推进。P6 的 AI 行为按正式兵种与地图重新验证。P7 分批替换，每一批都重测选择、碰撞和帧时间。
5. 候选包冻结规则修订与地图版本。修复问题时回归受影响的所有人数和文明，将失败种子永久保留。正式发布时只包含可发行资产与所需运行依赖。

## 后续开发用的构建基线

从项目根目录运行 PowerShell。构建前关闭编辑器。以下命令为后续执行说明。

```powershell
$engine = 'D:\Epic Games\UE_5.9\Engine'
$project = (Resolve-Path .\GardenOfRealms.uproject).Path
& "$engine\Build\BatchFiles\Build.bat" GardenOfRealmsEditor Win64 Development "-Project=$project" -WaitMutex
if ($LASTEXITCODE -ne 0) { throw 'Editor build failed' }
& "$engine\Binaries\Win64\UnrealEditor.exe" $project
```

编辑器控制台整套命令为 `Automation RunTests GardenOfRealms`。用例未被发现时先检查测试文件和模块编译状态。多人按两人 PIE 验证两端，再用独立包做不同进程和不同电脑的测试。

## P0 任务

### G01　工程与测试发现

**依赖**　当前 UE 工程和总纲

**目标文件**　`GardenOfRealms.uproject`、`Source/GardenOfRealms/GardenOfRealms.Build.cs`、`模块/Public/Core/RealmTypes.h`

**验收入口**　`Source/GardenOfRealms/Private/Tests/BootstrapTests.cpp` 中的 `GardenOfRealms.Bootstrap.FiveSeats`

**接口**　`FRealmSeat` 与 `FRealmMatchConfig` 依照技术架构定义，`constexpr int32 MaxRealmSeats = 5`。

- [x] 1. 设置测试场景。默认规则和五个空席位。关键断言为 `TestEqual(TEXT("MaxSeats"), MaxRealmSeats, 5)`。
- [x] 2. 运行 `Automation RunTests GardenOfRealms.Bootstrap.FiveSeats`，确认用例已注册，在实现前复现风险。测试过滤器存在但没有发现任何项目用例。
- [x] 3. 建立测试注册与数据类型，维持现有单一运行时模块。在模块中仅按任务实际使用添加依赖。
- [x] 4. 重建后再运行 `Automation RunTests GardenOfRealms.Bootstrap.FiveSeats`，确认用例通过并核对以下结果。Win64 Development Editor 构建成功，测试列表出现并运行该用例。
- [x] 5. 留存输入、预期和实际结果。复核本次差异后按任务提交，建议主题为 `Add realm configuration types`。

### G02　验证策划数据与引用

**依赖**　G01

**目标文件**　`模块/Public/Core/RealmCatalog.h`、`模块/Private/Core/RealmCatalog.cpp`、`Content/Data/DA_RealmCatalog`

**验收入口**　`Source/GardenOfRealms/Private/Tests/CatalogTests.cpp` 中的 `GardenOfRealms.Catalog.ValidateReferences`

**接口**　`bool FRealmCatalog::Validate(TArray<FString>& OutErrors) const`。固定四张输入表为 Units、Buildings、Technologies、Abilities。

- [x] 1. 设置测试场景。正确表和将 FED_U03 的 ProducerId 替换为 EMR_B03 的副本。关键断言为 `TestFalse(TEXT("ForeignProducer"), BadCatalog.Validate(Errors))`。
- [x] 2. 运行 `Automation RunTests GardenOfRealms.Catalog.ValidateReferences`，确认用例已注册，在实现前复现风险。单位引用其他文明工厂、循环前置或缺失能力。
- [x] 3. 定义按 ID 检索的不可变目录，按列校验引用、数量、阵营、数值范围、前置无环与效果标识。P0 可使用测试替身，C08 放行前逐条绑定正式处理器。失败列出行号与 ID，拒绝替换有效目录。
- [x] 4. 重建后再运行 `Automation RunTests GardenOfRealms.Catalog.ValidateReferences`，确认用例通过并核对以下结果。有效表恰有 75、60、60、86 条，坏表保留具体错误，打包后可离线读取。
- [x] 5. 留存输入、预期和实际结果。复核本次差异后按任务提交，建议主题为 `Validate realm content catalog`。

### G03　冻结席位与配置

**依赖**　G01、G02

**目标文件**　`模块/Public/Core/RealmMatchRules.h`、`模块/Private/Core/RealmMatchRules.cpp`

**验收入口**　`Source/GardenOfRealms/Private/Tests/MatchTests.cpp` 中的 `GardenOfRealms.Match.InvalidSeatConfig`

**接口**　`ERealmConfigResult FRealmMatchRules::Validate(const FRealmMatchConfig& Config)`。成功返回 Valid，失败区分人数、文明、出生、地图和版本。

- [x] 1. 设置测试场景。2–5 席各一组合法配置，另给 1 席、6 席、重复文明、重复出生及无效地图。关键断言为 `TestTrue(TEXT("Duplicate"), Result == ERealmConfigResult::DuplicateCivilization)`。
- [x] 2. 运行 `Automation RunTests GardenOfRealms.Match.InvalidSeatConfig`，确认用例已注册，在实现前复现风险。两名真人、真人与 AI 或存档可能带入相同文明。
- [x] 3. 建立大厅、开始、加载和测试共用的合法性入口。一个席位绑定一种文明和一个互异出生点，人数必须等于布局容量。
- [x] 4. 重建后再运行 `Automation RunTests GardenOfRealms.Match.InvalidSeatConfig`，确认用例通过并核对以下结果。全五席恰为五文明，所有坏输入在生成实体前失败。
- [x] 5. 留存输入、预期和实际结果。复核本次差异后按任务提交，建议主题为 `Validate unique match seats`。

### G04　资产跟踪与重新检出

**依赖**　G02

**目标文件**　`.gitattributes`、`.gitignore`、`Content/Data/DA_RealmCatalog.uasset`。源资产后续在 `ArtSource/` 维护

**验收入口**　`Source/GardenOfRealms/Private/Tests/AssetsTests.cpp` 中的 `GardenOfRealms.Assets.CatalogAvailable`

**接口**　`URealmCatalogAsset` 以软引用加载 `/Game/Data/DA_RealmCatalog.DA_RealmCatalog`，缺失时阻止开局。

- [x] 1. 设置测试场景。在隔离测试检出中模拟目录资产缺失并校验正式内容引用。关键断言为 `TestNotNull(TEXT("Catalog"), LoadedCatalog)`。
- [x] 2. 运行 `Automation RunTests GardenOfRealms.Assets.CatalogAvailable`，确认用例已注册，在实现前复现风险。多人检出只有 LFS 指针或误带本地令牌。
- [x] 3. 核实远端 LFS 容量并跟踪 uasset、umap、blend、fbx、psd、wav 等母版，缓存及私密配置保持本地。用编辑器创建目录资产，验证重新检出。
- [x] 4. 重建后再运行 `Automation RunTests GardenOfRealms.Assets.CatalogAvailable`，确认用例通过并核对以下结果。git lfs ls-files 可列出样板，独立工作副本成功加载，差异中无本地配置。
- [x] 5. 留存输入、预期和实际结果。复核本次差异后按任务提交，建议主题为 `Track game assets and verify catalog loading`。

### G05　首个可打包启动场景

**依赖**　G03、G04

**目标文件**　`Content/Maps/L_Boot`、`Config/DefaultEngine.ini` 的游戏地图设置、`模块/Private/Core/RealmGameMode.cpp`、`模块/Public/Core/RealmGameMode.h`

**验收入口**　`Source/GardenOfRealms/Private/Tests/BootstrapTests.cpp` 中的 `GardenOfRealms.Bootstrap.OpenEntryMap`

**接口**　`ARealmGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)`，按配置进入入口或战场。

- [x] 1. 设置测试场景。干净启动，确认世界名去除 PIE 前缀后是 L_Boot。关键断言为 `TestTrue(TEXT("Boot"), WorldName.EndsWith(TEXT("L_Boot")))`。
- [x] 2. 运行 `Automation RunTests GardenOfRealms.Bootstrap.OpenEntryMap`，确认用例已注册，在实现前复现风险。编辑器依赖临时关卡导致打包版本找不到启动地图。
- [x] 3. 新建持久启动地图，设置默认游戏地图，使用 Development 打包并验证干净启动。禁止提交含设备令牌的无关行。
- [x] 4. 重建后再运行 `Automation RunTests GardenOfRealms.Bootstrap.OpenEntryMap`，确认用例通过并核对以下结果。在编辑器外打开包后出现可退出的主界面框架，日志无缺失默认地图。
- [x] 5. 留存输入、预期和实际结果。复核本次差异后按任务提交，建议主题为 `Add persistent game entry map`。

## 交接与变更记录

每次任务记录任务号、提交版本、输入地图、人数与文明、复现步骤、运行设备、预期、实际、日志或截图、缺陷编号和复验结论。按需将明细保存在团队可访问的测试报告位置，生成缓存不进入源码库。阶段未过时保留未勾选，回到对应任务修复。只有 Q08 放行后才把内部候选包标为正式完成。
