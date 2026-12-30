# 量子工程厂与轨道中继器

[联邦高阶设施造型稿](FED-B11-B12.png)左侧为量子工程厂，右侧为轨道中继器。2026 年 12 月 30 日通过 PixelWeave MCP 的 `generate_image` 生成，提供方为 `codex-images`，模型为 `gpt-image-2.5`。原图 1536 × 1024，仅用文字输入。供内部建模参考，发布前按 Q08 复核使用范围。

## 量子工程厂 FED_B11

按[建筑表](../../../Docs/Data/Buildings.csv)使用 5×5 格占地。成对的方形门架沿出厂方向前后排列，浅陶瓷外壳包住钛灰滑轨，橙色磁夹可独立运动。两道门架之间留出顶部舱口，正面双扇门之间留地面通道。图中伸出底座的轨道在模型里收至占地边缘。

- [动作表](../../../Docs/Data/AnimationBriefs.csv)要求先吊起双框并封合侧墙，空闲时磁夹间歇归零。加工时夹具同步收束，受损时失步，摧毁时双框合拢下沉。
- 光学隐形机甲、电磁干扰车与泰岳重型机甲使用正面 `Exit`。地面通道要能容纳宽约 3.88 米、高 4.52 米的[泰岳](../Taiyue/Taiyue.json)。[生产出口](../../../Source/GardenOfRealms/Private/Buildings/RealmPlacement.cpp)位于本地坐标 (0, 750, 0) 厘米。
- 天穹级空天母舰需要轨道中继器，使用顶部 `AirExit`。生产出口为 (0, 750, 1200) 厘米。[母舰](../SkyCarrier/SkyCarrier.json)长约 11.68 米，超过厂房边长。表现时让母舰在门架上方完成装配，检查离厂时舰体与门架的净距。
- 分别检查暂停、取消、出口阻塞、地空连续排产。访客与房主应只从自己的生产队列看到门和夹具的生产进度。

## 轨道中继器 FED_B12

同样占 5×5 格。保留台阶式基座和竖向升降桅，将上方反射面拆为可独立俯仰的分瓣。图中可见五瓣，分瓣数量以远景能读出间隙为准。中央铜色焦点设置 `Emitter`，为轨道天基打击 `FED_A17` 留出发射轴线。验收覆盖待机微调、充能对焦、发射后归位、受损断光和销毁内扣，另查设施重建后重新充能。

## 生成输入

Original hard-surface industrial design reference plate for an original real-time strategy game Garden of Realms. Two and only two separate buildings of the Dawn Federation, laid out side by side with wide breathing room on a single flat pale warm grey studio floor. Full uncut silhouettes, 3/4 orthographic from the front and above, readable at a tiny strategy camera scale. Both occupy an equal 10 metre square footprint at the same scale. On the LEFT a low heavy quantum manufacturing hall with exactly TWO visibly separate chunky rectangular portal gantries, one behind the other, each like a squared upside down U spanning one common open production bay, thick ceramic white armour on graphite structural steel. Orange magnetic jaws attached to the uprights face inwards. The wide centre aisle opens towards the viewer with a split sliding gate and two titanium floor rails leading out. Two retractable steel roof shutters slide sideways between the portals leaving a visible central launch well. On the RIGHT one tall orbital relay with a square stepped base, a centrally rising telescopic elevator spine and an upward-facing flower of six large segmented concave white antenna panels, distinct dark gaps between them, focused on a single copper emitter pin. Strong contrast between the compact horizontal factory and the elegant vertical antenna. Cobalt grey steel, silver white ceramic, graphite ribbed recesses, restrained cyan team light strips, tiny safety orange edges. Clear material hierarchy, tactile miniature scale, believable joints, crisp bevels and contact shadows. No people, no vehicles, no text, no logos, no labels, no surrounding scene, no UI, no cables across silhouettes, no explosions. Landscape 3:2.
