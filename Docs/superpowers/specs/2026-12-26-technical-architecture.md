# UE 5.9 技术架构与数据边界

[总纲](2026-12-26-game-design.md) · [源码阅读入口](../../RTS-Prototype.md) · [开发总计划](../plans/2026-12-26-development-master.md)

## 当前基础与目标

现有 `GardenOfRealms.uproject` 声明一个运行时模块。保留 `Source/GardenOfRealms/` 及现有游戏、编辑器目标。现有依赖为 Core、CoreUObject、Engine、InputCore 和 EnhancedInput。下列接口、资产和依赖均为拟建内容。编辑器插件存在不代表游戏逻辑已经实现。

以 Win64 键鼠、本地单机和局域网监听服务器为首发环境。C++ 处理规则、命令、视野与结算。UMG 和蓝图负责输入、界面及表现。Niagara 承载粒子效果，数据资产持有可调参数。使用服务器裁决和按观察者同步，避免在五台电脑独立运行决定胜负的模拟。

## 类型与职责

| 类型或目录 | 约定与职责 |
|---|---|
| `Core/RealmTypes.h` | `FRealmSeat` 使用 uint8 SeatId、FName CivilizationId、uint8 SpawnIndex、ERealmControllerKind、bool bReady。席位和出生索引均从 0 起，席位不以客户端连接编号代替 |
| `FRealmMatchConfig` | MapId、LayoutId、Seats、Seed、RulesVersion、ContentRevision。冻结后的配置贯穿房间、战场、存档、测试 |
| `ARealmGameMode` | 权威端开局、AI、有效命令与胜负。每方一个不可重建核心。按剩余席位结算 |
| `ARealmGameState` | 已公开的席位、存活、服务器步数、界潮、结束结果。禁止发布不可见敌军位置、余额和研发进度 |
| `ARealmPlayerState` | 连接与 SeatId 的绑定、公共身份和准备状态。经济、队列与迷雾归席位权威状态，断线仍能交给 AI |
| `ARealmPlayerController` | 提交本地玩家命令、私有快照与返回原因。摄像机、选择框和控制组只在本地运行 |
| `FRealmOrder` | Sequence、Kind、UnitIds、TargetEntityId、目标位置与 RoadLayer、DefinitionId、bAppend。客户端不能声明任意发令者 |
| `ARealmUnit`、`ARealmBuilding` | 权威实体持有稳定的 uint32 EntityId 与 OwnerSeat。模型表现独立。死亡后 ID 在同局内不再复用 |
| `URealmEconomyComponent`、`URealmProductionComponent` | 分别管理席位余额及交易、设施队列和库存。每项订单有唯一事务编号 |
| `URealmCombatComponent`、`URealmCivilizationComponent` | 武器、技能、蓄力、冷却和文明专属状态。表现动画不直接扣血 |
| `URealmNavigationSubsystem` | 战略道路图、路层、闸口权限、NavMesh 局部路径、队形终点分配、避让 |
| `URealmFogOfWarSubsystem` | 每席位维护未探索、曾探索、当前可见，另存当前探隐区。按席位产生视图 |
| `URealmAIStrategyComponent` | 读同一席位的视野、已知情报与公共潮期，复用权威命令入口 |
| `IRealmSessionService` | 创建、查找、加入、退出、销毁会话。回调返回成功结果或人类可读原因 |
| `URealmSaveGame` | 仅存单机规则快照及版本，恢复不依赖已被释放的 Actor 指针 |

**公共结构只定义一次。** 规则类型、命令和数据定义放入 Public 下对应目录，状态实现放在 Private。计划中的 `X/Y` 约定为 `Public/X/Y.h` 和 `Private/X/Y.cpp`。自动化文件使用 `Private/Tests/`。第三方服务与测试驱动不进入 Shipping 的核心依赖。

## 从鼠标到屏幕

1. 控制器将选中的实体稳定排序，生成意图和递增序号。客户端立即展示目的地、路径预览和回执状态。
2. 权威端从连接恢复席位，AI 从自己的席位进入相同入口。按席位和序号去重，校验对局阶段、所有权、可见性、范围、科技、资源和通路。无权命令不产生费用或额外情报。
3. 初始按 20 Hz 模拟，渲染执行插值。每步先冻结可接受意图，处理通路变化、移动、采集、支付与生产，然后汇总攻击、技能与在途伤害，统一处理死亡、淘汰、胜负，最后更新视野与同步。冷却、定时、存档按模拟步计算。
4. 同一步内已确认的伤害全部结算，先前被淘汰的席位不能再产生攻击。终局后拒绝新命令。每个实体只允许一次死亡及一次魂灯生成。
5. 客户端只收到公开事件、己方私有信息和当前可观察实体的更新。离开视野立刻停止位置更新并清理活动标记，已探索的建筑保留带时间戳的旧影。预览、音效、小地图和粒子均使用相同可见性。房主渲染也用席位视图。

