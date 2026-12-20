# DHT11 独立测试

> 已安装 Bootloader 的开发板：下文独立固件下载会覆盖 Bootloader；运行 flash.ps1 时须添加 `-ReplaceBootloader`，测试后按 [升级说明](../../../../docs/08-firmware-upgrade.md)恢复。

探索者 V3 的板载温湿度接口使用 PG9，该引脚也与摄像头的 OV_PWDN 共用。测试使用开漏方式读板载 DHT11；使用摄像头前须处理引脚冲突。

在 `stm32` 目录执行 `./flash.ps1 -Target dht11_test` 会替换当前 STM32 主固件，重新烧录主固件使用 `./flash.ps1 -Target industrial_device`。上电 2 秒后首次读取，此后每约 2 秒读取一次。调试器可观察：

- `dht11_test_status`：0 成功、1 时基错误、2 无响应、3 脉冲超时、4 校验错误。
- `dht11_test_valid`：当前采样是否有效；失败后原温湿度值保留但不能使用。
- `dht11_test_success_count`、`dht11_test_error_count`：成功与失败次数。
- `dht11_test_humidity_integer` / `dht11_test_humidity_decimal`：相对湿度整数和小数位。
- `dht11_test_temperature_integer` / `dht11_test_temperature_decimal`：温度整数和小数位。
- `dht11_test_raw`：最近一次读取的五个原始字节。

主固件中对应变量为 `freertos_dht_status`、`freertos_dht_valid`、`freertos_dht_success_count`、`freertos_dht_error_count`、`freertos_dht_temperature_tenths` 和 `freertos_dht_humidity_tenths`。主固件的状态 5 表示读数范围或小数位不符合当前支持的 DHT11 格式。

驱动使用 DWT 周期计数器测量微秒脉冲，只在读取单个数据位时短暂屏蔽中断，两位之间恢复中断；单个位遇到异常时由超时限制屏蔽时间（两个等待各不超过约 100～110 微秒）。脉冲读取期间高优先级任务短暂占用 CPU；干扰导致超时或校验失败时报告无效并在下个周期重试。该方式适合目前低频采样，实时负载增加后需评估失败率及对 CAN 接收轮询、中断延迟的影响。
