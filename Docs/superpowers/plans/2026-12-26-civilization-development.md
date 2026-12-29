# 五文明玩法、兵种与研究 Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**目标**　把 75 种单位、60 种建筑、60 项研究和 86 条能力记录落实到共享指挥系统，同时保留五种不同的战术选择。

**架构**　公共订单、资源、视野、死亡和伤害规则只实现一次。文明组件按 ID 管理额外状态，数据驱动内容和表现，通过同一方式配给真人和电脑。

**技术栈**　UE 5.9、C++、数据资产、UMG、Niagara、Automation。

**设计依据**　[文明设定](../specs/2026-12-26-civilizations.md) · [数据字典](../specs/2026-12-26-units-buildings.md) · [游戏总纲](../specs/2026-12-26-game-design.md) · [技术架构](../specs/2026-12-26-technical-architecture.md) · [文档索引](../../README.md) · [总计划](2026-12-26-development-master.md)

## 全局约束

- UE 5.9、Win64、简体中文、单一 GardenOfRealms 运行时模块。遵循 本地 `AGENTS.md` 的目录、构建和测试规范。
- 2–5 席自由混战，真人与 AI 共享五个唯一文明名额。每方一座不可重建的固定核心。界潮只改变通路。
- 所有任务均为后续实施计划。路径相对项目根目录，`模块` 指 `Source/GardenOfRealms/`。代码任务使用该模块下的 Public 和 Private。蓝图、地图与模型用编辑器创建和移动。
- 每个任务先增加测试或验收场景，编译 Development Editor 后验证未满足行为，再实现并复测。下列断言为测试意图示例，变量由同任务夹具构造。编辑器控制台按用例全名运行，出现 0 条用例、编译失败或缺少证据不能记为通过。多人变更另查 PIE 两端。
- 阶段完成时记录环境、修订、结果与问题。提交前只暂存本任务内容，检查 `git diff --cached`。本地令牌、编辑器缓存和代理设置排除在外。

## 重点复核

- C01　电站摧毁后强化重复叠加或基础生产永久停机。
- C02　同一湿地区域重复消费、跨层传导或无法解除减速。
- C03　闭关释放人口、被打断后重复突破或阵型缺员仍有增益。
- C04　迁营时生产继续、工坊复制、已付金额消失或固定核心可装载。
- C05　一盏灯同时回收和摧毁，或者亡者归来绕过人口上限。

---

## 分批接入

先完成公共 `URealmCivilizationComponent` 以及 C01、C04 的基础机制，接入 R10。P4 以 [Units](../../Data/Units.csv)、[Buildings](../../Data/Buildings.csv)、[Technologies](../../Data/Technologies.csv) 和 [Abilities](../../Data/Abilities.csv) 为全量清单。资源名按 FED、ARC、TAI、EMR、NGT 对应各文明。每条效果写入受支持的规则 ID 与参数，描述供显示，不通过字符串解释器执行。

**共同约定**　从 `FRealmOrder` 接收来源与目标，校验可见性及路层后才消费成本。所有变化以 20 Hz 模拟步为时间基准。可累计效果按数据字典处理，禁止表现系统二次结算。

### C01　联邦供电与模块生产

**依赖**　G02、R07、R08

**目标文件**　`模块/Public/Civilizations/RealmCivilizationComponent.h` 与 `模块/Private/Civilizations/RealmCivilizationComponent.cpp`、`模块/Public/Civilizations/RealmPowerGrid.h` 与 `模块/Private/Civilizations/RealmPowerGrid.cpp`、`Content/Civilizations/Federation/DA_FED`

**验收入口**　`Source/GardenOfRealms/Private/Tests/FederationTests.cpp` 中的 `GardenOfRealms.Federation.DisconnectGrid`

**接口**　`ERealmOrderResult URealmCivilizationComponent::ApplyOrder(const FRealmOrder& Order)`。`bool FRealmPowerGrid::Assign(uint32 StationId, uint32 TargetId)`。

