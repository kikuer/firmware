# RK3568 通信驱动与应用实验

本目录把 Linux 控制器驱动、总线上的设备驱动与用户程序分开。完整流程、板级占用和安全边界见[学习文档](../../docs/12-rk3568-board-and-communication-lab.md)。

| 路径 | 内容 |
| --- | --- |
| `drivers/sh3001/` | 从用户 WSL `my_drivers/sh3001` 移植并增加同一文件并发读取快照锁的 I²C 陀螺仪教学驱动，`Makefile` 可覆盖 SDK 路径 |
| `drivers/spi-loop/` | 新编写的 SPI 全双工回环教学驱动，单实例，写入最多 256 字节，读回每次 open 独立保存的结果 |
| `examples/spi-loopback.dtsi` | 默认禁用的设备树示意，未加载到现有板子 |
| `apps/uart_loop.c` | termios、poll、超时的 UART 回环测试 |
| `apps/sh3001_read.c` | 读取 `/dev/sh3001` 的原始文本快照 |
| `apps/spi_loop.c` | 与专用回环驱动配套的收发校验 |
| `apps/can_observe.c` | 不发帧，读取 `0x101` 的单帧遥测 |
| `tests/host_test.py` | 主机伪终端与错误路径测试，不代替实板验证 |

仓库根目录执行 `make -C rk3568/communication-lab`，模块另用 `make -C rk3568/communication-lab modules`；编译参数和验证记录见上面的学习文档。`make ... host-test` 需要 Python 3 和本机 C 编译器。

2026-12-20：四个 AArch64 应用、两个针对 WSL SDK 的内核模块构建成功；伪终端 UART 正常和错误回显测试通过，SPI 短读、传感器文本及 CAN 无接口错误路径通过。RK3568 上 `can_observe can0` 实际收到 `0x101`，例如温度原始值 269、ADC 原始值 3870。I²C/SPI 新模块仅编译，未加载；UART/SPI 硬件回环及新 I²C 驱动实际读数尚未验证。

实际切换设备树或驱动会影响当前系统，必须先检查原理图、引脚复用、占用和恢复手段。当前 SH3001 的两个逻辑客户端被原厂驱动绑定且共享物理芯片，不要直接加载后尝试强行同时访问。SPI 演示只可用于隔离的空闲回环总线。
