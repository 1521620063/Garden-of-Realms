# 电脑对手、战场界面和单机存档 Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**目标**　让一名玩家能独立完成建房、对战、存读档、结算、重开与查看百科，AI 在相同规则下能操控每个文明。

**架构**　AI 从席位视图决策，按经济、生产、侦察、战术与战略分层。用户界面发送请求并接收原因。存档只写完整模拟步的稳定数据。

**技术栈**　UE 5.9、AIModule、C++、UMG、Enhanced Input、SaveGame、Automation。

**设计依据**　[游戏总纲](../specs/2026-12-26-game-design.md) · [文明设定](../specs/2026-12-26-civilizations.md) · [技术架构](../specs/2026-12-26-technical-architecture.md) · [美术与工具](../specs/2026-12-26-art-production.md) · [文档索引](../../README.md) · [总计划](2026-12-26-development-master.md)

## 全局约束

- UE 5.9、Win64、简体中文、单一 GardenOfRealms 运行时模块。遵循 本地 `AGENTS.md` 的目录、构建和测试规范。
- 2–5 席自由混战，真人与 AI 共享五个唯一文明名额。每方一座不可重建的固定核心。界潮只改变通路。
- 所有任务均为后续实施计划。路径相对项目根目录，`模块` 指 `Source/GardenOfRealms/`。代码任务使用该模块下的 Public 和 Private。蓝图、地图与模型用编辑器创建和移动。
- 每个任务先增加测试或验收场景，编译 Development Editor 后验证未满足行为，再实现并复测。下列断言为测试意图示例，变量由同任务夹具构造。编辑器控制台按用例全名运行，出现 0 条用例、编译失败或缺少证据不能记为通过。多人变更另查 PIE 两端。
- 阶段完成时记录环境、修订、结果与问题。提交前只暂存本任务内容，检查 `git diff --cached`。本地令牌、编辑器缓存和代理设置排除在外。

## 重点复核

- A01　AI 全部采集者被消灭后永久停摆，或暗中获得额外收入。
- A02　AI 知晓未发现的敌方核心，或始终只向同一条堵塞道路进攻。
- A03　电脑只会训练同一兵种，忽略文明特性、第三方或潮期。
- A04　不同分辨率看不全按钮，文明锁定原因、停产原因或下一潮期无法辨识。
- A05　修改快捷键后无法退出菜单，切出窗口仍在移动镜头。

---

## 难度与运行频率

| 难度 | 重新评估战略 | 主动战线 | 侦察和用兵 |
|---|---|---|---|
| 简单 | 12 秒 | 1 | 常规扩张，遭袭回防，优先单线推进 |
| 普通 | 6 秒 | 2 | 按侦察补充反甲、防空、攻城和扰矿部队 |
| 困难 | 3 秒 | 3 | 评估侧翼威胁、分路、截矿与潮窗，失去优势时撤退 |

基础采集与堵塞修正每秒检查一次，战术交战每 0.5 秒一次。不得用额外资源、无限人口、瞬间生产或敌方隐藏状态区分难度。策略优先防卫遭袭核心，然后恢复采集、维持生产、扩张、侦察、反制、进攻。未发现核心时探索未侦察区域，禁止从全局实体表直接锁定敌方基地。

A01 与 A02 首先按联邦、王庭、普通难度接入 P2。P6 再补足难度、五文明、全地图和 UI 交付。

### A01　经济、基地与恢复

**依赖**　R03、R05–R08

**目标文件**　`模块/Public/AI/RealmAIStrategyComponent.h` 与 `模块/Private/AI/RealmAIStrategyComponent.cpp`、`模块/Public/AI/RealmEconomyPlanner.h` 与 `模块/Private/AI/RealmEconomyPlanner.cpp`

**验收入口**　`Source/GardenOfRealms/Private/Tests/AITests.cpp` 中的 `GardenOfRealms.AI.RecoverHarvesters`

**接口**　`void URealmAIStrategyComponent::Think(const FRealmSeatView& View, int64 Step)`，输出传入 R03 的 `FRealmOrder`。

