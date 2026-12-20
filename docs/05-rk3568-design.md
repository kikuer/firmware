# RK3568 Linux 设计与操作

## 从设备树到应用

CAN 控制器和引脚由当前设备树及内核驱动提供为 `can0`；应用不直接访问控制器寄存器，而是使用 Linux SocketCAN 的 `PF_CAN/SOCK_RAW` 接口。驱动负责帧收发与状态报告，应用负责帧格式、超时、重试、数据有效性和业务决策。

当前设备 `192.168.0.125` 的系统使用 BusyBox init。`/etc/init.d/S95industrial-can` 启动 `/root/industrial-device-system/industrial-supervisor.sh`；守护脚本检查接口、确保 500 kbit/s / `restart-ms 100`，并在 `can_watch` 意外退出后重启。接口被设置为 down 时也会尝试重新启用；如果接口已 up，脚本不会强制改变已有位速率。改变配置前需先停止服务。开机脚本已安装，进程和接口恢复已实际测试；完整的重启开机流程仍待单独记录。

```mermaid
flowchart TD
  INIT[BusyBox init] --> SUP[industrial-supervisor]
  SUP -->|检查 / 重启| IF[can0]
  SUP -->|启动 / 重启| WATCH[can_watch]
  WATCH -->|心跳 + 诊断请求| IF
  IF -->|遥测 + 告警 + 资源| WATCH
  WATCH --> LOG[有 UTC 时间的日志]
  CLI[can_config / can_stress / update_firmware] --> IF
```

## 工具和日志

| 文件 | 职责 |
| --- | --- |
| `src/can_watch.cpp` | 在线状态、心跳、诊断请求、序号、CAN 错误帧和设备状态 |
| `src/sequence_tracker.h` | 8 位序号回绕、缺口、重复及乱序统计 |
| `src/can_config.cpp` | 有范围校验的参数写入与应答检查 |
| `src/can_stress.cpp` | 限速、限时发送实验帧，最多 1000 帧/秒、60 秒 |
| `src/can_firmware_update.cpp` | 分块升级与安装镜像身份核对 |
| `update_firmware.sh` | 升级时暂停并随后恢复本项目监控服务 |
| `init/industrial-supervisor.sh` | can0 和监控进程的轻量守护，日志控制在约两份 1 MiB |
| `tests/run_soak.sh` | 被动观察已有监控日志，不额外发送心跳或诊断帧 |

主机 WSL 在仓库根目录执行 `make -C rk3568`，默认静态链接 AArch64 版本。当前设备上的目录为 `/root/industrial-device-system/`。服务日志位于 `logs/can-watch.log`；轮转采用复制后截断，允许极少量并发日志丢失，因此不适合审计日志。记录中的时间为 UTC，超时判断使用单调时钟，不依赖系统时钟校准。

```sh
# 查看状态和最近日志
ip -details -statistics link show can0
tail -f /root/industrial-device-system/logs/can-watch.log
# 停止、启动或重启服务
/etc/init.d/S95industrial-can stop
/etc/init.d/S95industrial-can start
/etc/init.d/S95industrial-can restart
```

服务持续发送心跳；如果故意停止服务或升级固件，STM32 通信超时告警可能短暂出现。温度阈值和超时参数的写法及其风险见[工业化能力](09-industrial-capabilities.md)。

## 资源和可靠性

`cpu_ms` 是进程累计用户态与内核态 CPU 时间；相邻两次差值除以经过的墙上时间可近似计算单核使用率。`rss_kib` 来自 `/proc/self/status`，`peak_rss_kib` 来自 `getrusage`；本板曾出现 RSS 仅 4 KiB 而峰值超过 1 MiB 的矛盾值，需结合内核和工具复核，不应直接作为内存验收结论。MCU CPU 和最低任务栈通过 `0x104` 上报，有各自的测量边界。

Linux 接口自动启用、Socket 重连、`restart-ms`、业务超时是不同层次。驱动能自动尝试 Bus-Off 恢复，不代表故障已排除，更不代表设备可以自动启动负载。当前没有 systemd、数据库、远程管理 API 或硬实时保证；扩展方向见[学习路线](10-learning-guide.md)。
