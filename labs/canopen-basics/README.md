# CANopen 学习与使用：WSL 固定参数 Demo

**先启动一个真正的 CANopen 节点，再用抓包解释 NMT、心跳、SDO 和 PDO。** 本实验接在 [CAN 基础 Demo](../can-basics/README.md) 后面，采用 CANopenNode 协议栈、Linux SocketCAN、C++11 应用、CMake + make。程序无命令行参数，不使用 Python，不设置环境变量。

## 1. 先分清这五个概念

| 概念 | 结论 | 本实验中的例子 |
| --- | --- | --- |
| CAN | 传输 ID 和数据帧 | `vcan0` 上发送一帧 |
| CANopen | 约定 ID 的用途、设备状态和访问方式 | NMT、SDO、PDO、心跳 |
| 对象字典 OD | 设备参数与业务值的目录 | `0x2000:00` 是温度 |
| SDO | 按索引/子索引读写对象，有请求与响应 | 读取温度、修改心跳周期 |
| PDO | 按事先约定的映射传送过程数据 | 每 100 ms 发送温度和 ADC |

`0x2000` 是对象索引，不是 CAN ID。节点 1 的 SDO 请求 ID 是 `0x601`，其载荷说明要访问 `0x2000:00`。SDO upload 表示从节点读出，download 表示向节点写入；TPDO/RPDO 的方向以设备节点为参照。

```mermaid
flowchart LR
    A[cansend：NMT / SDO 请求 / RPDO] --> B[vcan0]
    B --> C[canopen_node：Node-ID 1]
    C --> D[对象字典：温度 / ADC / LED]
    C -->|心跳 / SDO 响应 / TPDO| B
    B --> E[candump：观察实际报文]
```

## 2. 源码、构建和运行

本仓库位于 Windows 桌面 `C:\Users\xiajh\Desktop\firmware`。WSL 中源码目录为 `/mnt/c/Users/xiajh/Desktop/firmware/labs/canopen-basics`，构建目录为 `/users/ems/can-learning/build/desktop-canopen-basics`。依赖已下载到 `third_party/canopen`，构建时不联网。应用使用 C++11，第三方协议栈使用 C99，版本与许可证见 [依赖记录](../../third_party/canopen/README.md)。

| 文件 | 关注点 |
| --- | --- |
| [canopen_node.cpp](canopen_node.cpp) | 主循环、复位、模拟 LED 日志 |
| [canopen_config.h](canopen_config.h) | 固定接口、节点号、周期和初始业务值 |
| [demo_od.cpp](demo_od.cpp) | 追加三个业务对象，设置 PDO 默认映射 |
| [canopen_runtime.cpp](canopen_runtime.cpp) | 初始化协议栈，驱动事件循环 |
| [demo.eds](demo.eds) | 工具可读取的对象描述与默认值 |

手动执行：

```sh
sudo sh /mnt/c/Users/xiajh/Desktop/firmware/labs/can-basics/setup_vcan.sh
cmake -S /mnt/c/Users/xiajh/Desktop/firmware/labs/canopen-basics -B /users/ems/can-learning/build/desktop-canopen-basics -G "Unix Makefiles" -DCMAKE_BUILD_TYPE=Debug
make -C /users/ems/can-learning/build/desktop-canopen-basics -j4
```

使用已有的 `gcc/g++`、`cmake`、`make`、`can-utils` 和 `iproute2`。vcan 准备复用原来的恢复脚本，不重复编译内核模块。

先在终端 A 抓包，再在终端 B 启动节点：

```sh
candump -ta 'vcan0,000:C00007FF,080:C00007FF,081:C00007FF,181:C00007FF,201:C00007FF,581:C00007FF,601:C00007FF,701:C00007FF'
```

```sh
/users/ems/can-learning/build/desktop-canopen-basics/canopen_node
```

终端 C 用于下面的 `cansend`。只有一个 Node-ID=1 的教学节点运行即可，实验结束在 B 按 Ctrl+C。

预期先看到 `701#00`（Boot-up），随后看到 `701#7F`（预操作心跳）。首次心跳等待约 500 ms，之后默认周期 1000 ms。默认没有 `0x181` 周期帧，因为还没进入 Operational。

| 功能 | 节点 1 的 CAN ID | 载荷含义 |
| --- | --- | --- |
| NMT | `0x000` | 命令 + 目标节点号 |
| SYNC | `0x080` | 本实验使用空载荷同步帧 |
| EMCY | `0x081` | 协议栈异常事件，非周期遥测 |
| TPDO1 / RPDO1 | `0x181 / 0x201` | 温度+ADC / 模拟 LED |
| SDO 响应 / 请求 | `0x581 / 0x601` | 对象字典访问 |
| Boot-up / Heartbeat | `0x701` | 启动或当前 NMT 状态 |

## 3. 实验一：SDO 读取对象，先看清每个字节

