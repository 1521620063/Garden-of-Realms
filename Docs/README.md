# 《万象之庭》游戏设定与开发计划

> **2027-01-02 排期变更**　[八区大地图 O1–O6](superpowers/plans/2027-01-02-open-eight.md)已完成[实机验收](Verification/OPEN.md)，席位与平衡测试按新图重新执行。OPEN 取代白鹭湾，取消界潮和跨河限制。下文涉及 BAY 的任务与结果仅供历史追溯。

**策划基线 V1.0 · 2026 年 12 月 26 日 · [P0 工程](Verification/P0.md) · [P1 操作](Verification/P1.md) · [P2 白鹭湾首局](Verification/P2.md) · [P3 局域网验证](Verification/P3.md) · [P4 文明玩法](Verification/P4.md) · [P5 地图与界潮](Verification/P5.md) · [M06 样板](Verification/M06.md) · 2026 年 12 月 27 日**

[先读游戏设定](superpowers/specs/2026-12-26-game-design.md)　·　[查看开发总计划](superpowers/plans/2026-12-26-development-master.md)　·　[查看正式发布标准](superpowers/plans/2026-12-26-testing-release.md)

在一张连续战场上，选择一个来自不同世界的文明，建造基地、采集庭晶、研发科技，选择扩张和进攻路线。摧毁其他文明的固定核心，成为最后的存活方。

| 首发规则 | 约定 |
|---|---|
| 人数 | 八区大地图支持 2、3、4、5 席，自由混战。支持单机与 AI、局域网真人或混合对战 |
| 文明 | 真人与 AI 均不得重复。五人满房恰好五个不同文明。禁止组队与结盟 |
| 战役 | 按人数进入独立会战。八章内容保留为历史背景和百科，不制作章节任务 |
| 地图 | OPEN，单机和局域网共用八区母版及 4 套人数布局 |
| 规模 | 每方 50 → 65 → 80 名可指挥单位，全场最多 400。核心固定且不可重建 |
| 胜负 | 最后一座核心存活者胜出。陆路常开，无占点积分 |
| 交付 | UE 5.9 C++、Windows PC、中文键鼠。分阶段内部验证，完整内容通过验收后一次发布 |

## 读设定

| 文档 | 适合查阅的内容 |
|---|---|
| [游戏总纲](superpowers/specs/2026-12-26-game-design.md) | 世界背景、单局流程、建造、经济、战斗、出局、掉线和重开 |
| [五大文明](superpowers/specs/2026-12-26-civilizations.md) | 各方如何取胜、怎样反制、10 组双人对抗问题 |
| [兵种、建筑与科技](superpowers/specs/2026-12-26-units-buildings.md) | 全部名录、依赖、计费方式和伤害矩阵 |
| [战场与界潮](superpowers/specs/2026-12-26-maps.md) | 八区大图、人数布局、资源层次与验收标准 |
| [技术架构](superpowers/specs/2026-12-26-technical-architecture.md) | C++ 接口、联机、迷雾、存档、独立实现与参考工程 |
| [五文明美术设定](superpowers/specs/2026-12-27-faction-art-direction.md) | 五个故乡的建筑、军队、徽记与关键画面，参考作品的用法、能量色、界面主题和 60 座建筑的识别特征 |
| [美术风格与工具](superpowers/specs/2026-12-26-art-production.md) | 五文明造型与配色、白鹭湾光照和环境、镜头、界面、样板与 Blender 工具验证 |
| [动作、特效与战斗声音](superpowers/specs/2026-12-26-animation-vfx.md) | 兵种步态、施工与损毁、技能分镜、音效、镜头反馈及五方混战验收 |

**看设计图**　[五座核心与玩家配色](Art/RealmStyleGuide.svg)　·　[五枚徽记与主战部队](Art/FactionFieldGuide.svg)　·　[25 个剪影对照](Art/SilhouetteStudy.svg)　·　[五种终极能力分镜](Art/UltimateStoryboards.svg)

用浏览器单独打开剪影图，点“隐藏名称”打散顺序，再点“显示答案”原位对照。四张图均为造型与表现草图，实际可读性在 UE 样板阶段验证。

## 查开发任务

