# 2.8 寸 LCD 独立显示测试

> 已安装 Bootloader 的开发板：下文独立固件下载会覆盖 Bootloader；运行 flash.ps1 时须添加 `-ReplaceBootloader`，测试后按 [升级说明](../../../../docs/08-firmware-upgrade.md)恢复。

针对探索者 STM32F407 V3 的板载 LCD 排针，使用 FSMC 16 位并口。当前实现识别 ILI9341 和 ST7789；其他控制器只开启背光并记录 ID，不假定初始化成功。

在 `stm32` 目录运行 `./flash.ps1 -Target lcd_test`。测试程序会替换主固件，期间 CAN、DHT11 等业务不运行。显示正常时，屏幕横向应有彩色条、`HELLO LCD!`、英文字母数字、STM32 型号、LCD ID，以及不断递增的 `SECONDS`。请检查文字是否完整、方向是否合适、颜色是否正确。

调试变量：`lcd_test_status`（0：已进入正常显示循环；1：HAL 时基失败；2：控制器未知）、`lcd_test_heartbeat`、`lcd_test_id`、`lcd_test_width`、`lcd_test_height`。识别失败时可观察两组原始识别值 `lcd_id_d3`、`lcd_id_04`。变量 0 的默认值也为 0，应结合 ID 和心跳判断初始化是否真正完成。

2026-12-19：板上读取 `0x04` 的 ID 为 `0x8552`，按板厂例程识别为 ST7789；程序设置 320 × 240 横屏并持续运行。用户确认测试画面、颜色、文字和计时正常；随后主固件已加入显示任务。

恢复 Bootloader 与主固件请参照上方升级说明。屏幕使用 PF12、PG12、PB15 和 PD/PE 的 FSMC 数据及控制引脚；同一组 FSMC 数据引脚也服务于板载外部 SRAM，后续同时使用时需要共同规划 FSMC 配置与并发访问。背光为 PB15，高电平点亮。

## 主固件页面

`TEMP` / `HUMID` 是 DHT11 温湿度；`ADC RAW` 是 ADC1 12 位原始值，采样无效时显示 `INVALID`。`CAN` 为 STM32 控制器 `INIT`、`READY` 或 `BUS OFF`，其中 `READY` 仅表示初始化完成，不能代表 RK3568 在线。`ALARM` 是心跳超时、传感器、高温和 LED 任务故障位图，详见 [CAN 协议](../../../../docs/03-can-protocol.md)；`KEYS` 是当前稳定按住的按键位图，顺序为 LEFT、DOWN、RIGHT、UP。`LEDS` 的 `R` 和 `G` 基于 LED 任务翻转计数推算亮灭，1 为亮，不能检测实际灯电路。`ADC ERR` / `DHT ERR` 是采样失败计数，`CAN QUEUED` 是 0x101 遥测已入发送邮箱的次数，不代表对端收到，`UPTIME` 是 FreeRTOS 运行秒数（tick 回绕后重新计数）。

显示任务是最低优先级，每约 1 秒读取一次状态，只重画变化的数值。`display_ready` 为 1 表示页面初始化完成、2 表示控制器未知；`display_refresh_count` 是刷新轮次，`display_stack_low_words` 是该任务栈历史剩余最小值。画面并非跨多个任务的严格同时快照；高负载时刷新间隔可能增加。

按一次 KEY_UP 可切换到 `BOARD DIAGNOSTICS`，再按一次返回主页面。该页展示 SPI 检查及 ID、I²C 和 EEPROM 读取、DMA 自检、TIM3 计数、IWDG 状态与复位标记、EXTI0 原始边沿、UART 接收计数，以及 RS-232/RS-485 初始化状态。SPI/I²C 不改写存储器；DMA 是启动时自检，不是持续的 ADC 搬运。串口 `READY` 仅表示初始化完成，不代表通信已验证；`DISABLED` 既可能是编译时关闭，也可能是初始化失败，RS-232、RS-485 默认关闭。

2026-12-19：用户确认主页面和最终的 LED 状态、底部运行时间显示正常。最终固件短时运行约 15 秒，显示刷新 14 次，ADC 采样成功 152 次，DHT11 成功 7 次、错误 0，监控故障为 0；显示任务栈历史最小剩余 544 字（每字 4 字节）。STM32 的 CAN 控制器初始化成功，但当时 RK3568 的 can0 处于关闭状态，本次未验证双板通信。
