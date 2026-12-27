# RTS 基础操作与首场完整战斗 Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**目标**　在白鹭湾让联邦与王庭从开局打到核心结算，并验证五个不同文明席位和最高 400 个单位的基础负载。

**架构**　输入生成统一指令，权威端驱动实体与每席位状态。资源、队列和伤害各自单独结算，摄像机和 UMG 使用只读视图。

**技术栈**　UE 5.9、C++、Enhanced Input、UMG、NavigationSystem、Automation。

**设计依据**　[游戏总纲](../specs/2026-12-26-game-design.md) · [技术架构](../specs/2026-12-26-technical-architecture.md) · [数据字典](../specs/2026-12-26-units-buildings.md) · [战场设定](../specs/2026-12-26-maps.md) · [文档索引](../../README.md) · [总计划](2026-12-26-development-master.md)

## 全局约束

- UE 5.9、Win64、简体中文、单一 GardenOfRealms 运行时模块。遵循 本地 `AGENTS.md` 的目录、构建和测试规范。
- 2–5 席自由混战，真人与 AI 共享五个唯一文明名额。每方一座不可重建的固定核心。界潮只改变通路。
- 所有任务均为后续实施计划。路径相对项目根目录，`模块` 指 `Source/GardenOfRealms/`。代码任务使用该模块下的 Public 和 Private。蓝图、地图与模型用编辑器创建和移动。
- 每个任务先增加测试或验收场景，编译 Development Editor 后验证未满足行为，再实现并复测。下列断言为测试意图示例，变量由同任务夹具构造。编辑器控制台按用例全名运行，出现 0 条用例、编译失败或缺少证据不能记为通过。多人变更另查 PIE 两端。
- 阶段完成时记录环境、修订、结果与问题。提交前只暂存本任务内容，检查 `git diff --cached`。本地令牌、编辑器缓存和代理设置排除在外。

## 重点复核

- R01　镜头贴边后越出战场，缩放后小地图定位偏移。
- R02　框选包含敌军、雾中目标或已销毁单位。
- R03　重复提交或他方控制权导致单位多次执行。
- R04　单位扎堆到同一落点或桥下跳到桥面。
- R05　重复交货或矿空时资金异常，丢失处理站后无法恢复。

---

## P1–P2 的交接

G01–G05 来自[总计划](2026-12-26-development-master.md)。R04 可用小型通行测试场先验收，完整首局再接入[白鹭湾 M01](2026-12-26-map-development.md)。R05–R09 与 [C01、C04](2026-12-26-civilization-development.md) 和 [A01、A02](2026-12-26-ai-development.md) 对接。输入层不接触敌方私有数据。

**首局资源范围**　双方先配置 U01–U09、B01–B07，能完成采矿、防御、重型生产、攻城与文明特色操作。验证完首局继续补齐正式名录。未参与首局的另外三个文明只能在内部测试夹具中使用独立临时配置。

### R01　镜头与屏幕投影

**依赖**　G05

**目标文件**　`模块/Public/Camera/RealmCameraPawn.h` 与 `模块/Private/Camera/RealmCameraPawn.cpp`、`Content/UI/WBP_Minimap`、`Content/Input/IMC_Realm`

**验收入口**　`Source/GardenOfRealms/Private/Tests/CameraTests.cpp` 中的 `GardenOfRealms.Camera.ClampView`

**接口**　`void ARealmCameraPawn::FocusGround(FVector WorldPoint)`、`void SetViewWidth(float Meters)`。

- [x] 1. 设置测试场景。地图四角与 10、100、250 米宽度输入。关键断言为 `TestTrue(TEXT("Width"), Width >= 45.f && Width <= 180.f)`。
- [x] 2. 运行 `Automation RunTests GardenOfRealms.Camera.ClampView`，确认用例已注册，在实现前复现风险。镜头贴边后越出战场，缩放后小地图定位偏移。
- [x] 3. 绑定移动、边缘滚动、滚轮与小地图定位，固定朝向和 55° 俯角，约束可视范围，打开输入框时停止边缘滚动。
- [x] 4. 重建后再运行 `Automation RunTests GardenOfRealms.Camera.ClampView`，确认用例通过并核对以下结果。1080p 与 1440p 下中心点投影和四角回投误差小于一个建造格。
- [x] 5. 留存输入、预期和实际结果。复核本次差异后按任务提交，建议主题为 `Add bounded strategy camera`。

