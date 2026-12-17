# 调试系统 V1 · 光照与阴影诊断

**完成状态：源码已实现，自动验证及截图检查已完成，人工交互检查待补。** [长期设计](2026-12-17-debug-system-design.md) · [架构](../architecture.md) · [验证方法](../validation.md)

## 基线和目标

改动前已有异常检查 require、普通验证层与 Debug Messenger、标题栏帧率、深度全屏管线、固定机位日照与阴影测试、独立实例化基准。诊断阴影时仍需改 Shader 才能看到法线、比较结果与投影坐标。首期目标是在同一视角逐层检查，从控件切换到画面反馈无需重编译。

示例：右侧光下按 5，按 F1 选 Shadow Visibility，观察伞影。保持相机不动，把半径从 1 改到 3，再逐步增加 Bias，观察阴影边缘和接触处。按 6 检查写入的原始深度，F3 返回合成结果。Restore defaults 同时恢复光向、算法、参数和视图，相机单独重置。

## 实现与接口

| 模块 | 数据与时机 |
|---|---|
| Application | 维护光向和算法，事件处理后更新面板，再处理未被捕获的输入。汇集上一轮 DrawCounts、可见列表大小和当前资源数 |
| DebugSettings | Renderer 持有，应用在 drawFrame 前编辑。单线程录制期间不修改，帧槽可用后复制进 UBO |
| DebugStats | 按值传递，不持有资源指针。Main 包含深度可视化全屏绘制，不计 ImGui，获取图像失败可返回零计数 |
| DebugUI | Renderer 内成员，持有 Context 和 GLFW 后端，借用窗口、设备、VulkanContext 和交换链。保存 120 个主循环间隔，FPS 使用 ImGui 平滑值 |
| DebugOverlay | UI 内成员，封装 Vulkan 后端和专用池，最后录制到当前主颜色附件 |
| Camera / Window | 提供位置、朝向、复位和分设备输入屏蔽。鼠标被 UI 捕获时释放右键锁定并重置首个采样 |

