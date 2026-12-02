# KIX Jet Combat — Godot 4 project

The Godot project lives in this folder alongside the original native C++ prototype. The C++ app is preserved and is not replaced.

## Open the project

Open the `godot/` folder with Godot 4.4.1 or newer. The project uses the Compatibility renderer (OpenGL) for broad Android support.

## Current F-16 flight prototype

- Loads the F-16 GLB from `godot/models/`
- Green terrain, distant hills, and a marked runway
- Fixed-step flight simulation with throttle, speed, lift, pitch, roll and coordinated turning
- Runway start, takeoff gate, ground-impact detection and basic runway landing checks
- Left virtual joystick for aircraft control
- Drag on the right side of the screen to orbit the chase camera independently
- Throttle increase/decrease, landing gear, camera reset/FOV and restart controls
- Live speed, altitude and throttle HUD

## Mobile controls

- **Left stick:** push up to raise the nose; left/right to bank and turn
- **Right side drag:** look around the aircraft
- **THROTTLE + / -:** change engine power
- **GEAR:** toggle landing gear
- **RESET VIEW:** reset camera direction and cycle FOV
- **RESTART FLIGHT:** restart after a crash or landing

## Validation

The `.github/workflows/godot-check.yml` workflow imports the GLB and launches the main scene headlessly with Godot 4.4.1. This checks project/script loading, but does not replace testing on a real Android device.

## Next development

Missile lock, missile launch, flares, aircraft audio, improved world/terrain and Android APK export are still to be implemented.
