# 架构与同步约定

此文描述当前源码的实现和设计意图，不代表同步正确性或跨设备兼容性已获确认。审查边界见文末“已知限制与待核验项”；实际运行证据应独立记录在任务结果中。项目入口见 [AGENTS.md](../AGENTS.md)，验证方法见 [validation.md](validation.md)。

## 设备能力与选择策略

以下从 `VulkanDevice::suitable`、设备构造、`Texture` 构造和 `Renderer::findDepthFormat` 整理。设备筛选选取第一个 suitable 候选；纹理/Depth 检查发生在选定设备后，失败时没有重新选择 GPU 的流程。

| 项目 | 当前检查与启用/选择 | 失败与降级边界 |
| --- | --- | --- |
| API 与 Features | API >= 1.3；`samplerAnisotropy`、`sampleRateShading`、Vulkan 1.3 `dynamicRendering`、`synchronization2` 均必须支持，创建 Device 时全部启用 | 任一缺失则拒绝候选；没有关闭各向异性/采样着色或改用传统 RenderPass 的降级 |
| 必需设备扩展 | `VK_KHR_swapchain`，suitable 检查，Device 创建启用 | 缺失则拒绝候选 |
| 可选设备扩展 | 支持时启用 `VK_KHR_swapchain_mutable_format`，供捕获/覆盖层兼容用途 | 不支持仍允许选中；渲染器自身 Swapchain flags 为 0 |
| 图形/呈现队列族 | 同一族必须 queueCount > 0、支持 Graphics，且能呈现到当前 Surface；每个选中的不同族创建一条 queue | 不支持分离 Graphics/Present 队列族；Transfer 优先非 Graphics 族，其中优先非 Compute 族，找不到则回退 Graphics 族；上传实际仍使用 Graphics Queue |
| Surface | 格式和 PresentMode 列表非空；Swapchain 优先 BGRA8 SRGB/SrgbNonlinear，Present 优先 Mailbox | 格式回退列表首项，Present 回退 FIFO；列表为空则失败 |
| 纹理格式与 blit | RGBA8 SRGB 或 UNORM，optimal tiling。上传前要求线性过滤、BlitSrc 和 BlitDst | 选卡后检查，不满足时抛错。即使禁用 mip 也检查这些能力 |
| Depth 格式 | 按 D32Sfloat → D32SfloatS8Uint → D24UnormS8Uint 选择首个 optimal tiling 支持 DepthStencilAttachment 的格式 | 有格式回退；全部不支持则抛错，无关闭 Depth 的降级 |
| MSAA | 对 framebufferColorSampleCounts 与 framebufferDepthSampleCounts 取交集，从 64/32/16/8/4/2/1 选最高项 | 可选到 1x，渲染直接写 Swapchain、不建 MSAA Color；不逐一查询所选格式及 usage 的 image format/sample 组合，也没有附件创建失败后逐级重试；即使选到 1x，设备仍要求 sampleRateShading |

此表记录的是代码的检查范围；未检查的能力不等于已知不支持，也不等于已验证支持。

## 初始化与所有权

`main` 解析测试参数并创建 Application。其成员依声明顺序构造：Window → VulkanContext → VulkanDevice → Renderer → ResourceCache → MaterialLibrary → Camera → Scene → RenderObject 列表；析构按相反顺序。

