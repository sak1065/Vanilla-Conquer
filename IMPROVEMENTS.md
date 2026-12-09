# Red Alert improvements (`ra-improvements` branch)

[Türkçe](IMPROVEMENTS.tr.md)

Notes on the changes in this branch. They apply to VanillaRA (`vanillara`); the display
changes are for the SDL2 and SDL3 builds. Settings go in `redalert.ini` in the user data directory
(on macOS: `~/Library/Application Support/Vanilla-Conquer/vanillara/`). Every new setting
defaults to the original behaviour, except the scaler, which defaults to `sharp`.

## Gameplay

### Production queue

- Infantry, vehicles, aircraft and ships can be queued while the factory is busy: click the
  sidebar icon again. Up to 9 objects can wait per factory type.
- Shift-click queues 5 at once.
- The icon shows how many of that object are in production and waiting.
- Right-click removes the last queued one first. Once none are waiting, right-click puts
  production on hold and cancels it, as before.
- Buildings are not queued.

### Attack-move

Hold `Z` and click a destination. The selected units move there and fight the enemies they
meet on the way. While the key is held, the cursor shows whether the selection can
attack-move. The key is `KeyAttackMove` in `[SDLHotkeys]` (`[WinHotkeys]` on Windows), as a
key code.

### Health bars and pips

```ini
[Options]
HealthBars=Selected    ; Selected (original), Damaged or Always
AlwaysShowPips=no      ; cargo, ore load and other pips without selecting the object
```

Health bars of other players' objects are drawn only in cells you can see, so they don't
reveal what the shroud hides.

## Display (SDL2 and SDL3)

```ini
[Video]
Scaler=sharp           ; sharp, xbr, or an SDL scale quality: nearest, linear, best
IntegerScaling=no      ; whole-number scaling only, with borders around the game
GameScale=0            ; 1 to 8: wide view sized from the display (0 = off)
GameWidth=0            ; wide view with a fixed size, in game pixels (0 = off)
GameHeight=0
```

- **High-DPI:** on Retina displays the game is drawn at the full display resolution.
- **Sharp scaler:** the image is enlarged by a whole number with nearest-neighbour scaling,
  then smoothly to the window size. Pixels stay crisp without uneven sizes.
- **xBR scaler (`Scaler=xbr`):** smooths the edges of units, buildings, terrain and text
  instead of drawing each game pixel as a block. The image is enlarged 2, 3 or 4 times with
  the xBR pixel art scaler, then smoothly to the window size. It runs on several CPU cores and
  takes about 1-2 ms per frame on an Apple M-series Mac. Dithered textures, such as the shadows
  of buildings, get a slightly wavy look. When the window is not bigger than the game, the
  sharp scaler is used instead.
- **Wide view:** during play the game screen can be larger than 640x400, so more of the
  battlefield is visible. The sidebar moves to the right edge of the screen.
  - `GameWidth`/`GameHeight` set the size directly, from 640x400 up to 2560x1600.
  - `GameScale` sizes it from the display or window instead, so objects keep the same size
    on screen: game size = display size in points / scale. For example, `GameScale=2` on a
    1512x982 display gives a 752x490 game screen.
  - `GameWidth`/`GameHeight` take priority when they are set.
  - The wide view is only used in single-player and skirmish games. Menus, movies and
    network games stay at 640x400. On maps smaller than the view, the rest of the view is
    black.

## Translated mission texts

```ini
[Language]
Language=Turkish       ; English (default, from the game data) or Turkish
```

- The campaign's mission briefings (`MISSION.INI`) and mission messages (`TUTORIAL.INI`) are
  read from `lang/mission_tr.ini` and `lang/tutorial_tr.ini`. Menus, unit names and other
  interface texts stay in English.
- The files are looked for in this order: `lang/` in the user data directory, in the game
  data directory and next to the program, and on macOS in the application bundle
  (`Contents/Resources/lang`). So an edited copy in the user data directory takes precedence
  over the one that comes with the game.
- Format (UTF-8):
  - A briefing's section is named after its scenario file, e.g. `[SCG01EA]`. Its lines are
    joined with spaces, and `@` starts a new line. Keep a briefing under about 500 characters.
  - Messages are numbered entries in `[Tutorial]`, at most 127 characters each.
  - Don't use `;`: it starts a comment.
