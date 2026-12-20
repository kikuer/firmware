#include <linux/can.h>
#include <linux/can/raw.h>
#include <net/if.h>
#include <poll.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <unistd.h>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>

int main(int argc, char **argv)
{
    if (argc != 4)
    {
        std::cerr << "Usage: can_config can0 temperature_tenths timeout_seconds\n";
        return 2;
    }
    char *end = nullptr;
    errno = 0;
    long temperature = std::strtol(argv[2], &end, 10);
    if (errno || !*argv[2] || *end || temperature < 100 || temperature > 800)
    {
        std::cerr << "Temperature must be 100..800 tenths C\n";
        return 2;
    }
    errno = 0;
    long timeout = std::strtol(argv[3], &end, 10);
    if (errno || !*argv[3] || *end || timeout < 3 || timeout > 30)
    {
        std::cerr << "Timeout must be 3..30 seconds\n";
        return 2;
    }
    if (std::strlen(argv[1]) >= IFNAMSIZ)
    {
        std::cerr << "Invalid interface\n";
        return 2;
    }
    int fd = socket(PF_CAN, SOCK_RAW, CAN_RAW);
    if (fd < 0)
    {
        std::perror("socket");
        return 1;
    }
    ifreq req{};
    std::strcpy(req.ifr_name, argv[1]);
    can_filter filter{0x112, CAN_SFF_MASK | CAN_EFF_FLAG | CAN_RTR_FLAG};
    sockaddr_can addr{};
    addr.can_family = AF_CAN;
    if (ioctl(fd, SIOCGIFINDEX, &req) < 0 || setsockopt(fd, SOL_CAN_RAW, CAN_RAW_FILTER, &filter, sizeof filter) < 0)
    {
        std::perror("CAN setup");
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
    can_frame frame{};
    frame.can_id = 0x111;
    frame.can_dlc = 8;
    frame.data[0] = 1;
    frame.data[1] = temperature & 0xff;
    frame.data[2] = (temperature >> 8) & 0xff;
    frame.data[3] = timeout;
    std::memcpy(frame.data + 4, "CFG1", 4);
    for (int attempt = 0; attempt < 3; ++attempt)
    {
        if (write(fd, &frame, sizeof frame) != sizeof frame)
        {
            std::perror("CAN write");
            close(fd);
            return 1;
        }
        pollfd p{fd, POLLIN, 0};
        if (poll(&p, 1, 2000) <= 0)
            continue;
        can_frame reply{};
        if (read(fd, &reply, sizeof reply) != sizeof reply || reply.can_id != 0x112 || reply.can_dlc != 8 || reply.data[0] != 1)
            continue;
        unsigned applied = reply.data[2] | (unsigned(reply.data[3]) << 8);
        if (reply.data[1] != 0)
        {
            std::cerr << "Device rejected configuration, status=" << unsigned(reply.data[1]) << '\n';
            close(fd);
            return 1;
        }
        if (applied != unsigned(temperature) || reply.data[4] != unsigned(timeout))
            continue;
        std::cout << "Saved temperature_tenths=" << applied << " timeout_seconds=" << unsigned(reply.data[4]) << '\n';
        close(fd);
        return 0;
    }
    std::cerr << "No matching configuration response; check device state before retrying.\n";
    close(fd);
    return 1;
}
