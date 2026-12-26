#include "canopen_runtime.h"
#include "demo_od.h"

#include <csignal>
#include <cstdio>

using namespace canopen_demo;

namespace
{
volatile std::sig_atomic_t running = 1;

void stop_running(int)
{
    running = 0;
}
} // 退出信号处理

int main()
{
    std::setvbuf(stdout, NULL, _IOLBF, 0);
    if (std::signal(SIGINT, stop_running) == SIG_ERR || std::signal(SIGTERM, stop_running) == SIG_ERR)
    {
        std::perror("Signal setup failed");
        return 1;
    }
    if (!initialize_dictionary())
        return 1;
    canopen_runtime runtime = {};
    if (!open_runtime(runtime))
        return 1;

    int exit_code = 0;
    int previous_led = -1;
    CO_NMT_reset_cmd_t reset = CO_RESET_COMM;
    while (running)
    {
        if (reset == CO_RESET_COMM || reset == CO_RESET_APP)
        {
            reset_dictionary(reset == CO_RESET_APP);
            if (!reset_communication(runtime))
            {
                exit_code = 1;
                break;
            }
        }
        reset = process_once(runtime);
        if (previous_led != led)
        {
            previous_led = led;
            std::printf("LED value=%u\n", static_cast<unsigned int>(led));
        }
        if (reset == CO_RESET_QUIT)
            break;
    }
    close_runtime(runtime);
    return running ? exit_code : 130;
}
