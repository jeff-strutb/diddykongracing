/* roster.c: who can race, and what the game knows of each by number. The ten characters of the cartridge
 * have everything in its tables. The four of the Nintendo DS cartridge stand behind them: they have a voice,
 * a portrait and models of their own, and drive like one of the ten.
 */
#include "menuselect.h"
#include "menuscreens.h"
#include "audio.h"
#include "objectmap.h"
#include "racehud.h"
#include "racers.h"
#include "gamestate.h"

#define PICTURE_PORTRAITS 50            /* of the menus' pictures: ten, by the character */
#define VEHICLES_NEW 3                  /* what the new ones have a model for */

#define LAST_BOSS 0x20                  /* of GameState.bosses: Wizpig in space */

/* the first sound of each kind that racers.h does not have, for the character of number 0 */
#define SOUND_ALL_BANANAS 123
#define SOUND_LEFT 147
#define SOUND_HORN 342
#define SOUND_START 414

extern s16 gRacerObjectIds[];           /* ten characters for each of the first five vehicles */
extern MenuTexture *gPortraits[];

static const s8 sLike[NEW_RACERS] = NEW_LIKE;
static const u8 sColours[NEW_RACERS][3] = { { 0, 224, 255 }, { 255, 64, 255 }, { 160, 80, 255 }, { 176, 48, 48 } };
static char *sNames[CHARACTERS] = {
    "KRUNCH", "BUMPER", "TIPTUP", "CONKER", "TIMBER", "BANJO", "DRUMSTICK", "PIPSY", "T.T.", "DIDDY",
    "TINY", "DIXIE", "TAJ", "WIZPIG",
};
static MenuTexture sPortraits[NEW_RACERS][2];

extern SelectPlace gSelectPlacesFirst[];        /* the first eight */
extern SelectPlace gSelectPlacesWithDrumstick[];        /* by which of the two hidden characters are open */
extern SelectPlace gSelectPlacesWithTT[];
extern SelectPlace gSelectPlacesAll[];
static SelectPlace sPlaces[CHARACTERS];

/* characterCount: how many characters there are: fourteen when the game was built with the DS cartridge */
s32 characterCount(void) {
    const ObjectKinds *kinds;

    kinds = packFile(PACK_OBJECT_KINDS, 0);
    return kinds->kinds[OBJECT_NEW_RACERS] < packCount(PACK_OBJECT_HEADER) ? CHARACTERS : OLD_RACERS;
}

/* characterLike: the one of the ten whose place a character takes in the cartridge's tables
   entry: any character; exit: himself if he is one of them */
s32 characterLike(s32 character) {
    return character < OLD_RACERS || character >= CHARACTERS ? character : sLike[character - OLD_RACERS];
}

/* characterObject: the number of the object a character is in a vehicle
   HOW: a new one that is not in this game, as a ghost from another may be, is there as the one he is like
   entry: the character, one of the first five vehicles; exit: the number */
s32 characterObject(s32 character, s32 vehicle) {
    if (character >= OLD_RACERS && character < characterCount() && vehicle < VEHICLES_NEW) {
        return OBJECT_NEW_RACERS + vehicle * NEW_RACERS + character - OLD_RACERS;
    }
    return gRacerObjectIds[characterLike(character) + vehicle * OLD_RACERS];
}

/* characterSound: the sound of something a character says
   HOW: a new one's are behind all others, and the last of them has the number of how many there are: what he says when he is chosen, three cheers, three cries. His horn
   is the one of the character he is like
   entry: the first sound of that kind, which of several, the character; exit: the sound's number */
s32 characterSound(s32 first, s32 which, s32 character) {
    const SoundTable *table;
    s32 own;

    if (character < OLD_RACERS || character >= CHARACTERS || first == SOUND_HORN) {
        return first + which * VOICE_STEP + characterLike(character);
    }
    switch (first) {
        case SOUND_TAKEN:
            own = NEW_VOICE_CHOSEN;
            break;
        case SOUND_LEFT:
        case SOUND_CRY:
            own = NEW_VOICE_CRY + which % NEW_VOICE_EACH;
            break;
        case SOUND_ALL_BANANAS:
            own = NEW_VOICE_CHEER + 1;
            break;
        default:
            own = NEW_VOICE_CHEER + which % NEW_VOICE_EACH;
            break;
    }
    table = packFile(PACK_SOUND, PACK_SOUND_TABLE);
    return table->count - (CHARACTERS - character) * NEW_VOICES + own + 1;
}

