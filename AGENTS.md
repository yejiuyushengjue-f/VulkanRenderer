# VulkanRenderer 项目说明

本文件是长期开发入口。实现事实以当前源码为准；修改代码后同步维护对应文档。

## 文档入口

- [开发工作流](docs/workflow.md)：按影响和契约风险选择 S/M/L。只读免写，S 在对话中简述，M 合并确认 Spec 和 Plan，L 先确认 Spec 再确认 Plan。
- [docs/architecture.md](docs/architecture.md)：渲染流程、资源所有权、在途帧、Descriptor 和同步约定。涉及渲染、资源生命周期或同步的修改，先阅读此文。
- [docs/validation.md](docs/validation.md)：构建命令、日志与画面检查、验证证据要求。
- [docs/plans/](docs/plans/)：M/L 任务的方案与验证记录。方案不作为已实现功能的证明。
- [README.md](README.md)：运行方式、配置项和用户控制。

## 技术基线

- C++20；Vulkan-Hpp `vk::raii`，动态分发配置。主要实现不是原始 C API；GLFW Surface 创建处使用 C API 互操作并接管为 RAII 对象。
- 应用 API 基线为 Vulkan **1.3**，Shader 为 GLSL **450**，编译为面向 Vulkan 1.3 的 SPIR-V；SDK 安装版本不等于应用 API 基线。
- 当前使用 Dynamic Rendering、Synchronization2（`submit2`、`pipelineBarrier2`）、binary semaphore 和 fence。
- 设备能力要求、功能范围和同步实现集中维护在 [architecture.md](docs/architecture.md)；其中的实现描述不表示已经验证正确。

## 代码入口

| 工作 | 入口 |
| --- | --- |
| 程序入口、对象组装、主循环 | `src/main.cpp`、`src/Application.hpp/.cpp` |
| 窗口、输入、缩放标记 | `src/Core/Window.cpp` |
| Instance、Validation、Surface | `src/Core/VulkanContext.cpp` 构造函数 |
| GPU 筛选、Device、Queue、上传提交 | `src/Core/VulkanDevice.cpp`：构造函数、`suitable`、`immediateSubmit` |
| 内存与通用资源 | `src/Resource/MemoryAllocator.cpp`、`Buffer.cpp`、`Image.cpp`、`ImageView.cpp` |
| 模型和纹理上传 | `src/Resource/Mesh.cpp`、`Texture.cpp` |
| 逐帧资源 | `src/Core/FrameContext.cpp` |
| 帧调度、命令录制 | `src/Render/Renderer.cpp`：`drawFrame`、`recordCommands` |
| Swapchain 重建 | `Renderer::recreateSwapchain` → `Swapchain::recreate/create` |
| Pipeline、Descriptor | `src/Render/Pipeline.cpp`、`Material.cpp` |
| 相机与场景对象 | `src/Scene/Camera.cpp`、`RenderObject.hpp` |

详细调用顺序与生命周期见 [architecture.md](docs/architecture.md)。

## 实现约定

- 沿用 `Buffer`、`Image`、`ImageView`、`Texture`、`Mesh`、`MemoryAllocator` 和 Vulkan-Hpp RAII。
- 明确资源所有者及借用关系，保持依赖对象的生命周期；RAII 不代替 GPU 完成等待。所有权表见架构文档。
- 保持 `frameIndex` 与 `imageIndex` 分离；修改并发、上传或资源复用方式前，按架构文档审查依赖和待核验项。
- 新资源进入 Resource，新管线/绘制流程进入 Render，由 Application 组装场景；新增 `.cpp` 注册到 CMake 的 `RENDERER_SOURCES`。新增 Shader 同时补充编译、依赖和部署规则。
- 资源路径使用 `runtimeFile`，配置使用 CMake cache 和生成的 `RendererConfig.hpp`。不写死开发机路径，不直接修改生成文件。不要随意改动 `deps/`。
- 新 Pass 的详细设计先放入 `docs/plans/`，说明输入输出、附件格式/尺寸/采样数、所有者、录制位置、重建与销毁规则；完成后将稳定事实更新到 architecture 文档。

## 验证与学习要求

- 按当前 Shell 选择 [validation.md](docs/validation.md) 对应命令：PowerShell 使用原生 CMake 命令，Bash 使用脚本。按该文档的修改范围矩阵选择检查项；未执行的必要检查须报告原因，不得标记为通过。
- 新增 Pass 时解释它解决什么问题、读取什么、写入什么；这里的 Pass 指逻辑绘制阶段，不自动表示新增 `VkRenderPass`。
- 新增 Descriptor 时解释 set/binding/type/count/stage、资源归属、更新时机，并同步 GLSL、Pipeline Layout、Pool 和 Material 写入逻辑。
- 新增 Barrier 时逐项解释资源和子资源范围、旧/新 layout、写入方与读取方、stage/access，以及 RAW/WAR/WAW 依赖。只有覆盖写时说明下一写入方；不要把所有依赖都描述成读写依赖。
- 使用短注释或任务方案解释设计原因；代码读者应能追踪 CPU 写入、GPU 上传、Shader/附件访问和 Present 的衔接。

## 事实与报告要求

- 分别标注“源码已实现”“计划/建议”“实际验证”“未验证/推测”。实现描述、正确性审查和运行证据是不同结论，不可互相代替。
- 按 [validation.md](docs/validation.md) 记录验证证据与局限；旧测试不能冒充本次执行，零日志计数不能代替未启用的验证或未执行的画面检查。
- 任务临时状态、当时环境和执行结果只写入任务记录。实现细节集中在 architecture，验证方法集中在 validation，避免在本文件重复维护。
