# CAN 学习路线：从 WSL Demo、抓包到 CANopen

建议先完成“发出一帧、抓到一帧、解释每个字节、收到匹配应答”的闭环，再做 CANopen。主线使用 **C++11 + CMake + make + SocketCAN + can-utils**，从当前仓库的 [基础 Demo](../labs/can-basics/README.md) 开始，不依赖硬件或 Python。

## 1. 实验结构与进度

```mermaid
flowchart LR
    A[can_ping 或 can_tx] -->|0x321| B[vcan0]
    B --> C[can_node]
    C -->|0x322| B
    B --> D[can_rx 或 candump]
    D --> E[日志与 canplayer 回放]
```

这些是同一台 WSL 中使用不同 socket 的进程，不需要网线，也不是物理 CAN 网络。可以按每次 1–2 小时、约 3–4 周安排；以验收结果决定是否进入下一步。

| 阶段 | 主要问题 | 实验产物 | 验收标准 |
| --- | --- | --- | --- |
| 0：环境，1 次 | WSL 是否真正支持 SocketCAN/vcan？ | `vcan0`、工具版本、构建目录 | `cansend` 发出，另一个终端 `candump` 收到 |
| 1：帧与收发，2 次 | ID、长度、载荷是什么？ | 四个无命令行参数的 C++ 程序 | 10 个请求均有匹配应答；能手算温度和 ADC |
| 2：抓包，2 次 | 总线上实际发生了什么？ | 原始日志、过滤命令、解码笔记 | 分清请求与应答；回放帧数一致；知道重复应答来源 |
| 3：应用协议，2–3 次 | 如何知道对端收到且处理了？ | 序号、超时与错误路径记录 | 停止对端后明确失败；识别短帧、重复帧、旧应答 |
| 4：CANopen 起步，2 次 | 节点、状态和对象字典如何对应报文？ | Node-ID=1 的启动/NMT/SDO 抓包 | 读出 `0x1000`；改写 `0x1017` 并测量心跳周期 |
| 5：PDO，2–3 次 | 参数访问与周期过程数据有什么区别？ | 温度/ADC 的对象字典与 PDO 映射表 | Operational 才发送 PDO；解码值与对象字典一致 |
| 6：诊断与同步，2 次 | 节点掉线、告警、多节点同步怎么处理？ | Heartbeat 超时、EMCY、SYNC 抓包 | 掉线可检测；区分心跳、过程数据与告警 |
| 7：实板，持续 | 软件实验的结论能否在电气链路复现？ | RK3568 + STM32 通信记录 | 匹配波特率、物理连线与协议；不以本机回环代替对端应答 |

## 2. 第一步：边做边理解 Classical CAN

先掌握标准帧 11 位 ID、扩展帧 29 位 ID、Classical CAN 的 0–8 字节数据、数据帧与 RTR 的差异。本 Demo 先限制为标准数据帧；之后再扩展过滤和解析。

CAN ID 不是底层规定的设备地址。它承担消息标识和仲裁作用，上层协议可以再赋予它功能码或节点信息。相同帧格式参与仲裁时，较小的 ID 通常优先；完整规则还涉及标准/扩展格式和 RTR，不能只比较打印出的整数。

先完成这四项：

1. 用 `cansend` 发送 `321#0101EB0000080100`，手动解释 8 字节。
2. 分别用 `can_tx / can_rx` 和 `can_node / can_ping` 完成单向与双向通信；固定值集中在 `labs/can-basics/can_config.h`，修改后手动编译。
3. 将温度改成 `9C FF`，解释 int16 小端的 -10.0 ℃。
4. 将固定的 `request_count` 改为 260，手动编译后运行 `can_ping`，观察 8 位序号回绕以及 16 位请求号的作用；结束后恢复默认 10 次再运行基准测试。

