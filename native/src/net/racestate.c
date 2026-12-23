/* racestate.c: a race's state, copied and put back. All the variables of the game that are not named
 * in tools/outside.txt lie in two sections of the program (include/racestate.h), and all memory they
 * point into in one stretch (system/memory.c). A copy of the three is the whole race: put back, the
 * game goes on from that tick as if nothing had come after it.
 */
#include "netplay.h"
#include "machine.h"
#include "objectparts.h"
#include <stdlib.h>

extern Object **gObjects;             /* all objects */
extern s32 gObjectCount;

#define ROOM_STEP ((size_t) 1 << 20)

static u8 *sZeroStart;                  /* the variables that begin as zero, and those that do not */
static u8 *sDataStart;
static size_t sZeroSize;
static size_t sDataSize;

static void stateFind(void) {
    u8 *start[2];
    size_t size[2];

    if (sZeroStart == NULL) {
        MachineRaceVariables(start, size);
        sZeroStart = start[0];
        sZeroSize = size[0];
        sDataStart = start[1];
        sDataSize = size[1];
    }
}

/* raceStateSave
   WHAT IT DOES: copies the race's state
   HOW: the variables, then the stretch as far as it is in use. The copy's memory grows when it must
   and is kept
   entry: where to; exit: the copy */
void raceStateSave(RaceState *to) {
    size_t zero;
    size_t data;
    size_t stretch;
    const u8 *memory;

    stateFind();
    memory = memStretch(&stretch);
    zero = sZeroSize;
    data = sDataSize;
    if (to->room < zero + data + stretch) {
        to->room = (zero + data + stretch + ROOM_STEP) & ~(ROOM_STEP - 1);
        free(to->bytes);
        to->bytes = malloc(to->room);
        if (to->bytes == NULL) {
            fprintf(stderr, "dkr: no memory for a copy of the race\n");
            abort();
        }
    }
    memcpy(to->bytes, sZeroStart, zero);
    memcpy(to->bytes + zero, sDataStart, data);
    if (stretch != 0) {
        memStretchWatch(FALSE);
        memcpy(to->bytes + zero + data, memory, stretch);
        memStretchWatch(TRUE);
    }
    to->stretch = stretch;
}

/* raceStateRestore
   WHAT IT DOES: puts a copy of the race's state back
   HOW: the variables and the memory they point into, always both: one without the other is no state
   entry: the copy; exit: the race as it was */
void raceStateRestore(const RaceState *from) {
    size_t zero;
    size_t data;
    size_t stretch;
    u8 *memory;

    stateFind();
    memory = memStretch(&stretch);
    if (memory == NULL) {
        fprintf(stderr, "dkr: no memory of the race's own to put back; a build with -fsanitize=address has it "
                        "only with DKR_NETTEST or DKR_NETPLAY\n");
        abort();
    }
    zero = sZeroSize;
    data = sDataSize;
    memStretchWatch(FALSE);
    memcpy(sZeroStart, from->bytes, zero);
    memcpy(sDataStart, from->bytes + zero, data);
    if (from->stretch != 0) {
        memcpy(memory, from->bytes + zero + data, from->stretch);
    }
    memStretchWatch(TRUE);
}

void raceStateFree(RaceState *state) {
    free(state->bytes);
    memset(state, 0, sizeof(*state));
}

/* raceStateLetGo
   WHAT IT DOES: parts the sounds that play from the race's state, which is about to be another
   HOW: no sound that plays has an owner there any more
   entry: nothing; exit: the sounds' owners */
void raceStateLetGo(void) {
    size_t stretch;
    u8 *memory;

    stateFind();
    memory = memStretch(&stretch);
    soundForget(sZeroStart, sZeroSize);
    soundForget(sDataStart, sDataSize);
    soundForget(memory, stretch);
}

/* The bytes two pieces of memory differ in, told by runs: for finding out what writes to the state
   entry: what it is, now, before, how many; exit: how many differ */
static s32 stateTell(const char *what, const u8 *now, const u8 *before, size_t size) {
    size_t i;
    size_t from;
    size_t end;
    size_t offset;
    size_t whole;
    u32 colour;
    s32 count;

    count = 0;
    whole = 0;
    colour = 0;
    for (i = 0; i < size; i++) {
        if (now[i] != before[i]) {
            from = i & ~(size_t) 3;
            end = i + 1;
            while (i < size && i < end + 16) {
                if (now[i] != before[i]) {
                    end = i + 1;
                }
                i++;
            }
            fprintf(stderr, "  %s %p +0x%zX: %zu bytes", what, (const void *) (now + from), from, end - from);
            if (what[0] == 'm') {
                offset = memWhose(from, &colour, &whole);
                fprintf(stderr, ", +0x%zX of the %zu of colour %08X", offset, whole, colour);
            }
            fprintf(stderr, "\n");
            i = end;
            count++;
        }
    }
    return count;
}

/* raceStateCompare
   WHAT IT DOES: tells where the race's state is another than a copy of it, on the error output
   HOW: byte by byte: a variable is its address, to be looked up in the program (nm)
   entry: the copy, why it is asked for; exit: how many places */
s32 raceStateCompare(const RaceState *with, const char *why) {
    size_t zero;
    size_t data;
    size_t stretch;
    const u8 *memory;
    s32 count;

    stateFind();
    memory = memStretch(&stretch);
    zero = sZeroSize;
    data = sDataSize;
    memStretchWatch(FALSE);
    if (memcmp(sZeroStart, with->bytes, zero) == 0 && memcmp(sDataStart, with->bytes + zero, data) == 0 &&
        stretch == with->stretch && memcmp(memory, with->bytes + zero + data, stretch) == 0) {
        memStretchWatch(TRUE);
        return 0;
    }
    fprintf(stderr, "dkr: the race's state differs (%s), sections at %p and %p, memory %zu and %zu\n", why,
            (void *) sZeroStart, (void *) sDataStart, stretch, with->stretch);
    count = stateTell("zero", sZeroStart, with->bytes, zero);
    count += stateTell("data", sDataStart, with->bytes + zero, data);
    if (stretch > with->stretch) {
        stretch = with->stretch;
    }
    count += stateTell("memory", memory, with->bytes + zero + data, stretch);
    memStretchWatch(TRUE);
    return count + 1;
}

/* raceStateHash
   WHAT IT DOES: a number that is the same on every machine as long as the race is
   HOW: of the random numbers and of where every object is and which way it faces: no address goes into it
   entry: nothing; exit: the number */
u32 raceStateHash(void) {
    Object *obj;
    s32 i;
    u32 hash;
    u32 place[3];

    hash = randomGetSeed() ^ 0x811C9DC5u;
    for (i = 0; i < gObjectCount; i++) {
        obj = gObjects[i];
        if (obj != NULL && !(obj->trans.flags & OBJECT_IS_PARTICLE)) {
            memcpy(place, &obj->trans.x, sizeof(place));
            hash = (hash ^ place[0]) * 0x01000193u;
            hash = (hash ^ place[1]) * 0x01000193u;
            hash = (hash ^ place[2]) * 0x01000193u;
            hash = (hash ^ (u16) obj->trans.yaw ^ (u32) obj->behaviorId << 16) * 0x01000193u;
            hash ^= hash >> 15;
        }
    }
    return hash;
}
