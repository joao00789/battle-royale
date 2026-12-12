cmake_minimum_required(VERSION 3.22.1)
project(battle_royale LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Cola nativa do NDK (ponte entre NativeActivity e nosso main)
set(APP_GLUE_DIR ${ANDROID_NDK}/sources/android/native_app_glue)
add_library(native_app_glue STATIC ${APP_GLUE_DIR}/android_native_app_glue.c)
target_include_directories(native_app_glue PUBLIC ${APP_GLUE_DIR})

file(GLOB_RECURSE BR_SOURCES CONFIGURE_DEPENDS
    ${CMAKE_CURRENT_SOURCE_DIR}/engine/*.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/game/*.cpp)

add_library(battleroyale SHARED ${BR_SOURCES})
target_include_directories(battleroyale PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/engine ${CMAKE_CURRENT_SOURCE_DIR}/game)
target_compile_options(battleroyale PRIVATE -Wall -Wextra -O2)
target_link_libraries(battleroyale native_app_glue android EGL GLESv3 log)
target_link_options(battleroyale PRIVATE -u ANativeActivity_onCreate -Wl,-z,max-page-size=16384)
