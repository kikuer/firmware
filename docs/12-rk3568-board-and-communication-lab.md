# ATK RK3568：从 SDK 到通信驱动与应用

本章对应 WSL 的 `/home/xiajh/rk3568` 和 IP 为 `192.168.0.125` 的 ATK 板。学习资料是对现有 SDK 的小范围快照，**不是完整 SDK，也不能仅凭快照构建固件**。原 SDK、板端现有驱动和设备树未被替换。优先阅读[源码快照说明](../rk3568/atk-sdk-reference/README.md)与[实验目录](../rk3568/communication-lab/README.md)。

## 1. 启动与构建链

```mermaid
flowchart LR
  A[芯片 BootROM] --> B[厂商启动镜像与 U-Boot]
  B --> C[boot.img: Linux Image 和 DTB]
  C --> D[Linux 4.19: 平台驱动匹配设备树]
  D --> E[Buildroot 根文件系统和 BusyBox init]
  E --> F[TTY / I2C / SPI / SocketCAN 接口]
  F --> G[通信应用与项目守护进程]
```

WSL 中 `sdk/device/rockchip/.BoardConfig.mk` 当前指向 `BoardConfig-rk3568-atk-evb1-ddr4-v10.mk`；它选择 arm64、`rockchip_linux_defconfig`、`rk3568-atk-evb1-ddr4-v10-linux`、Buildroot `rockchip_rk3568` 和 `boot.its`。`parameter-buildroot-fit.txt` 记录分区配置。原项目脚本有 U-Boot、firmware、updateimg 等构建步骤；它们是 SDK 中打包流程的一部分，不要把镜像打包理解成只有编译一个 `.c` 文件。

对应内核源码为 4.19.232，WSL SDK 内核 Git 基线为 `1abab5d60db72241ccdb732f4b4b762fbc338902`，板级设备树在该基线上有本地修改。板上 `uname -r` 为 `4.19.232`，但仅版本号相同并不能证明整个内核构建配置和符号完全一致；加载模块之前还要核对 `vermagic`、配置、构建产物来源等。

## 2. 设备树是怎样变成设备的

1. 板级入口 `rk3568-atk-evb1-ddr4-v10-linux.dts` 包含 ATK 板级 `.dtsi`、Linux 和显示配置。
2. 板级 `.dtsi` 引用 SoC `rk3568.dtsi`；后者描述控制器地址、中断、时钟、DMA 和默认状态。
3. 板级文件覆盖需要的节点和引脚，例如 `&can1` 设置为 `okay`、`&uart3` 选择 `uart3m1_xfer`。最终 DTB 是多个文件合并后的结果，不能只看一个局部文件。
4. Linux 根据 `compatible` 匹配驱动，再建立串口、I²C 适配器、网络接口等对象；I²C/SPI 子设备还需要自己的地址/片选及对应设备驱动。
5. 用户态通过 `/dev/ttyS*`、`/dev/i2c-*`、设备驱动创建的节点或 SocketCAN 访问；名称由实际枚举决定，不应直接由 DTS 标签推断。

**本板已实查**：Linux 的 `can0` 对应设备树 `can@fe580000`，也就是 SoC 的 `can1`；`i2c-5` 对应 `i2c@fe5e0000`；`ttyS3`、`ttyS4` 绑定 `dw-apb-uart`。板上存在 `ttyS3/4/8`、`i2c-0/1/3/4/5/6`，本次未见 `/dev/spidev*`；当前运行树的 `spi@fe610000` 为 disabled。设备节点存在不意味着引脚空闲、对端已连接或某个芯片工作正常。

在板上只读核对：

```sh
cat /proc/device-tree/model
uname -a
readlink -f /sys/class/net/can0/device/of_node
readlink -f /sys/bus/i2c/devices/i2c-5/of_node
readlink -f /sys/class/tty/ttyS3/device/driver
ip -details -statistics link show can0
```

当前 `CONFIG_CANFD_ROCKCHIP=y`，绑定的是 `rockchip_canfd`；虽然驱动支持 CAN FD，当前项目使用 Classical CAN 标准帧。`CONFIG_I2C_RK3X`、`CONFIG_SPI_ROCKCHIP`、`CONFIG_SPI_SPIDEV` 和 `CONFIG_SERIAL_8250_DW` 也在 SDK 当前配置中启用。配置快照不保证与运行板的所有选项逐项一致，不能仅凭 `CONFIG_SPI_SPIDEV=y` 推断必然有 `/dev/spidev*`。

## 3. 通信驱动与应用分别负责什么

