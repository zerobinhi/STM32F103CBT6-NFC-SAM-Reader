cmake_minimum_required(VERSION 3.22)

# Setup compiler settings
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS ON)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE "Debug")
endif()

set(CMAKE_PROJECT_NAME STM32F103CBT6-NFC-SAM-Reader)

set(CMAKE_EXPORT_COMPILE_COMMANDS TRUE)

project(${CMAKE_PROJECT_NAME})
message("Build type: " ${CMAKE_BUILD_TYPE})

enable_language(C ASM)

add_executable(${CMAKE_PROJECT_NAME})

# STM32CubeMX generated HAL sources / startup / main.c
add_subdirectory(cmake/stm32cubemx)

# ---- Application and middleware sources -----------------------------------
file(GLOB PN7160_SOURCES CONFIGURE_DEPENDS
    ${CMAKE_CURRENT_SOURCE_DIR}/Middlewares/PN7160/Port/*.c
    ${CMAKE_CURRENT_SOURCE_DIR}/Middlewares/PN7160/App/*.c
    ${CMAKE_CURRENT_SOURCE_DIR}/Middlewares/PN7160/NfcLibrary/NxpNci20/src/*.c
    ${CMAKE_CURRENT_SOURCE_DIR}/Middlewares/PN7160/NfcLibrary/NdefLibrary/src/*.c
)

# USB CDC comes from the CubeMX-generated ST USB_DEVICE stack (USB_DEVICE/ +
# Middlewares/ST/STM32_USB_Device_Library), wired up by cmake/stm32cubemx.

target_sources(${CMAKE_PROJECT_NAME} PRIVATE
    Core/Src/debug.c
    Core/Src/usb_vbus.c
    Core/Src/smartcard.c
    ${PN7160_SOURCES}
)

# NOTE: stm32f1xx_hal_smartcard.c is now compiled by the CubeMX-generated
# stm32cubemx driver target (because USART2 = SmartCard in .ioc). Do NOT add it
# again here: that caused a multiple-definition link error.

target_include_directories(${CMAKE_PROJECT_NAME} PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/Core/Inc
    ${CMAKE_CURRENT_SOURCE_DIR}/Middlewares/PN7160/Port
    ${CMAKE_CURRENT_SOURCE_DIR}/Middlewares/PN7160/App
    ${CMAKE_CURRENT_SOURCE_DIR}/Middlewares/PN7160/NfcLibrary/inc
    ${CMAKE_CURRENT_SOURCE_DIR}/Middlewares/PN7160/NfcLibrary/NdefLibrary/inc
    ${CMAKE_CURRENT_SOURCE_DIR}/Middlewares/PN7160/NfcLibrary/NxpNci20/inc
)

# NCI_DEBUG enables NXP NCI frame logging.
# HAL_SMARTCARD_MODULE_ENABLED is now generated into stm32f1xx_hal_conf.h by
# CubeMX (USART2 = SmartCard mode), so do NOT redefine it here (redefinition warning).
# The TDA8035 SAM HAL driver source is linked explicitly above.
target_compile_definitions(${CMAKE_PROJECT_NAME} PRIVATE
    NCI_DEBUG
)

list(REMOVE_ITEM CMAKE_C_IMPLICIT_LINK_LIBRARIES ob)

target_link_libraries(${CMAKE_PROJECT_NAME}
    stm32cubemx
)

# Produce flashable artifacts on every successful build
add_custom_command(TARGET ${CMAKE_PROJECT_NAME} POST_BUILD
    COMMAND ${CMAKE_OBJCOPY} -O ihex $<TARGET_FILE:${CMAKE_PROJECT_NAME}>
            ${CMAKE_CURRENT_BINARY_DIR}/${CMAKE_PROJECT_NAME}.hex
    COMMAND ${CMAKE_OBJCOPY} -O binary $<TARGET_FILE:${CMAKE_PROJECT_NAME}>
            ${CMAKE_CURRENT_BINARY_DIR}/${CMAKE_PROJECT_NAME}.bin
    COMMAND ${CMAKE_SIZE} $<TARGET_FILE:${CMAKE_PROJECT_NAME}>
    COMMENT "Generating .hex / .bin and printing size"
)
