#include "key_debounce.h"

/**
 * @brief 按键消抖状态初始化
 *
 * @param state 按键消抖状态对象
 */
void key_debounce_init(key_debounce_t *state)
{
    state->stable = 0U;       // 当前稳定状态，0 表示所有按键均未按下
    state->candidate = 0U;    // 当前候选状态，记录最近一次检测到的原始状态

    for (unsigned i = 0; i < 4U; ++i)
    {
        state->samples[i] = 0U;  // 初始化每个按键的连续采样计数
    }
}

/**
 * @brief 按键消抖状态更新
 *
 * @param state       按键消抖状态对象
 * @param raw_pressed 当前读取到的按键原始状态（1 表示按下，0 表示释放）
 *
 * @return events     按键按下事件，每一位对应一个按键
 */
uint32_t key_debounce_update(key_debounce_t *state, uint32_t raw_pressed)
{
    uint32_t events = 0U;  // 本次检测产生的按键按下事件

    // 逐个处理 4 个按键
    for (unsigned i = 0; i < 4U; ++i)
    {
        const uint32_t bit = 1U << i;       // 当前按键对应的位掩码
        const uint32_t raw = raw_pressed & bit;  // 提取当前按键的原始状态

        // 原始状态与候选状态不同，说明检测到了状态变化
        if (raw != (state->candidate & bit))
        {
            // 更新候选状态，保留其他按键的状态不变
            state->candidate = (state->candidate & ~bit) | raw;

            // 当前状态发生变化，重新开始连续采样计数
            state->samples[i] = 1U;
        }
        // 原始状态与候选状态一致，说明本次采样与上次一致
        else if (state->samples[i] < 3U)
        {
            // 连续采样次数加 1，最多计数到 3
            ++state->samples[i];
        }

        // 连续 3 次采样状态一致，并且与当前稳定状态不同
        if (state->samples[i] >= 3U &&
            raw != (state->stable & bit))
        {
            // 更新当前按键的稳定状态
            state->stable = (state->stable & ~bit) | raw;

            // 产生按键按下事件
            // raw 为 1 时表示按下，为 0 时表示释放
            // 因此这里只会记录按下事件，不会记录释放事件
            events |= raw;
        }
    }

    return events;  // 返回本次检测到的按键按下事件
}