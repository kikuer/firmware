# CAN Demo 代码详解：固定参数，直接观察收发

阅读顺序：**先看四个 `main()`，再看公共收发实现；每一步用测试命令验证。** 四个程序均没有命令行参数，接口、ID、次数和数据都固定在 [can_config.h](can_config.h) 中。修改常量后手动重新编译。

## 1. 新结构与固定值

| 文件 | 先关注什么 |
| --- | --- |
| [can_tx.cpp](can_tx.cpp) | 构造帧 → 发送 → 等待 → 关闭 |
| [can_rx.cpp](can_rx.cpp) | 等待 → 读取 → 打印与解码 |
| [can_node.cpp](can_node.cpp) | 收请求 → 检查长度/版本 → 改 ID 回显 |
| [can_ping.cpp](can_ping.cpp) | 构造请求 → 发出 → 限时等待 → 核对应答 |
| [can_common.cpp](can_common.cpp)、[can_common.h](can_common.h) | 四个程序复用的 SocketCAN、时间和日志函数 |
| [can_config.h](can_config.h) | 全部固定实验值 |

每个程序都有独立的进程、socket 和退出标志，通过 `vcan0` 交换帧；它们不是共享一个 C++ 对象。

默认接口为 `vcan0`，请求 ID 为 `0x321`，应答 ID 为 `0x322`。`can_tx` 发 5 次相同数据，`can_ping` 发 10 次请求；间隔为 100 ms，应答等待为 500 ms。`can_rx` 默认精确接收标准数据帧 `0x321`。

```mermaid
flowchart LR
    A[can_tx / can_ping] -->|0x321| B[vcan0]
    B --> C[can_rx / can_node]
    C -->|can_node 回显 0x322| B
    B --> D[can_ping / candump]
```

## 2. 准备：只做一次环境和构建检查

```sh
sudo sh /mnt/c/Users/xiajh/Desktop/firmware/labs/can-basics/setup_vcan.sh
cmake -S /mnt/c/Users/xiajh/Desktop/firmware/labs/can-basics -B /users/ems/can-learning/build/desktop-can-basics -G "Unix Makefiles" -DCMAKE_BUILD_TYPE=Debug
make -C /users/ems/can-learning/build/desktop-can-basics -j4
```

准备脚本负责模块和接口，CMake 生成 Makefile，make 编译四个应用。模块缺失不是应用收发逻辑错误，处理方式见 [恢复记录](../../docs/test-results/2026-12-24/can-vcan-recovery.md)。

以下实验约定：A 运行接收端或节点，B 运行发送端，C 可独立抓包。每个实验结束后，用 Ctrl+C 结束自己持续运行的节点或接收端，避免混入其他发送流量。

## 3. 实验一：单向发送，读懂 `can_tx.cpp`

终端 A：

```sh
/users/ems/can-learning/build/desktop-can-basics/can_rx
```

终端 B：

```sh
/users/ems/can-learning/build/desktop-can-basics/can_tx
```

B 应打印 5 条相同的 `TX`；A 应收到 5 条对应消息，每条包括：

```text
RX 321 [8] 01 01 EB 00 00 08 01 00
DATA version=1 seq=1 temperature=23.5 adc=2048 request_no=1
```

### 对照主流程

`can_tx.cpp` 的核心就是构造帧和循环发送：

```cpp
can_frame frame = {};
frame.can_id = transmit_id;
frame.can_dlc = transmit_length;
std::memcpy(frame.data, transmit_data, transmit_length);
```

这些值来自配置头文件，当前等于 ID `0x321`、长度 8、载荷 `01 01 EB 00 00 08 01 00`。`can_frame frame = {}` 初始化字段，随后明确填入要发送的数据。

循环中的两个动作是：

```cpp
send_frame(socket_fd, frame);
wait_interval(interval_ms);
```

实际源码还检查发送结果，并且只在两帧之间等待，最后一帧后直接关闭 socket。因此 5 次、100 ms 间隔，通常经历约 4 次等待，而不是 5 次。

### 再往下一层：真正发送在哪里

`send_frame()` 的核心语句是：

```cpp
write(socket_fd, &frame, sizeof(frame));
```

这里传的是完整系统接口结构。Linux Classical CAN 的 `can_frame` 占 16 字节，业务数据最多 8 字节；不能把写入长度改成 `frame.can_dlc`。

发送函数检查返回值是否为完整帧大小。`EINTR` 且仍在运行时重试；其他发送错误返回失败。日志出现 `TX` 只表示本次写入被内核接受，不证明对端已经处理请求。

