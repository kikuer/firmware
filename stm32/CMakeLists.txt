cmake_minimum_required(VERSION 3.20)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
endif()
project(industrial_stm32_freertos C ASM)
option(INDUSTRIAL_ENABLE_RS232 "Enable the board RS-232 port after wiring and loopback verification" OFF)
option(INDUSTRIAL_ENABLE_RS485 "Enable the board RS-485 port after wiring and loopback verification" OFF)
option(INDUSTRIAL_BOOT_APP "Link the main application for the experimental bootloader" OFF)

if(NOT CMAKE_GENERATOR STREQUAL "Ninja")
    message(FATAL_ERROR "STM32 firmware requires the Ninja generator. Use stm32/build.ps1.")
endif()
get_filename_component(STM32_C_COMPILER_NAME "${CMAKE_C_COMPILER}" NAME)
if(NOT CMAKE_SYSTEM_NAME STREQUAL "Generic" OR
   NOT CMAKE_C_COMPILER_ID STREQUAL "GNU" OR
   NOT STM32_C_COMPILER_NAME MATCHES "^arm-none-eabi-gcc(\\.exe)?$")
    message(FATAL_ERROR "STM32 firmware requires Arm GNU Toolchain. Configure with stm32/arm-none-eabi.cmake or use stm32/build.ps1.")
endif()

add_library(industrial_freertos STATIC
    FreeRTOS/Kernel/tasks.c
    FreeRTOS/Kernel/list.c
    FreeRTOS/Kernel/queue.c
    FreeRTOS/Kernel/timers.c
    FreeRTOS/Kernel/event_groups.c
    FreeRTOS/Kernel/stream_buffer.c
    FreeRTOS/Kernel/portable/GCC/ARM_CM4F/port.c
    App/freertos_app.c
    App/freertos_hooks.c
    App/task_monitor.c App/display_task.c)
target_include_directories(industrial_freertos PUBLIC
    FreeRTOS FreeRTOS/Kernel/include
    FreeRTOS/Kernel/portable/GCC/ARM_CM4F App Drivers/BSP/LED Drivers/BSP/BEEP Drivers/BSP/KEY Drivers/BSP/ADC Drivers/BSP/DHT11 Drivers/BSP/LCD)
target_compile_features(industrial_freertos PUBLIC c_std_11)
target_compile_options(industrial_freertos PUBLIC
    -mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard
    PRIVATE -Wall -Wextra -ffunction-sections -fdata-sections)
target_link_options(industrial_freertos INTERFACE
    -mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard)

set(HAL_DIR Drivers/STM32F4xx_HAL_Driver)
set(STM32_PLATFORM_SOURCES
    Core/Startup/startup_stm32f407zgtx.s
    Core/Src/system_stm32f4xx.c
    Core/Src/stm32f4xx_hal_msp.c Core/Src/hal_timebase_tim6.c
    ${HAL_DIR}/Src/stm32f4xx_hal.c
    ${HAL_DIR}/Src/stm32f4xx_hal_cortex.c
    ${HAL_DIR}/Src/stm32f4xx_hal_gpio.c
    ${HAL_DIR}/Src/stm32f4xx_hal_rcc.c
    ${HAL_DIR}/Src/stm32f4xx_hal_rcc_ex.c
    ${HAL_DIR}/Src/stm32f4xx_hal_pwr.c
    ${HAL_DIR}/Src/stm32f4xx_hal_pwr_ex.c
    ${HAL_DIR}/Src/stm32f4xx_hal_flash.c
    ${HAL_DIR}/Src/stm32f4xx_hal_flash_ex.c)
set(STM32_PLATFORM_INCLUDES
    Core/Inc ${HAL_DIR}/Inc ${HAL_DIR}/Inc/Legacy
    Drivers/CMSIS/Include Drivers/CMSIS/Device/ST/STM32F4xx/Include
    Drivers/BSP/BEEP Drivers/BSP/KEY Drivers/BSP/LED Drivers/BSP/ADC Drivers/BSP/DHT11 Drivers/BSP/LCD)

