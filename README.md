# Memory Blocks

A recreation for GNOME (GTK 4, libadwaita) of *Memory Blocks* from the 1991 Symantec Game Pack by
Charles Timmerman.

The board is drawn into a pixel buffer at the original's coordinates, so everything below the menu
bar matches the original pixel for pixel; the window, menus and dialogs are native. Rules, timing
(50 ms per animation step, 200 ms before a pair disappears), scoring and the random number
generator follow the original program.

## Build

    flatpak-builder --user --install --force-clean build-dir lv.martinsz.MemoryBlocks.json
    flatpak run lv.martinsz.MemoryBlocks

For development: `meson setup build && meson compile -C build && meson test -C build`.

## Keys

| Key   | Action                                   |
|-------|------------------------------------------|
| F1    | Instructions for the current game        |
| F2    | New game                                 |
| Esc   | Minimize                                 |

## High scores

They are kept in the original's file format, in
`~/.var/app/lv.martinsz.MemoryBlocks/data/SYMGAMES.INI`. To bring old scores along, close the game
and copy `C:\WINDOWS\SYMGAMES.INI` there.

## Assets

`tools/extract_assets.py` rebuilds the sprites and icon from `BLOCKS.EXE`, and the status bar font
from Wine's `vgasys.fon` (LGPL-2.1-or-later). The pictures and texts belong to the original's
copyright holders: ask them before distributing this.

`build/tests/replay` (`meson compile -C build replay`) plays a scripted session and writes every
frame, for comparing against recordings of the original.
