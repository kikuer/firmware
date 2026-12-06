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
#include <csignal>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <string>

namespace {
using Clock = std::chrono::steady_clock;
using Ms = std::chrono::milliseconds;
volatile std::sig_atomic_t running = 1;
void stop(int) { running = 0; }

bool number(const char* text, unsigned long max, unsigned long& result)
{
    if (!text || !*text || *text == '-') return false;
    char* end = nullptr;
    errno = 0;
    auto value = std::strtoul(text, &end, 10);
    if (errno || *end || value > max) return false;
    result = value;
    return true;
}

int open_can(const std::string& name)
{
    int fd = ::socket(PF_CAN, SOCK_RAW | SOCK_NONBLOCK, CAN_RAW);
    if (fd < 0) return -1;
    ifreq request{};
    std::memcpy(request.ifr_name, name.c_str(), name.size() + 1);
    can_filter filters[] = {
        {0x101, CAN_SFF_MASK | CAN_EFF_FLAG | CAN_RTR_FLAG},
        {0x102, CAN_SFF_MASK | CAN_EFF_FLAG | CAN_RTR_FLAG},
        {0x7e2, CAN_SFF_MASK | CAN_EFF_FLAG | CAN_RTR_FLAG}
    };
    sockaddr_can address{};
    address.can_family = AF_CAN;
    if (::ioctl(fd, SIOCGIFINDEX, &request) == 0 &&
        ::setsockopt(fd, SOL_CAN_RAW, CAN_RAW_FILTER, filters, sizeof(filters)) == 0) {
        address.can_ifindex = request.ifr_ifindex;
        if (::bind(fd, reinterpret_cast<sockaddr*>(&address), sizeof(address)) == 0) return fd;
    }
    int saved = errno;
    ::close(fd);
    errno = saved;
    return -1;
}

std::string tenths(int value)
{
    const bool negative = value < 0;
    if (negative) value = -value;
    return (negative ? "-" : "") + std::to_string(value / 10) + "." + std::to_string(value % 10);
}
} // namespace

