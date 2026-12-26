#ifndef CANOPEN_BASICS_DEMO_OD_H
#define CANOPEN_BASICS_DEMO_OD_H

#include <cstdint>

namespace canopen_demo
{
extern std::int16_t temperature;
extern std::uint16_t adc;
extern std::uint8_t led;

bool initialize_dictionary();
void reset_dictionary(bool reset_application);
} // 教学对象字典所在命名空间

#endif
