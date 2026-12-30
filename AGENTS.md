# Repository Guidelines

## 《万象之庭》项目入口

从[文档索引](Docs/README.md)查找当前任务对应的设定、数据和验收步骤。按[开发总计划](Docs/superpowers/plans/2026-12-26-development-master.md)的阶段依赖推进。任务通过验收并留存结果后再勾选。

- **世界观**以[原稿正文及附卷一](GardenOfRealms-Lore.md)为准。卷二记载五个故乡，卷三讲述九拱桥之战，[大事年表](GardenOfRealms-Lore.md#大事年表)从 2177 年大交汇开始。会战发生在 2184 年之后。八章故事用于百科、地图介绍和场景叙事。
- **对局规则**以[游戏设计总纲](Docs/superpowers/specs/2026-12-26-game-design.md)为准。原稿附卷二和早期原型提案保留为历史资料。首发只有一种独立会战，单机或局域网下 2–5 席同图自由混战。真人与 AI 共用文明名额，每种文明每局最多一席。
- **战场与胜负**见[地图与界潮](Docs/superpowers/specs/2026-12-26-maps.md)。唯一会战地图为白鹭湾前哨 `BAY`，按 2、3、4、5 人使用四套布局。界潮只改变通路。每席有一座不可重建的固定核心，最后存活方获胜。若最后几座核心在同一模拟步全部被毁，该步出局者平局。
- **文明与标识**见[五大文明](Docs/superpowers/specs/2026-12-26-civilizations.md)。曙光联邦 `FED`、奥术议会 `ARC`、太虚仙盟 `TAI`、翡翠王庭 `EMR`、永夜帝国 `NGT`。跨表引用使用稳定 ID，例如 `FED_U01`。

## 按任务查资料

| 任务 | 设计依据与工作文件 |
|---|---|
| 兵种、建筑、科技与技能 | 依据[数据字典](Docs/superpowers/specs/2026-12-26-units-buildings.md)维护 [Units](Docs/Data/Units.csv)、[Buildings](Docs/Data/Buildings.csv)、[Technologies](Docs/Data/Technologies.csv) 和 [Abilities](Docs/Data/Abilities.csv)。CSV 用 UTF-8，距离以米计，导入 UE 时换算为厘米。调参时同步设定和验收用例。 |
| 命令、AI、联机与迷雾 | 遵循[技术架构](Docs/superpowers/specs/2026-12-26-technical-architecture.md)。玩家与 AI 经过同一命令校验，监听服务器裁决，按席位视野同步。C++ 处理规则与结算，UMG、蓝图和 Niagara 负责表现。 |
| 造型、地图、UI 与工具 | 查[五文明美术设定](Docs/superpowers/specs/2026-12-27-faction-art-direction.md)和[造型、剪影与分镜图](Docs/Art/)。镜头、比例、Blender、MCP 和 FBX 验证记录见[美术制作方案](Docs/superpowers/specs/2026-12-26-art-production.md)。 |
| 动画、特效与声音 | 按[动作与特效设计](Docs/superpowers/specs/2026-12-26-animation-vfx.md)，用单位或建筑 ID 查[动作表](Docs/Data/AnimationBriefs.csv)，用能力 ID 查[特效表](Docs/Data/EffectBriefs.csv)。 |
| 测试与发布 | 依照[验收计划](Docs/superpowers/plans/2026-12-26-testing-release.md)选择用例。[测试矩阵](Docs/Data/TestMatrix.csv)列出白鹭湾各人数的文明和席位组合，实测结果另行记录。 |

## 红警与 C&C 源码参考

本机源码根目录为 `D:\dev\CnC_Sources`。先查根目录的 `README.md` 和各仓库的 `00-介绍.md`。下表路径相对该根目录，仓库名链接到 GitHub 上游。[源码阅读索引](Docs/RTS-Prototype.md#源码阅读索引)记录了本地提交、文件、函数、行号和对应的 UE 验收场景。

| 参考仓库 | 本地目录 | 适合查阅的问题 |
|---|---|---|
| [Red Alert](https://github.com/electronicarts/CnC_Red_Alert) | `ea-official/CnC_Red_Alert` | `CODE/HOUSE.CPP` 中的基地供电与生产条件 |
| [Vanilla-Conquer](https://github.com/TheAssemblyArmada/Vanilla-Conquer) | `community/Vanilla-Conquer` | `redalert/factory.cpp` 的停工与退款、`redalert/combat.cpp` 的伤害计算 |
| [OpenRA](https://github.com/OpenRA/OpenRA) | `community/OpenRA` | `OpenRA.Game` 的命令和迷雾、`OpenRA.Mods.Common` 的采集、队列、寻路与 AI |
| [Generals / Zero Hour](https://github.com/electronicarts/CnC_Generals_Zero_Hour) | `ea-official/CnC_Generals_Zero_Hour` | `GeneralsMD/Code/GameEngine/Source` 下的集群移动、桥梁分层与建造落点 |
| [Tiberian Dawn](https://github.com/electronicarts/CnC_Tiberian_Dawn) | `ea-official/CnC_Tiberian_Dawn` | `HOUSE.CPP` 中的生产类别和工厂分工 |
| [Remastered Collection](https://github.com/electronicarts/CnC_Remastered_Collection) | `ea-official/CnC_Remastered_Collection` | `REDALERT/DLLInterface.cpp` 中的侧栏请求与规则处理 |
| [OpenSAGE](https://github.com/OpenSAGE/OpenSAGE) | `community/OpenSAGE` | `src/OpenSage.Game/Terrain/Bridge.cs` 的桥梁模型拼装 |
| [CnCNet 客户端](https://github.com/CnCNet/xna-cncnet-client) | `community/xna-cncnet-client` | `GameLobbyBase.cs` 中的房间设置与开局配置锁定 |
| [Renegade](https://github.com/electronicarts/CnC_Renegade) | `ea-official/CnC_Renegade` | `Code/wwphys/trackedvehicle.cpp` 的近景履带运动 |

按问题查阅参考库，记录可观察行为和边界条件，再依据本项目规则设计测试并用 UE C++ 独立实现。参考库留在工程外，禁止将其代码逐行移植、链接或打包进项目。地图、模型、界面和音频采用原创或已授权素材。详见[外部源码和工具边界](Docs/superpowers/specs/2026-12-26-technical-architecture.md#外部源码和工具边界)。

## Project Structure

Garden of Realms is an Unreal Engine 5.9 C++ strategy game. `GardenOfRealms.uproject` declares one runtime module and enables editor plugins.

- Keep gameplay code in `Source/GardenOfRealms/` and declare module dependencies in `GardenOfRealms.Build.cs`.
- Edit the game and editor targets in `Source/*.Target.cs`.
- Store maps, Blueprints, and art in `Content/`. Move or rename assets through the Unreal Editor to preserve references.
- Keep shared defaults in `Config/`. Consult `GardenOfRealms-Lore.md` for faction origins and the timeline beginning in 2177.

## Build and Run

Run PowerShell from the repository root. Adjust the engine path for your installation.

On this workstation keep the main UE editor open for MCP when possible. Use `D:\dev\GOR-Verify` for the test project and `D:\dev\GOR-Tests` for local test tools and temporary files. Point test processes' `TEMP` and `TMP` at `D:\dev\GOR-Tests\Temp`. Keep packaged builds under `D:\dev\Garden-of-Realms\Packaged`.

For local test builds, dot-source `D:\dev\GOR-Tests\Use-GardenTestEnvironment.ps1` and pass `@GardenBuildOptions` to Build.bat with `"-Project=$GardenTestProject"`. The script scopes the UE data cache to this process. The build options set `-UBARootDir=D:\dev\GOR-Tests\UBA` and `-Log=D:\dev\GOR-Tests\GardenBuild.log`.

```powershell
$engine = 'D:\Epic Games\UE_5.9\Engine'
$project = (Resolve-Path .\GardenOfRealms.uproject).Path

# Build the Win64 development editor target with the editor closed.
& "$engine\Build\BatchFiles\Build.bat" GardenOfRealmsEditor Win64 Development "-Project=$project" -WaitMutex

# Open the project after a successful build.
& "$engine\Binaries\Win64\UnrealEditor.exe" $project
```

## Coding Style

Follow Unreal conventions. Indent with tabs displayed at four columns, put braces on separate lines, and include the matching header first in each `.cpp` file. Use PascalCase and Unreal type prefixes such as `ARealmCameraPawn`, `USelectionComponent`, and `FMoveOrder`. Prefix booleans with `b`, as in `bIsSelected`. The repository has no configured formatter or linter.

## Testing

The project uses Unreal Automation tests. No coverage threshold is configured. Verify gameplay changes in Play In Editor. For multiplayer changes, use two players and check both clients’ views.

Add Unreal Automation tests under `Source/GardenOfRealms/Private/Tests/`. Use descriptive names such as `GardenOfRealms.Selection.SelectOwnedUnits`. In the editor console, run `Automation RunTests GardenOfRealms` to execute the project suite.

## Commits and Pull Requests

Follow the initial commit’s short, imperative subject style, for example `Add camera edge scrolling`. Describe the change, link related issues, and list build and test results in the pull request. Include screenshots or clips for visual changes.

Review `git diff --cached` before committing. Exclude local Android file server tokens from `Config/DefaultEngine.ini` and keep generated files and local agent settings out of Git.
