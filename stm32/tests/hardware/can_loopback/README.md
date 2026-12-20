# CAN1 内部回环独立测试

> 已安装 Bootloader 的开发板：下文独立固件下载会覆盖 Bootloader；运行 flash.ps1 时须添加 `-ReplaceBootloader`，测试后按 [升级说明](../../../../docs/08-firmware-upgrade.md)恢复。

本测试使用 STM32F407 的 bxCAN1 静默内部回环，不需要 CAN 收发器或第二个节点，也不配置 CAN TX 引脚。PA11 配置为 CAN1 RX 并启用上拉，提供启动时的空闲电平。CAN 时序沿用本机参考工程：HSI / APB1 16 MHz，预分频 2、1+13+2 个时间量子，名义位速率 500 kbit/s；回环结果不能验证外部总线位速率。

每秒发送一帧标准数据帧（ID `0x123`，长度 8），并核对收到的 ID、帧类型、长度和全部数据。成功一次切换 LED0；数据每次变化，避免旧帧被误认为新帧。

在 `stm32/` 目录编译并下载：

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\build.ps1 -Target can_loopback_test
powershell -NoProfile -ExecutionPolicy Bypass -File .\flash.ps1 -Target can_loopback_test
```

也可在 VS Code 的“运行和调试”选择 **STM32 CAN Loopback Debug**。启动调试会下载测试固件，覆盖板上的主固件。停止调试后如需恢复主固件，在 `stm32/` 运行 `flash.ps1`，或选择 **STM32 Industrial Debug**。当前调试配置使用本机英文路径入口 `C:\Users\xiajh\industrial-device-debug` 和本机工具路径。

调试器观察：

| 变量 | 含义 |
| --- | --- |
| `can_test_state` | 0 初始化中；1 运行；2 失败并停止 |
| `can_test_success_count` | 完整比较通过的帧数，应持续增加 |
| `can_test_last_id`、`can_test_last_dlc` | 最后收到的 ID 和长度，正常为 `0x123`、8 |
| `can_test_last_data[8]` | 最后收到的数据 |
| `can_test_failure_stage` | 0 正常；1 HAL 时基、2 CAN 初始化、3 过滤器、4 启动、5 发送、6 接收超时、7 接收、8 帧内容不匹配 |
| `can_test_hal_error` | 发生失败时保存的 HAL CAN 错误位图 |

2026-12-05 已在当前 STM32 板上烧录、校验和运行：成功计数从 3 增加到 5，状态为 1，失败阶段和 HAL 错误均为 0，接收 ID 和长度正确。该测试只验证芯片内部收发和过滤，不验证 CAN 引脚、收发器、总线接线、终端电阻、对端 ACK 或外部通信。
