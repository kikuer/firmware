// 本文件定义字典项，启用上游用于定义对象字典的内部类型。
#define OD_DEFINITION
#include "demo_od.h"
#include "canopen_config.h"
#include "canopen_runtime.h"

#include <cstdio>
#include <cstring>

namespace canopen_demo
{
std::int16_t temperature = initial_temperature;
std::uint16_t adc = initial_adc;
std::uint8_t led = initial_led;

namespace
{
// 沿用上游通信对象，只追加三个业务对象，不手改生成的 OD.c/OD.h。
OD_entry_t entries[40] = {};
OD_t dictionary = {0, entries};
OD_PERSIST_COMM_t initial_communication = {};
OD_RAM_t initial_ram = {};
OD_obj_var_t temperature_object = {&temperature, ODA_SDO_R | ODA_TPDO | ODA_MB, sizeof(temperature)};
OD_obj_var_t adc_object = {&adc, ODA_SDO_R | ODA_TPDO | ODA_MB, sizeof(adc)};
OD_obj_var_t led_object = {&led, ODA_SDO_RW | ODA_RPDO, sizeof(led)};
} // 仅本文件使用的对象

bool initialize_dictionary()
{
    const unsigned int original_size = OD->size;
    if (original_size == 0 || original_size + 4 > sizeof(entries) / sizeof(entries[0]) || OD->list[original_size - 1].index >= 0x2000)
    {
        std::fprintf(stderr, "Unexpected upstream object dictionary layout\n");
        return false;
    }
    std::memcpy(entries, OD->list, original_size * sizeof(OD_entry_t));
    entries[original_size] = OD_entry_t{0x2000, 1, ODT_VAR, &temperature_object, NULL};
    entries[original_size + 1] = OD_entry_t{0x2001, 1, ODT_VAR, &adc_object, NULL};
    entries[original_size + 2] = OD_entry_t{0x2002, 1, ODT_VAR, &led_object, NULL};
    dictionary.size = static_cast<std::uint16_t>(original_size + 3);
    OD = &dictionary;

    // 默认预操作，心跳启动；PDO 只有进入运行状态后才传输。
    OD_PERSIST_COMM.x1017_producerHeartbeatTime = heartbeat_ms;
    OD_PERSIST_COMM.x1400_RPDOCommunicationParameter.COB_IDUsedByRPDO = rpdo1_id;
    OD_PERSIST_COMM.x1400_RPDOCommunicationParameter.transmissionType = 255;
    OD_PERSIST_COMM.x1600_RPDOMappingParameter.numberOfMappedApplicationObjectsInPDO = 1;
    OD_PERSIST_COMM.x1600_RPDOMappingParameter.applicationObject1 = 0x20020008;
    OD_PERSIST_COMM.x1800_TPDOCommunicationParameter.COB_IDUsedByTPDO = 0x40000000U | tpdo1_id;
    OD_PERSIST_COMM.x1800_TPDOCommunicationParameter.transmissionType = 255;
    OD_PERSIST_COMM.x1800_TPDOCommunicationParameter.eventTimer = tpdo_period_ms;
    OD_PERSIST_COMM.x1A00_TPDOMappingParameter.numberOfMappedApplicationObjectsInPDO = 2;
    OD_PERSIST_COMM.x1A00_TPDOMappingParameter.applicationObject1 = 0x20000010;
    OD_PERSIST_COMM.x1A00_TPDOMappingParameter.applicationObject2 = 0x20010010;

    // 本实验不安装文件存储服务，相关能力位不宣称支持持久化。
    for (unsigned int index = 0; index < OD_CNT_ARR_1010; ++index)
        OD_RAM.x1010_storeParameters[index] = 0;
    for (unsigned int index = 0; index < OD_CNT_ARR_1011; ++index)
        OD_RAM.x1011_restoreDefaultParameters[index] = 0;
    initial_communication = OD_PERSIST_COMM;
    initial_ram = OD_RAM;
    return true;
}

void reset_dictionary(bool reset_application)
{
    // 通信复位恢复通信参数；节点复位还恢复业务值，两者都不重启 WSL。
    OD_PERSIST_COMM = initial_communication;
    OD_RAM = initial_ram;
    if (reset_application)
    {
        temperature = initial_temperature;
        adc = initial_adc;
        led = initial_led;
    }
}
} // 教学对象字典所在命名空间