### R02　选择与控制组

**依赖**　R01、G03

**目标文件**　`模块/Public/Units/RealmUnit.h` 与 `模块/Private/Units/RealmUnit.cpp`、`模块/Public/Buildings/RealmBuilding.h` 与 `模块/Private/Buildings/RealmBuilding.cpp`、`模块/Public/Commands/RealmPlayerController.h` 与 `模块/Private/Commands/RealmPlayerController.cpp`、`模块/Public/Commands/RealmSelection.h` 与 `模块/Private/Commands/RealmSelection.cpp`

**验收入口**　`Source/GardenOfRealms/Private/Tests/SelectionTests.cpp` 中的 `GardenOfRealms.Selection.SelectOwnedUnits`

**接口**　`void FRealmSelection::Replace(uint8 SeatId, const TArray<uint32>& Candidates)`、`TArray<uint32> GetLiveIds() const`。

- [x] 1. 设置测试场景。己方 20 个实体、敌军 2 个、死亡 ID 和重复 ID。关键断言为 `TestEqual(TEXT("LiveOwned"), Selected.Num(), 20)`。
- [x] 2. 运行 `Automation RunTests GardenOfRealms.Selection.SelectOwnedUnits`，确认用例已注册，在实现前复现风险。框选包含敌军、雾中目标或已销毁单位。
- [x] 3. 建立实体 ID 注册表、点击与拖框、双击同类、Shift 增减、Ctrl 数字编组与双按定位。只向可指挥实体发送命令。
- [x] 4. 重建后再运行 `Automation RunTests GardenOfRealms.Selection.SelectOwnedUnits`，确认用例通过并核对以下结果。混选、死亡后召回编组和取消选择不会出现失效对象。
- [x] 5. 留存输入、预期和实际结果。复核本次差异后按任务提交，建议主题为 `Add owned selection and control groups`。

### R03　统一命令入口

**依赖**　R02

**目标文件**　`模块/Public/Commands/RealmOrder.h` 与 `模块/Private/Commands/RealmOrder.cpp`、`模块/Public/Commands/RealmOrderRouter.h` 与 `模块/Private/Commands/RealmOrderRouter.cpp`、`模块/Public/Commands/RealmPlayerController.h` 与 `模块/Private/Commands/RealmPlayerController.cpp`

**验收入口**　`Source/GardenOfRealms/Private/Tests/OrdersTests.cpp` 中的 `GardenOfRealms.Orders.RejectReplay`

**接口**　`ERealmOrderResult URealmOrderRouter::Submit(uint8 SeatId, const FRealmOrder& Order)`。

- [x] 1. 设置测试场景。相同席位重复序号 17、另一席位同序号、跨席位目标和 Shift 路点。关键断言为 `TestEqual(TEXT("AcceptedOnce"), Queue.Num(), 1)`。
- [x] 2. 运行 `Automation RunTests GardenOfRealms.Orders.RejectReplay`，确认用例已注册，在实现前复现风险。重复提交或他方控制权导致单位多次执行。
- [x] 3. 按席位去重、验证所有权和存活状态，普通订单替换旧队列，Shift 追加。实现右键交互、攻击移动、停止、警戒与原因回执。
- [x] 4. 重建后再运行 `Automation RunTests GardenOfRealms.Orders.RejectReplay`，确认用例通过并核对以下结果。单机和测试 AI 复用同一入口，非法命令不消耗费用。
- [x] 5. 留存输入、预期和实际结果。复核本次差异后按任务提交，建议主题为 `Route validated group orders`。

### R04　队形、窄桥与局部移动

**依赖**　R03

**目标文件**　`模块/Public/Navigation/RealmNavigationSubsystem.h` 与 `模块/Private/Navigation/RealmNavigationSubsystem.cpp`、`模块/Public/Navigation/RealmFormation.h` 与 `模块/Private/Navigation/RealmFormation.cpp`、`Content/Maps/L_NavTest`、`Source/GardenOfRealms/GardenOfRealms.Build.cs`

