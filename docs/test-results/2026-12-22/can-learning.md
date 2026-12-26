# WSL CAN 教学实验验证记录

日期：2026-12-22。范围为本地 WSL 虚拟 CAN，不涉及 RK3568、STM32 或远程节点变更。

## 环境与构建

| 项目 | 结果 |
| --- | --- |
| WSL 发行版 | Ubuntu 22.04，用户 `ems` |
| 当前内核 | `6.6.87.2-microsoft-standard-WSL2` |
| 初始 vcan 配置 | `CONFIG_CAN_VCAN` 未启用，系统没有 vcan 模块 |
| 应用语言 | C++11 |
| 构建方式 | CMake 3.22.1 + Unix Makefiles + make，GCC 11.4 |
| can-utils | Ubuntu 包 `2020.11.0-1` |
| 应用构建目录 | `/users/ems/can-learning/build` |
| 内核工作目录 | `/users/ems/can-learning/kernel` |

基础 Demo 编译成功，启用 `-Wall -Wextra -Wpedantic`，没有编译告警。已检查帮助输出、非法 ID、奇数载荷长度、超过 8 字节的载荷以及不存在接口的退出码。

## vcan 模块来源

使用 [微软官方 WSL 内核源码标签 linux-msft-wsl-6.6.87.2](https://github.com/microsoft/WSL2-Linux-Kernel/tree/linux-msft-wsl-6.6.87.2)，通过 HTTPS 源码归档下载，未操作 Git。归档路径为 `/users/ems/can-learning/downloads/wsl-kernel-6.6.87.2.tar.gz`，SHA-256 为 `a74e856bf47f13f5e0da7df4887c14770bce2b42b489cd1a97f31a46cf660b75`。

构建配置以当前 `/proc/config.gz` 为基础，将 `CONFIG_CAN_VCAN` 设为模块。当前内核启用 `CONFIG_MODVERSIONS`，因此进行匹配构建以生成符号版本信息。目标是仅安装 vcan 模块，不替换运行内核。

匹配构建完成后生成了 vcan 模块。安装位置为 `/lib/modules/6.6.87.2-microsoft-standard-WSL2/extra/vcan.ko`，执行 `depmod` 后使用普通 `modprobe vcan` 成功加载，未使用强制加载选项。运行内核仍为 `6.6.87.2-microsoft-standard-WSL2`，未切换内核或修改 `.wslconfig`。

`vcan0` 已创建并启用，接口标志包含 `UP`、`LOWER_UP`；vcan 的 `state UNKNOWN` 是该虚拟接口的显示状态。仅安装 vcan 模块，构建得到的其他内核文件保留在工作目录。

### 核心构建命令

下载和解压对应版本归档后，以运行内核配置启用 vcan：

```sh
zcat /proc/config.gz > /users/ems/can-learning/kernel/WSL2-Linux-Kernel-linux-msft-wsl-6.6.87.2/.config
/users/ems/can-learning/kernel/WSL2-Linux-Kernel-linux-msft-wsl-6.6.87.2/scripts/config --file /users/ems/can-learning/kernel/WSL2-Linux-Kernel-linux-msft-wsl-6.6.87.2/.config --module CAN_VCAN
make -C /users/ems/can-learning/kernel/WSL2-Linux-Kernel-linux-msft-wsl-6.6.87.2 olddefconfig
make -C /users/ems/can-learning/kernel/WSL2-Linux-Kernel-linux-msft-wsl-6.6.87.2 -j12 vmlinux
make -C /users/ems/can-learning/kernel/WSL2-Linux-Kernel-linux-msft-wsl-6.6.87.2 -j8 drivers/net/can/dev/can-dev.ko drivers/net/can/vcan.ko
```

随后将 `drivers/net/can/vcan.ko` 安装到上述模块位置，执行 `sudo depmod -a 6.6.87.2-microsoft-standard-WSL2`、`sudo modprobe vcan`，再创建接口。`can-dev.ko` 参与生成依赖符号信息，未覆盖系统原有模块。构建依赖包括 `build-essential`、`flex`、`bison`、`libelf-dev`、`libssl-dev`、`bc` 和 `dwarves`。

WSL 关闭后接口需重新创建；升级 WSL 内核后，必须按新的运行内核版本重新检查模块兼容性，不能直接复用当前版本模块。整个过程不要求替换 WSL 启动内核。

## 集成验证结果

执行 `ctest --test-dir /users/ems/can-learning/build --output-on-failure`，结果为 **1/1 测试通过、0 失败，耗时约 3 秒**。测试使用 `ems` 普通用户执行。

| 检查 | 结果 |
| --- | --- |
| 请求和回显应答 | 10/10 匹配 |
| 8 位序号回绕 | 260/260 匹配，核对序号回到 0 时 16 位请求号为 256 |
| 独立 socket 抓包 | 10 个 `0x321` 请求 + 10 个 `0x322` 应答 |
| canplayer 回放 | 20 帧的 ID、顺序和载荷与原始记录一致 |
| 精确标准 ID 过滤 | 排除相同低 11 位的扩展帧、RTR 和不同标准 ID，仅接收目标标准数据帧 |
| 有符号小端解码 | `9C FF` 解码为 -10.0 ℃，ADC 为 2048，请求号为 1 |
| 对端缺失 | 500 ms 应答等待超时，匹配 0/1，程序返回 1 |
| 非法参数 | 奇数载荷、超过 8 字节、非法十六进制字符和超范围 ID 均返回 2 |
| 不存在接口 | 单独检查，程序返回 1 |

另保存了 [20 帧实际 vcan 抓包样例](can-demo.log)，对应 10 次往返；原始文件及节点日志位于 `/users/ems/can-learning/logs/`。样例数据为 Demo 生成的模拟温度和 ADC，不包含实板采样。样例可以用于练习解析和 `canplayer` 回放，回放前应停止回显节点。

验证结束后测试进程已退出，保留启用的 `vcan0` 供继续练习。尚未验证物理 CAN 电气链路、真实仲裁、ACK、Bus-Off 和 CANopen 协议栈；这些属于学习路线后续阶段。

## 环境处理说明

已安装所需 can-utils 和内核构建依赖。软件源更新时，无关的 Docker 源发生 TLS 错误、ClickHouse 源缺少签名公钥；未修改源、签名验证或安全配置，所需软件包由可用的 Ubuntu 源正常安装。

前期按当时方案安装了 qmake 和 Python venv 工具，最终 Demo 采用 C++ / CMake；本次创建的独立 Python 虚拟环境已移除。没有修改现有工程的 GBK 文件。

备用第三方预编译内核下载到了 `C:\Users\xiajh\.codex\dependencies\can-learning\wsl-vcan\`，包含 `vcan-bzImage` 和 `wsl_vcan_defconfig`，未启用。来源为 [wsl2-socketcan-vcan 固定版本](https://github.com/vishal0002/wsl2-socketcan-vcan/tree/cc7fe1097f2c86c6640c1ccfbbbe706825fe3b36)，内核文件 SHA-256 为 `a9f71102373add973b8f2d3efd427575b472ff9bd27f74484e81b51d28d7e219`。清理该备用目录的操作被自动审批策略拒绝，工具仅返回 `blocked by policy`，未提供更具体原因，因此文件保留，未采用其他路径或工具继续清理。
