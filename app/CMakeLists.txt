# SPDX-License-Identifier: MIT
# WeatherBerry (BB10 weather app, Open-Meteo).
# Built in CI with ghcr.io/xiazy/blackberry10-toolchain (bb10-build, BB10_CONFIGURATION=Device-CMake).
cmake_minimum_required(VERSION 3.20)
project(weatherberry LANGUAGES C CXX)
set(CMAKE_C_STANDARD 99)
set(CMAKE_C_EXTENSIONS ON)
set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/arm/o.le-v7-g")
include(BB10Qt4)

# Mbed TLS (Apache-2.0), fetched by .github/scripts/fetch-mbedtls.sh into 3rdparty/mbedtls (pinned tag).
# BB10's system TLS cannot talk to many current servers; this gives TLS 1.2 + 1.3.
set(MBEDTLS_DIR "${CMAKE_CURRENT_SOURCE_DIR}/3rdparty/mbedtls")
if(NOT EXISTS "${MBEDTLS_DIR}/library/ssl_tls.c")
    message(FATAL_ERROR "Mbed TLS missing: run .github/scripts/fetch-mbedtls.sh")
endif()
file(GLOB MBEDTLS_SOURCES "${MBEDTLS_DIR}/library/*.c")
add_library(mbedtls_bundled STATIC ${MBEDTLS_SOURCES})
target_include_directories(mbedtls_bundled PUBLIC "${MBEDTLS_DIR}/include" PRIVATE "${MBEDTLS_DIR}/library")

# Shared by the app and its background program.
add_library(warningcore STATIC src/WatchList.cpp src/HungaroMet.cpp src/AlertParser.cpp src/TlsHttp.cpp)
target_include_directories(warningcore PUBLIC src)
target_link_libraries(warningcore PUBLIC mbedtls_bundled)

qt4_wrap_cpp(MOC_SOURCES src/WeatherClient.h src/AlertClient.h src/Feedback.h src/BackgroundTimer.h)
add_executable(weatherberry src/main.cpp src/WeatherClient.cpp src/AlertClient.cpp src/Feedback.cpp src/LogScrub.cpp src/BackgroundTimer.cpp src/MeteoAlarm.cpp ${MOC_SOURCES})
target_link_libraries(weatherberry PRIVATE warningcore
    bbcascades bbdevice bbplatform bbsystem bbdata bb QtDeclarative QtScript QtSvg QtSql QtXmlPatterns QtGui QtNetwork QtLocationSubset wifi z socket QtCore)

qt4_wrap_cpp(HEADLESS_MOC src/HeadlessRunner.h)
add_executable(weatherberry-headless src/headless.cpp src/HeadlessRunner.cpp src/WarningCheck.cpp src/AlertNotify.cpp ${HEADLESS_MOC})
target_link_libraries(weatherberry-headless PRIVATE warningcore
    bbplatform bbsystem bbdata bb QtDeclarative QtScript QtSvg QtSql QtXmlPatterns QtGui QtNetwork z socket QtCore)
