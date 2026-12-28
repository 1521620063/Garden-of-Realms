# 局域网对战与唯一文明选择 Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**目标**　允许 2、3、4、5 个席位自由混战，真人与 AI 不重复选文明，房主被淘汰后仍能承载对局。

**架构**　监听服务器裁决配置、操作与结算。会话发现与对战规则解耦，连接只控制一个席位，断线不删除战场席位。

**技术栈**　UE OnlineSubsystem、OnlineSubsystemUtils、OnlineSubsystemNull、UMG、Automation、独立 Win64 进程。

**设计依据**　[游戏总纲](../specs/2026-12-26-game-design.md) · [技术架构](../specs/2026-12-26-technical-architecture.md) · [文档索引](../../README.md) · [总计划](2026-12-26-development-master.md)

## 全局约束

- UE 5.9、Win64、简体中文、单一 GardenOfRealms 运行时模块。遵循 本地 `AGENTS.md` 的目录、构建和测试规范。
- 2–5 席自由混战，真人与 AI 共享五个唯一文明名额。每方一座不可重建的固定核心。界潮只改变通路。
- 所有任务均为后续实施计划。路径相对项目根目录，`模块` 指 `Source/GardenOfRealms/`。代码任务使用该模块下的 Public 和 Private。蓝图、地图与模型用编辑器创建和移动。
- 每个任务先增加测试或验收场景，编译 Development Editor 后验证未满足行为，再实现并复测。下列断言为测试意图示例，变量由同任务夹具构造。编辑器控制台按用例全名运行，出现 0 条用例、编译失败或缺少证据不能记为通过。多人变更另查 PIE 两端。
- 阶段完成时记录环境、修订、结果与问题。提交前只暂存本任务内容，检查 `git diff --cached`。本地令牌、编辑器缓存和代理设置排除在外。

## 重点复核

- L01　广播没有结果、加入不兼容版本或创建失败后不能重试。
- L02　真人和 AI 在同一房间获得相同文明，失败后旧选择丢失。
- L03　交换期间一方离开仍执行旧申请，造成重复或丢失。
- L04　房主用旧快照开局或掉线后锁在加载页面。
- L05　控制其他席位或敌人退出迷雾后仍收到位置。

---

## 状态流与准备规则

P3 先用白鹭湾的四套内部布局验证全人数链路。M01 提供双人和五人场，L04 在同一灰盒按地图设计补三人、四人出生与矿点配置。P4、P5 正式资源和地图到位后，按 Q02 与 Q04 重跑，临时场景不能作为正式地图的放行证据。

`空闲 → 搜索或创建 → 房间 → 配置锁定 → 加载 → 对战 → 结算 → 房间`。加载阶段建议超时 60 秒，失败时解除锁定，清零准备，保留仍在线的玩家。开局后不补新真人。退出会话后清理回调和会话句柄，允许重新建房。

**选择示例**　假设前四席为 FED、ARC、TAI、EMR，末席随机只能获得 NGT。若两人请求同一空闲文明，首个成功后房间修订递增，第二个收到占用提示和最新快照。交换申请绑定双方席位、当前文明和修订，超时 20 秒、任意一方离开、更换配置或拒绝均不改变原选择。

### L01　创建和发现房间

**依赖**　R10

**目标文件**　`模块/Public/Network/RealmSessionService.h` 与 `模块/Private/Network/RealmSessionService.cpp`、`模块/Public/Network/RealmLanSessionService.h` 与 `模块/Private/Network/RealmLanSessionService.cpp`、`Source/GardenOfRealms/GardenOfRealms.Build.cs`、`GardenOfRealms.uproject`、`Config/DefaultEngine.ini`

**验收入口**　`Source/GardenOfRealms/Private/Tests/SessionTests.cpp` 中的 `GardenOfRealms.Session.DiscoveryAndRetry`

**接口**　`IRealmSessionService` 提供 `void Host(int32 MaxSeats)`、`void Find()`、`void Join(const FString& Address)`、`void Leave()`。完成时以 `FRealmSessionResult` 回调。