**验收入口**　`Source/GardenOfRealms/Private/Tests/NavigationTests.cpp` 中的 `GardenOfRealms.Navigation.CrossLayeredBridge`

**接口**　`FRealmPath URealmNavigationSubsystem::Plan(uint32 UnitId, FVector Goal, uint8 RoadLayer) const`。

- [x] 1. 设置测试场景。20 个大小混编单位、上下双层、反向行军与连续改令。关键断言为 `TestEqual(TEXT("Arrived"), ArrivedCount, 20)`。
- [x] 2. 运行 `Automation RunTests GardenOfRealms.Navigation.CrossLayeredBridge`，确认用例已注册，在实现前复现风险。单位扎堆到同一落点或桥下跳到桥面。
- [x] 3. 加入 NavigationSystem 与 AIModule。分配独立队形终点，通路入口收拢，出口再展开。空军独立规划，狭窄入口拒绝大型单位并返回替代路。
- [x] 4. 重建后再运行 `Automation RunTests GardenOfRealms.Navigation.CrossLayeredBridge`，确认用例通过并核对以下结果。反向改令不串层，60、120 个单位没有重复占位或永久堵塞。
- [x] 5. 留存输入、预期和实际结果。复核本次差异后按任务提交，建议主题为 `Route formations across layered roads`。

### R05　开局、采集与保底恢复

**依赖**　R03、R04、G02

**目标文件**　`模块/Public/Core/RealmGameMode.h` 与 `模块/Private/Core/RealmGameMode.cpp`、`模块/Public/Core/RealmPlayerState.h` 与 `模块/Private/Core/RealmPlayerState.cpp`、`模块/Public/Economy/RealmEconomyComponent.h` 与 `模块/Private/Economy/RealmEconomyComponent.cpp`、`模块/Public/Economy/RealmHarvestComponent.h` 与 `模块/Private/Economy/RealmHarvestComponent.cpp`

**验收入口**　`Source/GardenOfRealms/Private/Tests/EconomyTests.cpp` 中的 `GardenOfRealms.Economy.DeliverOnce`

**接口**　`bool URealmEconomyComponent::Deliver(uint32 TripId, int32 Amount)`、`int32 GetBalance() const`。

- [x] 1. 设置测试场景。开局余额 2,000，冻结保底计时，同一 100 庭晶车次交付两次。关键断言为 `TestEqual(TEXT("OneTrip"), Balance, 2100)`。
- [x] 2. 运行 `Automation RunTests GardenOfRealms.Economy.DeliverOnce`，确认用例已注册，在实现前复现风险。重复交货或矿空时资金异常，丢失处理站后无法恢复。
- [x] 3. 按出生配置生成核心、处理站、两名采集者和一名侦察者。车次按席位唯一。处理装载、满载、半载返程、目标丢失和卸货排队。核心每 20 步补 2 庭晶。
- [x] 4. 重建后再运行 `Automation RunTests GardenOfRealms.Economy.DeliverOnce`，确认用例通过并核对以下结果。单独推进 60 秒得到 120 保底资金，无矿时亦可积攒 400 重建处理站。
- [x] 5. 留存输入、预期和实际结果。复核本次差异后按任务提交，建议主题为 `Add harvesting and fallback income`。

### R06　施工放置与扩张

**依赖**　R05、R08。推荐 R05 后先完成 R08 再执行本项

**目标文件**　`模块/Public/Buildings/RealmPlacement.h` 与 `模块/Private/Buildings/RealmPlacement.cpp`、`模块/Public/Buildings/RealmBuilding.h` 与 `模块/Private/Buildings/RealmBuilding.cpp`、`Content/UI/WBP_BuildPreview`

**验收入口**　`Source/GardenOfRealms/Private/Tests/PlacementTests.cpp` 中的 `GardenOfRealms.Placement.BlockedCorridor`

**接口**　`ERealmPlacementResult FRealmPlacement::Check(uint8 SeatId, FName BuildingId, FIntPoint Cell) const`。