add_executable(industrial_device.elf
    Core/Src/main.c Core/Src/runtime_stats.c App/can_service.c App/board_reliability.c App/board_diagnostics.c App/board_serial.c App/industrial_service.c App/health_logic.c App/parameter_store.c App/telemetry_schedule.c Drivers/BSP/LED/led.c Drivers/BSP/BEEP/beep.c Drivers/BSP/ADC/sensor_adc.c Drivers/BSP/DHT11/dht11.c Drivers/BSP/LCD/lcd.c
    Drivers/BSP/KEY/key.c Drivers/BSP/KEY/key_debounce.c
    ${HAL_DIR}/Src/stm32f4xx_hal_adc.c ${HAL_DIR}/Src/stm32f4xx_hal_adc_ex.c ${HAL_DIR}/Src/stm32f4xx_hal_can.c
    ${HAL_DIR}/Src/stm32f4xx_hal_spi.c ${HAL_DIR}/Src/stm32f4xx_hal_i2c.c ${HAL_DIR}/Src/stm32f4xx_hal_uart.c
    ${STM32_PLATFORM_SOURCES})
target_include_directories(industrial_device.elf PRIVATE ${STM32_PLATFORM_INCLUDES})
target_compile_definitions(industrial_device.elf PRIVATE USE_HAL_DRIVER STM32F407xx HAL_SPI_MODULE_ENABLED HAL_I2C_MODULE_ENABLED HAL_UART_MODULE_ENABLED
    BOARD_RS232_ENABLE=$<BOOL:${INDUSTRIAL_ENABLE_RS232}> BOARD_RS485_ENABLE=$<BOOL:${INDUSTRIAL_ENABLE_RS485}>)
target_compile_options(industrial_device.elf PRIVATE -Wall -Wextra -ffunction-sections -fdata-sections)
target_link_libraries(industrial_device.elf PRIVATE industrial_freertos)
if(INDUSTRIAL_BOOT_APP)
    set(INDUSTRIAL_APP_LINKER "${CMAKE_CURRENT_SOURCE_DIR}/Bootloader/app_flash.ld")
    target_compile_definitions(industrial_device.elf PRIVATE USER_VECT_TAB_ADDRESS VECT_TAB_OFFSET=0x20000U BOOTLOADER_APP=1)
else()
    set(INDUSTRIAL_APP_LINKER "${CMAKE_CURRENT_SOURCE_DIR}/STM32F407ZGTX_FLASH.ld")
endif()
target_link_options(industrial_device.elf PRIVATE
    "-T${INDUSTRIAL_APP_LINKER}"
    --specs=nano.specs --specs=nosys.specs
    -Wl,--gc-sections "-Wl,-Map=${CMAKE_CURRENT_BINARY_DIR}/industrial_device.map")
set_property(TARGET industrial_device.elf APPEND PROPERTY LINK_DEPENDS
    "${INDUSTRIAL_APP_LINKER}")

# Standalone hardware tests are built only when selected explicitly.
add_executable(beep_test.elf EXCLUDE_FROM_ALL
    tests/hardware/beep/main.c Drivers/BSP/BEEP/beep.c ${STM32_PLATFORM_SOURCES})
target_include_directories(beep_test.elf PRIVATE ${STM32_PLATFORM_INCLUDES})
target_compile_definitions(beep_test.elf PRIVATE USE_HAL_DRIVER STM32F407xx)
target_compile_options(beep_test.elf PRIVATE -Wall -Wextra -ffunction-sections -fdata-sections
    -mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard)
target_link_options(beep_test.elf PRIVATE
    -mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard
    "-T${CMAKE_CURRENT_SOURCE_DIR}/STM32F407ZGTX_FLASH.ld"
    --specs=nano.specs --specs=nosys.specs
    -Wl,--gc-sections "-Wl,-Map=${CMAKE_CURRENT_BINARY_DIR}/beep_test.map")
