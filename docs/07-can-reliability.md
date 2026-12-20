# CAN 长时间运行与恢复方案

2026-12-20 更新：RK3568 已部署守护进程并发送 `0x110` 心跳，长时测试使用被动观察服务日志的 `run_soak.sh`，避免第二个监控进程增加流量。当前结果和新协议以 [工业化能力](09-industrial-capabilities.md)及[测试报告](test-results/2026-12-20/report.md)为准；下文为早期方案和历史记录。

## 简化方案

保持现有 500 kbit/s 和报文格式，不增加新协议或复杂框架：

1. RK3568 的 `can_watch` 持续接收 `0x101` 遥测，并每秒向 STM32 发送一次 `0x7E1` 诊断请求；只有近期同时收到遥测和与请求内容匹配的 `0x7E2` 应答，才判定在线。任一数据超过 3 秒未更新即离线，数据恢复后自动重新判定在线。3 秒是实验初值，不是实时性保证。
2. Socket 不可用时每秒尝试重新打开；程序不主动修改接口配置、不执行设备控制动作。CAN 线拔出时接口可能仍显示 UP，离线判断依靠上面的数据和应答超时。
3. RK3568 的 `can0` 使用 `restart-ms 100`，由 Linux CAN 驱动在发生 Bus-Off 后尝试自动重启。接口被人为 `down`、设备树未启用或线路故障时，不能依靠该选项自行解决；接口仍需外部启用，故障也须先排除。
4. STM32 初始化失败后每秒重试一次；CAN1 开启硬件自动 Bus-Off 恢复。任务周期性读取错误状态，观察到 Bus-Off 时取消旧发送请求，恢复后继续发送新数据。硬件能否恢复取决于总线恢复空闲；10 ms 轮询可能漏掉较短的 Bus-Off 状态，计数仅供观察，不能作为精确故障统计。ADC 和 LED 任务独立运行；目前没有设备启动/停止控制逻辑，也没有持久故障记录。

主固件调试变量：`can_service_init_retries`、`can_service_bus_off`、`can_service_bus_off_count`、`can_service_bus_recovered_count`、`can_service_esr`。`can_service_ready` 表示初始化成功，不代表对端在线；发送入队计数也不能证明对端收到。变量和计数在复位后不保留。

## RK3568 运行

RK3568 重启后若 CAN 接口关闭，先以 root 启用：

```sh
ip link set can0 down
ip link set can0 type can bitrate 500000 restart-ms 100
ip link set can0 up
```

持续监控（Ctrl+C 退出）：

```sh
/root/industrial-device-system/can_watch
```

限定测试 8 小时并每分钟输出累计统计：

```sh
nohup /root/industrial-device-system/can_watch --seconds 28800 --report-seconds 60 > /root/industrial-device-system/can-watch.log 2>&1 < /dev/null &
```

日志中的 `ONLINE` / `OFFLINE` 代表应用侧判断；`SUMMARY` 记录遥测、发送、匹配应答、超时、发送错误、掉线、恢复及序号统计。离线时 ADC 显示 `invalid`，避免把旧值当作在线数据。序号为 8 位，不能发现 256 帧整数倍丢失；离线期间不把缺失序号计入在线缺口。

## 验证方法和边界

1. **长时间**：接线固定、两端通电，连续运行 8 小时。检查应用是否持续运行、总线状态和计数；正常无干预场景下应无离线、超时、发送错误或可见序号缺口。时间、计数只作为实验验收条件，若环境有干扰需记录原因后重测。
2. **逻辑接口断连**：保持监测程序运行，临时将 RK3568 `can0` 置为 down，等待至少 5 秒再置为 up。应看到 `OFFLINE`、随后 `ONLINE`，以及 `disconnects` 和 `recoveries` 增加。接口 down/up 是可重复的软件模拟，不等同物理拔线。
3. **实际拔线**：在无危险负载的实验台上运行监测程序，断开 CAN 连接至少 5 秒再接回，检查同样的离线和恢复事件以及应答。保持两端供电与调试器连接，记录观察结果；不要把通信恢复当作设备允许自动启动。
4. **Bus-Off**：使用可控的 CAN 故障注入或分析设备制造并确认 Bus-Off，排除故障后观察 RK3568 的 `ip -details -statistics link show can0`、两端通信恢复及 STM32 对应变量。普通拔线不一定产生 Bus-Off，因此不能用拔线恢复冒充 Bus-Off 测试；未具备可控注入条件时只记录代码配置，不宣称通过。

## 本次结果

2026-12-06 已在 RK3568 部署 `can_watch`。关闭 `can0` 5 秒后重新启用，程序依次报告 `ONLINE → OFFLINE → ONLINE`，掉线和恢复计数均为 1；接口不存在时报告离线并持续重试。该测试属于逻辑接口断连。之后使用板上原有 STM32 固件连续运行 120 秒，收到 1200 帧遥测，120 次诊断请求均有匹配应答；超时、发送错误、掉线和可见序号异常均为 0。这是短时观察，不是 8 小时验收。

2026-12-06 已将包含上述 CAN 恢复配置及 DHT11 的主固件烧录到 STM32，并确认常态下遥测和诊断通信；本次没有重新制造物理断线或 Bus-Off，不能视为故障恢复上板验证。8 小时、物理拔线与实际 Bus-Off 均需单独执行和记录。
