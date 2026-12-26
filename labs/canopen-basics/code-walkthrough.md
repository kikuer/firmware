# CANopen 代码详解：用实验命令追踪对象与报文

**应用负责业务值和生命周期，协议栈负责 NMT、心跳、SDO 和 PDO 的协议细节。** 先按 [实验教程](README.md) 操作，再沿下面的文件顺序阅读。核心实验已通过 WSL/vcan 集成验证，可对照 [实际抓包](../../docs/test-results/2026-12-24/canopen-session.log) 阅读。

## 1. 从 `main()` 看整体结构

入口是 [canopen_node.cpp](canopen_node.cpp)，没有 `argc/argv`，也没有子命令解析。主流程为：

```mermaid
flowchart TD
    A[注册退出信号] --> B[初始化并扩展对象字典]
    B --> C[分配协议栈和事件循环]
    C --> D[恢复默认参数并初始化通信]
    D --> E[等待事件并驱动协议栈]
    E --> F{收到复位命令?}
    F -->|通信复位或节点复位| D
    F -->|继续| E
    E --> G[退出信号或结束命令]
    G --> H[释放协议栈和描述符]
```

| 主流程调用 | 做什么 | 对应的可见现象 |
| --- | --- | --- |
| `initialize_dictionary()` | 把三个业务变量接入字典，设置默认映射 | SDO 能找到 `0x2000..0x2002` |
| `open_runtime()` | 查找 `vcan0`、分配协议栈、创建 epoll/timerfd | 接口不存在时明确失败 |
| `reset_dictionary()` | 恢复本次复位要求的默认值 | 心跳参数或 LED 恢复 |
| `reset_communication()` | 初始化 CAN、NMT/SDO、PDO，允许通信 | 下一次驱动协议栈时发 Boot-up |
| `process_once()` | 收帧并推进协议状态与定时器 | SDO 应答、心跳、PDO |
| `close_runtime()` | 释放资源 | Ctrl+C 后退出，返回 130 |

`previous_led` 只用于在值变化时打印日志，不参与 CANopen 报文处理。`running` 只由信号处理函数置零；本 Demo 使用单线程，不需要业务线程间的数据同步。

## 2. 一条 SDO 如何找到温度变量

先在抓包终端观察 `0x601/0x581`，然后执行：

```sh
cansend vcan0 601#4000200000000000
```

预期返回 `581#4B002000EB000000`。应用没有自己拼出这个响应，而是在 [demo_od.cpp](demo_od.cpp) 中登记了：

```cpp
OD_obj_var_t temperature_object = {&temperature, ODA_SDO_R | ODA_TPDO | ODA_MB, sizeof(temperature)};
```

| 属性 | 含义 |
| --- | --- |
| `&temperature` | 真正保存温度的内存地址 |
| `ODA_SDO_R` | SDO 可读，不可写 |
| `ODA_TPDO` | 可映射到 TPDO |
| `ODA_MB` | 多字节值，协议栈按平台字节序处理 |
| `sizeof(temperature)` | int16，两字节 |

它对应的目录项是：

```cpp
entries[original_size] = OD_entry_t{0x2000, 1, ODT_VAR, &temperature_object, NULL};
```

`0x2000` 是索引，`1` 是包括子索引 0 在内的子项总数，`ODT_VAR` 表示单变量对象。SDO 服务器按索引找到目录项，再找到变量；它处理访问权限、长度、字节序和响应格式。

因此，试图写只读温度：

```sh
cansend vcan0 601#2B00200001000000
```

会由协议栈返回 `0x06010002`，不需要在 `main()` 里再写一套 SDO 命令分支。

`demo_od.cpp` 在包含上游头文件前定义 `OD_DEFINITION`，启用用于构造字典项的 `OD_obj_var_t`、`ODT_VAR` 等类型；这个宏只作用于本翻译单元，不是环境变量。

### 为什么没有手改上游生成的 OD 文件

应用复制上游字典的目录项，再按顺序追加 `0x2000`、`0x2001`、`0x2002`，并将 `OD` 指向扩展后的目录。原有通信对象的顺序不变，生成头文件中的索引快捷方式仍指向原位置。

目录按索引递增排列，这是字典查找的要求。新目录和三个业务变量均为进程生命周期内有效的对象，不是函数返回后失效的栈内存。复制目录不会复制业务值；目录里的指针仍指向原来的通信参数或新业务变量。

这是当前固定版本下的教学扩展方式。业务对象继续增多时，用对象字典编辑器维护并生成 OD.c/OD.h/EDS，避免长期手工同步多份描述。

## 3. 一条 PDO 如何落到业务变量

保持节点为 Operational，在命令终端执行：

```sh
cansend vcan0 201#01
```

预期应用输出 `LED value=1`。应用中同样没有写 `if (can_id == 0x201)`，因为初始化已经提供：

```cpp
OD_PERSIST_COMM.x1600_RPDOMappingParameter.applicationObject1 = 0x20020008;
```

这个映射值拆成索引 `0x2002`、子索引 0、长度 8 bit。RPDO 接收一个字节，协议栈据此写入 `led`。再用 SDO 读 `0x2002:00`，访问的就是同一变量。

TPDO 则反过来读变量：

