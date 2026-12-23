# Porag Football 1.3.0

3D football game in C++ (SDL2 + OpenGL) for Linux. 11v11 (4-4-2 formation), Porag (green) vs Visitors (red), AI opponents and goalkeepers, English voice commentary.

## What's new in 1.3.0
- Real 3D player model: every player, goalkeeper and the referee now uses a human 3D model (decimated from a 215k-triangle GLB to about 4.5k triangles per player so 22 players run smoothly on integrated graphics), coloured in code by body region (skin, jersey, shorts, socks, boots, hair) with team kits, yellow goalkeepers, black-kit referee and shirt numbers.
- Procedural animation: legs and arms swing while running, right-leg kick pose when shooting/passing, arms-up goal celebration, referee raises the card. The source model had no texture or animation, so movement is code-driven and stylised, not eFootball realism.
- All 1.2.0 gameplay kept: 11v11, rules, AI, camera modes, Easy default, commentary.

## What's new in 1.2.0
- Full 11v11: 11 players per team in a real 4-4-2 formation (goalkeeper, 4 defenders, 4 midfielders, 2 forwards) on a bigger pitch, with role-based AI positioning.
- TV broadcast camera movement: smooth pan and zoom following the ball and attack direction, zoom in near the goals, zoom out in midfield, goal celebration close-up, set-piece camera for free kicks/penalties/corners, and a slow stadium orbit in the menu. Press V to switch Broadcast / Wide / Close.
- All 1.1.0 rules, commentary, difficulty and shoot fixes kept.

## What's new in 1.1.0
- Much more realistic players: human proportions, faces, varied skin tones, hairstyles and heights, detailed kits with shirt numbers, socks and boots, smoother run/kick animation, soft shadows, and a referee who shows cards.
- Realistic stadium: grass texture, floodlights, crowd stands with roof and banners, ad boards, corner flags, netted goals, pentagon-pattern ball.
- Real football rules: offside, fouls with free kicks, penalty kicks, throw-ins, corner kicks, goal kicks, yellow/red cards (second yellow = sent off), half-time and full-time.
- Shoot fixed and scoring made fairer: Space/K/L shoot reliably (the shooter no longer instantly re-possesses his own shot), aim assist to the far corner, stronger flatter shots, first-time shots on loose balls.
- Difficulty setting: Easy (default), Normal, Hard — press D in the menu. Match length 3/6/10 minutes — press 1/2/3.

## Install
    sudo apt install ./porag-football_1.3.0_amd64.deb
Then run `porag-football` or open "Porag Football" from the app menu.

## Controls
- WASD / Arrow keys: move
- Shift: sprint
- X: pass (tackle when defending — hard tackles can foul!)
- Space / K / L: shoot
- C: switch player
- V: camera (Broadcast / Wide / Close)
- P: pause, Enter: play, H: controls, D: difficulty, 1/2/3: match length, Esc: quit

Single player vs AI. Online multiplayer is not included (it needs a game server). Players are stylised 3D men, not photorealistic eFootball/FC models, so it runs smoothly on weak PCs with integrated graphics.

## Build from source
Needs g++, libsdl2-dev, libgl1-mesa-dev. Run `make`.
