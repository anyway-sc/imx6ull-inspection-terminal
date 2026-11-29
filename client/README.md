# Qt 客户端

目录说明见 [项目目录与文件归属](../docs/directory-layout.md)。

本目录取自实际 `VehiclePanel` 工程，保留五个业务页面及现有交互。整理副本把现场 Wi-Fi 地址恢复为 `127.0.0.1:19000`，实际运行工程保持原样。

需要 Qt 6.5 以上的 Core、Widgets、Network、LinguistTools；已验证工具链为 Qt 6.8.3 / MinGW GCC 13.1.0 / CMake。既可在 Qt Creator 中打开本目录的 `CMakeLists.txt`，也可从仓库根目录同时编译客户端与测试，见 [构建说明](../docs/build.md)。

界面连接入口为 `ui/mainwindow.cpp` 的 `MainWindow::connectToServer()`。Wi-Fi 直连时将 `connection->connectToHost()` 改为开发板实际 IPv4 和 `9000`，同时更新构造函数中的目标地址标签。当前没有地址配置界面或自动重连。

代码按职责分为三个模块：

- `protocol/protocol_parser.cpp/.h`：独立的字节流解析器，处理文本行、JPEG 长度头、任意分段与合并，不依赖界面或连接。
- `network/device_connection.cpp/.h`：管理 QTcpSocket 和接收派发，向上发出文本、图片起始、完整图片或协议错误信号；断线/重置后不继续派发旧缓存。
- `ui/mainwindow.cpp/.h`：界面、请求匹配、业务定时、图像解码显示和预览/测距/活动场景联动。已有按钮、页面和消息格式保持兼容。
