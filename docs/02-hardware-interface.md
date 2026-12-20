# 硬件连接与资源表

## 两板 CAN

STM32 使用 CAN1：PA11 为 RX、PA12 为 TX，P5 切到 CAN。两端必须经过各自的 CAN 收发器，CAN-H 接 CAN-H、CAN-L 接 CAN-L，并根据板卡设计连接信号参考地；不能把 MCU 的 TX/RX 直接接到差分总线。当前两端为 Classical CAN 标准帧、500 kbit/s。

通常在总线两端各放一个 120 Ω 终端电阻。断电、确认没有其他负载后，两只并联终端之间约为 60 Ω；实际读数受板载电路影响，应先查跳线和原理图。不要在上电时以电阻档测量总线。物理拔线、干扰和可控 Bus-Off 注入仍需独立验证。

## STM32 已用资源

| 功能 | 资源 | 说明 |
| --- | --- | --- |
| 红灯 / 绿灯 | PF9 / PF10 | 低电平点亮；红灯 TIM14_CH1 PWM，保留闪烁 |
| 蜂鸣器 | PF8 | 高电平响，现用于 LED 任务故障和按键提示 |
| 按键 | PE2、PE3、PE4、PA0 | KEY_UP 为 PA0，上升沿 EXTI0；业务使用消抖计数 |
| ADC | ADC1 / PA5 | 12 位原始值，100 ms 轮询，不是校准后的电压 |
| DHT11 | PG9 | 板载温湿度接口；无效读数不会当成新值 |
| LCD | FSMC 并口，PB15 背光 | 本板识别为 ST7789，320×240 横屏；数据线及控制线与外部 SRAM 共用 |
| SPI Flash | SPI1 PB3/4/5，PB14 片选 | 只读 JEDEC；使用 SWD，注意与 JTAG 复用 |
| EEPROM | I²C1 PB8/9 | 100 kHz 当前地址读，不写 EEPROM |
| DMA 自检 | DMA2 Stream 0 | 启动时内存搬运，不是 ADC DMA |
| 定时器 | TIM6、TIM3、TIM14 | 分别用于 HAL 毫秒时基、10 Hz 监控、红灯 PWM |
| 串口 | USART1 PA9/PA10 | 初始化和收发接口已接入；尚无对端验证 |
| RS-232 | USART3 PB10/PB11 | 默认关闭，需确认 P2、转换器和对端 |
| RS-485 | USART2 PA2/PA3、PG8 方向 | 默认关闭，需确认 P4、A/B、共地和共用引脚 |

串口板级连接、模块使能和跳线以开发板原理图为准，不要将 RS-232 电平直接送到 MCU 引脚。具体独立测试见 [外设测试](../stm32/tests/hardware/peripherals/README.md)和 [LCD 测试](../stm32/tests/hardware/lcd/README.md)。

## Flash 与调试

内部 Flash 总量 1 MiB：Bootloader 占首 64 KiB，Sector 4（`0x08010000–0x0801FFFF`）保存参数，之后分别为 384 KiB 应用、384 KiB 暂存和 128 KiB 升级记录。布局与擦写边界详见[升级说明](08-firmware-upgrade.md)。SWD 调试、独立测试下载或全片擦除可能覆盖这些区域；不要把在线升级镜像当成从 `0x08000000` 启动的独立镜像。
