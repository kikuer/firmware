# ADC1 / PA5 独立硬件测试

> 已安装 Bootloader 的开发板：下文独立固件下载会覆盖 Bootloader；运行 flash.ps1 时须添加 `-ReplaceBootloader`，测试后按 [升级说明](../../../../docs/08-firmware-upgrade.md)恢复。

参考 `D:\stm\workspace\adc`：STM32F407 的 **ADC1 通道 5 接 PA5**。测试使用 12 位单次软件触发、右对齐、约每 100 ms 采样一次；每次转换最多等待 10 ms，且记录转换错误。此阶段为轮询方式，还没有启用 DMA。相较参考工程的 3 个周期，测试使用 84 个 ADC 采样周期；能否充分稳定仍取决于实际信号源阻抗和电路。

## 编译和下载

在 PowerShell 进入 `stm32/tests/hardware/adc/` 后：

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\build.ps1  # 编译
powershell -NoProfile -ExecutionPolicy Bypass -File .\flash.ps1  # 编译、下载、校验
```

固件生成在 `stm32/build/adc_test.elf`、`.hex`、`.bin`。也可在 `stm32/` 下使用 `build.ps1 -Target adc_test` 或 `flash.ps1 -Target adc_test`。测试固件会覆盖板上的主固件；完成后在 `stm32/` 目录使用 `flash.ps1` 恢复主固件。测试程序不使用串口输出或 LED 显示。

## 上板观察

1. 先查开发板原理图，确认 PA5 当前接到什么、模拟参考电压 VDDA/VREF+ 实际是多少，以及信号源不会与板上其他电路冲突。不要让 PA5 超出器件允许的输入范围；可变输入应限制在板上实际 VREF- 到 VREF+ 的有效范围内，且与板子共地。不要向不确定的板载电路直接接入外部电压。
2. 用能加载 `adc_test.elf` 的调试器运行程序，在变量窗口观察 `adc_test_raw`（最近一次成功结果，0～4095）、`adc_test_success_count`（成功次数）、`adc_test_error_count`（错误次数）和 `adc_test_status`（0 为成功）。调试器能否运行时实时刷新取决于其配置；暂停观察时转换也可能暂停。
3. 对已确认安全的输入，使用稳定且已测量的低、中、高电平，观察原始值是否随电压单调增大；理想情况下约为 `输入电压 / 实际参考电压 × 4095`。记录实际输入电压、参考电压与读数；接近端点时受器件误差、噪声、负载及源阻抗影响，不要求精确为 0 或 4095。未连接输入会浮动，不能用于判断精度。
4. 成功计数应持续增加、错误计数保持不变。`adc_test_raw` 只在采样成功时更新；若发生错误，该值会保留上一次成功值，不能据此判断当前输入有效。初始化失败时会停在循环中并增加错误计数。

用户已确认该独立测试正常；ADC 已按 100 ms 轮询方式接入主固件。主固件的采样状态与观测变量见项目的 STM32 设计说明；定时器/DMA、滤波和物理量换算留待后续确定。
