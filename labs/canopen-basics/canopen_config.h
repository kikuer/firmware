#ifndef CANOPEN_BASICS_CONFIG_H
#define CANOPEN_BASICS_CONFIG_H

#include <cstdint>

namespace canopen_demo
{
// 所有实验值集中在这里，教学程序不解析命令行参数。
const char interface_name[] = "vcan0";
const std::uint8_t node_id = 1;
const std::uint16_t heartbeat_ms = 1000;
const std::uint16_t first_heartbeat_ms = 500;
const std::uint16_t tpdo_period_ms = 100;
const std::uint32_t loop_interval_us = 1000;
const std::uint16_t sdo_timeout_ms = 1000;
const std::uint32_t tpdo1_id = 0x180 + node_id;
const std::uint32_t rpdo1_id = 0x200 + node_id;
const std::int16_t initial_temperature = 235; // 单位为 0.1 摄氏度。
const std::uint16_t initial_adc = 2048;
const std::uint8_t initial_led = 0;

static_assert(node_id >= 1 && node_id <= 127, "Node ID must be 1..127");
static_assert(heartbeat_ms > 0 && tpdo_period_ms > 0, "Periods must be positive");
static_assert(loop_interval_us > 0 && loop_interval_us < 1000000, "Loop interval must be below one second");
} // 教学配置所在命名空间

#endif