set_property(TARGET beep_test.elf APPEND PROPERTY LINK_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/STM32F407ZGTX_FLASH.ld")

add_executable(key_test.elf EXCLUDE_FROM_ALL
    tests/hardware/key/main.c Drivers/BSP/KEY/key_debounce.c
    Drivers/BSP/KEY/key.c Drivers/BSP/LED/led.c ${STM32_PLATFORM_SOURCES})
target_include_directories(key_test.elf PRIVATE ${STM32_PLATFORM_INCLUDES})
target_compile_definitions(key_test.elf PRIVATE USE_HAL_DRIVER STM32F407xx)
target_compile_options(key_test.elf PRIVATE -Wall -Wextra -ffunction-sections -fdata-sections
    -mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard)
target_link_options(key_test.elf PRIVATE
    -mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard
    "-T${CMAKE_CURRENT_SOURCE_DIR}/STM32F407ZGTX_FLASH.ld"
    --specs=nano.specs --specs=nosys.specs
    -Wl,--gc-sections "-Wl,-Map=${CMAKE_CURRENT_BINARY_DIR}/key_test.map")
set_property(TARGET key_test.elf APPEND PROPERTY LINK_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/STM32F407ZGTX_FLASH.ld")

add_executable(adc_test.elf EXCLUDE_FROM_ALL
    tests/hardware/adc/main.c Drivers/BSP/ADC/sensor_adc.c
    ${HAL_DIR}/Src/stm32f4xx_hal_adc.c ${HAL_DIR}/Src/stm32f4xx_hal_adc_ex.c
    ${STM32_PLATFORM_SOURCES})
target_include_directories(adc_test.elf PRIVATE ${STM32_PLATFORM_INCLUDES})
target_compile_definitions(adc_test.elf PRIVATE USE_HAL_DRIVER STM32F407xx)
target_compile_options(adc_test.elf PRIVATE -Wall -Wextra -ffunction-sections -fdata-sections
    -mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard)
target_link_options(adc_test.elf PRIVATE
    -mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard
    "-T${CMAKE_CURRENT_SOURCE_DIR}/STM32F407ZGTX_FLASH.ld"
    --specs=nano.specs --specs=nosys.specs
    -Wl,--gc-sections "-Wl,-Map=${CMAKE_CURRENT_BINARY_DIR}/adc_test.map")
set_property(TARGET adc_test.elf APPEND PROPERTY LINK_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/STM32F407ZGTX_FLASH.ld")

add_executable(can_loopback_test.elf EXCLUDE_FROM_ALL
    tests/hardware/can_loopback/main.c Drivers/BSP/LED/led.c
    ${HAL_DIR}/Src/stm32f4xx_hal_can.c ${STM32_PLATFORM_SOURCES})
target_include_directories(can_loopback_test.elf PRIVATE ${STM32_PLATFORM_INCLUDES})
target_compile_definitions(can_loopback_test.elf PRIVATE USE_HAL_DRIVER STM32F407xx)
target_compile_options(can_loopback_test.elf PRIVATE -Wall -Wextra -ffunction-sections -fdata-sections
    -mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard)
target_link_options(can_loopback_test.elf PRIVATE
    -mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard
    "-T${CMAKE_CURRENT_SOURCE_DIR}/STM32F407ZGTX_FLASH.ld"
    --specs=nano.specs --specs=nosys.specs
    -Wl,--gc-sections "-Wl,-Map=${CMAKE_CURRENT_BINARY_DIR}/can_loopback_test.map")
set_property(TARGET can_loopback_test.elf APPEND PROPERTY LINK_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/STM32F407ZGTX_FLASH.ld")

add_executable(can_link_test.elf EXCLUDE_FROM_ALL
    tests/hardware/can_link/main.c ${HAL_DIR}/Src/stm32f4xx_hal_can.c ${STM32_PLATFORM_SOURCES})
target_include_directories(can_link_test.elf PRIVATE ${STM32_PLATFORM_INCLUDES})
target_compile_definitions(can_link_test.elf PRIVATE USE_HAL_DRIVER STM32F407xx)
target_compile_options(can_link_test.elf PRIVATE -Wall -Wextra -ffunction-sections -fdata-sections
    -mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard)
target_link_options(can_link_test.elf PRIVATE
    -mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard
    "-T${CMAKE_CURRENT_SOURCE_DIR}/STM32F407ZGTX_FLASH.ld"
    --specs=nano.specs --specs=nosys.specs
    -Wl,--gc-sections "-Wl,-Map=${CMAKE_CURRENT_BINARY_DIR}/can_link_test.map")
set_property(TARGET can_link_test.elf APPEND PROPERTY LINK_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/STM32F407ZGTX_FLASH.ld")

find_program(ARM_OBJCOPY arm-none-eabi-objcopy REQUIRED)

add_executable(bootloader.elf EXCLUDE_FROM_ALL
    Bootloader/main.c Bootloader/update_core.c ${HAL_DIR}/Src/stm32f4xx_hal_can.c ${STM32_PLATFORM_SOURCES})
target_include_directories(bootloader.elf PRIVATE ${STM32_PLATFORM_INCLUDES} Bootloader)
target_compile_definitions(bootloader.elf PRIVATE USE_HAL_DRIVER STM32F407xx)
target_compile_options(bootloader.elf PRIVATE -Wall -Wextra -ffunction-sections -fdata-sections
    -mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard)
target_link_options(bootloader.elf PRIVATE -mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard
    "-T${CMAKE_CURRENT_SOURCE_DIR}/Bootloader/boot_flash.ld" --specs=nano.specs --specs=nosys.specs
    -Wl,--gc-sections "-Wl,-Map=${CMAKE_CURRENT_BINARY_DIR}/bootloader.map")
set_property(TARGET bootloader.elf APPEND PROPERTY LINK_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/Bootloader/boot_flash.ld")
add_custom_command(TARGET bootloader.elf POST_BUILD
    COMMAND ${ARM_OBJCOPY} -O ihex bootloader.elf bootloader.hex
    COMMAND ${ARM_OBJCOPY} -O binary bootloader.elf bootloader.bin
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR} VERBATIM)

function(add_peripheral_test name source)
    add_executable(${name}.elf EXCLUDE_FROM_ALL tests/hardware/peripherals/${source}.c ${STM32_PLATFORM_SOURCES} ${ARGN})
    target_include_directories(${name}.elf PRIVATE ${STM32_PLATFORM_INCLUDES})
    target_compile_definitions(${name}.elf PRIVATE USE_HAL_DRIVER STM32F407xx)
    target_compile_options(${name}.elf PRIVATE -Wall -Wextra -ffunction-sections -fdata-sections
        -mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard)
    target_link_options(${name}.elf PRIVATE -mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard
        "-T${CMAKE_CURRENT_SOURCE_DIR}/STM32F407ZGTX_FLASH.ld" --specs=nano.specs --specs=nosys.specs
        -Wl,--gc-sections "-Wl,-Map=${CMAKE_CURRENT_BINARY_DIR}/${name}.map")
    set_property(TARGET ${name}.elf APPEND PROPERTY LINK_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/STM32F407ZGTX_FLASH.ld")
    add_custom_command(TARGET ${name}.elf POST_BUILD
        COMMAND ${ARM_OBJCOPY} -O ihex ${name}.elf ${name}.hex
        COMMAND ${ARM_OBJCOPY} -O binary ${name}.elf ${name}.bin
        WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR} VERBATIM)
endfunction()

add_peripheral_test(lcd_test ../lcd/main Drivers/BSP/LCD/lcd.c)

add_peripheral_test(spi_test spi ${HAL_DIR}/Src/stm32f4xx_hal_spi.c)
target_compile_definitions(spi_test.elf PRIVATE HAL_SPI_MODULE_ENABLED)
add_peripheral_test(i2c_test i2c ${HAL_DIR}/Src/stm32f4xx_hal_i2c.c)
target_compile_definitions(i2c_test.elf PRIVATE HAL_I2C_MODULE_ENABLED)
add_peripheral_test(dma_test dma)
add_peripheral_test(pwm_test pwm)
add_peripheral_test(timer_irq_test timer_irq)
add_peripheral_test(exti_test exti)
add_peripheral_test(watchdog_test watchdog)
foreach(serial_kind IN ITEMS uart rs232 rs485)
    add_peripheral_test(${serial_kind}_test serial ${HAL_DIR}/Src/stm32f4xx_hal_uart.c)
    string(TOUPPER "${serial_kind}" serial_kind_upper)
    target_compile_definitions(${serial_kind}_test.elf PRIVATE HAL_UART_MODULE_ENABLED SERIAL_${serial_kind_upper})
endforeach()

add_executable(dht11_test.elf EXCLUDE_FROM_ALL
    tests/hardware/dht11/main.c Drivers/BSP/DHT11/dht11.c ${STM32_PLATFORM_SOURCES})
target_include_directories(dht11_test.elf PRIVATE ${STM32_PLATFORM_INCLUDES})
target_compile_definitions(dht11_test.elf PRIVATE USE_HAL_DRIVER STM32F407xx)
target_compile_options(dht11_test.elf PRIVATE -Wall -Wextra -ffunction-sections -fdata-sections
    -mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard)
target_link_options(dht11_test.elf PRIVATE
    -mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard
    "-T${CMAKE_CURRENT_SOURCE_DIR}/STM32F407ZGTX_FLASH.ld"
    --specs=nano.specs --specs=nosys.specs
    -Wl,--gc-sections "-Wl,-Map=${CMAKE_CURRENT_BINARY_DIR}/dht11_test.map")
set_property(TARGET dht11_test.elf APPEND PROPERTY LINK_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/STM32F407ZGTX_FLASH.ld")
add_custom_command(TARGET dht11_test.elf POST_BUILD
    COMMAND ${ARM_OBJCOPY} -O ihex dht11_test.elf dht11_test.hex
    COMMAND ${ARM_OBJCOPY} -O binary dht11_test.elf dht11_test.bin
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR} VERBATIM)
add_custom_command(TARGET industrial_device.elf POST_BUILD
    COMMAND ${ARM_OBJCOPY} -O ihex industrial_device.elf industrial_device.hex
    COMMAND ${ARM_OBJCOPY} -O binary industrial_device.elf industrial_device.bin
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
    VERBATIM)
add_custom_command(TARGET beep_test.elf POST_BUILD
    COMMAND ${ARM_OBJCOPY} -O ihex beep_test.elf beep_test.hex
    COMMAND ${ARM_OBJCOPY} -O binary beep_test.elf beep_test.bin
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
    VERBATIM)
add_custom_command(TARGET key_test.elf POST_BUILD
    COMMAND ${ARM_OBJCOPY} -O ihex key_test.elf key_test.hex
    COMMAND ${ARM_OBJCOPY} -O binary key_test.elf key_test.bin
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
    VERBATIM)
add_custom_command(TARGET adc_test.elf POST_BUILD
    COMMAND ${ARM_OBJCOPY} -O ihex adc_test.elf adc_test.hex
    COMMAND ${ARM_OBJCOPY} -O binary adc_test.elf adc_test.bin
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
    VERBATIM)
add_custom_command(TARGET can_loopback_test.elf POST_BUILD
    COMMAND ${ARM_OBJCOPY} -O ihex can_loopback_test.elf can_loopback_test.hex
    COMMAND ${ARM_OBJCOPY} -O binary can_loopback_test.elf can_loopback_test.bin
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
    VERBATIM)
add_custom_command(TARGET can_link_test.elf POST_BUILD
    COMMAND ${ARM_OBJCOPY} -O ihex can_link_test.elf can_link_test.hex
    COMMAND ${ARM_OBJCOPY} -O binary can_link_test.elf can_link_test.bin
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
    VERBATIM)
