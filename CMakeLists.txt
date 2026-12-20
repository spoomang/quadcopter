cmake_minimum_required(VERSION 3.22)

# Enable compile_commands.json for IntelliSense / clangd
set(CMAKE_EXPORT_COMPILE_COMMANDS TRUE)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS ON)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE "Debug")
endif()

set(CMAKE_PROJECT_NAME quadcopter)

project(${CMAKE_PROJECT_NAME})
message("Build type: " ${CMAKE_BUILD_TYPE})

enable_language(C ASM)

add_executable(${CMAKE_PROJECT_NAME})

target_sources(${CMAKE_PROJECT_NAME} PRIVATE
    Src/main.c
    Src/adc.c
    Src/exti.c
    Src/i2c.c
    Src/led.c
    Src/syscalls.c
    Src/sysmem.c
    Src/systick.c
    Src/tim.c
    Src/devices/mpu/mpu.c
    Src/devices/mpu/mpu6050.c
    Src/devices/wifi/esp8266.c
    Src/devices/wifi/wifi.c
    Src/internal/uart/uart.c
    Startup/startup_stm32f411retx.s
)

target_include_directories(${CMAKE_PROJECT_NAME} PRIVATE
    Inc
    Src/devices/mpu
    Src/devices/wifi
    Src/internal/uart
    Drivers/CMSIS/Include
    Drivers/CMSIS/Device/ST/STM32F4xx/Include
)

target_compile_definitions(${CMAKE_PROJECT_NAME} PRIVATE
    STM32
    STM32F4
    STM32F411RETx
    STM32F411xE
    $<$<CONFIG:Debug>:DEBUG>
)

# Re-link when the linker script changes
set_target_properties(${CMAKE_PROJECT_NAME} PROPERTIES
    LINK_DEPENDS ${CMAKE_SOURCE_DIR}/STM32F411RETX_FLASH.ld
)

# Print size and produce .hex / .bin next to the .elf
add_custom_command(TARGET ${CMAKE_PROJECT_NAME} POST_BUILD
    COMMAND ${CMAKE_SIZE} $<TARGET_FILE:${CMAKE_PROJECT_NAME}>
    COMMAND ${CMAKE_OBJCOPY} -O ihex   $<TARGET_FILE:${CMAKE_PROJECT_NAME}> ${CMAKE_PROJECT_NAME}.hex
    COMMAND ${CMAKE_OBJCOPY} -O binary $<TARGET_FILE:${CMAKE_PROJECT_NAME}> ${CMAKE_PROJECT_NAME}.bin
)
