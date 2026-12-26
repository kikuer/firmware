#include "canopen_runtime.h"
#include "canopen_config.h"

#include <net/if.h>
#include <cstdarg>
#include <cstdio>

// 上游 Linux 驱动需要此日志入口，教学日志输出到终端。
extern "C" void log_printf(int priority, const char *format, ...)
{
    (void)priority;
    va_list arguments;
    va_start(arguments, format);
    std::vfprintf(stderr, format, arguments);
    va_end(arguments);
    std::fputc('\n', stderr);
}

namespace canopen_demo
{
namespace
{
void state_changed(CO_NMT_internalState_t state)
{
    std::printf("NMT state=%d\n", static_cast<int>(state));
}

bool check_result(CO_ReturnError_t result, const char *step, std::uint32_t error_info)
{
    if (result == CO_ERROR_NO)
        return true;
    std::fprintf(stderr, "CANopen initialization failed: step=%s code=%d info=0x%08X\n", step, static_cast<int>(result), static_cast<unsigned int>(error_info));
    return false;
}
} // 初始化辅助函数

bool open_runtime(canopen_runtime &runtime)
{
    runtime.events.epoll_fd = -1;
    runtime.events.event_fd = -1;
    runtime.events.timer_fd = -1;
    runtime.can_interface.can_ifindex = static_cast<int>(if_nametoindex(interface_name));
    if (runtime.can_interface.can_ifindex == 0)
    {
        std::perror("CAN interface lookup failed");
        return false;
    }
    runtime.stack = CO_new(NULL, NULL);
    if (runtime.stack == NULL)
    {
        std::fprintf(stderr, "CANopen allocation failed\n");
        return false;
    }
    if (!check_result(CO_epoll_create(&runtime.events, loop_interval_us), "epoll", 0))
    {
        close_runtime(runtime);
        return false;
    }
    runtime.can_interface.epoll_fd = runtime.events.epoll_fd;
    return true;
}

bool reset_communication(canopen_runtime &runtime)
{
    CO_t *stack = runtime.stack;
    std::uint32_t error_info = 0;
    CO_CANsetConfigurationMode(&runtime.can_interface);
    CO_CANmodule_disable(stack->CANmodule);
    if (!check_result(CO_CANinit(stack, &runtime.can_interface, 0), "CAN", 0))
        return false;

    // 控制字为零，不自动进入运行状态，由 NMT 启动命令推进实验。
    CO_ReturnError_t result = CO_CANopenInit(stack, NULL, NULL, OD, NULL, 0, first_heartbeat_ms, sdo_timeout_ms, sdo_timeout_ms, false, node_id, &error_info);
    if (!check_result(result, "NMT/SDO", error_info))
        return false;
    error_info = 0;
    result = CO_CANopenInitPDO(stack, stack->em, OD, node_id, &error_info);
    if (!check_result(result, "PDO", error_info))
        return false;
    CO_epoll_initCANopenMain(&runtime.events, stack);
    CO_NMT_initCallbackChanged(stack->NMT, state_changed);
    CO_CANsetNormalMode(stack->CANmodule);
    std::printf("NODE interface=%s node_id=%u ready\n", interface_name, static_cast<unsigned int>(node_id));
    return true;
}

CO_NMT_reset_cmd_t process_once(canopen_runtime &runtime)
{
    CO_NMT_reset_cmd_t reset = CO_RESET_NOT;
    // 单线程按上游顺序处理：收帧与 PDO、NMT/SDO/心跳、定时器收尾。
    CO_epoll_wait(&runtime.events);
    CO_epoll_processRT(&runtime.events, runtime.stack, false);
    CO_epoll_processMain(&runtime.events, runtime.stack, false, &reset);
    CO_epoll_processLast(&runtime.events);
    return reset;
}

void close_runtime(canopen_runtime &runtime)
{
    if (runtime.stack != NULL)
    {
        CO_delete(runtime.stack);
        runtime.stack = NULL;
    }
    CO_epoll_close(&runtime.events);
}
} // 协议栈运行接口所在命名空间
