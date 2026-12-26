#include "can_common.h"

#include <unistd.h>
#include <cstdio>

using namespace can_demo;

int main()
{
    initialize_demo();
    const int socket_fd = open_can(request_id, CAN_SFF_MASK);
    if (socket_fd < 0)
    {
        std::perror("CAN open failed");
        return 1;
    }

    int exit_code = 0;
    while (running)
    {
        can_frame frame = {};
        const int result = receive_frame(socket_fd, frame, 200);
        if (result < 0)
        {
            exit_code = 1;
            break;
        }
        if (result == 0)
            continue;
        print_frame("RX", frame);

        // 先检查业务格式，再把请求载荷原样作为应答返回。
        if (frame.can_dlc != 8 || frame.data[0] != protocol_version)
        {
            std::fprintf(stderr, "Request rejected: expected DLC=8 and version=%u\n", static_cast<unsigned int>(protocol_version));
            continue;
        }
        print_sample(frame);
        frame.can_id = reply_id;
        if (!send_frame(socket_fd, frame))
        {
            exit_code = 1;
            break;
        }
    }
    close(socket_fd);
    return running ? exit_code : 130;
}
