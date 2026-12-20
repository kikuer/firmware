#include <linux/can.h>
#include <linux/can/raw.h>
#include <net/if.h>
#include <poll.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <unistd.h>
#include <algorithm>
#include <cerrno>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <vector>
#include <thread>

static uint32_t crc32(const std::vector<uint8_t> &bytes)
{
    uint32_t c = 0xffffffffu;
    for (uint8_t b : bytes)
    {
        c ^= b;
        for (int i = 0; i != 8; ++i)
            c = (c >> 1) ^ (0xedb88320u & (0u - (c & 1u)));
    }
    return c ^ 0xffffffffu;
}
static uint32_t le32(const uint8_t *p)
{
    return uint32_t(p[0]) | (uint32_t(p[1]) << 8) | (uint32_t(p[2]) << 16) | (uint32_t(p[3]) << 24);
}
static void put32(uint8_t *p, uint32_t v)
{
    p[0] = uint8_t(v);
    p[1] = uint8_t(v >> 8);
    p[2] = uint8_t(v >> 16);
    p[3] = uint8_t(v >> 24);
}
static bool send_frame(int fd, canid_t id, const uint8_t *data)
{
    can_frame frame{};
    frame.can_id = id;
    frame.can_dlc = 8;
    std::memcpy(frame.data, data, 8);
    return write(fd, &frame, sizeof frame) == sizeof frame;
}
static bool wait_ack(int fd, uint8_t cmd, uint32_t offset, int timeout_ms, bool &rejected)
{
    const auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeout_ms);
    while (std::chrono::steady_clock::now() < end)
    {
        auto left = std::chrono::duration_cast<std::chrono::milliseconds>(end - std::chrono::steady_clock::now()).count();
        pollfd p{fd, POLLIN, 0};
        int ready = poll(&p, 1, int(std::max<int64_t>(1, left)));
        if (ready < 0 && errno == EINTR)
            continue;
        if (ready <= 0)
            break;
        can_frame frame{};
        if (read(fd, &frame, sizeof frame) != sizeof frame)
            continue;
        if (frame.can_id != 0x7e5 || frame.can_dlc != 8 || frame.data[0] != cmd)
            continue;
        uint32_t got = uint32_t(frame.data[2]) | (uint32_t(frame.data[3]) << 8) | (uint32_t(frame.data[4]) << 16);
        if (got != offset)
            continue;
        rejected = frame.data[1] != 0;
        return !rejected;
    }
    return false;
}
static bool exchange(int fd, const uint8_t *msg, uint32_t offset, int timeout_ms, int retries)
{
    for (int attempt = 0; attempt < retries; ++attempt)
    {
        if (!send_frame(fd, 0x7e4, msg))
        {
            if (errno == ENOBUFS || errno == EAGAIN || errno == ENETDOWN) {
                std::this_thread::sleep_for(std::chrono::milliseconds(250));
                continue;
            }
            std::perror("CAN send");
            return false;
        }
        bool rejected = false;
        if (wait_ack(fd, msg[0], offset, timeout_ms, rejected))
            return true;
        if (rejected)
        {
            std::cerr << "设备拒绝命令 " << unsigned(msg[0]) << "，偏移 " << offset << '\n';
            return false;
        }
    }
    std::cerr << "等待设备确认超时，命令 " << unsigned(msg[0]) << "，偏移 " << offset << '\n';
    return false;
}