- [x] 1. 设置测试场景。禁建道路、未知区、己方范围外、B10 扩张地和尝试再造核心。关键断言为 `TestTrue(TEXT("Road"), Result == ERealmPlacementResult::ProtectedRoad)`。
- [x] 2. 运行 `Automation RunTests GardenOfRealms.Placement.BlockedCorridor`，确认用例已注册，在实现前复现风险。客户端通过预览探测雾里目标或用建筑封死闸口。
- [x] 3. 先校验当前可见、科技与施工来源，再检查网格、地表、重叠、保护出口和通路。实现范围预览、唯一施工队列与维修规则。
- [x] 4. 重建后再运行 `Automation RunTests GardenOfRealms.Placement.BlockedCorridor`，确认用例通过并核对以下结果。客户端和权威端拒绝原因一致，雾中空地与有敌人的位置均只报告未知。
- [x] 5. 留存输入、预期和实际结果。复核本次差异后按任务提交，建议主题为 `Validate visible construction footprints`。

### R07　生产、退款与人口

**依赖**　R05、R06

**目标文件**　`模块/Public/Buildings/RealmProductionComponent.h` 与 `模块/Private/Buildings/RealmProductionComponent.cpp`、`模块/Public/Technology/RealmResearch.h` 与 `模块/Private/Technology/RealmResearch.cpp`、`Content/UI/WBP_ProductionBar`

**验收入口**　`Source/GardenOfRealms/Private/Tests/ProductionTests.cpp` 中的 `GardenOfRealms.Production.RefundOnce`

**接口**　`bool URealmProductionComponent::Cancel(uint32 JobId)`、`void AdvanceOneStep()`。

- [x] 1. 设置测试场景。成本 100 的订单扣至 40 后重复取消，另一个工厂出口封闭。关键断言为 `TestEqual(TEXT("Refund"), BalanceAfter - BalanceBefore, 40)`。
- [x] 2. 运行 `Automation RunTests GardenOfRealms.Production.RefundOnce`，确认用例已注册，在实现前复现风险。已付订单重复退款，出口堵塞时重复出兵。
- [x] 3. 独立队列按进度扣费，先预留人口，资金不足和堵门暂停。取消释放预留，敌毁不退款。完成研究后更新容量与栏位。
- [x] 4. 重建后再运行 `Automation RunTests GardenOfRealms.Production.RefundOnce`，确认用例通过并核对以下结果。两个工厂同抢最后一席仅一个开工，堵门解除只出一名单位，资源不为负。
- [x] 5. 留存输入、预期和实际结果。复核本次差异后按任务提交，建议主题为 `Settle production and reservations once`。

### R08　战争迷雾及侦察

**依赖**　R02、R04

**目标文件**　`模块/Public/FogOfWar/RealmFogOfWarSubsystem.h` 与 `模块/Private/FogOfWar/RealmFogOfWarSubsystem.cpp`、`Content/UI/WBP_Minimap`

**验收入口**　`Source/GardenOfRealms/Private/Tests/VisionTests.cpp` 中的 `GardenOfRealms.Vision.HiddenAfterExit`

**接口**　`bool URealmFogOfWarSubsystem::CanObserve(uint8 SeatId, uint32 EntityId) const`。

- [x] 1. 设置测试场景。相同 XY 上下桥各一目标、隐形目标与移出视野的敌方建筑。关键断言为 `TestFalse(TEXT("UnderBridge"), CanSeeLowerLayer)`。
- [x] 2. 运行 `Automation RunTests GardenOfRealms.Vision.HiddenAfterExit`，确认用例已注册，在实现前复现风险。跨层侦察、最后目击状态或小地图暴露敌军即时位置。
- [x] 3. 建立各席位独立的已探索、当前可见、反隐图层和建筑旧影，使用目标所在层判断。R06 施工和 R03 攻击统一查询。
- [x] 4. 重建后再运行 `Automation RunTests GardenOfRealms.Vision.HiddenAfterExit`，确认用例通过并核对以下结果。目标离开视野后标记、音效、技能预览均不再泄露其实时位置。
- [x] 5. 留存输入、预期和实际结果。复核本次差异后按任务提交，建议主题为 `Track visibility by seat and road layer`。

