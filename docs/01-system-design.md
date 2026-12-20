# 系统架构与数据流

## 目标和边界

本项目使用 STM32F407ZGT6 完成实时采样、外设管理、状态显示和本地看门狗；RK3568 运行 Linux，负责双向 CAN 通信、设备在线判断、日志、参数配置和固件升级。当前重点是可观察、可复现的实验系统，不控制真实工业负载，也没有实现设备启停、功能安全、云平台或生产级安全升级。

```mermaid
flowchart LR
    DHT[DHT11 PG9] --> STM[STM32 + FreeRTOS]
    ADC[ADC1 PA5] --> STM
    KEY[按键 PA0 / PE2-4] --> STM
    STM --> LCD[并口 LCD]
    STM --> LED[LED / 蜂鸣器]
    STM <-->|CAN 500 kbit/s| RK[RK3568 Linux SocketCAN]
    RK --> W[can_watch 心跳与诊断]
    RK --> CFG[can_config 参数配置]
    RK --> U[升级工具]
    U -. CAN 暂存和安装 .-> BL[STM32 Bootloader]
    STM --> PARAM[参数 Flash Sector 4]
    BL --> FW[应用区 / 暂存区 / 升级记录]
```

## 两端的职责

STM32 主任务均静态创建。ADC 每 100 ms 轮询，DHT11 约每 2 秒采样，CAN 任务 10 ms 轮询并独占 CAN1；按键任务消抖，显示任务和板级诊断任务使用低优先级。Monitor 检查 LED 任务、TIM3 及 CAN 任务进度，满足条件时喂独立看门狗。周期状态、超时和告警位可从 CAN 查看。有关具体周期、共享变量和限制见 [STM32 设计](04-stm32-design.md)和[工业化能力](09-industrial-capabilities.md)。

RK3568 的 `can_watch` 同时发送心跳和诊断探测，接收遥测、告警和资源状态，以单调时钟判断超时。`industrial-supervisor.sh` 管理 `can0` 与监控进程，BusyBox init 在启动时调用对应脚本。参数和升级分别通过独立工具执行，不在监控进程中混入擦写逻辑。见 [RK3568 设计](05-rk3568-design.md)。

## 一次数据往返

1. DHT11 任务完成采样，写入数值及有效标志；ADC 任务独立更新原始值。
2. CAN 任务在短临界区复制共享变量，然后发送 `0x101` / `0x102`。数据失效时发送明确的无效值，而不是把旧数据伪装成有效值。
3. `can_watch` 解析标准帧、统计序号，并向 STM32 定期发 `0x110` 心跳及 `0x7E1` 诊断请求。
4. STM32 按可配置超时判断心跳，组合传感器、温度和任务故障，在 `0x103` 公开状态；告警恢复后相应位清除。
5. RK3568 分别判断链路在线和设备告警；接口 down、报文超时和传感器故障是不同现象，不能互相代替。

帧的字节布局见 [CAN 协议](03-can-protocol.md)。发送入队或 CAN 硬件 ACK 都不等于对端业务已处理；诊断应答及参数应答提供应用层证据。

目前 `common/protocol/` 下文件还是空的占位文件，两端 ID 和编解码仍分别写在源码中；后续应将其整理成共享协议定义并加入跨语言测试，避免文档和实现漂移。

## 启动与升级

Bootloader 从内部 Flash 起始地址运行，校验已安装应用后跳转到 `0x08020000`。升级时 RK3568 分块发送到暂存区，CRC 校验成功后才记录待安装状态；复位后 Bootloader 复制并校验应用。参数区在独立扇区，不随应用升级擦除。全部分区、恢复办法及无签名限制见[升级说明](08-firmware-upgrade.md)。

## 阅读入口

建议依次看 [硬件连接](02-hardware-interface.md)、[协议](03-can-protocol.md)、[STM32](04-stm32-design.md)、[RK3568](05-rk3568-design.md)、[测试](06-test-plan.md)和[学习路线](10-learning-guide.md)。测试是否通过以[本次报告](test-results/2026-12-20/report.md)为准。
