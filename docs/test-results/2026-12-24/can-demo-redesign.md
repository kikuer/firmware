# CAN Demo 固定参数版重构与验证记录

日期：2026-12-24。工程：`/users/ems/firmware/labs/can-basics`。

## 1. 结果

将原来的 `can_demo tx/rx/node/ping ...` 改为四个独立、无命令行参数的程序。删除参数解析，让读者先看到构造帧、收发、过滤和请求应答。每个程序只有一个 `main()`，公共系统调用集中在 `can_common.cpp`，固定值集中在 `can_config.h`。

| 入口 | 保留的功能 | 默认行为 |
| --- | --- | --- |
| `can_tx` | 原样发送指定 ID、长度和载荷，控制次数与间隔 | 发送 5 帧 `0x321`，间隔 100 ms |
| `can_rx` | 过滤、接收、原始打印、教学字段解码 | 接收标准数据帧 `0x321`，持续运行 |
| `can_node` | 检查长度与版本、换 ID 原样回显 | 收 `0x321`，回 `0x322` |
| `can_ping` | 请求号编码、限时等待、完整匹配、成功统计 | 10 次请求，每次等待 500 ms |

接口默认为 `vcan0`。修改头文件常量后需手动重新编译；接收全部标准数据帧可将 `receive_mask` 改为 0。任意临时报文由 `cansend` 发送，抓包与回放仍使用 `candump` 和 `canplayer`。保留必要的系统调用错误检查、信号退出和描述符清理。

四个应用不再接受旧版子命令或参数，启动方式见 [README](../../../labs/can-basics/README.md)，逐步实验见 [代码详解](../../../labs/can-basics/code-walkthrough.md)。旧构建目录可能残留 `can_demo` 二进制，不能用它验证本次新实现；当前 CMake 目标以四个新入口为准。

## 2. 构建与验证

验证环境为 WSL2 Ubuntu、内核 `6.6.87.2-microsoft-standard-WSL2`、已启用的 `vcan0`。使用 C++11、CMake 生成 Unix Makefiles，再由 make 构建。四个应用、公共静态库和协议向量测试均构建成功。

本次执行：

```sh
cmake -S /users/ems/firmware/labs/can-basics -B /users/ems/firmware/build/can-basics -G "Unix Makefiles" -DCMAKE_BUILD_TYPE=Debug
make -C /users/ems/firmware/build/can-basics -j4
ctest --test-dir /users/ems/firmware/build/can-basics --output-on-failure
```

实际结果：

```text
1/2 Test #1: can_payload ...................... Passed    0.00 sec
2/2 Test #2: can_vcan ......................... Passed   12.75 sec
100% tests passed, 0 tests failed out of 2
Total Test time (real) = 12.76 sec
```

| 检查 | 实际结果 |
| --- | --- |
| 固定协议向量 | 请求号 0、255、256、65535 的 ID、长度和全部 8 字节一致 |
| 请求与应答 | 默认 10 次均匹配；独立抓包为 10 请求、10 应答 |
| 非法业务格式 | 短帧和错误版本均被节点拒绝，没有回显 |
| 抓包回放 | 停止节点后回放 20 帧；忽略时间戳后逐条完全一致 |
| 固定发送 | `can_tx` 发出 5 条默认 ID 与载荷 |
| 接收过滤 | 扩展帧、RTR 和其他 ID 被过滤；标准空帧可接收 |
| 负温度 | `9C FF` 解码为 -10.0 ℃，ADC 为 2048 |
| 无节点超时 | 10 次超时、匹配数 0，应用返回 1 |
| 信号退出 | SIGTERM 后接收进程退出，应用返回 130 |

`verify_vcan.sh` 通过 shell 语法检查。测试结束清理自己启动的进程和临时目录。测试依赖默认固定配置和没有其他实验发送者的 `vcan0`。

序号回绕的自动证据来自固定协议向量测试；本次没有将请求次数改为 260 做额外实跑。260 次往返保留为详解中的手动练习。`vcan` 验证软件逻辑，物理 CAN 的 ACK、仲裁和 Bus-Off 仍需实板验证。

## 3. 修改文件清单

以下路径相对工程根目录 `/users/ems/firmware`，便于审阅。

### 新增

| 文件 | 作用 |
| --- | --- |
| `labs/can-basics/can_config.h` | 固定接口、ID、数据、次数、间隔和超时 |
| `labs/can-basics/can_common.h` | 公共函数声明 |
| `labs/can-basics/can_common.cpp` | SocketCAN 收发、过滤、时间、解码和退出处理 |
| `labs/can-basics/can_tx.cpp` | 单向发送入口 |
| `labs/can-basics/can_rx.cpp` | 接收解码入口 |
| `labs/can-basics/can_node.cpp` | 请求回显入口 |
| `labs/can-basics/can_ping.cpp` | 请求匹配入口 |
| `labs/can-basics/tests/can_payload_test.cpp` | 协议字节向量与序号边界验证 |
| `docs/test-results/2026-12-24/can-demo-redesign.md` | 本次设计、验证结果和文件清单 |

### 修改

| 文件 | 作用 |
| --- | --- |
| `labs/can-basics/CMakeLists.txt` | 四个应用、公共库与两个 CTest 测试 |
| `labs/can-basics/verify_vcan.sh` | 使用新程序入口验证原有实验功能 |
| `labs/can-basics/README.md` | 更新编译、启动、固定配置和验证命令 |
| `labs/can-basics/code-walkthrough.md` | 围绕测试命令和四个主流程重写详解 |
| `docs/13-can-learning-route.md` | 同步程序名与固定配置练习 |

### 删除

- `labs/can-basics/can_demo.cpp`：由四个简洁入口和公共实现替代，删除旧参数解析逻辑。

本次未修改 `setup_vcan.sh`、现有固件或 Git 内容。历史验证记录保留原来的程序名，以反映当时的实际版本。