/* characterName: a character's name, for the port's own texts */
char *characterName(s32 character) {
    return character >= 0 && character < CHARACTERS ? sNames[character] : "";
}

/* characterColour: his colour on the race's map: red, green, blue */
const u8 *characterColour(s32 character) {
    return character < OLD_RACERS ? gHudRacerColours[character] : sColours[character - OLD_RACERS];
}

/* characterHudPortrait: the number of his portrait among the race display's pictures: the new ones' are last */
s32 characterHudPortrait(s32 character) {
    const s16 *list;

    if (character < OLD_RACERS) {
        return ASSET_PORTRAITS + character;
    }
    list = packFile(PACK_HUD_LIST, 0);
    for (; *list != -1; list++) {
    }
    return list - (const s16 *) packFile(PACK_HUD_LIST, 0) - CHARACTERS + character;
}

/* characterPicture: the number of his portrait among the menus' pictures, where the new ones' are last too */
s32 characterPicture(s32 character) {
    const PictureList *list;

    if (character < OLD_RACERS) {
        return PICTURE_PORTRAITS + character;
    }
    list = packFile(PACK_PICTURE_LIST, 0);
    return list->count - CHARACTERS + character;
}

/* rosterPortraits: the new ones' portraits as lists to draw, as menuSetPortraits has the others' */
void rosterPortraits(void) {
    s32 i;

    for (i = OLD_RACERS; i < characterCount(); i++) {
        sPortraits[i - OLD_RACERS][0].texture = gMenuTextures[characterPicture(i)];
        sPortraits[i - OLD_RACERS][0].x = gPortraits[CHARACTER_DIDDY][0].x;
        sPortraits[i - OLD_RACERS][0].y = gPortraits[CHARACTER_DIDDY][0].y;
    }
}

/* characterPortrait: his portrait as a list to draw, after menuSetPortraits */
MenuTexture *characterPortrait(s32 character) {
    return character < OLD_RACERS ? gPortraits[character] : sPortraits[character - OLD_RACERS];
}

/* rosterWithDiddy: the new ones' portraits are loaded and freed with Diddy's, which every screen that shows
   portraits has in its list
   entry: the picture that is loaded or freed, what does so; exit: nothing */
void rosterWithDiddy(s32 picture, void (*each)(s32 picture)) {
    s32 i;

    if (picture == PICTURE_PORTRAITS + CHARACTER_DIDDY) {
        for (i = OLD_RACERS; i < characterCount(); i++) {
            each(characterPicture(i));
        }
    }
}

/* listFill: the places next to one in a row, the nearest first, -1 behind them */
static void listFill(s8 *list, s32 length, const s8 *row, s32 count, s32 from, s32 step) {
    s32 i;

    for (i = 0; i < length; i++, from += step) {
        list[i] = from >= 0 && from < count ? row[from] : -1;
    }
}

/* newcomersOpen: how many of the new ones can be chosen, the first of them in their order: Taj comes when the first
   adventure is won and Wizpig when the second is, as in the DS game, each by the last race against Wizpig
   exit: 0 without the DS cartridge */
s32 newcomersOpen(void) {
    u64 won;

    if (characterCount() == OLD_RACERS) {
        return 0;
    }
    won = menuSettingsGet();
    if (!(won & SETTING_ADVENTURE_ONE)) {
        return NEW_RACERS_FREE;
    }
    return NEW_RACERS_FREE + 1 + ((won & SETTING_ADVENTURE_TWO) != 0);
}

/* rosterAdventureWon: the adventure that is played is won: kept for all save files, also without the DS cartridge */
void rosterAdventureWon(void) {
    menuSettingsSet(menuIsAdventureTwo() ? SETTING_ADVENTURE_ONE | SETTING_ADVENTURE_TWO : SETTING_ADVENTURE_ONE);
}

