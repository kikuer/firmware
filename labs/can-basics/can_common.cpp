#include "can_common.h"

#include <linux/can/raw.h>
#include <net/if.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>

#include <cerrno>
#include <chrono>
#include <cstdio>

namespace can_demo
{
volatile std::sig_atomic_t running = 1;

namespace
{
void stop_running(int)
{
    running = 0;
}
} // 匿名命名空间

void initialize_demo()
{
    running = 1;
    std::signal(SIGINT, stop_running);
    std::signal(SIGTERM, stop_running);
    std::setvbuf(stdout, NULL, _IOLBF, 0);
}

int open_can(canid_t filter_id, canid_t filter_mask)
{
    const unsigned int interface_index = if_nametoindex(interface_name);
    if (interface_index == 0)
        return -1;
    const int socket_fd = socket(PF_CAN, SOCK_RAW | SOCK_NONBLOCK | SOCK_CLOEXEC, CAN_RAW);
    if (socket_fd < 0)
        return -1;

    // 格式位也参与比较，排除扩展帧和远程帧。
    can_filter filter = {};
    filter.can_id = filter_id;
    filter.can_mask = filter_mask | CAN_EFF_FLAG | CAN_RTR_FLAG;
    sockaddr_can address = {};
    address.can_family = AF_CAN;
    address.can_ifindex = static_cast<int>(interface_index);
    if (setsockopt(socket_fd, SOL_CAN_RAW, CAN_RAW_FILTER, &filter, sizeof(filter)) < 0 ||
        bind(socket_fd, reinterpret_cast<sockaddr *>(&address), sizeof(address)) < 0)
    {
        const int saved_errno = errno;
        close(socket_fd);
        errno = saved_errno;
        return -1;
    }
    return socket_fd;
}

void print_frame(const char *direction, const can_frame &frame)
{
    std::printf("%s %03X [%u]", direction, frame.can_id & CAN_SFF_MASK, static_cast<unsigned int>(frame.can_dlc));
    for (unsigned int index = 0; index < frame.can_dlc; ++index)
        std::printf(" %02X", static_cast<unsigned int>(frame.data[index]));
    std::putchar('\n');
}

void print_sample(const can_frame &frame)
{
    if (frame.can_dlc != 8 || frame.data[0] != protocol_version)
        return;
    // 先按小端拼接，再将 16 位二进制补码转换为有符号数。
    int temperature = frame.data[2] | (static_cast<int>(frame.data[3]) << 8);
    if (temperature >= 32768)
        temperature -= 65536;
    const unsigned int adc = frame.data[4] | (static_cast<unsigned int>(frame.data[5]) << 8);
    const unsigned int request_number = frame.data[6] | (static_cast<unsigned int>(frame.data[7]) << 8);
    std::printf("DATA version=%u seq=%u temperature=%.1f adc=%u request_no=%u\n", static_cast<unsigned int>(frame.data[0]), static_cast<unsigned int>(frame.data[1]), temperature / 10.0, adc, request_number);
}

bool send_frame(int socket_fd, const can_frame &frame)
{
    ssize_t sent_size = 0;
    do
    {
        sent_size = write(socket_fd, &frame, sizeof(frame));
    } while (sent_size < 0 && errno == EINTR && running);
    if (sent_size != static_cast<ssize_t>(sizeof(frame)))
    {
        if (sent_size >= 0)
            errno = EIO;
        if (running)
            std::perror("CAN write failed");
        return false;
    }
    print_frame("TX", frame);
    return true;
}

int receive_frame(int socket_fd, can_frame &frame, int timeout_ms)
{
    pollfd event = {};
    event.fd = socket_fd;
    event.events = POLLIN;
    const int result = poll(&event, 1, timeout_ms);
    if (result < 0)
    {
        if (errno == EINTR)
            return running ? 0 : -1;
        std::perror("CAN poll failed");
        return -1;
    }
    if (result == 0)
        return 0;
    if ((event.revents & (POLLERR | POLLHUP | POLLNVAL)) != 0)
    {
        std::fprintf(stderr, "CAN interface unavailable, poll_events=0x%X\n", event.revents);
        return -1;
    }
    const ssize_t received_size = read(socket_fd, &frame, sizeof(frame));
    if (received_size < 0 && (errno == EAGAIN || errno == EINTR))
        return 0;
    if (received_size != static_cast<ssize_t>(sizeof(frame)))
    {
        std::fprintf(stderr, "Invalid CAN read, bytes=%ld\n", static_cast<long>(received_size));
        return -1;
    }
    if (frame.can_dlc > CAN_MAX_DLEN || (frame.can_id & (CAN_EFF_FLAG | CAN_RTR_FLAG | CAN_ERR_FLAG)) != 0)
    {
        std::fprintf(stderr, "Unsupported CAN frame\n");
        return -1;
    }
    return 1;
}

void wait_interval(int duration_ms)
{
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(duration_ms);
    while (running)
    {
        const auto remaining = std::chrono::duration_cast<std::chrono::milliseconds>(deadline - std::chrono::steady_clock::now()).count();
        if (remaining <= 0)
            return;
        poll(NULL, 0, static_cast<int>(remaining));
    }
}

can_frame make_request(unsigned int request_number)
{
    can_frame frame = {};
    frame.can_id = request_id;
    frame.can_dlc = 8;
    frame.data[0] = protocol_version;
    frame.data[1] = static_cast<unsigned char>(request_number & 0xFF);
    frame.data[2] = 0xEB;
    frame.data[5] = 0x08;
    frame.data[6] = static_cast<unsigned char>(request_number & 0xFF);
    frame.data[7] = static_cast<unsigned char>((request_number >> 8) & 0xFF);
    return frame;
}
} // 公共函数所在命名空间