| 总线 | 控制器层 | 本项目学习内容 | 实际状态 |
| --- | --- | --- | --- |
| UART | 内核 8250 DW 串口驱动 | `uart_loop` 用 termios、poll、超时、恢复原配置 | 主机伪终端通过；板上尚无回环接线验证 |
| I²C | `i2c-rk3x` 适配器 | 移植用户已有 `sh3001_drv.c`：匹配、I²C 读寄存器、misc 设备、并发与解绑；`sh3001_read` 读取 | 模块编译通过；板载芯片已被原驱动占用，本次未解绑或上板读取新驱动 |
| SPI | `spi-rockchip` 控制器 | 新的 `atk_spi_loop` 作为 SPI 设备驱动，写入触发全双工传输、读取收到的快照；`spi_loop` 比对 | 模块和应用已编译；当前没有启用供此实验使用的 SPI 设备，未上板收发 |
| CAN | `rockchip_canfd` 控制器与 CAN 网络子系统 | `can_observe` 只读 `0x101`；已有 `can_watch`、配置和升级工具提供双向业务 | `can_observe` 已在板上收到 STM32 遥测；长期稳定性另见测试报告 |

驱动应使用内核现有子系统：UART 通常通过 TTY，CAN 通过网络设备和 SocketCAN，而不是为了每种协议重复编写控制器驱动。I²C/SPI 例子展示的是连接在总线上的**设备驱动**，其下的 Rockchip 控制器驱动仍由内核提供。

## 4. 动手构建和验证

在 WSL 从仓库根目录执行：

```sh
make -C rk3568/communication-lab
make -C rk3568/communication-lab host-test
make -C rk3568/communication-lab modules
```

前两条分别构建四个静态 AArch64 应用、在 x86 主机上用伪终端等方式测试；`modules` 依赖原 SDK 中已准备的 `/home/xiajh/rk3568/sdk/kernel`、配置和交叉编译器，不使用参考快照假装是完整内核。可以通过 `make -C rk3568/communication-lab modules KDIR=/实际路径` 覆盖内核目录。构建与部署分离：不要因为编译通过就直接替换板上的内核或 DTB。

板上无发送地观察 CAN（需要 `can0` 已运行并有遥测）：

```sh
./can_observe can0
```

此工具只建立接收 Socket，不发送诊断请求，不改变现有 CAN 位率和守护服务。正式双向功能仍使用[现有 CAN 程序](../rk3568/README.md)。

UART 测试会配置目标串口为 115200 8N1、清空输入、发固定内容并等待原样返回，退出时尝试恢复终端配置。先核对原理图、占用和电平，只在确认空闲且已正确 TX/RX 回环的接口运行 `./uart_loop /dev/ttySx`；不能把实际控制台或蓝牙串口当空闲接口。

SPI 示例设备树默认 `disabled`，未包含进运行板。需要确定空闲控制器、具体板级引脚与供电，连接 MOSI/MISO，确认没有别的 SPI 从设备、Flash 或现有驱动占用；按原 SDK 的设备树和启动流程创建可恢复的测试配置后，才可加载模块并运行 `./spi_loop /dev/atk_spi_loop`。回环驱动会把测试字节实际发到总线，不能对未知从设备或存储器试发。

板上的 SH3001 加速度与陀螺仪客户端都指向同一物理地址 `i2c-5` 的 `0x36`，当前分别绑定原有驱动。教学模块不能与这些驱动同时操作同一芯片；需先明确设备的使用者、停止关联服务并制定解绑与恢复步骤，才可单独验证。不要在当前运行中的板上盲目加载或解绑。移植的驱动只读取 ID 和原始陀螺仪数据，不负责完整初始化、量程换算、校准或物理单位。

## 5. 从中级走向高级的学习重点

1. 沿着设备树 `compatible → probe → struct device → 子系统 → 用户态` 手画一次 UART、I²C、SPI 和 CAN 的调用链；说明 I²C 控制器驱动与 SH3001 设备驱动各自负责什么。
2. 读 SPI 教学驱动的设备级锁、每次 `open` 的快照、`kref` 和 `remove`；解释驱动解绑时为何还要保护已打开文件。
3. 抓取用户态系统调用和内核日志，分别定位设备不存在、权限错误、驱动未绑定、总线超时、数据错误；不要把 `open` 成功当成物理通信成功。
4. 对照现有 CAN 长测报告，分析重复帧、发送邮箱拒绝、超时和总线错误为什么需要不同证据；完成可复现故障注入前不要把自动恢复当作稳定性结论。
5. 为新硬件先写资源表、验证计划、设备树变更、回退步骤、实测结果，再考虑并入主应用。厂商参考快照仅供追溯，修改硬件配置应在完整 SDK 中以补丁方式管理。
