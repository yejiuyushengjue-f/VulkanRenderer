# 构建与验证

入口：[AGENTS.md](../AGENTS.md)。命令从独立 VulkanRenderer 根目录执行；工具由 PATH 或显式环境配置提供。需要 CMake >= 3.29、支持 C++20 的编译器、Ninja、含 glslc 和 Vulkan-Hpp 头文件的 Vulkan SDK，以及满足项目 feature 要求的 GPU/驱动。

## 构建命令

PowerShell，使用独立 Debug/Release 缓存：

```powershell
cmake -S . -B build-debug -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build-debug
.\build-debug\VulkanRenderer.exe --smoke-test
.\build-debug\VulkanRenderer.exe --validation-test
.\build-debug\VulkanRenderer.exe --scene-test

cmake -S . -B build-release -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build-release
.\build-release\VulkanRenderer.exe --smoke-test
```

Git Bash/MSYS2：

```bash
BUILD_DIR=build-debug BUILD_TYPE=Debug bash ./run.sh --smoke-test
BUILD_DIR=build-debug BUILD_TYPE=Debug bash ./run.sh --validation-test
BUILD_DIR=build-debug BUILD_TYPE=Debug bash ./run.sh --scene-test
BUILD_DIR=build-release BUILD_TYPE=Release bash ./run.sh --smoke-test
```

run.sh 默认 Ninja、Debug 和脚本旁 build，转发所有位置参数给可执行文件。它支持环境变量 CC/CXX（由 CMake 首次配置读取）、CMAKE_COMMAND、CMAKE_GENERATOR、CMAKE_MAKE_PROGRAM。改变编译器/生成器时使用新的构建目录。脚本当前只在 build 根目录找可执行文件，因此不要把可配置 generator 当作已支持 Visual Studio/Ninja Multi-Config 的自动运行；多配置输出需手工从配置子目录运行。

脚本通过 `--parallel` 将默认并发限制为 2，`CMAKE_BUILD_PARALLEL_LEVEL` 可指定正整数覆盖。出现 `cc1plus.exe: out of memory` 时用 `CMAKE_BUILD_PARALLEL_LEVEL=1 ./run.sh --smoke-test` 继续构建，无须删除缓存。PowerShell 原生构建可用 `cmake --build build-debug --parallel 1`。这只能降低同时编译的内存需求，不保证任意系统内存压力下都能成功。

编译器不在 PATH 时通过 `-DCMAKE_C_COMPILER` / `-DCMAKE_CXX_COMPILER` 指定本机实际路径。按当前 Shell 选择上述命令，不要求 PowerShell 为构建而切换到 Bash。命令列表是可选操作，不表示每次修改必须执行全部命令。

## 通用检查与按范围触发的检查

每次修改都核对相关事实、接口和文档，并记录实际执行与未执行的检查。影响运行行为的修改检查构建退出状态及相关运行日志；影响渲染行为的修改进行 Debug 日志和相关视觉检查。纯文档修改只检查事实、链接和格式。

| 修改范围 | 必要检查 | 触发说明 |
| --- | --- | --- |
| 纯文档 | 事实、链接、格式 | 不要求构建或 GPU 运行 |
| Shader / 材质 | Shader 编译、Debug 日志、相关视觉效果 | 新增/修改 Shader 接口时核对 Descriptor 和 Pipeline ABI；修改依赖规则时叠加构建检查 |
| 同步 / 资源生命周期 | 相关构建、Debug 日志和视觉检查，加显式同步验证、持续运行、退出路径 | 覆盖正常退出及受改动影响的异常退出；无需无条件遍历所有相机操作 |
| Swapchain / 尺寸相关资源 | 相关构建、Debug 日志和视觉检查，加连续缩放、最小化恢复、比例变化 | 改动共享附件或释放时机时叠加同步/生命周期检查 |
| 构建 / 资源路径 | 干净构建、增量构建、部署结果、从其他工作目录启动 | 影响 Shader 或运行输出时叠加对应渲染检查 |
| 相机 / 输入 / FPS | 相关构建、Debug 日志，受影响的移动、视角、重置或标题表现 | 仅修改相关功能时检查对应控制；投影/尺寸联动时叠加比例变化检查 |

