# 联邦设施造型参考

第二组为[空天基地、天盾系统与前进基地](AirAndOutposts.md)，含原图、建模要点和生成输入。

第三组为[量子工程厂与轨道中继器](QuantumAndRelay.md)，含地空出口尺寸、母舰装配与分瓣天线的验证要点。

## 聚变供能站、哨戒炮台与科技中心

[聚变供能站、哨戒炮台和科技中心](FED-B04-B05-B06.png)从左至右排列。2026 年 12 月 30 日通过 PixelWeave MCP 的 `generate_image` 生成，使用 `codex-images` 和 `gpt-image-2.5`，质量参数为 high。原图 1536 × 1024，仅输入文字，未修改出图。仅作内部造型参考，发布前按 Q08 复核使用范围。

## 建模取舍

- FED_B04 保留上下双环和单个橙色配电臂。臂根移至可旋转的平台，留出朝向回路和断联归中的空间。
- FED_B05 保留矮炮座和单管，炮架与滑动炮管分件，留出后坐行程。
- FED_B06 保留横跨双轨的扫描框和透明中庭。标尺需要下方收纳井，建模时与框架的行程错开。

图中透视和比例仅供参考。按[建筑表](../../../Docs/Data/Buildings.csv)的 3×3、2×2、4×4 格确定占地，每格 2 米。在白鹭湾固定镜头下按[动作表](../../../Docs/Data/AnimationBriefs.csv)逐项验收。

## 生成输入

Create one landscape industrial design plate for an original orbital logistics faction in a miniature RTS. Three separate whole detailed game building maquettes in a single horizontal row with ample separation, on a seamless medium charcoal matte studio surface. Same orthographic camera looking down 55 degrees, front right, same scale and orientation, soft sun from upper left. LEFT on 6x6m plinth: compact fusion power substation, exactly two separated thick horizontal stacked silver cooling rings wrapped around a vertical dark magnetic chamber, visible orange core slot and one asymmetric hinged orange distribution arm reaching from a corner. CENTER on 4x4m plinth: distinctly smaller LOW squat automated ground sentry with a single short barrel in one tracking cradle on a turning base. RIGHT on 8x8m plinth: largest, a rectangular transparent teal glass research atrium, laboratory well visible through glass roof, one sliding squared scanner arch bridging two parallel roof rails, thin vertical orange measuring mast at one end. All share modular bevels, porcelain white panels #DCE5E8 with seams on slate #42596B twin runner frames, sparse vivid orange #F48B35 accents only where mechanisms move. Readable thumbnail silhouettes, restrained precise details, subtle ambient occlusion, quiet surfaces. No text, numbers, people, logos, UI, diagrams or scenery.
