# Abraka Dabra: 2D Ninja

A fast 2D arcade game made with **C++, OpenGL and freeglut** for the
**Computer Graphics & Image Processing** course final project.

You are a shape shifting ninja at the bottom of the screen. Coloured shapes
fall from the sky. Move left and right, switch into the **same shape** as the
falling enemy, and catch it before the timer runs out.

![Gameplay preview](screenshots/v2_preview.png)

---

## ▶ Play online

**Play in your browser:** https://arsalman23.github.io/AbrakaDabra-2D-Ninja/

No download needed. The browser version is the **same C++ source** (`main.cpp`)
compiled to WebAssembly with [Emscripten](https://emscripten.org/). It works in
Chrome, Edge and Firefox on a PC with a keyboard. In the browser:

- The high score is saved in the browser (localStorage) instead of `highscore.txt`.
- **Exit / Esc** goes back to the main menu, because a web page cannot close itself.
- Click on the game once if the keys do not respond.

---

## Team

| Name | Student ID |
|------|------------|
| Md Abdur Rahman Salman | 231-115-045 |
| Sourav Kumar Biswas | 231-115-050 |

---

## How to play

- Three shapes fall from the top: **Cyan Triangle**, **Pink Square** and **Gold Circle**.
- Press **1 / 2 / 3** to change your ninja into the matching shape, then move under it.
- **Matching shape:** +10 points × combo, and **+2 seconds** on the timer.
- **Wrong shape:** you lose **1 life** and **5 seconds**, and the combo resets.
- Missing a shape also resets your combo.
- Every **120 points** you reach the next stage, and shapes get faster.
- The game ends when **time reaches 0** or you have **no lives** left.
- Your best score is saved in `highscore.txt`.

### Special items

| Item | Effect |
|------|--------|
| ❤ Heart | +1 life (max 5) |
| ★ Star | 3 seconds of slow motion |
| ⬢ Hexagon Boss (from stage 2) | Needs **2 hits**, each with a **different** required shape. Defeating it gives 50 × stage points and +5 seconds |

---

## Controls

| Key | Action |
|-----|--------|
| `A` / `D` or `←` / `→` | Move left / right |
| `1` | Triangle |
| `2` | Square |
| `3` | Circle |
| `Enter` or mouse click on **Start** | Start game |
| `P` | Pause / resume |
| `R` (in pause) | Restart |
| `Q` (in pause) | Back to main menu |
| `M` | Sound on / off |
| `Esc` | Exit |

The menus also work with the mouse.

---

## Features

- Real **delta-time game loop**, so the game runs at the same speed on every PC
- Smooth **shape morph** animation (polar vertex interpolation between shapes)
- **Motion trail** using alpha-blended ghost copies
- **Gradient sky** and **parallax** background layers
- Capture "pop" rings, sparks, screen shake and screen flash effects
- Combo scoring, stages, timer bar and lives
- Power-ups (Heart, Star) and a two-hit **Hexagon Boss**
- Pause menu (Resume / Restart / Main Menu / Exit)
- **High score** saved to a file, with a "NEW HIGH SCORE" message
- Sound effects generated in code at runtime (no `.wav` files needed)

### Computer Graphics concepts used

- 2D primitives: `GL_TRIANGLES`, `GL_QUADS`, `GL_TRIANGLE_FAN`, `GL_LINE_LOOP`, `GL_POINTS`
- Circle and polygon drawing with trigonometry (`sin` / `cos`)
- 2D transformations: translation, rotation and scaling
- Orthographic projection (`gluOrtho2D`)
- Alpha blending for transparency, trails and glow
- Colour interpolation for gradients
- Double buffering and timer-based animation (`glutTimerFunc`)
- Keyboard, special-key and mouse input with GLUT callbacks

---

## Requirements

- **Windows** (7 / 10 / 11)
- **MinGW g++** (32-bit), for example the one that comes with **Code::Blocks** (`codeblocks-xx.xxmingw-setup.exe`)
  - Make sure the MinGW `bin` folder is in your `PATH`, so `g++ --version` works in cmd.
- freeglut headers and libraries are **already included** in this repo (`include/` and `lib/`), so nothing else needs to be installed.

---

## Run the game (no build needed)

The repo already has a ready-made `AbrakaDabra.exe` (built statically, so it
does not need any extra DLLs).

1. Download or clone this repository.
2. Double-click **`run.bat`**
   (or open cmd in this folder and type `AbrakaDabra.exe`).

> Always run the game from this folder, because `highscore.txt` is read from
> the current folder.

---

## Build from source

Open **cmd** in the project folder and run:

```bat
build.bat
```

or type the command yourself:

```bat
g++ main.cpp -o AbrakaDabra.exe -O2 -DFREEGLUT_STATIC -I include -L lib -lfreeglut_static -lopengl32 -lglu32 -lwinmm -lgdi32 -static
```

If your g++ is **64-bit**, use the 64-bit library folder instead:

```bat
g++ main.cpp -o AbrakaDabra.exe -O2 -DFREEGLUT_STATIC -I include -L lib/x64 -lfreeglut_static -lopengl32 -lglu32 -lwinmm -lgdi32 -static
```

Then run it with `run.bat`.

### Common problems

| Problem | Fix |
|---------|-----|
| `'g++' is not recognized` | Add the MinGW `bin` folder (e.g. `C:\Program Files\CodeBlocks\MinGW\bin`) to `PATH` |
| `cannot find -lfreeglut_static` / "skipping incompatible" | Your g++ is 64-bit. Use `-L lib/x64` |
| `libstdc++-6.dll was not found` | Rebuild with the `-static` flag as shown above |

---

## Web version (how it is built)

The web build lives in two folders:

- `web/`: files used only by the browser build. `web_port.h` adds the GLUT
  bitmap fonts (original freeglut font data), Web Audio sound and the
  localStorage high score. It also turns the `glBegin` / `glEnd` calls into a
  form that WebGL can draw (one colour per vertex, thick lines as thin
  rectangles). The desktop build never includes these files.
- `docs/index.html`: the finished game, one self-contained file that GitHub Pages serves.

To rebuild it (Linux, macOS or WSL with Emscripten installed):

```sh
sh web/build_web.sh
```

### Put it online with GitHub Pages

1. Upload the `docs` folder (with `index.html` inside) to the repository.
2. On GitHub open **Settings → Pages**.
3. Under **Build and deployment**, set **Source** to *Deploy from a branch*,
   **Branch** to `main` and the folder to **`/docs`**, then press **Save**.
4. After a minute the page shows the link:
   `https://arsalman23.github.io/AbrakaDabra-2D-Ninja/`

---

## Folder structure

```
231-115-045_Final_Project/
├── main.cpp              # Full game source code (single file)
├── build.bat             # Compile the game with MinGW g++
├── run.bat               # Run the game from this folder
├── AbrakaDabra.exe       # Ready-to-run game (Windows)
├── freeglut.dll          # freeglut runtime (only for a non-static build)
├── highscore.txt         # Saved best score
├── include/              # freeglut / GLUT header files
│   └── GL/
├── lib/                  # freeglut libraries (32-bit)
│   └── x64/              # freeglut libraries (64-bit)
├── docs/
│   └── index.html        # Browser version of the game (GitHub Pages)
├── web/                  # Files for building the browser version
│   ├── web_port.h        # Fonts, sound and high score for the browser
│   ├── fg_font_data.inc  # freeglut bitmap font data
│   ├── shell.html        # Web page around the game
│   └── build_web.sh      # Emscripten build script
├── screenshots/          # Game screenshots
│   ├── v2_preview.png    # All 4 screens in one image
│   ├── menu.png
│   ├── gameplay.png
│   ├── pause.png
│   └── gameover.png
├── presentation/
│   └── Abraka Dabra 2D Ninja - FINAL.pptx
└── README.md
```

---

## Presentation

The course presentation slides are in
[`presentation/`](presentation/).

---

## Credits

- Graphics library: [freeglut](https://freeglut.sourceforge.net/) (its bitmap font data is also used by the web version, MIT/X licence)
- Web version compiled with [Emscripten](https://emscripten.org/)
- Made by Md Abdur Rahman Salman & Sourav Kumar Biswas for the Computer Graphics & Image Processing course.
