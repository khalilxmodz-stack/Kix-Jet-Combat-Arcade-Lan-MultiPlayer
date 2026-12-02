# KIX Jet Combat — Godot migration

This is the new Godot 4 project, kept alongside the original native C++ prototype so the working version is not lost.

## Open the project
Open the `godot/` folder with Godot 4.3 or newer. The project uses the Compatibility renderer (OpenGL) for broad Android device support.

## Current migration prototype
- Procedural placeholder jet and chase camera
- Green terrain and marked airport runway
- Touch-drag flight steering
- Speed/altitude HUD and speed percentage bar
- Landing-gear toggle
- Camera FOV cycling
- Crash/restart state

## Planned next
Import the user's OBJ/MTL aircraft model, then implement proper flight dynamics, missile targeting, missiles, flares, sound and Android export automation.

The original C++/NativeActivity Android app remains in the repository and is not replaced yet.
