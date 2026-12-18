# floatlock — floating-digit lock screen

[![The code 314159 is entered: the owner's phone shows the real digits, the bystander's phone shows decoys](docs/demo.gif)](https://novikovaleks.github.io/floatlock/web/)

**[Try it in your browser](https://novikovaleks.github.io/floatlock/web/)**: it
works on a phone too, with touch.

A lock screen prototype. Digits 0–9 rise from the depths of the screen at
random spots and sizes, then fade away. To unlock, tap the digits of your
code in order, wherever you catch them. Each accepted digit flashes green
before it disappears. Green means "accepted", not "correct": the code is
checked only once it is complete, so a wrong digit is never revealed.

The window shows two phones: **left** is what the owner sees, **right** is
what someone beside the owner sees. There are two screen modes.

- **Hybrid digits** (default, works on any ordinary screen). Each digit is a
  hybrid image: the fine detail of the real digit on top of a blurred decoy
  digit. Up close the eye resolves the fine detail and reads the real digit.
  From further away the fine detail is lost and only the decoy remains. The
  right phone shows the owner's own screen with detail reduced by
  `distance / 0.35 m` (the owner looks from about 35 cm), so the bystander
  view is computed, not drawn by hand.
- **Owner-only screen** (simulated). A screen that lights up for the owner
  only; the bystander sees nothing but finger touches. This needs special
  hardware, such as the per-pixel privacy displays that appeared in 2026.

Interface languages: English (default), Dutch, German, French, Russian.

### Limits of the hybrid mode

- The bystander model is simplified: it only shrinks detail with distance.
  Whether real people at a given distance read the decoy has to be tested on
  a real phone with real people, as the IllusionPIN authors did.
- Bigger digits need a bigger distance. The parameters favour a sharp
  picture for the owner, because this is a demo: at 1 m the smaller digits
  already show their decoys, while the biggest ones are still partly
  readable. From about 2 m all digits show decoys.
- Digits are never drawn smaller than 40 px in this mode, otherwise even the
  owner sees the decoy.
- A decoy is picked from the 4 digits least similar in shape to the real one
  (for example, never 8 for a real 3), otherwise the blurred decoy "fills in"
  the real digit. An attacker who knows this rule narrows each digit down to
  about 4 candidates, roughly 4,000 for a 6-digit code.

## What it protects against

| Attack | Ordinary PIN pad | floatlock |
|---|---|---|
| Finger smudges on the glass | reveal the keys | reveal nothing: digits are in new places every time |
| Filming the hand from a distance | reveals the code | reveals nothing: finger movements differ every time |
| Looking at the screen from a distance | reveals the code | hybrid digits show decoys instead (see the limits below) |
| Looking at the screen from up close | reveals the code | still reveals it; only an owner-only screen would stop this |

## Build

You need CMake, a C++17 compiler and X11/OpenGL headers. CMake downloads
[raylib](https://www.raylib.com/) by itself.

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
./build/floatlock                  # demo code 314159
./build/floatlock 2580             # your own 4–8 digit code
./build/floatlock --lang de        # en, nl, de, fr, ru
./build/floatlock --dist 2         # bystander 2 m away (0.5–3)
./build/floatlock --private        # start in the owner-only screen mode
```

The GIF above is recorded by the program itself: with `--record`, a
"ghost finger" enters the demo code and every frame is saved as a PNG.

```bash
./build/floatlock --record frames
ffmpeg -framerate 20 -i frames/frame%04d.png -vf "fps=12,crop=800:850:30:0,split[a][b];[a]palettegen=max_colors=128:stats_mode=full[p];[b][p]paletteuse=dither=none:diff_mode=rectangle" docs/demo.gif
```

Controls: click to tap a digit, `S` switches the phone style, `L` switches
the language, `H` switches the screen mode, `+`/`-` change the bystander
distance, `Esc` quits.

## Web version

[web/index.html](web/index.html) is the same prototype in JavaScript. It runs
in any browser (also on a phone, with touch) and adds sliders for how the
digits rise. "Copy settings" copies the values as C++ constants for the top
of [src/main.cpp](src/main.cpp). The live copy at
<https://novikovaleks.github.io/floatlock/web/> is served by GitHub Pages
straight from this repository.

## Idea disclosure

[DISCLOSURE.md](DISCLOSURE.md) describes the method in detail, with its
variations, so that the idea is public prior art.

Independent archives show when the project was first published,
on 18 December 2026:

- Wayback Machine:
  [repository page](https://web.archive.org/web/20261218105907/https://github.com/novikovaleks/floatlock),
  [DISCLOSURE.md](https://web.archive.org/web/20261218105933/https://github.com/novikovaleks/floatlock/blob/96af0f895849f96c5e5273207f1bc507b1b5323e/DISCLOSURE.md).
- Software Heritage, first commit:
  [swh:1:rev:96af0f895849f96c5e5273207f1bc507b1b5323e](https://archive.softwareheritage.org/swh:1:rev:96af0f895849f96c5e5273207f1bc507b1b5323e).
- Zenodo, release v0.1.2:
  [doi:10.5281/zenodo.25380361](https://doi.org/10.5281/zenodo.25380361).
  All versions: [doi:10.5281/zenodo.25380360](https://doi.org/10.5281/zenodo.25380360).

## Related work

- [IllusionPIN](https://arxiv.org/abs/1708.06508) (NYU, 2017): a keypad drawn
  as a hybrid image, so one layout is visible up close and another from afar.
- SwiPIN, HapticLock: random gestures and a random starting digit.

## License

Copyright 2026 Aleksandre Novikov.

The code is source-available under the
[PolyForm Small Business License 1.0.0](LICENSE.md). In short, and the
license text is what counts:

- A company may use, change and share the code for free if it has fewer
  than 100 people (employees and contractors together) and less than
  1,000,000 US dollars (2019 dollars, adjusted for inflation) of revenue in
  the previous tax year.
- Bigger companies need a commercial license. Write to
  [novikovaleks@outlook.be](mailto:novikovaleks@outlook.be).

This is not an open-source license in the OSI sense, because it does not
allow every use for free.
