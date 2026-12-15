# Porag Football 1.1.0

3D football game in C++ (SDL2 + OpenGL) for Linux. 7v7, Porag (green) vs Visitors (red), AI opponents and goalkeepers, English voice commentary.

## What's new in 1.1.0
- Much more realistic players: human proportions, faces, varied skin tones, hairstyles and heights, detailed kits with shirt numbers, socks and boots, smoother run/kick animation, soft shadows, and a referee who shows cards.
- Realistic stadium: grass texture, floodlights, crowd stands with roof and banners, ad boards, corner flags, netted goals, pentagon-pattern ball.
- Real football rules: offside, fouls with free kicks, penalty kicks, throw-ins, corner kicks, goal kicks, yellow/red cards (second yellow = sent off), half-time and full-time.
- Shoot fixed and scoring made fairer: Space/K/L shoot reliably (the shooter no longer instantly re-possesses his own shot), aim assist to the far corner, stronger flatter shots, first-time shots on loose balls.
- Difficulty setting: Easy (default), Normal, Hard — press D in the menu. Match length 3/6/10 minutes — press 1/2/3.

## Install
    sudo apt install ./porag-football_1.1.0_amd64.deb
Then run `porag-football` or open "Porag Football" from the app menu.

## Controls
- WASD / Arrow keys: move
- Shift: sprint
- X: pass (tackle when defending — hard tackles can foul!)
- Space / K / L: shoot
- C: switch player
- P: pause, Enter: play, H: controls, D: difficulty, 1/2/3: match length, Esc: quit

Single player vs AI. Online multiplayer is not included (it needs a game server). Players are stylised 3D men, not photorealistic eFootball/FC models, so it runs smoothly on weak PCs with integrated graphics.

## Build from source
Needs g++, libsdl2-dev, libgl1-mesa-dev. Run `make`.