发送端还将本 socket 的接收过滤器设为空，因为它不读取数据；这不会关闭其他进程或 `candump` 的接收。

## 4. 实验二：过滤、空帧和负温度，读懂 `can_rx.cpp`

保留终端 A 的 `can_rx`，在 B 依次执行：

```sh
cansend vcan0 00000321#01
cansend vcan0 321#R8
cansend vcan0 320#01
cansend vcan0 321#
cansend vcan0 321#01019CFF00080100
```

预期只收到后两条：

```text
RX 321 [0]
RX 321 [8] 01 01 9C FF 00 08 01 00
DATA version=1 seq=1 temperature=-10.0 adc=2048 request_no=1
```

### 过滤发生在 `open_can()`

接收程序固定调用：

```cpp
open_can(receive_id, receive_mask);
```

默认两个值是 `0x321`、`CAN_SFF_MASK`。公共函数再加入格式位：

```cpp
filter.can_id = filter_id;
filter.can_mask = filter_mask | CAN_EFF_FLAG | CAN_RTR_FLAG;
```

最终掩码为 `0xC00007FF`，比较规则为：

```text
(收到的 can_id & mask) == (配置的 can_id & mask)
```

| 测试输入 | 结果 | 原因 |
| --- | --- | --- |
| `00000321#01` | 不接收 | `cansend` 的 8 位 ID 写法表示扩展帧，EFF 位不符 |
| `321#R8` | 不接收 | RTR 位不符 |
| `320#01` | 不接收 | 低 11 位 ID 不同 |
| `321#` | 接收 | 标准数据帧允许 0 字节载荷 |
| `321#01019CFF00080100` | 接收并解码 | ID、格式、长度和版本均符合 |

要接收全部标准数据帧，将 `can_config.h` 的 `receive_mask` 改为 0 后手动编译。格式位仍被比较，所以仍排除扩展帧和 RTR。节点与请求程序的接收 ID 独立固定，不随接收端的观察配置改变。

### 接收循环只处理三种结果

```cpp
const int result = receive_frame(socket_fd, frame, 200);
```

| 返回值 | `can_rx` 的动作 |
| --- | --- |
| 1 | 打印帧，教学 ID 再尝试字段解码 |
| 0 | 继续等待，不打印空消息 |
| -1 | 结束循环并关闭 socket |

`receive_frame()` 内部先 `poll()` 等待可读，再 `read()` 取完整帧。200 ms 是一次空闲等待预算，不是接收周期；有数据时立即唤醒。返回 0 也可能来自暂时无数据或可继续的中断，并非一定超时。

### 解码的是应用约定

| 字节 | 内容 |
| --- | --- |
| 0 | 版本 1 |
| 1 | 8 位序号 |
| 2–3 | int16 小端温度，单位 0.1 ℃ |
| 4–5 | uint16 小端 ADC |
| 6–7 | uint16 小端请求号 |

负温度在 `print_sample()` 中先按字节组合，再处理补码：

```cpp
int temperature = frame.data[2] | (static_cast<int>(frame.data[3]) << 8);
if (temperature >= 32768)
    temperature -= 65536;
```

`9C FF` 合成 `0xFF9C=65436`，减 65536 得到 -100，再除以 10.0，显示 -10.0 ℃。`00 08` 是小端 `0x0800=2048`。空帧虽然能接收，但不符合 8 字节教学格式，所以不打印 `DATA`。

## 5. 实验三：回显请求，读懂 `can_node.cpp`

停止接收实验，A 启动节点：

```sh
/users/ems/can-learning/build/desktop-can-basics/can_node
```

B 依次发送正常请求、短帧、错误版本：

```sh
cansend vcan0 321#0101EB0000080100
cansend vcan0 321#01
cansend vcan0 321#0201EB0000080100
```

第一条出现 `RX`、`DATA` 和 `TX 322 ...`。后两条都打印 `RX` 和 `Request rejected...`，没有应答。

主循环的业务重点只有两步：

```cpp
if (frame.can_dlc != 8 || frame.data[0] != protocol_version)
{
    // 实际代码记录拒绝原因，然后继续接收。
    continue;
}
frame.can_id = reply_id;
send_frame(socket_fd, frame);
```

这是原样回显，数据的 8 个字节不变，只把 ID 从请求 `0x321` 改为应答 `0x322`。节点不读取传感器，也不计算新的温度。

节点的 socket 只订阅 `0x321`，因此不会收到 `0x322` 后再次回显。长度和版本只是当前最小业务检查，尚未验证 ADC 范围或会话标识。

## 6. 实验四：确认一次往返，读懂 `can_ping.cpp`

保持 A 的节点运行，在 B 直接执行：

