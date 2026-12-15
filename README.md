# Porag Football 1.0.0

3D football game in C++ (SDL2 + OpenGL) for Linux. 7v7, Porag (green) vs Visitors (red), AI opponents and goalkeepers, English voice commentary.

## Install
    sudo apt install ./porag-football_1.0.0_amd64.deb
Then run `porag-football` or open "Porag Football" from the app menu.

## Controls
- WASD / Arrow keys: move
- Shift: sprint
- X: pass (tackle when defending)
- Space: shoot
- C: switch player
- P: pause, Enter: play, H: controls, Esc: quit

Match length: 3 minutes. Single player vs AI. Online multiplayer is not included in this version (it needs a game server).

## Build from source
Needs g++, libsdl2-dev, libgl1-mesa-dev. Run `make`.
