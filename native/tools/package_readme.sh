#!/bin/sh
# package_readme.sh SAVES FULLSCREEN NEEDS [FIRST]: README.txt of a packaged game
# (package_windows.sh, package_linux.sh), to stdout. FIRST: where a release keeps its data.
FIRST=
[ -z "$4" ] || FIRST="
The first time you start it, it asks for your own ROMs of Diddy Kong Racing (USA) and Diddy
Kong Racing DS (USA) and makes its data from them, in
  $4
The ROMs are not needed after that, and you can archive or remove them. For a new version
unpack it over this folder. Unpacked anywhere else it copies the data and your saves from
here the first time, as long as this folder is still there.
"
cat <<EOF
DIDDY KONG RACING

$3
$FIRST
Every game controller is a player, in the order they are connected; up to four. The
keyboard is player 1 as well, and player 2 while there is no second game controller.

              Game controller       Player 1's keys     Player 2's keys (number pad)
  Steer       left stick or cross   left, right         F H             (4 6)
  Dive        up                    up                  T               (8)
  Climb       down                  down                G               (5)
  Accelerate  A                     X                   K               (0)
  Brake       X or B                Z                   J               (.)
  Use item    LT or LB              C or Shift          L               (+)
  Hop, slide  RT or RB              Space or E          ;               (-)
  Camera      Y, right stick up     W                   I               (9)
  Display     right stick down*     S                   M               (3)
  Map         right stick right**   D                   O               (1)
  Pause       menu                  Return              P               (*)

* or the right stick pressed in     ** or the left stick pressed in

Brake with down held is the reverse gear. In the menus Accelerate chooses and Brake goes back.

Escape, or a controller's view button, opens the pause menu anywhere. It changes the keys
and the buttons of each of the four players, and has full screen, the FPS counter, the way
to the title and the way out. In a race it also starts the race again or quits it; in a
network game only the host can quit it, and all players go back to the lobby.

The window takes any size and shape. Full screen: the pause menu, or $2.
The game stands still while its window is in the background.

Saves and settings are in $1:
  adventures                       the three adventures
  settings                         the game's own settings, and what was won for good
  times                            the record times
  pak-1 to pak-4                   each player's Controller Pak: copies and ghosts
  keys.cfg                         the keys and buttons; edit it to change them, delete it
                                   to have these again
  display.cfg                      full screen and the FPS counter
Deleting that folder deletes them.
A save of the cartridge (eeprom, 512 bytes) or a real Controller Pak (controller-pak-1.mpk
to -4.mpk) in that folder is taken over where the new file is missing, and stays as it is.
EOF