| 所有者 | 拥有资源 | 借用及生命周期要求 |
| --- | --- | --- |
| Application | 上述模块 | 正常循环结束先 `device.waitIdle()`；不抛异常的析构函数也尝试 waitIdle 并记录失败，以覆盖 `run` 抛异常后、成员销毁前的收尾 |
| VulkanContext | RAII Context、Instance、DebugMessenger、Surface | Window 存活；Surface/调试对象先于 Instance 释放 |
| VulkanDevice | PhysicalDevice 包装、Device、Queue 包装、一次性 CommandPool | Context 存活；队列句柄本身不是独立销毁的 GPU 资源 |
| Renderer | Swapchain、FrameContext 列表、共享 MSAA/Depth 与阴影 Image/View、阴影 Sampler、Pipeline | 借用 Window/Device |
| ResourceCache | 稳定地址的 Mesh、Texture 缓存 | 借用 Device；资源保留到 Application 退出 |
| MaterialLibrary | 按完整材质描述复用的 Material | 借用 Device、Pipeline 的材质布局和 ResourceCache 中的 Texture |
| Scene | SceneObject、稳定 ObjectId 到 vector 下标的映射 | Mesh/Material 为非拥有借用；删除对象不释放 GPU 资源 |
| Swapchain | Swapchain、ImageView、每图像 renderFinished semaphore | `images_` 是借用句柄；不单独销毁实现拥有的 Swapchain Image |
| FrameContext | Camera Buffer、CommandPool/Buffer、imageAvailable、Fence | Device 存活；CommandBuffer 先于 Pool 释放 |
| Buffer / Image | Vulkan 资源及其 DeviceMemory | 资源先于内存释放；Buffer 先解除 mapping |
| ImageView | View | 不拥有底层 Image；View 应先释放 |
| Texture | Image、View、Sampler | 上传完成后才释放局部 staging；Sampler/View 先于 Image 释放 |
| Mesh | Vertex/Index Buffer | 构造阶段通过 staging 上传 |
| Material | 参数 Buffer、DescriptorPool、一个静态 DescriptorSet | 不拥有 Descriptor 指向的 Texture；Set 先于 Pool 释放 |
| RenderObject | Model Matrix | Mesh/Material 是非拥有指针，目标必须覆盖绘制与 GPU 使用期 |

MemoryAllocator 保存 Device 指针，查询 memory type 并直接分配 DeviceMemory；内存交给 Buffer/Image 持有。没有子分配、回收池、VMA 或延迟删除队列。新增异步资源替换时必须设计 GPU 完成后的释放时机。

## 场景与资源复用

Scene 是单线程更新的平面对象集合。`ObjectId` 为从 1 开始且在单个 Scene 生命周期内不复用的 `uint64_t`；对象存于 vector，映射表维护 ID 到下标，删除时用末项填洞并修正映射。外部长期保存 ID，不能跨容器结构修改保存 SceneObject 指针。`clear` 不重置 ID 计数。隐藏、删除和清空只影响后续 CPU 收集结果；空列表仍执行一次正常的清屏与 Present。

Transform 保存 position、四元数 rotation 和正 scale；写入时拒绝非有限值、零四元数及非正缩放。四元数先按最大绝对分量缩放、再计算长度并归一化，避免原始平方长度上溢或下溢。模型矩阵在收集可见对象时按 `T * R * S` 计算并按值放入 RenderObject。动画通过 ObjectId 读取并更新 Transform，只替换旋转，因此保留平移与缩放。

OBJ 路径中 ResourceCache 先用 `runtimeFile` 解析相对路径，再用 `unique_ptr` 保持 Mesh/Texture 地址稳定；只有构造完全成功才发布条目。Texture 的键是 weakly-canonical 路径，Mesh 的键还包含是否读取 OBJ 顶点颜色。MaterialLibrary 按材质参数、UV 选择和全部纹理地址查找相同的材质。缓存和材质库保留资源至 Application 退出。

默认场景加载海滨别墅、地块及复用 Mesh/Material 的棕榈和树篱。离线转换将源 OBJ 位置和法线旋转到 Z-up，保留材质 Kd，不烘焙方向光。地块使用 +Z 法线，保留地表色差。别墅的贴图和纯色三角形使用独立 Mesh，后者与地块共用白纹理。池水和玻璃使用不透明颜色。Application 在初始化时为庄园设置固定的起始视角与天空清屏色；Camera 保存起始视角供 `R` 重置。四物体演示默认使用四棱锥和方片，由 `--demo` 或 `--scene-test` 选择。

Mesh 按三角形角点读取法线，缺失或零向量使用按绕序计算的面法线，退化面使用 +Z 兜底。法线参与顶点比较和哈希，保留硬边。Vertex Shader 用模型线性部分的逆转置变换法线，支持非均匀缩放。世界空间法线经 location 2 插值后在 Fragment Shader 重新归一化。Application 持有指向太阳的世界空间单位向量，按 1/2 切换。原有 OBJ 不透明阶段在线性空间计算 `纹理 RGB × 顶点色 × (0.30 + 0.70 × max(dot(N,L),0) × visibility)`，保持纹理 alpha。

## 静态 glTF 与材质

`loadGltf` 用 fastgltf 解码 glTF/GLB，检查二进制范围并读出交错、稀疏及归一化属性。未选默认场景时取第一个。按父节点优先的顺序保存父下标、局部矩阵和世界矩阵，在根部绕 X 旋转 90°，将 Y-up 转成 Z-up。Application 保留节点记录，Scene 收集时以可编辑 Transform 左乘导入矩阵。导入矩阵不拆成 TRS，允许负缩放。运行期没有节点动画传播。

