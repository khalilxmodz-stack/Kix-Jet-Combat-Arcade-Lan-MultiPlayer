# KIX Jet Combat

A lightweight Android arcade jet-combat game powered by a custom C++17 engine, Android NativeActivity and OpenGL ES 2.0.

## Flight prototype 0.4

- Third-person jet camera that follows the aircraft's heading, pitch and bank automatically
- Direct touch-to-fly controls inspired by War Thunder Mobile — no joystick and no separate camera-look zone
- Drag anywhere on the screen to steer the aircraft up, down, left and right
- Large rolling green terrain with a continuous green ground plane; no ocean or isolated island
- Blue sky and cloud formations positioned around the aircraft
- Arcade flight model with banked turns, stable altitude, speed and afterburner
- Expanded HUD: airspeed in km/h, altitude in metres, G-load, missile/flare counts, target range, lock progress and incoming-missile warning
- Guided training missiles and flare countermeasure prototype
- Landscape Android builds for arm64-v8a and armeabi-v7a

## Touch controls

### Flight
1. Touch and hold anywhere outside the action buttons.
2. Drag your finger upward to pitch the nose up.
3. Drag downward to pitch the nose down.
4. Drag left or right to bank and turn.
5. The chase camera follows the aircraft automatically. There is no joystick and no separate LOOK control.

### Combat
- **FIRE:** tap the lower-right FIRE button after the target lock is acquired.
- **BOOST:** hold the lower-right BOOST button for afterburner.
- **FLARE:** tap the FLARE button above BOOST to deploy decoys against an incoming training missile.

## HUD guide

- **SPD / KMH:** current airspeed converted to kilometres per hour.
- **ALT / M:** aircraft altitude in metres.
- **G:** approximate acceleration load during turns.
- **MSL:** remaining guided missiles.
- **FLR:** remaining flare deployments.
- **AB:** afterburner state.
- **RNG:** approximate distance to the training target.
- **LOCKING / LOCK:** target alignment progress and completed missile lock.
- **WARN:** a training enemy missile is approaching; use FLARE to try to distract it.
- **Centre reticle:** the aircraft's forward aiming reference.

The HUD is drawn with lightweight OpenGL line geometry to keep the renderer suitable for modest Android devices.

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

1. Improve flight handling and camera feedback
2. Add gun firing, damage and aircraft destruction
3. Add more enemy aircraft and target selection
4. Add more green maps and environmental detail
5. Implement LAN multiplayer

## Project

Developed by **Khalil Xmodz**.
