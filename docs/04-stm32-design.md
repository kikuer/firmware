# STM32F407ZGT6：LED 与 FreeRTOS 基础

## 当前功能

参考工程：`D:\stm\workspace\led0_led1`。当前使用其中的 STM32F407ZGT6 启动文件、链接脚本、CMSIS、STM32 HAL 和 LED 引脚定义；应用任务和 LED 驱动位于本项目中，不依赖参考工程的路径。

| 输出 | 参考工程名称 | 引脚 | 有效电平 | 初始状态 | FreeRTOS 任务 |
| --- | --- | --- | --- | --- | --- |
| LED0 | RED | PF9 | 低电平点亮 | 关闭 | 每 500 ms 翻转一次 |
| LED1 | GREEN | PF10 | 低电平点亮 | 关闭 | 每 1000 ms 翻转一次 |

每个任务首先等待一个周期再翻转；翻转是亮/灭状态切换一次，因此 LED0 完整亮灭周期约 1 秒，LED1 约 2 秒。`led_init()` 在切换到输出模式前先写入高电平，减少初始化时的误点亮。

| 代码 | 职责 |
| --- | --- |
| `stm32/Core/Src/main.c` | HAL、时钟、LED 初始化，启动调度器 |
| `stm32/Drivers/BSP/LED/led.c` | 封装 LED 引脚及极性 |
| `stm32/App/freertos_app.c` | 静态创建 LED、Monitor、Key、Sensor、DHT11 和 CAN 任务 |
| `stm32/App/can_service.c` | CAN1 轮询接收、ADC 和温湿度遥测发送及临时诊断回传 |
| `stm32/App/task_monitor.c` | 不依赖硬件的任务进度监测逻辑 |
| `stm32/App/freertos_hooks.c` | 断言和栈溢出调试钩子 |
| `stm32/Core/Src/hal_timebase_tim6.c` | 使用 TIM6 维护 HAL 的毫秒时基 |
| `stm32/Drivers/BSP/BEEP/beep.c` | 蜂鸣器 PF8 驱动：高电平响，低电平停 |
| `stm32/tests/hardware/beep/` | 不启动主业务的蜂鸣器独立测试固件及脚本 |
| `stm32/Drivers/BSP/KEY/key.c` | 四个按键输入驱动 |
| `stm32/Drivers/BSP/KEY/key_debounce.c` | 独立测试和主项目共用的按键消抖 |
| `stm32/tests/hardware/key/` | 四个按键独立测试固件及脚本 |
| `stm32/Drivers/BSP/ADC/sensor_adc.c` | ADC1/PA5 轮询驱动，供独立测试和主固件 |
| `stm32/tests/hardware/adc/` | ADC 独立测试固件及脚本 |
| `stm32/Drivers/BSP/DHT11/dht11.c` | DHT11 PG9 单总线驱动 |
| `stm32/tests/hardware/dht11/` | DHT11 独立测试及观察变量说明 |
| `stm32/tests/hardware/can_loopback/` | CAN1 静默内部回环独立测试 |

用户已确认 [蜂鸣器测试](../stm32/tests/hardware/beep/README.md)中短响、长停，对应 PF8 高电平响。主固件开机先设为低电平，Monitor 发现 LED0 或 LED1 任务超时时让蜂鸣器持续响，故障恢复后关闭。按键事件也由 Monitor 输出约 250 ms 的短鸣，故障报警优先；同一个监测周期内的多个按键事件可能合并为一次短鸣。此主固件联动尚待上板验证。

用户确认[独立按键测试](../stm32/tests/hardware/key/README.md)正常后，主固件已按参考工程配置 PE2、PE3、PE4 和 PA0；Key Task 每 10 ms 扫描并通过连续三次相同采样消抖，每次新按下增加计数并请求提示音，长按不重复触发。计数和稳定状态可在调试器中观察，位/数组顺序为 LEFT、DOWN、RIGHT、UP。当前按键不直接控制 LED 或设备启停。

用户确认 ADC 独立测试通过后，主固件由 Sensor Task 独占 ADC1/PA5，以 100 ms 为周期轮询采样。初始化失败会记录错误并挂起该任务；读取失败时清除有效标志、保留上一次成功值并继续尝试。单次读取最多等待约 10 ms，使用 HAL 时基轮询；这段时间任务会占用 CPU，后续需要更高采样率或更严格实时性时再评估定时器和 DMA。当前没有滤波、物理量换算或故障报警，多个调试变量分别更新，不构成原子快照。

