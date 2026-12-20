#include <linux/can.h>
#include <linux/can/raw.h>
#include <net/if.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <unistd.h>
#include <chrono>
#include <thread>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>

int main(int argc, char **argv)
{
    if (argc != 4 && argc != 5)
    {
        std::cerr << "Usage: can_stress can0 frames_per_second seconds [--diagnostic-requests]\n";
        return 2;
    }
    bool diagnostic = argc == 5;
    if (diagnostic && std::strcmp(argv[4], "--diagnostic-requests") != 0) return 2;
    char *end = nullptr;
    errno = 0;
    long rate = std::strtol(argv[2], &end, 10);
    if (errno || !*argv[2] || *end || rate < 1 || rate > 1000)
        return 2;
    errno = 0;
    long seconds = std::strtol(argv[3], &end, 10);
    if (errno || !*argv[3] || *end || seconds < 1 || seconds > 60 || std::strlen(argv[1]) >= IFNAMSIZ)
        return 2;
    if (diagnostic && (rate > 400 || seconds > 5)) {
        std::cerr << "Diagnostic flood limited to 400 fps for 5 seconds; isolated test bus only.\n";
        return 2;
    }
    int fd = socket(PF_CAN, SOCK_RAW | SOCK_NONBLOCK, CAN_RAW);
    if (fd < 0)
    {
        std::perror("socket");
        return 1;
    }
    ifreq req{};
    std::strcpy(req.ifr_name, argv[1]);
    sockaddr_can addr{};
    addr.can_family = AF_CAN;
    if (ioctl(fd, SIOCGIFINDEX, &req) < 0)
    {
        std::perror("interface");
        close(fd);
        return 1;
    }
    addr.can_ifindex = req.ifr_ifindex;
    if (bind(fd, reinterpret_cast<sockaddr *>(&addr), sizeof addr) < 0)
    {
        std::perror("bind");
        close(fd);
        return 1;
    }
    using clock = std::chrono::steady_clock;
    const auto start = clock::now();
    const auto end_time = start + std::chrono::seconds(seconds);
    const auto interval = std::chrono::nanoseconds(1000000000LL / rate);
    auto next = start;
    unsigned long attempts = 0, queued = 0, errors = 0;
    while (clock::now() < end_time)
    {
        std::this_thread::sleep_until(next);
        auto now = clock::now();
        if (now >= end_time)
            break;
        if (now - next > interval)
            next = now; /* No catch-up burst after scheduling delay. */
        can_frame frame{};
        frame.can_id = diagnostic ? 0x7e1 : 0x6a0;
        frame.can_dlc = 8;
        for (unsigned i = 0; i < 4; ++i)
            frame.data[i] = (attempts >> (8u * i)) & 0xffu;
        ++attempts;
        if (write(fd, &frame, sizeof frame) == sizeof frame)
            ++queued;
        else
            ++errors;
        next += interval;
    }
    auto elapsed_ms = std::chrono::duration_cast<std::chrono::milliseconds>(clock::now() - start).count();
    std::cout << "elapsed_ms=" << elapsed_ms << " attempts=" << attempts << " queued=" << queued << " send_errors=" << errors << '\n';
    close(fd);
    return errors ? 1 : 0;
}