```sh
/users/ems/can-learning/build/desktop-can-basics/can_ping
```

关键输出：

```text
TX 321 [8] 01 00 EB 00 00 08 00 00
RX 322 [8] 01 00 EB 00 00 08 00 00
TX 321 [8] 01 01 EB 00 00 08 01 00
RX 322 [8] 01 01 EB 00 00 08 01 00
```

结束时为 `SUMMARY expected=10 matched=10`。该程序打印原始收发帧，不额外输出 `DATA`；节点仍会解码收到的请求。

### 只跟踪三个关键变量

| 变量 | 意义 |
| --- | --- |
| `index` | 当前请求号，从 0 递增 |
| `deadline` | 这一请求的应答截止时间 |
| `matched_count` | 已收到完整匹配应答的数量 |

`make_request(index)` 固定生成版本、模拟温度和 ADC，只改变序号、请求号。第一帧的序号和请求号都是 0，所以与原样发送端固定的序号 1 不同。

```mermaid
sequenceDiagram
    participant P as can_ping
    participant V as vcan0
    participant N as can_node
    P->>V: 0x321 请求
    V->>N: 交付请求
    N->>N: 检查长度和版本
    N->>V: 0x322 + 原样载荷
    V->>P: 交付应答
    P->>P: ID、长度、载荷全部一致才计数
```

### 500 ms 等待怎样实现

发送成功后建立一次截止时间：

```cpp
const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(reply_timeout_ms);
```

之后不断计算剩余时间，再传给 `receive_frame()`。收到不匹配应答时，不重置截止时间，避免无关帧不断延长等待。

匹配条件为：

```cpp
matched = reply.can_id == reply_id && reply.can_dlc == request.can_dlc &&
    std::memcmp(reply.data, request.data, request.can_dlc) == 0;
```

不能只看“收到了某个 `0x322`”。请求号和其他字节不符，也不能算成功。等待结束后再间隔 100 ms 开始下一个请求，因此当前实现不是严格的 10 Hz 定时发送。

### 序号回绕怎样练习

把 `can_config.h` 中的 `request_count` 改为 260，手动编译，保持节点运行：

```sh
make -C /users/ems/can-learning/build/desktop-can-basics -j4
mkdir -p /users/ems/can-learning/logs/can-basics
/users/ems/can-learning/build/desktop-can-basics/can_ping > /users/ems/can-learning/logs/can-basics/sequence-wrap.log
tail -n 1 /users/ems/can-learning/logs/can-basics/sequence-wrap.log
grep -F 'TX 321 [8] 01 00 EB 00 00 08 00 01' /users/ems/can-learning/logs/can-basics/sequence-wrap.log
```

预期匹配 260 次，并找到请求号 256 的帧。字节 1 的序号已回到 `00`，最后两个字节是 `00 01`，仍表示请求号 256。`make_request()` 的相关语句是：

```cpp
frame.data[1] = static_cast<unsigned char>(request_number & 0xFF);
frame.data[6] = static_cast<unsigned char>(request_number & 0xFF);
frame.data[7] = static_cast<unsigned char>((request_number >> 8) & 0xFF);
```

协议没有跨进程重启的会话标识；重启后请求号又从 0 开始。练习结束后，把 `request_count` 恢复为 10 并手动编译，再进行下面的默认 20 帧记录和基准测试。

## 7. 实验五：抓包和回放

A 运行 `can_node`，C 先开始记录：

```sh
mkdir -p /users/ems/can-learning/logs/can-basics
candump -L -n 20 'vcan0,321:C00007FF,322:C00007FF' > /users/ems/can-learning/logs/can-basics/roundtrip.log
```

B 运行默认的请求程序：

```sh
/users/ems/can-learning/build/desktop-can-basics/can_ping
```

C 收满后退出，查看行数：

```sh
wc -l /users/ems/can-learning/logs/can-basics/roundtrip.log
```

应为 20 行：10 个请求加 10 个应答。SocketCAN 为各 socket 分发匹配消息，抓包进程与节点可以同时收到请求，不会互相取走数据。

先在 A 停止节点，再用 A 观察：

```sh
candump -ta -n 20 'vcan0,321:C00007FF,322:C00007FF'
```

B 回放：

```sh
canplayer -I /users/ems/can-learning/logs/can-basics/roundtrip.log vcan0=vcan0
```

回放是发送日志里已有的 20 帧，不是调用 `can_ping` 重新完成业务交互。节点仍运行会额外生成应答，所以回放前要停掉它。

## 8. 实验六：没有应答与信号退出

停止节点后，在 B 执行：

