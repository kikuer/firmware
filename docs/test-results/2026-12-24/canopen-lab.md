# CANopen 教学实验实现与验证记录

日期：2026-12-24。工程：`/users/ems/firmware/labs/canopen-basics`。

## 1. 交付结果

提供固定 `vcan0`、Node-ID=1 的无参数 C++11 教学应用，基于真实 CANopenNode 协议栈及配套 Linux SocketCAN 驱动。应用没有复制一套手工 SDO/NMT 解析器，业务重点集中在主循环、对象字典和 PDO 映射。

| 内容 | 实现 |
| --- | --- |
| NMT | 默认预操作，启动、停止、预操作、通信复位和节点复位 |
| Boot-up / Heartbeat | 启动帧 `701#00`，心跳默认 1000 ms，可通过 SDO 修改 |
| SDO server | 读取对象、写 LED/通信参数，权限错误和对象不存在时返回 abort |
| TPDO1 | 运行状态下每 100 ms 发送 `181#EB000008` |
| RPDO1 | 接收 `201#xx`，更新模拟 LED |
| SYNC | 可通过 SDO 将 TPDO 改为每个 SYNC 触发一次 |
| 对象描述 | 提供与业务值和默认映射对应的 EDS |
| 教学材料 | 命令、预期报文、字节解释、源码对应关系与实测抓包 |

业务对象为只读温度 `0x2000:00`（int16、0.1 ℃）、只读 ADC `0x2001:00`（uint16）、可读写模拟 LED `0x2002:00`（uint8）。初始值分别为 235、2048、0。参数修改后手动编译，EDS 需要同步维护。

## 2. 依赖来源

通过 HTTPS 下载上游归档，未执行 Git 操作。源码已放入工程，构建时不联网。

- CANopenLinux：`f1348d4072cdabea4c3435a13c721ac29ab4cc91`。
- CANopenNode：`ef9ac3a2279e34855a20c787fc1bc48bc995ec22`，与前者记录的依赖一致。
- 保留原始源码与 Apache-2.0 许可证，解包时跳过 `.git*` 管理文件。
- 原始归档在 `/users/ems/can-learning/downloads/canopen`；下载地址、SHA-256 与许可证链接见 [依赖记录](../../../third_party/canopen/README.md)。

## 3. 构建与集成测试

用户已明确授权本次编译。验证环境：WSL2 Ubuntu、Linux `6.6.87.2-microsoft-standard-WSL2`、GNU C/C++ 11.4.0、已启动的 `vcan0`。应用使用 C++11，协议栈使用 GNU C99；CMake 生成 Unix Makefiles，由 make 执行构建。

执行：

```sh
cmake -S /users/ems/firmware/labs/canopen-basics -B /users/ems/firmware/build/canopen-basics -G "Unix Makefiles" -DCMAKE_BUILD_TYPE=Debug
make -C /users/ems/firmware/build/canopen-basics -j4
ctest --test-dir /users/ems/firmware/build/canopen-basics -V
```

最终构建成功，集成测试实际输出：

```text
PASS bootup_preoperational_and_no_pdo
PASS sdo_upload_download_readonly_and_missing_object
PASS heartbeat_period_changed_to_500ms
PASS operational_tpdo_and_rpdo_led
PASS preoperational_and_stopped_service_gating
PASS sync_driven_tpdo
PASS communication_reset_preserves_application_and_node_reset_restores_it
PASS signal_exit
1/1 Test #1: canopen_vcan ..................... Passed 7.04 sec
100% tests passed, 0 tests failed out of 1
Total Test time (real) = 7.04 sec
```

| 检查 | 实际核对内容 |
| --- | --- |
| 启动 | Boot-up、预操作心跳、预操作无 PDO |
| SDO | 设备类型/温度/ADC 读取、LED 写入读回、两个 abort 完整载荷 |
| 心跳 | 写 500 ms 后读回一致，连续三次心跳间隔处于测试容差内 |
| PDO | TPDO 完整载荷、RPDO 更新 LED 并经 SDO 读回 |
| 状态 | 预操作和停止状态均无 PDO；停止状态无 SDO 响应 |
| SYNC | 同步配置后无周期发送，收到 SYNC 后发送目标 TPDO |
| 复位 | 通信复位恢复心跳默认值但保留 LED；节点复位恢复 LED 初始值 |
| 退出 | SIGTERM 后释放资源，应用返回 130 |