- [x] 1. 设置测试场景。一座电站强化工厂再切至炮塔，删除电站并切换 B07 生产线。关键断言为 `TestTrue(TEXT("Basic"), BaseRate == 1.f && ActiveBoosts == 0)`。
- [x] 2. 运行 `Automation RunTests GardenOfRealms.Federation.DisconnectGrid`，确认用例已注册，在实现前复现风险。电站摧毁后强化重复叠加或基础生产永久停机。
- [x] 3. 一个电站仅接一目标，按表强化生产、维修或防御。切换有冷却，断电恢复基础值，生产线切换保留进度。
- [x] 4. 重建后再运行 `Automation RunTests GardenOfRealms.Federation.DisconnectGrid`，确认用例通过并核对以下结果。5 秒切换停产不重复扣款，电网灯带反映实际目标，联邦能在无电时自救。
- [x] 5. 留存输入、预期和实际结果。复核本次差异后按任务提交，建议主题为 `Implement federation power routing`。

### C02　议会元素反应

**依赖**　C01 的公共入口、R09

**目标文件**　`模块/Public/Civilizations/RealmElementField.h` 与 `模块/Private/Civilizations/RealmElementField.cpp`、`Content/Civilizations/Arcane/DA_ARC`

**验收入口**　`Source/GardenOfRealms/Private/Tests/ArcaneTests.cpp` 中的 `GardenOfRealms.Arcane.WetChain`

**接口**　`FRealmReaction FRealmElementField::React(FName AbilityId, const FRealmSurfaceCell& Cell, int64 Step)`。

- [x] 1. 设置测试场景。一片雨幕、五个敌军、上下桥重叠、两次近同时施法和一次冰面到期。关键断言为 `TestTrue(TEXT("Chain"), ExtraHits == 3 && CrossLayerHits == 0)`。
- [x] 2. 运行 `Automation RunTests GardenOfRealms.Arcane.WetChain`，确认用例已注册，在实现前复现风险。同一湿地区域重复消费、跨层传导或无法解除减速。
- [x] 3. 落实每塔 30 容量、每 3 秒 1 点、雨雷冰消耗 4/6/5。闪电不重复选取，雨火相消，冰面只减速，瞬移检查同层可达。
- [x] 4. 重建后再运行 `Automation RunTests GardenOfRealms.Arcane.WetChain`，确认用例通过并核对以下结果。能量不足无效果，塔被毁不超容，干地与湿地结果不同，T11 研究后允许四个额外命中。
- [x] 5. 留存输入、预期和实际结果。复核本次差异后按任务提交，建议主题为 `Resolve layered elemental reactions`。

### C03　仙盟弟子培养与阵法

**依赖**　C01 的公共入口、R09

**目标文件**　`模块/Public/Civilizations/RealmCultivation.h` 与 `模块/Private/Civilizations/RealmCultivation.cpp`、`Content/Civilizations/Taixu/DA_TAI`

**验收入口**　`Source/GardenOfRealms/Private/Tests/TaixuTests.cpp` 中的 `GardenOfRealms.Taixu.RetreatInterrupted`

**接口**　`bool FRealmCultivation::BeginRetreat(uint32 UnitId, uint32 AnchorId)`、`void UpdateFormation(int64 Step)`。

- [x] 1. 设置测试场景。三名合格弟子，100 修为者闭关，19 秒后阵眼被毁并重新尝试。关键断言为 `TestTrue(TEXT("Abort"), Cultivation == 100 && Rank == 0 && !bFormationActive)`。
- [x] 2. 运行 `Automation RunTests GardenOfRealms.Taixu.RetreatInterrupted`，确认用例已注册，在实现前复现风险。闭关释放人口、被打断后重复突破或阵型缺员仍有增益。
- [x] 3. 实现修为、单人闭关、两次突破上限、阵眼容量与三个阵型，统一处理阵眼损毁、主动中断及出口阻塞。万剑归宗依赖运行剑阵。
- [x] 4. 重建后再运行 `Automation RunTests GardenOfRealms.Taixu.RetreatInterrupted`，确认用例通过并核对以下结果。闭关 20 秒后只消耗一次修为，全程占人口，三人恢复阵形后才获得增益。
- [x] 5. 留存输入、预期和实际结果。复核本次差异后按任务提交，建议主题为 `Add cultivation and formation rules`。

