cmake_minimum_required(VERSION 3.22.1)
project(kixjet LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_library(native_app_glue STATIC
    ${ANDROID_NDK}/sources/android/native_app_glue/android_native_app_glue.c
)
target_include_directories(native_app_glue PUBLIC
    ${ANDROID_NDK}/sources/android/native_app_glue
)

add_library(kixjet SHARED main.cpp)
target_include_directories(kixjet PRIVATE
    ${ANDROID_NDK}/sources/android/native_app_glue
)

target_link_libraries(kixjet
    native_app_glue
    android
    log
    EGL
    GLESv2
)