上传以资产规范路径和网格下标复用 Mesh。每个 Primitive 的索引在 CPU 上加上网格内顶点基址，因此绘制用 firstIndex、count 与零 vertexOffset。默认材质按图元选择，SceneObject 的材质覆盖优先。按三角形生成缺失面法线。需要法线贴图时按该槽 UV 生成缺失的 MikkTSpace 切线，再按完整角点属性重新索引。模型线性矩阵变换切线，逆转置变换法线。正交化后用 tangent.w 和模型行列式符号恢复副切线，镜像同步切换 FrontFace。双面绘制关闭剔除，背面翻转着色法线。

Application 以所有图元局部包围盒的八个角变换后的世界范围确定球心和半径。相机 home、裁剪和移动速度按半径配置。光空间以 1.05 倍半径为半宽，光源距中心两个半宽，近平面和远平面分别为一个和三个半宽。

glTF 上传使用内存图片。缓存键含源资产、image 下标、颜色空间、mag/min 和两个 wrap。基础色与自发光使用 SRGB，其余用 UNORM。缺图绑定白色，缺法线绑定平坦法线且把有效 scale 设为零。缺自发光时因子为零。MR 取 G 粗糙度和 B 金属度，AO 独立读 R，可与 MR 共图。UV 不沿用 OBJ 的 V 翻转。非 mip minFilter 只上传一级，其他按过滤设置读多级。

片元以基础色乘顶点色和因子。F0 在 0.04 与基础色之间按金属度插值。GGX、Smith 和 Schlick 组成直射 BRDF，阴影仅衰减直射，AO 按 strength 调制环境项，自发光独立相加。色调映射采用 x/(1+x)，sRGB 附件负责显示编码。没有环境反射或 HDR 中间附件。OBJ 使用原光照分支。

主阶段先绘制 OPAQUE 和 MASK。MASK 与阴影阶段共用 Alpha 测试，乘纹理、顶点和因子后小于 cutoff 则丢弃。Application 对 BLEND 按包围盒中心在相机前向上的投影从远到近稳定排序。Renderer 在同一个 Dynamic Rendering 区间切换为深度测试开、写入关的非预乘混合管线，随后 UI 和 resolve。无新附件或跨帧资源。相交透明几何不能保证逐像素顺序。

## 独立实例化对照

`--instance-test` 走 Application::runInstanceTest，跳过默认场景初始化与按时间更新的主循环。ResourceCache 持有棕榈 Mesh 和 Texture，MaterialLibrary 持有复用材质。Application 在 CPU 按行生成 T × R × S 矩阵，Renderer::prepareInstances 将连续矩阵一次写入 Renderer 持有的 HostVisible | HostCoherent Vertex Buffer。首次队列提交前完成写入，提交使先前主机写对设备可见，后续 VertexAttributeInput 读取，所有帧只读。无需 staging、额外 Barrier 或逐帧覆盖。退出等待设备空闲再释放缓冲。

压力模式的主管线用 instance_mesh.vert/frag。binding 0 沿用 72 字节网格顶点；顶点输入 binding 1 使用 eInstance，步长 64，location 4–7 分别读取 mat4 的四列 vec4，偏移 0/16/32/48。它与 Descriptor binding 独立。沿用 set 0 binding 0 的相机 UBO 前缀和 set 1 binding 0 的材质采样器，不增加 Set 或修改 Pool。保留布局中的模型推送区和阴影描述符，压力 Shader 不访问它们。阴影资源仍由共用初始化创建，但不录制阴影绘制、转换或采样。

Renderer::drawInstances 每帧绑定一次顶点与实例缓冲、索引缓冲和材质。逐棵路径使用 instanceCount=1、firstInstance=i，批量路径使用 instanceCount=N、firstInstance=0，实例取数从 firstInstance 对应的矩阵起步。计数在每个 draw 调用处累加，按帧清零。固定窗口测试遇到重建条件时中止，避免比较不同尺寸。庄园与旧演示仍使用原先的逐对象矩阵推送及以下两阶段流程。

### 可选实例化计时

