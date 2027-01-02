# 全面测试、平衡、性能与发布验收 Implementation Plan

> **2027-01-02 排期变更**　[八区大地图 O1–O6](2027-01-02-open-eight.md)已经验收。恢复 Q02、Q03，在 OPEN 重新采样。OPEN 取代白鹭湾，取消界潮和跨河限制。下文涉及 BAY 的任务与结果仅供历史追溯。

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**目标**　为完整 Win64 游戏建立可复核的测试证据，确认五文明、OPEN、2–5 席及正式资产全部达到放行标准。

**架构**　从规则单测逐层进入关卡、打包版本、网络进程和真人实机。每个结果都需能追踪到候选包、配置、随机种子和证据，未运行项保留未执行状态。

**技术栈**　Unreal Automation、Functional Tests、PIE、Gauntlet、Unreal Insights、RunUAT、独立 Win64 客户端。

**设计依据**　[游戏总纲](../specs/2026-12-26-game-design.md) · [技术架构](../specs/2026-12-26-technical-architecture.md) · [战场设定](../specs/2026-12-26-maps.md) · [美术与工具](../specs/2026-12-26-art-production.md) · [数据字典](../specs/2026-12-26-units-buildings.md) · [文档索引](../../README.md) · [总计划](2026-12-26-development-master.md)

## 全局约束

- UE 5.9、Win64、简体中文、单一 GardenOfRealms 运行时模块。遵循 本地 `AGENTS.md` 的目录、构建和测试规范。
- 2–5 席自由混战，真人与 AI 共享五个唯一文明名额。每方一座不可重建的固定核心。陆路常开，不触发界潮。
- 所有任务均为后续实施计划。路径相对项目根目录，`模块` 指 `Source/GardenOfRealms/`。代码任务使用该模块下的 Public 和 Private。蓝图、地图与模型用编辑器创建和移动。
- 每个任务先增加测试或验收场景，编译 Development Editor 后验证未满足行为，再实现并复测。下列断言为测试意图示例，变量由同任务夹具构造。编辑器控制台按用例全名运行，出现 0 条用例、编译失败或缺少证据不能记为通过。多人变更另查 PIE 两端。
- 阶段完成时记录环境、修订、结果与问题。提交前只暂存本任务内容，检查 `git diff --cached`。本地令牌、编辑器缓存和代理设置排除在外。

## 重点复核

- Q01　脚本返回成功但实际未发现用例或遗漏核心规则。
- Q02　名称重复、漏掉文明组合、非法排列被允许或开局找不到路线。
- Q03　只对一个出生方向取样，或者把卡死对局计成一方胜利。
- Q04　仅靠 PIE 验证，忽略掉线、版本不符、房主先出局和重开。
- Q05　只测空场或单客户端，400 单位集中交战时卡顿。

---

## 先读测试矩阵

[TestMatrix.csv](../../Data/TestMatrix.csv) 一行对应某张图上由出生位顺序确定的唯一文明排列。Spawn0 是第一个出生点，后续未用槽填 `-`。Combination 按 FED、ARC、TAI、EMR、NGT 的固定顺序表示无序文明集合。ConfigStatus 是静态配置检查，PlannedMatches 是该行完整对局数，SeedRange 为含端点的种子集合，MatchStatus 为执行情况。零局行只检查配置。每次实际运行另存独立结果，禁止把建议局数写成已通过数量。

| 人数 | 无序组合 | 席位排列 | 入选的排列行数 | 每行种子 | 完整对局 |
|---|---:|---:|---:|---|---:|
| 2 | 10 | 20 | 20 | 1–10 | 200 |
| 3 | 10 | 60 | 30 | 1–2 | 60 |
| 4 | 5 | 120 | 20 | 1–2 | 40 |
| 5 | 1 | 120 | 5 | 1–2 | 10 |
| 合计 | 26 | 320 | 75 | — | 310 |

