# STM32 Bootloader 与 CAN 固件升级

当前实验方案由 RK3568 的 SocketCAN 程序发送应用固件，STM32 的 Bootloader 接收、校验并安装。使用现有 CAN1 PA11/PA12、P5 选择 CAN、500 kbit/s；升级过程中 STM32 应用暂停，传感器、屏幕和业务通信暂不可用。只支持单个升级发送端，升级期间不要同时运行其他升级程序。

## Flash 布局

| 区域 | 地址范围 | 用途 |
| --- | --- | --- |
| Bootloader | `0x08000000–0x0800FFFF` | 启动、接收、校验和安装 |
| 参数 | `0x08010000–0x0801FFFF` | Sector 4，追加式参数记录，不由升级过程擦除 |
| 应用 | `0x08020000–0x0807FFFF` | 最大 384 KiB，向量表位于 `0x08020000` |
| 暂存 | `0x08080000–0x080DFFFF` | 最大 384 KiB |
| 状态记录 | `0x080E0000–0x080FFFFF` | 追加式安装记录 |

发送端按序传输，每个 4 字节块等待确认；丢失确认时可重发。Bootloader 校验镜像长度、向量表和 CRC-32，成功后才提交待安装记录。启动时若发现待安装记录，会校验暂存区并复制到应用区，复制和校验完成后标记安装完成；安装途中复位会从暂存区重新复制。接收途中断开时旧应用未被改写，空闲后可返回旧应用。状态记录用满时拒绝新的升级，不自动擦除记录区；需要维护操作。

这是**单应用区加暂存区**，不是双版本回滚：安装开始后旧应用会被覆盖；如果已提交的暂存区损坏，Bootloader 会停留在升级模式，需重新发送完整镜像或使用 SWD 恢复。CRC 只能检查意外损坏，不提供身份认证、签名、防篡改或防回退；升级入口也没有认证。此版本仅用于可信、隔离的实验网络，不应直接用于生产或暴露给不可信 CAN 节点。不要在有危险负载或不允许停机的场合进行实验。

## 构建和在线升级

在 Windows PowerShell 进入项目的 `stm32` 目录，构建适合 Bootloader 的应用和 Bootloader：

```powershell
.\build-upgrade.ps1
```

应用文件为 `stm32/build/upgrade/industrial_device.bin`，Bootloader 为 `stm32/build/upgrade/bootloader.elf`。与原来的 `stm32/build/industrial_device.bin` 地址不同，不可混用；发送工具会检查向量表地址。普通 `build.ps1` 仍构建原始地址的独立固件。实验板目前已经安装 Bootloader，日常更新应用不需要再次使用 SWD 烧录 Bootloader。

在 WSL 的项目根目录编译发送工具并复制到 RK3568（也可以使用目前已部署的程序）：

```sh
make -C rk3568 build/can_firmware_update
scp rk3568/build/can_firmware_update rk3568/update_firmware.sh stm32/build/upgrade/industrial_device.bin root@192.168.0.125:/root/industrial-device-system/
```

在 RK3568 上确认 can0 为 500 kbit/s 且已启动，然后执行：

```sh
cd /root/industrial-device-system
chmod +x can_firmware_update update_firmware.sh
./update_firmware.sh can0 industrial_device.bin
```

包装脚本在升级期间暂停本项目监控服务，结束后恢复，减少 STM32 擦写期间无法应答造成的发送队列积压。程序请求应用复位进入 Bootloader，发送并校验镜像；之后向应用查询 `0x114`，比较已安装记录中的镜像长度和 CRC，匹配后才报告成功。应用仅在最新记录为已安装时响应，启动前由 Bootloader 校验应用；这不是密码学身份认证。旧版应用没有此查询接口，将旧版镜像升级到旧版时新版工具会超时。

过程出错时先检查接线、P5、供电与 can0，然后重新执行同一条命令；不能假定已经收到的部分可跨复位续传。工具超时不一定表示镜像未安装：镜像可能已提交，必须检查设备状态或通过 SWD 确认，不能仅凭错误码推断 Flash 内容。

首次在空白板上部署时，需要通过 SWD 将 `bootloader.elf` 写到 `0x08000000`，然后用上述 CAN 工具发送应用；状态记录区必须是空白或与该 Bootloader 协议兼容。不要随意擦除状态记录区或覆盖 Bootloader。板子无法正常启动时，可先检查供电和总线，再用 SWD 恢复。参数扇区初始化前的完整备份在本机 `C:\Users\xiajh\Documents\STM32Recovery\industrial-device-before-parameters.bin`，更早的备份在 `stm32/build/boot-check/prior-flash.bin`；均不在 Git 中。恢复完整备份会覆盖整片内部 Flash，包括后续参数和固件。

旧的 `flash.ps1` 和独立硬件测试都使用从 `0x08000000` 开始的独立镜像，会覆盖 Bootloader。脚本现在要求显式添加 `-ReplaceBootloader`；调试器直接下载也可能覆盖，需自行检查地址。独立测试后须重新写入 Bootloader，必要时重新通过 CAN 发送应用，不可仅把 `build/upgrade/industrial_device.elf` 用普通脚本单独烧录后就期望启动。

## 实验记录和边界

2026-12-20：通过 RK3568 实际传输 42,564 字节并启动应用；另用在镜像末尾加入测试标记的不同镜像在线升级，用 SWD 读回应用区并逐字节比对一致，再通过 CAN 换回正式镜像。人为中断传输，以及故意发送 CRC 错误的镜像后，原应用恢复并重新发出遥测。CRC 错误测试脚本为 `stm32/tests/bootloader/can_bad_crc_test.py`，需要在 RK3568 上运行；它会复位应用并擦除暂存区，只能在隔离测试时使用。主机模拟测试覆盖 CRC、重复数据块、安装写入中断重试、暂存损坏和重新发送；尚未完成实际断电覆盖所有安装阶段、长期磨损、总线高负载或安全攻击测试。

调试器暂停和实际电源中断的时序不同；上述模拟故障不等于所有真实断电场景均已验证。Flash 擦写寿命有限，状态记录也会逐次消耗，频繁反复升级应注意实验次数。
