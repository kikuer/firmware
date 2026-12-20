# 按键独立硬件测试

> 已安装 Bootloader 的开发板：下文独立固件下载会覆盖 Bootloader；运行 flash.ps1 时须添加 `-ReplaceBootloader`，测试后按 [升级说明](../../../../docs/08-firmware-upgrade.md)恢复。

使用 `D:\stm\workspace\key` 的四个按键和电平设置：

| 按键 | 引脚 | 输入配置 | 按下电平 | 按下后 LED 显示 |
| --- | --- | --- | --- | --- |
| LEFT | PE2 | 上拉 | 低 | LED0 亮、LED1 灭 |
| DOWN | PE3 | 上拉 | 低 | 两灯都亮 |
| RIGHT | PE4 | 上拉 | 低 | LED0 灭、LED1 亮 |
| UP | PA0 | 下拉 | 高 | 两灯都灭 |

测试固件约每 10 ms 采样，连续 3 次结果相同才确认状态；按住不重复触发，松开稳定后可再次触发。测试开始时两灯熄灭，按键产生事件后 LED 保持对应状态。若同时按下多个按键，LED 显示按 LEFT、DOWN、RIGHT、UP 的顺序更新，以最后一个事件为准；四个按下计数分别独立增加。

在 PowerShell 进入 `stm32/tests/hardware/key/` 后：

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\build.ps1  # 编译
powershell -NoProfile -ExecutionPolicy Bypass -File .\flash.ps1  # 编译、下载、校验
```

测试固件生成在 `stm32/build/key_test.elf`、`.hex`、`.bin`。也可在 `stm32/` 目录使用 `build.ps1 -Target key_test` 和 `flash.ps1 -Target key_test`。下载测试固件会覆盖板上的主固件；验证结束后，在 `stm32/` 目录执行 `flash.ps1` 下载主固件。

请逐个按下并释放四个按键，确认 LED 对应上表；重复短按、长按和松开后再按，检查是否误触发。调试器可观察 `key_test_raw_mask`、`key_test_stable_mask`、`key_test_press_count[4]`，位/数组顺序为 LEFT、DOWN、RIGHT、UP。用户已确认独立按键测试正常，主项目已接入消抖扫描及短鸣反馈；主项目联动仍需上板验证。