每组 n 个文明先按固定顺序排列，再轮换 n 次，保证同组每种文明都到过每个出生点。双人十个种子，其他人数两个种子。OPEN 共 310 场，完整平衡基线由 200 场双人局与 110 场多人局组成。自动化专用全 AI 驱动不向正式菜单开放。零局排列仍做装载、合法性和开局检查。

## 频率与证据

| 时间 | 运行范围 | 记录 |
|---|---|---|
| 每项改动 | 对应用例、边界异常、相邻组件 | 失败前因、修复版本、通过记录 |
| 每次多人规则变更 | 2 人 PIE 双端验证 | 双方视野、操作回执、房间修订 |
| 每个可打包里程碑 | 规则全套、地图可达、独立进程、代表性规模 | 设备与内容版本、构建日志、截图、帧时间 |
| 候选发布 | 全部配置、完整对局、多机、长稳、无编辑器启动 | 矩阵汇总、失败种子、缺陷处置、原始报告 |

每条测试结果记录 BuildId、ContentRevision、CaseId、Seed、真人数、AI 难度、预期、实际、时长、负责人、结果、日志路径和复验编号。状态使用未执行、通过、失败、受阻。基础设施出错或无用例均不能视作通过。

### Q01　功能套件与证据有效性

**依赖**　G01 起步，各模块完成时持续维护

**目标文件**　`Source/GardenOfRealms/Private/Tests`、`Docs/Data/TestMatrix.csv`

**验收入口**　`Source/GardenOfRealms/Private/Tests/ReleaseTests.cpp` 中的 `GardenOfRealms.Release.RequiredCoverage`

**接口**　`bool CheckCoverage(const TArray<FString>& DiscoveredTests)` 由测试夹具核对计划中的必需用例。

- [ ] 1. 设置测试场景。注册列表缺一项、空报告、重复用例、预期失败样本。关键断言为 `TestTrue(TEXT("Coverage"), Missing.Num() == 0 && Executed > 0)`。
- [ ] 2. 运行 `Automation RunTests GardenOfRealms.Release.RequiredCoverage`，确认用例已注册，在实现前复现风险。脚本返回成功但实际未发现用例或遗漏核心规则。
- [ ] 3. 汇总 G、R、L、C、M、A 各任务对应的自动化用例。覆盖选择、经济、建造、退款、迷雾、伤害、科技、存档与网络。按类别回归。
- [ ] 4. 重建后再运行 `Automation RunTests GardenOfRealms.Release.RequiredCoverage`，确认用例通过并核对以下结果。全套 Automation 报告含用例名、数量及预期断言，所有必需场景通过。
- [ ] 5. 留存输入、预期和实际结果。复核本次差异后按任务提交，建议主题为 `Require complete automation evidence`。

### Q02　席位矩阵和通路

**依赖**　G03、M04、M05、C08

**当前证据**　[OPEN 开局和通路复核](../../Verification/OPEN-Q02.md)

**迁移顺序**　[原 Q02 数据](../../Verification/Q02.md)只作历史记录。先用 OPEN 新矩阵验证旧检查器不能通过。重新检查 320 行、26 个组合、四套开局、保护区、每席三类矿和实际可达路线。覆盖五文明全部 14 个出生位置，无潮地图不虚构第二种潮态。随后复测 Q03 的 310 场调度、超时判定和轮换，战报另存。

**目标文件**　`Docs/Data/TestMatrix.csv`、`Source/GardenOfRealms/Private/Tests/RealmMatrixTests.cpp`

**验收入口**　`Source/GardenOfRealms/Private/Tests/RealmMatrixTests.cpp` 中的 `GardenOfRealms.RealmMatrix.UniqueLayouts`

**接口**　`bool ValidateCase(const FRealmMatrixCase& Case, const FRealmMatchConfig& Config)`，测试输入取自打包外的 CSV。

