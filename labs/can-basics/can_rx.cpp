#include "can_common.h"

#include <unistd.h>
#include <cstdio>

using namespace can_demo;

int main()
{
    initialize_demo();
    const int socket_fd = open_can(receive_id, receive_mask);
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
        if (frame.can_id == request_id || frame.can_id == reply_id)
            print_sample(frame);
    }
    close(socket_fd);
    return running ? exit_code : 130;
}
