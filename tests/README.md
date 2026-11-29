# 本机检查

目录说明见 [项目目录与文件归属](../docs/directory-layout.md)。

从仓库根目录按 [构建说明](../docs/build.md) 配置、编译，再运行 `ctest --test-dir build --output-on-failure --parallel 2`。

| CTest 目标 | 范围 |
| --- | --- |
| SentinelCheck | SR501 信号、独立倒计时显示、过期后的计时重置、连续低电平计时及相机交接 |
| Sr04Check | 距离回复、重试与倒车页行为 |
| Dht11Check | 温湿度解析、请求匹配和自动刷新 |
| ImuCheck | ICM 原始数据、单位转换和边界 |
| PageCheck | 页面切换及相机状态交接 |
| PreviewCheck | JPEG 拆分接收、预览启停和错误行为 |
| ProtocolParserCheck | 任意字节位置拆分、图片与文本合并、长度边界、重置和连接回调 |
| TcpOutputCheck | 短写、EINTR/EAGAIN、发送顺序、总期限、队列容量及每轮预算 |
| CommandProtocolCheck | 全部命令映射、编号边界、任意分段/合并、超长输入、回调失败及半行状态重置 |
| sr501ReadCheck / sr04ReadCheck | 临时文件文本解析、边界与文件错误 |
| Dht11FrameCheck | 驱动共享的 DHT11 帧校验纯逻辑 |
| Sr04CaptureCheck | 驱动共享的回波状态与换算纯逻辑 |
| ServerThreadCheck | 独立采集并发、DHT/SR04 时序互斥、缓存一致性/过期/失败、线程创建故障及采集线程退出回收 |
| ServerNetworkCheck（Linux） | 真实网络主循环与相机子程序配合模拟设备，检查取图隔离、JPEG 分帧、子进程/FD 回收、背压期限与信号退出、背压期间的事件处理，以及 127/128 字节命令、嵌入 NUL 和半行断线隔离 |
| ServerProcessCheck（Linux） | 相机崩溃与有限重启、预览状态重置、队列满、IPC 碎片/半帧/非法消息、握手及任务超时、FD 隔离、父进程死亡与退出回收 |
| ProcessPipeCheck（Linux） | 两根管道分别创建失败与 spawn 失败的回滚、标准流关闭后的 FD 映射、任务 EOF 退出、结果 EPIPE 正常清理 |

Qt 使用 `QT_QPA_PLATFORM=offscreen`，测试不会连接真实开发板。生成的 `*-mock.png` 是模拟画面，不是实机截图。

启动脚本检查需要 Python 3.10 以上、Git for Windows 的 Bash/awk 等工具；本机已用 Git 安装在 `D:/Git` 的环境验证：

```powershell
python tests/tools/startup_check.py
python tests/tools/sysv_startup_check.py
```

这两项使用临时 sysfs、测试命令及受管测试进程。SysV 检查包含专门针对 MSYS `/proc` 行为的适配，只在 Windows Git/MSYS 环境运行；不把它当作 Linux 实机验证。

## 多线程专项检查

Windows 可使用 MinGW 直接运行真实线程代码及模拟设备，无需 Qt 或开发板：

```powershell
python tests/tools/check_server_threads.py --cc C:/Qt/Tools/mingw1310_64/bin/gcc.exe
```

Linux 主机可使用 CMake 构建服务及全部非 Qt 测试：

```sh
cmake -S . -B build-server -DVEHICLE_BUILD_CLIENT=OFF -DBUILD_TESTING=ON
cmake --build build-server --parallel 2
ctest --test-dir build-server --output-on-failure
python3 tests/tools/check_server_threads.py --cc cc --sanitize
```

线程检查通过链接器包装逐个注入 `pthread_create` 失败；管道检查包装 `pipe2` 注入第一/第二次创建失败，没有给正式服务加入测试开关。网络与进程检查使用 `MockTcpServer`、`MockCameraService`、本机 9000 端口和 `/proc`，要求该端口空闲；不链接真实设备读取模块。进程检查同时验证相机只继承任务读端和结果写端，以及子进程仍存活但单独关闭一个端点时的检测与回收。Windows 运行 14 项 CTest，Linux 不构建 Qt 时运行 10 项。`--sanitize` 需要支持 ASan/UBSan 的 Linux 编译器和运行库。

可选的十六文件 ARM 静态检查：

```powershell
python tests/tools/check_server_arm.py --sysroot C:/path/to/arm-sysroot --work-dir arm-check --clang-tidy C:/path/to/clang-tidy.exe
```

sysroot 需包含目标平台的 `usr/include/linux/videodev2.h`。此步骤检查 ARM 语法和 Clang core/unix 分析规则，不执行 GCC 交叉链接。

## 持续集成

[GitHub Actions 工作流](../.github/workflows/ci.yml) 在主分支、约定的工作分支推送和面向 `main` 的 PR 上触发，也支持手动运行。

| CI 检查 | 执行范围 |
| --- | --- |
| Windows Qt 构建与 CTest | Qt 6.8.3、MinGW 13.1、Release，构建客户端及测试，执行 14 项 CTest |
| Linux 服务构建与进程回归 | Ubuntu 24.04 GCC 构建两个正式服务与模拟程序，执行 10 项非 Qt CTest，检查启动脚本语法 |

前台启动脚本的 12 项模拟检查和 SysV 的 33 项 MSYS 检查仍按本页命令在 Windows 本机执行，未接入当前 CI。CI 不访问开发板，也不构建 Linux 4.1.15 内核模块；主机编译通过不能替代 ARM 交叉链接或实机验证。

工作流配置已提交不等于远程运行通过，具体结论应以相应提交的 Actions 结果为准。
