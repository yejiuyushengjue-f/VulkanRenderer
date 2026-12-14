# 首版私有发布 · 2026-12-14

发布清单包括源码、七份 GLSL、构建和复现脚本、依赖及许可、CC0 庄园、项目内演示几何、展示目录、精选文档和基准 CSV。原项目没有 Git 历史。排除本机记录、构建输出、打包文件和未确认再分发许可的 Viking Room。四物体演示使用四棱锥与方片，旧缓存仍可选择本机资产。未修改渲染代码。

从 Git 暂存清单导出独立目录，Windows、GNU 15.1、CMake 4.1、Ninja、Vulkan SDK 1.4.350、RTX 5060 Laptop、8× MSAA。按 README 配置 Release 与 Debug，均完成干净构建和第二次增量构建。Release 部署七份 SPIR-V 和十四个资产文件。

从源码树外启动两种配置的 `--smoke-test`，均退出 0，庄园 18 个对象。Debug 的 `--scene-test` 退出 0，四个对象、两份网格、两份纹理、两份材质。两个 Debug 运行均报告零验证警告和错误。Release 关闭验证层。未做人工画面、显式同步验证、长时间稳定性或跨设备检查。展示视频和截图来自此前运行。

使用 `python tools/instance_benchmark.py --recompute docs/benchmark` 复算历史 CSV，汇总 SHA-256 保持一致。未重新采集性能样本。
