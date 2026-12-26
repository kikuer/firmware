# WSL CAN 基础 Demo：固定参数版

四个程序分别展示一个重点，直接运行即可，均没有命令行参数。接口、ID、数据、次数和间隔固定写在 [can_config.h](can_config.h) 中；修改后手动重新编译。

| 程序 | 重点 | 源码 |
| --- | --- | --- |
| `can_tx` | 构造帧并原样发送 5 次 | [can_tx.cpp](can_tx.cpp) |
| `can_rx` | 接收、过滤和字段解码 | [can_rx.cpp](can_rx.cpp) |
| `can_node` | 检查请求，用另一 ID 回显 | [can_node.cpp](can_node.cpp) |
| `can_ping` | 发送 10 个请求，等待并核对应答 | [can_ping.cpp](can_ping.cpp) |

结合命令阅读 [代码详解](code-walkthrough.md)，进阶按 [CAN 学习路线](../../docs/13-can-learning-route.md) 进行。建议先读 `can_tx.cpp` 的 `main()`，再看 [公共收发实现](can_common.cpp)。

## 1. 准备和编译

当前代码位于 Windows 桌面 `C:\Users\xiajh\Desktop\firmware`，在 WSL 主机 `xiajh-1024` 中通过 `/mnt/c/Users/xiajh/Desktop/firmware` 读取。构建产物放在 `/users/ems/can-learning/build/desktop-can-basics`。使用 C++11、CMake 和 make，不设置环境变量。

```sh
sudo sh /mnt/c/Users/xiajh/Desktop/firmware/labs/can-basics/setup_vcan.sh
cmake -S /mnt/c/Users/xiajh/Desktop/firmware/labs/can-basics -B /users/ems/can-learning/build/desktop-can-basics -G "Unix Makefiles" -DCMAKE_BUILD_TYPE=Debug
make -C /users/ems/can-learning/build/desktop-can-basics -j4
```

依赖为 `build-essential`、`cmake`、`iproute2` 和 `can-utils`。程序输出英文日志，教学源码使用 UTF-8。

准备脚本会检查模块和接口；模块安装文件缺失时，从 `/users/ems/can-learning/modules/<当前内核版本>/vcan.ko` 恢复，再创建或复用 `vcan0`。可重复执行。升级内核后需要准备对应版本模块；故障处理见 [vcan 恢复记录](../../docs/test-results/2026-12-24/can-vcan-recovery.md)。

## 2. 先做单向收发

终端 A：

```sh
/users/ems/can-learning/build/desktop-can-basics/can_rx
```

终端 B：

```sh
/users/ems/can-learning/build/desktop-can-basics/can_tx
```

发送端发送 5 条相同帧，接收端应输出 5 条 `RX` 和相应的字段：

```text
RX 321 [8] 01 01 EB 00 00 08 01 00
DATA version=1 seq=1 temperature=23.5 adc=2048 request_no=1
```

接收端持续运行，按 Ctrl+C 结束。默认只接收标准数据帧 `0x321`；要观察全部标准数据帧，将 `can_config.h` 中的 `receive_mask` 改为 0 后手动重新编译。

## 3. 再做请求与应答

终端 A 启动节点：

```sh
/users/ems/can-learning/build/desktop-can-basics/can_node
```

终端 B：

```sh
/users/ems/can-learning/build/desktop-can-basics/can_ping
```

终端 C 可独立抓包：

```sh
candump -ta 'vcan0,321:C00007FF,322:C00007FF'
```

预期 `SUMMARY expected=10 matched=10`。节点只接收 `0x321`，长度为 8、版本为 1 时，用 `0x322` 原样回显。`can_ping` 比较 ID、长度和全部载荷；单次应答等待约 500 ms，到期后继续下一请求。没有节点时，10 次请求均超时，最终返回 1。

## 4. 固定值和教学数据

| 固定值 | 默认值 | 修改位置 |
| --- | --- | --- |
| 接口 | `vcan0` | `interface_name` |
| 请求 / 应答 ID | `0x321 / 0x322` | `request_id / reply_id` |
| 发送次数 | 5 | `transmit_count` |
| 往返次数 | 10 | `request_count` |
| 相邻操作间隔 | 100 ms | `interval_ms` |
| 应答等待 | 500 ms | `reply_timeout_ms` |
| 原样发送的 ID / 数据 / 长度 | `0x321` / 8 字节 | `transmit_id / transmit_data / transmit_length` |

所有固定值均在 `can_config.h` 中。`can_tx` 原样重复数据，`can_ping` 自动递增序号和请求号。间隔从发送完成或应答等待结束后开始计算，不代表严格周期。

| 字节 | 内容 |
| --- | --- |
| 0 | 版本 1 |
| 1 | 8 位序号，256 回绕 |
| 2–3 | int16 小端温度，单位 0.1 ℃ |
| 4–5 | uint16 小端 ADC |
| 6–7 | uint16 小端请求号 |

临时发送其他 ID、空帧、短帧、错误版本或负温度，可直接用 `cansend`，命令和代码分支对照见代码详解。`can_frame` 的系统接口结构与业务载荷不是同一层，程序按字节编解码。

## 5. 保存和回放

先运行 `can_node`，在抓包终端开始记录，再运行一次 `can_ping`：

```sh
mkdir -p /users/ems/can-learning/logs/can-basics
candump -L -n 20 'vcan0,321:C00007FF,322:C00007FF' > /users/ems/can-learning/logs/can-basics/demo.log
```

默认 10 次往返产生 20 帧，记录自动结束。**停止节点后**，另开 `candump` 观察，再回放：

```sh
canplayer -I /users/ems/can-learning/logs/can-basics/demo.log vcan0=vcan0
```

日志已经包含应答，节点仍在线会为回放的请求额外生成应答。回放文件与新记录文件不能使用同一个路径。历史 [20 帧抓包样例](../../docs/test-results/2026-12-22/can-demo.log) 仍可用于练习。

## 6. 自动验证

停止自己的节点和发送实验后，使用默认固定值执行：

```sh
ctest --test-dir /users/ems/can-learning/build/desktop-can-basics --output-on-failure
```

包含两项：协议字节向量测试，以及四个程序在 vcan 上的集成测试。覆盖往返、抓包回放、固定发送、过滤、空帧、负温度、错误业务格式、无应答和信号退出；参数解析已删除，因此不再测试命令行参数错误。学习时改动固定值后，运行这套基准测试前先恢复默认值并手动编译。

本版重构与验证结果见 [2026-12-24 固定参数版记录](../../docs/test-results/2026-12-24/can-demo-redesign.md)。

## 7. 实验边界

`vcan` 验证软件收发、过滤和日志，真实 ACK、仲裁、电气接线和 Bus-Off 留到实板验证。`TX` 只说明内核接受发送；匹配应答才说明本教学节点处理过请求。

当前回显服务不是 CANopen。现有 STM32 固件也没有 `0x321/0x322` 服务，接实板先按 [现有协议](../../docs/03-can-protocol.md) 监听 `0x101`，再使用 `0x7E1/0x7E2` 诊断。
