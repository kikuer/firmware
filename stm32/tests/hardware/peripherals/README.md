# STM32 外设独立测试

> 已安装 Bootloader 的开发板：下文独立固件下载会覆盖 Bootloader；运行 flash.ps1 时须添加 `-ReplaceBootloader`，测试后按 [升级说明](../../../../docs/08-firmware-upgrade.md)恢复。

每个测试都是单独固件，烧录后会暂时替换正在运行的主固件，CAN 和 DHT11 在测试时停止。恢复 Bootloader 及可在线升级的主固件请参照上方升级说明；如要改回不含 Bootloader 的独立主固件，可在 `stm32` 目录运行 `./flash.ps1 -Target industrial_device -ReplaceBootloader`。构建而不烧录使用 `./build.ps1 -Target <目标>`。测试运行时使用调试器查看对应的全局变量；计数器复位后清零。

| 目标 | 硬件与验证方式 | 状态变量 |
| --- | --- | --- |
| `spi_test` | SPI1：PB3/PB4/PB5、PB14 片选；只发 `0x9F` 读取板载 Flash 的 JEDEC ID，不修改存储内容 | `spi_test_ok`、`spi_test_errors`、`spi_test_status`、`spi_test_jedec[3]` |
| `i2c_test` | I2C1：PB8/PB9，100 kHz；从板载 24C02 的当前地址读取一个字节，不写 EEPROM | `i2c_test_ok`、`i2c_test_errors`、`i2c_test_status`、`i2c_test_hal_error`、`i2c_test_eeprom_byte` |
| `dma_test` | DMA2 Stream 0，内存到内存复制 64 字节并逐字节对比；每秒一次 | `dma_test_ok`、`dma_test_errors`、`dma_test_status` |
| `pwm_test` | TIM14_CH1/PF9 驱动板载红色 LED0，1 kHz PWM，亮度渐变；PF9 也被主固件 LED 任务使用 | `pwm_test_percent`、`pwm_test_updates_observed`；后者是循环中观察到的更新标志次数，不是 PWM 周期数 |
| `timer_irq_test` | TIM3 以 10 Hz 触发更新中断，TIM6 仍是 HAL 时基 | `timer_test_interrupts`，约每秒增加 10 |
| `exti_test` | PA0 的 KEY_UP 使用上升沿外部中断；主循环延时消抖，中断内不等待 | `exti_test_edges`、`exti_test_presses`；按住超过 30 ms 算一次稳定按下 |
| `watchdog_test` | 首次启动喂独立看门狗约 3 秒后故意停止，等待自动复位；识别看门狗复位后持续喂狗 | `watchdog_test_reset_observed` 为 1 表示识别到了看门狗复位；`watchdog_test_refresh_count`、`watchdog_test_error` 用于检查运行情况 |
| `uart_test` | USART1 PA9/PA10，板载 USB_UART；115200 8N1、无流控，收到一个字节就原样返回 | `serial_test_ready`、`serial_test_rx_count`、`serial_test_tx_count`、`serial_test_last_byte`、`serial_test_status`、`serial_test_errors` |
| `rs232_test` | USART3 PB10/PB11，通过板载 RS-232 电平转换器和 DB9；P2 选择 RS-232，参数和变量同 UART | 外部 RS-232 对端单字节回显 |
| `rs485_test` | USART2 PA2/PA3、PG8 方向控制；P4 选择 RS-485，参数和变量同 UART | 外部 RS-485 对端半双工单字节回显 |

串口三项是教学回显程序，不实现帧协议、环形缓冲或总线仲裁；对端每次只发送 **1 个字节并等待回显**，不要连续流式发送。RS-485 空闲处于接收，接收后切换到发送，等待最后停止位发完才切回接收；多主机或已有业务设备共享的总线不适合此实验。RS-232 必须通过合适的 RS-232 电平接口，不能将 DB9 信号直接接 STM32 TTL 引脚。RS-485 应连接到合适的差分接口，注意对端 A/B 标识可能因厂商不同而需核对。

## 当前验证记录

2026-12-06：SPI 连续 5 次读到 JEDEC `52 21 18`，错误 0；I²C 连续 5 次读取成功，错误 0；DMA 连续 5 次复制并比对成功，错误 0。TIM3 中断计数在约 2 秒内从 31 增至 51；EXTI 软件触发使中断计数加 1，尚未验证物理按键。独立看门狗停止喂狗后复位，复位标记为 1，随后持续喂狗且错误 0。PWM 的定时器和比较值变化已通过调试器观察，LED 实际渐变待目视确认。这些均为短时板上测试；其余项目的硬件结果以实际后续记录为准。

UART 测试程序已上板初始化，电脑当前只检测到调试器的 COM3，通过 COM3 发送单字节没有回显；尚未确认该端口实际连接至 PA9/PA10，不能据此判断板载 USB_UART 的功能。RS-232、RS-485 的程序已编译，仍需对应对端和正确跳线验证。

主固件集成后：SPI 和 I²C 定期只读检查，DMA 启动时搬运自检；TIM3 和独立看门狗参与运行监控，TIM14 控制红灯亮度并保留闪烁，KEY_UP 外部中断记录原始边沿。用户确认诊断页面显示正常、SPI/I²C/DMA 为 OK，且实体 KEY_UP 触发中断计数增加。停用 TIM3 中断的故障注入使看门狗复位，并在重启后恢复；这些仍是短时验证。UART 已集成初始化和收发接口，但无对端，尚未验证实际通信。RS-232、RS-485 默认关闭，可选代码编译通过，接好对端并通过独立测试后再启用。主固件详情见 [STM32 设计说明](../../../../docs/04-stm32-design.md)。

SPI 及 PWM 共用板上其他功能引脚，SPI 测试使用 SWD 而不是 JTAG；I²C 总线上还有其他板载器件。RS-485 的 PG8 与无线模块中断引脚共用，USART2 的 PA2/PA3 与以太网 MDIO / PWM_DAC 等功能共用；P4 也用于选择 RS-232/485。测试前检查跳线及连接，勿让推挽输出与其他输出直接相连。
