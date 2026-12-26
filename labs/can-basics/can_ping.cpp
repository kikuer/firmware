#include "can_common.h"

#include <unistd.h>
#include <chrono>
#include <cstdio>
#include <cstring>

using namespace can_demo;

int main()
{
    initialize_demo();
    const int socket_fd = open_can(reply_id, CAN_SFF_MASK);
    if (socket_fd < 0)
    {
        std::perror("CAN open failed");
        return 1;
    }

    unsigned int matched_count = 0;
    int exit_code = 0;
    for (unsigned int index = 0; index < request_count && running; ++index)
    {
        const can_frame request = make_request(index);
        if (!send_frame(socket_fd, request))
        {
            exit_code = 1;
            break;
        }

        // 整次应答等待共用一个截止时间，无关帧不能延长等待。
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(reply_timeout_ms);
        bool matched = false;
        while (running && !matched)
        {
            const auto remaining = std::chrono::duration_cast<std::chrono::milliseconds>(deadline - std::chrono::steady_clock::now()).count();
            if (remaining <= 0)
                break;
            can_frame reply = {};
            const int result = receive_frame(socket_fd, reply, static_cast<int>(remaining));
            if (result < 0)
            {
                exit_code = 1;
                break;
            }
            if (result == 1)
            {
                print_frame("RX", reply);
                matched = reply.can_id == reply_id && reply.can_dlc == request.can_dlc &&
                    std::memcmp(reply.data, request.data, request.can_dlc) == 0;
            }
        }
        if (exit_code != 0)
            break;
        if (matched)
            ++matched_count;
        else if (running)
            std::fprintf(stderr, "Reply timeout, request=%u\n", index);
        if (index + 1 < request_count && running)
            wait_interval(interval_ms);
    }
    close(socket_fd);
    std::printf("SUMMARY expected=%u matched=%u\n", request_count, matched_count);
    if (!running)
        return 130;
    if (exit_code != 0 || matched_count != request_count)
        return 1;
    return 0;
}
