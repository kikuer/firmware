#include <linux/can.h>
#include <linux/can/raw.h>
#include <net/if.h>
#include <poll.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <unistd.h>

#include <algorithm>
#include <array>
#include <cerrno>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <limits>
#include <string>

/* Temporary bus test: 7E0 heartbeat, 7E1 request, 7E2 echoed response. */
namespace
{
    using Clock = std::chrono::steady_clock;
    using Milliseconds = std::chrono::milliseconds;
    constexpr canid_t kTelemetry = 0x101;
    constexpr canid_t kRequest = 0x7e1;
    constexpr canid_t kReply = 0x7e2;

    class Socket
    {
    public:
        explicit Socket(int fd) : fd_(fd) {}
        ~Socket()
        {
            if (fd_ >= 0)
                ::close(fd_);
        }
        Socket(const Socket &) = delete; //= delete 表示禁止调用这两个函数, 避免资源重复释放
        Socket &operator=(const Socket &) = delete;
        int get() const { return fd_; }

    private:
        int fd_;
    };

    bool parse_number(const char *text, unsigned long min, unsigned long max, unsigned long &value)
    {
        if (!text || !*text || *text == '-')
            return false;
        char *end = nullptr;
        errno = 0;
        const unsigned long result = std::strtoul(text, &end, 10);
        if (errno || *end || result < min || result > max)
            return false;
        value = result;
        return true;
    }

    int error(const char *what)
    {
        std::cerr << what << ": " << std::strerror(errno) << '\n';
        return 2;
    }
} // namespace

