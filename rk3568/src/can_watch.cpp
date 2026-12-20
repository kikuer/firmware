#include <linux/can.h>
#include <linux/can/raw.h>
#include <linux/can/error.h>
#include <net/if.h>
#include <poll.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <unistd.h>
#include <sys/resource.h>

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
#include <fstream>
#include <sstream>
#include <iomanip>
#include <ctime>
#include "sequence_tracker.h"

namespace
{
    using Clock = std::chrono::steady_clock;
    using Ms = std::chrono::milliseconds;
    volatile std::sig_atomic_t running = 1;
    void stop(int) { running = 0; }

    bool number(const char *text, unsigned long max, unsigned long &result)
    {
        if (!text || !*text || *text == '-')
            return false;
        char *end = nullptr;
        errno = 0;
        auto value = std::strtoul(text, &end, 10);
        if (errno || *end || value > max)
            return false;
        result = value;
        return true;
    }

    int open_can(const std::string &name)
    {
        int fd = ::socket(PF_CAN, SOCK_RAW | SOCK_NONBLOCK, CAN_RAW);
        if (fd < 0)
            return -1;
        ifreq request{};
        std::memcpy(request.ifr_name, name.c_str(), name.size() + 1);
        can_filter filters[] = {
            {0x101, CAN_SFF_MASK | CAN_EFF_FLAG | CAN_RTR_FLAG},
            {0x102, CAN_SFF_MASK | CAN_EFF_FLAG | CAN_RTR_FLAG},
            {0x103, CAN_SFF_MASK | CAN_EFF_FLAG | CAN_RTR_FLAG},
            {0x104, CAN_SFF_MASK | CAN_EFF_FLAG | CAN_RTR_FLAG},
            {0x105, CAN_SFF_MASK | CAN_EFF_FLAG | CAN_RTR_FLAG},
            {0x106, CAN_SFF_MASK | CAN_EFF_FLAG | CAN_RTR_FLAG},
            {0x7e2, CAN_SFF_MASK | CAN_EFF_FLAG | CAN_RTR_FLAG}};
        sockaddr_can address{};
        address.can_family = AF_CAN;
        can_err_mask_t error_mask = CAN_ERR_BUSOFF | CAN_ERR_RESTARTED | CAN_ERR_CRTL | CAN_ERR_ACK;
        if (::ioctl(fd, SIOCGIFINDEX, &request) == 0 &&
            ::setsockopt(fd, SOL_CAN_RAW, CAN_RAW_FILTER, filters, sizeof(filters)) == 0 &&
            ::setsockopt(fd, SOL_CAN_RAW, CAN_RAW_ERR_FILTER, &error_mask, sizeof(error_mask)) == 0)
        {
            address.can_ifindex = request.ifr_ifindex;
            if (::bind(fd, reinterpret_cast<sockaddr *>(&address), sizeof(address)) == 0)
                return fd;
        }
        int saved = errno;
        ::close(fd);
        errno = saved;
        return -1;
    }

    std::string tenths(int value)
    {
        const bool negative = value < 0;
        if (negative)
            value = -value;
        return (negative ? "-" : "") + std::to_string(value / 10) + "." + std::to_string(value % 10);
    }
    std::string timestamp()
    {
        std::time_t now = std::time(nullptr);
        std::tm utc{};
        gmtime_r(&now, &utc);
        std::ostringstream out;
        out << std::put_time(&utc, "%Y-%m-%dT%H:%M:%SZ");
        return out.str();
    }
    unsigned long rss_kib()
    {
        std::ifstream input("/proc/self/status");
        std::string line;
        while (std::getline(input, line))
        {
            if (line.compare(0, 6, "VmRSS:") == 0)
            {
                std::istringstream value(line.substr(6));
                unsigned long result = 0;
                value >> result;
                return result;
            }
        }
        return 0;
    }
} // namespace