`--instance-benchmark N NEW.csv` 沿用上述固定场景，只有该入口调用 Renderer::beginBenchmark。BenchmarkSchedule 控制先后次序，按提交序号索引样本，不使用交换链图像号或循环帧槽号。Renderer 预分配 CPU 记录和时间戳 QueryPool，960 次提交各占两个唯一槽。普通运行和第 5 步入口不创建该池，也不写时间戳。

- CPU 在 drawInstances 调用前后读取 glfwGetTimerValue，Windows 后端使用 QueryPerformanceCounter。区间包含网格、实例缓冲、索引和材质绑定、绘制循环与计数，排除帧 Set、管线绑定、UBO 写入、渲染开始结束、查询操作、Fence、提交、Present、输出与读回。
- GPU 在命令缓冲开头用 resetQueryPool 重置本次独占的两个槽。录制附件转换后，在 beginRendering 前用 writeTimestamp2 写 TopOfPipe，在 endRendering 后、Present 布局转换前写 BottomOfPipe。该区间覆盖主阶段，包括清屏、深度测试、绘制和 MSAA resolve。它可能包含流水线重叠、前序工作和同步等待，不能当作独占 GPU 执行时间或整帧延迟。
- 时间戳按 graphicsPresent 队列族的 timestampValidBits 掩码取模相减，再乘 timestampPeriod（纳秒）。有效位为零则只输出 CPU，GPU 列留空。假设单个区间短于一次完整计数周期。每个槽只写一次，沿用原帧 Fence，无新增逐帧等待。整档结束等待设备空闲后一次读取 64 位 ticks 及 availability，不用 WAIT 标志。查询未就绪时中止，避免把缺失结果当零。QueryPool 由 Renderer 持有，异常退出时也由 Application 析构先等待设备。

## 单方向光阴影

Renderer 在主绘制前用 Dynamic Rendering 从光源方向绘制最近深度。输入是相同的可见对象快照、位置、索引、模型推送和光矩阵。深度管线无颜色附件。阴影片元着色器对 MASK 采样基础色并裁剪。旧场景双面投影，glTF 跟随材质剔除，BLEND 不投影。Renderer 要求设备支持 D32_SFLOAT 的 optimal 深度附件与采样组合，固定 2048×2048、1×、单 mip 单层，清到 1，Less 测试，Store 保存。格式或尺寸不支持时初始化失败。图像与 View 由 Renderer 持有，最近邻非比较采样器使用白色边界。set 0 binding 1 为一个 Fragment CombinedImageSampler，帧布局由场景管线共用，所有帧 Set 初始化时都指向这张图，深度绘制只使用 binding 0。关闭阴影也生成图，仅跳过主画面的比较。

庄园和演示的光源相机从 (0,0,3) 沿指向太阳的单位向量退后 41，Z 向上。正交范围 ±24，近远面 1 和 81，投影翻转 Y，两阶段均用正高度 viewport。主顶点阶段把同一光矩阵乘世界位置，经 location 3 传入片元。除以 W 后只将 XY 从 [-1,1] 映射到 [0,1]，Z 保持 Vulkan 的 [0,1]。W 非正、深度出界或 UV 不在 [0,1) 时按全亮，边缘越界 tap 读深度 1。模式 0/1/2 对应全亮、中心比较、方形核内比较结果平均（默认 3×3，可调半径 0–3）；模式 3 直接显示原始正交深度。光源光栅偏移 constant 2、slope 1.75，接收端从参考深度减可调 Bias（默认 0.00005）。偏移降低斜面自阴影，也可能使接触阴影脱离，固定范围不保证远处地块覆盖。

阴影图由同一 Graphics Queue 跨帧共享，所有屏障只作用于 depth、mip 0、layer 0，队列族忽略。初次 Undefined → DepthAttachmentOptimal，源 None/None，目标 Early|LateFragmentTests/DepthStencilAttachmentRead|Write，开始清空与深度测试。提交成功后才记录已初始化。此后每帧：

- 深度绘制结束，DepthAttachmentOptimal → ShaderReadOnlyOptimal，Early|LateFragmentTests/DepthStencilAttachmentWrite → FragmentShader/ShaderSampledRead。让保存的深度对主阶段或调试采样可见（RAW）。
- 下一次绘制前，ShaderReadOnlyOptimal → DepthAttachmentOptimal，源 FragmentShader/ShaderSampledRead 和 Early|LateFragmentTests/DepthStencilAttachmentWrite，目标 Early|LateFragmentTests/DepthStencilAttachmentRead|Write。先等采样完成再清空（WAR），也约束上次存储到这次覆盖写（WAW），不依赖上一帧是否实际采样。帧槽 Fence 不能单独保证共享图安全。