在 C 逐条执行，每次在 A 看到对应响应后再发下一条 SDO 请求：

```sh
cansend vcan0 601#4000100000000000
cansend vcan0 601#4000200000000000
cansend vcan0 601#4001200000000000
```

在 A 观察预期应答：

```text
581#4300100000000000
581#4B002000EB000000
581#4B01200000080000
```

分别读取设备类型 `0x1000:00`、温度 `0x2000:00` 和 ADC `0x2001:00`。设备类型和身份使用教学占位值 0，未声明任何正式设备配置文件或注册厂商身份。

以温度请求为例：

| 字节 | 值 | 含义 |
| --- | --- | --- |
| 0 | `40` | 发起 SDO upload |
| 1–2 | `00 20` | 小端索引 `0x2000` |
| 3 | `00` | 子索引 0 |
| 4–7 | `00 00 00 00` | 请求中保留 |

应答 `4B` 表示 expedited upload，实际有效数据是两字节 `EB 00`，即 235，按单位显示为 23.5 ℃。`43` 是四字节返回，`4F` 是一字节返回；SDO 这一帧的 DLC 仍为 8。

这些载荷格式由协议栈处理；应用只把变量地址、长度、读写权限放进对象字典。

## 4. 实验二：SDO 写入、读回与错误响应

### 改变模拟 LED

```sh
cansend vcan0 601#2F02200001000000
cansend vcan0 601#4002200000000000
```

预期响应为 `581#6002200000000000`、`581#4F02200001000000`，B 的日志出现 `LED value=1`。`2F` 表示写入一字节；`60` 表示本次 download 成功。这里改变的是内存中的模拟值，不控制真实硬件。

### 把心跳改成 500 ms

```sh
cansend vcan0 601#2B171000F4010000
cansend vcan0 601#4017100000000000
```

预期响应为 `581#6017100000000000`、`581#4B171000F4010000`。`2B` 表示写入两字节，`F4 01` 是 500。另开终端只观察心跳间隔：

```sh
candump -td 'vcan0,701:C00007FF'
```

稳定后间隔约 0.5 秒。第一次切换处的间隔可能不同，不用它判断稳定周期。

### 故意访问失败

温度只读，尝试写入；再读取不存在的 `0x2999:00`：

```sh
cansend vcan0 601#2B00200001000000
cansend vcan0 601#4099290000000000
```

预期分别为：

```text
581#8000200002000106
581#8099290000000206
```

响应以 `80` 开头表示 SDO abort，最后四字节为小端错误码：`02 00 01 06` → `0x06010002`，写只读对象；`00 00 02 06` → `0x06020000`，对象不存在。收到 `0x581` 不代表业务一定成功。

## 5. 实验三：NMT 状态决定服务能否工作

| 状态 | 心跳字节 | SDO | PDO |
| --- | --- | --- | --- |
| Pre-operational | `7F` | 可以读写 | 不进行通信 |
| Operational | `05` | 可以读写 | 可以通信 |
| Stopped | `04` | 不处理请求 | 不进行通信 |

在 C 启动节点 1：

```sh
cansend vcan0 000#0101
```

预期心跳变为 `701#05`，并每约 100 ms 出现 `181#EB000008`。前一个 `01` 是启动命令，后一个 `01` 是节点号。NMT 本身没有单独的确认帧，应结合后续心跳或 PDO 判断状态。

暂停 PDO，保留 SDO：

```sh
cansend vcan0 000#8001
cansend vcan0 601#4000200000000000
```

预期 `0x181` 停止，温度 SDO 仍能返回；心跳为 `7F`。

进入停止状态，再尝试 SDO：

```sh
cansend vcan0 000#0201
cansend vcan0 601#4000200000000000
```

预期继续有 `701#04`，没有这次 SDO 响应。`cansend` 只是发帧，不会替你等待 SDO 超时。最后用 `000#0101` 恢复运行。目标节点号 `00` 表示广播，本实验先只操作节点 1。

## 6. 实验四：PDO 映射和模拟 LED

当前预设：

| PDO | 映射 | 长度与载荷 |
| --- | --- | --- |
| TPDO1 `0x181` | `0x2000:00` int16 + `0x2001:00` uint16 | 4 字节：`EB 00 00 08` |
| RPDO1 `0x201` | `0x2002:00` uint8 | 1 字节：LED 值 |

确保为 Operational 后，在 C 逐条执行；RPDO 后稍等片刻，再用 SDO 读回：

```sh
cansend vcan0 000#0101
cansend vcan0 201#00
cansend vcan0 601#4002200000000000
cansend vcan0 201#01
cansend vcan0 601#4002200000000000
```

预期 LED 日志变化，SDO 读回值分别为 0 和 1。逐条发送并观察响应，给节点留出处理时间；自动验证脚本会等待后再读取。

