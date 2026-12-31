# 太虚仙盟步兵造型研究

[三人等比例参考图](TAI-U03-U05.png)由 PixelWeave 的 `codex-images`（OpenAI Images）使用 `gpt-image-2.6-sunburst` 生成，1536 × 1024。仅供内部造型参考。模型以项目自有的太虚弟子为基础，在 Blender 中单独构造武器和服饰。

左侧外门剑修用低平细剑，中间破罡剑修用高举宽刃，右侧御雷弟子用两枚独立上举的雷符。灰度缩图中浅色符纸容易融入背景，模型改用深青玉边框和亮色折线。预览给细剑剑尖留出空隙。

## 生成提示词

```text
Original production concept art sheet for a strategy game, three distinct adult Taixu cultivators at the same body scale, displayed as three separated full figures from head to toe with room around their weapons. Single row, left to right, standing on a seamless pale neutral gray studio background with soft contact shadows. A moderately elevated three-quarter strategy camera. Clear low-poly sculpted planes, readable at tiny screen sizes, restrained ornament. No labels, text, numbers, frames, effects covering the figures, logos or scenery. A shared faction costume vocabulary, with very different silhouettes and mass. Follow the following Chinese art direction for the faction materials, using only the three requested roles.

**修仙 · 灵能机关与负山仙城**　仙盟要把山托起来。修士护住一条金线，山下就能留住一块田。让高阶文明体现在玉轴的精度、灵脉的走向和众人结阵的秩序上。

- **建筑**　`TAI_B01` 的双檐围出见天的空庭，山体分层退台，半圈玉托从岩层下露出，两端留给松根和石阶。地脚与出口固定。`TAI_B04` 三碑围玉轮，屏风单独合拢。`TAI_B07` 横梁下吊一柄机关锤。浮峰的最大高差给 `TAI_B08`，栈桥尽头才出现放飞口。
- **军队**　`TAI_U01` 的竹臂由玉轴驱动。`TAI_U06` 重肩外张，背剑铺成宽扇，双脚仍踏地。`TAI_U07` 单剑贴坡，`TAI_U10` 两侧剑翼离地。`TAI_U11` 的竖帆顺风回正，`TAI_U15` 依次转头、转脊、收尾。用袖口和护腕说明动作，省去长串吊饰。
- **材质与光**　青玉、月白、墨瓦、灵木和少量朱漆，暖金仅勾受力的灵丝。玉面宽亮，半透明只留在薄边。云雾从山腰断开，留出院心、脚下和背后单位。云海与斜射光留给地图远景和百科插画。
- **徽记与动作**　开口玉环下承双云，中间一根悬山金线。飞剑沿弧线汇于一尖，收势顺原弧折返。结阵沿各阵脚绷紧，失去阵法立即断纹，收剑时拂去松针。
- **关键画面**　双檐之间能看见一方空地，山门旁的聚灵阵合拢了闭关屏风。画一名贴地剑修与一名升空剑卫擦肩而过，遮掉颜色仍要能判断防空武器该瞄谁。


Left, 外门剑修, a slim outer disciple in a short split robe with one narrow double-edged straight jian, held in one hand in a long low almost horizontal clean diagonal, left hand at the sheath at hip. Middle, 破罡剑修, broader shoulders with heavier layered armor, two hands on a huge thick wide, long angular straight sword rising diagonally above one shoulder, grounded heavy stance. Right, 御雷弟子, agile robed anti-air adept with two raised forearms, two clearly separated floating rectangular lightning talismans bracket the head high over each wrist, a geometric lightning motif on each plaque, no sword. Keep weapons fully in frame without overlap. Do not draw other units.
```
