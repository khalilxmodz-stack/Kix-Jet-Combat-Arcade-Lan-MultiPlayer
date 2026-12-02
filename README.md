# KIX Jet Combat

A lightweight Android arcade jet-combat game built with a custom C++ engine.

## Current prototype

- Native Android application using Android NDK and NativeActivity
- OpenGL ES 2.0 rendering
- Procedural low-poly placeholder jet
- Landscape third-person flight prototype
- Touch-drag flight input: drag up/down for pitch and left/right for bank
- GitHub Actions debug APK build

## Technology

- C++17
- Android NDK
- Android NativeActivity + native_app_glue
- OpenGL ES 2.0
- CMake and Gradle
- GitHub Actions

The first prototype uses Android's native app glue directly to keep the runtime small. SDL can be evaluated later if a cross-platform desktop build is added.

## Build

The GitHub Actions workflow builds a debug APK on pushes to `main` and manual workflow dispatch.

Local requirements: JDK 17, Android SDK, NDK 27.0.12077973, CMake 3.22.1 and Gradle 8.9.

```bash
gradle :app:assembleDebug
```

APK output:

```
app/build/outputs/apk/debug/app-debug.apk
```

## Controls

- Touch and drag anywhere on the screen.
- Drag left/right to bank the aircraft.
- Drag up/down to pitch the aircraft.
- Release to smoothly return the control input toward neutral.

## Roadmap

1. Flight prototype and touch controls
2. Arcade flight physics, throttle and air brake
3. Camera follow and HUD
4. Weapons, missile lock and flares
5. Maps and aircraft selection
6. LAN multiplayer

## Project

Developed by **Khalil Xmodz**.