int main(int argc, char **argv)
{
    if (argc != 3)
    {
        std::cerr << "用法: can_firmware_update can0 industrial_device.bin\n";
        return 2;
    }
    std::ifstream input(argv[2], std::ios::binary);
    if (!input)
    {
        std::cerr << "无法打开固件文件\n";
        return 2;
    }
    std::vector<uint8_t> image((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());
    if (input.bad() || image.size() < 8 || image.size() > 0x60000u)
    {
        std::cerr << "固件文件大小无效\n";
        return 2;
    }
    uint32_t stack = le32(image.data()), entry = le32(image.data() + 4), code = entry & ~1u;
    if ((stack & 7u) || stack <= 0x20000000u || stack > 0x20020000u || !(entry & 1u) ||
        code < 0x08020000u || code - 0x08020000u >= image.size())
    {
        std::cerr << "固件地址不匹配：需要为 0x08020000 链接的应用镜像\n";
        return 2;
    }
    int fd = socket(PF_CAN, SOCK_RAW, CAN_RAW);
    if (fd < 0)
    {
        std::perror("socket");
        return 1;
    }
    ifreq req{};
    if (std::strlen(argv[1]) >= IFNAMSIZ)
    {
        std::cerr << "接口名称过长\n";
        close(fd);
        return 2;
    }
    std::strcpy(req.ifr_name, argv[1]);
    if (ioctl(fd, SIOCGIFINDEX, &req) < 0)
    {
        std::perror("CAN interface");
        close(fd);
        return 1;
    }
    can_filter filters[] = {{0x7e5, CAN_SFF_MASK | CAN_EFF_FLAG | CAN_RTR_FLAG},
                            {0x114, CAN_SFF_MASK | CAN_EFF_FLAG | CAN_RTR_FLAG}};
    if (setsockopt(fd, SOL_CAN_RAW, CAN_RAW_FILTER, filters, sizeof filters) < 0)
    {
        std::perror("CAN filter");
        close(fd);
        return 1;
    }
    sockaddr_can address{};
    address.can_family = AF_CAN;
    address.can_ifindex = req.ifr_ifindex;
    if (bind(fd, reinterpret_cast<sockaddr *>(&address), sizeof address) < 0)
    {
        std::perror("CAN bind");
        close(fd);
        return 1;
    }
    const uint8_t enter[8] = {'B', 'O', 'O', 'T', 'U', 'P', 'D', '1'};
    if (!send_frame(fd, 0x7e3, enter))
    {
        std::perror("CAN reset request");
        close(fd);
        return 1;
    }
    uint8_t msg[8]{};
    msg[0] = 1;
    put32(msg + 1, uint32_t(image.size()));
    if (!exchange(fd, msg, 0, 1000, 15))
    {
        close(fd);
        return 1;
    }
    std::memset(msg, 0, sizeof msg);
    msg[0] = 2;
    put32(msg + 1, crc32(image));
    if (!exchange(fd, msg, 0, 15000, 3))
    {
        close(fd);
        return 1;
    }
    std::cout << "正在传输 " << image.size() << " 字节..." << std::endl;
    for (uint32_t offset = 0; offset < image.size(); offset += 4)
    {
        std::memset(msg, 0xff, sizeof msg);
        msg[0] = 3;
        msg[1] = uint8_t(offset);
        msg[2] = uint8_t(offset >> 8);
        msg[3] = uint8_t(offset >> 16);
        std::memcpy(msg + 4, image.data() + offset, std::min<size_t>(4, image.size() - offset));
        if (!exchange(fd, msg, offset, 500, 5))
        {
            close(fd);
            return 1;
        }
        if ((offset & 0x3fffu) == 0)
            std::cout << "\r" << (offset * 100u / image.size()) << "%" << std::flush;
    }
    std::memset(msg, 0, sizeof msg);
    msg[0] = 4;
    if (!exchange(fd, msg, 0, 1500, 5))
    {
        close(fd);
        return 1;
    }
    std::cout << "\r传输和暂存区校验完成，等待设备安装并核对镜像..." << std::endl;
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(90);
    /* The target cannot ACK CAN frames during single-bank Flash erases. */
    auto next_query = std::chrono::steady_clock::now() + std::chrono::seconds(15);
    const uint8_t query[8] = {'I','M','G','S','T','A','T','1'};
    while (std::chrono::steady_clock::now() < deadline)
    {
        if (std::chrono::steady_clock::now() >= next_query) {
            if (!send_frame(fd, 0x113, query) && errno != ENOBUFS && errno != EAGAIN && errno != ENETDOWN) {
                std::perror("image status request"); close(fd); return 1;
            }
            next_query = std::chrono::steady_clock::now() + std::chrono::seconds(2);
        }
        pollfd p{fd, POLLIN, 0};
        if (poll(&p, 1, 200) <= 0)
            continue;
        can_frame frame{};
        if (read(fd, &frame, sizeof frame) == sizeof frame && frame.can_id == 0x114 && frame.can_dlc == 8 &&
            le32(frame.data) == crc32(image) && le32(frame.data + 4) == image.size())
        {
            std::cout << "设备报告的已安装镜像长度和 CRC 与本次固件一致。\n";
            close(fd);
            return 0;
        }
    }
    std::cerr << "未收到匹配的镜像状态；暂存区已提交，请检查设备状态或使用 SWD 确认。\n";
    close(fd);
    return 1;
}
