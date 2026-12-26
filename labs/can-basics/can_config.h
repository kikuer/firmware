#ifndef CAN_BASICS_CONFIG_H
#define CAN_BASICS_CONFIG_H

#include <linux/can.h>

namespace can_demo
{
// 学习时只修改这些固定值，不需要阅读命令行解析代码。
const char interface_name[] = "vcan0";
const canid_t request_id = 0x321;
const canid_t reply_id = 0x322;
const unsigned char protocol_version = 1;

// 接收端默认精确监听请求 ID；将 receive_mask 改为 0 可接收全部标准数据帧。
const canid_t receive_id = request_id;
const canid_t receive_mask = CAN_SFF_MASK;

const unsigned int transmit_count = 5;
const unsigned int request_count = 10;
const int interval_ms = 100;
const int reply_timeout_ms = 500;

// 原样发送的数据：版本、序号、温度、ADC、请求号。
const canid_t transmit_id = request_id;
const unsigned char transmit_length = 8;
const unsigned char transmit_data[8] = {protocol_version, 1, 0xEB, 0, 0, 8, 1, 0};

static_assert(transmit_id <= CAN_SFF_MASK, "Transmit ID must be a standard CAN ID");
static_assert(transmit_length <= CAN_MAX_DLEN, "Payload must fit in a Classic CAN frame");
static_assert(transmit_count > 0 && request_count > 0, "Frame counts must be positive");
static_assert(request_count <= 65536, "Request numbers must remain unique within one run");
static_assert(interval_ms > 0 && reply_timeout_ms > 0, "Timeouts must be positive");
} // can_demo 命名空间

#endif