- [x] 1. 设置测试场景。摧毁所有采集者、处理站，余晶为 0，核心存活并关闭其他收入。关键断言为 `TestTrue(TEXT("Recovery"), Earned == 2 * ElapsedSeconds && ActiveHarvesters >= 1)`。
- [x] 2. 运行 `Automation RunTests GardenOfRealms.AI.RecoverHarvesters`，确认用例已注册，在实现前复现风险。AI 全部采集者被消灭后永久停摆，或暗中获得额外收入。
- [x] 3. 先在模块的 `Public/Network/RealmSeatView.h` 定义共享席位视图，L05 直接复用。按可用余额优先恢复 B02、U01，再补兵营、供能、经济和防御。选择合法落点，资金紧张时暂停非必需订单。
- [x] 4. 重建后再运行 `Automation RunTests GardenOfRealms.AI.RecoverHarvesters`，确认用例通过并核对以下结果。从零庭晶在 400 秒内利用保底收入重新启动采集，核心被毁后停止发令。
- [x] 5. 留存输入、预期和实际结果。复核本次差异后按任务提交，建议主题为 `Recover AI production without resource bonuses`。

### A02　侦察、进攻与撤退

**依赖**　A01、R09、M01

**目标文件**　`模块/Public/AI/RealmScoutPlanner.h` 与 `模块/Private/AI/RealmScoutPlanner.cpp`、`模块/Public/AI/RealmTacticsPlanner.h` 与 `模块/Private/AI/RealmTacticsPlanner.cpp`、`模块/Public/AI/RealmAIStrategyComponent.h` 与 `模块/Private/AI/RealmAIStrategyComponent.cpp`

**验收入口**　`Source/GardenOfRealms/Private/Tests/AITests.cpp` 中的 `GardenOfRealms.AI.ScoutBeforeStrike`

**接口**　`TArray<FRealmOrder> FRealmTacticsPlanner::Choose(const FRealmSeatView& View, int64 Step) const`。

- [x] 1. 设置测试场景。两个只在雾中敌军位置上不同的世界，步数和随机流相同。关键断言为 `TestTrue(TEXT("SameKnowledge"), FirstOrders == SecondOrders)`。
- [x] 2. 运行 `Automation RunTests GardenOfRealms.AI.ScoutBeforeStrike`，确认用例已注册，在实现前复现风险。AI 知晓未发现的敌方核心，或始终只向同一条堵塞道路进攻。
- [x] 3. 侦察中立矿区与未知路口，记忆敌情时间。优先显露的威胁，核心未发现时不下精确攻击令。目标受阻重算，单位低于 30% 生命且有退路时撤回。
- [x] 4. 重建后再运行 `Automation RunTests GardenOfRealms.AI.ScoutBeforeStrike`，确认用例通过并核对以下结果。能防守矿区、组成攻城军、完成核心击毁并在目标淘汰后换目标。
- [x] 5. 留存输入、预期和实际结果。复核本次差异后按任务提交，建议主题为 `Drive attacks from observed intelligence`。

### A03　文明专属策略和难度

**依赖**　A02、M03、C08

**目标文件**　`模块/Public/AI/RealmFactionPlanner.h` 与 `模块/Private/AI/RealmFactionPlanner.cpp`、`Content/Data/AI/DA_RealmDifficulties`

**验收入口**　`Source/GardenOfRealms/Private/Tests/AITests.cpp` 中的 `GardenOfRealms.AI.FiveCivilizations`

**接口**　`FRealmOrder FRealmFactionPlanner::ChooseAbility(const FRealmSeatView& View, FName CivilizationId) const`。

- [x] 1. 设置测试场景。五文明乘三档难度，固定步数脚本分别给予有效使用机会。关键断言为 `TestTrue(TEXT("Skills"), SupportedCases == 15 && InvalidOrders == 0)`。
- [x] 2. 运行 `Automation RunTests GardenOfRealms.AI.FiveCivilizations`，确认用例已注册，在实现前复现风险。电脑只会训练同一兵种，忽略文明特性、第三方或潮期。
- [x] 3. 实现联邦调电、议会雨雷或冰、仙盟轮换闭关、王庭迁营、帝国回收重塑。评估出行时间和关闭窗口，按上表区分战略频率与战线数量。
- [x] 4. 重建后再运行 `Automation RunTests GardenOfRealms.AI.FiveCivilizations`，确认用例通过并核对以下结果。15 组都有成功的文明行为，困难 AI 可根据敌方反制调整生产，所有难度收入记录守恒。
- [x] 5. 留存输入、预期和实际结果。复核本次差异后按任务提交，建议主题为 `Teach AI faction and tide decisions`。