采用 [Dear ImGui v1.92.5](https://github.com/ocornut/imgui/tree/v1.92.5) 核心、GLFW 和 Vulkan 后端，保留[许可证](../../deps/imgui/LICENSE.txt)。CMake AUTO 只在 Debug 链接，ON/OFF 强制覆盖。关闭 UI 仍保留轻量视图和快捷键。面板不写 ini，使用英文内置字体，无外部资源路径。

### 显示语义

| 值 | 视图 | 读取与解释 |
|---|---|---|
| 0 | Final | 底色乘 (环境光 + 直接光 × N·L × 可见度) |
| 1 | Albedo | 采样颜色乘顶点色 |
| 2 | World Normal | 单位世界法线映射到 [0,1] |
| 3 | UV | 纹理坐标小数部分写入 RG |
| 4 | N.L | 截断为非负的法线与光向点积 |
| 5 | Shadow Map | 独立全屏三角形，显示光源正交深度 |
| 6 | Shadow Visibility | 白色受光，黑色遮挡，灰色为部分可见。关闭算法时全亮 |
| 7 | Light Space UV | 光投影 XY 经齐次除法再映射，R/G 表示 U/V |
| 8 | Light Space Depth | 接收表面经齐次除法的 Z，尚未减 Bias |

最后两项中 W 非正、深度超出 [0,1] 或 UV 落在 [0,1) 外显示洋红。背景保留清屏色。旧 ShadowMode::Depth 仅兼容现有脚本，交互按 6 保留算法。

| 参数 | 默认 | 约束 |
|---|---|---|
| 光向 | normalize(-0.3,-1,0.75) | 分量 [-1,1]，拒绝零向量及接近 Z 轴的退化输入，再归一化 |
| 环境光 / 直接光 | 0.30 / 0.70 | [0,1] / [0,2] |
| 接收端偏移 | 0.00005 | [0,0.005]，从参考深度减去 |
| 算法 / 半径 | PCF / 1 | Off、Hard、PCF。半径 0–3 对应 1–49 次比较，Hard 恒取中心 |

阴影尺寸、光栅偏移和 MSAA 固定。改变前两者分别要替换图像与描述符、调整阴影管线或启用动态状态。MSAA 改动还需同步主附件、主绘制及 UI 管线。

### GPU 接入与生命周期

详见[架构](../architecture.md)。使用主绘制的动态渲染区间，无新增 VkRenderPass。UI 输入为绘制列表、字体采样及目标颜色，输出为混合后的主颜色。深度视图结束后也绘制面板。格式取交换链，尺寸取当前 extent，采样数与主附件一致，深度格式随主管线，UI 不写深度。已有 Resolve 和 Present 转换覆盖最终颜色。

场景 UBO 扩展至 240 字节，仍在 Fence 后写入。无新增场景 Descriptor、附件或手写 Barrier。UI 后端独立分配字体描述符并处理纹理上传。重建先等待设备空闲，重启 Vulkan 后端并保留 Context 和参数。退出由 Application 先等设备，UI 清理后端、Context，再释放所借用的设备和窗口。若初始化失败走异常退出与成员清理。

## 实际验证 · 2026-12-17

[证据目录](../../artifacts/2026-12-17-debug/)包含构建、运行、SPIR-V 日志和抓图。Windows PowerShell、Ninja、MinGW、RTX 5060 Laptop GPU、8× MSAA。首次启动因 PATH 优先加载 Anaconda 的 MinGW 运行库失败，改用构建工具链 bin 优先的进程环境后运行。

- Debug AUTO、Debug OFF、Release AUTO 构建成功。后两者冒烟退出 0，Release 不启用验证层。七个 SPIR-V 经 spirv-val --target-env vulkan1.3 检查通过。
- 设置 VK_LAYER_VALIDATE_SYNC=1，执行 debug、smoke、scene、sun、shadow、instance 100/1000、validation。见 [退出状态](../../artifacts/2026-12-17-debug/sync-results.txt) 和各 *-sync.log。八次退出 0，均为 0 warning、0 error，检查完整日志未见 VUID 或 Fatal。旧配置 VK_LAYER_ENABLES 引起弃用提示，单独的截图运行有两条加载截图层的 General 提示。
- 调试测试在 ImGui 队列注入 F1，断言开、关、再开。自动两次缩放。SDK 截图帧 10 至 170 每隔 20 帧检查一次，可见九种输出及面板。第 182、187、192 帧分别为硬阴影、半径 3、半径 3 且偏移 0.005。宽核使伞影变软，同时露台周围出现条纹，增大偏移后条纹减弱。高偏移可能造成悬浮，保留默认值。
- **未验证**：实体键鼠、拖动与焦点切换、最小化恢复、手动连续缩放、跨设备表现及异常注入。自动输入未覆盖 GLFW 实体事件链。抓图为人工检查，无逐像素回归断言。未对普通场景做 GPU 性能测量。

![九种视图，按表格顺序](../../artifacts/2026-12-17-debug/views.png)

![硬阴影、宽 PCF、提高 Bias 后的局部对照](../../artifacts/2026-12-17-debug/bias.png)

## 后续路线 · 计划

| 阶段 | 复用与新增 | 验收场景 |
|---|---|---|
| V2 日志、控制台和对象检查 | 复用面板，增加事件队列、代际 ID、命令注册和模拟时钟 | 暂停后单步，删除选中对象，过期命令被拒绝 |
| V3 辅助绘制 | 使用场景变换和相机，新增逐帧线段缓冲与深度变体 | 冻结剔除相机，显示包围盒、法线和视锥 |
| V4 通用性能分析 | 从实例化计时抽出按帧槽管理的查询池、提交序号和历史 | 查看阴影与主绘制时间，无同步等待读回 |
| V5 资源检查 | 缓存提供资源身份、预览描述符与异步读回 | 切换 mip、重建和释放后不会访问失效 View |
| V6 帧调试和回归 | 串联事件、计时、资源版本、命令标签及固定机位 | 从异常截图定位 draw、附件和对象，并在同配置复现 |
