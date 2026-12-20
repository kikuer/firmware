# 测试计划与验收

先在主机测试纯逻辑，再进行独立或隔离环境下的硬件测试，最后验证主固件和两板。**能够编译、能够发送以及对端实际处理是三种不同证据。** 结果须记录时间、固件版本、连接、操作、数据和限制；本次证据见[测试报告](test-results/2026-12-20/report.md)。

## 主机可重复测试

在 WSL 仓库根目录执行：

```sh
cc -std=c11 -Wall -Wextra -Werror -Istm32/App stm32/App/health_logic.c stm32/App/parameter_store.c stm32/App/telemetry_schedule.c stm32/tests/industrial_core_test.c -o /tmp/industrial-core-test && /tmp/industrial-core-test
cc -std=c11 -Wall -Wextra -Werror -Istm32/Bootloader stm32/Bootloader/update_core.c stm32/tests/bootloader/update_core_test.c -o /tmp/boot-test && /tmp/boot-test
g++ -std=c++17 -Wall -Wextra -Werror -Irk3568/src rk3568/tests/sequence_test.cpp -o /tmp/sequence-test && /tmp/sequence-test
```

分别覆盖心跳回绕、告警及恢复、参数范围、断写和 CRC、升级断点恢复，以及序号丢失/重复/乱序与回绕；这些测试不等于真实电源故障或总线压力测试。

## 板上测试矩阵

| 项目 | 方法 | 判断与限制 |
| --- | --- | --- |
| 常态链路 | 运行 `can_watch`，观察遥测、应答、心跳和 `0x103` | 观察在线、零超时；至少记录实际持续时间 |
| 超时与恢复 | 隔离实验台中暂时停心跳、恢复 | STM32 告警位置位/清除；接口 down 不等于物理拔线 |
| 参数 | 暂时设低温度阈值，观察告警，复位后读取，再恢复默认 | 记录确认帧、复位后的值及恢复结果；不可在生产负载上试 |
| 看门狗 | 停止 TIM3 中断或指定被监控任务，观察复位原因 | 仅说明覆盖到的触发场景；调试器暂停不等同断电 |
| 丢帧与乱序 | 主机序号测试，现场结合诊断超时和统计 | 8 位序号无法发现 256 帧整数倍缺失 |
| 总线压力 | 隔离总线运行 `can_stress can0 1000 25`，同时记录监控和驱动计数 | 发送到内核队列不等于对端全部接收；需比较故障前后计数 |
| Bus-Off | 使用可控故障注入设备，记录两端状态和恢复 | 无设备时不得用普通拔线冒充 Bus-Off 验证 |
| 资源 | 记录 `0x104` CPU、最小栈、任务数及 RK 进程统计 | CPU 是估计；栈高水位是历史最小剩余字数，不是字节 |
| 长时间 | `run_soak.sh` 被动观察守护进程 8 小时 | 只有进程完成、`result.txt` 为 PASS 且证据完整才通过 |
| OTA | CRC 错误、传输中断、安装、镜像身份、重启恢复 | 真实断电覆盖所有安装阶段尚未完成；升级无签名 |

压力工具发送 `0x6A0`，仅用于隔离实验总线；不应在未知设备或带危险负载的总线上使用。`run_soak.sh` 是严格实验标准，出现传感器异常、诊断超时、错误帧、栈余量低或服务重启会失败；FAIL 需要查看原始日志定位，不能当作软件崩溃的同义词。

需要验证接收和发送拥塞时，可在隔离测试台执行 `can_stress can0 400 2 --diagnostic-requests`；该模式发送 `0x7E1`，会触发大量应答，并可能使正常遥测和诊断延迟。程序强制限制该模式最多 400 帧/秒和 5 秒，测试后查看 `MCU_TX_REJECTED`、超时、序号及恢复情况。
