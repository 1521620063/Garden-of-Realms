# 联邦空天基地、天盾系统与前进基地

[三座设施造型稿](FED-B08-B09-B10.png)从左至右依次为 FED_B08、FED_B09 和 FED_B10。2026 年 12 月 30 日用 PixelWeave MCP 的 `generate_image` 生成，提供方为 `codex-images`，模型为 `gpt-image-2.5`，质量为 high。仅输入文字，保留 1536 × 1024 原图供内部建模参考。发布前按 Q08 复核使用范围。

## 建模与验证要点

以[建筑表](../../../Docs/Data/Buildings.csv)确定占地，以[动作表](../../../Docs/Data/AnimationBriefs.csv)确定分件与挂点。图中的透视和灯光只作造型参考。

- **空天基地**占 5×5 格。在 10 米见方的范围内用平行引导灯突出长机坪，沿 UE 的 +Y 方向放飞。机库顶分成两扇，导流板独立转动。区分机库的 AirExit 挂点与[生产规则](../../../Source/GardenOfRealms/Private/Buildings/RealmPlacement.cpp)中的空中出口，后者距中心 +Y 750 厘米、高 1200 厘米。验收时分别检查星隼和轰炸机的翼尖净距。
- **天盾系统**占 2×2 格。保留双侧仰角弹架，中央雷达独立旋转。Rail_L 和 Rail_R 分别跟随左右弹架。远景检查仰角轮廓能否与哨戒炮台的低位单管区分。
- **前进基地**占 3×3 格。四脚展开后应落在 6 米见方的占地内。分开桅杆与探测环，Sensor 随探测器运动。验证支撑先展开、桅杆后升起，受损时桅杆偏转。

## 生成输入

Create a landscape studio product design sheet of three ORIGINAL miniature RTS buildings for a civilian orbital engineering federation. Show the three separate complete maquettes in one row, unconnected, with generous dark space between them, fully in frame. Orthographic camera from 55 degrees above, same front-right angle and relative scale on all, soft light from upper left, seamless charcoal floor. LEFT, the largest, a 10 m square aerospace base with a long graphite central takeoff apron, parallel recessed guide lights, two sliding white hangar roof halves at the far end and a raised hinged orange blast deflector. Keep the apron clear. CENTER, smallest, 4 m square compact air defense emplacement. Two separate upward-tilted white rectangular launch racks flanking one small dark rotating radar, bright orange pivot hinges on a low steel turntable. RIGHT, 6 m square frontier outpost. Four clearly separated articulated diagonal outrigger feet, a slim tall telescoping communications mast with a single scanning sensor ring and a small orange beacon. Strong silhouette differences at thumbnail size. All share beveled ivory ceramic plates #DCE5E8, slate steel understructures #42596B, restrained orange mechanical accents #F48B35, sparse teal light strips. Precise seams, convincing hinges and hard surface details. No text, letters, numbers, people, aircraft, logos, UI or scenery.
