/* racers.h: who can race. The first ten are this cartridge's, in its order; the four behind them come from
 * the Nintendo DS cartridge, and are there when the game was built with it. What the game knows of a
 * character by number and has no more than ten of, it takes for a new one from the one that is like it
 * (menus/roster.c). */
#ifndef RACERS_H
#define RACERS_H
#include "types.h"

#define OLD_RACERS 10
#define NEW_RACERS 4
#define CHARACTERS (OLD_RACERS + NEW_RACERS)    /* the most there can be: characterCount() are */

enum {
    CHARACTER_KRUNCH, CHARACTER_BUMPER, CHARACTER_TIPTUP, CHARACTER_CONKER, CHARACTER_TIMBER, CHARACTER_BANJO,
    CHARACTER_DRUMSTICK, CHARACTER_PIPSY, CHARACTER_TT, CHARACTER_DIDDY, CHARACTER_TINY, CHARACTER_DIXIE, CHARACTER_TAJ,
    CHARACTER_WIZPIG
};

/* numbers of objects (objectmap.h) that are free on the cartridge: the new racers in their vehicles, four for
 * each vehicle, then as they stand to be chosen */
#define OBJECT_NEW_RACERS 400
#define OBJECT_NEW_SELECT (OBJECT_NEW_RACERS + 3 * NEW_RACERS)
#define NEW_OBJECTS (4 * NEW_RACERS)

/* Tiny and Dixie are open from the start, as in the DS game; behind them comes Taj when the first adventure is won, and
 * Wizpig when the second is */
#define NEW_RACERS_FREE 2

/* Player Select with all of them: how they stand, from the left. The converter puts them there, and the stick
 * goes the same way. Those that are not open leave no gap */
#define SELECT_BACK_ROW { CHARACTER_KRUNCH, CHARACTER_TAJ, CHARACTER_DIDDY, CHARACTER_DRUMSTICK, CHARACTER_BUMPER, \
                          CHARACTER_WIZPIG, CHARACTER_BANJO }
#define SELECT_FRONT_ROW { CHARACTER_CONKER, CHARACTER_TINY, CHARACTER_TIPTUP, CHARACTER_TT, CHARACTER_PIPSY, \
                           CHARACTER_DIXIE, CHARACTER_TIMBER }
#define SELECT_ROW_LENGTH (CHARACTERS / 2)
#define SELECT_SETS 4                   /* the scene's sets of animations, by whether Drumstick and T.T. are open; the
                                           converter makes as many again for each new one that is won */
#define TRACK_NEW_SELECT 13             /* the tracks of the animations that make the new ones there */

/* which of the ten a new one is in this cartridge's tables, where they still hold (the computer's racers, the sound of
 * the engine, the horn): the one whose numbers in the DS cartridge's own table are his or the nearest. Dixie's are
 * Diddy's, Tiny's too but for the steering, and Taj and Wizpig have Krunch's greatest speeds in all three vehicles */
#define NEW_LIKE { CHARACTER_DIDDY, CHARACTER_DIDDY, CHARACTER_KRUNCH, CHARACTER_KRUNCH }

/* what one of the ten says: the first of some kinds, to which his number is added */
#define SOUND_TAKEN 135                 /* when he is chosen */
#define SOUND_CHEER 354
#define SOUND_CRY 450
#define VOICE_STEP 12                   /* from one of the things a driver may say to the next */

/* what a new one says: his rows, one after the other, at the end of the table of sounds */
#define NEW_VOICE_CHOSEN 0
#define NEW_VOICE_CHEER 1
#define NEW_VOICE_CRY 4
#define NEW_VOICE_EACH 3                /* cheers, and cries */
#define NEW_VOICES 7

#endif