- [ ] 1. 设置测试场景。两台同网段设备、一间五席房和一次故意版本不匹配。关键断言为 `TestTrue(TEXT("Retry"), bJoinedAfterRetry && !bJoinedIncompatible)`。
- [x] 2. 运行 `Automation RunTests GardenOfRealms.Session.DiscoveryAndRetry`，确认用例已注册，在实现前复现风险。广播没有结果、加入不兼容版本或创建失败后不能重试。
- [x] 3. 启用 LAN 会话插件和依赖，使用局域网发现、地址直连、版本校验、取消与销毁回调。失败返回原因。
- [ ] 4. 重建后再运行 `Automation RunTests GardenOfRealms.Session.DiscoveryAndRetry`，确认用例通过并核对以下结果。未登录外部平台时仍能搜索、直连和退出，再次建房仅出现一个有效条目。
- [x] 5. 留存输入、预期和实际结果。复核本次差异后按任务提交，建议主题为 `Add LAN session discovery and retry`。

### L02　抢选、随机与席位释放

**依赖**　L01、G03

**目标文件**　`模块/Public/Network/RealmLobbyState.h` 与 `模块/Private/Network/RealmLobbyState.cpp`、`Content/UI/WBP_Lobby`

**验收入口**　`Source/GardenOfRealms/Private/Tests/LobbyTests.cpp` 中的 `GardenOfRealms.Lobby.ChooseUniqueCivilization`

**接口**　`ERealmLobbyResult FRealmLobbyState::TryChoose(uint8 SeatId, FName CivilizationId, uint32 Revision)`。

- [x] 1. 设置测试场景。两名真人同一修订抢选 FED，另设四个已占文明且末席为随机 AI。关键断言为 `TestTrue(TEXT("Unique"), Accepted == 1 && UniqueCount == SeatCount)`。
- [x] 2. 运行 `Automation RunTests GardenOfRealms.Lobby.ChooseUniqueCivilization`，确认用例已注册，在实现前复现风险。真人和 AI 在同一房间获得相同文明，失败后旧选择丢失。
- [x] 3. 仅房主串行处理请求。先判断占用、修订和权限，成功后统一替换并广播。随机从剩余集合抽取，离房或转为空位释放旧文明。
- [x] 4. 重建后再运行 `Automation RunTests GardenOfRealms.Lobby.ChooseUniqueCivilization`，确认用例通过并核对以下结果。2–5 席都不重复，满五席必为五文明，客户端能看到占用人和失败原因。
- [x] 5. 留存输入、预期和实际结果。复核本次差异后按任务提交，建议主题为 `Reserve unique civilizations for all seats`。

### L03　满房原子交换

**依赖**　L02

**目标文件**　`模块/Public/Network/RealmLobbyState.h` 与 `模块/Private/Network/RealmLobbyState.cpp`、`Content/UI/WBP_SwapRequest`

**验收入口**　`Source/GardenOfRealms/Private/Tests/LobbyTests.cpp` 中的 `GardenOfRealms.Lobby.SwapAtCapacity`

**接口**　`ERealmLobbyResult FRealmLobbyState::ConfirmSwap(uint32 RequestId, uint8 ResponderId, uint32 Revision)`。

- [x] 1. 设置测试场景。满房两名真人互换、AI 由房主代确认、拒绝、超时、离房和重放确认。关键断言为 `TestTrue(TEXT("Atomic"), UniqueCount == 5 && ChangedSeats == 2)`。
- [x] 2. 运行 `Automation RunTests GardenOfRealms.Lobby.SwapAtCapacity`，确认用例已注册，在实现前复现风险。交换期间一方离开仍执行旧申请，造成重复或丢失。
- [x] 3. 申请时保留原选择，确认时再核对双方、文明、过期时间、修订及未锁局。成功一次替换两席，清除真人准备。失败不部分写入。
- [x] 4. 重建后再运行 `Automation RunTests GardenOfRealms.Lobby.SwapAtCapacity`，确认用例通过并核对以下结果。取消流程未换位，交换成功时所有客户端只看到完整新旧两种快照。
- [x] 5. 留存输入、预期和实际结果。复核本次差异后按任务提交，建议主题为 `Swap civilizations atomically`。

