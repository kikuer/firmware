#include "can_common.h"

#include <cstdio>
#include <cstring>

int main()
{
    // 使用固定协议向量验证边界，不重复实现被测函数的位移算法。
    const unsigned int numbers[] = {0, 255, 256, 65535};
    const unsigned char expected[][8] = {
        {1, 0, 0xEB, 0, 0, 8, 0, 0},
        {1, 255, 0xEB, 0, 0, 8, 255, 0},
        {1, 0, 0xEB, 0, 0, 8, 0, 1},
        {1, 255, 0xEB, 0, 0, 8, 255, 255}};
    for (unsigned int index = 0; index < sizeof(numbers) / sizeof(numbers[0]); ++index)
    {
        const can_frame frame = can_demo::make_request(numbers[index]);
        if (frame.can_id != 0x321 || frame.can_dlc != 8 || std::memcmp(frame.data, expected[index], 8) != 0)
        {
            std::fprintf(stderr, "Payload vector failed: request=%u\n", numbers[index]);
            return 1;
        }
    }
    std::puts("PASS request_payload_and_sequence_wrap_vectors");
    return 0;
}
