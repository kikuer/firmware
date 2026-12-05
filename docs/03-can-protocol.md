# CAN 最小通信协议与实测

当前链路使用 Classical CAN 标准帧、500 kbit/s，STM32 CAN1 为 PA11 RX / PA12 TX，P5 必须切至 CAN；RK3568 板载 CAN 接口在当前系统中为 `can0`。两端使用各自的收发器连接 CAN-H 与 CAN-L。STM32 使用 16 MHz APB1、预分频 2、1+13+2 时间量子，采样点 87.5%；RK3568 当前 `can0` 实测配置为 500 kbit/s、采样点 87.5%。

## 遥测 0x101（STM32 → RK3568）

固定 8 字节，每约 100 ms 尝试发送一次；多字节值小端。序号按尝试发送递增，因此接收间隙可能反映丢帧或发送未入队。

| 字节 | 当前含义 |
| --- | --- |
| 0–1 | 温度占位 `00 80`（int16 的 `-32768`，表示无效） |
| 2–3 | ADC 原始值 0–4095；`0xFFFF` 表示无效 |
| 4–5 | 转速占位 `FF FF`，表示无效 |
| 6 | 设备状态占位 `FF`，表示未实现 |
| 7 | 8 位循环序号 |

## 双向诊断（临时测试 ID）

RK3568 发标准数据帧 ID `0x7E1`、DLC 8；STM32 接收到符合格式的帧后，使用 ID `0x7E2` 返回相同 8 字节。测试负载可随机生成，以区分旧帧。这只是链路诊断，不执行设备控制命令；`0x201`、`0x203`、`0x301` 等正式业务报文尚未实现。

## RK3568 使用

本次已将 `can0` 临时配置并启用，未修改开机配置。重启后如接口未启动，以 root 在 RK3568 执行：

```sh
ip link set can0 down
ip link set can0 type can bitrate 500000 restart-ms 100
ip link set can0 up
python3 /root/industrial-device-system/can_monitor.py --seconds 5 --ping
```

脚本同时保存在项目的 `rk3568/can_monitor.py`，不需要第三方 Python 包。`--ping` 发送一次随机诊断帧并核对回复；接收至少一帧遥测且诊断匹配时以状态码 0 退出。直接监听可使用 `candump can0`。

## 验证记录与边界

2026-12-05 在用户确认 P5 切至 CAN 后，独立测试帧在两板间双向往返；随后烧录主固件，RK3568 在 3 秒内接收到 30 帧 `0x101`，ADC 值约 3891–3894，随机诊断请求和应答的 8 字节完全一致。RK3568 的 can0 状态为 ERROR-ACTIVE。ADC 值对应当时的实际输入，不代表固定电压或校准结果。

主固件以 10 ms 周期轮询 FIFO，尚未实现中断接收队列、业务控制命令、丢帧监测、掉线告警或 STM32 自动 Bus-Off 恢复。`can_service_telemetry_queued` 和 `can_service_reply_queued` 只表示帧已进入发送邮箱，不能证明对端已接收；可借助 RK3568 抓包和诊断往返验证。高总线负载、掉线恢复及长期稳定性尚未测试。
