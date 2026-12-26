#ifndef CANOPEN_BASICS_RUNTIME_H
#define CANOPEN_BASICS_RUNTIME_H

extern "C"
{
#include "CANopen.h"
#include "OD.h"
#include "CO_epoll_interface.h"
}

namespace canopen_demo
{
struct canopen_runtime
{
    CO_t *stack;
    CO_epoll_t events;
    CO_CANptrSocketCan_t can_interface;
};

bool open_runtime(canopen_runtime &runtime);
bool reset_communication(canopen_runtime &runtime);
CO_NMT_reset_cmd_t process_once(canopen_runtime &runtime);
void close_runtime(canopen_runtime &runtime);
} // 协议栈运行接口所在命名空间

#endif