### C04　王庭携带工坊

**依赖**　C01 的公共入口、R07、R08

**目标文件**　`模块/Public/Civilizations/RealmMobileWorkshop.h` 与 `模块/Private/Civilizations/RealmMobileWorkshop.cpp`、`Content/Civilizations/Emerald/DA_EMR`

**验收入口**　`Source/GardenOfRealms/Private/Tests/EmeraldTests.cpp` 中的 `GardenOfRealms.Emerald.MoveWorkshop`

**接口**　`bool FRealmMobileWorkshop::Pack(uint32 BeastId, uint32 WorkshopId)`、`bool Deploy(FIntPoint Cell)`。

- [x] 1. 设置测试场景。半完成队列、巨兽 U09、一座 B03、非法落点、移动中阵亡和装载 B01 请求。关键断言为 `TestTrue(TEXT("Paused"), Paid == Before && Spawned == 0 && !bCorePacked)`。
- [x] 2. 运行 `Automation RunTests GardenOfRealms.Emerald.MoveWorkshop`，确认用例已注册，在实现前复现风险。迁营时生产继续、工坊复制、已付金额消失或固定核心可装载。
- [x] 3. 仅可装载一座同席位 B03。装载与展开各 6 秒。暂停队列、保留付款和人口，拒绝无空间落点，运输阵亡统一结清，允许重造巨兽。
- [x] 4. 重建后再运行 `Automation RunTests GardenOfRealms.Emerald.MoveWorkshop`，确认用例通过并核对以下结果。换矿后续造一次、巨兽销毁释放在造预留，U01 和 U12 能使用每图林地。
- [x] 5. 留存输入、预期和实际结果。复核本次差异后按任务提交，建议主题为 `Move one emerald workshop safely`。