### R09　伤害、同一步淘汰与结算

**依赖**　R07、R08

**目标文件**　`模块/Public/Combat/RealmCombatComponent.h` 与 `模块/Private/Combat/RealmCombatComponent.cpp`、`模块/Public/Combat/RealmDamage.h` 与 `模块/Private/Combat/RealmDamage.cpp`、`模块/Public/Core/RealmGameMode.h` 与 `模块/Private/Core/RealmGameMode.cpp`、`模块/Public/Core/RealmGameState.h` 与 `模块/Private/Core/RealmGameState.cpp`、`Content/UI/WBP_Result`

**验收入口**　`Source/GardenOfRealms/Private/Tests/CombatTests.cpp` 中的 `GardenOfRealms.Combat.SimultaneousCoreLoss`

**接口**　`int32 FRealmDamage::Resolve(const FRealmHit& Hit)`、`void ARealmGameMode::ResolveStep(int64 Step)`。

- [x] 1. 设置测试场景。无增益 FED_U04 命中重甲及最后两个核心互射致命攻击。关键断言为 `TestTrue(TEXT("Draw"), Damage == 88 && AliveCount == 0 && bDraw)`。
- [x] 2. 运行 `Automation RunTests GardenOfRealms.Combat.SimultaneousCoreLoss`，确认用例已注册，在实现前复现风险。多核同时摧毁因遍历顺序产生错误胜者。
- [x] 3. 按表校验射程、目标、冷却与伤害。同一步汇总伤害后统一淘汰。清除后续弹道、残军阻挡、生产与指令。仅余一方胜出，归零判平。
- [x] 4. 重建后再运行 `Automation RunTests GardenOfRealms.Combat.SimultaneousCoreLoss`，确认用例通过并核对以下结果。三方先淘汰一方继续，交换结算顺序结果一致，投降与核心死亡只触发一次。
- [x] 5. 留存输入、预期和实际结果。复核本次差异后按任务提交，建议主题为 `Resolve core losses at step boundaries`。

### R10　首局与五文明负载

**依赖**　R09、M01、C01 和 C04 基础功能、A01 和 A02 基础行为

**目标文件**　`模块/Public/Core/RealmGameMode.h` 与 `模块/Private/Core/RealmGameMode.cpp`、`Content/Maps/L_BAY`、`Content/UI/WBP_MatchSetup`、`Content/UI/WBP_Result`

**验收入口**　`Source/GardenOfRealms/Private/Tests/MatchTests.cpp` 中的 `GardenOfRealms.Match.FirstPlayableLoop`

**接口**　`void ARealmGameMode::StartRealmMatch(const FRealmMatchConfig& Config)`，配置先通过 G03，再调用 R05 生成。

- [x] 1. 设置测试场景。BAY_2 联邦和王庭互换真人、AI 及出生位，另用五方测试配置各放 80 单位。关键断言为 `TestTrue(TEXT("Fresh"), CoreCount == SeatCount && InitialBalance == 2000)`。
- [x] 2. 运行 `Automation RunTests GardenOfRealms.Match.FirstPlayableLoop`，确认用例已注册，在实现前复现风险。仅支持第二名对手，重新开局后带入旧军队或资金。
- [x] 3. 串联入口、建造、科技、侦察、调电、迁营、防守、核心摧毁、战报和重开。内部五席测试只用不同文明 ID。
- [x] 4. 重建后再运行 `Automation RunTests GardenOfRealms.Match.FirstPlayableLoop`，确认用例通过并核对以下结果。四种真人与出生组合均可打完，五席 400 单位运行记录含时间、峰值和主要瓶颈。
- [x] 5. 留存输入、预期和实际结果。复核本次差异后按任务提交，建议主题为 `Complete first playable skirmish loop`。

**阶段证据**　分别保存双人首局战报、带路层的窄桥截图、采集退款日志、五席性能采样和各类资产耗时，用于修正总计划。下一项为[局域网联机](2026-12-26-multiplayer.md)。