int main(int argc, char** argv)
{
    std::string interface = "can0";
    unsigned long duration = 0, report_seconds = 60;
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--help") {
            std::cout << "Usage: can_watch [--interface can0] [--seconds 0] [--report-seconds 60]\n"
                         "--seconds 0 runs until Ctrl+C; CAN bitrate and restart-ms must already be configured.\n";
            return 0;
        }
        if (i + 1 >= argc) { std::cerr << "Missing value: " << arg << '\n'; return 2; }
        if (arg == "--interface") interface = argv[++i];
        else if (arg == "--seconds") {
            if (!number(argv[++i], 604800, duration)) { std::cerr << "Invalid duration\n"; return 2; }
        } else if (arg == "--report-seconds") {
            if (!number(argv[++i], 86400, report_seconds) || !report_seconds) { std::cerr << "Invalid report interval\n"; return 2; }
        } else { std::cerr << "Unknown option: " << arg << '\n'; return 2; }
    }
    if (interface.empty() || interface.size() >= IFNAMSIZ) { std::cerr << "Invalid interface\n"; return 2; }
    std::signal(SIGINT, stop);
    std::signal(SIGTERM, stop);
    std::cout.setf(std::ios::unitbuf);
    const auto start = Clock::now();
    const auto end = start + std::chrono::seconds(duration);
    auto retry_at = start, next_ping = start, next_report = start + std::chrono::seconds(report_seconds);
    auto last_telemetry = start, last_reply = start, last_humidity = start, expires = start;
    bool have_telemetry = false, have_reply = false, pending = false, online = false, announced = false, have_seq = false;
    int fd = -1;
    std::array<std::uint8_t, 8> challenge{};
    const std::uint32_t run_id = static_cast<std::uint32_t>(
        std::chrono::duration_cast<Ms>(start.time_since_epoch()).count()) ^ static_cast<std::uint32_t>(::getpid());
    std::uint32_t probe = 0;
    std::uint64_t telemetry = 0, sent = 0, replies = 0, missed = 0, send_errors = 0, disconnects = 0, recoveries = 0;
    std::uint64_t gaps = 0, duplicates = 0, reordered = 0;
    std::uint8_t previous_seq = 0;
    std::uint16_t adc = 0xffff;
    std::uint16_t humidity = 0xffff, temperature_raw = 0x8000;
    bool have_humidity = false;
    auto log_state = [&](bool is_online, const char* why) {
        if (!announced || online != is_online) {
            if (announced && online && !is_online) ++disconnects;
            if (announced && !online && is_online) ++recoveries;
            if (!is_online) have_seq = false;
            online = is_online;
            announced = true;
            std::cout << (is_online ? "ONLINE" : "OFFLINE") << ": " << why << '\n';
        }
    };
    auto close_can = [&](const char* why) {
        if (fd >= 0) { ::close(fd); fd = -1; }
        if (pending) { ++missed; pending = false; }
        have_telemetry = false;
        have_reply = false;
        have_humidity = false;
        retry_at = Clock::now() + std::chrono::seconds(1);
        log_state(false, why);
    };
    auto summary = [&]() {
        std::cout << "SUMMARY state=" << (online ? "online" : "offline") << " telemetry=" << telemetry
                  << " sent=" << sent << " replies=" << replies << " timeouts=" << missed
                  << " send_errors=" << send_errors << " disconnects=" << disconnects
                  << " recoveries=" << recoveries << " seq_gaps=" << gaps
                  << " duplicates=" << duplicates << " reordered=" << reordered << " adc="
                  << (!online || adc == 0xffff ? "invalid" : std::to_string(adc))
                  << " temperature_c=";
        if (!online || temperature_raw == 0x8000) std::cout << "invalid";
        else std::cout << tenths(temperature_raw < 0x8000 ? temperature_raw : static_cast<int>(temperature_raw) - 65536);
        std::cout << " humidity_percent=";
        if (!online || !have_humidity || humidity == 0xffff ||
            Clock::now() - last_humidity >= std::chrono::seconds(6)) std::cout << "invalid";
        else std::cout << tenths(humidity);
        std::cout << '\n';
    };
    std::cout << "Monitoring " << interface << "; telemetry and diagnostic timeout 3 s\n";
    while (running && (!duration || Clock::now() < end)) {
        auto now = Clock::now();
        if (fd < 0 && now >= retry_at) {
            fd = open_can(interface);
            if (fd < 0) close_can("interface unavailable; retrying");
            else next_ping = now;
        }
        if (pending && now >= expires) { ++missed; pending = false; }
        if (fd >= 0 && !pending && now >= next_ping) {
            ++probe;
            for (unsigned i = 0; i < 4; ++i) {
                challenge[i] = static_cast<std::uint8_t>(run_id >> (8U * i));
                challenge[i + 4] = static_cast<std::uint8_t>(probe >> (8U * i));
            }
            can_frame frame{};
            frame.can_id = 0x7e1;
            frame.can_dlc = 8;
            std::copy(challenge.begin(), challenge.end(), frame.data);
            const auto written = ::write(fd, &frame, sizeof(frame));
            next_ping = now + std::chrono::seconds(1);
            if (written == sizeof(frame)) { ++sent; pending = true; expires = now + Ms(800); }
            else {
                ++send_errors;
                if (written < 0 && (errno == ENETDOWN || errno == ENODEV || errno == ENXIO)) close_can("interface down; retrying");
            }
        }
        if (fd >= 0) {
            pollfd item{fd, POLLIN, 0};
            int ready = ::poll(&item, 1, 100);
            if (ready < 0 && errno != EINTR) close_can("socket error; retrying");
            else if (ready > 0 && (item.revents & (POLLERR | POLLHUP | POLLNVAL))) close_can("socket disconnected; retrying");
            else if (ready > 0 && (item.revents & POLLIN)) {
                can_frame frame{};
                auto n = ::read(fd, &frame, sizeof(frame));
                if (n < 0 && errno != EAGAIN && errno != EINTR) close_can("receive error; retrying");
                else if (n == sizeof(frame) && frame.can_dlc == 8 &&
                         !(frame.can_id & (CAN_EFF_FLAG | CAN_RTR_FLAG | CAN_ERR_FLAG))) {
                    if (frame.can_id == 0x101) {
                        ++telemetry;
                        const auto seq = frame.data[7];
                        if (have_seq) {
                            const auto delta = static_cast<std::uint8_t>(seq - previous_seq);
                            if (!delta) ++duplicates;
                            else if (delta < 128U) gaps += delta - 1U;
                            else ++reordered;
                        }
                        previous_seq = seq;
                        have_seq = true;
                        adc = static_cast<std::uint16_t>(frame.data[2] | (frame.data[3] << 8));
                        temperature_raw = static_cast<std::uint16_t>(frame.data[0] | (frame.data[1] << 8));
                        last_telemetry = Clock::now();
                        have_telemetry = true;
                    } else if (frame.can_id == 0x102) {
                        humidity = static_cast<std::uint16_t>(frame.data[0] | (frame.data[1] << 8));
                        last_humidity = Clock::now();
                        have_humidity = true;
                    } else if (frame.can_id == 0x7e2 && pending && std::equal(challenge.begin(), challenge.end(), frame.data)) {
                        ++replies;
                        pending = false;
                        last_reply = Clock::now();
                        have_reply = true;
                    }
                }
            }
        } else {
            ::poll(nullptr, 0, 100);
        }
        now = Clock::now();
        const bool healthy = fd >= 0 && have_telemetry && have_reply &&
            now - last_telemetry < std::chrono::seconds(3) && now - last_reply < std::chrono::seconds(3);
        if (healthy) log_state(true, "telemetry and diagnostic replies received");
        else if (announced || now - start >= std::chrono::seconds(3)) log_state(false, "telemetry or diagnostic reply timed out");
        if (now >= next_report) { summary(); next_report = now + std::chrono::seconds(report_seconds); }
    }
    if (fd >= 0) ::close(fd);
    summary();
    return online && telemetry && replies ? 0 : 1;
}
