# WSL vcan 模块恢复记录

日期：2026-12-24。工程目录：`/users/ems/firmware`。本次使用已有模块和已有 Demo 程序，没有重新编译。

## 现象与检查

执行 `modprobe vcan` 报 `Module vcan not found`，随后创建接口报 `Unknown device type`，启用和查看接口继续报不存在。

现场检查结果：

- 运行内核仍为 `6.6.87.2-microsoft-standard-WSL2`，未启用内置 vcan。
- 系统模块目录中缺少此前安装的 `extra/vcan.ko`，vcan 模块未加载。
- 原始构建文件仍在 `/users/ems/can-learning/kernel/WSL2-Linux-Kernel-linux-msft-wsl-6.6.87.2/drivers/net/can/vcan.ko`，其 vermagic 与当前内核版本一致。
- 系统模块目录使用 WSL 提供的 overlay 挂载。本次确认了安装文件缺失，未确认文件具体在哪次重启或操作后丢失。

前次 README 只写了加载和创建接口命令，缺少模块安装文件丢失时的恢复入口，已修正。

## 恢复方式

将已有构建产物缓存到 WSL 发行版的 ext4 文件系统：

```text
/users/ems/can-learning/modules/6.6.87.2-microsoft-standard-WSL2/vcan.ko
```

缓存文件 SHA-256 为 `7dfda23e1539989b929f4e85b3c14be7d682d47b62b128897a282a67b30ca603`。

新增 [准备脚本](../../../labs/can-basics/setup_vcan.sh)，使用命令：

```sh
sudo sh /users/ems/firmware/labs/can-basics/setup_vcan.sh
```

脚本在模块未加载且系统中找不到安装文件时，从持久缓存恢复到 `/lib/modules/6.6.87.2-microsoft-standard-WSL2/extra/vcan.ko`，运行 `depmod` 并通过正常 `modprobe` 流程加载；随后创建或复用 `vcan0` 并启用。版本不匹配时拒绝恢复，不使用强制加载选项。接口已存在时会先检查是否为 vcan，避免误操作其他类型接口。

升级内核后需要为新版本准备匹配缓存。脚本不会自动下载、编译内核，也不新增环境变量或开机任务。

## 验证结果

| 检查 | 结果 |
| --- | --- |
| 脚本语法 | `sh -n` 通过 |
| 模块恢复与加载 | 正常通过，系统安装文件与缓存逐字节一致 |
| 接口创建 | `vcan0` 已存在，标志包含 `UP`、`LOWER_UP` |
| 重复执行 | 成功复用接口，接口索引保持为 4 |
| 迁移后工程集成验证 | `ctest --test-dir /users/ems/firmware/build/can-basics --output-on-failure`，1/1 通过，耗时约 3 秒 |

集成验证覆盖 10 次请求与应答、260 次请求的序号回绕、20 帧抓包回放、标准 ID 过滤、有符号温度解码、无应答超时及非法参数。验证后保留启用的 `vcan0`，没有遗留测试进程。

本次没有重启 WSL 验证重启行为；下次启动后执行同一准备命令，会重新检查模块和接口。没有替换启动内核，没有修改 Git 或重新编译应用代码。
