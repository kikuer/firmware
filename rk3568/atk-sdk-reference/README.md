# ATK RK3568 SDK 源码参考快照

从 WSL `/home/xiajh/rk3568/sdk` 选取少量源码，保留 SDK 中的相对路径；`SHA256SUMS` 可核对原始复制字节，使用 `sha256sum -c SHA256SUMS`。此目录不是可独立构建的内核或厂商 SDK，不含镜像、编译工具、完整头文件、库及所有构建依赖。开发和构建仍需完整 SDK。

- `device/rockchip/rk356x/`：当前选择的 ATK 板级配置、FIT 描述、分区参数。
- `kernel/arch/arm64/boot/dts/rockchip/`：ATK Linux 入口及其递归引用的本地 DTS/DTSI，包含 SoC、板级、屏幕和引脚配置；`kernel/include/dt-bindings/` 为这些文件引用的绑定头文件及其依赖。
- `kernel/arch/arm64/configs/rockchip_linux_defconfig` 和 `kernel-communication-config.txt`：厂商默认配置及从 WSL 当前 `.config` 摘取的通信配置；摘录不是完整配置。
- `kernel/drivers/`：Rockchip CAN FD、I²C、SPI 和 DW 8250 串口驱动的原始源码，理解控制器层；不是移植出来可单独构建的驱动。
- `buildroot/configs/rockchip_rk3568_defconfig`：板级配置指向的 Buildroot 基础配置。

内核 Git 基线 `1abab5d60db72241ccdb732f4b4b762fbc338902`，设备配置仓库基线 `e777b04164a8c3e4c2d5521374463840eb546909`；提取时板级 DTS 存在未提交本地修改，快照保留的是当时文件内容，不是干净上游版本。源码与运行板可能存在差异，必须结合运行设备树核对。Buildroot 和其他 SDK 组件亦有本地修改，快照不保证完整可复现构建。

保留了原文件头部的版权和许可证，内核许可证见 `kernel/COPYING`；具体文件各自的 SPDX/版权声明优先。新增的说明文件不覆盖原始来源或授权。更多构建流程和已验证状态见[学习文档](../../docs/12-rk3568-board-and-communication-lab.md)。