跨范围修改取相关行的并集。Release 回归在修改构建配置、优化相关行为、Debug/Release 条件代码或发布产物时触发。未能完成必要检查应记录原因和剩余风险，不能把矩阵当成已经执行的记录。

## 检查方法与判定边界

1. Debug 启用 `VK_LAYER_KHRONOS_validation`；缺少此层会直接失败。检查构建/Shader 编译退出状态，以及整个运行到进程退出的 stdout/stderr。
2. 检查 `GPU: ... | MSAA: ...x`、`[Vulkan validation]` 和 `Validation warnings: ..., errors: ...`；不得有未解释的新 warning、error、VUID、Fatal 或崩溃。当前错误计数非零使程序失败，warning 不自动使退出码失败。
3. 日志汇总在 Application::run 返回前打印，之后仍会析构资源，必须检查汇总后的输出。Release 根据 NDEBUG 关闭验证层；Release 零计数不能证明验证层通过。
4. Debug `--smoke-test` 默认运行 180 次主循环，第 30/90 次改变窗口到 1280×720、1024×768。`--validation-test` 默认运行约 60 秒并执行同样两次自动缩放。默认值可由 CMake cache 改写；报告中注明实际值。两者不自动检查最小化、相机输入或像素正确性。
5. 视觉检查按受影响效果选择：模型/纹理显示、UV/颜色、遮挡、远处纹理闪烁或 MSAA 边缘。相机/输入修改才检查相关旋转、WASD/QE、Shift、右键视角、R、Esc；标题修改才核对 FPS。只根据日志不能宣称画面正确。
6. 尺寸相关修改连续缩放、最小化/恢复，观察黑屏、拉伸、附件尺寸不匹配、卡死和退出异常；改变屏幕比例后确认相机投影随之更新。
7. 构建/资源路径检查包含干净构建、增量编译、SPIR-V/资产部署和从其他工作目录启动。新增 Shader include 要额外审查依赖规则。
8. `--scene-test` 默认运行 180 帧，自动检查 Transform（含大幅值四元数）、资源复用和 ObjectId，并按阶段断言隐藏、恢复、材质引用、删除失效、全部扩容 ID、空场景、清空后 ID 不复用及资源数量不变。阶段状态必须依次完成第 30、45、60、75、90、91 帧的操作；提前结束会明确失败。其日志计数不能代替纹理、几何及深度遮挡的画面检查。

同步修改还应通过本机 Vulkan SDK 的层配置工具显式开启 Synchronization Validation，并记录启用方法/配置和运行日志。当前源码只开启普通层和 Debug Messenger，没有显式请求这一额外验证功能；不能假定默认已经开启。无法启用时明确记录未验证项。

## 怎样记录证据

- 任务结果至少写明：日期、变更范围、命令与配置、GPU/工具链、退出码、warning/error 数量、观察到的画面、未执行的检查及原因。无法观察画面就写“未检查画面”，不要以程序未崩溃代替。
- 分开记录源码核对、同步规则审查和运行测试；每项结论附范围及依据。开启验证层、普通 Validation 零日志、显式 Synchronization Validation 通过是不同事实。
- 当时的环境、实际执行结果和遗留问题写在对应任务记录，日志或截图有存档时提供入口。方法文档不重复维护具体任务结果。
- 历史摘要若无原始日志，应注明来源和局限；不能作为当前代码回归通过的证明。

纯文档修改只检查事实、链接和格式，除非出现新的实现疑点需要验证，不要求重复完整 GPU 构建。不要为验证文档而修改渲染源码。

## 调试系统