- The letters ı, İ, ş, Ş, ğ and Ğ, which the game font lacks, are built from similar letters
  of the same font and added to a copy of `GRAD6FNT.FNT`, at their code page 857 positions.
  ç, ö, ü, â, î and û are already in the font. Other characters the font lacks appear as `?`.

## Network and robustness

- Multiplayer events from other players are checked before they are executed: house ID,
  production IDs, mission and targets. Malformed packets are ignored.
- Fixes for problems found with AddressSanitizer and UndefinedBehaviorSanitizer, such as the
  PKStraw/PKPipe destructors and `1L << type` shifts (now `Structure_Flag()`).
- Text drawing skips character codes that the font has no glyph for. None of the game fonts
  has tables for all 256 codes, so such characters (for example in network chat) used to be
  read from past the end of the font.

## Code updates

- **SDL3:** the game can be built with SDL3 instead of SDL2, with `-DSDL3=ON`. The SDL3 backend
  has the same display features (high-DPI, the sharp and xBR scalers, wide view, integer
  scaling, the hardware and software cursor) and the same keyboard, mouse and gamepad handling.
  The settings stay the same; SDL3 uses the same key codes as SDL2. SDL2 stays the default,
  because the CI images and many Linux distributions do not have SDL3 yet. (On macOS,
  Homebrew's SDL2 is already a compatibility layer that runs on SDL3.)
- The xBR scaler gives opaque pixels. Before, their alpha byte was 0, which some window systems
  can show as transparent.
- The code is built as C++17. The `register` keyword, which C++17 no longer accepts, was
  removed.
- All compiled code (Red Alert, Tiberian Dawn, the common code, the tools and the remaster DLL
  code) uses `snprintf`/`vsnprintf` instead of `sprintf`/`vsprintf`. The size is that of the
  destination array, or the allocated size for buffers made with `new`. Text that does not fit
  is cut short instead of being written past the end of the buffer, and the macOS compiler no
  longer warns about `sprintf` (about 300 warnings). Calls in code that is never compiled
  (`#if 0` blocks, the old Westwood Online code) were left unchanged.
- The functions that build the INI lines of team types and triggers (Red Alert) and the
  scenario file names (Tiberian Dawn) now take the size of the buffer.
- Tiberian Dawn: the credits box of the network dialog holds 4 digits. Credits above 9999 (the
  null-modem dialog allows 10000) are now limited to 9999. Before, the number was written one
  byte past the end of the box's buffer.
- Both games: save descriptions are handled more safely.
  - Selecting a game in the Save dialog copied its list text, such as "(Allies) " plus the
    description, into a 40 or 44 byte buffer without a limit. A 39-character description
    already overflowed it in Red Alert. Now the "(...)" prefix is skipped first, and the
    copy is limited and cut to the 39 characters that the edit box takes.
  - The save list reads each save file's description more safely. A damaged save file whose
    description is shorter than 2 characters, or has no end, no longer makes the game read or
    write outside the description buffer. If the file cannot be read, the list gets an empty
    description instead of leftover memory.
  - Saving cuts the description to 40 characters, so that the CR/LF and the end bytes always
    fit. In Tiberian Dawn, a description of 41 or more characters wrote the CTRL-Z byte one
    byte past the buffer, and leftover stack bytes were written to the save file.
  - The "Empty slot" and "(old)" list texts are copied with a size limit too, so a long
    translation cannot overflow a list entry.
- `strtrim` (common code) wrote one byte past the end of a string that held only whitespace.
  Such a string now just becomes empty. This also protects the INI and line-reading code,
  which use `strtrim` too.

## macOS app

`tools/macos/make_app.sh` builds `build-app/VanillaRA.app`: a Release build with SDL3 and
OpenAL (openal-soft) from Homebrew. The libraries and the icon are inside the app, so it runs
without the build folder. With `--install` the app is also copied to `~/Applications`. The
script needs the Xcode command line tools, CMake, and `brew install sdl3 openal-soft`. The app
is signed only for the Mac it was built on.

## Development aids

These are compiled only with `-DVC_DEV_TOOLS`, and are controlled by environment variables:

| Variable | Effect |
| --- | --- |
| `VC_CAPTURE_DIR` | Saves a screenshot (BMP) to this directory at regular intervals. |
| `VC_CAPTURE_INTERVAL` | Seconds between screenshots (default 5). |
| `VC_NOMOVIES` | Skips all movies. |
| `VC_SCENARIO` | Starts this mission, for example `SCG05EA.INI`. |
| `VC_SHOW_BRIEFING` | Always shows the briefing when a mission starts. |
