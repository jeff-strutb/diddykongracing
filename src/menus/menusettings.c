/* menusettings.c: the settings kept in the cartridge, the language, and which adventure is played. */
#include "menuscreens.h"

#define SETTING_LANGUAGE 0xCULL         /* two bits */
#define LANGUAGE_BITS_1 4
#define LANGUAGE_BITS_2 8
#define LANGUAGE_BITS_3 12

extern s32 gCodesOn;                    /* the magic codes */
extern s32 gIsSecondAdventure;
extern s32 gTwoPlayerAdventure;                  /* two players in the adventure */

/* @implements 0x8009EA6C us menuSettingsAddress
   WHAT IT DOES: answers where the settings are kept
   HOW: their address
   WAITS: no
   entry: nothing; exit: gMenuSettings */
u64 *menuSettingsAddress(void) {
    return &gMenuSettings;
}

/* @implements 0x8009EA78 us menuSettingsSet
   WHAT IT DOES: sets settings and has them written to the cartridge
   HOW: a bit each
   WAITS: no
   entry: the bits; exit: 1 */
s32 menuSettingsSet(u64 settings) {
    gMenuSettings |= settings;
    saveRequestOptionsWrite();
    return 1;
}

/* @implements 0x8009EABC us menuSettingsClear
   WHAT IT DOES: clears settings and has them written to the cartridge
   HOW: a bit each
   WAITS: no
   entry: the bits; exit: 1 */
s32 menuSettingsClear(u64 settings) {
    gMenuSettings &= ~settings;
    saveRequestOptionsWrite();
    return 1;
}

/* @implements 0x8009EB08 us menuSettingsGet
   WHAT IT DOES: answers the settings
   HOW: gMenuSettings
   WAITS: no
   entry: nothing; exit: the settings */
u64 menuSettingsGet(void) {
    return gMenuSettings;
}

/* @implements 0x8009EB20 us menuLanguage
   WHAT IT DOES: answers the chosen language
   HOW: two bits of the settings
   WAITS: no
   entry: nothing; exit: 0 to 3 */
s32 menuLanguage(void) {
    s32 language;

    language = 0;
    switch (gMenuSettings & SETTING_LANGUAGE) {
        case LANGUAGE_BITS_1:
            language = 1;
            break;
        case LANGUAGE_BITS_2:
            language = 2;
            break;
        case LANGUAGE_BITS_3:
            language = 3;
            break;
    }
    return language;
}

/* @implements 0x8009EB94 us menuSetLanguage
   WHAT IT DOES: chooses the language, loads its texts and keeps the choice
   HOW: two bits of the settings
   WAITS: for the ROM
   entry: 0 to 3; exit: nothing */
void menuSetLanguage(s32 language) {
    u64 bits;

    bits = 0;
    switch (language) {
        case 1:
            bits = LANGUAGE_BITS_1;
            break;
        case 2:
            bits = LANGUAGE_BITS_2;
            break;
        case 3:
            bits = LANGUAGE_BITS_3;
            break;
    }
    gMenuSettings &= ~SETTING_LANGUAGE;
    gMenuSettings |= bits;
    menuLoadText(language);
    saveRequestOptionsWrite();
}

/* @implements 0x8009EC60 us menuSettingBit0
   WHAT IT DOES: answers the first bit of the settings
   HOW: from the low word
   WAITS: no
   entry: nothing; exit: 0 or 1 */
s32 menuSettingBit0(void) {
    return gMenuSettings & 1;
}

/* @implements 0x8009EC70 us menuIsAdventureTwo
   WHAT IT DOES: answers whether the second adventure is played
   HOW: gIsSecondAdventure
   WAITS: no
   entry: nothing; exit: 0 or 1 */
s32 menuIsAdventureTwo(void) {
    return gIsSecondAdventure;
}

/* @implements 0x8009EC80 us menuIsTwoPlayerAdventure
   WHAT IT DOES: answers whether two players play the adventure together
   HOW: never in the tracks mode
   WAITS: no
   entry: nothing; exit: 0 or 1 */
s32 menuIsTwoPlayerAdventure(void) {
    if (menuIsTracksMode()) {
        return 0;
    }
    return gTwoPlayerAdventure;
}

/* @implements 0x8009ECB8 us menuCodeBit0
   WHAT IT DOES: answers whether the first magic code is on
   HOW: a bit of gCodesOn
   WAITS: no
   entry: nothing; exit: the bit */
s32 menuCodeBit0(void) {
    return gCodesOn & 1;
}

/* @implements 0x8009ECD0 us menuCodeBit1
   WHAT IT DOES: answers whether the second magic code is on
   HOW: a bit of gCodesOn
   WAITS: no
   entry: nothing; exit: the bit */
s32 menuCodeBit1(void) {
    return gCodesOn & 2;
}
