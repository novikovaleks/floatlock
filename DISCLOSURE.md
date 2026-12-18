# Technical disclosure: floating-symbol code entry

This document describes the ideas behind floatlock in enough detail for a
skilled person to build them. It is published so that these ideas are
public prior art and cannot be patented as new inventions by anyone after
the date of publication.

- Author: Aleksandre Novikov ([novikovaleks](https://github.com/novikovaleks)).
- First written: 18 December 2026.
- Reference implementation in this repository: [src/main.cpp](src/main.cpp)
  (C++) and [web/index.html](web/index.html) (JavaScript).
- Parts 1 and 2 are implemented. Parts 3 and 4 and the variations are
  described but not built.

## 1. Code entry with floating symbols (implemented)

### 1.1 What the user sees

The lock screen has an input area with no fixed keys. Symbols of the code
alphabet (in the reference implementation, the digits 0–9) keep appearing
in the input area. Each appearance, called an instance below, has a random
position and a random size. It rises to the surface, stays for a while and
sinks back. To enter the code, the user touches, in order, any visible
instance of each symbol of the code. The same symbol can be visible several
times at once and keeps coming back, so the user never waits long for it.

### 1.2 Spawning

- A new instance appears every T_spawn seconds (0.22 s).
- The symbol is taken from a "bag" that holds every symbol of the alphabet
  once, in random order. When the bag is empty, it is refilled and shuffled.
  Every symbol therefore appears at least once in every N consecutive
  instances (N is the size of the alphabet), and the order still reveals
  nothing.
- The size is uniformly random between S_min and S_max (26 px and 70 px on
  a 340 × 740 px screen).
- The position is uniformly random inside the input area. Up to 16
  positions are tried. A position is rejected if its centre is closer than
  0.55 × (size_a + size_b) to the centre of another visible instance. If all
  16 are rejected, the last one is used.

### 1.3 Life cycle of one instance

- Rise, T_rise (0.45 s): the visibility v goes from 0 to 1. The instance is
  drawn with opacity e = v²(3 − 2v) and scale 0.55 + 0.45·e, so it seems to
  come up from under the glass.
- Hold, T_hold (2.0 s): the instance is fully visible.
- Fade, T_fade (0.7 s): v goes back to 0 and the instance sinks.
- The instance is then removed.

### 1.4 Touch handling

- A touch can only select an instance that is not yet selected and whose
  visibility is at least 0.3.
- The touch radius of an instance is r = 0.6 × its drawn size. Among the
  instances whose centre is within r of the touch point, the one with the
  smallest (d / r)² wins, where d is the distance from the touch point to
  its centre. This way overlapping instances do not steal touches from each
  other.
- A touch that selects no instance shows only a touch ripple and enters
  nothing.
- The symbol of the selected instance is appended to the entered sequence.

### 1.5 Feedback that does not reveal a wrong symbol

Every accepted touch gets the same feedback, whatever the symbol: the
selected instance flashes green for 0.4 s, grows by 25 % and fades out, and
one entry dot fills in. The entered sequence is compared with the code only
when its length equals the length of the code. On a mismatch, the dots shake
in red and clear. On a match, the device unlocks when the flash ends. So
neither an observer nor someone guessing learns which symbol was wrong.

### 1.6 Why it resists observation

The symbols are in different places every time. Finger movements, finger
smudges on the glass and a video of the hand therefore reveal nothing about
the code. To learn the code, an observer has to see the screen itself at the
moment of each touch.

### 1.7 Variations

Each variation can be combined with the method above and with the others.

- Alphabet: digits, letters, words, colours, shapes, icons, emoji, pictures
  (including the user's own photos), or a mix; codes of any length;
  passwords.
- Motion: instances drift, rotate, pulse or change size while visible, or
  move in 3D with depth and parallax. Timings and sizes are random per
  instance, adapted to the user (slower for beginners or for
  accessibility), or adapted to how fast the user enters codes.
- Selection: by touch, by gaze, by pressing a physical button or squeezing
  the device while an instance is highlighted, by pressure, or by a gesture.
- An extra secret: only instances with a property chosen by the user count,
  for example only large ones, only those of one colour, or only those that
  are rising and not sinking. Touching another instance of the right symbol
  counts as a wrong entry.
- Feedback: any colour, a vibration, a sound, or no feedback at all. A touch
  on empty space can count as a wrong entry instead of being ignored.
- Devices: phones (including foldable and tri-fold phones), tablets,
  watches, laptops, desktop screens, cash machines, payment terminals, door
  locks, safes, cars, kiosks, smart-home panels, and AR and VR headsets,
  where the symbols float in space around the user.
- Uses: unlocking a device, confirming a payment, entering a card PIN,
  approving a transaction, entering a one-time code.

### 1.8 Background of the input area

Behind the symbols, the input area shows a field of small dots ("liquid
pixels"). The dots stand in rows that run diagonally across the screen
(about 35° in the implementation, 12 px apart). A travelling wave bends
each row (amplitude 6 px, wavelength 120 px) and colours its dots: red in
the troughs, orange on the slopes and yellow on the crests, so the field
looks like rippling liquid. A second, slower wave makes each dot grow and
brighten a little. The dots around a surfacing symbol grow further,
brighten and turn yellow, as if the symbol pushed the liquid up.

Variations: other colours, row angles, wave shapes and speeds; a field
without rows; dots that are the movable pixels of part 3, so that the
ripples are physical.

## 2. Hybrid symbols: the real symbol up close, a decoy from afar (implemented)

This part builds on hybrid images (Oliva, Torralba and Schyns, SIGGRAPH 2006)
and on IllusionPIN (Papadopoulos et al., 2017,
[arXiv:1708.06508](https://arxiv.org/abs/1708.06508)), which drew a fixed
PIN pad as a hybrid image. The new part is that every floating instance is a
hybrid image with its own decoy, together with the rules below.

- Each instance has a real symbol R and a decoy symbol D. Their glyph images
  A_R and A_D (a bold font at 100 px in a 128 × 128 px tile, values 0–1)
  are combined into one image:

  L = b + k_low · blur(A_D, r_low) + k_high · (A_R − blur(A_R, r_high))

  with b = 0.06, k_low = 1.2, k_high = 1.8, r_low = 9 px and r_high = 1 px,
  where blur(·, r) is a box blur of width 2r + 1, applied three times in
  each direction. L is clipped to 0–1, multiplied by a disc with a soft
  edge (radius 0.48 of the tile) and used as the opacity of a light colour.
- Up close the eye resolves the fine detail of R and reads R. From further
  away the fine detail is lost, the blurred D dominates, and the viewer
  reads D.
- Choosing the decoy: in some pairs one symbol "contains" the other (3 and 8,
  1 and 4). In such a pair the blurred decoy fills in the missing strokes,
  and even the owner reads the decoy. So for every pair of symbols the
  containment C(a, b) = ⟨a, b⟩ / min(⟨a, a⟩, ⟨b, b⟩) is computed on the
  glyph images blurred with r = 3 px. The decoy of each instance is picked
  at random from the 4 symbols with the lowest containment with R.
- Instances are never drawn smaller than 40 px, because a smaller hybrid
  loses the detail of R and shows the decoy even to the owner. For the same
  reason hybrid instances do not grow while rising; they only fade in.
- To tune the parameters, the bystander's view is modelled from the owner's
  screen: the screen is reduced by the factor bystander distance / owner
  distance (the owner looks from 0.35 m) by repeated halving, then enlarged
  back.
- Variations: the decoy of an instance changes while it is visible; decoys
  are chosen so that they spell a plausible wrong code; the strength of the
  fine detail follows the owner's viewing distance measured by the front
  camera; hybrid symbols are switched on only when the front camera sees
  another face (see part 4).

## 3. Screens with movable pixels (concept, not built)

A screen whose pixels, or the emitters or micro-lenses above them, can each
be moved by micro-actuators: up and down along the normal of the screen
("pixels on legs"), tilted, or both. The surface can be flat like an
ordinary screen or take a relief. To the eye and to the finger it can look
and feel like a liquid surface.

Uses, alone or combined:

- (a) Owner-only screen: the light of each pixel is steered toward the
  owner's eyes, which the front camera finds by eye tracking. From other
  angles the screen looks dark or shows other content. With the floating
  symbols, a bystander sees no symbols at all, only the finger.
- (b) Vision adaptation: the relief and the emission angles are set so that
  the image is in focus for the owner's eyes without glasses (myopia,
  hyperopia, astigmatism, presbyopia), from the owner's prescription or from
  a calibration. The settings offer two modes: static pixels (an ordinary
  screen) and adaptive pixels.
- (c) Symbols that rise physically: during code entry, the floating symbols
  rise out of the surface as a relief and sink back, so they can be felt as
  well as seen, for example in the dark. Blind users can then enter the code
  by touch.
- (d) The owner-only mode and the relief are switched on only during code
  entry or while sensitive content is on the screen.

Related earlier work for this part: light-field displays for vision
correction (for example Huang, Wetzstein, Barsky and Raskar, "Eyeglasses-free
display", SIGGRAPH 2014), privacy filters and phones with per-pixel privacy
screens (2026), shape-changing displays and refreshable braille displays.

## 4. Watching for onlookers (variation, not built)

When the front camera sees more than one face, or a face behind the owner,
the lock screen can switch to hybrid symbols, make the symbols smaller,
shorten their hold time, switch a movable-pixel screen to owner-only mode,
or pause code entry.
