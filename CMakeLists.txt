cmake_minimum_required(VERSION 3.22)

#
# This file is generated only once,
# and is not re-generated if converter is called multiple times.
#
# User is free to modify the file as much as necessary
#

# Setup compiler settings
# 任务书 2.2：C 标准为 C17
set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS ON)

# 任务书 2.2：打开 -Wall -Wextra
add_compile_options(-Wall -Wextra)


# Define the build type
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE "Debug")
endif()

# Set the project name
set(CMAKE_PROJECT_NAME ec-round2-260411221)

# Enable compile command to ease indexing with e.g. clangd
set(CMAKE_EXPORT_COMPILE_COMMANDS TRUE)

# Core project settings
project(${CMAKE_PROJECT_NAME})
message("Build type: " ${CMAKE_BUILD_TYPE})

# Enable CMake support for ASM and C languages
enable_language(C ASM)

# Create an executable object type
add_executable(${CMAKE_PROJECT_NAME})

# 任务书 2.2：Release 用 -O2，Debug 用 -Og
# （工具链文件里 CubeMX 默认给的是 -Os / -O0，且工具链文件不得手改，故在此覆盖）
target_compile_options(${CMAKE_PROJECT_NAME} PRIVATE
    $<$<CONFIG:Debug>:-Og>
    $<$<CONFIG:Release>:-O2>
)

# Add STM32CubeMX generated sources
add_subdirectory(cmake/stm32cubemx)

# Link directories setup
target_link_directories(${CMAKE_PROJECT_NAME} PRIVATE
    # Add user defined library search paths
)

# Add sources to executable
target_sources(${CMAKE_PROJECT_NAME} PRIVATE
    # Add user sources here
)

# Add include paths
target_include_directories(${CMAKE_PROJECT_NAME} PRIVATE
    # Add user defined include paths
)

# Add project symbols (macros)
target_compile_definitions(${CMAKE_PROJECT_NAME} PRIVATE
    # Add user defined symbols
)

# Remove wrong libob.a library dependency when using cpp files
list(REMOVE_ITEM CMAKE_C_IMPLICIT_LINK_LIBRARIES ob)

# Add linked libraries
target_link_libraries(${CMAKE_PROJECT_NAME}
    stm32cubemx

    # Add user defined libraries
)

# ============================================================
# 应用层源码（任务书 2.3 建议结构：bsp / application 分层）
# 新增 .c 文件必须登记到这里，保证他人在干净目录可直接构建
# ============================================================
target_sources(${CMAKE_PROJECT_NAME} PRIVATE
    bsp/bsp_pwm.c
    application/servo.c
    application/interp.c
)

target_include_directories(${CMAKE_PROJECT_NAME} PRIVATE
    bsp
    application
)

# 浮点数学库（插补使用 sqrtf / fabsf）
target_link_libraries(${CMAKE_PROJECT_NAME} m)
# ---- T0 板级自检 ----
target_sources(${CMAKE_PROJECT_NAME} PRIVATE
    bsp/bsp_uart.c
    bsp/bsp_gpio.c
    application/selfcheck.c
)
# ---- T3 标定与限位保护 ----
target_sources(${CMAKE_PROJECT_NAME} PRIVATE
    application/sys_status.c
    application/homing.c
)
# ---- T4 I2C 姿态检测 ----
target_sources(${CMAKE_PROJECT_NAME} PRIVATE
    components/mpu6050.c
    application/attitude.c
)

target_include_directories(${CMAKE_PROJECT_NAME} PRIVATE
    components
)
# ============================================================
# 烧录目标（任务书 2.2：ST-Link + OpenOCD）
#   用法： cmake --build --preset Debug --target flash
#   说明： 烧录完成后请按一下板子 RESET 键运行新固件
#          （本机 ST-Link 的 NRST 未接线，无法软复位）
# ============================================================
find_program(OPENOCD_EXECUTABLE
    NAMES openocd
    HINTS "C:/msys64/ucrt64/bin" "$ENV{MSYS2_ROOT}/ucrt64/bin")

if(OPENOCD_EXECUTABLE)
    add_custom_target(flash
        COMMAND "${OPENOCD_EXECUTABLE}"
                -f interface/stlink-dap.cfg
                -c "transport select dapdirect_swd"
                -f target/stm32f1x.cfg
                -c "reset_config none"
                -c "adapter speed 100"
                -c "init"
                -c "sleep 2500"
                -c "halt"
                -c "flash write_image erase ${CMAKE_CURRENT_BINARY_DIR}/${CMAKE_PROJECT_NAME}.elf"
                -c "verify_image ${CMAKE_CURRENT_BINARY_DIR}/${CMAKE_PROJECT_NAME}.elf"
                -c "exit"
        DEPENDS ${CMAKE_PROJECT_NAME}
        WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
        COMMENT "烧录 ${CMAKE_PROJECT_NAME}.elf (ST-Link + OpenOCD)"
        VERBATIM)

    message(STATUS "烧录目标可用: cmake --build --preset Debug --target flash")
else()
    message(WARNING "未找到 openocd 可执行文件，flash 目标不可用")
endif()
# ---- T5a 上位机通讯协议层与链路层 ----
target_sources(${CMAKE_PROJECT_NAME} PRIVATE
    protocol/crc8.c
    protocol/frame.c
    protocol/messages.c
    application/link.c
)

target_include_directories(${CMAKE_PROJECT_NAME} PRIVATE
    protocol
)