# 群星观测台

[群星观测台参考图](ARC-B12.png)于 2026 年 12 月 31 日通过 PixelWeave MCP 的 `generate_image` 生成，提供方为 `codex-images`，模型为 `gpt-image-2.6-sunburst`，质量为 `high`，纯文字输入，文件尺寸 1254 × 1254。仅作建模参考，发布前按 Q08 复核使用范围。

[导出脚本](../../Tools/export_observatory.py)在米制空间构造斜望筒，光轴向量为（0.6，0，0.8）。外圈十三道刻度对应议会的学院席位。内圈使用可重复装配的独立标记，对应[实际陨石批次](../../../Docs/Data/EffectBriefs.csv)。按[动作表](../../../Docs/Data/AnimationBriefs.csv)拆分内外圆轨、支架、望筒与四块晶镜，镜片以同一光心为轴，Emitter 由望筒携带。

## 生成输入

An original high three-quarter view isometric strategy game asset reference. One grand Arcane Council stellar observatory in full on a seamless light grey ground with soft contact shadows. Distinct silhouette of a long ornate refracting telescope angled upward to the right at 53 degrees. The telescope has telescoping indigo enamel sections, flared gold brass collars, an enormous faceted cyan crystal objective held by four gold claws, and a narrow eyepiece. Suspended between tall paired ivory stone bearing arms on a rotating astronomical dial, brass trunnions at the tube midpoint. Low ten metre square stepped limestone base, concentric star charts, an outer circular rail of ivory and gold with thirteen finely engraved graduation lines, an inner indigo celestial map with gold stars. Four slender corner pinnacles and turquoise team lights. Strong value contrast, clean readable broad masses and restrained detail, softly sunlit. Only the structure, no text, people, logos, meteor effects, extra views or diagrams.
