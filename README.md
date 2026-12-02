# KIX Jet Combat

A lightweight Android arcade jet-combat game powered by a custom C++ engine.

## Flight and combat prototype 0.3

- Custom C++17 engine using Android NativeActivity and OpenGL ES 2.0
- Low-poly fighter aircraft and smooth third-person chase camera
- Independent touch camera-look control with smoothed orbit movement
- Arcade pitch, bank, coordinated turning, speed and afterburner
- Procedural island terrain and ocean
- Flight HUD with speed, altitude, G-load, reticle and weapon indicators
- Training target with nose-alignment and timed missile lock
- Four guided player missiles with basic homing guidance
- Limited flare counter with three-decoy deployment and cooldown
- Periodic incoming enemy missile, proximity warning and flare distraction behavior
- Landscape Android build for arm64-v8a and armeabi-v7a

## Touch controls

- **Left half:** drag to pitch and bank the aircraft.
- **Upper/right half:** drag to look independently around the aircraft. Camera movement eases smoothly.
- **Lower-right:** hold to engage afterburner.
- **Lower-left, upper weapon button:** fire one guided missile. A valid target lock is required.
- **Lower-left, bottom weapon button:** deploy a burst of three flares. Flares can distract a nearby incoming missile.

The target is a built-in training target for testing the lock and missile loop. Missile guidance, countermeasures and warning logic are currently arcade prototypes, not realistic weapon simulations.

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

1. Flight and combat prototype
2. Air brake, stall behavior and improved aerodynamic model
3. Target selection, additional enemy aircraft and missile types
4. More aircraft and maps
5. LAN multiplayer

## Project

Developed by **Khalil Xmodz**.
