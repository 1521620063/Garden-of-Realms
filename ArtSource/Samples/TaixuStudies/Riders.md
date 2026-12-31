# 御剑修士和青云剑卫

[造型对照图](TAI-U07-U10.png)供内部造型讨论。原图和改图均由 PixelWeave 的 `codex-images`（OpenAI Images）以 `gpt-image-2.6-sunburst` 高质量模式生成，1536 × 1024。第二次使用本项目首张输出作唯一输入。

初稿的御剑修士手持长剑，脚下无剑。修正后两脚一前一后落在同一柄剑上。222 × 148 灰度缩图中，低身单板和直立双翼仍可区分。参考图左侧离地过高，模型以地图路面为准，保持足底与剑面接触。右侧双翼应留出空间给中央长剑，飞行高度由对局系统提供。

## 初稿提示词

```text
Production design for an original low-poly fantasy strategy game. An uncluttered, carefully composed three-quarter isometric character study with TWO adult Taixu sword riders, from a moderately elevated 42 degree strategy camera. Both face roughly right, full bodies, no overlap. Soft pale neutral ground plane with contact shadows, room around every sword tip. Deliberate simple polygonal planes and clean restrained materials, mint jade, ink-black, ivory and warm wood, small gold fasteners. Match the Taixu art direction below. No text, framing, labels, scenery, crowds, icons or UI.

**修仙· 灵能机关与负山仙城**　仙盟要把山托起来。修士护住一条金线，山下就能留住一块田。让高阶文明体现在玉轴的精度、灵脉的走向和众人结阵的秩序上。

- **建筑**　`TAI_B01` 的双檐围出见天的空庭，山体分层退台，半圈玉托从岩层下露出，两端留给松根和石阶。地脚与出口固定。`TAI_B04` 三碑围玉轮，屏风单独合拢。`TAI_B07` 横梁下吊一柄机关锤。浮峰的最大高差给 `TAI_B08`，栈桥尽头才出现放飞口。
- **军队**　`TAI_U01` 的竹臂由玉轴驱动。`TAI_U06` 重肩外张，背剑铺成宽扇，双脚仍踏地。`TAI_U07` 单剑贴坡，`TAI_U10` 两侧剑翼离地。`TAI_U11` 的竖帆顺风回正，`TAI_U15` 依次转头、转脊、收尾。用袖口和护腕说明动作，省去长串吊饰。
- **材质与光**　青玉、月白、墨瓦、灵木和少量朱漆，暖金仅勾受力的灵丝。玉面宽亮，半透明只留在薄边。云雾从山腰断开，留出院心、脚下和背后单位。云海与斜射光留给地图远景和百科插画。
- **徽记与动作**　开口玉环下承双云，中间一根悬山金线。飞剑沿弧线汇于一尖，收势顺原弧折返。结阵沿各阵脚绷紧，失去阵法立即断纹，收剑时拂去松针。
- **关键画面**　双檐之间能看见一方空地，山门旁的聚灵阵合拢了闭关屏风。画一名贴地剑修与一名升空剑卫擦肩而过，遮掉颜色仍要能判断防空武器该瞄谁。

Left, TAI_U07 御剑修士, a low fast ground assault unit. A short-robed adult cultivator in a deep athletic forward stance, knees bent, two boots planted on one long broad single-edged horizontal jade sword skimming just above the flat ground, one short split red ribbon attached to the rear grip. Two-finger gesture directs a small independent throwing sword forward. Compact grounded silhouette, dark tight shadow immediately under the single board. No wings under this rider.
Right, TAI_U10 青云剑卫, an airborne interceptor higher above the ground. Upright and poised on a long narrow sword with two unmistakable swept lateral sword wings spreading WIDELY like a swallow to form a triangular silhouette visible from above. Two short wisps under the wing tips. Loose white sleeves and a high collar. A distant, soft and visibly separated shadow on the ground. No feathered wings. The main visual question is how to identify the single flat ground board from the airborne wing pair at very small sizes even with all colors removed.
```

## 修改提示词

```text
Keep the right airborne sword wing rider and the existing visual style and proportions. Correct ONLY the left character. The left character must be riding ON TOP of a single long flat jade sword like a skateboard with NO wheels. Move the entire long sword out of his hand, down BELOW BOTH boots. Both boot soles stand firmly on the visible top surface of that same sword, with the hilt and short red ribbon behind the rear foot and the point projecting far beyond the front foot. Lift his feet and board just above the ground, with a narrow strip of daylight between board and shadow. Keep him in a dynamic bent-knee surfing stance. He has two empty hands, one reaching backwards for balance and the other pointing two fingers at the small floating dagger. No sword crosses his waist. Leave enough margin below him by moving his entire pose slightly up the sheet. Do not add text.
```