CAN Task 独占 CAN1，使用 PA11/PA12、500 kbit/s，按 10 ms 周期轮询接收并每约 100 ms 尝试上报 ADC 和温度，每约 2 秒上报湿度。CAN 初始化失败会记录阶段并每秒重试。具体帧格式、双向诊断和局限见 [CAN 协议说明](03-can-protocol.md)。

DHT11 Task 每约 2 秒采样一次，启动期间任务阻塞，随后用 DWT 周期计数器测量脉冲。读取单个位时短暂屏蔽中断，位间恢复；超时、校验或范围错误时标记无效并继续重试。采样短暂占用较高优先级 CPU；实际错误次数、中断延迟及 CAN 调度延迟仍需随负载变化持续评估。调试变量见 [DHT11 测试说明](../stm32/tests/hardware/dht11/README.md)。

## 监测任务

LED 任务每次完成一次 GPIO 翻转后分别增加自己的计数；Monitor 每 250 ms 读取计数。自上次观察到 LED0/LED1 计数变化后，分别超过或等于 1500/3000 ms 未再变化时，设置对应超时位。任务恢复更新后，下一次观察会清除对应位；这是一份**当前状态**，不是故障历史记录。检测时刻还受 250 ms 采样周期和调度延迟影响，阈值仅用于实验，后续应依据实际任务周期和测试调整。

通过调试器观察：

| 变量 | 含义 |
| --- | --- |
| `freertos_led0_count` | LED0 翻转次数 |
| `freertos_led1_count` | LED1 翻转次数 |
| `freertos_monitor_count` | Monitor 执行次数 |
| `freertos_monitor_fault_mask` | `0` 正常；位 0 为 LED0 超时，位 1 为 LED1 超时，`3` 为两者均超时 |
| `freertos_failure_file`、`freertos_failure_line` | 断言失败位置（调试用） |
| `freertos_failed_task` | 栈溢出钩子记录的任务名指针（调试用） |
| `freertos_key_stable_mask` | 四个按键的消抖后按住状态 |
| `freertos_key_last_event`、`freertos_key_event_count` | 最近一次新按下的位图、事件批次计数 |
| `freertos_key_press_count[4]` | 四个按键各自的新按下次数 |
| `freertos_adc_raw` | 最近一次成功的 12 位 ADC 原始值 |
| `freertos_adc_valid` | 最近一次读取成功为 1；初始化未完成或读取失败为 0 |
| `freertos_adc_status` | 最近一次 ADC 初始化或读取状态，0 为成功；具体错误见 `sensor_adc.h` |
| `freertos_adc_success_count`、`freertos_adc_error_count` | 成功采样次数、初始化或读取错误次数 |

监测只说明任务代码有无更新计数，不验证 LED 电路或输出物理状态。若整个调度器、中断或 Monitor 自身停住，它无法自行报警；尚未实现独立看门狗、故障持久化或安全输出。断言和栈溢出处理目前关闭中断并停机供调试，复位后诊断变量默认不保留；这不是完整的工业故障处理方案。

## 内核与时基

