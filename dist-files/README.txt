Amiga Xbox - test build 0.2.2

An Amiga emulator for the original Xbox (in progress).
https://github.com/Anubis101xy/amiga-xbox

Install
  1. Copy the 'Amiga Xbox' folder to the Xbox, e.g. F:\EMU\Amiga Xbox.
     Do not put it in the WinUAEX folder: both use the name default.xbe.
  2. Next to default.xbe:
       roms        your Kickstart .rom files (any names - they are recognised
                   by their contents). For Workbench 3.2 hard disks add the
                   3.2 A1200 ROM from your AmigaOS 3.2 CD (ROM\kicka1200.rom).
       games or amigadisks   .adf and .hdf files
  3. Start default.xbe from your dashboard.

Which Amiga a game runs on
  .adf floppy         A500: 68000, 512K chip + 512K, Kickstart 1.3
  .adf with AGA in the name   A1200: 68020, AGA, 2 MB chip
  .hdf hard disk      enhanced A1200: 68020 at double speed, AGA, 2 MB chip
                      + 8 MB fast RAM, newest A1200 Kickstart (3.2 first)
  Numbered disks (Game_1, Game_2 / Disk01, Disk02) show as one game.
  WHDLoad: start the games .hdf made by Build-AmigaXbox.ps1.

Menu controls
  D-pad / left stick   move        L / R triggers   page up / down
  A                    start       Y                look for games again
  Back + Start (hold)  back to the dashboard

Game controls
  D-pad / left stick   joystick         A  fire      B  second fire
  Right stick          mouse            R trigger  left click   L trigger  right click
  X  Space   Y  Return   Back  Esc   Black  F1   White  F2
  Start                game menu: insert next disk, picture fit/sharp,
                       TV signal (PAL 50 Hz), reset, quit to the list

Settings
  amiga-xbox.ini next to default.xbe: games_dir= (up to 8), rom_dir=, refresh=
  picture=fit or sharp. fit shows the whole Amiga picture; picture_lines=228
  (160-240) sets how much of the TV it uses - lower it if the TV cuts off the
  top and bottom. sharp doubles every line exactly but cuts tall pictures;
  picture_shift= moves it up (+) or down (-). Both can be changed with Start.
  video=pal50 sends PAL 50 Hz to the TV while a game runs, also on an NTSC
  console, so PAL games scroll smoothly. Nothing is written to the EEPROM:
  the game list is back in the console's own mode. Turn it on from the game
  menu (TV signal), which goes back by itself if you don't press A.
  mouse_deadzone=8000 (1000-24000): raise it if the pointer creeps on its own
  (worn sticks). mouse_speed=100 (percent). The mouse also learns where your
  right stick rests when a game starts - don't touch it while it loads.
  amiga-xbox.log is written each run and helps if something goes wrong.

Licence: GPL version 2 or later (LICENSE). Emulation by UAE4All2 (GPL v2).
The Topaz font is by dMG/t!s^dS!, see LICENSE-Topaz.txt.
