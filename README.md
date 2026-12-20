# 工业设备采集与控制系统

项目规划使用 STM32F407ZGT6 + FreeRTOS 进行实时采集与控制，使用 RK3568 + Linux 进行设备管理，两端通过 CAN 通信。

当前主固件包含 LED、按键、蜂鸣器、ADC、DHT11、LCD、CAN、心跳告警、Flash 参数和独立看门狗；RK3568 包含通信监控、守护恢复、参数配置、压力测试和固件升级工具。当前结果与局限见[测试报告](docs/test-results/2026-12-20/report.md)。

STM32 工程统一采用 **CMake + Ninja + Arm GNU Toolchain（ARM GCC）+ OpenOCD**：CMake 管理工程，Ninja 执行构建，ARM GCC 编译和链接，OpenOCD 负责下载、校验和调试。入口为 `stm32/build.ps1` 和 `stm32/flash.ps1`；直接下载独立固件会覆盖 Bootloader，在线升级及恢复见 [固件升级说明](docs/08-firmware-upgrade.md)。编译器和 CPU 选项以 `stm32/arm-none-eabi.cmake`、`stm32/CMakeLists.txt` 为准。

新增硬件先在 `stm32/tests/hardware/` 下建立独立测试、完成上板验证，再接入主固件业务。STM32 与 RK3568 已完成短时双向通信、逻辑断连恢复、参数复位保存和在线升级验证；长时运行、物理 Bus-Off 等仍需以实测结果为准。

建议从 [系统架构](docs/01-system-design.md)、[硬件连接](docs/02-hardware-interface.md)、[CAN 协议](docs/03-can-protocol.md)、[工业化能力](docs/09-industrial-capabilities.md)、[学习路线](docs/10-learning-guide.md)和[项目难点与问题复盘](docs/11-project-difficulties-and-lessons.md)开始。设备启停、生产级升级认证和功能安全尚未实现。

RK3568 的 ATK 板级设备树、SDK 核心源码快照以及 UART、I²C、SPI、CAN 驱动和应用练习见 [RK3568 通信学习指南](docs/12-rk3568-board-and-communication-lab.md)。
