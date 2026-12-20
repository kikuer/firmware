# 蜂鸣器独立硬件测试

> 已安装 Bootloader 的开发板：下文独立固件下载会覆盖 Bootloader；运行 flash.ps1 时须添加 `-ReplaceBootloader`，测试后按 [升级说明](../../../../docs/08-firmware-upgrade.md)恢复。

本测试使用项目的 `Drivers/BSP/BEEP` 驱动和同一套 CMake、Ninja、ARM GCC、OpenOCD 工具链，单独构建测试固件，不启动 FreeRTOS 或主项目 LED 任务。参考工程 `D:\stm\workspace\beep` 将蜂鸣器连接至 **PF8**，使用推挽输出并在初始化时设为低电平。用户已确认测试现象为短响、长停，即高电平响。

测试通电复位后先输出低电平约 2 秒，之后循环输出高电平约 0.5 秒、低电平约 1.5 秒：

```text
复位 ── 低 2 秒 ── 高 0.5 秒 ── 低 1.5 秒 ── 高 0.5 秒 ── …
```

若听到约 0.5 秒短响、1.5 秒静音，说明高电平有效；若约 1.5 秒响、0.5 秒静音，说明低电平有效。若都不符合，检查板卡版本、PF8 接线与蜂鸣器类型，并测量电平。此测试只验证 GPIO 电平控制；无源蜂鸣器若需要 PWM 驱动，持续高低电平可能不能产生预期声音。

在 PowerShell 进入 `stm32/tests/hardware/beep/` 后：

```powershell
# 单独编译测试固件
powershell -NoProfile -ExecutionPolicy Bypass -File .\build.ps1

# 先编译，再下载并验证测试固件
powershell -NoProfile -ExecutionPolicy Bypass -File .\flash.ps1
```

构建输出在 `stm32/build/beep_test.elf`、`.hex`、`.bin`。也可在 `stm32/` 下分别运行 `build.ps1 -Target beep_test`、`flash.ps1 -Target beep_test`。测试固件与主固件使用同一 Flash 地址，下载测试会覆盖板上原有固件；测试后在 `stm32/` 下执行 `flash.ps1` 恢复主固件。

当前驱动提供电平接口及 `beep_on()`、`beep_off()`。主固件已接入任务超时告警；告警联动仍需实际测试。请记录板卡型号、测试日期、响声对应的电平和结果，避免将“编译通过”当作“硬件测试通过”。
