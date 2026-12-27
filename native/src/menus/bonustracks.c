/* bonustracks.c: how the four tracks of the Nintendo DS cartridge are won: each by a world of the adventure. That
 * game sells them in its shop, which is not here. A world is complete when its boss is beaten the second time, for
 * which all eight of its balloons are needed; that is also what the DS game calls a world that is done.
 *
 * The track select shows those that are not open too, with what opens them written over the picture (trackselect.c).
 * One that opens is told of in the adventure, in the subtitles' window, once the player drives in a hub again. From
 * then on a bit of the settings keeps it open for all save files, as Taj and Wizpig are kept.
 */
#include "menuselect.h"
#include "menuscreens.h"
#include "font.h"
#include "level.h"

#define BONUS_TRACKS 4
#define RACE_HUB 5
#define SECOND_VICTORY 6                /* of GameState.bosses: the first of the bits of the second time */

#define TELL_WAIT 60                    /* ticks in the hub before it is told */
#define TELL_TICKS 420
#define TELL_KEPT 120                   /* seen for so long it need not be told again */
#define TELL_FADE 16                    /* a tick, of 256 */

extern s16 gSubtitleShown;

/* the world that opens each, in their order: Dino Domain, Snowflake Mountain, Sherbet Island, Dragon Forest */
static const s8 sWorlds[BONUS_TRACKS] = { 1, 3, 2, 4 };

static s32 sTold = -1;                  /* the track that is told of, -1: none */
static s32 sTicks;                      /* since it began, or in the hub with nothing told */

/* bonusTrackWorld: the name of the world that opens a track
   entry: the track, from 0 */
const char *bonusTrackWorld(s32 track) {
    return levelGetName(levelGetHub(sWorlds[track]));
}

static s32 worldIsComplete(s32 track) {
    return (gameStateGet()->bosses >> (sWorlds[track] + SECOND_VICTORY)) & 1;
}

static s32 isKept(s32 track) {
    return menuSettingBit0() || (menuSettingsGet() & (SETTING_BONUS_TRACK << track)) != 0;
}

/* bonusTrackIsOpen: whether a track can be raced on
   HOW: also when the first adventure was won, for which all four worlds are needed; in a network game all are open, as
   the others are
   entry: the track, from 0; exit: 1 or 0 */
s32 bonusTrackIsOpen(s32 track) {
    return track >= BONUS_TRACKS || netGameIsOpen() || isKept(track) || worldIsComplete(track);
}

/* the first that is open and was not told of, -1: none */
static s32 trackToTell(void) {
    s32 levels;
    s32 worlds;
    s32 i;

    levelGetCounts(&levels, &worlds);
    for (i = 0; i < BONUS_TRACKS && levelCountOwn() + i < levels; i++) {
        if (!isKept(i) && worldIsComplete(i)) {
            return i;
        }
    }
    return -1;
}

static void tellBegin(s32 track) {
    static const char *const texts[] = {
        "%s complete! %s is now unlocked in Tracks.",
        "%s geschafft! %s ist jetzt bei den Strecken frei.",
        "%s termine! %s est maintenant disponible dans les pistes.",
        "%s complete! %s is now unlocked in Tracks.",
    };
    char text[160];

    snprintf(text, sizeof(text), texts[menuLanguage()], bonusTrackWorld(track), levelGetName(levelCountOwn() + track));
    captionSet(text);
    sTold = track;
    sTicks = 0;
}

/* bonusTracksTellEnd: nothing is told any more: the level is left, or something else is shown */
void bonusTracksTellEnd(void) {
    if (sTold >= 0) {
        captionHide();
    }
    sTold = -1;
    sTicks = 0;
}

/* bonusTracksTell: a tick of a level: tells of the tracks that were opened, one after the other
   entry: ticks, whether the player is at the wheel: no scene, and nothing that leaves the level; exit: the subtitles'
   window, the settings */
void bonusTracksTell(s32 ticks, s32 plays) {
    s32 track;

    if (!plays || menuIsTracksMode() || levelGetHeader()->raceType != RACE_HUB) {
        bonusTracksTellEnd();
        return;
    }
    sTicks += ticks;
    if (sTold < 0) {
        if (sTicks < TELL_WAIT || textboxState() || gSubtitleShown) {
            return;
        }
        track = trackToTell();
        if (track < 0) {
            return;
        }
        tellBegin(track);
    }
    if (sTicks >= TELL_KEPT && !isKept(sTold)) {
        menuSettingsSet(SETTING_BONUS_TRACK << sTold);
    }
    if (sTicks >= TELL_TICKS) {
        bonusTracksTellEnd();
        return;
    }
    captionDraw(MIN(256, MIN(sTicks, TELL_TICKS - sTicks) * TELL_FADE));
}
