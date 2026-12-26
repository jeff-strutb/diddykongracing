/* votes.c: which of several things was chosen most often. */
#include "ds.h"
#include "nitro.h"
#include "random.h"

#pragma c99 on

/* @implements main:02010724 ds mostChosen
   counts votes, -1 is none; among those with the most, chance decides */
s32 mostChosen(const s32 *votes, s32 count, s32 choices, Random *random) {
    s32 i, choice;
    s32 got[choices];
    s32 best[choices];
    for (i = 0; i < choices; i++)
        got[i] = 0;
    for (i = 0; i < count; i++) {
        if (votes[i] != -1)
            got[votes[i]]++;
    }
    s32 most = 0;
    for (i = 0; i < choices; i++) {
        if (most < got[i])
            most = got[i];
    }
    s32 equals = 0;
    for (choice = 0; choice < choices; choice++) {
        if (most == got[choice])
            best[equals++] = choice;
    }
    return best[randomBelow(random, equals)];
}
