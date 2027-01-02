# OPEN 普通 AI 会战复核

2027-01-02 · [测试计划 Q03](../superpowers/plans/2026-12-26-testing-release.md#q03自动-ai-平衡与真人试玩) · [开局与通路](OPEN-Q02.md) · [输入矩阵](../Data/TestMatrix.csv)

## 样本和判定

使用 GOR-Verify 的 Win64 Development Editor 和普通 AI，每秒 20 步，最多 72,000 步。末步仍未决记为超时，无胜者。双人 10 对文明，每对 10 个种子，每个种子对换出生位。三、四、五席各 60、40、10 场，按文明循环换位。每对双人文明各胜 8 至 12 场、无超时才通过初筛。增补种子、原键复跑和真人试玩单独记录。

## 首轮完整实测

2027-01-02 · 源码 `6e1799b`（对局代码 `19c5ba3`）· UE 5.9 · 规则 53 · 内容 3 · 普通 AI · 真人 0。**平衡初筛未通过**。没有真人试玩结果。

[逐场结果](OPEN-Q03/Baseline/Games.csv) · [790 席记录](OPEN-Q03/Baseline/Seats.csv) · [换位复核](OPEN-Q03/Baseline/ControllerMirrors.csv) · [首轮汇总](OPEN-Q03/Baseline/Summary.json) · [超时复跑](OPEN-Q03/Replays.csv) · [增补结果](OPEN-Q03/Extra11/Games.csv) · [增补席位](OPEN-Q03/Extra11/Seats.csv)

23 批 OpenBaseline01 至 OpenBaseline23 完成 310 个唯一键。双人 197 场自然结束、3 场超时，三人 60 场全部结束，四人 39 场结束、1 场超时，五人 9 场结束、1 场超时。无平局、无拒单。剔除种子与运行耗时后，按同一有序阵容和战报字段去重剩 290 份。310 场不能视为 310 份独立随机样本。

| 文明 A / B | A 胜 | B 胜 | 超时 | 种子 11 的 A 胜 / B 胜 |
| --- | ---: | ---: | ---: | ---: |
| FED / ARC | 16 | 4 | 0 | 2 / 0 |
| FED / TAI | 5 | 15 | 0 | 0 / 2 |
| FED / EMR | 20 | 0 | 0 | 2 / 0 |
| FED / NGT | 16 | 1 | 3 | 2 / 0 |
| ARC / TAI | 0 | 20 | 0 | 0 / 2 |
| ARC / EMR | 4 | 16 | 0 | 2 / 0 |
| ARC / NGT | 9 | 11 | 0 | 未增补 |
| TAI / EMR | 17 | 3 | 0 | 2 / 0 |
| TAI / NGT | 15 | 5 | 0 | 2 / 0 |
| EMR / NGT | 19 | 1 | 0 | 1 / 1 |

仅 ARC / NGT 满足双方各赢 8 至 12 场。100 组同种子换位中，69 组同一文明连胜，28 组同一出生位连胜，3 组含超时。按控制席独立计算，28 组同一席连胜，69 组各胜一场，3 组含超时。出生位和控制席可能同时变化，无法据此单独归因。

[增补请求](OPEN-Q03/Extra11/Requests.txt)覆盖 9 个异常双人组合和 2 个超时多人组合。OpenSeed11A 至 OpenSeed11C 单独执行 18 场双人、4 场四人和 5 场五人，共 27 场、77 席，均自然结束。未把[增补样本](OPEN-Q03/Extra11/Summary.json)并入首轮，也未据此改判初筛。

### 超时复查

使用原构建加跟踪参数复跑全部 5 场。OpenRecheckA 至 OpenRecheckC 与原战报对比，除实际耗时外，所有场次和席位字段一致。5 场均在第 72,000 步未决。

- `OPEN_2_017.4`、`.7`、`.9` 的联邦均采回 21,000，永夜均采回 23,340。联邦与永夜最后一次命中分别在第 71,958、71,990 步。`.7` 在第 48,000、60,000、72,000 步的三辆联邦采集车均无订单，永夜三辆均在采第 15 号富矿。
- `OPEN_4_010.2` 末步联邦有 8 个单位向已出局的翡翠出生区进攻移动，联邦与永夜核心还剩 918 和 6,445 生命。联邦最后命中在第 71,820 步。
- `OPEN_5_001.1` 末步永夜有 8 个单位向已出局的太虚出生区进攻移动。翡翠与永夜核心还剩 6,500 和 1,946 生命。两家最后命中分别在第 62,841、64,336 步。位置快照只反映采样时刻。

首轮模块 SHA-256 为 `2cf34199921379b133ce05b1a57101cb8ad3823771a3b8b88eb9b629871c7039`，矩阵 SHA-256 为 `ea446a59d3f3ad572c2a459997c59e1dd1ab9adb60c1213139d05beb824691e4`。UE 原始报告在 GOR-Verify 的 Saved 下各批次目录，日志在 Saved/Logs。29 项 Python 测试通过，首轮两种审计均按预期返回 1，增补审计返回 0。

## 近矿和扩张矿耗尽后的富矿侦察

[探矿测试](../../Source/GardenOfRealms/Private/Tests/AIExpansionTests.cpp) · [8 场对照](OPEN-Q03/RichTrial/Games.csv) · [各席结果](OPEN-Q03/RichTrial/Seats.csv)

2027-01-02 · GOR-Verify · 模块 `5840144a09ff781662c8c0bdfb710456a135c0b4adfbe7965590321e1d67081d`。保留首轮的矿量、地图和作战策略。普通 AI 只在看到近矿和本区扩张矿均已耗尽，且没有可见余矿时派一辆空车前往本区对应的公开富矿位置。优先选靠近处理站的空车。按坐标探路，取得视野后才按实体采集。

隔离场景移除侦察兵并限制启动资金，两个出生位均在第 662 步看到扩张矿已空。旧版本到第 7,500 步仍未探矿，回款为零。修正后均在第 700 步派车，第 2,800 步选中可见富矿，第 2,951 步装车，第 5,102 步回款 100。OpenRichRed 复现 6 条失败断言，OpenRichGreen 的两种探矿、空车调度和排程测试共 4 项通过。只耗尽近矿的对照仍在第 1,542 步交回 100。

| 复测键 | 首轮 | 只改富矿侦察 |
| --- | --- | --- |
| OPEN_2_004.4、.7、.9 | 联邦胜 | 分别在 18,534、17,458、17,458 步结束，除运行耗时外所有字段与首轮一致 |
| OPEN_2_017.4、.7、.9 | 超时 | 均在 49,928 步永夜胜，联邦采集回款 21,120 |
| OPEN_4_010.2 | 超时 | 第 49,305 步永夜胜，永夜采集回款 21,780 |
| OPEN_5_001.1 | 超时 | 仍超时，翡翠和永夜分别采回 23,070 和 24,120，核心剩余生命与首轮一致 |

OpenRichTrialA 至 OpenRichTrialC 为定向复测，全部 21 席零拒单。3 个双人种子中有重复战报。这 8 场不能代替完整复测，未计入首轮胜率。五席局仍需定位后期巡查问题。

单机 PIE 验证四种人数和五文明开局。同机双端 PIE 核对五席局倒计时、地形、镜头、15 处矿与 15 个初始单位，见本机 GOR-Tests/Temp 下的 OpenRich9-PIE.txt 和 OpenRich9-LAN.txt。上述 PIE 只覆盖开局，富矿回款由离线模拟验证。没有执行异机联机或真人试玩。

## 多人局跳过已经看清的空基地

[侦察与存档测试](../../Source/GardenOfRealms/Private/Tests/AISurveyTests.cpp) · [17 场对照](OPEN-Q03/SearchTrial/Games.csv) · [66 席记录](OPEN-Q03/SearchTrial/Seats.csv)

2027-01-02 · GOR-Verify · 模块 `ed21d3c7b309357fe78c3afc5f52d8182e66f01b587ebef16e66487f57527745`。本轮沿用富矿侦察，地图、资源量、兵种数值和胜负规则保持不变。

OPEN 三至五席局中，各席只用自己的视野确认空位。看见入口或敌人在雾中出局均不足以排除该出生区。看清核心中心且没有建筑后，侦察兵和进攻部队跳到下一个候选区。基地周围 36 米内的旧建筑标记不再吸引部队折返。其他区域保留原定巡查时间和建筑记忆时限。存档按出生位保存每席的观察结果，旧版存档从空记录开始。

### 排查与取舍

- OpenSearchRed 复现部队看清空位仍继续进攻的情况。OpenSearchSaveRed 确认旧存档没有记录空位。三席换位测试同时检查只看见入口、视野消退、存档往返、截断和非法出生位。
- 首次试验直接移除空位，后续巡查时间随之改变。OpenSearchTrial 的 17 场中有 3 场超时，其中 `OPEN_5_034.1` 和 `OPEN_5_097.2` 是新增超时。OpenRotationRed 在四席局第 7,200 步复现错位。保留原有轮换时段后，两场分别在第 69,812、14,685 步结束。
- OpenMemoryTrial 试验让曾经见过的固定核心坐标在 6,000 步后仍可用。`OPEN_5_001.1` 在第 61,002 步结束，`OPEN_5_034.1` 再次超时。最终版本撤回这一改动，仍只向近期记忆坐标进攻移动，不能用雾中实体编号直接攻击。

### 定向复测结果

OpenSearchFinalA 至 OpenSearchFinalC 共 17 场、66 席，16 场自然结束，1 场超时，零拒单。复现时从 Games.csv 读取 Run 列，用加号连接各键传给 `-RealmBalanceRuns`，并加 `-RealmBalanceTrace`。

| 对照范围 | 最终结果 |
| --- | --- |
| 6 场双人局 | 与富矿侦察版本逐项对照，除构建、批次、日志路径和耗时外，场次与席位字段完全一致 |
| `OPEN_4_010.2` | 太虚在第 63,477 步获胜。富矿侦察版本为永夜在第 49,305 步获胜 |
| 全部 10 场五席轮换 | 9 场自然结束。仅 `OPEN_5_001.1` 在第 72,000 步超时，翡翠与永夜核心剩余生命为 6,500 和 3,067，最后命中分别在第 71,333 和 71,299 步，无胜者 |

跟踪日志 `Q03 search` 每 120 步检查一次各席视野和攻城单位。对已经确认空置的出生点，分别统计进攻移动目的地距中心不足 11 米、单位位置距中心不足 25 米的样本。同一条命令可能被反复采样。在 `OPEN_5_001.1` 中，修正前联邦、翡翠、永夜的目的地样本分别为 72、143、124，修正后均为零。最终 11 场多人局合计目的地样本为零，附近单位样本为 6。该结果仍不足以解释剩余超时。

OpenSearchFinalChecks 的 7 项 UE 测试通过，包含 16 场出生位与控制席互换验证。BayPatrol 期间有一次外网连通性探测超时警告。29 项 Python 审计测试通过。单机 PIE 覆盖四种人数和五文明。同机双端 PIE 核对五席倒计时、镜头、15 组岩石和 137 棵树的位置、15 处矿与 15 个初始单位。日志在本机 GOR-Tests/Temp 下的 OpenSearchFinal-PIE.txt 和 OpenSearchFinal-LAN.txt。

PIE 只验证开局，后期行为由离线对局验证。此次未重跑全量 310 场，未开展异机联机或真人试玩。Q03 第 4、5 步保持未通过。

## 重建途中失去前置建筑

[施工恢复测试](../../Source/GardenOfRealms/Private/Tests/AIRecoveryTests.cpp) · [工坊接管测试](../../Source/GardenOfRealms/Private/Tests/AIWorkshopTests.cpp) · [17 场对照](OPEN-Q03/PrerequisiteTrial/Games.csv) · [66 席记录](OPEN-Q03/PrerequisiteTrial/Seats.csv)

2027-01-02 · GOR-Verify · 模块 `416fdd5952fbaa7f28af9404d38c30206588169864698fcfd4ac979f8de1f1b6`。本轮保留原地图、造价、退款和胜负规则。

### 超时复现

在上一版验证副本中，每 120 步记录一次施工进度与前置建筑。OpenFundingProbeB 的 `OPEN_5_001.1` 除耗时外与 SearchTrial 逐字段一致。翡翠第 12,360 步决定重建长者议会。第 12,840 步已看不到己方生命之泉，议会已付 487。第 13,080 至 72,000 步连续 492 次采样均停在 639 / 640 步，已付 648。末步尚有 717 资源。完工检查要求生命之泉仍然存在，唯一的施工队列却被议会占用。

现在 AI 在策略周期内按建筑目录检查前置。缺少前置时按正常命令取消施工，下一周期按原优先级重建。翡翠工坊在运输中仍被保留。接管时优先让有载荷的可行动载兽展开工坊，另一座可用工坊仍能训练。

OpenPrereqRed 复现前置丢失后无法释放队列。回归测试验证末步阻塞、单次退款、补建泉水、议会重新完工与总支出。OpenWorkshopRed 复现第二只载兽未展开和另一座工坊停训。修复后，原工坊重新落地，等待中的哨塔完成。该测试从 AI 接管时的局面开始，未模拟网络中断。

### 定向复测

OpenWorkshopFinalA 至 OpenWorkshopFinalC 共 17 场、66 席，全部自然结束，零拒单。按 Games.csv 的 Run 列使用 `-RealmBalanceRuns` 和 `-RealmBalanceTrace` 复跑。

| 范围 | 与 SearchTrial 对照 |
| --- | --- |
| 6 场双人 | 除构建、批次、日志路径和耗时外，场次与席位字段均一致 |
| `OPEN_4_010.2` | 仍由太虚获胜，结束步从 63,477 变为 66,770 |
| 10 场五人轮换 | `OPEN_5_001.1` 翡翠退款 487，联邦在第 34,264 步获胜。其余 9 场胜者不变 |

OpenWorkshopChecks 的 35 项 UE 测试通过。5 项既有测试有世界上下文警告，本轮新增两项无警告。29 项 Python 审计测试通过。

单机 PIE 检查四套布局和五文明。同机双端 PIE 检查五席开局、倒计时、镜头、15 处矿、15 个初始单位和岩石树木的位置。日志在 GOR-Tests/Temp 下的 OpenWorkshopFinal-PIE.txt 和 OpenWorkshopFinal-LAN.txt。后期恢复由离线对局验证。17 场只覆盖定向样本，完整 310 场和平衡初筛仍需复验，真人反馈另记。

## 双人局护卫换路

[行军、接管和读档测试](../../Source/GardenOfRealms/Private/Tests/AISpotterTests.cpp) · [调整前](OPEN-Q03/EscortTrial/Before.csv) · [调整后](OPEN-Q03/EscortTrial/After.csv) · [各席路线与命令](OPEN-Q03/EscortTrial/Routes.csv)

2027-01-02 · GOR-Verify · OPEN 双人局。原策略每 10 步重新按参战顺序分列。前排受伤退出时，后排可能在富矿侧翼和直达路线之间反复切换。EscortBoundaryRed 在两个出生方向复现 8 条失败断言，接管场景另有 1 条失败。

护卫抵达富矿前会沿用己方 AI 正在执行的进攻路线。可以改为攻击新出现的可见核心。撤退、防守和截击采集车仍优先。真人掉线后，AI 首次分列时忽略接管前的命令序号。只从己方席位视野读取可观察的当前命令，序号不参与网络复制。地图、兵种、资源与存档格式保持不变。

### 定向对照

六对文明各取两个种子、各换位一次。按 Before.csv 中的 Run 列给两个版本传入相同的 `-RealmBalanceRuns` 和 `-RealmBalanceTrace`。战术诊断只加在验证副本中，观察到的总数按场次、席位和命令序号核对。

| 指标 | EscortBeforeA–C | EscortAfterA–C |
| --- | ---: | ---: |
| 可比较的单位决策 | 175,993 | 261,012 |
| 两条路线间切换次数 | 1,187 | 0 |
| 其中从富矿改为直达 | 621 | 0 |
| 至少一次切换的单位 | 542 | 0 |
| 多次切换的单位 | 282 | 0 |
| 发生切换的席次 | 41 / 48 | 0 / 48 |
| 自然结束 | 24 / 24 | 24 / 24 |
| 对局步数中位数 | 13,086.5 | 17,827 |
| 全部命令 / 拒单 | 13,247 / 0 | 17,578 / 0 |

可比较决策要求连续两次决策相隔 10 步，当前目的地和可见核心未改变。只统计未过富矿投影线前 3 米界限、已有地面进攻移动命令且进入推进分支的非攻城单位。队首目标必须为富矿、公开入口或当前进攻坐标，排除被技能占用的单位。只有两条路线之间的新进攻移动命令被接受才计一次切换。换目标、接敌、过点、撤退或命令中断后的重新分配不计为此次切换。

10 场胜者改变。联邦对翡翠、太虚对永夜各从 4 胜变为 2 胜。奥术对太虚仍为 0 胜 4 负。对局中位时长增加，零换路只适用于上述统计范围。这些场次不并入完整矩阵。

带计数的旧版模块为 `57725cbb15f70577737cb341904b48db786228df159805aed51076b938cca37a`，新版为 `07fb2a71cc288b2af791dbf4f3e823cba908604a899c0a3944131029bb950f62`。

### 回归验证

- 首次移除计数代码后，增量构建只重编了测试文件，旧目标文件仍含计数代码，测试进程在 EscortSiegeCrossing 崩溃。该批作废。对五个探针文件及依赖重新编译，核对源码与二进制，确认两处日志标记均已移除。
- EscortVerifyChecks 在模块 `58fc3a12` 上完成 SwapStarts 的 16 场，8 组旋转前后的首次目视步、结束步和获胜控制席逐一相同。两个出生位各胜 8 场，两个控制席各胜 8 场。该批的旧版存档测试 Strategy 失败。
- 扩跑 22 项存档测试，EscortSaveRed 复现 Entities、Gate、Movement 和 Strategy 四项失败。这些用例使用旧通路或无 OPEN 导航图的模拟世界，默认双人配置已经指向 OPEN。为这四项明确使用 BAY 测试配置，保持拒绝混用地图的运行时检查。
- 最终模块 `c8a3ba60ffdce754ce0a879f5229567dd6ece64d987730d06e91fe0b372f9024` 的 EscortFinalChecks 通过 62 项，含全部 22 项存档测试，15 项有世界上下文警告。三项新增测试无警告。覆盖接管、视野消退、建筑记忆过期、两方向过矿和应敌。第 19 步存档，第 20 步先锋受伤，确认回防命令非空、另两名护卫的目标与序号不变，读档后与连续运行的模拟快照一致。29 项 Python 审计测试通过。
- 单机 PIE 检查四套布局和五文明，同机双端 PIE 核对倒计时、镜头、15 组岩石、137 棵树、15 处矿和 15 个初始单位。日志为 GOR-Tests/Temp 下的 EscortFinal-PIE.txt 和 EscortFinal-LAN.txt。PIE 只覆盖开局，未开展异机联机和真人试玩。

## 经济恢复和护卫调整后的完整复测

2027-01-02 · 源码 `63a79a8` · GOR-Verify · UE 5.9 · 规则 53 · 内容 3 · 普通 AI · 真人 0。**平衡初筛未通过。** 本轮同时包含富矿侦察、空位巡查、前置重建和双人护卫修正。不能把整轮差异归因于其中一项。

[逐场结果](OPEN-Q03/PostRecovery/Games.csv) · [逐席记录](OPEN-Q03/PostRecovery/Seats.csv) · [汇总](OPEN-Q03/PostRecovery/Summary.json) · [出生位](OPEN-Q03/PostRecovery/DuelMirrors.csv) · [控制席](OPEN-Q03/PostRecovery/ControllerMirrors.csv) · [超时复跑](OPEN-Q03/PostRecovery/Replays.csv) · [末步快照](OPEN-Q03/PostRecovery/Timeouts.csv)

OpenCampaign01 至 OpenCampaign16 完成 310 场、790 席，288,564 条命令，零拒单、零平局。去掉种子和运行耗时后有 290 份不同的战报。首轮超时的 5 个键本轮全部自然结束，但另有 14 个键超时，整体自然结束数从 305 降为 296。所有超时均无胜者。两种基线审计均返回 1。

| 人数 | 自然结束 / 总数 | 超时 | 自然结束步数中位数 | 落在建议时长内 |
| --- | ---: | ---: | ---: | ---: |
| 2 | 198 / 200 | 2 | 17,323 | 59 |
| 3 | 55 / 60 | 5 | 16,273 | 9 |
| 4 | 33 / 40 | 7 | 21,511 | 9 |
| 5 | 10 / 10 | 0 | 19,374.5 | 1 |

[时长建议](../superpowers/specs/2026-12-26-game-design.md)为双人 15–25 分钟，多人 20–40 分钟。135 场双人局短于 15 分钟，69 场多人局短于 20 分钟。最长自然对局为 `OPEN_3_009.2`，第 71,403 步结束。

### 换位与增补

| 文明 A / B | A 胜 | B 胜 | 超时 | 另跑种子 11 的 A 胜 / B 胜 |
| --- | ---: | ---: | ---: | ---: |
| FED / ARC | 14 | 6 | 0 | 1 / 1 |
| FED / TAI | 6 | 14 | 0 | 0 / 2 |
| FED / EMR | 7 | 13 | 0 | 2 / 0 |
| FED / NGT | 9 | 10 | 1 | 2 / 0 |
| ARC / TAI | 1 | 19 | 0 | 0 / 2 |
| ARC / EMR | 6 | 14 | 0 | 0 / 2 |
| ARC / NGT | 12 | 7 | 1 | 0 / 2 |
| TAI / EMR | 18 | 2 | 0 | 2 / 0 |
| TAI / NGT | 16 | 4 | 0 | 1 / 1 |
| EMR / NGT | 15 | 5 | 0 | 1 / 1 |

10 对文明均未通过。太虚在 80 场双人局中赢了 67 场。联邦和永夜各赢 9、10 场，仍有一场超时。100 组换位中 54 组由同一文明连胜，44 组由同一出生位连胜，2 组含超时。控制席 0、1 各连胜 22 组。出生位和控制席可能同时变化。

[种子 11 请求](OPEN-Q03/PostRecovery/Extra11/Requests.txt)覆盖 10 个双人、4 个三人、3 个四人组合。OpenCampaignExtraA 至 OpenCampaignExtraC 共 [44 场](OPEN-Q03/PostRecovery/Extra11/Games.csv)、[124 席](OPEN-Q03/PostRecovery/Extra11/Seats.csv)，零拒单。[增补审计](OPEN-Q03/PostRecovery/Extra11/Summary.json)返回 1，`OPEN_3_018.11`、`OPEN_3_022.11` 和 `OPEN_4_004.11` 超时。增补样本与上轮部分使用相同种子，独立列示，不并入 310 场。

### 超时与可复现性

- 14 场用同一模块和 `-RealmBalanceTrace` 复跑，OpenCampaignReplay 的 14 份战报除运行耗时外全部逐字段一致，席位记录相同。基线和复跑各批次的 index.json 摘要见 Replays.csv。
- [末步统计工具](ReadOpenTimeouts.py)逐批匹配日志与战报。14 场共有 28 个存活席，其中 13 席为永夜，余额为 55–572，均低于新造一辆投石车的 610。11 席没有生命值达到上限 30% 的投石车，4 席已失去 B07，1 席的 65 个单位占满二时代人口。另两席仍有健康投石车，不能用缺炮解释所有超时。
- 这 13 席共 480 名低于 30% 生命的单位停在距自家核心 12.5 米内，命令队列为空，每席 24–60 名。空队列仍允许自动防守。另一场 `OPEN_4_098.1` 由联邦与翡翠存活，联邦同类单位有 24 名。仅由末步数据无法判断缺钱和火力不足的先后关系。
- 例如 `OPEN_2_017.5` 的复跑日志每隔 12,000 步采样一次。永夜上述低血单位的数量依次为 0、9、18、26、30、36。六个采样点均有工厂，均无健康投石车。采样间是否生产过投石车仍需查生产记录。
- 护卫定向测试的 24 场、48 席和前置重建定向测试的 11 场多人局、54 席与本轮同键对照，排除构建、批次、路径和耗时后逐字段一致。
- 验证模块 SHA-256 为 `c8a3ba60ffdce754ce0a879f5229567dd6ece64d987730d06e91fe0b372f9024`，输入矩阵与首轮相同。原始日志在 GOR-Verify 的 Saved/Logs 下。尚无真人试玩反馈。

## 伤员撤退和基地拥挤

2027-01-02 · 源码 `e72be03` · 模块 `5a853b3ce485ccfab948e26c3be0338ef8635b8d86cab379c8394ea3d3bb187d` · 规则 53 · 内容 3。沿用 OPEN 的矿量、兵种数值、治疗半径和胜负规则。

[撤退测试](../../Source/GardenOfRealms/Private/Tests/AIRetreatSlotTests.cpp) · [三轮同键对照](OPEN-Q03/RetreatTrial/Comparison.csv) · [31 场战报](OPEN-Q03/RetreatTrial/Games.csv) · [98 席记录](OPEN-Q03/RetreatTrial/Seats.csv) · [超时末步](OPEN-Q03/RetreatTrial/Timeouts.csv)

单人移动命令没有队形偏移。受伤单位原先各自收到同一基地坐标。现在 OPEN 地面单位撤回核心时，先保留已抵达单位和有效在途目标的位置，避让建筑、施工、出兵口与岩石。候选点间隔至少 2.1 米，优先使用核心周围 12.5 米以内的位置。内圈拥挤时允许外围等待，腾出位置后再回填。新施工占用目标或两名伤员共用旧目标时重新分配。翡翠安全泉水、空中单位和独立调度的支援兵沿用原有行为。

### 定向复测

RetreatFinalA 至 D 覆盖上一轮超时的 14 场、首轮超时的 5 场、双人换位和长局，去重后共 31 场。10 场双人、8 场三人、11 场四人、2 场五人，共 51,363 条命令，零拒单。25 场自然结束，6 场超时。对照表的 Winner 按控制席记录，超时为 -1。

- 上轮 14 场超时中 11 场分出胜负。`OPEN_4_034.1`、`OPEN_4_094.1`、`OPEN_4_106.2` 仍超时。另有 3 场由自然结束转为超时，分别为 `OPEN_2_008.5`、`OPEN_4_004.2` 和首轮也曾超时的 `OPEN_4_010.2`。奥术与永夜种子 5 的两个出生方向中，原先超时的方向在第 49,775 步奥术胜，另一方向超时。
- 6 场超时的 12 个存活席中，6 席有 B07、没有达到 30% 生命的 U08，余额低于各自攻城单位造价。另有 2 席缺 B07，均为永夜。`OPEN_4_094.1` 的太虚弟子闭关等级未知，近家低血空队列单位为 8 至 9 名。

[修正前的采样](OPEN-Q03/RetreatTrial/PreviousRetreats.csv) · [修正后的采样](OPEN-Q03/RetreatTrial/Retreats.csv)

每 12,000 步按存活席统计联邦、永夜距核心小于 12.5 米、低于基础生命 30% 且队列为空的单位。将同席同次采样中厘米坐标完全相同的两人及以上计入重叠人次。以原 14 场为共同样本，提前结束的局仅统计实际经过的采样步。

| 阶段 | 席位快照 | 联邦重叠人次 / 符合条件人次 | 永夜重叠人次 / 符合条件人次 |
| --- | ---: | ---: | ---: |
| 上轮 14 场原键复跑 | 92 | 151 / 153 | 1,663 / 1,668 |
| 修正后相同 14 场 | 48 | 0 / 28 | 0 / 502 |
| 修正后全部 31 场，含上述 14 场 | 119 | 0 / 177 | 0 / 860 |

同一单位可能多次计入。快照不能排除两次采样之间的重叠，空队列仍可自动开火。样本按问题筛选，不能用于估算全矩阵超时率。

### 经费对照

[各席支出](OPEN-Q03/RetreatTrial/BudgetControl.csv) · [三组结局](OPEN-Q03/RetreatTrial/BudgetTrial.csv)

撤退修正前仅在验证副本加诊断，模块 `1a9dd9bdfb5a36283f3c4bdbe52e1065a01633c83c23fc5d6c034bc2566e927e`。关闭预留后，14 场、47 席除运行信息外与上一轮逐字段相符。观察二时代有空余人口、缺少可战攻城单位且未在重塑该兵种、核心 42 米内未见敌方单位、至少有 3 名可战 U03、U04 或 U06 的决策。B07 空闲但买不起 U08 时，轻兵和侦察补员在 633 次决策中合计占用 84,020 庭晶。缺 B07、已有 B06、无施工和新建命令、可用资金不足 800 时，另有 186 次合计 24,720 庭晶。统计的是计划支出，未追踪每笔订单的最终扣款。

仅预留补炮费后 4 场自然结束，同时预留工厂重建费后 5 场自然结束，后者使 `OPEN_2_018.5` 再次超时。两种预留策略均未并入正式实现。撤退复测前已移除诊断并核对模块。

### 自动化与开局验证

RetreatSlotsRed 复现原有重叠，RetreatConflictRed 在两个方向均复现施工和共用旧目标冲突。RetreatConflictGreen 四项通过。新增测试覆盖单人、8 人分批、60 人同时撤退、80 人拥挤等待及释放一个位置后的回填。RetreatCoverage 共 63 项 UE 自动化通过，其中 15 项有临时世界销毁告警。Python 审计共 39 项通过。单机 PIE 核对四套开局和五文明，同机双端 PIE 核对五席局倒计时、镜头、15 处矿、15 个初始单位和地形。撤退行为由自动化与离线对局验证。尚未执行异机联机和真人试玩。

## 撤退分散后的完整复测

2027-01-02 · 对局源码 `e72be03` · GOR-Verify · UE 5.9 · 规则 53 · 内容 3 · 普通 AI · 真人 0。**平衡初筛未通过。**

[逐场结果](OPEN-Q03/PostRetreat/Games.csv) · [逐席记录](OPEN-Q03/PostRetreat/Seats.csv) · [汇总](OPEN-Q03/PostRetreat/Summary.json) · [出生位](OPEN-Q03/PostRetreat/DuelMirrors.csv) · [控制席](OPEN-Q03/PostRetreat/ControllerMirrors.csv) · [超时复跑](OPEN-Q03/PostRetreat/Replays.csv) · [末步快照](OPEN-Q03/PostRetreat/Timeouts.csv) · [撤退采样](OPEN-Q03/PostRetreat/Retreats.csv)

OpenRetreat01 至 16 共 310 场、790 席，326,519 条命令，零拒单、零平局。297 场自然结束，13 场超时。上轮的 14 场超时中 11 场已分胜负，另有 10 场从自然结束变为超时。其中 `OPEN_4_010.2` 在首轮也曾超时。排除种子和运行耗时后有 290 份不同战报。两项基线审计均返回 1。

| 人数 | 自然结束 / 总数 | 超时 | 自然结束步数中位数 | 落在建议时长内 |
| --- | ---: | ---: | ---: | ---: |
| 2 | 199 / 200 | 1 | 17,300 | 57 |
| 3 | 56 / 60 | 4 | 21,651.5 | 19 |
| 4 | 32 / 40 | 8 | 24,435 | 9 |
| 5 | 10 / 10 | 0 | 17,019.5 | 3 |

137 场双人局短于 15 分钟，52 场多人局短于 20 分钟。最长自然对局为 `OPEN_4_073.1`，第 68,372 步结束。

### 文明对阵和换位

| 文明 A / B | A 胜 | B 胜 | 超时 | 另跑种子 11 的 A 胜 / B 胜 |
| --- | ---: | ---: | ---: | ---: |
| FED / ARC | 17 | 3 | 0 | 1 / 1 |
| FED / TAI | 2 | 18 | 0 | 0 / 2 |
| FED / EMR | 6 | 14 | 0 | 1 / 1 |
| FED / NGT | 7 | 13 | 0 | 2 / 0 |
| ARC / TAI | 1 | 19 | 0 | 0 / 2 |
| ARC / EMR | 7 | 13 | 0 | 0 / 2 |
| ARC / NGT | 10 | 9 | 1 | 0 / 2 |
| TAI / EMR | 18 | 2 | 0 | 2 / 0 |
| TAI / NGT | 19 | 1 | 0 | 2 / 0 |
| EMR / NGT | 18 | 2 | 0 | 1 / 1 |

10 对文明均未通过，奥术与永夜各胜 10 场和 9 场，但有 1 场超时。太虚在 80 场双人局中赢了 74 场。100 组换位中 75 组由同一文明连胜，24 组由同一出生位连胜，1 组含超时。控制席 0 和 1 分别连胜 7 和 17 组。以上数据不能单独区分文明、位置和控制席的影响。

[增补请求](OPEN-Q03/PostRetreat/Extra11/Requests.txt)覆盖 10 个双人、4 个三人和 4 个四人组合。OpenRetreatExtraA 至 C 的 [48 场](OPEN-Q03/PostRetreat/Extra11/Games.csv)、[140 席](OPEN-Q03/PostRetreat/Extra11/Seats.csv)单独计数，未并入初筛。55,704 条命令无拒单。42 场自然结束，2 场三人局和 4 场四人局超时。[增补审计](OPEN-Q03/PostRetreat/Extra11/Summary.json)返回 1。

### 超时复查和重复性

- 上述定向复测的 31 场和 98 席与完整矩阵的同键战报对照，排除批次、日志路径和运行耗时后全部相符。OpenRetreatReplayA 至 D 用相同模块加 `-RealmBalanceTrace` 复跑 13 场超时，除耗时外所有战报字段和末步快照均相符。
- 13 场均余两席。26 个存活席中，15 席有 B07，但没有生命达到上限 30% 的 U08，余额也低于各自 U08 的造价。4 席缺 B07，均为永夜。另有 7 席仍有可战 U08，包括 `OPEN_4_091.1` 的联邦与永夜双方。末步余额没有扣除待支付的建设和生产费用，无法推断全局缺钱时长。
- 复跑每 12,000 步采样，联邦 36 份、永夜 66 份席位快照。沿用上节低血、近家、空队列的口径，联邦 457 人次和永夜 1,211 人次均无同席同刻厘米坐标重合。该结果只覆盖采样时刻。
- 验证模块与定向复测相同，SHA-256 为 `5a853b3ce485ccfab948e26c3be0338ef8635b8d86cab379c8394ea3d3bb187d`。矩阵 SHA-256 与首轮相同。原始报告位于 GOR-Verify 的 Saved 目录，日志在 Saved/Logs。未开展真人试玩。

## 补炮经费和玄天剑炮伤害对照

2027-01-02 · 以撤退分散后的版本为对照 · [试验方法和逐席记录](OPEN-Q03/RetreatDiagnostics/README.md)。两项干预只在验证副本中启用。50 场、140 席均按原局号对比，未计入正式矩阵。

- 复跑全部 13 场超时。预留补炮费后，首次缺钱后出厂的攻城单位从 67 个增至 101 个，其中命中过核心的从 3 个增至 4 个。3 场分出胜负，其中 2 场没有任何补炮命中核心。仍有 10 场超时，保留原补员策略。
- 太虚与奥术换位对局各 4 场。把玄天剑炮对核心的基础伤害从 207 降到 185，太虚仍胜 7 场。改为对所有目标降低后，太虚胜 6 场。三组太虚攻城单位命中核心次数均高于奥术。下一步分开核查首轮护卫交战和攻城单位抵达时间，正式单位数据保持不变。

## 伤员到家后停止追击

2027-01-02 · OPEN · 规则 53 · 内容 3 · 普通 AI · [17 场定向记录](OPEN-Q03/HomeStop/Samples.csv)。

`OPEN_4_002.11` 第 12,000 步，席 0 的 128 号外门剑修剩 16/155 生命，距核心约 12.14 米。旧命令仍在追击刚离开 12 米射程的 100 号敌人。原版到家后不再下令，队列一直未清空，无法进入灵药修士的选人范围。

- OPEN 低于 30% 生命的战斗单位和侦察兵，抵达核心内圈或安全泉水后结束追击、进攻移动和离开休整区的旧移动。空队列仍可原地还击。保留有效回撤，地面单位避让出兵口和已有预定位置，空军不使用地面外圈。锁定齐射、架炮及闭关状态不派移动或停止指令。
- OpenHomeRed 在旧逻辑复现 6 条规划断言和 3 条接管治疗断言失败。OpenHomeSlotRed 增加两个方向的占位和出兵口冲突。OpenHomeEdgeRed 另复现空军、齐射、架炮和泉边工坊 4 条失败。最终 8 项定向测试通过。接管测试在离线世界经真实命令路由下达进攻移动，第 10 步决策清队列，第 20 步决策灵药恢复到 155，进入冷却，无拒单。
- 单跑 `-RealmBalanceExtra=OPEN_4_002.11` 加 `-RealmBalanceTrace`，四个出生方向共 8,901 条命令，零拒单。原席第 12,000 步的 20 条实体记录仅 128 号的队首变为空，位置和生命不变。此局仍超时。治疗结果来自独立接管测试。
- 复跑上一版全部 13 场超时，33,681 条命令，零拒单。`OPEN_3_021.2` 和 `OPEN_4_010.2` 分别由永夜和太虚获胜，其余 11 场超时。联邦与永夜 93 个席位快照合计 1,538 个近家低血空队列人次，无同席同刻坐标重叠。样本按上轮超时筛选，不能用于估算全矩阵超时率。
- OpenHomeFinalCoverage 66 项 UE 自动化通过，16 项有临时世界销毁告警。Python 审计 39 项通过。单机 PIE 核对四套布局与五文明，同机双端 PIE 核对五席开局倒计时、镜头、15 处矿、15 个初始单位和地形。未执行异机或真人测试。验证模块 SHA-256 为 `4c18d74718822af99a2eefb02b61273dd57f2908fc49e0aca6723012fb1d2f4b`。

## 复现

在工程根目录加载测试环境，按 AGENTS.md 编译验证副本。下例使用未占用的输出目录。若分批采集，给每批独立的名称，用加号连接该批的完整键，例如 `OPEN_2_001.1+OPEN_2_005.1`。审计时在 `$reports` 中传入同一构建的全部报告目录，核实二进制和矩阵一致。不同构建的战报不得合计。

```powershell
. D:\dev\GOR-Tests\Use-GardenTestEnvironment.ps1
$saved = 'D:\dev\GOR-Verify\Saved'
$engine = 'D:\Epic Games\UE_5.9\Engine'
$run = 'OpenBaselineAll'
$build = 'UE59-OPEN-' + (Get-FileHash 'D:\dev\GOR-Verify\Binaries\Win64\UnrealEditor-GardenOfRealms.dll').Hash.Substring(0,8).ToLowerInvariant()
& "$engine\Binaries\Win64\UnrealEditor-Cmd.exe" $GardenTestProject `
  -ModelContextProtocolPort=8123 -unattended -nosplash -nosound -nop4 -NoLiveCoding -NullRHI `
  "-abslog=$saved\Logs\$run.log" "-ReportExportPath=$saved\$run" `
  '-ExecCmds=Automation RunTests GardenOfRealms.RealmBalance.Schedule' '-TestExit=Automation Test Queue Empty' `
  '-RealmBalanceRuns=all'
$reports = @("$saved\$run")
python -B -m unittest discover -s Docs/Verification -p 'Test*Balance.py' -v
python -B -m unittest discover -s Docs/Verification -p 'TestReadOpen*.py' -v
python -B Docs/Verification/ReadOpenTimeouts.py @reports --out "$env:TEMP\$run-Timeouts.csv"
python -B Docs/Verification/CheckBalance.py @reports --build $build --out "$env:TEMP\$run-Audit"
python -B Docs/Verification/ReviewOpenBalance.py @reports --seed 11 --out "$env:TEMP\$run-Review"
```

[战报审计](CheckBalance.py)检查结算、收支、生产、科技、伤亡、命中和席位。每场用 Run 关联 Games.csv 和 Seats.csv，按 Seat 查获胜控制席，按 Spawn 查出生位置。OPEN 没有潮路，相关计数必须为零。

[超时快照](ReadOpenTimeouts.py)支持基线与原键复跑。脚本读取报告目录旁 Logs 下的同名日志，核对整批战报后，只输出超时局的存活席。限二时代且仅研究过 T01、T02 中的零至两项。人口不含生产预留。距离取日志中的整厘米坐标，基础血量以 Units.csv 为准。输出文件必须尚不存在。

若闭关等级缺失会改变判定，默认拒绝导出。显式加 `--wounded-bounds` 可改为分别输出确定人数下限与可能人数上限，其余检查保持不变。[分组统计](ReadOpenRetreats.py)使用带 `-RealmBalanceTrace` 的普通场次或原键复跑报告。将下例中的 `$reports` 设为对应报告目录列表。

```powershell
python -B Docs/Verification/ReadOpenTimeouts.py @reports --wounded-bounds --out "$env:TEMP\$run-Bounds.csv"
python -B Docs/Verification/ReadOpenRetreats.py @reports --out "$env:TEMP\$run-Retreats.csv"
```

[换位复核](ReviewOpenBalance.py)输出 ControllerMirrors.csv。A、B 按矩阵文明顺序，AB 表示 A 在出生位 0，BA 表示 B 在出生位 0。两场都分出胜负才记录同一文明连胜或同一出生位连胜。Controller 单独记录控制席是否连胜，Split 表示两席各胜一场。NoCoreHitA 和 NoCoreHitB 分别统计该文明在两场中没有命中敌方核心的场数。缺场、超时或平局时这些列保留为短横线。换位结果只能帮助定位异常，不能单独证明成因。

两种审计在基线不完整、出现超时或胜率异常时返回 1 并保留结果。复核脚本只在收到全部 310 场后输出需要增补的参数。每个异常组合只列一个键，UE 自动补齐同组各出生方向。另开批次用该参数替换 `-RealmBalanceRuns`，同时加 `-RealmBalanceTrace`。将相同的加号分隔键串作为 `CheckBalance.py --extra` 的参数，给增补结果指定新的报告和输出目录。原键复跑单独使用 `-RealmBalanceRuns` 与跟踪参数。