PDO 没有逐帧的 SDO 式确认。通过日志、后续 SDO 读回或应用反馈判断值是否已处理。预操作状态发送 `201#01` 不会更新业务值。

映射表在 `0x1A00` 和 `0x1600`。例如：

```sh
cansend vcan0 601#40001A0100000000
```

预期 `581#43001A0110000020`，后四字节组成映射值 `0x20000010`。格式为 `索引(16 bit) | 子索引(8 bit) | 位数(8 bit)`：它代表 `0x2000:00` 的 16 bit。另一项 `0x20010010` 是 ADC；RPDO 映射值 `0x20020008` 是 LED 的 8 bit。

## 7. 实验五：从周期发送改成 SYNC 触发

先进入预操作，并禁用 TPDO1；设置传输类型 1、周期事件定时器 0，再启用：

```sh
cansend vcan0 000#8001
cansend vcan0 601#23001801810100C0
cansend vcan0 601#2F00180201000000
cansend vcan0 601#2B00180500000000
cansend vcan0 601#2300180181010040
```

每条 SDO 写入应看到以 `60` 开头、索引与子索引对应的响应后，再发下一条。这里 `0x1800:01` 的 bit31 控制禁用，bit30 禁止 RTR；`0x1800:02=1` 表示每个 SYNC 发送一次，`0x1800:05=0` 关闭事件定时器。

启动后主动发送 SYNC：

```sh
cansend vcan0 000#0101
cansend vcan0 080#
cansend vcan0 080#
```

预期不再每 100 ms 自动出现 TPDO；每次 SYNC 后出现一帧 `181#EB000008`。SYNC 不是“要求所有设备立即执行某个业务”的通用指令，实际行为取决于各 PDO 配置。

## 8. 实验六：通信复位与节点复位

先用 SDO 将 LED 改为 1，再发通信复位：

```sh
cansend vcan0 601#2F02200001000000
cansend vcan0 000#8201
```

等抓到 `701#00` 后再读：

```sh
cansend vcan0 601#4017100000000000
cansend vcan0 601#4002200000000000
```

预期心跳参数恢复 1000 ms、LED 仍为 1，节点回到预操作。PDO 也恢复默认的 100 ms 异步配置，需 `000#0101` 后才继续发送。

再执行节点复位：

```sh
cansend vcan0 000#8101
```

等再次 Boot-up 后读 LED，预期恢复为 0。代码在本进程内完成复位，不重启 WSL。实验没有文件持久化服务；通过 SDO 修改的通信参数不在重启后保留。

## 9. 保存抓包、自动验证与下一步

开始记录，再操作节点：

```sh
mkdir -p /users/ems/can-learning/logs/canopen-basics
candump -L 'vcan0,000:C00007FF,080:C00007FF,181:C00007FF,201:C00007FF,581:C00007FF,601:C00007FF,701:C00007FF' > /users/ems/can-learning/logs/canopen-basics/session.log
```

用 Ctrl+C 停止记录。CANopen 抓包包含改变状态和参数的命令，回放会重新执行这些交互；先在独立虚拟实验里理解每条命令，再尝试回放。

手动构建后，停止自己启动的教学节点和其他发送实验，再执行：

```sh
ctest --test-dir /users/ems/can-learning/build/desktop-canopen-basics --output-on-failure
```

[验证脚本](verify_canopen.sh) 会启动自己的节点，检查 Boot-up、NMT、SDO 读写/abort、500 ms 心跳、TPDO/RPDO、SYNC、两种复位和信号退出。它只结束自己创建的进程，测试依赖默认配置以及没有其他 Node-ID=1 的节点。

**已按本次授权完成 CMake + make 编译，并通过 WSL/vcan 集成验证：1 个 CTest 测试、8 组检查，用时 7.04 秒。** 实际 [27 帧抓包](../../docs/test-results/2026-12-24/canopen-session.log) 和 [节点日志](../../docs/test-results/2026-12-24/canopen-session-node.log) 可用于对照阅读，完整结果见 [实现与验证记录](../../docs/test-results/2026-12-24/canopen-lab.md)。

接下来对照 [代码详解](code-walkthrough.md) 理解初始化与对象字典，再沿 [学习路线](../../docs/13-can-learning-route.md) 做 Heartbeat consumer、EMCY 故障注入、PDO 动态重映射、多节点与实板移植。当前 STM32 主固件仍是私有协议，尚未接入 CANopen。本实验的 vcan 验证范围不包含物理仲裁、ACK 和 Bus-Off。

协议解释可参考 [CiA CANopen](https://www.can-cia.org/can-knowledge/canopen)、[NMT](https://www.can-cia.org/can-knowledge/network-management)、[SDO](https://www.can-cia.org/can-knowledge/sdo-protocol)、[PDO](https://www.can-cia.org/can-knowledge/pdo-protocol) 和 [CANopenNode 文档](https://canopennode.github.io/CANopenNode/)。
