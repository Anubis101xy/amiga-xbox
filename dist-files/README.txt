Amiga Xbox - test build

An Amiga emulator for the original Xbox (in progress).
https://github.com/Anubis101xy/amiga-xbox

This build is stage 1: the menu, controller and file scan. Picking a game
does not start it yet.

Install
  1. Copy the 'Amiga Xbox' folder to the Xbox, e.g. E:\Apps\Amiga Xbox.
     Do not put it in the WinUAEX folder: both use the name default.xbe.
  2. Make two folders next to default.xbe:
       roms   - your Kickstart .rom files (copy them from WinUAEX's roms folder)
       games  - a few .adf, .hdf or .lha files
  3. Start default.xbe from your dashboard.

Controls
  D-pad / left stick   move        L / R triggers   page up / down
  A                    start       Y                look for games again
  Back + Start (hold)  back to the dashboard

Settings
  The first run writes amiga-xbox.ini next to default.xbe. Add games_dir=
  lines to point at other folders (up to 8), e.g.
    games_dir=E:\Emulators\WinUAEX\amigadisks
  Each run also writes amiga-xbox.log, which helps if something goes wrong.

Licence: GPL version 2 or later (LICENSE). The Topaz font is by dMG/t!s^dS!,
see LICENSE-Topaz.txt.
