cmake_minimum_required(VERSION 3.22.1)
project(kixjet LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Compile the Android native glue directly into the shared library so
# ANativeActivity_onCreate is always exported from libkixjet.so.
add_library(kixjet SHARED
    main.cpp
    ${ANDROID_NDK}/sources/android/native_app_glue/android_native_app_glue.c
)

target_include_directories(kixjet PRIVATE
    ${ANDROID_NDK}/sources/android/native_app_glue
)

target_link_libraries(kixjet
    android
    log
    EGL
    GLESv2
)
