cmake_minimum_required(VERSION 3.13)

# Pico 2 W (RP2350, ARM secure). Matches the motioncore firmware/pico setup.
set(PICO_BOARD pico2_w CACHE STRING "Board type")
set(PICO_PLATFORM rp2350-arm-s CACHE STRING "Platform")

include(pico_sdk_import.cmake)

if(NOT DEFINED ENV{FREERTOS_KERNEL_PATH})
    message(FATAL_ERROR "FREERTOS_KERNEL_PATH must point to the Raspberry Pi FreeRTOS-Kernel fork")
endif()
set(FREERTOS_KERNEL_PATH $ENV{FREERTOS_KERNEL_PATH})
include(${FREERTOS_KERNEL_PATH}/portable/ThirdParty/GCC/RP2350_ARM_NTZ/FreeRTOS_Kernel_import.cmake)

project(fast_bus C CXX ASM)
pico_sdk_init()

# --- chip-independent protocol core -----------------------------------------
set(CORE_DIR ${CMAKE_CURRENT_LIST_DIR}/core)
set(CORE_SRCS
    ${CORE_DIR}/bus_crc8.c
    ${CORE_DIR}/bus_frame.c
    ${CORE_DIR}/bus_roster.c
    ${CORE_DIR}/bus_sched.c
    ${CORE_DIR}/bus_node.c
)

# --- RP2350 port (PHY + board glue) -----------------------------------------
set(PORT_DIR ${CMAKE_CURRENT_LIST_DIR}/port/rp2350)
set(PORT_SRCS
    ${PORT_DIR}/board.c
    ${PORT_DIR}/phy_pio_rs485.c
)

set(COMMON_INC ${CORE_DIR} ${PORT_DIR} ${CMAKE_CURRENT_LIST_DIR})

# Helper: define a firmware image for a role with its own uplink + extra srcs.
function(fast_bus_image name)
    cmake_parse_arguments(A "" "" "SRCS;DEFS" ${ARGN})
    add_executable(${name} ${A_SRCS} ${CORE_SRCS} ${PORT_SRCS})
    target_include_directories(${name} PRIVATE ${COMMON_INC})
    target_compile_definitions(${name} PRIVATE ${A_DEFS})
    target_compile_options(${name} PRIVATE -Wall -Wextra -Wno-unused-parameter)
    target_link_libraries(${name}
        pico_stdlib
        hardware_pio
        hardware_dma
        pico_async_context_freertos
        FreeRTOS-Kernel
        FreeRTOS-Kernel-Heap4
    )
    pico_enable_stdio_usb(${name} 1)
    pico_enable_stdio_uart(${name} 0)
    pico_add_extra_outputs(${name})
endfunction()

# Bus controller: USB-CDC uplink, arbiter role.
fast_bus_image(bus_controller
    SRCS ${CMAKE_CURRENT_LIST_DIR}/app/bus_controller/main.c
         ${PORT_DIR}/uplink_usb_cdc.c
    DEFS ROLE_BUS_CONTROLLER=1)

# Slave node: null uplink, node role.
fast_bus_image(slave
    SRCS ${CMAKE_CURRENT_LIST_DIR}/app/slave/main.c
         ${PORT_DIR}/uplink_none.c
    DEFS ROLE_SLAVE=1)
