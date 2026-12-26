#include "can_common.h"

#include <linux/can/raw.h>
#include <sys/socket.h>
#include <unistd.h>
#include <cstdio>
#include <cstring>

using namespace can_demo;

int main()
{
    initialize_demo();
    const int socket_fd = open_can(0, 0);
    if (socket_fd < 0)
    {
        std::perror("CAN open failed");
        return 1;
    }
    // 发送端不读取数据，取消当前 socket 的接收订阅。
    if (setsockopt(socket_fd, SOL_CAN_RAW, CAN_RAW_FILTER, NULL, 0) < 0)
    {
        std::perror("CAN filter setup failed");
        close(socket_fd);
        return 1;
    }

    can_frame frame = {};
    frame.can_id = transmit_id;
    frame.can_dlc = transmit_length;
    std::memcpy(frame.data, transmit_data, transmit_length);
    int exit_code = 0;
    for (unsigned int index = 0; index < transmit_count && running; ++index)
    {
        if (!send_frame(socket_fd, frame))
        {
            exit_code = 1;
            break;
        }
        if (index + 1 < transmit_count)
            wait_interval(interval_ms);
    }
    close(socket_fd);
    return running ? exit_code : 130;
}
