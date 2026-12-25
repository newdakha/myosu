# myosu

A lightweight personal client for osu!standard beatmaps on Windows, written in C with raylib.

> Fan project, not affiliated with osu!, ppy or McOsu. No beatmaps or skins are included.

## Features

- `.osz` beatmaps and `.osk` skins: just drag and drop them into the window
- Background video (requires `ffmpeg.exe` next to the app)
- Mods: EZ, HR, HD, DT, HT, NF, Auto
- Map search, local high scores, music preview
- Hit error bar, UR, grades, break skipping, quick retry
- Uncapped FPS and an animated interface

## Getting started

1. Put `myosu.exe` in its own folder and run it.
2. Drag your beatmaps and skins into the window.
3. Pick a map and press Enter.

The in-game interface is currently in Russian.

## Controls

| Key | Action |
|---|---|
| Z / X, mouse buttons | Hit |
| Space | Skip break |
| R | Retry |
| Esc | Pause / back |
| Q (while paused) | Quit the map |
| F2 | Random map |
| F11 | Fullscreen |
| ← → (map list) | Offset |

## Building

You need MinGW-w64, [raylib 5.5](https://github.com/raysan5/raylib/releases/tag/5.5) (`win64_mingw-w64`) and [miniz 3.0.2](https://github.com/richgel999/miniz/releases/tag/3.0.2). Extract them into `raylib` and `miniz` folders next to the sources.

```bash
x86_64-w64-mingw32-windres app.rc app.o
x86_64-w64-mingw32-gcc -O2 -s -static -mwindows main.c video.c miniz/miniz.c app.o \
  -Iraylib/include -Iminiz raylib/lib/libraylib.a \
  -lopengl32 -lgdi32 -lwinmm -o myosu.exe
```

## Limitations

- osu!standard only
- No stacking, slider ticks, replays or `skin.ini` support
- Score and accuracy differ from the original game

## Roadmap

- [ ] Raw input and sensitivity
- [ ] Slider ticks and stacking
- [ ] `skin.ini` support

## Credits

[raylib](https://www.raylib.com/) and [miniz](https://github.com/richgel999/miniz).
