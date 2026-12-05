
#include "sensor_adc.h"
#include "stm32f4xx_hal.h"

// ADC1 句柄，保存 ADC 外设实例及其配置参数
// static 限制在当前源文件内使用
static ADC_HandleTypeDef adc1;

/**
 * @brief 初始化 ADC1
 *
 * 配置内容：
 * 1. 开启 GPIOA 和 ADC1 时钟
 * 2. 将 PA5 配置为模拟输入
 * 3. 配置 ADC1 工作参数
 * 4. 将 ADC 通道 5 配置为 ADC1 的第 1 次转换
 *
 * @return SENSOR_ADC_OK       初始化成功
 *         SENSOR_ADC_INIT_ERROR 初始化失败
 */
sensor_adc_status_t sensor_adc_init(void)
{
    GPIO_InitTypeDef gpio = {0};
    ADC_ChannelConfTypeDef channel = {0};

    // 1. 开启 GPIOA 时钟
    __HAL_RCC_GPIOA_CLK_ENABLE();

    // 2. 开启 ADC1 外设时钟
    __HAL_RCC_ADC1_CLK_ENABLE();

    // 3. 配置 PA5 为模拟输入
    gpio.Pin = GPIO_PIN_5;
    gpio.Mode = GPIO_MODE_ANALOG;  // 模拟输入模式，供 ADC 采集模拟电压
    gpio.Pull = GPIO_NOPULL;       // 不使用内部上拉或下拉电阻
    HAL_GPIO_Init(GPIOA, &gpio);

    // 4. 指定使用 ADC1 外设
    adc1.Instance = ADC1;

    // 5. 配置 ADC1 的基本工作参数

    // ADC 时钟 = APB2 外设时钟 / 2
    adc1.Init.ClockPrescaler = ADC_CLOCK_SYNC_PCLK_DIV2;

    // ADC 分辨率为 12 位，转换结果范围为 0~4095
    adc1.Init.Resolution = ADC_RESOLUTION_12B;

    // 关闭扫描模式，只采集一个通道
    adc1.Init.ScanConvMode = DISABLE;

    // 关闭连续转换模式，每次启动只进行一次转换
    adc1.Init.ContinuousConvMode = DISABLE;

    // 关闭不连续转换模式
    adc1.Init.DiscontinuousConvMode = DISABLE;

    // 不使用外部触发信号的边沿触发
    adc1.Init.ExternalTrigConvEdge = ADC_EXTERNALTRIGCONVEDGE_NONE;

    // 使用软件触发启动 ADC 转换
    adc1.Init.ExternalTrigConv = ADC_SOFTWARE_START;

    // 转换结果右对齐
    adc1.Init.DataAlign = ADC_DATAALIGN_RIGHT;

    // 转换序列中只有一个转换
    adc1.Init.NbrOfConversion = 1;

    // 不使用 DMA 连续请求
    adc1.Init.DMAContinuousRequests = DISABLE;

    // 单次转换完成后产生转换结束标志
    adc1.Init.EOCSelection = ADC_EOC_SINGLE_CONV;

    // 根据以上参数初始化 ADC1
    if (HAL_ADC_Init(&adc1) != HAL_OK)
        return SENSOR_ADC_INIT_ERROR;

    // 6. 配置 ADC 转换通道

    // 选择 ADC 通道 5，对应 STM32F407 的 PA5
    channel.Channel = ADC_CHANNEL_5;

    // 设置转换顺序为第 1 个
    channel.Rank = 1;

    // 设置采样时间为 84 个 ADC 时钟周期
    // 采样时间越长，对输入信号源阻抗的适应能力通常越好
    channel.SamplingTime = ADC_SAMPLETIME_84CYCLES;

    // 将通道配置应用到 ADC1
    if (HAL_ADC_ConfigChannel(&adc1, &channel) != HAL_OK)
        return SENSOR_ADC_INIT_ERROR;

    return SENSOR_ADC_OK;
}

/**
 * @brief 读取 ADC1 的一次转换结果
 *
 * 执行流程：
 * 1. 检查输出参数
 * 2. 启动 ADC 转换
 * 3. 等待转换完成
 * 4. 获取转换结果
 * 5. 停止 ADC
 * 6. 将结果写入调用者提供的变量
 *
 * @param raw 用于接收 ADC 原始转换值的指针
 *
 * @return SENSOR_ADC_OK          读取成功
 *         SENSOR_ADC_BAD_ARGUMENT 参数错误
 *         SENSOR_ADC_START_ERROR  启动转换失败
 *         SENSOR_ADC_TIMEOUT      等待转换超时
 *         SENSOR_ADC_READ_ERROR   转换读取失败
 *         SENSOR_ADC_STOP_ERROR   停止 ADC 失败
 */
sensor_adc_status_t sensor_adc_read(uint16_t *raw)
{
    HAL_StatusTypeDef result;

    // 1. 检查输出指针是否合法
    // 如果传入 NULL，就无法将转换结果写回调用者
    if (raw == 0)
        return SENSOR_ADC_BAD_ARGUMENT;

    // 2. 启动 ADC 转换
    if (HAL_ADC_Start(&adc1) != HAL_OK)
        return SENSOR_ADC_START_ERROR;

    // 3. 等待 ADC 转换完成
    // 最多等待 10ms，超时则返回 HAL_TIMEOUT
    result = HAL_ADC_PollForConversion(&adc1, 10U);

    if (result != HAL_OK)
    {
        // 转换失败或超时，停止 ADC
        (void)HAL_ADC_Stop(&adc1);

        // 区分超时错误和其他读取错误
        return result == HAL_TIMEOUT
                   ? SENSOR_ADC_TIMEOUT
                   : SENSOR_ADC_READ_ERROR;
    }

    // 4. 获取 ADC 转换结果
    // 12 位 ADC 的有效结果范围为 0~4095
    const uint16_t sample = (uint16_t)HAL_ADC_GetValue(&adc1);

    // 5. 停止 ADC
    if (HAL_ADC_Stop(&adc1) != HAL_OK)
        return SENSOR_ADC_STOP_ERROR;

    // 6. 将采样结果写入调用者提供的变量
    *raw = sample;

    return SENSOR_ADC_OK;
}
