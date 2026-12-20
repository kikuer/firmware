# 任务监测逻辑测试

板上安装 Bootloader 后，独立硬件测试的下载会覆盖 Bootloader；所有 `flash.ps1` 示例都需要显式添加 `-ReplaceBootloader`，测试结束按 [升级说明](../../docs/08-firmware-upgrade.md)恢复。

`task_monitor_test.c` 不依赖硬件或 FreeRTOS，可使用系统自带的 C 编译器执行，例如：

```sh
cc -std=c11 -Wall -Wextra -DTASK_MONITOR_TEST_MAIN -I../App ../App/task_monitor.c task_monitor_test.c -o task_monitor_test
./task_monitor_test
```

上述命令从 `stm32/tests/` 目录执行，返回 0 表示通过。测试涵盖初始宽限、两路超时、恢复和 32 位 tick 回绕；不验证 FreeRTOS 调度、TIM6 或实际 LED 引脚。

## 硬件测试

`hardware/` 下按模块放置独立的上板测试固件和操作说明：[蜂鸣器 PF8 测试](hardware/beep/README.md)、[四个按键测试](hardware/key/README.md)、[ADC1/PA5 测试](hardware/adc/README.md)、[DHT11 测试](hardware/dht11/README.md)、[LCD 显示测试](hardware/lcd/README.md)、[串口、SPI、I²C、DMA、PWM 等测试](hardware/peripherals/README.md)。每个测试应记录硬件结果，确认通过后再将有实际用途的行为接入主固件。`key_debounce_test.c` 验证按键消抖算法，不涉及真实 GPIO。