/* rosterFromSaves: a second adventure that was won before that was kept
   entry: the three save files, just read; exit: TRUE: the settings are others now and have to be written */
s32 rosterFromSaves(GameState **files) {
    s32 i;

    if ((menuSettingsGet() & (SETTING_ADVENTURE_ONE | SETTING_ADVENTURE_TWO)) != SETTING_ADVENTURE_ONE) {
        return FALSE;
    }
    for (i = 0; i < 3; i++) {
        if (!files[i]->newGame && (files[i]->cutsceneFlags & FLAG_SECOND_ADVENTURE) && (files[i]->bosses & LAST_BOSS)) {
            *menuSettingsAddress() |= SETTING_ADVENTURE_TWO;
            return TRUE;
        }
    }
    return FALSE;
}

/* rosterScene: which of the sets of Player Select's scene has those who are open
   entry: whether it is for an adventure, whose scene is the cartridge's; exit: the number of the cutscene */
s32 rosterScene(s32 adventure) {
    s32 set;

    set = (menuCodeBit1() ? 1 : 0) ^ (menuCodeBit0() ? 3 : 0);
    if (!adventure && characterCount() > OLD_RACERS) {
        set += SELECT_SETS * (newcomersOpen() - NEW_RACERS_FREE);
    }
    return set;
}

/* everybodyIsOpen: whether all characters can be chosen, whatever was won here: for a network game, from its menu on */
static s32 everybodyIsOpen(void) {
    return gMenuId == MENU_NETWORK || netGameIsOpen();
}

/* rosterPlaces: the places of Player Select for those who are open here, as the cartridge has them for its own;
   with the new ones they are made here: they come behind the others, and the stick goes by the two rows
   entry: where their number goes, whether it is for an adventure, which the new ones are not in; exit: the places */
SelectPlace *rosterPlaces(s32 *count, s32 adventure) {
    static const s8 rows[2][SELECT_ROW_LENGTH] = { SELECT_BACK_ROW, SELECT_FRONT_ROW };
    SelectPlace *places;
    s8 row[2][SELECT_ROW_LENGTH];
    s8 *across;
    s32 length[2];
    s32 near;
    s32 drumstick;
    s32 tt;
    s32 newcomers;
    s32 i;
    s32 j;
    s32 k;

    drumstick = menuCodeBit1();
    tt = menuCodeBit0();
    newcomers = newcomersOpen();
    if (everybodyIsOpen()) {
        drumstick = tt = TRUE;
        newcomers = characterCount() - OLD_RACERS;
    }
    *count = OLD_RACERS - 2;
    if (drumstick) {
        places = tt ? gSelectPlacesAll : gSelectPlacesWithDrumstick;
        *count += tt ? 2 : 1;
    } else if (tt) {
        places = gSelectPlacesWithTT;
        *count += 1;
    } else {
        places = gSelectPlacesFirst;
    }
    if (adventure || characterCount() == OLD_RACERS) {
        return places;
    }
    for (i = 0; i < *count; i++) {
        sPlaces[i].character = places[i].character;
    }
    for (i = OLD_RACERS; i < OLD_RACERS + newcomers; i++) {
        sPlaces[(*count)++].character = i;
    }
    for (i = 0; i < 2; i++) {
        length[i] = 0;
        for (j = 0; j < SELECT_ROW_LENGTH; j++) {
            for (k = 0; k < *count; k++) {
                if (sPlaces[k].character == rows[i][j]) {
                    row[i][length[i]++] = k;
                }
            }
        }
    }
    for (i = 0; i < 2; i++) {
        for (j = 0; j < length[i]; j++) {
            places = &sPlaces[row[i][j]];
            listFill(places->left, 4, row[i], length[i], j - 1, -1);
            listFill(places->right, 4, row[i], length[i], j + 1, 1);
            listFill(places->up, 2, row[i], 0, 0, 1);
            listFill(places->down, 2, row[i], 0, 0, 1);
            across = i == 0 ? places->down : places->up;
            near = (2 * j + 1) * length[1 - i] / (2 * length[i]);
            across[0] = row[1 - i][near];
            across[1] = row[1 - i][near > 0 ? near - 1 : 1];
        }
    }
    return sPlaces;
}