```sh
sh -c '/users/ems/can-learning/build/desktop-can-basics/can_ping; printf "exit_code=%s\n" "$?"'
```

应出现 10 次 `Reply timeout`，最终为 `SUMMARY expected=10 matched=0`、`exit_code=1`。10 次等待加 9 次间隔，大致需要 5.9 秒，实际调度可能有偏差。程序到期后继续下一请求，不会自动重发同一请求。

同样没有节点时，`can_tx` 仍可能成功结束，因为它不等待应答。这是“发送入队成功”与“应用往返成功”的区别。

验证接收进程能够响应退出信号：

```sh
sh -c 'timeout --preserve-status 1 /users/ems/can-learning/build/desktop-can-basics/can_rx; printf "exit_code=%s\n" "$?"'
```

预期 `exit_code=130`。一秒后 `timeout` 发送 SIGTERM，信号处理函数只将 `running` 置 0，主循环结束并关闭 socket。这里通过显式 `sh` 检查退出码，命令也能从 csh/tcsh 复制执行。

## 9. 公共代码只需要先理解这几件事

| 函数 | 核心作用 |
| --- | --- |
| `initialize_demo()` | 注册退出信号、设置日志行缓冲 |
| `open_can()` | 名称转索引、`socket`、过滤、`bind` |
| `send_frame()` | `write` 完整帧，检查结果 |
| `receive_frame()` | `poll` 等待、`read` 完整帧，检查格式 |
| `wait_interval()` | 用单调时钟计算剩余等待时间 |
| `make_request()` | 把请求号编码到固定 8 字节载荷 |
| `print_frame()` / `print_sample()` | 原始日志与教学字段展示 |

`socket(PF_CAN, SOCK_RAW | SOCK_NONBLOCK | SOCK_CLOEXEC, CAN_RAW)` 创建非阻塞 CAN RAW socket；`bind()` 选择的是网络接口，没有 TCP 连接或端口。没有数据时由 `poll()` 等待，避免反复读取空队列。

打开中途失败时，`open_can()` 先保存 `errno`、关闭描述符，再恢复错误原因，调用方才能打印原始失败信息。四个主程序也都在退出前显式关闭 socket。

`running` 是当前进程的信号标志。`volatile sig_atomic_t` 用于这里的简单信号交互，不能代替一般多线程同步。`steady_clock` 避免系统日期调整改变等待预算，但这些等待不是硬实时保证。

内核头文件中的 `can_dlc` 是与 `len` 共用位置的兼容成员，本 Demo 只使用 0–8 字节。错误消息另需 `CAN_RAW_ERR_FILTER` 订阅，当前未开启；CAN FD 也不是本版实验内容。

接口语义可对照 [Linux SocketCAN 文档](https://www.kernel.org/doc/html/v6.6/networking/can.html) 和 [poll(2) 手册](https://man7.org/linux/man-pages/man2/poll.2.html)。

## 10. 自动测试对应哪些实验

恢复配置默认值，停止自己的节点与发送实验，然后执行：

```sh
ctest --test-dir /users/ems/can-learning/build/desktop-can-basics -V
```

| 测试 | 对应内容 |
| --- | --- |
| `can_payload` | 固定协议向量：请求号 0、255、256、65535，验证序号回绕和小端编码 |
| `can_vcan` | 默认 10 次往返、20 帧回放、固定 5 帧发送、格式过滤、空帧、负温度、短帧/错误版本拒绝、无应答和信号退出 |

向量测试调用真实的 `make_request()`，用事先写好的字节数组比对。它不需要接口，也不是把被测编码公式再写一次。

集成脚本 [verify_vcan.sh](verify_vcan.sh) 启动四个应用和 can-utils 工具，通过独立 socket 抓包、比较日志、检查退出码。测试结束或失败时，用保存的 PID 结束自己创建的进程，并清理临时目录。`timeout` 不带 `--preserve-status` 时返回的 124 是测试工具行为，不能与应用的 130 混淆。

[CMakeLists.txt](CMakeLists.txt) 将公共源码编成静态库，再生成四个应用；测试目标只在 `BUILD_TESTING` 开启时生成。C++11、告警选项和 CTest 都是构建配置，不增加运行环境变量。`ctest` 本身不会替你编译应用。

当前应用退出码只有成功 0、失败 1、信号退出 130。原有的命令行参数检查已删除，因而也没有参数错误返回 2 的应用分支。

完成这些实验后，再按 [学习路线](../../docs/13-can-learning-route.md) 扩展心跳、重连、实际错误帧和 CANopen。`vcan` 上的软件验证不能代替物理总线的 ACK、仲裁、接线或 Bus-Off 验证。