### L04　房间准备与跨图加载

**依赖**　L02、L03

**目标文件**　`模块/Public/Network/RealmLobbyState.h` 与 `模块/Private/Network/RealmLobbyState.cpp`、`模块/Public/Network/RealmTravelCoordinator.h` 与 `模块/Private/Network/RealmTravelCoordinator.cpp`、`模块/Public/Core/RealmGameMode.h` 与 `模块/Private/Core/RealmGameMode.cpp`、`Content/Data/Maps/DA_BAY_3`、`Content/Data/Maps/DA_BAY_4`

**验收入口**　`Source/GardenOfRealms/Private/Tests/LobbyTests.cpp` 中的 `GardenOfRealms.Lobby.FreezeMatch`

**接口**　`bool FRealmLobbyState::Freeze(FRealmMatchConfig& OutConfig)`。

- [x] 1. 设置测试场景。未准备、空席、缺失地图、内容版本失配和加载超时。关键断言为 `TestFalse(TEXT("Unready"), Lobby.Freeze(Config))`。
- [x] 2. 运行 `Automation RunTests GardenOfRealms.Lobby.FreezeMatch`，确认用例已注册，在实现前复现风险。房主用旧快照开局或掉线后锁在加载页面。
- [x] 3. 按地图设计准备白鹭湾的三席、四席内部测试布局。要求所有启用席位有效，至少一名真人，AI 视作就绪，所有真人准备。改配置清准备，封存种子与出生，加载收到全部确认后倒计时 3 秒。失败回房。
- [x] 4. 重建后再运行 `Automation RunTests GardenOfRealms.Lobby.FreezeMatch`，确认用例通过并核对以下结果。不同人数选取正确布局，锁定后改选或迟到连接被拒绝。
- [x] 5. 留存输入、预期和实际结果。复核本次差异后按任务提交，建议主题为 `Freeze validated lobby configuration`。

### L05　私有状态与命令校验

**依赖**　L04、R08

**目标文件**　`模块/Public/Commands/RealmPlayerController.h` 与 `模块/Private/Commands/RealmPlayerController.cpp`、`模块/Public/Network/RealmSeatView.h` 与 `模块/Private/Network/RealmSeatView.cpp`、`模块/Public/Core/RealmGameState.h` 与 `模块/Private/Core/RealmGameState.cpp`

**验收入口**　`Source/GardenOfRealms/Private/Tests/NetworkTests.cpp` 中的 `GardenOfRealms.Network.SeatVisibility`

**接口**　`void ARealmPlayerController::ServerSubmitOrder(const FRealmOrder& Order)`、`FRealmSeatView BuildSeatView(uint8 SeatId) const`。

- [x] 1. 设置测试场景。两个 PIE 玩家、一辆进入再离开视野的侦察车，另一个客户端提交同序号越权指令。关键断言为 `TestFalse(TEXT("Private"), View.ContainsHiddenLiveState())`。
- [x] 2. 运行 `Automation RunTests GardenOfRealms.Network.SeatVisibility`，确认用例已注册，在实现前复现风险。控制其他席位或敌人退出迷雾后仍收到位置。
- [x] 3. 按连接解析席位并进入 R03，分开公共战况、拥有者队列、按视野可见实体。清除脱离视野的实时更新和预览，房主本地也使用同一展示过滤。
- [x] 4. 重建后再运行 `Automation RunTests GardenOfRealms.Network.SeatVisibility`，确认用例通过并核对以下结果。两端截图与同步日志一致，位置、私有余额、科技及生产不泄露。
- [x] 5. 留存输入、预期和实际结果。复核本次差异后按任务提交，建议主题为 `Replicate seat-specific battle views`。

