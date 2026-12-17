# Windows 双击启动与 MinGW 运行库

## 问题与处理

Anaconda 的 libstdc++-6.dll 在 PATH 中早于编译器版本。原程序导入 libstdc++-6.dll 和 libgcc_s_seh-1.dll，首次启动曾返回 0xC0000139。目标是让桌面启动不依赖 PATH 顺序。

CMake 仅对 MinGW GCC 构建的 VulkanRenderer 添加私有链接选项 `-static`，优先选用静态库，增加可执行文件体积。Windows 系统库与 Vulkan Loader 仍动态加载。无需复制 DLL，未修改系统环境、Anaconda、渲染接口或 GPU 同步。旧二进制需重新链接。

## 实际验证

2026-12-17 在原 PATH 下确认 where.exe 首项仍为 Anaconda。重新链接 build-ui、build-no-ui-Debug、build-no-ui-Release，检查导入表。前者运行 --debug-test，后两者运行 --smoke-test，均退出 0。使用 Windows ShellExecute 无参数启动 build-ui，标题显示实时 FPS、Final 和 PCF，进程加载系统 vulkan-1.dll，未发现上述 MinGW 运行库或 libwinpthread。关闭主窗口后退出 0。未人工点击资源管理器图标。

[构建、导入表和启动日志](../../artifacts/2026-12-17-debug/)按目录名分别以 -link、-imports、-launch 标记。
