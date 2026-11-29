# 项目目录与文件归属

源码按功能组织，同一模块的实现与头文件放在一起。跨模块头文件从各自源码根目录引用，例如 `network/client_session.h`、`peripherals/sensors/sensor_sampler.h`；构建目标声明实际需要的源码及包含目录。

```text
server/
├── app/                       主进程入口 tcp_ping_server.c
├── network/                   client_session、tcp_output
├── protocol/                  command_protocol
├── business/                  command_dispatch
├── peripherals/
│   ├── camera/                camera_service、camera_worker、camera_capture
│   └── sensors/
│       ├── sensor_sampler.c/.h 采样线程与缓存
│       └── devices/           AP3216C、ICM20608、DHT11、SR04、SR501 读取接口
├── ipc/                       ipc_protocol、process_manager
├── common/                    descriptor_util.h、thread_util.h
├── CMakeLists.txt
├── Makefile
└── README.md

client/
├── app/                       main.cpp
├── ui/                        mainwindow.cpp/.h/.ui
├── network/                   device_connection.cpp/.h
├── protocol/                  protocol_parser.cpp/.h
├── translations/              VehiclePanel_zh_CN.ts
├── CMakeLists.txt
└── README.md

tests/
├── client/                    Qt 界面、场景与通信解析测试
├── server/                    协议、发送、采集、网络、进程与管道测试
├── mocks/                     fake_devices.c/.h、ipc_fault_service.py
├── board/                     board_tcp_check.py，真实板端验收工具
├── tools/                     ARM/线程构建工具、启动脚本隔离检查
├── CMakeLists.txt
└── README.md
```

`server/peripherals/sensors/devices/` 是用户态设备接口；根目录 `drivers/` 是内核驱动。`device-tree/` 保存设备树参考补丁，`scripts/` 保存构建、启动和打包入口，`docs/` 保存架构、协议、部署及验证说明。

## 构建与交付

- 根目录 CMake 构建客户端、服务端和对应测试；Qt Creator 也可单独打开 `client/CMakeLists.txt`。
- `make -C server` 继续生成 `server/tcp_ping_server` 与 `server/camera_service`；两个程序的部署位置和运行名称沿用既有配置。
- `scripts/prepare-board-test.py` 递归收集服务端源码，源码包保留子目录，可在解包后直接使用 Makefile 构建。
- 独立 ARM 和采集线程检查工具保留临时源码的目录层级，通过明确的根目录包含路径编译。

## 迁移与历史路径

2026-11-29 将原来平铺在 `server/`、`client/`、`tests/` 的 66 个文件迁入上述目录，文件名沿用原名。当前构建入口、测试调用和部署文档使用新路径。

原始来源清单 `docs/source-manifest.json`、功能复盘 `docs/module-replay/`、`docs/git-workflow.md` 和较早验证记录描述历史提交，保留当时的文件路径和摘要。查看当前源码时，按本页的模块归属定位对应文件。
