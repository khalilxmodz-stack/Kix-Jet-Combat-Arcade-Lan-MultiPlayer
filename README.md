# KIX Jet Combat

Portrait-mode 2D top-down jet combat prototype built with a custom C++17 engine, Android NativeActivity and OpenGL ES 2.0.

## Prototype 2D — Flight foundation

- Native portrait phone screen (not landscape).
- Top-down fighter aircraft with 360-degree heading and arcade flight movement.
- Procedural green terrain grid and a runway.
- Virtual touch joystick for steering.
- Free-look camera: drag the open play area to pan the camera; camera smoothly follows the aircraft when not being dragged.
- BOOST afterburner, AIRBRAKE and FLAPS touch controls.
- Live airspeed readout and speed progress bar.
- FIRE and FLARE prototype buttons with inventory counters.

## Controls

- **Joystick (bottom-left):** steer left/right; vertical axis is reserved for later flight/combat controls.
- **Drag open area:** move the camera view independently.
- **BOOST:** hold to accelerate toward maximum speed.
- **AIRBRAKE:** hold to reduce speed.
- **FLAPS:** hold to improve turning authority while limiting top speed.
- **FIRE:** prototype missile action and inventory counter.
- **FLARE:** prototype defensive countermeasure and inventory counter.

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