### L06　掉线、投降与房主出局

**依赖**　L05、A01

**目标文件**　`模块/Public/Core/RealmGameMode.h` 与 `模块/Private/Core/RealmGameMode.cpp`、`模块/Public/Core/RealmPlayerState.h` 与 `模块/Private/Core/RealmPlayerState.cpp`、`模块/Public/AI/RealmAIStrategyComponent.h` 与 `模块/Private/AI/RealmAIStrategyComponent.cpp`

**验收入口**　`Source/GardenOfRealms/Private/Tests/NetworkTests.cpp` 中的 `GardenOfRealms.Network.DisconnectTakeover`

**接口**　`void ARealmGameMode::Logout(AController* Exiting)`，保留权威席位并检查当前阶段与存活。

- [x] 1. 设置测试场景。五席中房主先出局，活跃客户端掉线，已出局客户端掉线，主动投降。关键断言为 `TestTrue(TEXT("SurviveHostLoss"), bSessionLive && NewAISeats == 1)`。
- [x] 2. 运行 `Automation RunTests GardenOfRealms.Network.DisconnectTakeover`，确认用例已注册，在实现前复现风险。房主核心被毁导致其他人被踢出，或已淘汰席位被 AI 复活。
- [x] 3. 房主失去指挥权但进程继续。存活非房主掉线时保留视野、队列和资源并切换 AI。主动投降走淘汰。房主关闭时广播中止，非正常断线由客户端提示。
- [x] 4. 重建后再运行 `Automation RunTests GardenOfRealms.Network.DisconnectTakeover`，确认用例通过并核对以下结果。剩余玩家能正常结算，中止不产生胜者，重复 Logout 不创建第二名 AI。
- [x] 5. 留存输入、预期和实际结果。复核本次差异后按任务提交，建议主题为 `Preserve match seats during disconnects`。

### L07　回房与连接回归

**依赖**　L06

**目标文件**　`模块/Public/Network/RealmTravelCoordinator.h` 与 `模块/Private/Network/RealmTravelCoordinator.cpp`、`模块/Public/Network/RealmLanSessionService.h` 与 `模块/Private/Network/RealmLanSessionService.cpp`、`Content/UI/WBP_Result`

**验收入口**　`Source/GardenOfRealms/Private/Tests/SessionTests.cpp` 中的 `GardenOfRealms.Session.TwentyRematches`

**接口**　`void URealmTravelCoordinator::ReturnToLobby()`，结算后保留有效连接及文明意向。

- [x] 1. 设置测试场景。2–5 席独立进程、100 毫秒延迟、2% 丢包与 20 次回房重开。关键断言为 `TestTrue(TEXT("Reset"), RoundCount == 20 && StaleOrders == 0)`。
- [x] 2. 运行 `Automation RunTests GardenOfRealms.Session.TwentyRematches`，确认用例已注册，在实现前复现风险。反复回房残留旧资源、迟到回调或错误准备状态。
- [x] 3. 清理旧地图、随机流、事务、AI、缓存和准备状态。重建房间后再从服务器快照绑定 UI，按对局编号丢弃旧回调。
- [x] 4. 重建后再运行 `Automation RunTests GardenOfRealms.Session.TwentyRematches`，确认用例通过并核对以下结果。连续重开无席位污染，击毁核心后各端显示相同结果，主机丢失能返回主菜单。
- [x] 5. 留存输入、预期和实际结果。复核本次差异后按任务提交，建议主题为 `Reset LAN state between matches`。

## 联机交付证据

对 2–5 席共 14 种真人数量组合分别核对可选文明、AI 补位、相邻席位和最后存活者。单真人使用单机，至少两名真人另做局域网。两名 PIE 不替代独立多进程和真实五设备测试。按 [Q04](2026-12-26-testing-release.md) 留存客户端视野、主机日志及每次失败的房间修订。
