# 遁影剑修

[正背面参考图](TAI-U12.png)由 PixelWeave 的 `codex-images` 以 `gpt-image-2.6-sunburst` 高质量模式生成，1536 × 1024。供内部造型讨论。项目的[建模脚本](../../Tools/export_shade.py)沿用太虚弟子的头身比例，增加短斗篷、深色交领、朱红腰封和两把反手握持的青玉短剑。

[模型预览](../../../Docs/Verification/M07-TAI-U12-Models.png)展示两片短斗篷间的开缝和两侧剑尖。正面偏转约 32° 时，远侧剑尖会投影到发簪附近。两把剑共享同一网格，以握点为轴镜像，左右掌分别导出 Hand_L、Hand_R。移动时向肩线内收剑，隐形与显形由对局状态驱动。

## 生成提示词

```text
An original low-poly game character model sheet for the Taixu Shadow Swordsman, a stealth specialist in a strategy game. Two consistent, evenly spaced full-body views of the same adult Chinese cultivator on soft neutral warm grey, clean isometric camera from a 38 degree elevated battlefield perspective. Left front three quarter, right rear three quarter. A compact, slightly crouched runner with dark ink blue short split cloak that ends at the waist, broad jade edged cuffs, ivory crossed underrobe and graphite greaves, a jade half-ring hair clasp on a short high black topknot, one vermilion belt. Two mirrored SHORT straight jade swords held in reverse grip, one in each hand, blades sweeping BACK behind the forearms so precisely TWO sharp mint tips project just beyond the dark cape on opposite sides. Short restrained tassels, dark fabric planes and a sliver of gold at the blade guards. Clean geometric silhouettes that can be read without color. Both feet planted, two arms and two hands. No sheaths or spare weapons, no magical effects, no transparency, no typography, no scenery or borders.
```
