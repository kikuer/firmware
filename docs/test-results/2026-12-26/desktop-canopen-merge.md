# 桌面 CANopen 合并与验证记录

日期：2026-12-26。桌面仓库：`C:\Users\xiajh\Desktop\firmware`。来源：WSL `/users/ems/firmware`。

## 1. 合并结果

将 WSL 中的 CANopen 教学程序、固定版本协议栈和配套材料合并到桌面目录。CANopen 教程依赖基础 CAN 实验和 vcan 准备脚本，因此一并加入 CAN 基础教学源码，保持文档链接和环境准备流程完整。

桌面目录原本只有部分 STM32 文件，没有 Git 元数据。使用 WSL 仓库已经提交的 `main` 历史恢复桌面工作副本，基线为 `3888285f508b095c4d67045ce200d16a976aad8d`，与 GitHub `main` 一致。桌面原有 151 个文件的 SHA-256 校验全部保持一致。

从 WSL 选取 122 个文件，复制后逐个检查；应用与协议栈源码内容一致。为适配 Windows，将 `CANopenLinux/.clang-format` 的符号链接转换为对应 CANopenNode 配置的普通文件。按桌面工作流程更新了 5 份说明文档中的路径或兼容说明，未改动业务逻辑。

没有复制 WSL 的构建目录、自动生成的 Makefile、目标文件、旧可执行程序、临时日志或 Git 元数据文件。文档中用于教学的抓包样例保留。新增根目录 `.gitignore`，防止后续编译产物混入提交；新增 `.gitattributes`，使教学源码、脚本和文档在 Windows 检出时保持 LF，避免 WSL 脚本受 CRLF 影响。

## 2. 使用路径

| 项目 | 路径 |
| --- | --- |
| Windows 桌面工作副本 | `C:\Users\xiajh\Desktop\firmware` |
| WSL 读取桌面代码 | `/mnt/c/Users/xiajh/Desktop/firmware` |
| CAN 基础构建产物 | `/users/ems/can-learning/build/desktop-can-basics` |
| CANopen 构建产物 | `/users/ems/can-learning/build/desktop-canopen-basics` |
| 原 WSL 工作副本 | `/users/ems/firmware`，保留 |

桌面版本的 [CANopen 教程](../../../labs/canopen-basics/README.md) 和 [基础教程](../../../labs/can-basics/README.md) 已使用桌面源码路径与独立构建目录，不需要设置环境变量。

## 3. 实际验证

在 WSL Ubuntu 中直接读取 `/mnt/c/Users/xiajh/Desktop/firmware` 的源码，用 GNU C/C++ 11.4.0、CMake 和 make 重新构建两个实验，均成功。验证接口为已启动的 `vcan0`。

```sh
cmake -S /mnt/c/Users/xiajh/Desktop/firmware/labs/canopen-basics -B /users/ems/can-learning/build/desktop-canopen-basics -G "Unix Makefiles" -DCMAKE_BUILD_TYPE=Debug
make -C /users/ems/can-learning/build/desktop-canopen-basics -j4
ctest --test-dir /users/ems/can-learning/build/desktop-canopen-basics -V
```

| 测试 | 实际结果 |
| --- | --- |
| `can_payload` | 通过，0.00 秒 |
| `can_vcan` | 通过，12.82 秒；基础工程测试总计 12.83 秒 |
| `canopen_vcan` | 通过，7.24 秒 |

CANopen 的 8 组检查全部通过：Boot-up 与预操作、SDO 读写与 abort、500 ms 心跳、TPDO/RPDO、NMT 服务限制、SYNC 触发、两种复位、信号退出。基础实验覆盖收发、抓包回放、过滤和错误路径。

## 4. 修改文件汇总

以下路径相对桌面仓库根目录。

| 状态 | 文件或目录 | 内容 |
| --- | --- | --- |
| 新增 | `.gitignore` | 排除构建产物和临时运行日志 |
| 新增 | `.gitattributes` | 教学源码、脚本和文档使用 LF |
| 修改 | `README.md` | 桌面工作副本说明、CAN/CANopen 入口和本记录链接 |
| 新增 | `labs/canopen-basics/`，11 个文件 | C++ 节点、配置、对象字典、EDS、CMake、验证脚本和教程 |
| 新增 | `labs/can-basics/`，13 个文件 | 固定参数收发实验、vcan 准备、测试与说明 |
| 新增 | `third_party/canopen/`，89 个文件 | 两个固定版本协议栈快照、许可证、来源与哈希说明 |
| 新增 | `docs/13-can-learning-route.md` | 从基础 CAN 到 CANopen 的学习路线 |
| 新增 | `docs/test-results/2026-12-22/`，2 个文件 | 基础实验记录与抓包样例 |
| 新增 | `docs/test-results/2026-12-24/`，5 个文件 | vcan 恢复、Demo 重构、CANopen 验证与抓包 |
| 新增 | `docs/test-results/2026-12-26/desktop-canopen-merge.md` | 本次桌面合并与重新验证结果 |

历史记录保留原 WSL 路径和当时的验证数据；当前运行以桌面版本 README 中的命令为准。现有 STM32、RK3568 和公共协议文件没有纳入新的内容修改。