FreeRTOS-Kernel **V11.3.2** 来自 [官方仓库](https://github.com/FreeRTOS/FreeRTOS-Kernel)，固定提交 `8a59a4b19bf72977819feddef87d41163ced7004`。使用 GCC ARM_CM4F 移植层与静态分配；芯片、内核、应用及所链接库均使用 Cortex-M4F 和 hard-float ABI。上游 MIT 许可证位于 `stm32/FreeRTOS/Kernel/LICENSE.md`，STM32 CMSIS/HAL 的许可证位于各自目录。

沿用参考工程的内部 HSI 16 MHz 时钟和 `NVIC_PRIORITYGROUP_4`；启动文件和系统初始化负责 FPU。FreeRTOS 使用 SysTick（1 kHz），HAL 使用独立的 **TIM6**（1 kHz，IRQ 优先级 15），所以 TIM6 在此项目中已被占用，不能同时用于其他用途。HAL 的 `HAL_SuspendTick()` / `HAL_ResumeTick()` 也控制 TIM6；当前 HAL 时基仅支持默认 1 kHz。不要在高优先级中断中调用 `HAL_Delay()`，也不要在任务中用它代替可阻塞的 FreeRTOS 延时。更改时钟、时基或频率前应重新检查两套时基及中断优先级。

启动向量表中的 `SVC_Handler`、`PendSV_Handler`、`SysTick_Handler` 由 FreeRTOS 移植层提供，`TIM6_DAC_IRQHandler` 由 HAL 时基提供；不要再链接参考工程中的同名处理函数。F407 实现 4 位中断优先级，数字越小越紧急：0～4 不允许调用任何 FreeRTOS API；5～15 可使用对应的 `FromISR` API。中断分组及每个外设中断的实际优先级都需要在增加外设时确认。

所有内核对象均为静态分配；栈大小以 `StackType_t` 为单位。当前栈大小、优先级、监测阈值和定时器队列长度是实验初值，之后应检查链接映射和最坏负载下的栈高水位。内核启用了断言和栈溢出检测，但这不构成功能安全认证。

## 构建

STM32 工程统一使用 **CMake + Ninja + ARM GCC + OpenOCD**。CMake 负责工程配置，Ninja 执行构建，`arm-none-eabi-gcc` 负责交叉编译和链接，OpenOCD 用于下载、校验和调试；`CMakeLists.txt` 会检查 Ninja 和 ARM GCC 工具链。后续 STM32 代码都应加入这套工程及脚本。

需要 CMake、Ninja 和 Arm GNU Toolchain，将 `arm-none-eabi-gcc`、`arm-none-eabi-ar`、`arm-none-eabi-ranlib`、`arm-none-eabi-objcopy` 及 `ninja` 加入 PATH。在 PowerShell 进入 `industrial-device-system/stm32/` 后，执行编译脚本：

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\build.ps1
```

构建生成 `build/industrial_device.elf`（含调试符号）、`industrial_device.hex`、`industrial_device.bin` 和链接映射文件。BIN 的加载地址为 `0x08000000`；具体下载操作使用当前开发板适配的调试器。链接所用 newlib-nano 的 `nosys` 默认桩可能提示未实现的文件 I/O，当前 LED 程序不使用这些 I/O；之后接入串口或日志时需实现并验证对应接口。

下载需要将 OpenOCD 加入 PATH，并连接参考工程使用的 CMSIS-DAP 调试器与开发板，确认 SWD、供电和复位线路正常。在同一目录执行：

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\flash.ps1
```

下载脚本会先编译；编译成功后，使用目录下的 `openocd.cfg` 烧录 ELF、校验并复位运行。下载会擦写固件所占的 Flash 区域，请先保存板上需要保留的内容。配置沿用参考工程的 CMSIS-DAP、SWD 和复位设置；如果使用其他调试器或没有连接 NRST，需要根据实际接线调整 `openocd.cfg`。

已用本机 Arm GCC 15.2.1 编译并链接完整 ELF，检查了 SVC、PendSV、SysTick 及 TIM6 中断符号与向量，并用 ARM 指令模拟器运行 `stm32/tests/task_monitor_test.c`，覆盖正常、超时、恢复和 tick 回绕。用户确认蜂鸣器、按键和 ADC 独立测试正常。2026-12-05 主固件上板短时观察到 ADC 成功计数由 20 增至 32、有效标志为 1、错误计数为 0，同时 LED 和 Monitor 计数增长；同日 CAN 主固件遥测和双板诊断往返也已短时验证，详见 [CAN 协议说明](03-can-protocol.md)。尚未完成长时间、异常恢复、采样精度与完整业务联动验证。

## 上板验证

1. 确认使用的就是参考工程对应的开发板和 LED 接线；下载 `industrial_device.elf` 或 HEX，并复位运行。
2. 观察 LED0 约每 500 ms、LED1 约每 1000 ms 翻转；两灯初始应关闭。记录实测周期及误差。
3. 在调试器的实时变量窗口观察两个 LED 计数和 Monitor 计数持续增长，正常时故障掩码为 0。普通断点暂停可能同时停止整个系统，不能据此判断单任务超时。
4. 在不连接危险负载的测试固件中分别制造 LED 任务停滞及恢复，验证掩码设置、清除和检测时间；再检查 HAL 时基、栈余量及长时间运行。独立看门狗和故障记录应在后续阶段单独实现与测试。
