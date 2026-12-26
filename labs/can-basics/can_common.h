#ifndef CAN_BASICS_COMMON_H
#define CAN_BASICS_COMMON_H

#include "can_config.h"
#include <csignal>

namespace can_demo
{
extern volatile std::sig_atomic_t running;

void initialize_demo();
int open_can(canid_t filter_id, canid_t filter_mask);
bool send_frame(int socket_fd, const can_frame &frame);
// 1：收到帧；0：本次没有有效帧；-1：错误或退出。
int receive_frame(int socket_fd, can_frame &frame, int timeout_ms);
void wait_interval(int duration_ms);
void print_frame(const char *direction, const can_frame &frame);
void print_sample(const can_frame &frame);
can_frame make_request(unsigned int request_number);
} // 公共函数所在命名空间

#endif
