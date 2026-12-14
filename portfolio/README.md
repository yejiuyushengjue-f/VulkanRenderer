# VulkanRenderer · 海滨庄园

[播放 25 秒截图对照](VulkanRenderer.mp4)

Windows Release 实际渲染画面，C++20、Vulkan 1.3。片中每段停留 5 秒，没有音轨。使用 Vulkan SDK 采集交换链截图，未录制实时操作。

![庄园全景](estate-pcf.png)

## 观察棕榈叶的投影

从第 5 秒起，露台机位固定。依次比较关闭阴影、[硬阴影](deck-hard.png)和 [3×3 PCF](deck-pcf.png)。第 20 秒切换太阳方向，观察叶影移出木平台以及遮阳伞投影的位置变化。

![同一露台局部放大三倍，左图为硬阴影，右图为 PCF](edge-comparison.png)

左侧每次比较一个深度值，右侧取九次比较结果的平均值。两者使用同一张 2048×2048 光源深度图，阴影只调制直接光。

模型和配套纹理由 Grab3D 提供，见[来源与 CC0 许可](Grab3D-LICENSE.txt)。本目录仅供本地展示，不含可执行文件或项目源码。
