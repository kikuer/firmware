# 工业设备采集与控制系统

项目规划使用 STM32F407ZGT6 + FreeRTOS 进行实时采集与控制，使用 RK3568 + Linux 进行设备管理，两端通过 CAN 通信。

当前主固件包含 LED、按键、蜂鸣器、ADC、DHT11 采样和 CAN 通信任务。STM32 已向 RK3568 的 can0 上报 ADC 和温湿度，并完成短时双向诊断帧验证；构建、调试变量和验证范围见 [STM32 设计说明](docs/04-stm32-design.md)和 [CAN 协议说明](docs/03-can-protocol.md)。

STM32 工程统一采用 **CMake + Ninja + Arm GNU Toolchain（ARM GCC）+ OpenOCD**：CMake 管理工程，Ninja 执行构建，ARM GCC 编译和链接，OpenOCD 负责下载、校验和调试。入口为 `stm32/build.ps1` 和 `stm32/flash.ps1`，编译器和 CPU 选项以 `stm32/arm-none-eabi.cmake`、`stm32/CMakeLists.txt` 为准。后续 STM32 模块继续加入同一套工程。

新增硬件先在 `stm32/tests/hardware/` 下建立独立测试、完成上板验证，再接入主固件业务。CAN1 已完成内部回环和双板短时通信测试，支持遥测和测试帧回传；设备控制尚未实现，故障恢复配置仍需实际故障验证。

系统设计初稿位于本项目目录上一级的《STM32 与 RK3568 工业设备采集控制系统——项目设计说明书.md》。设备控制、看门狗等业务尚未实现。
