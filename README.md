# KIX Jet Combat

Lightweight Android arcade jet combat built with a custom C++17 engine, Android NativeActivity and OpenGL ES 2.0.

## Prototype 0.5

- Four selectable camera fields of view: 50°, 62°, 75° and 88°
- HUD Guide overlay explains the flight and combat instruments
- Direct touch-to-fly steering inspired by War Thunder Mobile; no joystick
- Large green terrain, blue sky, clouds and a long airport runway
- Airport ground start, throttle acceleration and pitch-up takeoff
- Landing gear can be raised and lowered; wheels are rendered on the aircraft
- Terrain collision and crash/restart state
- Airspeed progress bar with percentage
- Speed in km/h, altitude in metres, G-load, missile/flare inventory, target range, lock state and incoming missile warning
- Afterburner, guided missile and flare countermeasure prototypes

## Controls

- **Steer:** touch and drag anywhere outside the action buttons. Drag up/down to pitch and left/right to bank/turn.
- **SET:** open camera settings. Tap to cycle FOV: 50°, 62°, 75°, 88°.
- **INFO:** open the HUD Guide. Tap outside it to close.
- **GEAR:** toggle landing gear up/down.
- **FIRE:** launch a missile after target lock.
- **BOOST:** hold for afterburner.
- **FLARE:** deploy defensive decoys.
- **Restart:** after a crash, tap the screen.

## HUD guide

- **SPD / KMH:** airspeed in kilometres per hour.
- **SPD%:** current speed as a percentage of the 255 km/h arcade maximum; the bar fills as speed increases.
- **ALT / M:** altitude above the game's reference level, in metres.
- **G:** approximate acceleration load during a turn.
- **MSL:** guided missiles remaining.
- **FLR:** flare deployments remaining.
- **AB:** afterburner state.
- **RNG:** distance to the training target.
- **LOCKING / LOCK:** target alignment progress and completed missile lock.
- **WARN:** incoming training missile warning.
- **FOV:** camera field of view. A lower number gives a narrower, more zoomed-in view; a higher number shows more surroundings.
- **GEAR:** landing gear state. Lower it for landing; raise it after takeoff to reduce visual drag.
- **Centre reticle:** aircraft forward reference.

## Airport, takeoff and landing

The aircraft starts on the runway with its landing gear down. Let the aircraft accelerate, then drag upward to pitch the nose up and take off once it has enough speed. Raise the landing gear after leaving the runway. For landing, line up with the runway, lower the gear and reduce speed. Hitting the terrain causes a crash; tap the screen to restart at the airport.

## Technology

- C++17, Android NDK, NativeActivity
- OpenGL ES 2.0
- CMake 3.22.1, Gradle 8.9
- GitHub Actions Android APK workflow

## Build

```bash
gradle :app:assembleDebug
```

APK: `app/build/outputs/apk/debug/app-debug.apk`

Developed by **Khalil Xmodz**.