退出时由 Application 等待设备空闲，Renderer 先释放帧 Set 和 Pool，再释放管线、阴影采样器、View 和图像。Swapchain 尺寸变化不改变光源投影或阴影图大小。

## 每帧流程

1. Application 轮询事件，按 delta time 更新 Camera，按 ObjectId 更新动画；Scene 收集可见对象的模型矩阵快照并调用 `Renderer::drawFrame`。
2. 选择 `frames_[currentFrame_]`，等待其 Fence，保证该帧槽的旧提交完成。
3. `Swapchain::acquire` 使用此帧的 imageAvailable；OutOfDate 时重建并返回，尚未 reset Fence。Success/Suboptimal 时取得独立的 imageIndex。
4. CPU 写入本帧 Camera UBO，然后 reset CommandBuffer 并录制。
5. 先执行下述光空间深度阶段并切换到采样布局。随后 Swapchain 图像转 ColorAttachmentOptimal；共享 MSAA（存在时）及 Depth 附件也设置相应布局和依赖。
6. `beginRendering` 清屏、清深度。MSAA > 1 时写多采样颜色并 average resolve 到 Swapchain；1x 时直接写 Swapchain。Depth 总是启用。
7. 绑定 Pipeline、动态 Viewport/Scissor 和本帧 set 0。遍历对象，绑定 Vertex/Index Buffer、材质 set 1，Push Model Matrix，`drawIndexed`。深度调试模式改用居中正方形视口和全屏三角形，只绑定 set 0。
8. `endRendering`，Swapchain 图像转 PresentSrcKHR，结束 CommandBuffer。
9. 在提交前 reset Fence；`graphicsQueue.submit2` 等待 imageAvailable，信号 renderFinished[imageIndex] 和本帧 Fence。
10. Present 等待 renderFinished[imageIndex]；Present OutOfDate/Suboptimal 或 resize 标记触发重建。最后循环 frameIndex。

acquire 返回 Suboptimal 本身在当前代码中不立即触发重建；后续重建条件见第 10 步。测试的帧计数是 Application 循环次数，不是保证成功呈现的图像数。

## 在途帧、Descriptor 与同步

默认 `VR_FRAMES_IN_FLIGHT=2`。Swapchain 请求至少 3 张图像，并服从设备 min/max，实际数量由创建结果决定。两者没有一一对应关系。

| 索引 | 资源 | 复用依据 |
| --- | --- | --- |
| frameIndex | CommandPool/Buffer、Camera UBO、imageAvailable、Fence、相机 Set | 等待该帧 Fence 后才改写 UBO、重录命令 |
| imageIndex | Swapchain Image/View、renderFinished | acquire/Present 图像循环；不能仅凭某帧 Fence 就推断 Present 已消费 semaphore |
| 无逐帧索引 | MSAA Color、Depth 和阴影图 | 同一 Graphics Queue 上提交，使用附件 Barrier 约束跨帧访问；不是每帧独立附件 |

Camera UBO 为 HostVisible | HostCoherent 并持续 mapping。CPU 在等待该槽旧 Fence 之后、新提交之前一起写入矩阵、光向和模式。Vertex Shader 读取矩阵，Fragment Shader 读取光向和模式。`Buffer::write` 只有 memcpy，没有 non-coherent flush；新增非 coherent 映射必须补 flush/invalidate 规则。

set 0 / binding 0 是一个 Vertex | Fragment UniformBuffer，Renderer 按在途帧持有 F 个 Set，初始化时绑定对应 FrameContext 的 Buffer，range 为 sizeof(CameraUniform)。std140 的 view、projection、toSun (vec4，w 保留)、lightVP、shadowMode (uint) 偏移为 0/64/128/144/208，后接 debugView、radius、bias、ambient、direct（偏移 212/216/220/224/228，前两项 int，其余 float），总大小 240 字节。Model mat4 仍为 64 字节 Vertex Push Constant。Vertex location 0/1/2/3/8/9 为 position、RGBA、UV0、normal、tangent、UV1，偏移 0/12/28/36/48/64，步长 72 字节。

