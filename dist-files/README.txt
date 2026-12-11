Amiga Xbox - test build 0.9

An Amiga emulator for the original Xbox (in progress).
https://github.com/Anubis101xy/amiga-xbox

Install
  1. Copy the 'Amiga Xbox' folder to the Xbox, e.g. F:\EMU\Amiga Xbox.
     Do not put it in the WinUAEX folder: both use the name default.xbe.
  2. Next to default.xbe:
       roms        your Kickstart .rom files (any names - they are recognised
                   by their contents). For Workbench 3.2 hard disks add the
                   3.2 A1200 ROM from your AmigaOS 3.2 CD (ROM\kicka1200.rom).
       games or amigadisks   .adf .lha .zip games
       hdf         hard disk images (.hdf) - made the first time
  3. Start default.xbe from your dashboard.

Which Amiga a game runs on
  .adf floppy         A500: 68000, 512K chip + 512K, Kickstart 1.3
  .adf with AGA in the name   A1200: 68020, AGA, 2 MB chip
  .hdf hard disk      enhanced A1200: 68020 at double speed, AGA, 2 MB chip
                      + 8 MB fast RAM, newest A1200 Kickstart (3.2 first) -
                      see Hard drives
  Numbered disks (Game_1, Game_2 / Disk01, Disk02) show as one game.
  .lha WHDLoad game   A1200 with 8 MB fast RAM, Kickstart 3.1 (see WHDLoad)
  All of this can be changed per game with X (Options), and for the hard
  drive Amiga with X in the Hard drives list.

WHDLoad games (.lha)
  Put the .lha files in your games folder as they are, and copy
  _whdload.hdf from WinUAEX (its own folder) next to default.xbe - it has
  WHDLoad and the Kickstart files WHDLoad uses. The first start unpacks the
  game into whdload\Games next to default.xbe (kept, so saves and high
  scores stay); after that it starts straight away. _whdload.hdf starts it
  like WinUAEX did (hold A while it boots for the docs menu, the right
  trigger - left mouse button - for WHDLoad's options). It wants a 3.1
  A1200 Kickstart (kick40068) in roms: on 3.2 it asks for workbench.library.

Hard drives
  Hard disk images (.hdf) have their own list, apart from the games: press
  Black until it says Hard drives. They come from the hdf folder next to
  default.xbe (hdf_dir= in the ini, up to 8 lines), and any .hdf still in
  a games folder shows here too.
    A   starts the hard drive Amiga from the selected image (it becomes
        DH0:, the boot drive) with the other drives you set up.
    X   Hard drive Amiga: DH0: to DH3: (e.g. Workbench32 + your games .hdf
        as DH1:), WHDGames: on/off, Sandbox, Kickstart, RAM, CPU, screen.
        One setup for all of them, remembered (configs folder). The first
        time it takes on the options your Workbench had in 0.8.

WHDLoad from Workbench
  Once: in Hard drives, select your Workbench .hdf, press X and choose
  "Install WHDLoad on DH0:". It boots _whdload.hdf and copies WHDLoad and
  its Kickstart files onto the Workbench disk (C: and Devs:Kickstarts),
  then says so - press Start and quit. After that the hard drive Amiga
  also gets the drive WHDGames: with all your .lha games unpacked into it
  (new ones are unpacked before the Amiga starts; X turns it off). Open
  WHDGames: on the Workbench and double-click a game's icon to play it;
  quit with the game's quit key (usually F10) to get back to Workbench.

Sandbox
  The folder 'sandbox' in your ADF folder (made the first time) shows on the
  Workbench as the drive Sandbox:. Copy files into it over FTP and use them
  on the Amiga, or save from the Amiga and take them off the Xbox. On for
  hard disk games; Settings (Y) turns it off, a game's Options (X) can turn
  it on for that game. sandbox_dir= in the ini puts it somewhere else.

Menu controls
  Up / down            move        L / R triggers   page up / down
  Left / right         previous / next letter (Recently played: page)
  A                    start       X                this game's options
                                                (Hard drives: the drive setup)
  Y                    settings (mouse, picture, TV, Kickstarts, floppy
                       speed, sound, look for games again)
  White                make the selected game a favourite (or not)
  Black                list: games / favourites / recently played /
                       hard drives
  Back + Start (hold)  back to the dashboard
  In Options and Settings: left/right change a value, B saves and closes.

Pictures in the game list
  The Picture box shows the game's box art if there is a .png, .jpg or .bmp
  with the game's name next to it (Lotus.adf -> Lotus.png; a set of disks
  uses the name shown in the list) or in a 'boxart' folder next to
  default.xbe. Otherwise it shows the screen you were on when you last quit
  the game. (While a Kickstart is missing the box lists the Kickstarts.)
  Favourites are kept in favourites.txt, recently played in recent.txt.

Game controls
  D-pad / left stick   joystick         A  fire      B  second fire
  Right stick          mouse            R trigger  left click   L trigger  right click
  X  Space   Y  Return   Back  Esc   Black  F1   White  F2
  Left stick click     on-screen keyboard (also in the game menu)
  Start                game menu: save/load state, keyboard, insert next disk,
                       mouse speed, picture fit/sharp and its position,
                       picture height (fit), TV signal (PAL 50 Hz), reset,
                       quit. Left/right change.

On-screen keyboard
  D-pad / left stick move, A presses the key (held for as long as A is).
  Shift, Ctrl, Alt and Amiga stay down until the next key; Caps Lock stays
  on until pressed again. Pad switches to the numeric keypad and back.
  Black moves the keyboard to the top or bottom, B closes it. The mouse
  keeps working; the pad's joystick doesn't reach the game while it's open.

Save states
  Start, then Save state or Load state. Four slots per game (left/right picks
  the slot). They are kept in the 'saves' folder next to default.xbe, with a
  small picture of each. A state remembers the Amiga's memory, so one saved
  with other memory settings (Options) won't load. Hard drives and the
  Sandbox keep working after loading, but files written to them after the
  save stay as they are - the drives themselves aren't rolled back.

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
  pal_lines=576 (default) uses the Xbox's own 640x576 PAL mode: 288 lines a
  field like a real Amiga, so every Amiga line is exactly two TV lines and a
  whole overscan picture fits without shrinking. pal_lines=480 is the usual
  640x480 PAL mode. The game menu's TV signal line goes: console's own ->
  PAL 576 lines -> PAL 480 lines. If you already used PAL 50 Hz, the next
  game asks once whether you can see the 576-line picture (A keeps it).
  mouse_deadzone=8000 (1000-24000): raise it if the pointer creeps on its own
  (worn sticks). mouse_speed=100 (percent). The mouse also learns where your
  right stick rests when a game starts - don't touch it while it loads.
  kick_a500= / kick_a1200= pick the Kickstart file, floppy_speed=100-800,
  sound=on/off, sound_filter=on/off (the Amiga's own low-pass filters). Each game's own options are kept in the configs folder.
  amiga-xbox.log is written each run and helps if something goes wrong.

Licence: GPL version 2 or later (LICENSE). Emulation by UAE4All2 (GPL v2).
The Topaz font is by dMG/t!s^dS!, see LICENSE-Topaz.txt. LhA unpacking by
lhasa (Simon Howard, ISC licence), see LICENSE-lhasa.txt.