**验收记录**　[五文明与三档难度](../../Verification/P6.md)的 15 组均通过，AI 指令被拒 0 次。战略周期、战线、潮窗、反制生产及收入已复测。

### A04　主菜单、百科与战斗界面

**依赖**　R10、L04、C07，P2 仅需临时界面

**目标文件**　`模块/Public/UI/RealmHUDViewModel.h` 与 `模块/Private/UI/RealmHUDViewModel.cpp`、`Content/UI/WBP_MainMenu`、`Content/UI/WBP_MatchSetup`、`Content/UI/WBP_BattleHUD`、`Content/UI/WBP_Codex`、`Source/GardenOfRealms/GardenOfRealms.Build.cs`

**验收入口**　`Source/GardenOfRealms/Private/Tests/UITests.cpp` 中的 `GardenOfRealms.UI.MatchFlow`

**接口**　`void URealmHUDViewModel::Refresh(const FRealmSeatView& View)`。

- [x] 1. 设置测试场景。单机 1+4、LAN 五席、混选、无电、缺晶、出口受阻和无有效存档。关键断言为 `TestTrue(TEXT("Menus"), SelectableMaps == 1 && BayLayouts == 4 && StoryGates == 0)`。
- [x] 2. 运行 `Automation RunTests GardenOfRealms.UI.MatchFlow`，确认用例已注册，在实现前复现风险。不同分辨率看不全按钮，文明锁定原因、停产原因或下一潮期无法辨识。
- [x] 3. 加入 UMG、Slate 和 SlateCore。实现主菜单、地图预览、人数、文明、难度、右侧六类生产与科技栏、顶部资源及潮期、左下地图和底部命令。用一套布局接入[五种文明主题](../specs/2026-12-27-faction-art-direction.md#能量与界面)，百科按原稿整理八章与五文明。
- [x] 4. 重建后再运行 `Automation RunTests GardenOfRealms.UI.MatchFlow`，确认用例通过并核对以下结果。全流程简体中文，所有地图无需故事解锁，空选择、混选、停产与已占用文明有明确反馈。交换文明前后对比五席，徽记和主题跟随文明，席位编号、形状、颜色、布局与快捷键保持不变。
- [x] 5. 留存输入、预期和实际结果。复核本次差异后按任务提交，建议主题为 `Add Chinese match flow and battle interface`。

**A04 第 3 步分项验收**　[开局设置与房间验证](../../Verification/P6.md#a04-白鹭湾预览与电脑难度)

- [x] 单机按人数预览白鹭湾四套布局，标明出生位置与矿区，选择三档电脑难度并带入会战。
- [x] 局域网房主逐席设置电脑难度，主客端同步，更改后真人重新准备，锁房后保留各席设置。
- [x] 主菜单可打开[文明百科](../../Verification/P6.md#a04-文明百科)，直接阅读八章故事、五个故乡及各文明机制与终极能力。
- [x] [白鹭湾战斗状态栏](../../Verification/P6.md#a04-白鹭湾战斗状态栏)显示本席庭晶、在途、空余人口、时代与文明汇总。单机四套布局、双人五席房主和访客已核对。
- [x] 状态模型区分空选、混选、手动暂停、换线、人口不足、庭晶不足、出口受阻，联邦未供电时提示基础速率。
- [x] [右侧六类常驻栏](../../Verification/P6.md#a04-六类生产与科技栏)提供基地建设、防御、陆军、空军、科技和特殊能力入口，标明禁用条件。单机验证切页、排产和取消，双人五席验证访客施工、研究、供电和出兵。
- [x] [底部混选分组](../../Verification/P6.md#a04-混选分组与编队命令)按类型显示数量与合计生命，可点选一类并召回原编队，提供攻击移动、停止和警戒按钮。
- [x] [五席交换与文明标识](../../Verification/P6.md#a04-五席交换与文明标识)在房间与战斗状态栏共用席位图形和文明徽记，五席轮换时保留席号、形状、颜色与操作位置。五文明分别开局并核对编队操作。
- [x] [继续单机](../../Verification/P6.md#a04-无有效单机存档)在空槽时提示新建会战，已有文件无法恢复时保留原档。整局读写由 A06 验收。
- [x] [小地图席位标记](../../Verification/P6.md#a04-小地图席位标记)使用大厅的颜色、形状和编号。五文明同席开局核对，双人五席检查各自视野，中立矿点及建筑旧影不显示席号。
- [x] [五文明状态栏和快捷键](../../Verification/P6.md#a04-五文明状态栏和快捷键)在同一布局显示五套边框。每种文明分别验证 A 攻击移动、S 停止、H 警戒和数字键召回。

### A05　本地选项与输入焦点

**依赖**　A04、R01

**目标文件**　`模块/Public/UI/RealmUserSettings.h` 与 `模块/Private/UI/RealmUserSettings.cpp`、`Content/UI/WBP_Options`、`Content/UI/WBP_Pause`

**验收入口**　`Source/GardenOfRealms/Private/Tests/SettingsTests.cpp` 中的 `GardenOfRealms.Settings.PersistLocalOptions`

**接口**　`bool URealmUserSettings::TryBind(FName Action, FKey Key)`、`void ResetInputDefaults()`。

- [x] 1. 设置测试场景。冲突按键、分辨率切换、静音、镜头速度、失焦、恢复默认和重启。关键断言为 `TestTrue(TEXT("Options"), bConflictReported && bRestored && bPersisted)`。
- [x] 2. 运行 `Automation RunTests GardenOfRealms.Settings.PersistLocalOptions`，确认用例已注册，在实现前复现风险。修改快捷键后无法退出菜单，切出窗口仍在移动镜头。
- [x] 3. 保存图像、分组音量、色觉辅助、减弱闪光、减少动态效果、边缘滚动、镜头速度、提示和改键。按[声音、镜头与界面](../specs/2026-12-26-animation-vfx.md#声音镜头与界面)显示等价静态提示。冲突可取消，保留退出路径。失焦暂停本地镜头输入，联机菜单不暂停服务器。
- [x] 4. 重建后再运行 `Automation RunTests GardenOfRealms.Settings.PersistLocalOptions`，确认用例通过并核对以下结果。单机暂停后冷却与 AI 同停，联机另一端正常运动，重启后选项未丢失。
- [x] 5. 留存输入、预期和实际结果。复核本次差异后按任务提交，建议主题为 `Persist input and presentation settings`。

**A05 分项验收**　[设置与改键](../../Verification/P6.md#a05-设置与改键)

- [x] 主菜单进入设置，修改攻击移动、停止和警戒，处理按键占用，保留 Esc 取消与退出，恢复默认。重启客户端后验证五文明使用新按键。
- [x] 保存镜头速度和边缘滚动开关，重启后核对设置。
- [x] [镜头速度与失焦](../../Verification/P6.md#a05-镜头速度与失焦)验证三档位移、边缘开关、改键后平移、菜单与应用失焦时拦截平移和缩放，恢复后丢弃旧输入。
- [x] [会战菜单](../../Verification/P6.md#a05-会战菜单)可从 Esc 或顶栏打开。单机暂停模拟、侦察冷却与电脑指令，设置返回后继续会战。双人五席分别验证房主和访客打开菜单时另一端能移动。
- [x] [会战操作提示](../../Verification/P6.md#a05-会战操作提示)默认显示，关闭后重启保留选择，可在设置中重开并同步新按键。
- [x] [分组音量和静音](../../Verification/P6.md#a05-分组音量和静音)支持独立调节、重启恢复和取消修改。双人会战验证站钟按各自音效音量播放，静音保留倒数。
- [x] [窗口分辨率](../../Verification/P6.md#a05-窗口分辨率)支持预览、Esc 还原和超时还原，确认后重启保留尺寸。
- [x] [视觉辅助](../../Verification/P6.md#a05-视觉辅助)支持色觉辅助、减弱闪光和减少动态效果，保留静态供电方向、技能边界和倒数。

### A06　单机保存与恢复

**依赖**　A03、A04、R09、M03、C08

**目标文件**　`模块/Public/SaveGame/RealmSaveGame.h` 与 `模块/Private/SaveGame/RealmSaveGame.cpp`、`模块/Public/SaveGame/RealmSnapshotService.h` 与 `模块/Private/SaveGame/RealmSnapshotService.cpp`、`Content/UI/WBP_SaveSlots`

**验收入口**　`Source/GardenOfRealms/Private/Tests/SaveTests.cpp` 中的 `GardenOfRealms.Save.RoundTrip`

**接口**　`bool URealmSnapshotService::WriteSlot(const FString& SlotName)` 与 `bool RestoreSlot(const FString& SlotName, FText& OutError)`。

- [x] 1. 设置测试场景。闸口内单位、半程采集、在途弹药、迁营、闭关、魂灯、未付款和已预留订单，另加损坏文件与版本失配。关键断言为 `TestTrue(TEXT("RoundTrip"), StateBefore == StateAfter && !bCorruptLoaded)`。
- [x] 2. 运行 `Automation RunTests GardenOfRealms.Save.RoundTrip`，确认用例已注册，在实现前复现风险。读档会重复付费、重复生成单位或更改迷雾，损坏文件覆盖好档。
- [x] 3. 按技术架构在完整步末保存，校验版本、引用、席位与唯一文明，分阶段恢复，保留前一份可读档。多人禁用。
- [x] 4. 重建后再运行 `Automation RunTests GardenOfRealms.Save.RoundTrip`，确认用例通过并核对以下结果。恢复瞬间数据相同，推进下一步不重复结算，读坏档有说明且当前单机局不受损。
- [x] 5. 留存输入、预期和实际结果。复核本次差异后按任务提交，建议主题为 `Restore versioned offline match snapshots`。

**A06 分项验收**

- [x] [单机存档文件与备份](../../Verification/P6.md#a06-单机存档文件与备份)已验证四套布局、配置与版本检查、临时文件回读、拒绝损坏文件及保留上一份可读备份。整局模拟数据待接入。
- [x] [生产队列与科技恢复](../../Verification/P6.md#a06-生产队列与科技恢复)已验证两席账本、半程和未付款订单、缺钱停工、取消退款、五方三时代和 60 项科技的下一步结算。
- [x] [采集进度与卸货队列](../../Verification/P6.md#a06-采集进度与卸货队列)已验证半程装货、满载与尾矿、单泊位排队、连续恢复和按趟入账。
- [x] [行驶指令与旧路疏散](../../Verification/P6.md#a06-行驶指令与旧路疏散)已验证采晶车途中读档、追加移动、拒绝重复命令、闸内停车和关路后的疏散。
- [x] [空世界实体重建](../../Verification/P6.md#a06-空世界实体重建)已验证保留编号空缺、受伤单位与建筑、研究后的生命上限、计时效果和恢复后的生产采集及行驶。
- [x] [迷雾与建筑记忆](../../Verification/P6.md#a06-迷雾与建筑记忆)已验证分席分层探索、建筑旧标记、隐形与反隐、重访清除和损坏数据回退。
- [x] [战斗冷却与在途伤害](../../Verification/P6.md#a06-战斗冷却与在途伤害)已验证跨步命中、开火间隔、出局时间、击毁统计和最后两席同时出局判平。
- [x] [建筑施工与维修](../../Verification/P6.md#a06-建筑施工与维修)已验证半程付款、单次退款、建成时间、维修间隔和费用。
- [x] [王庭迁营与工坊生产](../../Verification/P6.md#a06-王庭迁营与工坊生产)已验证装载、运输、部署和落地恢复，续训只扣一次费用，载具损毁后释放预留人口。
- [x] [仙盟闭关与阵法](../../Verification/P6.md#a06-仙盟闭关与阵法)已验证闭关计时、聚灵阵、修为累积、突破、万剑归宗冷却和阵眼被毁后的中断。
- [x] [永夜魂灯回收与重塑](../../Verification/P6.md#a06-永夜魂灯回收与重塑)已验证地面魂灯消散、携带与入库顺序、重塑续造、单次退款和重复消费拦截。
- [x] [联邦供电与产线切换](../../Verification/P6.md#a06-联邦供电与产线切换)已验证调电冷却、供能站维修、换线停工和复工、转供后按基础速度出车。
- [x] [议会元素储备与地表反应](../../Verification/P6.md#a06-议会元素储备与地表反应)已验证双塔独立产出、技能冷却、湿地引雷、冰面减速和陨火到期结算。
- [x] [电脑侦察与攻城改道](../../Verification/P6.md#a06-电脑侦察与攻城改道)已验证三档难度下侦察航点、受阻计时、攻城改道和命令序号的恢复。
- [x] [战场支援计时](../../Verification/P6.md#a06-战场支援计时)已验证缺款维修、持续治疗、丹药冷却及重叠泉水的恢复。
- [x] [王庭潜伏与扎根](../../Verification/P6.md#a06-王庭潜伏与扎根)已验证猎手静止、开火和移动后的潜伏时机及卫士扎根、冷却的恢复。
- [x] [范围技能与终极能力](../../Verification/P6.md#a06-范围技能与终极能力)已验证扫描与潜行、施法者阵亡后的干扰、轰炸、夜幕、腐蚀、终极预警、核心伤害上限与持续治疗。
- [x] [白鹭湾整局文件恢复](../../Verification/P6.md#a06-白鹭湾整局文件恢复)已验证四套布局的完整文件读写、隔离校验、次步伤害与各席电脑命令衔接。
- [x] [跨进程恢复白鹭湾会战](../../Verification/P6.md#a06-跨进程恢复白鹭湾会战)已验证四套布局重启后的 16 个检查点和次步核心伤害。
- [x] [暂停保存与继续单机](../../Verification/P6.md#a06-暂停保存与继续单机)已验证五席暂停保存、返回主菜单继续、侦察冷却与首条移动命令。
- [x] [存档面板与备份恢复](../../Verification/P6.md#a06-存档面板与备份恢复)已验证主档和备份的独立校验、取消返回、损坏提示与保留原档恢复。
- [x] [局域网存读档限制](../../Verification/P6.md#a06-局域网存读档限制)已验证双人 PIE 房主与访客的菜单、存读档拒绝及对方操作。
- [x] [单机编辑器内恢复](../../Verification/P6.md#a06-单机编辑器内恢复)已验证五席单机 PIE 的主档和损坏后备份恢复、鹰眼冷却、电脑命令及首次移动。
- [x] [五席复杂状态恢复](../../Verification/P6.md#a06-五席复杂状态恢复)已验证八个检查点、损坏档拒绝与下一步结算。

### A07　战报和重开

**依赖**　A04–A06、L07

**目标文件**　`模块/Public/Core/RealmMatchSummary.h` 与 `模块/Private/Core/RealmMatchSummary.cpp`、`Content/UI/WBP_Result`、`Content/UI/WBP_MainMenu`

**验收入口**　`Source/GardenOfRealms/Private/Tests/ResultsTests.cpp` 中的 `GardenOfRealms.Results.ResetAndExplain`

**接口**　`FRealmMatchSummary BuildSummary(const FRealmMatchState& State)`，每席位记录收入、生产、损失、击毁、研究和存活时长。

- [x] 1. 设置测试场景。两方互毁、五方逐个出局、房主强退、单机读档后结算和再来一局。关键断言为 `TestTrue(TEXT("Summary"), FinalizedOnce && !StaleStats && !AbortHasWinner)`。
- [x] 2. 运行 `Automation RunTests GardenOfRealms.Results.ResetAndExplain`，确认用例已注册，在实现前复现风险。统计把保底收入归入矿产或把房主退出当作正常获胜。
- [x] 3. 分开采集、保底和退款。显示获胜、淘汰、平局、中止及不同退出方式。单机重开沿用对局设定，重新分配本局状态。局域网回房清准备。
- [x] 4. 重建后再运行 `Automation RunTests GardenOfRealms.Results.ResetAndExplain`，确认用例通过并核对以下结果。进菜单、开局、暂停、读档、结束、重开、退出所有路径可独立操作。
- [x] 5. 留存输入、预期和实际结果。复核本次差异后按任务提交，建议主题为 `Show accurate battle results and rematch controls`。

[A07 验收记录](../../Verification/P6.md#a07-战报和重开)含战报截图、读档结算、单机重开、双人回房与中止测试。

## 试玩记录

邀请首次接触游戏的参与者在无口头帮助下开一局，记录找不到的操作、错误提示、首次采矿、首批出兵、首次看懂界潮和第一次攻击核心的时刻。再换文明检查是否理解新机制与可反制时机。真人反馈与自动化胜率分开入报告。
