# 奥术议会步兵造型稿

[元素学徒、破甲术士与追星法师](ARC-U03-U05.png)从左到右排列。2026 年 12 月 30 日通过 PixelWeave MCP 的 `generate_image` 生成，提供方为 `codex-images`，模型为 `gpt-image-2.5`。1536 × 1024，纯文字输入。供内部建模参考，发布前按 Q08 复核使用范围。

三人都由议会的 ARC_B03 训练。按[文明美术设定](../../../Docs/superpowers/specs/2026-12-27-faction-art-direction.md#奥术议会)保留靛紫袍、象牙色肩披、古金杖件和酒红衬里。远景主要靠帽檐、武器朝向和杖头空隙区分。移除粒子和辉光后，在白鹭湾 100 米和 180 米视宽下检查灰度轮廓。

| [单位](../../../Docs/Data/Units.csv) | 轮廓与持握 | [动作](../../../Docs/Data/AnimationBriefs.csv)与[技能](../../../Docs/Data/Abilities.csv) |
|---|---|---|
| ARC_U03 元素学徒 | 宽圆帽，单手短杖，空出的手掌向上 | 跑动时杖向后，普攻时向前推。左手从接水珠过渡到翻掌引雨。雨幕作用于地面。 |
| ARC_U04 破甲术士 | 两手分开握住长杖，大菱晶前倾，杖尾压低 | 普攻沿杖轴刺出锐晶，寒霜刻印横划。受击时晶头偏转，退场时单膝着地。 |
| ARC_U05 追星法师 | 视线上扬，长杖举高，双叉之间保留天空 | 图中杖头接近圆环，建模时加大开口并拆开叉齿。锁定空中目标时两齿分开，引雷时抬腕。 |

三种武器都使用 `StaffTip`。短杖挂点跟随杖尖，菱晶取最前端，双叉取两个叉尖的中点。检查移动和转身时的握持位置，并按动作表分别验证落杖、跪倒和松手。造型稿不计入已验收模型。

## 生成输入

Create one original character design reference sheet for an isometric strategy game, Garden of Realms. Three full-body adult spellcasters from a floating university, separated with generous margins, a single horizontal row, same scale, orthographic three-quarter view slightly from above, pale stone neutral studio backdrop, soft shadows. Highly legible painted tabletop miniatures with expressive faces and realistic articulated hands. Strong value blocks of indigo lacquered fabric, ivory shoulder mantles, restrained old brass instrument fittings and burgundy trim. LEFT a water apprentice wearing a broad round indigo academic cap, compact short wand in right hand, a single floating translucent blue raindrop above open left palm, short split robe and running boots. CENTER an armor-piercing scholar holding a long brass staff with both hands, leaning it forward diagonally like a lance with a large solid faceted diamond-shaped ice crystal head and broad shoulders. RIGHT an anti-air astronomer with a narrow tall silhouette, gaze lifted, raising a long staff ending in exactly two widely separated upward curved golden tuning fork prongs framing empty air. Distinct headwear, poses and silhouettes readable in grayscale. Show complete weapons and both feet. No platforms, scenery, text, labels, logos, watermark, diagrams or interface.