按[总计划](superpowers/plans/2026-12-26-development-master.md)的 P0–P8 排期和跨模块依赖推进。以下共 **53 项任务**，每项包含目标文件、接口、验收用例与复核步骤。勾选代表已验证，待办框保持空白。

| 计划 | 任务编号 | 内容 |
|---|---|---|
| [开发总计划](superpowers/plans/2026-12-26-development-master.md) | G01–G05 | 工程、数据、资产与构建基线，阶段依赖和投入估算 |
| [RTS 基础](superpowers/plans/2026-12-26-rts-foundation.md) | R01–R10 | 操作、寻路、经济、迷雾、结算与第一局 |
| [多人对战](superpowers/plans/2026-12-26-multiplayer.md) | L01–L07 | 房间、文明唯一、交换、断线接管和回房 |
| [文明开发](superpowers/plans/2026-12-26-civilization-development.md) | C01–C08 | 五套机制、全部生产、科技与技能 |
| [地图与美术](superpowers/plans/2026-12-26-map-development.md) | M01–M08 | 地形、界潮、样板、批量制作与交付 |
| [电脑对手与玩家体验](superpowers/plans/2026-12-26-ai-development.md) | A01–A07 | 三档 AI、设置、百科、单机存读档与战报 |
| [测试与发布](superpowers/plans/2026-12-26-testing-release.md) | Q01–Q08 | 功能、配置、平衡、多机、性能、长稳、打包与发布验收 |

[主体动作索引](Verification/M07-ActionIndex.csv)按稳定 ID 关联实战代码、测试和验收记录。参见[导出与导入核对](Verification/M07.md#动作与导入源文件核对)。

[白鹭湾远景评图](Verification/M07-Recognition.html)可离线使用。五组各 26 张，详见[采样和计分记录](Verification/M07.md#首批远景盲辨材料)。

## 查数据

| 策划表 | 条目 | 用途 |
|---|---:|---|
| [Units.csv](Data/Units.csv) | 75 | 生产设施、造价、人口、护甲、武器、视野及克制 |
| [Buildings.csv](Data/Buildings.csv) | 60 | 5 个固定核心与 55 种可施工建筑的条件、占地及功能 |
| [Technologies.csv](Data/Technologies.csv) | 60 | 每方 4 条研究线，每条 3 阶，含前置、费用和效果 |
| [Abilities.csv](Data/Abilities.csv) | 86 | [技能效果测试表](Verification/AbilityCoverage.csv)对应 75 条单位能力、5 套文明机制、5 个终极能力与 1 个联邦工厂指令 |
| [AnimationBriefs.csv](Data/AnimationBriefs.csv) | 135 | 每个单位与建筑的待机、移动或施工、工作、受击和退场、挂点与远景特征 |
| [EffectBriefs.csv](Data/EffectBriefs.csv) | 86 | 每项能力的预警、启动、生效、收尾、视野限制、低画质提示和音效 |
| [TestMatrix.csv](Data/TestMatrix.csv) | 320 | [OPEN 所有合法席位排列](Verification/OPEN-Q02.md)，共 26 组文明组合。其中 75 行安排 310 局平衡测试 |

**阅读边界**　价格、伤害、时长、研究效果、性能目标和 670–1,220 人日估算都是首轮建议。按实测结果逐步校准。上述 CSV 可用 Excel 以 UTF-8 打开。测试矩阵列出待测组合，实际结果另存于[验收记录](Verification/)。[OPEN 席位与通路](Verification/OPEN-Q02.md)记录了 320 种开局和 70 组行军采集实测。[OPEN 普通 AI 会战](Verification/OPEN-Q03.md)说明了换位、超时和复测方法。白鹭湾的 [Q02](Verification/Q02.md) 和 [Q03](Verification/Q03.md) 仅供历史追溯。

## 与已有资料的关系

保留[世界观原稿](../GardenOfRealms-Lore.md)中的八章、时间线和地理。玩法优先以本版游戏总纲为准。旧的[原型提案与源码索引](RTS-Prototype.md#源码阅读索引)作为历史参考，其中的重复文明、组队、占点和分章方案已经撤回。参考库仍留在 `D:\dev\CnC_Sources`，后续按原创设计在 UE 中独立实现。
