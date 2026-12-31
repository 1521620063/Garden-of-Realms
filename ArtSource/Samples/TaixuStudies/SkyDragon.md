# 太古真龙

[造型参考图](TAI-U15.png)由 PixelWeave 的 `codex-images` 以 `gpt-image-2.6-sunburst` 高质量模式生成，1536 × 1024，用于内部造型参考。

[原创几何脚本](../../Tools/export_sky_dragon.py)用九段曲脊连接龙首和尾梢。两对爪分别跟随第三段和第六段。龙角分叉、双须外展，鬃毛留出两处席位色。下颌和长须可以独立转动。模型坐标以米计，导入后以厘米计。整模、头部分件各保留一个 Mouth。九个 Next 挂点用序号区分，避免 Blender 自动给重名对象添加后缀。

[模型预览](../../../Docs/Verification/M07-TAI-U15-Models.png)采用斜俯视镜头。侧面远侧爪与腹部会重叠，远景以长曲脊和分叉角辨认。

## 生成提示词

```text
Original low poly RTS model reference for a majestic ancient Chinese sky dragon, the Taixu faction ultimate unit. A single complete long, WINGLESS eastern dragon flying in a dynamic shallow serpentine S-curve, snout pointing toward the right edge, head facing slightly toward camera, tail tapering toward the left edge. Three-quarter elevated tactical camera at 38 degrees, broad readable silhouette, clean silhouette space around every part. Long continuous scaled teal jade back and pale ivory plated belly, angular swept-back dark petrol mane with scattered warm gold highlights, two distinct branching cream antlers and two long flowing whiskers swept outward at the muzzle, expressive fierce eyes, open jaws with fangs, four short muscular clawed limbs tucked close to his body, no wings or fins, small flame shaped mint and red tail tuft. Jewel-like geometric jade scales grouped into broad planes, repeating rhythm of dorsal spines, very legible at distance. One whole creature on a warm neutral gray studio backdrop. No person, scenery, writing, glows, particles, fog or water. All edges and both tips inside the picture with generous margins.
```
