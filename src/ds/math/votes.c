/* votes.c: which of several things was chosen most often. */
#include "ds.h"
#include "nitro.h"
#include "random.h"

#pragma c99 on

/* @draft main:02010724 ds mostChosen
   counts votes, -1 is none; among those with the most, chance decides */
s32 mostChosen(const s32 *votes, s32 count, s32 choices, Random *random) {
    s32 i, most;
    s32 got[choices];
    s32 best[choices];
    for (i = 0; i < choices; i++)
        got[i] = 0;
    for (i = 0; i < count; i++) {
        if (votes[i] != -1)
            got[votes[i]]++;
    }
    most = 0;
    for (i = 0; i < choices; i++) {
        if (most < got[i])
            most = got[i];
    }
    s32 equals = 0;
    for (i = 0; i < choices; i++) {
        if (most == got[i])
            best[equals++] = i;
    }
    return best[randomBelow(random, equals)];
}