set 1 的 binding 0–4 依次为基础色、法线、金属粗糙度、遮蔽、自发光，均为 Fragment CombinedImageSampler，各 1 个。binding 5 是 1 个 Fragment UniformBuffer。每个 Material 的池分配 5 个采样器描述符和 1 个 UBO 描述符，仍为一个 Set，总 Set 数 F + M。80 字节 std140 参数按 16 字节排列，依次为基础色、自发光与金属度、粗糙度/法线强度/AO 强度/阈值、前四槽 UV 索引、末槽 UV/Alpha 模式/双面/PBR 标志。HostCoherent Buffer 创建时写入，随后一次写全 Set。DescriptorSet 仅引用资源，不延长资源寿命；当前无 update-after-bind，静态材质 Set 创建后不更新。

| 依赖 | 写入方或先行操作 | 读取方/后续操作 | 当前机制 |
| --- | --- | --- | --- |
| Swapchain 可用 | 呈现系统归还图像 | ColorAttachmentOutput 写入或 resolve | acquire binary semaphore，submit 等待 stage 为 ColorAttachmentOutput |
| 共享 MSAA 复用 | 前次 ColorAttachmentOutput 写 | 本次 ColorAttachmentOutput 写 | ColorAttachmentWrite → ColorAttachmentWrite Barrier，WAW |
| 共享 Depth 复用 | 前次 Early/LateFragmentTests 深度写 | 本次 Early/LateFragmentTests 深度读写 | DepthStencilAttachmentWrite → Read / Write Barrier |
| 渲染到呈现 | ColorAttachmentOutput 写 Swapchain | 呈现系统消费 | 布局转 PresentSrcKHR；signal stage AllCommands；Present 等待 renderFinished |
| 帧槽复用 | 旧 Graphics 提交 | CPU 改写 UBO/重录 CommandBuffer | 每帧 Fence |

附件每帧 clear，旧布局使用 Undefined 表示丢弃旧内容；这不表示可以忽略旧 GPU 操作，尤其共享 MSAA/Depth 的写后写依赖。需要保留历史内容的新 Pass 不可直接照抄 Undefined/clear。

当前 Present 布局转换的目标 stage 为 BottomOfPipe、目标 access 为空；呈现等待还依赖 semaphore，不能把 BottomOfPipe 当作呈现读取访问类型。普通 Validation 零错误不代表上述同步已经过显式同步验证器全面检验。

## 资源上传与 Mipmaps

Mesh 使用 CPU OBJ 或 glTF 数据 → HostVisible|HostCoherent staging → DeviceLocal Vertex/Index Buffer。`Buffer::copyTo` 在同一次 Graphics 提交中对目标 [0, byteCount) 录制 BufferMemoryBarrier2。Transfer/TransferWrite → VertexInput/VertexAttributeRead | IndexRead 建立 RAW 依赖，队列族忽略，无图像布局。

局部 Fence 负责 CPU 回收 staging 的时机。GPU 使用目标范围的依赖由上述屏障建立。

若新增异步上传，还需单独设计提交间等待、内存可见性、队列族所有权和 staging 回收，不沿用未经审查的同步结论。

Texture 通过 stb_image 加载常用格式，并为轻量验收资产额外支持严格的 ASCII P3 PPM；旧资产转为 RGBA8 SRGB，glTF 按槽选择 SRGB 或 UNORM，创建 TransferSrc|TransferDst|Sampled Image。所有 mip 先转 TransferDst；copy 写 mip 0。逐级将上一级从 TransferDst 转 TransferSrc（TransferWrite → TransferRead），blit 读取上一级并写下一级，随后将已用作源的级别转 ShaderReadOnly（TransferRead → Fragment ShaderSampledRead）。最后一级从 TransferDst 转 ShaderReadOnly（TransferWrite → Fragment ShaderSampledRead）。解释此链时应同时说明初始 copy/blit 写入和中间 blit 读取，不能只看最后一个 Barrier 就遗漏生产者。

`immediateSubmit` 在 Graphics Queue 提交一次性命令并用局部 Fence 阻塞等待。Transfer Queue 当前未参与。`Image::transition` 使用 QueueFamilyIgnored，且 Buffer/Image 使用 Exclusive Sharing；该封装没有跨队列族 ownership transfer 接口。新增异步 transfer 不能直接沿用而不扩展 release/acquire 和 semaphore。

## 调试视图与面板