int main(int argc, char **argv)
{
    std::string interface = "can0";
    unsigned long duration = 0, report_seconds = 60;
    for (int i = 1; i < argc; ++i)
    {
        const std::string arg = argv[i];
        if (arg == "--help")
        {
            std::cout << "Usage: can_watch [--interface can0] [--seconds 0] [--report-seconds 60]\n"
                         "--seconds 0 runs until Ctrl+C; CAN bitrate and restart-ms must already be configured.\n";
            return 0;
        }
        if (i + 1 >= argc)
        {
            std::cerr << "Missing value: " << arg << '\n';
            return 2;
        }
        if (arg == "--interface")
            interface = argv[++i];
        else if (arg == "--seconds")
        {
            if (!number(argv[++i], 604800, duration))
            {
                std::cerr << "Invalid duration\n";
                return 2;
            }
        }
        else if (arg == "--report-seconds")
        {
            if (!number(argv[++i], 86400, report_seconds) || !report_seconds)
            {
                std::cerr << "Invalid report interval\n";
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
        std::cerr << "Invalid interface\n";
        return 2;
    }
    std::signal(SIGINT, stop);
    std::signal(SIGTERM, stop);
    std::cout.setf(std::ios::unitbuf);
    const auto start = Clock::now();
    const auto end = start + std::chrono::seconds(duration);
    auto retry_at = start, next_ping = start, next_heartbeat = start, next_report = start + std::chrono::seconds(report_seconds);
    auto last_telemetry = start, last_reply = start, last_humidity = start, last_resource = start, last_can_diag = start, expires = start;
    bool have_telemetry = false, have_reply = false, pending = false, online = false, announced = false;
    int fd = -1;
    std::array<std::uint8_t, 8> challenge{};
    const std::uint32_t run_id = static_cast<std::uint32_t>(
                                     std::chrono::duration_cast<Ms>(start.time_since_epoch()).count()) ^
                                 static_cast<std::uint32_t>(::getpid());
    std::uint32_t probe = 0;
    std::uint64_t telemetry = 0, sent = 0, replies = 0, missed = 0, send_errors = 0, disconnects = 0, recoveries = 0;
    SequenceTracker sequence;
    std::uint64_t heartbeats = 0, heartbeat_errors = 0, bus_off = 0, bus_restarted = 0, can_error_frames = 0;
    std::uint32_t last_faults = 0, heartbeat_sequence = 0;
    bool have_faults = false;
    bool have_resources = false;
    std::uint16_t mcu_cpu_permille = 0xffffu, mcu_stack_min = 0xffffu, mcu_tx_rejected = 0;
    std::uint8_t mcu_tasks = 0;
    bool have_sensor_diag = false;
    std::uint8_t sensor_status = 0;
    std::uint16_t sensor_no_response = 0, sensor_timing = 0, sensor_checksum = 0;
    bool have_can_diag = false;
    std::uint16_t mcu_tx_expired = 0, mcu_rx_errors = 0, mcu_bus_off = 0;
    std::uint16_t adc = 0xffff;
    std::uint16_t humidity = 0xffff, temperature_raw = 0x8000;
    bool have_humidity = false;
    auto log_state = [&](bool is_online, const char *why)
    {
        if (!announced || online != is_online)
        {
            if (announced && online && !is_online)
                ++disconnects;
            if (announced && !online && is_online)
                ++recoveries;
            if (!is_online)
            {
                sequence.reset_baseline();
                have_faults = false;
                have_resources = false;
                have_sensor_diag = false;
                have_can_diag = false;
            }
            online = is_online;
            announced = true;
            std::cout << timestamp() << ' ' << (is_online ? "ONLINE" : "OFFLINE") << ": " << why << '\n';
        }
    };
    auto close_can = [&](const char *why)
    {
        if (fd >= 0)
        {
            ::close(fd);
            fd = -1;
        }
        if (pending)
        {
            ++missed;
            pending = false;
        }
        have_telemetry = false;
        have_reply = false;
        have_humidity = false;
        retry_at = Clock::now() + std::chrono::seconds(1);
        log_state(false, why);
    };
    auto summary = [&]()
    {
        rusage usage{};
        (void)getrusage(RUSAGE_SELF, &usage);
        auto cpu_ms = (usage.ru_utime.tv_sec + usage.ru_stime.tv_sec) * 1000LL +
                      (usage.ru_utime.tv_usec + usage.ru_stime.tv_usec) / 1000LL;
        std::cout << timestamp() << " SUMMARY state=" << (online ? "online" : "offline") << " telemetry=" << telemetry
                  << " sent=" << sent << " replies=" << replies << " timeouts=" << missed
                  << " send_errors=" << send_errors << " disconnects=" << disconnects
                  << " recoveries=" << recoveries << " seq_gaps=" << sequence.gaps
                  << " duplicates=" << sequence.duplicates << " reordered=" << sequence.reordered
                  << " heartbeat_tx=" << heartbeats << " heartbeat_errors=" << heartbeat_errors
                  << " can_error_frames=" << can_error_frames << " bus_off=" << bus_off << " bus_restarted=" << bus_restarted
                  << " cpu_ms=" << cpu_ms << " rss_kib=" << rss_kib() << " peak_rss_kib=" << usage.ru_maxrss
                  << " fault_mask=" << (have_faults ? std::to_string(last_faults) : "unknown")
                  << " mcu_cpu_permille=" << (!online || !have_resources || mcu_cpu_permille == 0xffffu || Clock::now() - last_resource >= std::chrono::seconds(30) ? "unknown" : std::to_string(mcu_cpu_permille))
                  << " mcu_stack_min_words=" << (!online || !have_resources || mcu_stack_min == 0xffffu || Clock::now() - last_resource >= std::chrono::seconds(30) ? "unknown" : std::to_string(mcu_stack_min))
                  << " mcu_tasks=" << (online && have_resources && Clock::now() - last_resource < std::chrono::seconds(30) ? std::to_string(mcu_tasks) : "unknown")
                  << " mcu_tx_rejected=" << (online && have_resources && Clock::now() - last_resource < std::chrono::seconds(30) ? std::to_string(mcu_tx_rejected) : "unknown")
                  << " mcu_tx_expired=" << (online && have_can_diag && Clock::now() - last_can_diag < std::chrono::seconds(30) ? std::to_string(mcu_tx_expired) : "unknown")
                  << " mcu_rx_errors=" << (online && have_can_diag ? std::to_string(mcu_rx_errors) : "unknown")
                  << " mcu_bus_off=" << (online && have_can_diag ? std::to_string(mcu_bus_off) : "unknown") << " adc="
                  << (!online || adc == 0xffff ? "invalid" : std::to_string(adc))
                  << " temperature_c=";
        if (!online || temperature_raw == 0x8000)
            std::cout << "invalid";
        else
            std::cout << tenths(temperature_raw < 0x8000 ? temperature_raw : static_cast<int>(temperature_raw) - 65536);
        std::cout << " humidity_percent=";
        if (!online || !have_humidity || humidity == 0xffff ||
            Clock::now() - last_humidity >= std::chrono::seconds(6))
            std::cout << "invalid";
        else
            std::cout << tenths(humidity);
        std::cout << '\n';
    };
    std::cout << "Monitoring " << interface << "; telemetry and diagnostic timeout 3 s\n";
    while (running && (!duration || Clock::now() < end))
    {
        auto now = Clock::now();
        if (fd < 0 && now >= retry_at)
        {
            fd = open_can(interface);
            if (fd < 0)
                close_can("interface unavailable; retrying");
            else
                next_ping = now;
        }
        if (pending && now >= expires)
        {
            ++missed;
            pending = false;
        }
        if (fd >= 0 && now >= next_heartbeat)
        {
            can_frame heartbeat{};
            heartbeat.can_id = 0x110;
            heartbeat.can_dlc = 8;
            heartbeat.data[0] = 'R';
            heartbeat.data[1] = 'K';
            heartbeat.data[2] = 'H';
            heartbeat.data[3] = '1';
            ++heartbeat_sequence;
            for (unsigned i = 0; i < 4; ++i)
                heartbeat.data[i + 4] = static_cast<std::uint8_t>(heartbeat_sequence >> (8U * i));
            if (::write(fd, &heartbeat, sizeof heartbeat) == sizeof heartbeat)
                ++heartbeats;
            else
                ++heartbeat_errors;
            next_heartbeat = now + std::chrono::seconds(1);
        }
        if (fd >= 0 && !pending && now >= next_ping)
        {
            ++probe;
            for (unsigned i = 0; i < 4; ++i)
            {
                challenge[i] = static_cast<std::uint8_t>(run_id >> (8U * i));
                challenge[i + 4] = static_cast<std::uint8_t>(probe >> (8U * i));
            }
            can_frame frame{};
            frame.can_id = 0x7e1;
            frame.can_dlc = 8;
            std::copy(challenge.begin(), challenge.end(), frame.data);
            const auto written = ::write(fd, &frame, sizeof(frame));
            next_ping = now + std::chrono::seconds(1);
            if (written == sizeof(frame))
            {
                ++sent;
                pending = true;
                expires = now + Ms(800);
            }
            else
            {
                ++send_errors;
                if (written < 0 && (errno == ENETDOWN || errno == ENODEV || errno == ENXIO))
                    close_can("interface down; retrying");
            }
        }
        if (fd >= 0)
        {
            pollfd item{fd, POLLIN, 0};
            int ready = ::poll(&item, 1, 100);
            if (ready < 0 && errno != EINTR)
                close_can("socket error; retrying");
            else if (ready > 0 && (item.revents & (POLLERR | POLLHUP | POLLNVAL)))
                close_can("socket disconnected; retrying");
            else if (ready > 0 && (item.revents & POLLIN))
            {
                can_frame frame{};
                auto n = ::read(fd, &frame, sizeof(frame));
                if (n < 0 && errno != EAGAIN && errno != EINTR)
                    close_can("receive error; retrying");
                else if (n == sizeof(frame) && (frame.can_id & CAN_ERR_FLAG))
                {
                    ++can_error_frames;
                    if (frame.can_id & CAN_ERR_BUSOFF)
                        ++bus_off;
                    if (frame.can_id & CAN_ERR_RESTARTED)
                        ++bus_restarted;
                    std::cout << timestamp() << " CAN_ERROR flags=0x" << std::hex << (frame.can_id & CAN_ERR_MASK) << std::dec << '\n';
                }
                else if (n == sizeof(frame) && frame.can_dlc == 8 &&
                         !(frame.can_id & (CAN_EFF_FLAG | CAN_RTR_FLAG | CAN_ERR_FLAG)))
                {
                    if (frame.can_id == 0x101)
                    {
                        ++telemetry;
                        sequence.observe(frame.data[7]);
                        adc = static_cast<std::uint16_t>(frame.data[2] | (frame.data[3] << 8));
                        temperature_raw = static_cast<std::uint16_t>(frame.data[0] | (frame.data[1] << 8));
                        last_telemetry = Clock::now();
                        have_telemetry = true;
                    }
                    else if (frame.can_id == 0x102)
                    {
                        humidity = static_cast<std::uint16_t>(frame.data[0] | (frame.data[1] << 8));
                        last_humidity = Clock::now();
                        have_humidity = true;
                    }
                    else if (frame.can_id == 0x103 && frame.data[0] == 1)
                    {
                        std::uint32_t flags = frame.data[1] | (std::uint32_t(frame.data[2]) << 8);
                        if (!have_faults || flags != last_faults)
                        {
                            std::cout << timestamp() << " DEVICE_ALARM mask=0x" << std::hex << flags << std::dec
                                      << " temp_limit_tenths=" << (frame.data[3] | (unsigned(frame.data[4]) << 8))
                                      << " timeout_seconds=" << unsigned(frame.data[5]) << '\n';
                            last_faults = flags;
                            have_faults = true;
                        }
                    }
                    else if (frame.can_id == 0x104 && frame.data[0] == 1)
                    {
                        auto rejected = std::uint16_t(frame.data[6] | (std::uint16_t(frame.data[7]) << 8));
                        if (have_resources && rejected != mcu_tx_rejected)
                            std::cout << timestamp() << " MCU_TX_REJECTED count=" << rejected << '\n';
                        mcu_cpu_permille = frame.data[1] | (std::uint16_t(frame.data[2]) << 8);
                        mcu_stack_min = frame.data[3] | (std::uint16_t(frame.data[4]) << 8);
                        mcu_tasks = frame.data[5]; mcu_tx_rejected = rejected;
                        last_resource = Clock::now();
                        have_resources = true;
                    }
                    else if (frame.can_id == 0x105 && frame.data[0] == 1)
                    {
                        auto no_response = std::uint16_t(frame.data[2] | (std::uint16_t(frame.data[3]) << 8));
                        auto timing = std::uint16_t(frame.data[4] | (std::uint16_t(frame.data[5]) << 8));
                        auto checksum = std::uint16_t(frame.data[6] | (std::uint16_t(frame.data[7]) << 8));
                        if (!have_sensor_diag || no_response != sensor_no_response || timing != sensor_timing || checksum != sensor_checksum || frame.data[1] != sensor_status) {
                            std::cout << timestamp() << " DHT_STATUS status=" << unsigned(frame.data[1]) << " no_response=" << no_response
                                      << " timing=" << timing << " checksum=" << checksum << '\n';
                        }
                        sensor_status = frame.data[1]; sensor_no_response = no_response;
                        sensor_timing = timing; sensor_checksum = checksum; have_sensor_diag = true;
                    }
                    else if (frame.can_id == 0x106 && frame.data[0] == 1)
                    {
                        auto expired = std::uint16_t(frame.data[1] | (std::uint16_t(frame.data[2]) << 8));
                        auto rx_errors = std::uint16_t(frame.data[3] | (std::uint16_t(frame.data[4]) << 8));
                        auto bus_off_count = std::uint16_t(frame.data[5] | (std::uint16_t(frame.data[6]) << 8));
                        if (!have_can_diag || expired != mcu_tx_expired || rx_errors != mcu_rx_errors || bus_off_count != mcu_bus_off || frame.data[7] != 0)
                            std::cout << timestamp() << " MCU_CAN_DIAG tx_expired=" << expired << " rx_errors=" << rx_errors
                                      << " bus_off_count=" << bus_off_count << " bus_off=" << unsigned(frame.data[7]) << '\n';
                        mcu_tx_expired = expired; mcu_rx_errors = rx_errors; mcu_bus_off = bus_off_count;
                        last_can_diag = Clock::now(); have_can_diag = true;
                    }
                    else if (frame.can_id == 0x7e2 && pending && std::equal(challenge.begin(), challenge.end(), frame.data))
                    {
                        ++replies;
                        pending = false;
                        last_reply = Clock::now();
                        have_reply = true;
                    }
                }
            }
        }
        else
        {
            ::poll(nullptr, 0, 100);
        }
        now = Clock::now();
        const bool healthy = fd >= 0 && have_telemetry && have_reply &&
                             now - last_telemetry < std::chrono::seconds(3) && now - last_reply < std::chrono::seconds(3);
        if (healthy)
            log_state(true, "telemetry and diagnostic replies received");
        else if (announced || now - start >= std::chrono::seconds(3))
            log_state(false, "telemetry or diagnostic reply timed out");
        if (now >= next_report)
        {
            summary();
            next_report = now + std::chrono::seconds(report_seconds);
        }
    }
    if (fd >= 0)
        ::close(fd);
    summary();
    return online && telemetry && replies ? 0 : 1;
}
