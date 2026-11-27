cmake_minimum_required(VERSION 3.13)

set(PICO_BOARD pico_w)
include($ENV{PICO_SDK_PATH}/external/pico_sdk_import.cmake)

project(fpv_pico C CXX ASM)
set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)
pico_sdk_init()

set(STRICT_FLAGS -Wall -Wextra -Werror -Wconversion -Wshadow)

file(GLOB CORE_SRC CONFIGURE_DEPENDS core/*.c)
add_library(core STATIC ${CORE_SRC})
target_compile_options(core PRIVATE ${STRICT_FLAGS})

add_executable(fpv app/main.c drivers/rf_adc.c drivers/alert_out.c drivers/imu_i2c.c drivers/flash_log.c)
set_source_files_properties(app/main.c drivers/rf_adc.c drivers/alert_out.c drivers/imu_i2c.c drivers/flash_log.c PROPERTIES COMPILE_OPTIONS "${STRICT_FLAGS}")
option(FPV_BACKUP "one AD8317 module instead of the two sector boards" OFF)
if(FPV_BACKUP)
    target_compile_definitions(fpv PRIVATE FPV_BACKUP)
endif()
target_link_libraries(fpv core pico_stdlib hardware_adc hardware_dma hardware_irq hardware_pwm hardware_clocks hardware_i2c hardware_flash hardware_sync hardware_watchdog)

pico_enable_stdio_usb(fpv 1)
pico_enable_stdio_uart(fpv 0)
pico_add_extra_outputs(fpv)
