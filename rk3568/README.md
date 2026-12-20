# RK3568 SocketCAN 通信验证

固件在线升级工具 `can_firmware_update` 的构建、操作与验证记录见 [Bootloader 与 CAN 固件升级](../docs/08-firmware-upgrade.md)。

`src/can_link_check.cpp` 是基于 Linux SocketCAN 的 C++ 收发程序，使用现有 STM32 主固件的遥测和诊断帧，不会发送设备启停命令。

- 接收 `0x101` 的 8 字节遥测，显示 ADC 原始值并统计帧数、序号跳变和重复帧。
- 每秒发送一帧 `0x7E1`，检查 STM32 返回的 `0x7E2` 8 字节是否与本次请求完全一致；每次使用不同的请求数据，800 ms 内未匹配记为超时。
- 运行结束打印统计并返回状态码：`0` 表示收到了遥测、所有请求均匹配且未观察到序号异常；`1` 表示测试不满足这些条件；`2` 表示参数、接口或系统调用错误。序号只有 8 位，统计不能检测相差 256 帧整数倍的丢失，也不能单独证明长时间稳定性。

## 编译

在本机 Ubuntu WSL，交叉编译器为 `aarch64-linux-gnu-g++`：

```sh
cd /mnt/c/Users/xiajh/industrial-device-debug/rk3568
make
```

默认生成静态链接的 AArch64 程序 `build/can_link_check`，可通过 `make CXX=其他交叉编译器` 覆盖编译器。静态链接避免依赖目标板的 C++ 运行库版本；如果构建环境不提供静态库，可按目标环境调整 `LDFLAGS`。

## 板上运行

程序本次已部署到 `/root/industrial-device-system/can_link_check`。RK3568 `can0` 必须已启用、与 STM32 波特率一致，并且 STM32 已运行项目主固件。如重启后 `can0` 处于关闭状态，以 root 执行：

```sh
ip link set can0 down
ip link set can0 type can bitrate 500000 restart-ms 100
ip link set can0 up
```

```sh
/root/industrial-device-system/can_link_check --interface can0 --seconds 60
```

`--seconds` 默认 30 秒，`--interval-ms` 默认为 1000 ms，最小 1000 ms。可运行 `--help` 查看参数。观察原始帧可使用 `candump can0`；验证设备的诊断应答也可用 `cansend can0 7E1#0123456789ABCDEF`，应在接收端看到 `7E2#0123456789ABCDEF`。本程序与 Python 脚本是可分别运行的测试工具，不提供开机自启服务。

## 实测记录

2026-12-05 使用 WSL 的 AArch64 GCC 13.3 静态交叉编译，在 RK3568 Buildroot 系统上运行。5 秒测试收到 50 帧遥测，5 次诊断均匹配；60 秒连续测试收到 600 帧，序号缺口、重复、乱序和格式错误均为 0，60 次诊断均匹配、超时为 0，结束时 can0 为 ERROR-ACTIVE。`candump` / `cansend` 也观察到请求 `7E1#0123456789ABCDEF` 对应的 `7E2#0123456789ABCDEF`。

这些结果证明该次短时测试的双向通信，不能代替长时间、负载、掉线重连或总线故障恢复验证。

## 持续监控与断连恢复

新增 `can_watch`，用于持续监控遥测及诊断应答、识别掉线并在接口可用后重新连接。`make` 同时生成 `build/can_link_check` 和 `build/can_watch`。RK3568 上运行：

`can_watch` 的摘要还显示 `temperature_c` 和 `humidity_percent`。无效采样或链路离线时显示 `invalid`；湿度帧超过 6 秒未更新也显示 `invalid`。这两个数值的帧格式见 [CAN 协议](../docs/03-can-protocol.md)。

```sh
/root/industrial-device-system/can_watch --seconds 120 --report-seconds 30
```

不指定 `--seconds` 时会持续运行至 Ctrl+C。监控策略、8 小时测试和断连测试步骤见 [CAN 长时间运行与恢复方案](../docs/07-can-reliability.md)。`can_watch` 不替代开启 `can0`，也不会更改位速率或开机设置。
