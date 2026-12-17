# glTF 2.0 与现代 PBR 材质系统（L）

## Spec（已确认）
静态 .gltf/.glb 用 --scene 加载，层级与共享几何、多图元、五类核心材质贴图及缺省参数、方向光 PBR、双面、遮罩投影和按图元中心排序的基础透明。保留 OBJ、庄园、实例化、调试和阴影。动画、蒙皮、Morph、压缩、IBL 暂缓。

## Plan（已确认）
1. fastgltf 1.0.0 离线解析，CPU 检查模型数据和错误。
2. 上传共享 Mesh，节点矩阵展开并自动取景。对照 GLB 和外部资源场景。
3. Vertex、MikkTSpace、纹理颜色空间和采样。检查 UV、镜像、非均匀缩放。
4. 静态材质 Set、UBO 和方向光 PBR。固定机位逐项改变因子和纹理。
5. Shadow → Opaque/Mask → Blend → UI。透明复用主阶段的颜色、深度、采样数和范围，不写深度，不投影，不增加附件。检查双面、裁剪与排序。
6. 调试、文档、真实窗口、CLI、Debug AUTO/OFF、Release、SPIR-V 和同步验证。验证 FlightHelmet、MetalRoughSpheres、庄园、演示、阴影、ImGui、实例化与 benchmark。
按逆序撤回切片，CPU/GLSL/布局一起回退，每次重建检查 OBJ 和庄园入口。全部验收通过前不提交推送。

## 源码已实现

