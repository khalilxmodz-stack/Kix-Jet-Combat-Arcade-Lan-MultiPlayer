# KIX Jet Combat

A lightweight Android arcade jet-combat game powered by a custom C++ engine.

## Flight prototype 0.2

- Custom C++17 engine using Android NativeActivity and OpenGL ES 2.0
- Improved low-poly fighter model: fuselage, swept wings, tail planes, vertical fin, canopy and engine nozzle
- Smooth third-person chase camera with look-ahead
- Arcade flight response: pitch, bank, coordinated turning and speed-dependent control authority
- Speed simulation with throttle cruise and temporary afterburner boost
- Approximate G-load indicator based on turn loading
- Procedural island terrain, ocean and distant cloud banks
- Minimal green flight HUD with speed, altitude, G meter, reticle and afterburner control
- Landscape Android build for arm64-v8a and armeabi-v7a

## Controls

- Drag on the main screen to pitch and bank the aircraft.
- Hold the lower-right HUD control to engage afterburner.
- Release the screen to ease flight input back toward neutral.

## Technology

- C++17
- Android NDK / NativeActivity
- OpenGL ES 2.0
- CMake 3.22.1
- Gradle 8.9
- GitHub Actions

## Build

Pushes to `main` trigger the Android debug APK workflow.

Local requirements: JDK 17, Android SDK, NDK 27.0.12077973, CMake 3.22.1 and Gradle 8.9.

```bash
gradle :app:assembleDebug
```

APK output: `app/build/outputs/apk/debug/app-debug.apk`

## Roadmap

1. Flight prototype, terrain and HUD
2. Improved aerodynamic model, air brake and stall behavior
3. Weapon systems: guns, missile lock and flares
4. Additional aircraft and maps
5. LAN multiplayer

## Project

Developed by **Khalil Xmodz**.
