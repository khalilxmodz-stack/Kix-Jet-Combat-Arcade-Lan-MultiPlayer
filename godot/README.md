# KIX Jet Combat — Godot 4

The Godot project lives in this folder alongside the original native C++ prototype. The C++ app is preserved.

## Current flight and combat features

- F-16 fighter model loaded from `godot/models/`
- Distant chase camera with independent touch-look orbit and two chase distances
- Large green terrain tile that follows the aircraft to create an endless-ground effect
- Fixed airport runway with centre and edge markings
- Improved flight model: acceleration, aerodynamic drag, speed-dependent lift, gravity, stall response, pitch, roll and coordinated turns
- Enemy fighter AI that follows the player's flight path and launches guided missiles
- Target acquisition and timed missile lock when the enemy is in front of the aircraft
- Player guided missiles, enemy health and aircraft damage
- Flares that divert incoming enemy missiles
- Mobile HUD for speed, altitude, throttle, aircraft health and target lock
- Touch controls for flight, throttle, landing gear, camera, missile launch, flares and restart
- Basic takeoff, runway landing and ground-impact checks

## Mobile controls

- **Left virtual stick:** pitch and bank the aircraft
- **Drag on the right half:** orbit the chase camera independently
- **THROTTLE + / -:** increase or decrease engine power
- **GEAR:** toggle landing gear
- **CAMERA VIEW:** change field of view and chase distance
- **FIRE MISSILE:** launch after the target lock reaches 100%
- **FLARES:** deploy countermeasures against incoming enemy missiles
- **RESTART:** restart after landing or destruction

## Android compatibility

The Android export preset is configured for both `armeabi-v7a` (32-bit ARM) and `arm64-v8a`. The Compatibility renderer is used for broader device support.

## Validation

GitHub Actions imports the project and exports the Android debug APK. A successful automated export confirms the project can be imported and packaged; it does not replace testing on a physical phone. Flight balance, touch layout and performance still need real-device playtesting.
