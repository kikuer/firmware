# CANopen 本地依赖

本目录提供 WSL CANopen 教学程序使用的固定源码快照。2026-12-24 通过上游 HTTPS 归档下载，无 Git 操作，构建时不联网。

| 依赖 | 固定版本 | 上游 |
| --- | --- | --- |
| CANopenLinux | `f1348d4072cdabea4c3435a13c721ac29ab4cc91` | [对应版本](https://github.com/CANopenNode/CANopenLinux/tree/f1348d4072cdabea4c3435a13c721ac29ab4cc91) |
| CANopenNode | `ef9ac3a2279e34855a20c787fc1bc48bc995ec22` | [对应版本](https://github.com/CANopenNode/CANopenNode/tree/ef9ac3a2279e34855a20c787fc1bc48bc995ec22) |

CANopenNode 版本与上述 CANopenLinux 源码记录的依赖版本一致。两者均保留 Apache-2.0 许可与原始文件；解包时跳过 `.git*` 项目管理文件。未修改第三方源码。

- [CANopenLinux 许可证](CANopenLinux/LICENSE)
- [CANopenNode 许可证](CANopenNode/LICENSE)

原始归档保存在 WSL 的 `/users/ems/can-learning/downloads/canopen`，无需加入环境变量：

| 归档 | SHA-256 |
| --- | --- |
| `CANopenLinux-f1348d4072cdabea4c3435a13c721ac29ab4cc91.tar.gz` | `806b1b2e22561a537a1e40df16f1c0aae84d5e0c1128e93bfcde197774bcb640` |
| `CANopenNode-ef9ac3a2279e34855a20c787fc1bc48bc995ec22.tar.gz` | `48bc2d04d58042174efa6f3d26e2053bde02ce2b127688ff2150027db31fb15a` |

当前教学目标直接编译本地文件，包含 Linux 驱动、事件循环、NMT、SDO、PDO、SYNC、心跳和 EMCY 基础实现；未编译上游命令行主程序。上游默认生成的 `example/OD.c`、`OD.h` 保留原样，由教学应用在初始化时追加三个业务对象并设置默认 PDO 映射。

教学 EDS `labs/canopen-basics/demo.eds` 以本快照的 `example/DS301_profile.eds` 为基础，更新默认值并加入业务对象。业务配置变更时应同步维护 EDS。完整教学入口见 [实验说明](../../labs/canopen-basics/README.md)。

桌面版本将 `CANopenLinux/.clang-format` 的上游符号链接转换为对应 CANopenNode 配置的普通文件，方便 Windows 使用；协议栈源码内容保持一致。