在独立构建目录检查 Debug AUTO、Debug OFF、Release AUTO。对生成的八个 SPIR-V 使用 `spirv-val --target-env vulkan1.3`。支持该配置的 SDK 可在单独 PowerShell 进程设置 `$env:VK_LAYER_VALIDATE_SYNC="1"`，检查 SDK 层设置、完整输出和退出状态。截图运行单独记录注入层消息。

运行 `.\build-debug\VulkanRenderer.exe --debug-test`，共 200 次主循环，前 180 次每 20 次切换一个视图，按冒烟配置缩放。启用面板时向 ImGui 注入 F1 并检查显隐。用 SDK 截图层 VK_LAYER_LUNARG_screenshot 设置 VK_SCREENSHOT_FRAMES 为 10,30,50,70,90,110,130,150,170,182,187,192,198，核对[视图表](plans/2026-12-17-debug-system-v1.md)、硬阴影、宽核、高偏移和恢复默认值。循环号和呈现号在跳帧时可能不同。关闭面板构建只测试视图。

交互另查 F1–F3、1–6、滑块、重置、面板内右键与场景右键、连续调整窗口、最小化恢复和退出。检查面板不遮挡时默认光照、镜头与测试输出。区分 ImGui 队列注入和实际 GLFW 输入。回归原有自动测试和两档实例化，基准计时不含 UI。

## 静态 glTF

使用新输出目录，保留验证日志和原始截图。CPU 检查需要 Python 3，像素检查还需 Pillow 和 SDK 的 VK_LAYER_LUNARG_screenshot。像素探针以默认窗口和 sRGB 交换链为基准。

```powershell
python tools/test_gltf.py build-debug/VulkanRenderer.exe artifacts/gltf-cpu
$env:VK_LAYER_VALIDATE_SYNC="1"
.\build-debug\VulkanRenderer.exe --scene assets/gltf/TestScene.glb --smoke-test
.\build-debug\VulkanRenderer.exe --scene assets/gltf/TestScene.gltf --validation-test
python tools/test_gltf.py build-debug/VulkanRenderer.exe artifacts/gltf-pixels --gpu
```

- `--gltf-check FILE` 仅解析 CPU 数据，打印节点、层级变换、共享网格和生成属性计数。脚本比较两种封装，测试稀疏、错误范围、非法索引和冲突 CLI。用 `python tools/generate_gltf_test.py` 可重建自制样片。
- `--material-test FILE` 在固定机位每十次循环换一项视图，不显示面板。脚本读取第 5 到 155 帧、间隔 10 帧。核对 sRGB 中灰和线性 ORM 经显示编码的差异、缺省值、UV、法线方向和强度、AO、各通道、遮罩投影、透明排序、过滤与寻址。空白或只读到清屏色不能判定通过。截图层带来的 General 消息与纯同步测试分别统计。
- 从不同目录运行含空格绝对路径及程序旁相对路径，检查依赖丢失的诊断和退出码。另用 [FlightHelmet](https://github.com/KhronosGroup/glTF-Sample-Assets/tree/main/Models/FlightHelmet/glTF) 的外部资源版本及 [MetalRoughSpheres](https://github.com/KhronosGroup/glTF-Sample-Assets/tree/main/Models/MetalRoughSpheres/glTF-Binary) 的 GLB 检查材质和取景。记录来源、版本或哈希及许可，勿将第三方大模型打包进程序。
- 交互时查看实物轮廓、金属反射、不同粗糙度的高光和阴影。测试 J/L、I/K 转动，D 平移，R 恢复，1–6 和 F1–F3，展开材质视图列表时相机应停止响应。检查缩放与最小化恢复。同步验证覆盖旧场景与外部资产，记录完整日志和退出状态。

## Windows MinGW GCC 启动检查

构建后以 `objdump -p <exe>` 查看 DLL Name，确认没有 libstdc++、libgcc_s 或 libwinpthread 的动态依赖。保留原 PATH，从资源管理器双击或使用 ShellExecute 无参数启动，确认标题刷新、场景出现且可正常关闭。Vulkan Loader 仍由系统提供。更换工具链或链接选项时复查 Debug 和 Release。