四套布局的[迁营与林地复验](../../Verification/P4.md#白鹭湾布局调整后的文明复验)已通过。

### C05　帝国回收和重塑

**依赖**　C01 的公共入口、R09

**目标文件**　`模块/Public/Civilizations/RealmSoulLedger.h` 与 `模块/Private/Civilizations/RealmSoulLedger.cpp`、`Content/Civilizations/EternalNight/DA_NGT`

**验收入口**　`Source/GardenOfRealms/Private/Tests/EternalNightTests.cpp` 中的 `GardenOfRealms.EternalNight.ConsumeOnce`

**接口**　`bool FRealmSoulLedger::Collect(uint32 DeathId, uint32 CollectorId)`、`bool QueueReform(uint32 DeathId, uint32 TowerId)`。

- [x] 1. 设置测试场景。U03 与终极单位死亡，灯出现 30 秒界点，双塔同抢，重复重塑，人口 79/80。关键断言为 `TestTrue(TEXT("OneRecord"), Stored + Queued + Consumed <= 1 && Reserved <= 1)`。
- [x] 2. 运行 `Automation RunTests GardenOfRealms.EternalNight.ConsumeOnce`，确认用例已注册，在实现前复现风险。一盏灯同时回收和摧毁，或者亡者归来绕过人口上限。
- [x] 3. 仅 U03–U14 的唯一死亡事件可生成魂灯。按规则收集、销毁、超时、排队、取消和转移状态，重塑价格 60%、工时 75% 向上取整。
- [x] 4. 重建后再运行 `Automation RunTests GardenOfRealms.EternalNight.ConsumeOnce`，确认用例通过并核对以下结果。终极单位无灯，亡者归来至多五条有效记录且不超人口，空库可常规生产。
- [x] 5. 留存输入、预期和实际结果。复核本次差异后按任务提交，建议主题为 `Track soul recovery and paid reconstruction`。

[验收记录与双人 PIE 操作](../../Verification/P4.md#c05-永夜帝国回收和重塑)

### C06　完成全量单位与建筑

**依赖**　C01–C05、R09

**目标文件**　`模块/Public/Core/RealmCatalog.h` 与 `模块/Private/Core/RealmCatalog.cpp`、`模块/Public/Units/RealmUnit.h` 与 `模块/Private/Units/RealmUnit.cpp`、`模块/Public/Buildings/RealmBuilding.h` 与 `模块/Private/Buildings/RealmBuilding.cpp`、`Content/Data/DA_RealmCatalog`

**验收入口**　`Source/GardenOfRealms/Private/Tests/RosterTests.cpp` 中的 `GardenOfRealms.Roster.AllDefinitions`

**接口**　`const FRealmUnitDefinition* FRealmCatalog::FindUnit(FName Id) const`、`const FRealmBuildingDefinition* FindBuilding(FName Id) const`。

- [x] 1. 设置测试场景。从基础核心逐级解锁每项，按合法科技、生产设施与人口遍历 135 条定义。关键断言为 `TestTrue(TEXT("Roster"), Trainable == 75 && Placeable == 55 && FixedCores == 5)`。
- [x] 2. 运行 `Automation RunTests GardenOfRealms.Roster.AllDefinitions`，确认用例已注册，在实现前复现风险。高阶兵种无法生产、建筑前置成环或非战斗单位试图用零间隔武器开火。
- [x] 3. 依照两表逐条连接生产者、护甲、通路、武器与模型键。B01 只从开局生成。U15 需 B11 与 B12，排队也计入同型上限。
- [x] 4. 重建后再运行 `Automation RunTests GardenOfRealms.Roster.AllDefinitions`，确认用例通过并核对以下结果。全部单位能选中、寻路、施行主职和死亡，所有设施有施工或出生、运行与摧毁路径。
- [x] 5. 留存输入、预期和实际结果。复核本次差异后按任务提交，建议主题为 `Complete playable unit and building rosters`。

[首轮验收记录](../../Verification/P4.md#c06五文明单位与建筑第一轮)覆盖全量出厂、实际移动、射击和摧毁。[支援与设施运转](../../Verification/P4.md#c06支援与设施运转)已通过项目自动化 56/56 与双人 PIE。B12 解锁 U15，完整终极能力留待 C08。

### C07　三时代与研究树

**依赖**　C06

**目标文件**　`模块/Public/Technology/RealmResearch.h` 与 `模块/Private/Technology/RealmResearch.cpp`、`Content/UI/WBP_Research`、`Content/Data/DA_RealmCatalog`

**验收入口**　`Source/GardenOfRealms/Private/Tests/TechnologyTests.cpp` 中的 `GardenOfRealms.Technology.ThreeTiers`

**接口**　`bool FRealmResearch::Start(FName ResearchId)`、`bool HasCompleted(FName ResearchId) const`。

- [x] 1. 设置测试场景。五方逐项执行 4 条三段研究，测试未研究 T01 直接请求 T02 与多次请求同一研究。关键断言为 `TestTrue(TEXT("Research"), DistinctApplied == 60 && FinalCapacity == 80)`。
- [x] 2. 运行 `Automation RunTests GardenOfRealms.Technology.ThreeTiers`，确认用例已注册，在实现前复现风险。升级在读档或重建研究所时重复应用，研究进度取消后仍解锁。
- [x] 3. 独立时代升级使用 900/60 秒及 1800/90 秒，B06 串行队列。按科技表应用效果一次。已研究标记与基础值重算分离。
- [x] 4. 重建后再运行 `Automation RunTests GardenOfRealms.Technology.ThreeTiers`，确认用例通过并核对以下结果。50、65、80 阶段正确，B06 损毁不撤销已完成研究，读档后效果保持一致。
- [x] 5. 留存输入、预期和实际结果。复核本次差异后按任务提交，建议主题为 `Apply unique research effects and tiers`。

**阶段记录**　[研究队列和经济线](../../Verification/P4.md)已覆盖 60 个专属研究 ID 的排队与完成。红测复现时代污染研究集合、运量升级与减伤问题。半程取消、重建和研究快照复测通过，整局读档已通过[五文明复验](../../Verification/P4.md#c07-五文明整局研究恢复)。沿用生产组件的 Queue 入口和现有生产栏，避免另设入口绕过资源与设施校验。第二批完成联邦和永夜 T07、T08 以及太虚 T07 的生命加成。第三批验证联邦 T04–T06 和 T09。第四批验证议会 T07–T09。第五批验证王庭 T04。第六批验证王庭 T07–T09，并接入 A04 扎根。第七批验证太虚 T08、T09。第八批验证永夜 T09。第九批验证永夜 T04–T06 及 A03、A06。第十批验证议会 T05、T06 及 A06、A13。第十一批验证太虚 T04–T06 及 A03、A04。第十二批验证王庭 T05、T06 及 A07、A14。第十三批验证联邦、议会和王庭的 T12，研究面板已开放全部 60 项。四种区域型终极能力的首轮验收见 [P4](../../Verification/P4.md)，C08 保留全量能力核对。整局存档由 [A06](2026-12-26-ai-development.md) 实现，C07 已验证读档后研究所损毁仍保留全部已完成研究。

### C08　终极能力与全量技能

**依赖**　C07、R09

**目标文件**　`模块/Public/Combat/RealmAbilityResolver.h` 与 `模块/Private/Combat/RealmAbilityResolver.cpp`、`模块/Public/Civilizations/RealmCivilizationComponent.h` 与 `模块/Private/Civilizations/RealmCivilizationComponent.cpp`、`Content/UI/WBP_AbilityBar`

**验收入口**　`Source/GardenOfRealms/Private/Tests/AbilitiesTests.cpp` 中的 `GardenOfRealms.Abilities.CoreDamageCap`

**接口**　`ERealmOrderResult FRealmAbilityResolver::TryActivate(FName AbilityId, const FRealmOrder& Order)`。

- [x] 1. 设置测试场景。五方每项能力、重复请求、180 秒充能、敌方区域预警、同施法多次命中 6500 生命核心。关键断言为 `TestTrue(TEXT("Cap"), Supported == 86 && CoreDamage <= 1625)`。
- [x] 2. 运行 `Automation RunTests GardenOfRealms.Abilities.CoreDamageCap`，确认用例已注册，在实现前复现风险。持续伤害多段累计越过核心上限，充能被取消后重复返还。
- [x] 3. 绑定主动、被动、持续及文明机制。按施法编号和核心 ID 累计伤害，敌对终极预警 8 秒。塔损毁中止未完成充能，恢复和重塑不能复活核心。
- [x] 4. 重建后再运行 `Automation RunTests GardenOfRealms.Abilities.CoreDamageCap`，确认用例通过并核对以下结果。86 项全部有触发与拒绝场景，主动技能显示费用、目标、冷却与反制窗口。
- [x] 5. 留存输入、预期和实际结果。复核本次差异后按任务提交，建议主题为 `Resolve faction abilities and ultimate limits`。

**阶段记录**　[终极能力、五方侦察和主动隐形](../../Verification/P4.md)已通过首轮专项测试。U02 主动反隐覆盖五方，联邦、太虚和永夜 U12 接入定时隐形。已验证三项加速、三项临时护盾和凌云减伤。短点射与化神已通过逐步射击测试。已验证雷缚、锁翼和疾风羽的空中减速。永夜碎甲已验证单体穿甲增伤与到期。双联追踪、电容蓄能、穿羽和裂木弹已验证实际伤害与冷却。六项范围减伤、减速和干扰已通过专项验收。已验证护航机群、古树庇护及腐蚀的逐秒结算。雷翼扑击和断骨已验证地面伤害与目标筛选。龙息和天舟齐射已验证定向施放、伤害和冷却。地毯轰炸和剑雨已验证三段伤害与落区提示。真龙吐息和骨龙吐息已验证减速与灰烬结算。联邦架炮已验证射程切换和移动限制。闪电步、御剑冲锋和梦魇冲锋已验证同层位移、强化首击和首次碰撞。锁定齐射和林间齐射已验证引导中断和副目标筛选。夜幕已验证视野缩减、区域边界和到期恢复。86 项能力已通过通用指令拒绝测试，含 71 项可下令能力与 15 项自动能力。[技能效果测试表](../../Verification/AbilityCoverage.csv)已关联 86 项能力和 35 个专项测试，[能力栏首轮验收](../../Verification/P4.md#c08单选能力栏和设施状态)已验证单选信息、施放、设施倒计时和席位隔离。[单机区域预警](../../Verification/P4.md#c08单机区域预警与重叠显示)已验证三种攻击型终极能力同时预警、镜头外方向与末批清除。[五方同时施放](../../Verification/P4.md#c08五方终极能力同一步施放)已验证五席预警、王庭保护和永夜连续重塑。[设施重建与重塑取消](../../Verification/P4.md#c08终极设施重建和重塑取消)已通过五方充能重置和退款复测。[双人盘旋与复苏](../../Verification/P4.md#c08鹰骑士盘旋与万物复苏)已核对敌我视野和两种效果的独立到期。[终极能力栏与研究效果](../../Verification/P4.md#c08终极能力栏与研究效果)已核对五方说明，双人 PIE 已验证星雨余烬六批预警。[迁营和文明设施](../../Verification/P4.md#c08迁营和文明设施的研究提示)已验证研究提示，双人 PIE 已复测四秒装卸。[采集者能力栏](../../Verification/P4.md#c08采集者运量与本趟货物)已验证五方研究数值、单车货量和敌我隔离，双人 PIE 已复测永夜增容与卸货。[联邦供电与换线](../../Verification/P4.md#c08联邦供电与换线)已核对调度冷却、停产和攻城炮车出厂时间。[第三方摧毁施法方核心](../../Verification/P4.md#c08第三方摧毁施法方核心)已核对当步命中、后续预警清除及胜负归属。[永夜投石车攻城](../../Verification/P4.md#c08永夜投石车在两批陨石之间攻破核心)已用常规攻击指令验证三轮齐射、腐蚀和出局后的预警清除。[五席攻城终局](../../Verification/P4.md#c08五席攻城终局)已验证提前出局、同一步淘汰两席和独胜战报。[单位技能效果](../../Verification/P4.md#c08单位技能效果与研究升级)已补齐 61 项主动技能说明，核对九项研究前后数值。[锁定齐射误点与重试](../../Verification/P4.md#c08锁定齐射误点与重试)已通过双人 PIE。[冲刺落点与路层](../../Verification/P4.md#c08冲刺落点与路层)已核对桥面拒绝跨层和访客超距重试。[冲刺预览](../../Verification/P4.md#c08冲刺预览与冷却提示)已核对议会、太虚和永夜访客的就绪、超距与冷却画面。[冲锋伤害](../../Verification/P4.md#c08冲锋首击和首次碰撞)已核对两个席位看到的首击加倍和首次碰撞扣血。[冲刺落点占用](../../Verification/P4.md#c08冲刺落点占用)已验证视野隔离、边缘接触和访客改点重试。[三段攻击预览](../../Verification/P4.md#c08地毯轰炸和剑雨的瞄准预览)已核对轰炸顺序、剑雨轮数和两席落区可见性。[剑雨射程](../../Verification/P4.md#c08剑雨射程和超距重试)已核对水平距离边界和访客超距改点。[主动技能费用与计时](../../Verification/P4.md#c08主动技能费用和计时)已核对 71 项基础费用、计时和反制提示，修正太虚闭关费用。[逐项验收](../../Verification/P4.md#c08-逐项技能验收与定向提示)已核对 86 项效果与指令、71 项主动目标和龙息双人施放。正式表现和跨设备复测留至 P7 与 P8。

## 联合验收

搭配[十组对抗问题](../specs/2026-12-26-civilizations.md)进行互换出生位的局部战斗测试。再做五方同时开大、混合特效与第三方收割的压力测试。各项保留施法 ID、模拟步、技能来源、目标列表、预计和实际消耗及核心累计受伤。对阵胜率交由 Q03 复测。

[联邦与议会](../../Verification/P4.md#c08联邦与议会的炮车布阵和断电)已完成两种出生位共 12 场局部测试，分散规避三次弹射，断电拖慢补车。

[联邦与太虚](../../Verification/P4.md#c08联邦炮车与太虚闭关)已完成两种出生位共 6 场局部测试，核对供电、延迟开工和闭关打断。

[联邦与王庭](../../Verification/P4.md#c08联邦炮台截击王庭迁营)已验证 8 场迁营截击和绕行。[联邦与永夜](../../Verification/P4.md#c08联邦清灯与守矿)已验证 4 场清灯、守矿和回收重塑。联邦相关四组对抗已完成局部测试。

[议会与太虚](../../Verification/P4.md#c08议会陨火与太虚阵法)已验证 8 场阵型和灼烧，[议会与王庭](../../Verification/P4.md#c08议会冰区与王庭迁营)已验证 6 场冰区直穿和绕行，[议会与永夜](../../Verification/P4.md#c08议会清灯与永夜回收)已验证 8 场清灯和回收。十组对抗已完成七组局部测试。

[太虚与王庭](../../Verification/P4.md#c08太虚闭关与王庭前线补给)已验证闭关期间的前线补给，[太虚与永夜](../../Verification/P4.md#c08太虚精锐损失与永夜重塑)已核对精锐补员和重塑，[王庭与永夜](../../Verification/P4.md#c08王庭绕行与永夜魂灯阵地)已验证绕行突袭。十组互换出生位的局部对抗共 66 场通过，混合特效压力与跨设备复测仍待完成。

[议会出局时清除混合地表](../../Verification/P4.md#c08议会出局时清除混合地表)已验证同一步灼烧与陨石结算、冰区移速恢复、地表可见性和设施损毁对照，五席 PIE 已复测第三方淘汰。

[双人混合地表](../../Verification/P4.md#c08双人混合地表同步与出局清理)已验证同机主机和访客视野隔离、侦察后同步与议会出局清理。

[五席攻城预警帧间隔](../../Verification/P4.md#c08五席攻城预警帧间隔)已记录施放、命中及清理三段数据，逐帧复核本地预警数量。

[双人五席混合攻城](../../Verification/P4.md#c08双人五席混合攻城)已核对五方终极能力、侦察前后的冰火地表和第三方攻城出局清理，共 41 份席位快照。

[斥候反隐标记](../../Verification/P4.md#c08斥候反隐标记)已核对五方范围、倒计时和席位隔离，议会访客实测生效及到期。

[隐形与探测提示](../../Verification/P4.md#c08隐形与探测提示)已核对三种主动隐形及王庭林影，同机双人 PIE 已实测星辉照明发现与丢失目标。

[光学隐形与开火显形](../../Verification/P4.md#c08光学隐形与开火显形)已验证双人侦察、机甲开火和冷却内重试。[机甲模型复测](../../Verification/P4.md#c08光学隐形机甲模型复测)已修复测试直接生成机甲时主机缺少灰盒模型的问题。

[议会地表图标](../../Verification/P4.md#c08议会地表图标)已验证雨幕、干霜、冰区和陨火的区分，以及侦察前后和出局时的显示。
[桥面和坡道地表提示](../../Verification/P4.md#c08桥面和坡道地表提示)已验证冰区和火区随地形显示，水面与异层断开连线。
[桥下雨幕与桥面干霜](../../Verification/P4.md#c08桥下雨幕与桥面干霜)已验证同坐标分层和关路后的地表显示。
