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

The HUD now draws the touch zones directly over the game:

- **Lower-left joystick (MOVE):** drag up/down to pitch and left/right to bank.
- **Right side (LOOK):** drag in the open area to orbit the chase camera around the aircraft.
- **FIRE button:** launch a guided missile after the training target is locked.
- **BOOST button:** hold for afterburner.
- **FLARE button:** deploy three decoys to distract a nearby incoming missile.

The camera follows behind and above the aircraft with smooth movement. The training island is now a broad green landscape beneath the flight path. Speed, altitude, G-load and weapon counts remain visible in the HUD.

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
