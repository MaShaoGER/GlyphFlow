# GlyphFlow

给 After Effects 做的原生符号矩阵效果。把它加到一个纯色层上，圆环、条纹、方块和小叉就会在固定网格里成片流动。选一个文字预合成，给「分布影响」打两个关键帧，符号就能从自由流动逐渐聚成字形。

**v0.3.0 · 个人实验项目**　Apple Silicon / macOS 14+ 构建目标，已在本机 AE 2026 验证。CPU SmartFX，独立运行，无需 DynamicFX。仓库提供源码和可重建示例的 JSX。

![四种图层驱动效果，从左到右为文字 Alpha、颜色、亮度和自定义符号图集](GlyphFlow-Layers.png)

## 运行

需要 Python 3、Apple Command Line Tools 和 [Adobe After Effects Plug-in SDK](https://developer.adobe.com/after-effects/)。SDK 不随仓库提供。下载并解压 SDK 后，在仓库根目录执行以下命令，将路径改为本机的 SDK 位置。

```sh
export AE_SDK_PATH="/path/to/AfterEffectsSDK/Examples"
python3 native/build.py
```

脚本先运行 C++ 核心测试，再编译、签名并验证 `dist/GlyphFlow.plugin`。退出 AE，执行 `python3 native/build.py --install` 将插件安装到当前用户的 Adobe MediaCore 目录，已有同名版本会被备份。重开 AE，在「效果 → 图案生成」中找到 GlyphFlow。仅运行核心测试可用以下命令，无需 AE SDK。

```sh
c++ -std=c++17 -O3 -ffp-contract=off native/test.cpp -o glyphflow-test
./glyphflow-test
```

## 一层就能做的分形杂色

![左侧为分形杂色，右侧为同一图层上 GlyphFlow 的分段输出](GlyphFlow-Noise.png)

运行 [NoiseDemo.jsx](native/NoiseDemo.jsx) 创建 5 秒竖版示例。一个纯色层上先添加「分形杂色」，再添加 GlyphFlow。在 GlyphFlow 的「输入与明暗分段」中将「驱动来源」改为「当前图层」，无需选择外部图层。按 U 可看到示例仅为分形杂色的演化打了关键帧。

默认从暗到亮依次为空白、青叉、蓝环、红条、白块。打开「输入预览」可以看前面效果的原始输出，关闭后就能看到符号。需要与内置场共同作用时选「混合（当前与内置）」，提高「混合时输入占比」会让轮廓更贴近输入。

## 试试图层驱动

1. 在 AE 中选择「文件 → 脚本 → 运行脚本文件」，运行 [LayerDemo.jsx](native/LayerDemo.jsx)。脚本新建四个效果合成、文字源和图集，不会自动保存或关闭工程。
2. 打开 `SOURCE` 预合成，修改两行文字。回到「01 聚成文字」拖动时间线。前 1.5 秒从自由流动过渡到字形，第 3.5 秒开始散开。
3. 在「02 继承图层颜色」调整颜色混合，在「03 亮度分布」观察明暗如何改变符号数量。打开 `ATLAS`，替换四个象限的图形，再看「04 自定义图集」。

做自己的图层时，建议将素材和动画预合成为与效果层等大的画面，在「图层驱动」选取。图层按自身画面归一化采样，外部的位置、缩放和效果未必包含在采样里。纯黑背景仍有 Alpha，按黑白分布请选择「亮度」。小于单格的细笔画可能被格心采样漏掉，可以增加行列数或加粗字形。

## 自由流场

![自由流动、吸引、扩散、旋涡、扫过](GlyphFlow-Modes.png)

运行 [Demo.jsx](native/Demo.jsx) 创建五种原生模式。拖动「流场中心」改变聚集位置，拖动「矩阵中心」移动整张网格。[详细控件、音乐绑定与验证记录](native/README.md)。

## 项目范围

- 每帧先计算每个格心的状态，再按像素绘制。默认 40 × 60，独立于输出分辨率。没有逐格 AE 图层、逐格表达式或历史帧依赖。
- 图层分布、颜色和图集是三个独立控制项。图集按输出像素进行双线性采样，放大时请使用足够清晰的源图。
- 首选 16 bpc。32 bpc 的脚本 PNG 导出仍有亮度问题。Windows、GPU 后端和跨版本兼容性尚未验证。
- 构图与运动灵感来自 Département Inconnu 的 [Façade Digitale](https://www.pinterest.com/pin/1063553268274275305/)。预览图由本插件在 AE 中生成。