int main(int argc, char **argv)
{
    std::string interface = "can0";
    unsigned long seconds = 30;
    unsigned long interval_ms = 1000;
    for (int i = 1; i < argc; ++i)
    {
        const std::string arg = argv[i];
        if (arg == "--help")
        {
            std::cout << "Usage: can_link_check [--interface can0] [--seconds 30] [--interval-ms 1000]\n";
            return 0;
        }
        if (i + 1 >= argc)
        {
            std::cerr << "Missing value for " << arg << '\n';
            return 2;
        }
        if (arg == "--interface")
            interface = argv[++i];
        else if (arg == "--seconds")
        {
            if (!parse_number(argv[++i], 1, 86400, seconds))
            {
                std::cerr << "Invalid duration\n";
                return 2;
            }
        }
        else if (arg == "--interval-ms")
        {
            if (!parse_number(argv[++i], 1000, 60000, interval_ms))
            {
                std::cerr << "Invalid interval (minimum 1000 ms)\n";
                return 2;
            }
        }
        else
        {
            std::cerr << "Unknown option: " << arg << '\n';
            return 2;
        }
    }
    if (interface.empty() || interface.size() >= IFNAMSIZ)
    {
        std::cerr << "Invalid CAN interface name\n";
        return 2;
    }
    Socket sock(::socket(PF_CAN, SOCK_RAW, CAN_RAW));
    if (sock.get() < 0)
        return error("socket");
    ifreq ifr{};
    std::memcpy(ifr.ifr_name, interface.c_str(), interface.size() + 1);
    if (::ioctl(sock.get(), SIOCGIFINDEX, &ifr) < 0)
        return error("CAN interface");
    can_filter filters[2] = {
        {kTelemetry, CAN_SFF_MASK | CAN_EFF_FLAG | CAN_RTR_FLAG},
        {kReply, CAN_SFF_MASK | CAN_EFF_FLAG | CAN_RTR_FLAG}};
    if (::setsockopt(sock.get(), SOL_CAN_RAW, CAN_RAW_FILTER, filters, sizeof(filters)) < 0)
        return error("setsockopt");
    sockaddr_can address{};
    address.can_family = AF_CAN;
    address.can_ifindex = ifr.ifr_ifindex;
    if (::bind(sock.get(), reinterpret_cast<sockaddr *>(&address), sizeof(address)) < 0)
        return error("bind");

    const auto start = Clock::now();
    const auto end = start + std::chrono::seconds(seconds);
    auto next_send = start;
    auto expires = end;
    bool pending = false, have_seq = false;
    std::array<std::uint8_t, 8> challenge{};
    const std::uint32_t run_id = static_cast<std::uint32_t>(
                                     std::chrono::duration_cast<Milliseconds>(start.time_since_epoch()).count()) ^
                                 static_cast<std::uint32_t>(::getpid());
    std::uint32_t probe = 0;
    std::uint64_t received = 0, sent = 0, matched = 0, timeouts = 0, gaps = 0, duplicates = 0, reordered = 0, malformed = 0;
    std::uint8_t previous_seq = 0;
    std::uint16_t last_adc = 0xffff;
    while (Clock::now() < end)
    {
        auto now = Clock::now();
        if (pending && now >= expires)
        {
            ++timeouts;
            pending = false;
        }
        if (!pending && now >= next_send && now + Milliseconds(800) <= end)
        {
            ++probe;
            for (unsigned i = 0; i < 4; ++i)
            {
                challenge[i] = static_cast<std::uint8_t>(run_id >> (8 * i));
                challenge[i + 4] = static_cast<std::uint8_t>(probe >> (8 * i));
            }
            can_frame frame{};
            frame.can_id = kRequest;
            frame.can_dlc = 8;
            std::copy(challenge.begin(), challenge.end(), frame.data);
            const ssize_t written = ::write(sock.get(), &frame, sizeof(frame));
            if (written < 0)
                return error("CAN send");
            if (written != sizeof(frame))
            {
                std::cerr << "Short CAN write\n";
                return 2;
            }
            ++sent;
            pending = true;
            expires = now + Milliseconds(800);
            next_send = now + Milliseconds(interval_ms);
        }
        auto wake = end;
        if (pending)
            wake = std::min(wake, expires);
        else if (next_send + Milliseconds(800) <= end)
            wake = std::min(wake, next_send);
        const auto wait = std::chrono::duration_cast<Milliseconds>(wake - Clock::now()).count();
        pollfd item{sock.get(), POLLIN, 0};
        int result = ::poll(&item, 1, static_cast<int>(std::max<std::int64_t>(0, wait)));
        if (result < 0)
        {
            if (errno == EINTR)
                continue;
            return error("poll");
        }
        if (!result)
            continue;
        if (!(item.revents & POLLIN))
        {
            std::cerr << "CAN socket stopped: " << item.revents << '\n';
            return 2;
        }
        can_frame frame{};
        const ssize_t n = ::read(sock.get(), &frame, sizeof(frame));
        if (n < 0)
        {
            if (errno == EINTR)
                continue;
            return error("CAN receive");
        }
        if (n != sizeof(frame) || frame.can_dlc != 8 || (frame.can_id & (CAN_EFF_FLAG | CAN_RTR_FLAG | CAN_ERR_FLAG)))
        {
            ++malformed;
            continue;
        }
        if (frame.can_id == kTelemetry)
        {
            ++received;
            last_adc = static_cast<std::uint16_t>(frame.data[2] | (frame.data[3] << 8));
            const auto seq = frame.data[7];
            if (have_seq)
            {
                const auto delta = static_cast<std::uint8_t>(seq - previous_seq);
                if (!delta)
                    ++duplicates;
                else if (delta < 128)
                    gaps += delta - 1;
                else
                    ++reordered;
            }
            previous_seq = seq;
            have_seq = true;
            if (received == 1)
                std::cout << "First telemetry: sequence=" << unsigned(seq) << " adc=" << (last_adc == 0xffff ? "invalid" : std::to_string(last_adc)) << '\n';
        }
        else if (frame.can_id == kReply && pending && std::equal(challenge.begin(), challenge.end(), frame.data))
        {
            ++matched;
            pending = false;
        }
    }
    if (pending)
        ++timeouts;
    std::cout << "Interface: " << interface << ", duration: " << seconds << " s\n"
              << "Telemetry: " << received << ", sequence gaps: " << gaps << ", duplicates: " << duplicates
              << ", reordered/reset: " << reordered << ", malformed: " << malformed << '\n'
              << "Diagnostics: sent=" << sent << ", matched=" << matched << ", timed out=" << timeouts << '\n'
              << "Last ADC: " << (last_adc == 0xffff ? "invalid" : std::to_string(last_adc)) << '\n';
    return received && sent && matched == sent && !timeouts && !gaps && !duplicates && !reordered && !malformed ? 0 : 1;
}