测试脚本通过 `sh -n` 检查；另核对了 49 个本地文档链接、28 个文档 shell 代码块的语法、13 个 CMake 上游源码路径、18 组 SDO 请求/响应的索引与子索引，以及 EDS 的 36 个对象和 16 项关键默认属性。应用没有参数解析或环境变量访问。

测试只结束自己创建的进程并清理自己的临时目录。集成验证需要默认配置，并要求没有其他 Node-ID=1 节点发送同类响应。

## 4. 实际抓包样例

另保存了一轮连续操作的 [27 帧原始记录](canopen-session.log) 与 [节点日志](canopen-session-node.log)。记录依次包含：

1. Boot-up 和预操作心跳。
2. SDO 读取设备类型、温度、ADC。
3. SDO 修改心跳为 500 ms、LED 为 1。
4. NMT 进入运行状态，发送周期 TPDO。
5. RPDO 将 LED 改为 0。
6. NMT 回到预操作，SDO 读回 LED 为 0。

原始日志保留 `candump -L` 时间戳，可直接对照相邻帧；这份样例不包含全部集成测试场景。样例中共有 6 帧 TPDO，相邻间隔为 100.045–100.168 ms；进入预操作后不再发送 TPDO。辅助录制脚本保存在 `/users/ems/can-learning/build/capture-canopen-session.sh`。

## 5. 修改文件汇总

以下路径相对工程根目录 `/users/ems/firmware`。

### 新增教学程序与材料

| 文件 | 用途 |
| --- | --- |
| `labs/canopen-basics/CMakeLists.txt` | 本地协议栈、C++ 应用与 CTest 目标 |
| `labs/canopen-basics/canopen_config.h` | 固定参数 |
| `labs/canopen-basics/canopen_node.cpp` | 无参数主程序 |
| `labs/canopen-basics/canopen_runtime.h` | 协议栈运行接口 |
| `labs/canopen-basics/canopen_runtime.cpp` | 初始化、事件驱动、状态日志与清理 |
| `labs/canopen-basics/demo_od.h` | 业务对象声明 |
| `labs/canopen-basics/demo_od.cpp` | 扩展对象字典、默认映射与复位策略 |
| `labs/canopen-basics/demo.eds` | 教学节点对象描述 |
| `labs/canopen-basics/verify_canopen.sh` | 8 组集成检查 |
| `labs/canopen-basics/README.md` | 学习与使用教程 |
| `labs/canopen-basics/code-walkthrough.md` | 结合实验命令的代码详解 |
| `third_party/canopen/README.md` | 固定版本、来源、哈希与许可证 |
| `third_party/canopen/CANopenLinux/` | 上游原始文件 19 个 |
| `third_party/canopen/CANopenNode/` | 上游原始文件 69 个 |
| `docs/test-results/2026-12-24/canopen-lab.md` | 本记录 |
| `docs/test-results/2026-12-24/canopen-session.log` | 27 帧实测抓包 |
| `docs/test-results/2026-12-24/canopen-session-node.log` | 对应节点日志 |

### 修改

- `README.md`：增加 CANopen 实验入口。
- `docs/13-can-learning-route.md`：连接已实现的教学实验，更新当前交付状态。

没有删除原文件，没有修改 CAN 基础 Demo、现有固件或 Git 内容。编译产物位于 `build/canopen-basics`。

## 6. 当前边界

这是教学节点，未宣称通过设备一致性认证。没有硬件 IO、Heartbeat consumer、多节点管理和文件持久化；身份值为教学占位。EMCY 使用协议栈基础处理，本次未做业务故障注入。分段/块 SDO、动态重映射及物理错误验证留到后续；vcan 结果不能替代实板仲裁、ACK、接线与 Bus-Off 测试。原有 STM32 固件仍使用私有 CAN 协议。
