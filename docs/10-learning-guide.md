# 学习路线：从项目走向高级嵌入式

这份路线围绕当前代码做实验。每一步建议先画数据流、预测结果，再测试并解释偏差；不要只记 API 名称。对外表述时区分“代码实现”“实验通过”和“工程上可长期可靠使用”。实际遇到的故障、定位过程和待解决问题集中见[项目难点与问题复盘](11-project-difficulties-and-lessons.md)。

## 1. 硬件、时钟与中断

先读 [硬件表](02-hardware-interface.md)、`Core/Src/main.c` 和 `Core/Src/hal_timebase_tim6.c`。画出 HSI 16 MHz、总线分频、TIM6 毫秒时基和 FreeRTOS SysTick 的关系。解释为什么 CAN 预分频为 2、时间量子为 1+13+2 时得到 500 kbit/s；再检查 TIM3 预分频和周期得到 10 Hz。

练习：比较 KEY_UP 的 EXTI 原始边沿与消抖后按键次数；说明按键抖动、中断优先级和 `FromISR` API 的限制。使用示波器观察 DHT11 波形，比较实际起始脉冲、低电平和 0/1 高电平时长。不要把软件触发中断结果当成真实接线测试。

## 2. FreeRTOS 和共享状态

读 `App/freertos_app.c`、`task_monitor.c`、`FreeRTOSConfig.h`。列出每个任务的优先级、周期、阻塞点、栈大小和资源所有者；比较 `vTaskDelay` 与 `xTaskDelayUntil`。解释为什么 CAN 任务单独拥有 CAN1，为什么采样数据先在短临界区复制后再发送，以及 `volatile` 不能代替互斥和一致性协议。

练习：观察 `board_task_snapshot` 的任务状态和高水位，在不同显示/通信负载下记录变化；根据 `0x104` 的忙碌千分比估算 CPU，再说明中断时间、DWT 回绕和调试暂停带来的误差。分析哪类故障被 IWDG 覆盖、哪类不会触发复位。

## 3. 通信协议和故障状态机

读 [协议](03-can-protocol.md)、`can_service.c`、`health_logic.c`、`rk3568/src/can_watch.cpp`。手动解码一帧 `0x101` 与 `0x103`，再画出心跳超时、恢复、高温滞回和数据无效状态机。解释 CAN 硬件 ACK、发送邮箱入队、应用应答三者的区别；比较标准帧、扩展帧、RTR 和错误帧。

练习：运行 `sequence_test.cpp`，手算 254→255→0→2 的缺口；再说明 8 位序号为什么无法证明从未丢失 256 的整数倍帧。用监控日志对照接口 down/up 的时间，区分 Linux 接口状态、控制器错误状态和对端业务在线状态。

## 4. Flash、升级与掉电一致性

读 `parameter_store.c`、`Bootloader/update_core.c` 和[升级说明](08-firmware-upgrade.md)。画出扇区边界，解释擦除按扇区、编程只能从 1 变 0，为什么提交标记必须最后写，以及为什么不能把单应用区加暂存区称为双版本回滚。

练习：运行断写模拟测试，在每个写入步骤前中断，预测启动会选择哪条记录；再讨论记录区满、CRC 冲突和真实断电。扩展签名验证之前先学习密钥保护、版本策略和威胁模型；当前 CRC 和可信局域网假设不能抵御恶意升级。

## 5. Linux 驱动到用户态

从实板 SDK 到 UART、I²C、SPI、CAN 的完整学习路线及实验状态见 [ATK RK3568 通信驱动与应用](12-rk3568-board-and-communication-lab.md)。

从设备树、CAN 内核驱动、`ip -details -statistics link` 开始，沿 SocketCAN 的 `socket → bind → poll → read/write` 读 `can_watch`。解释非阻塞 I/O、`ENETDOWN`、`ENOBUFS`、错误帧、进程与服务重启。对照 BusyBox init 脚本，说明为什么守护程序在接口 down 时要重新配置位速率。

练习：在隔离总线上比较 100、500、1000 帧/秒的压力日志，计算估计帧开销和应用层响应，不把写入内核队列当作对端收到。根据两次 `cpu_ms` 和时间差计算 Linux 进程单核占比，并用其他工具交叉验证 RSS。

## 6. 下一阶段的高级能力

按优先级逐步补充：可控物理故障注入和长期记录；DHT11 异常根因分析；参数记录双区整理与磨损管理；可靠的升级身份验证和回退；正式业务命令及安全状态；多节点寻址与协议版本；Linux 结构化日志和持久化数据；设备树、驱动调试及自动化集成测试。每一项先写失效模式、验收指标和可回退方案，再实现。

当前 UART/RS-232/RS-485 尚无对端收发验证；物理 Bus-Off、所有阶段断电、长期稳定性及功能安全均不能宣称通过。
