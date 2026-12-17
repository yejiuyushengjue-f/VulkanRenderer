# VulkanRenderer · 海滨庄园

C++20 · Vulkan 1.3 · Windows　[快速开始](#windows-快速开始) · [控制](#控制) · [基准复现](#实例化性能实测)

![右侧方向光下的庄园全景，采用 3×3 PCF](portfolio/estate-pcf.png)

[下载视频 · 25 秒截图对照 · MP4](portfolio/VulkanRenderer.mp4) ｜ [硬阴影原图](portfolio/deck-hard.png) ｜ [PCF 原图](portfolio/deck-pcf.png)

![同一机位的木平台局部，左侧硬阴影，右侧 3×3 PCF](portfolio/edge-comparison.png)

**左图为硬阴影，右图为 3×3 PCF。** 两图都取自露台右侧盆栽旁的棕榈投影，按最近邻放大 3 倍。相机、光向、2048×2048 阴影图和深度偏移保持一致。硬阴影只比较一次深度，PCF 平均九个比较结果，使叶影边缘出现明暗过渡。

这个 C++20 / Vulkan 1.3 项目从 Vulkan Tutorial 单文件示例拆分而来。渲染器使用 Vulkan-Hpp RAII、Dynamic Rendering 和 Synchronization2，支持多物体场景、网格与材质复用、实时方向光和阴影调试。视频由 Windows Release 实际渲染截图剪辑，每段停留 5 秒，未录制实时操作或音频。

## Windows 快速开始

准备 CMake 3.29+、Ninja、支持 C++20 的编译器、Vulkan SDK（含 glslc 和 Vulkan-Hpp）及支持 Vulkan 1.3 的驱动。项目自带 GLFW、GLM、stb_image 和 tinyobjloader。设备需支持动态渲染、Synchronization2、各向异性、采样着色、同队列族图形与呈现，以及 D32_SFLOAT 单采样深度附件和采样。完整要求见[设备筛选](docs/architecture.md)。

在项目根目录打开 PowerShell。以下使用 MinGW GCC 和一个新的构建目录。构建时静态链接 GCC 运行库，完成后可直接双击输出目录中的 `VulkanRenderer.exe`，无需调整 PATH。旧构建目录需重新构建一次。

```powershell
cmake -S . -B build-portfolio -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build-portfolio --parallel 2
.\build-portfolio\VulkanRenderer.exe --smoke-test
.\build-portfolio\VulkanRenderer.exe
```

默认进入海滨庄园。保留可执行文件旁的 `assets/` 与 `shaders/`。加 `--demo` 可进入原四物体场景，加 `--shadow-test` 可按固定顺序复现全景和露台对照。后者运行 200 次循环便退出，截图需另启 SDK 截图层。

## 加载 glTF 2.0 场景

```powershell
.\build-portfolio\VulkanRenderer.exe --scene assets/gltf/TestScene.glb
.\build-portfolio\VulkanRenderer.exe --scene assets/gltf/TestScene.gltf
```

两条命令显示同一组材质样片。左右两组共享网格，右侧经过镜像和缩放。上方有法线贴图和棋盘镂空，下方有自发光及重叠透明面。把路径换成本地模型即可查看自己的资产，含空格的路径用双引号包围。相对路径先查找当前工作目录，再查找程序目录。外部图片和二进制数据需保持相对模型的目录结构。

支持静态三角形、节点层级、多材质、顶点色、两套 UV 及核心 Metallic-Roughness 材质。初始取景、移动速度和阴影范围随模型调整。用 F2 查看基础色、世界法线、两套 UV、法线贴图、金属度、粗糙度、AO、自发光与 Alpha。方向光配合简单环境光，金属表面没有环境反射。透明按图元中心排序，相互穿插时可能出现前后顺序误差。

首版无动画播放、蒙皮、变形目标、压缩几何、KTX2 或材质扩展。仅加载可信本地资产，解析器会读取模型引用的外部资源。查看[导入流程与材质布局](docs/architecture.md#静态-gltf-与材质)及[验证方法](docs/validation.md#静态-gltf)。

## 控制

- `W/S`：前进/后退
- `A/D`：左移/右移
- `Q/E`：下降/上升
- `Left Shift`：加速
- 按住鼠标右键拖动或使用 `J/L` 左右、`I/K` 上下调整视角
- `R`：回到当前场景的起始视角，保留当前光向
- 主键盘 `1` / `2`：切换正面光（默认）与右侧光，庄园与演示均可用
- 主键盘 `3` / `4` / `5`：关闭阴影效果、硬阴影、3×3 PCF
- 主键盘 `6`：查看光源深度图（近暗远亮），按 F3 保留算法返回，3、4、5 切换算法并返回
- `F1` 打开或关闭 Dear ImGui 面板，`F2` 轮换十六种视图，`F3` 返回 Final。面板捕获输入时先点击场景再操作相机。
- 在 Lighting 和 Shadow 调节光向、环境光、直接光、接收端 Bias 和 PCF 半径。Restore defaults 恢复渲染参数。标题栏显示当前视图与算法。
- CMake 配置 `-DVR_ENABLE_DEBUG_UI=AUTO` 默认只为 Debug 构建面板，ON 强制启用，OFF 仅保留轻量视图。普通测试和基准不启动面板。单独运行 `--debug-test` 轮播视图并自动退出。
- [完整调试系统设计](docs/plans/2026-12-17-debug-system-design.md) · [首期实现、截图和限制](docs/plans/2026-12-17-debug-system-v1.md)
- `Esc`：退出

## GPU 实例化对照

用上面的 Release 命令重新构建后，在 PowerShell 中分别运行：

```powershell
.\build-portfolio\VulkanRenderer.exe --instance-test 100
.\build-portfolio\VulkanRenderer.exe --instance-test 1000
```

每次运行固定一个棕榈网格、一份材质和一批变换。前 8 帧逐棵绘制，后 8 帧一次绘制整个网格阵列，随后自动退出。运行期间请保持窗口尺寸不变。两条路径共用相机、光照、实例缓冲、Shader 和管线。逐帧日志的 `main`、`shadow` 是录制的绘制命令数，`instances` 是主阶段提交的实例总数。

| 棕榈数量 | 主阶段每帧绘制次数，逐棵 → 批量 | 阴影阶段 |
| --- | --- | --- |
| 100 | 100 → 1 | 两条路径均为 0 |
| 1000 | 1000 → 1 | 两条路径均为 0 |

压力场景单独跳过阴影阶段。两档各自的对照帧逐字节一致。此入口只验证绘制次数和画面等价性。历史对照截图未随仓库分发。

## 实例化性能实测

在上述 Windows 工具链和 Python 3 环境中，从项目根目录运行以下命令。测试期间保持窗口尺寸不变。

```powershell
python tools/instance_benchmark.py
```

脚本构建 Release，依次运行 `--instance-benchmark 100` 和 `--instance-benchmark 1000`，每次传入独立 CSV 路径。结果保存在 `artifacts/benchmark-日期-时间/`。每档每条路径采样 400 帧，预热另计。

本机 1000 棵时，批量绘制将 CPU 绘制命令录制中位数从 18.8 µs 降至 0.7 µs。GPU 主阶段中位数从 5.844 ms 变为 5.855 ms，逐轮有升有降。没有测量整帧 FPS。[环境、计时范围与复算方法](docs/benchmark.md) · [逐轮与合并统计](docs/benchmark/summary.csv)

## 庄园一帧中的两个绘制阶段

1. **光空间深度。** 沿太阳方向使用固定正交投影，将可见对象画入一张 2048×2048、单采样 D32_SFLOAT 深度图。只保存每个位置最近的深度，不输出颜色。
2. **相机视角。** 将片元投影到光空间，除以 W 后将 XY 映射到纹理坐标，Z 保持 Vulkan 的 0–1 范围。用深度比较结果调制 Lambert 直接光，保留环境底光。主画面支持 MSAA，玻璃和池水使用不透明着色。

两个阶段在同一图形队列上执行。光源深度写完后，Synchronization2 屏障将图像从深度附件布局转为着色器只读布局，使片元采样能看到写入结果。下一帧清空前，等前一次采样和深度写入完成，再转回附件布局。所有在途帧共享此图，单个帧槽的 Fence 无法独自保护它。见[资源所有权与同步](docs/architecture.md)。

## 实测范围与限制

- 展示截图取自早期 Windows Release（RTX 5060 Laptop GPU，1600×1200，MSAA 8×）。Release 关闭验证层。[验证方法](docs/validation.md)列出 Debug 检查步骤。
- 单张阴影图只覆盖固定区域，区域外按受光处理。固定偏移在细小接触处可能产生悬浮或自阴影。关闭阴影仍绘制光空间深度。未做跨设备兼容性验证或庄园整帧性能测试。

## 来源与许可

海滨别墅、棕榈、树篱及配套纹理由 Grab3D 提供，采用 [CC0 1.0](assets/estate/LICENSE.txt)。[转换脚本](tools/prepare_estate.py) 校验源包，转换坐标和法线，保留材质颜色，生成地面与步道。[源包清单](docs/plans/2026-11-28-coastal-estate.md)记录下载地址和哈希。

四物体演示默认使用项目内的四棱锥和方片。原 Viking Room 模型与纹理未附带，可从 [Vulkan Tutorial 模型章节](https://vulkan-tutorial.com/Loading_models) 查阅原作者及获取方式，按原许可使用。需要原场景时，将文件放入下文所列目录，配置时传入 `-DVR_MODEL_FILE=viking_room.obj -DVR_TEXTURE_FILE=viking_room.png`。旧构建目录会保留缓存选项。

项目源自 [Vulkan Tutorial](https://github.com/Overv/VulkanTutorial) 示例。第三方组件保留各自的许可声明。

| 上游 | 随附许可 |
| --- | --- |
| [GLFW](https://github.com/glfw/glfw) | [zlib/libpng](deps/glfw/LICENSE.md) |
| [GLM](https://github.com/g-truc/glm) | [Happy Bunny 或 MIT](deps/glm/copying.txt) |
| [stb_image](https://github.com/nothings/stb) | [文件末尾的 MIT 或公有领域声明](deps/stb/stb_image.h) |
| [tinyobjloader](https://github.com/tinyobjloader/tinyobjloader) | [MIT 与内嵌组件声明](deps/tinyobjloader/tiny_obj_loader.h) |

## 开发与验证

### Debug 构建

```powershell
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build
.\build\VulkanRenderer.exe
```

在 Git Bash、MSYS2 或其他 Bash 环境中，也可以用脚本完成配置、编译和运行：

```bash
./run.sh
./run.sh --smoke-test
BUILD_TYPE=Release ./run.sh
```

脚本不写死工具链路径。默认从 `PATH` 查找 CMake 和 Ninja，并尊重 `CC`、
`CXX`、`CMAKE_COMMAND`、`CMAKE_GENERATOR`、`CMAKE_MAKE_PROGRAM`、
`BUILD_TYPE` 和 `BUILD_DIR` 环境变量。

脚本默认最多并行编译 2 个任务，避免 Vulkan-Hpp 的多个编译进程耗尽内存。
若出现 `cc1plus.exe: out of memory`，可用 `CMAKE_BUILD_PARALLEL_LEVEL=1 ./run.sh`
串行继续构建，已完成的编译会复用；也可将该变量设为其他正整数调整并发。

CMake 会把 `shaders/` 中的 textured_mesh、shadow、depth_debug 和 instance_mesh 共八个 Shader 编译为
面向 Vulkan 1.3 的 SPIR-V 1.5，并将它们、glTF 样片、庄园资产和多物体演示资产复制到可执行文件旁。运行时以可执行文件目录为
基准解析资源，因此可以从任意工作目录启动程序。修改 GLSL 后再次构建只会
重新编译受影响的 Shader。

窗口、相机、资源文件名、测试时长、清屏颜色和 MSAA 采样着色比例均为 CMake
缓存选项。例如：

```powershell
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug `
  -DVR_WINDOW_WIDTH=1280 -DVR_WINDOW_HEIGHT=720 `
  -DVR_MODEL_FILE=my_model.obj -DVR_TEXTURE_FILE=my_texture.png `
  -DVR_DEMO_MODEL_FILE=demo_quad.obj -DVR_DEMO_TEXTURE_FILE=demo_checker.ppm
```

演示的自定义模型和纹理分别放在 `assets/models` 与 `assets/textures`，用 `--demo` 查看。完整选项可用
`cmake -S . -B build -LAH` 查看。

运行 `.\build\VulkanRenderer.exe --sun-test` 可在庄园起始视角关闭阴影对比光向。测试固定相机，前 30 次循环使用正面光，后 30 次用右侧光，随后退出。截图需另启 SDK 截图层，见[验证方法](docs/validation.md)。

运行 `.\build\VulkanRenderer.exe --shadow-test` 从全景、露台两个固定机位依次展示右侧光下的关闭、硬阴影、PCF 和深度图，再切到正面光 PCF。每档 20 次循环，共 200 次。抓图方法见[验证方法](docs/validation.md)。

窗口标题每秒更新 FPS 和平均帧时间。调整窗口尺寸或最小化/恢复窗口时，
Swapchain 及其 MSAA/Depth 附件会触发重建。

### 自动验证

```powershell
.\build\VulkanRenderer.exe --smoke-test
```

该模式运行 180 次主循环并自动调整窗口尺寸两次，用于检查 Swapchain 重建和
Validation Layer。Debug 构建启用 `VK_LAYER_KHRONOS_validation`；Release
构建关闭 Validation。

完整的 60 秒 Validation 稳定性测试使用：

```powershell
.\build\VulkanRenderer.exe --validation-test
```

多物体集成场景测试使用：

```powershell
.\build\VulkanRenderer.exe --scene-test
```

该模式运行 180 次主循环并执行隐藏、材质切换、删除、容器扩容、空场景和恢复，
同时检查变换、稳定 ObjectId、资源缓存复用以及 `F + M` Descriptor 组织。
测试自动选择原演示，其中包含共享/不同 Mesh 与 Material 的四个对象。纹理支持常用 stb_image
格式以及用于轻量验收资产的 ASCII P3 PPM。

## 目录职责

- `src/Core`：窗口、Instance/Surface、Device、Swapchain、逐帧资源
- `src/Resource`：内存、Buffer、Image/ImageView、Texture、Mesh
- `src/Render`：Pipeline、Material、Renderer
- `src/Scene`：Camera、Scene/SceneObject、Transform、RenderObject
- `assets`：模型和纹理
- `shaders`：GLSL Shader 源码
- `deps`：随项目分发的 GLFW、GLM、stb_image、tinyobjloader、ImGui 和 [glTF 相关依赖](deps/gltf-sources.md)