阅读源码时沿着 `if_nametoindex → socket → setsockopt → bind → poll → read/write → close` 追踪一帧；再对照 [Linux SocketCAN 官方文档](https://www.kernel.org/doc/html/latest/networking/can.html) 理解多进程监听、本机回环和接收自身发送帧的区别。

## 3. 抓包要学到哪一步

第一轮用 `candump` 学会看到 ID、长度、数据和时间戳；第二轮保存日志，再比较周期、应答延迟和缺失情况；第三轮用 `canplayer` 回放。命令见 [Demo 教程](../labs/can-basics/README.md)。

| 工具 | 当前用途 | 练习 |
| --- | --- | --- |
| `cansend` | 发送指定帧 | 8 字节、空帧、短帧、不同 ID |
| `candump` | 显示、过滤、记录 | 精确匹配标准 ID；同时抓请求/应答 |
| `canplayer` | 回放紧凑日志 | 停止业务发送端后复现 20 帧交互 |
| `cansniffer` | 观察同一 ID 的数据变化 | 改变温度与序号，定位变化字节 |
| `cangen` | 产生受控测试流量 | 只在独立虚拟接口实验，观察接收端处理能力 |
| Wireshark | 图形化查看时序与协议 | 后续有图形化分析需求再加入，起步阶段不依赖它 |

工具选项以当前安装版本的帮助为准，参考 [can-utils 官方仓库](https://github.com/linux-can/can-utils)。`vcan` 上的帧速率是软件吞吐，不能换算为实板带宽结论。

每份抓包至少记录：接口、时间、发送命令、期望帧数、实际帧数、字节序、采样单位和是否有其他发送进程。仅凭抓包中的一个 ID 不能判断发送者的物理身份。

## 4. 从能通信走向应用协议

以 `0x321/0x322` 为基础，逐项扩展，避免一次引入线程、配置系统和多套框架。

| 次序 | 扩展点 | 必须解释的情况 |
| --- | --- | --- |
| 1 | 校验版本、长度和字段范围 | DLC 不足、未知版本、温度或 ADC 越界 |
| 2 | 应答关联 | 请求号回绕、旧应答、重复应答、进程重启后的会话标识 |
| 3 | 超时与重试 | 迟到应答；重试是否会让业务操作执行两次 |
| 4 | 心跳和在线状态 | 收到遥测与收到心跳并非同一件事；用单调时钟判断超时 |
| 5 | 接口异常 | 接口 down/up、接收队列积压、丢帧与恢复策略 |
| 6 | 统计与诊断 | 发送入队数、匹配应答数、超时数、序号缺口分别统计 |

验收时先关闭 `can_node`，确认 `can_ping` 超时失败；再恢复节点，确认下一轮通信恢复。接口 down/up 是软件接口实验，不能称为物理断线或 Bus-Off 验证。

完成后回读仓库的 [CAN 协议](03-can-protocol.md)、[可靠性方案](07-can-reliability.md) 和 `rk3568/src/can_watch.cpp`，把基础 Demo 中的机制对应到已有工程。

## 5. CANopen：先选择 Classic 分支和现成协议栈

本路线使用基于 Classical CAN 的 **CANopen CC / CiA 301**。CAN FD、CANopen FD 和 USDO 留到以后；它们不等同于直接增加 CANopen CC 的载荷长度。

建议使用 [CANopenNode](https://github.com/CANopenNode/CANopenNode)，以 [CANopenLinux](https://github.com/CANopenNode/CANopenLinux) 的 Linux/SocketCAN 适配作为参照。协议栈以 C 实现，可以与 C++ 应用链接；学习重点放在对象字典、应用接口、抓包和状态管理。基础 Demo 保持独立 CMake 工程；接入协议栈时另建 CMake 目标并固定上游版本，不改动原有基础收发目标。

后续源码通过上游发布归档下载到本机，保留版本与来源；不依赖 Git 操作。跨节点部署时先在本机准备源码及依赖，再上传。现已新增 [CANopen 教学实验](../labs/canopen-basics/README.md)，固定 Node-ID=1，提供 NMT、心跳、SDO、TPDO/RPDO 和 SYNC 的实现、抓包命令与验证脚本；已按本次授权完成 CMake + make 编译与 WSL/vcan 集成验证。它是学习节点，Heartbeat consumer、持久化、多节点及实板移植继续按后续阶段完成。

### 5.1 先认识 Node-ID=1 的报文

下表使用预定义连接集的默认 COB-ID，可配置项以设备对象字典为准。[CiA 的 CANopen 介绍](https://www.can-cia.org/can-knowledge/canopen) 和 [NMT 说明](https://can-cia.org/can-knowledge/network-management) 可用于对照报文功能。

| 功能 | 默认 CAN ID | 对 Node-ID=1 的观察 |
| --- | --- | --- |
| NMT | `0x000` | `01 01` 启动节点 1，`80 01` 进入预操作 |
| SYNC | `0x080` | 用于协调同步 PDO，起步时通常零字节 |
| EMCY | `0x080 + Node-ID` | `0x081`，设备异常事件 |
| TPDO1 | `0x180 + Node-ID` | `0x181`，设备发送过程数据 |
| RPDO1 | `0x200 + Node-ID` | `0x201`，设备接收过程数据 |
| SDO 响应 | `0x580 + Node-ID` | `0x581`，服务器应答 |
| SDO 请求 | `0x600 + Node-ID` | `0x601`，客户端访问对象字典 |
| Boot-up / Heartbeat | `0x700 + Node-ID` | `0x701`；启动 `00`，预操作 `7F`，运行 `05`，停止 `04` |

CANopen 中 TPDO/RPDO 的方向以设备为参照；SDO upload 表示从服务器读取，download 表示向服务器写入。使用 Heartbeat 学习掉线检测，Node Guarding 作为旧系统知识补充即可，参考 [CiA 错误控制协议](https://www.can-cia.org/can-knowledge/error-control-protocols)。

### 5.2 NMT 和对象字典

顺序为 `Initialization → Boot-up → Pre-operational → Operational`。预操作状态可以配置 SDO，但不能进行 PDO 通信；停止状态仍需保留 NMT 和错误控制服务。不要只修改本地状态变量而忽略总线报文。

先建立下列学习对象；完整节点还要补齐协议栈和所选设备描述要求的必需对象。

| 对象 | 类型与权限 | 学习用途 |
| --- | --- | --- |
| `0x1000:00` | uint32，只读 | 设备类型 |
| `0x1001:00` | uint8，只读 | 错误寄存器 |
| `0x1017:00` | uint16，可读写 | Producer heartbeat 时间，单位 ms |
| `0x1018` | Identity record | 设备身份信息，使用教学占位值时不能冒充注册身份 |
| `0x2000:00` | int16，只读，可映射 | 温度，单位 0.1 ℃ |
| `0x2001:00` | uint16，只读，可映射 | ADC 原始值 |
| `0x2002:00` | uint8，可读写，可映射 | 模拟 LED 状态，不控制真实设备 |

同时学习 EDS 与 DCF：EDS 描述设备支持的对象和能力，DCF 保存具体节点配置。先使用与教学节点对应的设备描述文件，核对索引、子索引、数据类型、读写权限和 PDO 映射标记。

### 5.3 用 SDO 抓到第一组真实交互

**以下命令需先按 [CANopen 实验教程](../labs/canopen-basics/README.md) 构建并启动 `canopen_node`。基础收发 Demo 的 `can_node` 只回显 `0x321`。**

先抓包，再读 `0x1000:00`：

```sh
candump -ta 'vcan0,601:C00007FF,581:C00007FF,701:C00007FF,000:C00007FF'
```

另一终端：

```sh
cansend vcan0 601#4000100000000000
```

请求的 `40` 是发起 upload，`00 10` 是索引 `0x1000` 的小端编码，接着 `00` 是子索引。读取 uint32 成功时预期响应以 `43 00 10 00` 开头，后 4 字节为实际对象值。

将心跳设为 1000 ms：

```sh
cansend vcan0 601#2B171000E8030000
```

`2B` 表示 2 字节 expedited download，`17 10 00` 指向 `0x1017:00`，`E8 03` 为 1000。成功响应为 `581#6017100000000000`。观察连续的 `701#7F` 并测量周期。

接着发 `000#0101`，预期节点进入 Operational，心跳变成 `701#05`。再练习读取不存在的索引，解读以 `80` 开头的 SDO abort，而不是把所有应答都当作成功。SDO 的 expedited、segmented 和 block 三种传输逐步学习，参考 [CiA SDO 说明](https://www.can-cia.org/can-knowledge/sdo-protocol)。

### 5.4 PDO 和 SYNC

先让 TPDO1 每 100 ms 发温度和 ADC，再增加 RPDO1 接收模拟 LED 状态。PDO 载荷不带对象索引，接收端必须使用相同的映射解释字节。

| 对象 | 内容 |
| --- | --- |
| `0x1800` | TPDO1 通信参数：COB-ID、传输类型、定时等 |
| `0x1A00` | TPDO1 映射：`0x2000:00` 16 bit + `0x2001:00` 16 bit |
| `0x1400` | RPDO1 通信参数 |
| `0x1600` | RPDO1 映射：`0x2002:00` 8 bit |

教学 TPDO1 载荷可以是 `EB 00 00 08`，表示温度 23.5 ℃、ADC 2048。映射值分别是 `0x20000010` 和 `0x20010010`；修改映射时依协议栈要求先禁用 PDO，再将映射项数置零、写入条目、恢复项数并启用。

验收时切到 Pre-operational，确认 PDO 停止而 SDO 仍能使用；回到 Operational 后恢复。随后改成同步类型，观察 SYNC 到达后才发出的 PDO。[CiA PDO 说明](https://www.can-cia.org/can-knowledge/pdo-protocol) 解释了通信参数与映射参数的分工。

### 5.5 EMCY、掉线和多节点

设置节点 1、2 使用不同 Node-ID，分别观察 `0x701`、`0x702`。主动停止一个进程，在管理端用单调时钟检测 Heartbeat 超时，并记录最后状态。注意“Heartbeat consumer”是接收端的监控能力，不是单纯打印收到的帧。

再模拟温度异常，观察 EMCY 的错误码、错误寄存器和厂商区，区分一次异常事件与持续周期遥测。最后练习参数保存、恢复默认值和节点复位；分清协议栈支持与应用持久化实际完成的范围。

## 6. 回到 RK3568 + STM32

先用现有私有协议完成实板抓包和诊断，再决定是否另做 CANopen 固件。当前 STM32 并非 CANopen 节点，CANopen Linux 程序不会自动使它支持对象字典或 NMT。

已有私有协议的 ID 与 CANopen 预定义 ID 范围存在重叠，例如升级使用的 `0x7E4/0x7E5` 与 CANopen LSS 默认标识符重叠。教学 CANopen 总线与现有业务协议应分别规划，迁移时重新审查整张 ID 表。

实板阶段再学习：两端匹配的位速率、收发器、电气连接、总线两端终端电阻、有效采样点、错误计数、Error Active / Passive、Bus-Off 和恢复。真实错误观察可使用 `ip -details -statistics link show can0`；在隔离实验总线上用 `candump -e 'can0,0:0,#FFFFFFFF'` 订阅并解释错误帧，实际可见内容取决于驱动支持。

CANopen 之后按用途选：普通 IO 优先 CiA 401，电机驱动再进入 CiA 402 的状态机、控制字和状态字；LSS、参数管理、CAN FD 和其他协议作为后续专题，不在基础阶段同时展开。设备配置文件的范围参考 [CiA CANopen profiles](https://www.can-cia.org/can-knowledge/canopen-profiles)。

## 7. 完成后的能力清单

能够独立编译 C++ Demo、准备 vcan、抓取和回放日志；解释 ID、字节序和字段单位；区分发送入队、CAN 硬件 ACK 与应用应答；定位固定配置错误、过滤错误和应答超时；用抓包解释 CANopen 的 Boot-up、NMT、Heartbeat、SDO 与 PDO。电气和真实故障能力以实板记录为依据。
