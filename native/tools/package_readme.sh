#!/bin/sh
# package_readme.sh SAVES FULLSCREEN NEEDS: README.txt of a packaged game
# (package_windows.sh, package_linux.sh), to stdout.
cat <<EOF
DIDDY KONG RACING

$3

Every game controller is a player, in the order they are connected; up to four. The
keyboard is player 1 as well, and player 2 while there is no second game controller.

              Game controller       Player 1's keys     Player 2's keys (number pad)
  Stick       left stick            arrow keys          T G F H         (8 5 4 6)
  A           A                     X                   K               (0)
  B           X or B                Z                   J               (.)
  Z           LT or LB              C or Shift          L               (+)
  R           RT or RB              Space or E          ;               (-)
  START       menu                  Return or Escape    P               (*)
  L           view                  Q                   Y               (/)
  C up        Y, right stick up     W                   I               (9)
  C down      right stick down*     S                   M               (3)
  C left      right stick left      A                   U               (7)
  C right     right stick right     D                   O               (1)

* or the right stick pressed in

In a race A drives, B brakes, Z uses the item you hold and R hops and slides.

The window takes any size and shape. Full screen: $2.
The game stands still while its window is in the background.

Saves and settings are in $1:
  eeprom                           the game's saves, as the cartridge holds them
  controller-pak-1.mpk to -4.mpk   each player's Controller Pak, as a real one holds it
  keys.cfg                         the keys and buttons; edit it to change them, delete it
                                   to have these again
EOF