[首期设计](plans/2026-12-17-debug-system-v1.md)列出原九种视图。glTF 另加法线图、金属度、粗糙度、AO、自发光、UV1 和 Alpha 共七项。Renderer 持有 DebugSettings，主线程在录制前编辑。应用经帧槽 Fence 等待后写入 CameraUniform，普通场景的顶点、片元与阴影顶点声明同步，实例化仍只读取前缀。交互深度视图独立于阴影算法。其他诊断输出在主片元阶段选择，不改变场景描述符、共享阴影图访问或上传路径。

VR_ENABLE_DEBUG_UI 默认 AUTO，仅 Debug 链接。交互及专用调试测试由 Application 启动 Renderer 内的 DebugUI。GLFW 后端串接回调，保留 Window 用户指针。事件轮询后开始 UI 帧，分别屏蔽相机键盘和鼠标输入，弹出菜单存在时也屏蔽相机按键。面板显示上一轮场景统计，UI draw 不计入。DebugOverlay 在主绘制之后、endRendering 之前录制，使用相同颜色、深度格式和采样数，关闭深度测试与写入，颜色混合后使用原 Resolve 和 Present 路径。

后端拥有独立 Pipeline Layout 和容量 32 的池，字体使用其 set 0 binding 0 的单个 Fragment CombinedImageSampler，由后端创建或更新纹理时写入。后端缓冲轮转数取 2、在途帧数、实际交换链图数的最大值，避免覆盖仍在使用的绘制数据。重建在设备空闲后重新初始化 Vulkan 后端，保留 GLFW 与 UI Context。Application 析构先等待设备，Renderer 内 UI 依次关闭 Vulkan、GLFW 后端和 Context，设备、窗口在此期间存活。

## 重建边界

`Renderer::recreateSwapchain` 等待 framebuffer 非零（关闭时允许返回），Device waitIdle，释放共享颜色/深度 View 再释放 Image，调用 Swapchain 重建，再创建附件并重新创建 Graphics Pipeline。

Swapchain 重建保留局部 old Swapchain 直到新 Swapchain 创建完毕；更新图像、View、每图像 renderFinished。FrameContext、Camera UBO、Material Set、Mesh、Texture 保留。Pipeline::recreate 替换主画面、不透明与混合变体和深度调试管线，固定阴影管线与阴影资源保留，保留 DescriptorSetLayout/PipelineLayout，所以既有 Material Set 继续匹配。新增尺寸相关离屏附件要加入这一重建路径；新增不兼容布局需重新建立相关 Descriptor，而非仅重建 Pipeline。

## 扩展范围

已有平面 Scene、稳定运行期 ObjectId、独立 Transform/可见性、多 Mesh/Texture/Material 缓存、深度、MSAA、Mipmaps 和自由飞行相机。普通主画面每个可见 Primitive 一次 draw，光空间跳过 BLEND。`--scene-test` 在原四物体演示中检查 CPU 不变量和分步场景操作，画面按验证文档检查。

构建由 CMake 显式列出 `.cpp`，编译部署 textured_mesh、shadow、depth_debug 和 instance_mesh 共八个 Shader。第三方库来自项目内 deps。上述流程说明当前实现范围；功能接入规则由 AGENTS 维护。

## 已知限制与待核验项

| 项目 | 当前实现/已知限制 | 正确性审查或验证状态 |
| --- | --- | --- |
| Buffer 上传同步 | Graphics copy、目标缓冲屏障和主机 Fence 等待 | 不包含跨队列上传或部分覆盖更新 |
| 共享附件与 Mipmap Barrier | MSAA/Depth 跨帧共享，纹理逐级 blit/布局转换 | 已确认代码序列；完整依赖链仍需审查，显式验证运行范围见[调试任务记录](plans/2026-12-17-debug-system-v1.md) |
| 能力与回退 | 纹理 blit 检查、格式/usage/sample 组合检查和失败回退范围见设备表 | 跨设备兼容性未验证；已识别检查范围，不等同于已证实运行缺陷 |
| 资源销毁 | 正常 run 结束 waitIdle；没有通用延迟删除机制 | 异常退出时 GPU 在途资源释放安全性待审查和测试 |
| 队列与内存扩展 | Transfer Queue 未参与上传；Image Barrier 无族间转移接口；Buffer::write 无 non-coherent flush | 异步跨族上传、non-coherent 写入不能宣称已支持 |
| 测试覆盖 | 内置模式自动缩放/限时，无画面断言 | 历史运行不覆盖本次状态、所有设备或视觉正确性；证据边界遵循 validation |