```cpp
OD_PERSIST_COMM.x1A00_TPDOMappingParameter.applicationObject1 = 0x20000010;
OD_PERSIST_COMM.x1A00_TPDOMappingParameter.applicationObject2 = 0x20010010;
```

因此载荷顺序是温度两字节在前、ADC 两字节在后。`235` 和 `2048` 形成 `EB 00 00 08`，总共四字节。PDO 不在载荷里重复携带对象索引，抓包时要对照映射表解释。

通信参数 `0x1800` 决定 ID、传输类型、周期；映射参数 `0x1A00` 决定发哪些值。两者职责不同。教程里的 SYNC 实验只改通信参数，不改变温度和 ADC 的映射。

## 4. 为什么必须反复调用 `process_once()`

[canopen_runtime.cpp](canopen_runtime.cpp) 中的顺序沿用配套 Linux 示例：

```cpp
CO_epoll_wait(&runtime.events);
CO_epoll_processRT(&runtime.events, runtime.stack, false);
CO_epoll_processMain(&runtime.events, runtime.stack, false, &reset);
CO_epoll_processLast(&runtime.events);
```

| 调用 | 当前作用 |
| --- | --- |
| `CO_epoll_wait` | 等待收帧或定时器事件，计算实际经过时间 |
| `CO_epoll_processRT` | 分发 CAN 接收，处理 SYNC、RPDO 和 TPDO |
| `CO_epoll_processMain` | 处理 NMT、SDO、心跳、EMCY，返回复位请求 |
| `CO_epoll_processLast` | 清理当前事件，并按下一定时需求调整等待 |

这里的 `RT` 是上游函数名，单线程实验并没有创建硬实时线程。配置中的 1000 us 是事件循环的基础定时间隔，收到 CAN 帧也能触发处理；实际周期仍受 Linux 调度影响。

初始化不等于后台自动处理。如果在主循环里长时间阻塞，心跳、SDO 和 PDO 都会受影响。当前业务只检查 LED 的值是否变化，保持处理简短。

构建定义 `CO_SINGLE_THREAD` 让协议栈、驱动和应用使用一致的单线程配置。共享的宏通过 CMake 目标传递，避免不同翻译单元看到不同的结构布局。

## 5. 为什么启动后没有 PDO

初始化调用的 NMT 控制字为 0，未设置自动进入 Operational 的选项。执行：

```sh
cansend vcan0 000#0101
```

后，协议栈才在运行状态启用 PDO。换成 `000#8001` 回到预操作，SDO 仍可用；`000#0201` 进入停止状态，保留心跳与 NMT。

状态检查由 CANopenNode 实现。应用无需分别在 SDO、RPDO、TPDO 前重复写三套状态判断。终端的 `NMT state=127/5/4` 日志和心跳 `7F/05/04` 可以对照观察。

## 6. 两种复位为什么结果不同

主循环收到 `CO_RESET_COMM` 或 `CO_RESET_APP` 后，先恢复字典，再重新初始化通信。

| 命令 | `reset_application` | 本 Demo 的行为 |
| --- | --- | --- |
| `000#8201` | false | 恢复通信参数，保留 LED 等业务值 |
| `000#8101` | true | 恢复通信参数，也恢复业务初始值 |

程序在初始化后保存了默认通信参数和 RAM 通信参数的快照。通信复位恢复整个参数组，因此 SDO 改过的心跳周期、PDO 传输类型等都会恢复。应用对象独立保存，所以只在节点复位时恢复温度、ADC、LED。

这与重启操作系统不同，也不包含写入持久化文件。不要通过上游 OD 结构名里的 `PERSIST_COMM` 推断本 Demo 已提供参数保存服务。

## 7. EDS、参数修改与验证入口

[demo.eds](demo.eds) 描述对象索引、类型、权限、PDO 映射能力和默认值，可作为后续 CANopen 工具导入的起点。它不是程序运行时加载的配置文件；当前默认值由 C++ 代码设置。修改 [canopen_config.h](canopen_config.h) 或映射后，需手动编译并同步 EDS，基准脚本则要求恢复默认配置。

[verify_canopen.sh](verify_canopen.sh) 把教程中的操作串成可重复实验：先抓响应，再发送请求；收到响应后才执行下一步。它会核对完整 SDO 响应载荷、检查没有 PDO 的状态、测量心跳间隔，并验证两种复位。脚本在手动构建后通过 CTest 执行，本次 8 组检查已通过。

上游函数的准确接口以本地固定版本的头文件为准：

- [CANopen.h](../../third_party/canopen/CANopenNode/CANopen.h)：创建与初始化协议栈。
- [CO_ODinterface.h](../../third_party/canopen/CANopenNode/301/CO_ODinterface.h)：对象字典目录项与属性。
- [CO_epoll_interface.h](../../third_party/canopen/CANopenLinux/CO_epoll_interface.h)：Linux 事件循环。

对照 [CiA NMT](https://www.can-cia.org/can-knowledge/network-management)、[SDO](https://www.can-cia.org/can-knowledge/sdo-protocol) 和 [PDO](https://www.can-cia.org/can-knowledge/pdo-protocol) 阅读时，先解释抓包中的一帧，再追到相关对象与调用，不必从第三方协议栈第一行开始读。
