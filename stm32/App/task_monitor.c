#include "task_monitor.h"

/*
 * 初始化任务监控器
 *
 * monitor：任务监控器对象
 * now：当前系统 Tick，作为任务初始活动时间
 *
 * 初始化两个任务的历史计数值和最后活动时间。
 */
void task_monitor_init(task_monitor_t *monitor, uint32_t now)
{
    // 记录 LED0、LED1 上一次观察到的计数值
    monitor->last_count[0] = 0U;
    monitor->last_count[1] = 0U;

    // 初始化两个任务的最后活动时间
    // 后续通过当前 Tick 与该时间的差值判断任务是否超时
    monitor->last_seen_tick[0] = now;
    monitor->last_seen_tick[1] = now;
}


/*
 * 更新任务监控状态
 *
 * monitor：任务监控器对象
 * now：当前系统 Tick
 * led0_count：LED0 任务当前心跳计数
 * led1_count：LED1 任务当前心跳计数
 * led0_timeout：LED0 任务允许的最大无活动时间（Tick）
 * led1_timeout：LED1 任务允许的最大无活动时间（Tick）
 *
 * 返回值：
 *   bit0 = 1：LED0 任务超时
 *   bit1 = 1：LED1 任务超时
 *   0：两个任务均未检测到超时
 */
uint32_t task_monitor_update(task_monitor_t *monitor, uint32_t now,
                             uint32_t led0_count, uint32_t led1_count,
                             uint32_t led0_timeout, uint32_t led1_timeout)
{
    // 将两个任务当前的心跳计数放入数组，便于统一遍历
    const uint32_t counts[] = {led0_count, led1_count};

    // 将两个任务各自的超时时间放入数组
    const uint32_t limits[] = {led0_timeout, led1_timeout};

    // 故障位图，初始值为 0，表示暂未检测到任务超时
    uint32_t faults = 0U;

    // 依次检查 LED0 和 LED1 两个任务
    for (unsigned int i = 0; i < 2U; ++i)
    {
        // 当前计数与上一次记录的计数不同，说明任务有新的活动
        if (counts[i] != monitor->last_count[i])
        {
            // 更新任务的历史心跳计数
            monitor->last_count[i] = counts[i];

            // 更新任务最后一次活动的时间
            monitor->last_seen_tick[i] = now;
        }
        // 计数没有变化，继续判断距离上一次活动是否已经超时
        else if ((uint32_t)(now - monitor->last_seen_tick[i]) >= limits[i])
        {
            // 将当前任务对应的故障位置 1
            // i = 0：设置 bit0，表示 LED0 超时
            // i = 1：设置 bit1，表示 LED1 超时
            // 使用 |= 保留之前已经检测到的其他任务故障位
            faults |= (1UL << i);
        }
    }

    // 返回所有检测到的任务故障标志
    return faults;
}