- [x] 1. 设置测试场景。4 个布局、26 个文明组合、320 个有序配置、无效对照和 600 个单位路线检查和 808 条两翼与资源路线。关键断言为 `TestTrue(TEXT("Matrix"), UniqueCases == 320 && Groups == 26 && Paths == 1408)`。
- [x] 2. 运行 `Automation RunTests GardenOfRealms.RealmMatrix.UniqueLayouts`，确认用例已注册，在实现前复现风险。名称重复、漏掉文明组合、非法排列被允许或开局找不到路线。
- [x] 3. 按固定顺序独立枚举所有合法排列，与表逐一比较并加载。检查席位、资源、文明、出生、地面通路、矿点往返、双翼路线及保护区。另注入重复文明、错图和错误人数。
- [x] 4. 重建后再运行 `Automation RunTests GardenOfRealms.RealmMatrix.UniqueLayouts`，确认用例通过并核对以下结果。所有有效配置可初始化，所有反例被拒绝，M05 资源和行军公平性报告齐备。
- [x] 5. 留存输入、预期和实际结果。复核本次差异后按任务提交，建议主题为 `Cover every map and seat assignment`。

### Q03　自动 AI 平衡与真人试玩

**2027-01-02 实测**　[OPEN 首轮](../../Verification/OPEN-Q03.md)完成 310 场，5 场超时均复现，10 对文明中 1 对通过初筛。另跑种子 11 共 27 场。经济恢复和护卫调整后重跑 310 场，首轮的 5 场超时均已自然结束，新增 14 场超时并全部复现，10 对文明均未通过。另跑种子 11 共 44 场，3 场超时。[伤员分散撤退后](../../Verification/OPEN-Q03.md#撤退分散后的完整复测)再测 310 场，13 场超时全部复现，10 对均未通过。另跑种子 11 共 48 场，6 场超时。[守军分岗后](../../Verification/OPEN-Q03.md#守军分岗后的完整复测)完成 310 场，14 场超时均复现。200 场双人局全部分出胜负，只有联邦对永夜通过初筛。另跑种子 11 共 49 场，4 场超时。

[侧翼分散与符文甲后](../../Verification/OPEN-Q03.md#侧翼分散与符文甲后的完整复测)完成 310 场，294 场自然结束，16 场多人超时均复现。奥术双人由 12 胜增至 29 胜，太虚仍有 69 胜，只有联邦对永夜通过初筛。另跑种子 11 共 56 场，6 场超时。

[黑甲守护后](../../Verification/OPEN-Q03.md#黑甲守护后的完整复测)完成 310 场，295 场自然结束，15 场多人超时均复现。永夜双人由 19 胜增至 30 胜，联邦对永夜和翡翠对永夜通过初筛，太虚对永夜仍有明显优势。种子 11 另跑 51 场，4 场四人局超时。第 4、5 步仍待修正、复测和真人反馈。

**依赖**　A03、C08、Q02

**目标文件**　`Source/GardenOfRealms/Private/Tests/RealmBalanceTests.cpp`、`Docs/Data/TestMatrix.csv`

**验收入口**　`Source/GardenOfRealms/Private/Tests/RealmBalanceTests.cpp` 中的 `GardenOfRealms.RealmBalance.Schedule`

**接口**　`TArray<FRealmRunCase> ExpandSeeds(const FRealmMatrixCase& Row)`，输出 CaseId 和每个独立 Seed。

- [x] 1. 设置测试场景。75 个有完整对局的有序配置，同档普通 AI，双人互换出生位和多人轮换。关键断言为 `TestTrue(TEXT("Schedule"), DuelRuns == 200 && FreeForAllRuns == 110)`。
- [x] 2. 运行 `Automation RunTests GardenOfRealms.RealmBalance.Schedule`，确认用例已注册，在实现前复现风险。只对一个出生方向取样，或者把卡死对局计成一方胜利。
- [x] 3. 开发测试驱动按表生成任务，全量记录阵容、胜者、淘汰顺序、经济、科技、交战和单位使用率，确认界潮及桥下通行计数均为零。超过 60 分钟模拟时间标为超时复查，禁止超时判胜。
- [ ] 4. 重建后再运行 `Automation RunTests GardenOfRealms.RealmBalance.Schedule`，确认用例通过并核对以下结果。310 场有实际完整战报，每对文明双人胜率初筛 40%–60%，异常组合增加种子、调整并复测，真人试玩反馈单独记录。
- [ ] 5. 留存输入、预期和实际结果。复核本次差异后按任务提交，建议主题为 `Schedule mirrored AI balance matches`。

### Q04　多人会话与实际设备

**依赖**　L07、A07、M05

**目标文件**　`Build/Automation/RealmLan.Automation.csproj`、`Build/Automation/RealmLan.cs`、`Source/GardenOfRealms/Private/Tests/NetworkTests.cpp`

**验收入口**　`Source/GardenOfRealms/Private/Tests/NetworkTests.cpp` 中的 `GardenOfRealms.Network.FullLanMatrix`

**接口**　Gauntlet 控制器启动 1 个监听服务器进程和 1–4 个客户端，分别采集 SeatId、场景 ID、公开结果与退出原因。

- [ ] 1. 设置测试场景。2–5 席、真人数 1 至 n 的 14 种组合，网络场景另跑正常、100 毫秒延迟、2% 丢包及两者同时出现。关键断言为 `TestTrue(TEXT("LAN"), UniqueFactions && SameOutcome && NoDuplicateOrders)`。
- [ ] 2. 运行 `Automation RunTests GardenOfRealms.Network.FullLanMatrix`，确认用例已注册，在实现前复现风险。仅靠 PIE 验证，忽略掉线、版本不符、房主先出局和重开。
- [ ] 3. 从 PIE 到独立进程，再到五台设备五名真人完整对局。覆盖抢选、满房交换、更换人数布局、掉线 AI、主动投降、房主出局和退出、迟到客户端和 20 次重开。
- [ ] 4. 重建后再运行 `Automation RunTests GardenOfRealms.Network.FullLanMatrix`，确认用例通过并核对以下结果。OPEN 完成五真人联机验收，日志与两端视野一致，损失连接不改变合法胜负。
- [ ] 5. 留存输入、预期和实际结果。复核本次差异后按任务提交，建议主题为 `Exercise full LAN match lifecycle`。

### Q05　性能与命令延迟

**依赖**　M08、A07、C08

**目标文件**　`Content/Maps/L_PerformanceTest`、`Source/GardenOfRealms/Private/Tests/PerformanceTests.cpp`

**验收入口**　`Source/GardenOfRealms/Private/Tests/PerformanceTests.cpp` 中的 `GardenOfRealms.Performance.FiveArmies`

**接口**　`FRealmPerformanceSample` 记录平均 FPS、最慢 1% 帧平均耗时、模拟耗时、内存、命令与网络积压。

**复现镜头**　使用同一种子和相同玩家视野，测试场景预置五方合法部队、已充能的终极设施及可用的重塑记录。前 60 秒看编队穿越桥区并在 45 米视野跟拍，随后 60 秒用 100 米视野看空地交火与五方同时发动终极，最后 60 秒拉到 180 米观察密集混战、界潮和烟尘清理。按本档人数选择部队，400 单位档额外做 80 单位框选。

**表现采样**　按[五方混战的预算与验收](../specs/2026-12-26-animation-vfx.md#五方混战的预算与验收)记录动画 CPU、特效 GPU、可见单位数、活跃粒子系统、透明覆盖和漏报数。若超预算，按相同镜头另录一轮关闭装饰效果的对照。达标判断使用正常中画质的三轮数据。

- [ ] 1. 设置测试场景。参考机 i5-14600KF、RTX 5070 Ti 16 GB、32 GB 内存，1080p 中画质，20、60、120、200、400 单位。关键断言为 `TestTrue(TEXT("FPS"), MeanFPS >= 60 && LowOnePercentFPS >= 30)`。
- [ ] 2. 运行 `Automation RunTests GardenOfRealms.Performance.FiveArmies`，确认用例已注册，在实现前复现风险。只测空场或单客户端，400 单位集中交战时卡顿。
- [ ] 3. 固定三段镜头路径，预热 30 秒后采样 180 秒，每档三次。包含空军、建筑、迷雾、终极特效与操作反馈。记录房主和客户端，保留每档实际在场数量。
- [ ] 4. 重建后再运行 `Automation RunTests GardenOfRealms.Performance.FiveArmies`，确认用例通过并核对以下结果。400 单位三轮均达标，1% Low 为 1000 除以最慢 1% 帧平均毫秒数，命令无持续积压，关键提示丢失与隐藏事件泄漏均为零，保留 Insights 轨迹。
- [ ] 5. 留存输入、预期和实际结果。复核本次差异后按任务提交，建议主题为 `Benchmark five full armies`。

### Q06　长时间运行和存档恢复

**依赖**　A06、A07、L07

**目标文件**　`Source/GardenOfRealms/Private/Tests/SoakTests.cpp`、`Build/Automation/RealmSoak.cs`

**验收入口**　`Source/GardenOfRealms/Private/Tests/SoakTests.cpp` 中的 `GardenOfRealms.Soak.TwoHours`

**接口**　`FRealmSoakReport` 记录运行分钟、重开次数、持续挂起、内存曲线和错误。

- [ ] 1. 设置测试场景。2 小时运行、20 次重启对局、损坏存档、跨版本、重复读档和暂停恢复。关键断言为 `TestTrue(TEXT("Soak"), Minutes >= 120 && Restarts >= 20 && FatalErrors == 0)`。
- [ ] 2. 运行 `Automation RunTests GardenOfRealms.Soak.TwoHours`，确认用例已注册，在实现前复现风险。跨局残留、持续内存增加、损坏档覆盖现有游戏。
- [ ] 3. 用同一镜头和局势采集预热后、每次重开及末次回菜单时的内存与实体数量。单机对比保存前后快照。网络局检查旧会话释放。
- [ ] 4. 重建后再运行 `Automation RunTests GardenOfRealms.Soak.TwoHours`，确认用例通过并核对以下结果。无崩溃、永久卡死、持续泄漏、重复出兵、资源污染或档案损坏，异常增长有定位与复测记录。
- [ ] 5. 留存输入、预期和实际结果。复核本次差异后按任务提交，建议主题为 `Verify long-running match stability`。

### Q07　打包和资产准入

**依赖**　Q01、Q02、M08

**目标文件**　`Config/DefaultGame.ini`、`GardenOfRealms.uproject`、`ArtSource/AssetRegister.csv`、`Build/Automation/RealmPackage.cs`

**验收入口**　`Source/GardenOfRealms/Private/Tests/ReleaseTests.cpp` 中的 `GardenOfRealms.Release.CookedContent`

**接口**　`FRealmCookAudit` 对照正式依赖表检查关卡、数据、模型、图标及许可状态。

- [ ] 1. 设置测试场景。Development 与 Shipping 包、没有 UE 与 VS 的 Win64 机器、断网单机和局域网环境。关键断言为 `TestTrue(TEXT("Cook"), Maps == 1 && Placeholders == 0 && MissingAssets == 0)`。
- [ ] 2. 运行 `Automation RunTests GardenOfRealms.Release.CookedContent`，确认用例已注册，在实现前复现风险。编辑器可运行但干净机器上缺地图、插件、模型或混入测试工具与敏感配置。
- [ ] 3. 先运行 Development 自动化，再打 Shipping。启动菜单和正式依赖单列，排除测试关卡、调试入口、MCP 配置、密钥、原始素材与参考库。逐条复核来源、授权和可再分发性。
- [ ] 4. 重建后再运行 `Automation RunTests GardenOfRealms.Release.CookedContent`，确认用例通过并核对以下结果。安装、启动、存读档、重开、OPEN 四套布局进入、完整单机与 LAN 对局和退出全部可操作。
- [ ] 5. 留存输入、预期和实际结果。复核本次差异后按任务提交，建议主题为 `Audit distributable Windows content`。

### Q08　发布候选整体验收

**依赖**　Q01–Q07

**目标文件**　`Docs/QA/ReleaseChecklist.md`、`Docs/QA/ReleaseEvidence.csv`、`Source/GardenOfRealms/Private/Tests/ReleaseTests.cpp`

**验收入口**　`Source/GardenOfRealms/Private/Tests/ReleaseTests.cpp` 中的 `GardenOfRealms.Release.Readiness`

**接口**　`bool IsReleaseReady(const FRealmEvidenceSet& Evidence)` 是开发侧证据检查，人工试玩、授权与实机结论需另行记录。

- [ ] 1. 设置测试场景。当前候选修订、所有放行条件、缺失一个实机报告的对照集合。关键断言为 `TestFalse(TEXT("Incomplete"), IsReleaseReady(MissingLanEvidence))`。
- [ ] 2. 运行 `Automation RunTests GardenOfRealms.Release.Readiness`，确认用例已注册，在实现前复现风险。修复后沿用过时的测试结果，或把只有占位资产的版本交付。
- [ ] 3. 核对内容、数量、用例、设备、阻断缺陷、来源清单和版本。所有修复关联回归清单。保留归档候选包、回退版本、安装说明、已知问题和日志位置。
- [ ] 4. 重建后再运行 `Automation RunTests GardenOfRealms.Release.Readiness`，确认用例通过并核对以下结果。Q01–Q07 证据完备、零阻断与严重问题、人工检查全部确认，再将状态标为可发布。
- [ ] 5. 留存输入、预期和实际结果。复核本次差异后按任务提交，建议主题为 `Record final game acceptance evidence`。

## 实施时的构建和验收命令

使用 [P0 的构建方式](2026-12-26-development-master.md)。控制台运行 `Automation RunTests GardenOfRealms`。开发版多进程脚本在创建对应 Automation 项目后执行。Shipping 包通过外部进程和人工检查，不依赖内置开发测试命令。

```powershell
$engine = 'D:\Epic Games\UE_5.9\Engine'
$project = (Resolve-Path .\GardenOfRealms.uproject).Path
$archive = Join-Path $env:LOCALAPPDATA 'GardenOfRealms\ReleaseCandidate'
& "$engine\Build\BatchFiles\RunUAT.bat" BuildCookRun "-project=$project" -platform=Win64 -clientconfig=Shipping -build -cook -stage -pak -archive "-archivedirectory=$archive" -unattended
if ($LASTEXITCODE -ne 0) { throw 'Packaging failed' }
```

## 最终放行清单

- [ ] 5 个文明均能独立发展，75 种单位、60 种建筑、60 项研究与 86 条能力记录经过验证。
- [ ] OPEN 4 套布局、26 种文明组合、320 个有序配置全部合格。600 条单位路线和 808 条两翼与资源路线检查通过。
- [ ] 310 场基线完整战报无缺口。异常对阵、位置偏差、僵局及失败种子已复验，保留真人反馈。
- [ ] 单机、AI、局域网、混合席位、五台设备、所有文明确认唯一。掉线接管和房主退出路径逐项通过。
- [ ] 正常、异常和同一步核心毁灭的胜负结果一致。无已知的严重崩溃、进度阻断、错误结算、重复消费、存档损坏或网络不同步。
- [ ] 参考机达到性能目标，长稳与跨局测试有报告。根据其他实测设备另行确认最低配置。
- [ ] 调试功能、临时资源和敏感配置已移除。地图、美术、图标、音频和相关许可清单齐备。135 个主体动作与 86 条能力表现均有交付记录，静音、低画质、色觉辅助、减弱闪光和减少动态效果下的警报经过双端核对。
- [ ] 干净环境 Win64 包测试通过，具备版本号、安装说明、问题记录与可回退的备份。无自动对外发布动作。

**缺陷分级**　阻断表示无法启动、进展或结算，严重包括崩溃、错判、存档丢失、控制权错误、不同步和无法恢复的卡死。上述均阻止放行。一般与轻微问题按影响、复现率及处理结论记录。未获得真机、许可或实测数据时保持受阻或未执行。