## 数据、地图与性能

- 启用 UMG、Slate、SlateCore、NavigationSystem、AIModule、Niagara、OnlineSubsystem、OnlineSubsystemUtils 的阶段写在对应计划。启用 OnlineSubsystemNull 插件并仅配置 LAN。本地 Android 文件服务器凭据、MCP 配置、缓存和打包产物不进入版本库。
- CSV 作为策划输入，后续离线校验 ID、引用、数值和科技依赖图，将效果文案映射到受测试的规则标识及参数。禁止根据中文描述在运行时解析游戏逻辑。导入失败不覆盖上一份有效资产。所有客户端要求同一规则版本和内容修订。
- `Content/Civilizations/{Federation,Arcane,Taixu,Emerald,EternalNight}` 维护各方单位与建筑。`Maps`、`Environment`、`Materials`、`Animations`、`Effects`、`Audio`、`UI`、`Data` 分别维护共用内容。移动资产通过编辑器完成。
- 以大区路网做远距离选路，局部 NavMesh 和避让解决通行，队形为每个实体分配独立终点。关闭闸口只更新受影响的待行路径，桥面与桥下保留层号。按体型、航行类型分别验证。
- 依次测试 20、60、120、200、400 单位，记录帧时间、AI、导航队列、动画、网络流量和可见实体数量。先做分批重算和动画分级。若代表场景的模拟持续超过 50 毫秒/步，用 Insights 定位后再评估 MassEntity 或专用批量更新，保留外部命令和状态接口。

## 联机与本地存档的取舍

监听服务器使用本机安装的 OnlineSubsystemNull。房主串行处理选文明、换位、准备、锁定、过图与离线接管。广播发现失败时可输入局域网地址加入，双方版本必须一致。准备后加载失败返回房间并清零准备。房主退出触发中止。首发不包含专用服务器、互联网好友、匹配、Steam、EOS 或房主迁移。后续可更换服务实现，房间唯一性和对局模拟继续留在权威端。

单机快照记录版本、地图与布局、种子和随机流、时间、席位、实体、库存、科技、队列付款与人口预留、AI 目标、视野、文明机制、在途事件和闸口内名单。先验证完整性，再恢复实体、引用与队列，最后重建路径和界面。写入临时副本后验证，通过才替换目标。读取失败不破坏当前对局和原档。

## 外部源码和工具边界

参考目录为 `D:/dev/CnC_Sources`。现有[工程索引](../../RTS-Prototype.md#源码阅读索引)保留仓库版本、函数和行号。每次研究记录可观察行为、边界输入、预期输出和原创 UE 测试，再独立实现。不得将参考源码、游戏素材、地图、受保护音乐和商标直接复制、逐行翻译、链接或打包进本工程。

| 参考工程 | 关注点 | 本项目检验 |
|---|---|---|
| OpenRA | 命令、采集、视野、生产与 AI | 重复命令、雾中目标、矿点耗尽 |
| Generals Zero Hour | 集群、桥梁、施工 | 大小体型、路层和出口 |
| Red Alert | 电力与基地管理 | 电站损失不阻断基础运作 |
| Vanilla-Conquer | 工厂、退款与战斗 | 单笔取消、伤害倍率 |
| Tiberian Dawn | 生产类型 | 独立设施队列 |
| Remastered Collection | 侧栏交互 | UI 只发请求 |
| OpenSAGE | 桥梁结构 | 视觉与通行拆分 |
| xna-cncnet-client | 房间配置 | 开局冻结唯一席位 |
| Renegade | 车辆表现 | 近景履带与底盘动画 |

发行前复核适用许可及来源记录。可查阅 [Epic EULA 第 6(c) 节](https://www.unrealengine.com/eula/unreal)、[EA 红警源码许可](https://github.com/electronicarts/CnC_Red_Alert/blob/main/LICENSE.md)、[UE 网络概览](https://dev.epicgames.com/documentation/en-us/unreal-engine/networking-overview-for-unreal-engine)、[会话接口](https://dev.epicgames.com/documentation/unreal-engine/online-subsystem-session-interface-in-unreal-engine)和 [Gauntlet](https://dev.epicgames.com/documentation/unreal-engine/gauntlet-automation-framework-overview-in-unreal-engine)。