- CPU 导入、节点、图元、材质描述和 GPU 上传分层。输入格式、矩阵、数据布局和所有者见[架构](../architecture.md#静态-gltf-与材质)。静态材质 set 1 的 0–4 各绑定一个 Fragment CombinedImageSampler，5 绑定一个 Fragment UniformBuffer，初始化时写一次。贴图由 ResourceCache 持有，参数、池和 Set 属于 Material。帧 Set 和模型推送的契约保持不变。
- 新缓冲屏障覆盖目标 [0, byteCount)，从 Transfer/TransferWrite 到 VertexInput/VertexAttributeRead | IndexRead，属于 RAW，无图像布局或队列族转移。纹理仍按 mip 执行 copy/blit 到采样的转换，阴影与 Blend 使用原附件，未增加图像屏障。
- 首次运行遇到 MinGW Debug 的 simdjson Icelake 加载崩溃，GDB 栈见 gdb.log。禁用 MinGW 两库的宽向量变体后重跑。Shader 的 discard 原先要求未启用的 DemoteToHelperInvocation，改为 Vulkan 1.3 目标、SPIR-V 1.5，以 OpKill 实现裁剪。
- 键盘增加 J/L 左右与 I/K 上下转向，保留右键拖动。方向键在窗口自动化中没有产生可观察转动，未保留该映射。下拉菜单打开时额外屏蔽相机按键。

## 实际验证（2026-12-17 至 18，Windows）

本地证据根目录为 `artifacts/gltf/`，未纳入版本管理。复验命令见[验证方法](../validation.md#静态-gltf)。故障排查目录 shots-*、初次尝试的 visual-results.txt 等并非通过证据。截图脚本初次错误地把单个参数拆成字符，修正为参数数组后重跑，按 proof-results.txt 判定。

| 范围 | 观察结果与证据 |
| --- | --- |
| 构建 | MinGW GCC 15.1、Ninja、Vulkan SDK 1.4.350.0。Debug AUTO、Debug OFF、Release AUTO 三个独立构建与增量部署通过。各八个模块经 spirv-val --target-env vulkan1.3 检查。见 auto/off/release 的配置、构建、增量日志和 spirv.txt。objdump 未见动态 GCC 运行库。ShellExecute 无参数启动 Debug、Release，庄园和标题正常，两次退出 0，见 final/shell.txt。 |
| CLI | final/results.txt 共 20 次退出 0，含各旧入口、两种封装、真实资产、UI OFF、Release 和两档基准。Scene 恢复为四对象、两网格、两纹理、两材质。CPU 检查与额外失败用例见 pixels.log，覆盖含空格绝对路径、其他工作目录、稀疏、越界、截断、缺失文件、错误参数。 |
| 同步 | RTX 5060 Laptop GPU，8× MSAA，2 帧槽，3 张交换链图像。独立 PowerShell 设置 VK_LAYER_VALIDATE_SYNC=1，SDK 验证层清单包含 validate_sync，Debug 要求 Khronos 验证层。见 final/sync-setting.txt。庄园和 FlightHelmet 分别运行约 61.74 秒和 64.12 秒（含初始化和退出），第 30、90 次循环缩放，均 0 warning / 0 error。各非截图 Debug 日志未发现 VUID。Release 不以零计数证明验证层启用。 |
| 图像 | proof-results.txt 的九个场景均退出 0。legacy.png、modern.png 为缩略对照，proof-* 和 verified/reference 保存原始图。SDK 截图运行另有两条添加截图层的 General 消息。庄园前后第 10 帧 SHA-256 一致，实例化 1000 的第 4、12 帧一致。查看了 OBJ 物体、日照、硬阴影、PCF、深度、面板及调试视图。 |
| 材质 | tools/test_gltf.py --gpu 的完整输出见 pixels.log 和 pixels/。基础色中灰读回 128，线性 G 中灰显示 188，金属度 225、AO 137，平坦法线探针与预期相差不超过 1。逐项变化五类材质输入均影响最终图。Repeat、Mirror、Clamp、Nearest、Linear 差分可见。改变 cutoff 同时改变颜色和阴影轮廓。透明不投影，逆转图元提交顺序不改变结果。翻转透明面对后，重叠区域由 (153,208,212) 变为 (199,168,173)。 |
| 真实窗口 | 通过 Windows 桌面自动化向获得焦点的 GLFW 窗口输入。FlightHelmet 初始全景，4 → 6 → F3 保持 Hard，3/5 显示 Off/PCF，1/2 改变镜片与底座受光，F1 显隐、F2 Albedo、F3 Final，D 平移、L/I 转向、R 恢复。部分字母配合 Ctrl 避免输入法。检查滑块、面板和场景右键单击、最小化恢复、最大化还原、Escape 与关闭按钮。修复后展开下拉菜单时连续三次 L 不转动，关闭后同样输入生效。见 input.log、final-input.log、final/menu.log、final/popup-debug.log，均零验证错误。 |
| 基准 | final/bench-100.csv 和 bench-1000.csv 各 960 行。每路径 80 次预热、400 个正式样本，逐棵 100/1000 次主绘制，实例化 1 次，阴影均 0。只核对数据完整性，未测全帧性能。 |

### 外部资产

来源为 Khronos glTF-Sample-Assets 的 main 快照，全部输入哈希见 hashes.csv。只用于本地检查，仓库中只有自制样片。

- [FlightHelmet](https://github.com/KhronosGroup/glTF-Sample-Assets/tree/main/Models/FlightHelmet)（Public，Gary Hsu 转换，CC0）。入口 SHA-256 为 `c9c16c8b85749f62f38ec6069700e5388c6894d8e566f51a35cc270255402cd3`。外部 .bin 和 15 张贴图，6 个 Mesh，94,722 个三角形。
- [MetalRoughSpheres](https://github.com/KhronosGroup/glTF-Sample-Assets/tree/main/Models/MetalRoughSpheres)（© 2017 Analytical Graphics, Inc.，Ed Mackey，[CC BY 4.0](https://creativecommons.org/licenses/by/4.0/)，原始 GLB 未修改）。SHA-256 为 `450c05557b0823a10835e32c05caf77a7b175eba94516555c1c9bb084f563f01`。501,776 个三角形，可见金属度和粗糙度梯度。

## 验证边界

窗口输入由自动化发送，非人工操作。工具无法按住右键持续拖动，转动通过实际键盘路径验证。自动缩放、最小化恢复和最大化还原有独立证据。未验证其他设备、无序透明、完整 glTF 扩展或不可信远程内容。IBL、动画、蒙皮、Morph 和压缩未实现。基础透明按图元排序，对相交面存在局限。
