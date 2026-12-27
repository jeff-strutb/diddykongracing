/* dstunes.c: the tunes of the Nintendo DS cartridge's own tracks and of the film its story begins with
 * (PACK_TUNE, Tune of audio.h): first one for each track, in the tracks' order, then the film's. Its file
 * of sounds holds the tunes as lists of events, banks that say what sounds on which key, and waves. A tune
 * takes with it only the programs its events ask for. Also what the racers of that cartridge say, whose voices
 * go among this one's sounds (sounds.c). */
#include <math.h>
#include <stdlib.h>
#include "ds.h"
#include "dstrack.h"
#include "dsracers.h"
#include "racers.h"
#include "audio.h"

/* what the cartridge's program tells of them; the tune is the half at TUNE_FIELD */
#define TRACKS_OVERLAY 0
#define FILM_OVERLAY 4
#define FILM_INFO 0x020E92E0            /* cutsceneStoryInfo */
#define TUNE_FIELD 8
#define ATTACKS_AT 0xD690               /* in the sound's program: how fast the quickest attacks are */
#define ATTACKS 19

static const u32 sTrackInfos[] = {
    0x020F6B98,                         /* Thunder Cove */
    0x020F69A0,                         /* Meandering Mount */
    0x020F6BBC,                         /* Splashdown Pass */
    0x020F6BE0,                         /* Strangled Shrine */
};
#define TRACK_TUNES ((s32) (sizeof(sTrackInfos) / sizeof(sTrackInfos[0])))

#define SOUND_PATH "game/sound_data.sdat"

/* where the file's head names its parts, and the lists in the one that describes the sounds */
#define PART_INFOS 24
#define PART_FILES 32
#define LIST_TUNES 0
#define LIST_SHORT_TUNES 1              /* one row: a file with all that sounds but the tunes */
#define LIST_BANKS 2
#define LIST_ARCHIVES 3
#define ARCHIVES 4                      /* a bank may have waves of so many */
#define NO_ARCHIVE 0xFFFF

/* a wave as it is kept */
#define WAVE_HEAD 12
#define WAVE_BYTES 0
#define WAVE_WORDS 1
#define WAVE_PACKED 2
#define PACKED_STEPS 89
#define CLAMP_STEP(n) ((n) < 0 ? 0 : (n) >= PACKED_STEPS ? PACKED_STEPS - 1 : (n))
#define MOST_WAVES 1024

#define LEAST_LOUDNESS -723             /* tenths of a decibel */
#define KEYS 128
#define RECORD 10                       /* bytes: the wave, its archive, its key, attack to release, its side */

typedef struct Part {
    const u8 *bytes;
    u32 size;
} Part;

typedef struct Wave {
    s32 archive;
    s32 number;
    const s16 *samples;
    s32 count;
    s32 loopStart;
    s32 period;
} Wave;

static Part sSound;
static Wave sWaves[MOST_WAVES];
static s32 sWaveCount;

static const u8 *At(const Part *part, u32 at, u32 n) {
    if (at > part->size || n > part->size - at) {
        conv_stop("the DS cartridge's sounds: nothing at 0x%X", at);
    }
    return part->bytes + at;
}

/* a row of one of the lists */
static const u8 *RowOf(s32 list, s32 number, u32 bytes) {
    u32 infos;
    u32 at;

    infos = le32(At(&sSound, PART_INFOS, 4));
    at = infos + le32(At(&sSound, infos + 8 + 4 * list, 4));
    if (number < 0 || (u32) number >= le32(At(&sSound, at, 4)) || le32(At(&sSound, at + 4 + 4 * number, 4)) == 0) {
        conv_stop("the DS cartridge's sounds: list %d has no row %d", list, number);
    }
    return At(&sSound, infos + le32(At(&sSound, at + 4 + 4 * number, 4)), bytes);
}

static Part FileOf(s32 number, const char *kind) {
    Part part;
    const u8 *entry;

    entry = At(&sSound, le32(At(&sSound, PART_FILES, 4)) + 12 + 16 * number, 8);
    part.size = le32(entry + 4);
    part.bytes = At(&sSound, le32(entry), part.size);
    if (memcmp(At(&part, 0, 4), kind, 4) != 0) {
        conv_stop("the DS cartridge's sounds: file %d is no %s", number, kind);
    }
    return part;
}

/* ---- the waves ----------------------------------------------------------------------------- */

/* Four bits to a sample: each says how many steps the next one is away, and how the step changes. The
   first word is the sample before the first and its step */
static void PackedRead(const u8 *from, s16 *to, s32 count) {
    static const s8 sTurns[8] = { -1, -1, -1, -1, 2, 4, 6, 8 };
    static s32 sSteps[PACKED_STEPS];
    s32 sample;
    s32 step;
    s32 change;
    s32 size;
    s32 four;
    s32 i;

    if (sSteps[0] == 0) {               /* each a tenth more than the last, but for three of them */
        size = 0x776D2;
        for (i = 0; i < PACKED_STEPS - 1; i++) {
            sSteps[i] = size >> 16;
            size += i < PACKED_STEPS - 2 ? size / 10 : 0;
        }
        sSteps[3] = 10;
        sSteps[4] = 11;
        sSteps[PACKED_STEPS - 1] = 0x7FFF;
    }
    sample = (s16) le16(from);
    step = CLAMP_STEP(from[2] & 0x7F);
    from += 4;
    for (i = 0; i < count; i++) {
        four = from[i / 2] >> (i & 1 ? 4 : 0) & 0xF;
        size = sSteps[step];
        change = size / 8 + (four & 1 ? size / 4 : 0) + (four & 2 ? size / 2 : 0) + (four & 4 ? size : 0);
        sample = four & 8 ? sample - change : sample + change;
        sample = sample > 0x7FFF ? 0x7FFF : sample < -0x7FFF ? -0x7FFF : sample;
        to[i] = (s16) sample;
        step = CLAMP_STEP(step + sTurns[four & 7]);
    }
}

/* a wave of an archive, once however many sounds have it */
static const Wave *WaveMake(s32 archive, s32 number) {
    Part file;
    Wave *wave;
    const u8 *head;
    const u8 *from;
    s16 *samples;
    u32 at;
    s32 before;                         /* words */
    s32 words;
    s32 a;
    s32 i;

    for (i = 0; i < sWaveCount; i++) {
        if (sWaves[i].archive == archive && sWaves[i].number == number) {
            return &sWaves[i];
        }
    }
    if (sWaveCount == MOST_WAVES) {
        conv_stop("the DS cartridge's sounds: more than %d waves", MOST_WAVES);
    }
    file = FileOf(le16(RowOf(LIST_ARCHIVES, archive, 2)), "SWAR");
    if ((u32) number >= le32(At(&file, 0x38, 4))) {
        conv_stop("the DS cartridge's sounds: archive %d has no wave %d", archive, number);
    }
    at = le32(At(&file, 0x3C + 4 * number, 4));
    head = At(&file, at, WAVE_HEAD);
    before = le16(head + 6);
    words = le32(head + 8);
    from = At(&file, at + WAVE_HEAD, (u32) (before + words) * 4);
    wave = &sWaves[sWaveCount++];
    wave->archive = archive;
    wave->number = number;
    wave->period = le16(head + 4);
    switch (head[0]) {
        case WAVE_BYTES:
            wave->count = (before + words) * 4;
            a = before * 4;
            break;
        case WAVE_WORDS:
            wave->count = (before + words) * 2;
            a = before * 2;
            break;
        case WAVE_PACKED:
            if (before < 1) {
                conv_stop("the DS cartridge's sounds: wave %d loops into its own head", number);
            }
            wave->count = (before + words - 1) * 8;
            a = (before - 1) * 8;
            break;
        default:
            conv_stop("the DS cartridge's sounds: wave %d is of kind %d", number, head[0]);
    }
    wave->loopStart = head[1] ? a : -1;
    if (wave->period == 0 || wave->count == 0 || wave->loopStart >= wave->count) {
        conv_stop("the DS cartridge's sounds: wave %d is empty", number);
    }
    samples = dkr_pack_alloc((wave->count + 1) * sizeof(s16));
    if (head[0] == WAVE_PACKED) {
        PackedRead(from, samples, wave->count);
    } else {
        for (i = 0; i < wave->count; i++) {
            samples[i] = head[0] == WAVE_WORDS ? (s16) le16(from + 2 * i) : (s16) (from[i] << 8);
        }
    }
    wave->samples = samples;
    return wave;
}

/* ---- the banks ----------------------------------------------------------------------------- */

typedef struct Bank {
    Part file;
    s32 archives[ARCHIVES];
} Bank;

/* What an instrument plays: one record of ten bytes for all keys; one for each key of a span; or one up
   to each of eight keys. Those of the last two say before them what they play
   entry: its row in the bank's list, where the records' places and their keys go; exit: how many */
static s32 SoundsOf(const Bank *bank, s32 program, u32 *at, u8 *first, u8 *last) {
    const u8 *keys;
    u32 row;
    s32 count;
    s32 i;

    if ((u32) program >= le32(At(&bank->file, 0x38, 4))) {
        return 0;
    }
    row = le32(At(&bank->file, 0x3C + 4 * program, 4));
    count = 0;                          /* 1 is the kind of a wave */
    switch (row & 0xFF) {
        case 0:
            break;
        case 1:
            at[0] = row >> 8;
            first[0] = 0;
            last[0] = KEYS - 1;
            count = 1;
            break;
        case 16:
            keys = At(&bank->file, row >> 8, 2);
            if (keys[1] < keys[0] || keys[1] >= KEYS) {
                conv_stop("the DS cartridge's sounds: a program from key %d to %d", keys[0], keys[1]);
            }
            for (i = keys[0]; i <= keys[1]; i++, count++) {
                at[count] = (row >> 8) + 4 + 12 * count;
                first[count] = last[count] = (u8) i;
            }
            break;
        case 17:
            keys = At(&bank->file, row >> 8, 8);
            for (i = 0; i < 8; i++) {
                if (keys[i] < (count != 0 ? last[count - 1] + 1 : 0) || keys[i] >= KEYS) {
                    continue;           /* no key finds it */
                }
                at[count] = (row >> 8) + 10 + 12 * i;
                first[count] = count != 0 ? last[count - 1] + 1 : 0;
                last[count] = keys[i];
                count++;
            }
            break;
        default:
            conv_stop("the DS cartridge's sounds: a program of kind %d", row & 0xFF);
    }
    for (i = 0; i < count; i++) {
        if ((row & 0xFF) != 1 && le16(At(&bank->file, at[i] - 2, 2)) != 1) {
            conv_stop("the DS cartridge's sounds: program %d plays something else than a wave", program);
        }
    }
    return count;
}

static const Wave *WaveOf(const Bank *bank, const u8 *record) {
    s32 archive;

    archive = le16(record + 2);
    if (archive >= ARCHIVES || bank->archives[archive] == NO_ARCHIVE) {
        conv_stop("the DS cartridge's sounds: a bank has no archive %d", archive);
    }
    return WaveMake(bank->archives[archive], le16(record));
}

/* how much louder or quieter each time the player runs, for a decay or a release of 0 to 127 */
static u16 FallOf(s32 speed) {
    return speed >= 127 ? 0xFFFF : speed == 126 ? 0x3C00 : speed < 50 ? 2 * speed + 1 : 0x1E00 / (126 - speed);
}

static void SoundMake(TuneSound *sound, const Wave *wave, const u8 *record) {
    s32 loudness;

    if (record[5] > 127 || record[6] > 127 || record[7] > 127 || record[8] > 127) {
        conv_stop("the DS cartridge's sounds: a note that never ends");
    }
    sound->samples = wave->samples;
    sound->count = wave->count;
    sound->loopStart = wave->loopStart;
    sound->period = wave->period;
    sound->keyBase = record[4];
    sound->attack = record[5] < 109 ? 255 - record[5] : ds_sound_program(ATTACKS_AT, ATTACKS)[127 - record[5]];
    sound->decay = FallOf(record[6]);
    loudness = record[7] == 0 ? LEAST_LOUDNESS : (s32) floor(400.0 * log10(record[7] / 127.0) + 0.5);
    sound->sustain = (loudness < LEAST_LOUDNESS + 1 ? LEAST_LOUDNESS + 1 : loudness) * TUNE_LOUDNESS;
    sound->release = FallOf(record[8]);
    sound->pan = (s8) (record[9] - 64);
}

/* ---- the events ---------------------------------------------------------------------------- */

#define EVENT_REST 0x80
#define EVENT_PROGRAM 0x81
#define EVENT_TRACK 0x93
#define EVENT_JUMP 0x94
#define EVENT_CALL 0x95
#define EVENT_TEMPO 0xE1
#define EVENT_RETURN 0xFD
#define EVENT_TRACKS 0xFE
#define EVENT_END 0xFF

/* Goes through a tune's events on all ways through them, for the programs it asks for; one the player does
   not know ends the build */
static void EventsRead(const Part *events, u8 *programs) {
    static const u8 sOneByte[] = { 0xC0, 0xC1, 0xC4, 0xC5, 0xC7, 0xD4, 0xD5 };
    u8 *seen;
    u32 *ways;
    u32 at;
    u32 number;
    s32 count;
    s32 event;

    seen = calloc(events->size + 1, 1);
    ways = malloc((events->size + 1) * sizeof(u32));
    if (seen == NULL || ways == NULL) {
        conv_stop("the DS cartridge's sounds: no memory for a tune");
    }
    ways[0] = 0;
    count = 1;
    programs[0] = TRUE;
    while (count > 0) {
        at = ways[--count];
        while (at < events->size && !seen[at]) {
            seen[at] = TRUE;
            event = *At(events, at++, 1);
            if (event <= EVENT_REST || event == EVENT_PROGRAM) {
                at += event < EVENT_REST;       /* how hard the key is struck */
                for (number = 0;; at++) {
                    number = number << 7 | (*At(events, at, 1) & 0x7F);
                    if (!(*At(events, at, 1) & 0x80)) {
                        break;
                    }
                }
                at++;
                if (event == EVENT_PROGRAM) {
                    if (number >= TUNE_PROGRAMS) {
                        conv_stop("the DS cartridge's sounds: a tune asks for program %u", number);
                    }
                    programs[number] = TRUE;
                }
            } else if (event == EVENT_TRACK || event == EVENT_JUMP || event == EVENT_CALL) {
                at += event == EVENT_TRACK;
                number = le32(At(events, at - 1, 4)) >> 8;
                at += 3;
                if (number >= events->size) {
                    conv_stop("the DS cartridge's sounds: a tune goes on at 0x%X", number);
                }
                if (event == EVENT_JUMP) {
                    at = number;
                } else if (!seen[number]) {
                    ways[count++] = number;
                }
            } else if (event == EVENT_TEMPO || event == EVENT_TRACKS) {
                at += 2;
            } else if (event == EVENT_RETURN || event == EVENT_END) {
                break;
            } else if (memchr(sOneByte, event, sizeof(sOneByte)) != NULL) {
                at++;
            } else if (event != 0xFC) {         /* a loop's end */
                conv_stop("the DS cartridge's sounds: a tune has an event 0x%02X", event);
            }
        }
    }
    free(ways);
    free(seen);
}

static void TuneMake(s32 record, s32 number) {
    static u32 sPlaces[TUNE_PROGRAMS][KEYS];
    static u8 sFirst[TUNE_PROGRAMS][KEYS];
    static u8 sLast[TUNE_PROGRAMS][KEYS];
    s32 counts[TUNE_PROGRAMS];
    u8 programs[TUNE_PROGRAMS];
    const u8 *row;
    const u8 *from;
    Part file;
    Part events;
    Bank bank;
    Tune *tune;
    TuneProgram *program;
    u8 *bytes;
    u32 at;
    s32 i;
    s32 j;

    row = RowOf(LIST_TUNES, number, 12);
    file = FileOf(le16(row), "SSEQ");
    at = le32(At(&file, 0x18, 4));
    events.bytes = At(&file, at, 1);
    events.size = file.size - at;
    memset(programs, 0, sizeof(programs));
    EventsRead(&events, programs);

    from = RowOf(LIST_BANKS, le16(row + 4), 12);
    bank.file = FileOf(le16(from), "SBNK");
    for (i = 0; i < ARCHIVES; i++) {
        bank.archives[i] = le16(from + 4 + 2 * i);
    }
    for (i = 0; i < TUNE_PROGRAMS; i++) {
        counts[i] = programs[i] ? SoundsOf(&bank, i, sPlaces[i], sFirst[i], sLast[i]) : 0;
        for (j = 0; j < counts[i]; j++) {
            WaveOf(&bank, At(&bank.file, sPlaces[i][j], RECORD));
        }
    }

    dkr_pack_begin(PACK_ID(PACK_TUNE, record));
    tune = dkr_pack_alloc(sizeof(Tune));
    tune->volume = row[6];
    tune->size = events.size;
    bytes = dkr_pack_alloc(events.size);
    memcpy(bytes, events.bytes, events.size);
    tune->events = bytes;
    for (i = 0; i < TUNE_PROGRAMS; i++) {
        program = &tune->programs[i];
        program->count = counts[i];
        if (counts[i] == 0) {
            continue;
        }
        program->sounds = dkr_pack_alloc(counts[i] * sizeof(TuneSound));
        for (j = 0; j < counts[i]; j++) {
            from = At(&bank.file, sPlaces[i][j], RECORD);
            SoundMake(&program->sounds[j], WaveOf(&bank, from), from);
            program->sounds[j].keyMin = sFirst[i][j];
            program->sounds[j].keyMax = sLast[i][j];
        }
    }
    dkr_pack_end(tune);
}

/* ---- the voices ---------------------------------------------------------------------------- */

#define VOICES_AT 0x020981E8            /* characterVoices: three cries and three cheers of each character */
#define VOICES_ROW 24
#define SHORT_ROW 12                    /* in the file's list: where its events are, its bank, its volume */
#define VOICE_TRACKS 4
#define VOICE_EVENTS 16
#define TICK_RATE 96                    /* a second: 48 a beat at 120 beats */

/* one voice's notes: which wave, how high, how loud and when */
typedef struct VoiceNote {
    const Wave *wave;
    s32 steps;                          /* keys above the wave's own */
    f32 loudness;
    s32 tick;
} VoiceNote;

static s32 NumberRead(const Part *events, u32 *at) {
    s32 number;
    u8 byte;

    number = 0;
    do {
        byte = *At(events, (*at)++, 1);
        number = number << 7 | (byte & 0x7F);
    } while (byte & 0x80);
    return number;
}

/* a track of a voice: programs, rests and notes that last until their wave ends */
static s32 VoiceRead(const Part *events, u32 at, const Bank *bank, VoiceNote *notes, s32 count) {
    u32 places[KEYS];
    u8 first[KEYS];
    u8 last[KEYS];
    const u8 *record;
    s32 program;
    s32 sounds;
    s32 tick;
    s32 event;
    s32 hard;
    s32 i;
    s32 k;

    program = 0;
    tick = 0;
    for (i = 0; i < VOICE_EVENTS; i++) {
        event = *At(events, at++, 1);
        if (event < EVENT_REST) {
            hard = *At(events, at++, 1);
            sounds = SoundsOf(bank, program, places, first, last);
            for (k = 0; k < sounds && (event < first[k] || event > last[k]); k++) {
            }
            if (NumberRead(events, &at) != 0 || k == sounds || count == VOICE_TRACKS) {
                conv_stop("the DS cartridge's sounds: a voice of another kind");
            }
            record = At(&bank->file, places[k], RECORD);
            notes[count].wave = WaveOf(bank, record);
            notes[count].steps = event - record[4];
            notes[count].loudness = (hard / 127.0f) * (hard / 127.0f);
            notes[count].tick = tick;
            count++;
        } else if (event == EVENT_REST) {
            tick += NumberRead(events, &at);
        } else if (event == EVENT_PROGRAM) {
            program = NumberRead(events, &at);
        } else if (event == 0xC0) {     /* its side */
            at++;
        } else if (event == EVENT_END) {
            return count;
        } else {
            break;
        }
    }
    conv_stop("the DS cartridge's sounds: a voice has an event 0x%02X", event);
    return 0;
}

/* What a racer says: a wave, and with some the same again, later and softer, from the sides. That is made one
   wave here
   entry: its number among all that sounds but the tunes; exit: its samples, and how many a second */
static void VoiceMake(s32 number, DsVoice *voice) {
    VoiceNote notes[VOICE_TRACKS];
    const u8 *row;
    const u8 *from;
    Part file;
    Part events;
    Bank bank;
    s16 *samples;
    f32 sum;
    f32 loudest;
    u32 at;
    u32 way;
    s32 late;
    s32 count;
    s32 i;
    s32 k;

    file = FileOf(le16(RowOf(LIST_SHORT_TUNES, 0, 2)), "SSAR");
    if ((u32) number >= le32(At(&file, 0x1C, 4))) {
        conv_stop("the DS cartridge's sounds: no voice %d", number);
    }
    row = At(&file, 0x20 + SHORT_ROW * number, SHORT_ROW);
    at = le32(At(&file, 0x18, 4));
    events.bytes = At(&file, at, 1);
    events.size = file.size - at;
    from = RowOf(LIST_BANKS, le16(row + 4), 12);
    bank.file = FileOf(le16(from), "SBNK");
    for (i = 0; i < ARCHIVES; i++) {
        bank.archives[i] = le16(from + 4 + 2 * i);
    }
    at = le32(row);
    way = at;
    count = 0;
    if (*At(&events, way, 1) == EVENT_TRACKS) {
        for (way += 3; *At(&events, way, 1) == EVENT_TRACK; way += 5) {
        }
    }
    count = VoiceRead(&events, way, &bank, notes, count);
    if (way != at) {
        for (at += 3; at < way; at += 5) {
            count = VoiceRead(&events, le32(At(&events, at + 1, 4)) >> 8, &bank, notes, count);
        }
    }
    if (count == 0) {
        conv_stop("the DS cartridge's sounds: voice %d says nothing", number);
    }
    voice->rate = (f64) TUNE_RATE / notes[0].wave->period * exp2(notes[0].steps / 12.0);
    voice->count = 0;
    for (k = 0; k < count; k++) {
        if (notes[k].wave->period != notes[0].wave->period || notes[k].steps != notes[0].steps ||
            notes[k].wave->loopStart >= 0) {
            conv_stop("the DS cartridge's sounds: voice %d is of several pitches", number);
        }
        late = notes[k].tick * voice->rate / TICK_RATE;
        voice->count = late + notes[k].wave->count > voice->count ? late + notes[k].wave->count : voice->count;
    }
    samples = dkr_pack_alloc((voice->count + 1) * sizeof(s16));
    loudest = 0.0f;
    for (late = 0; late < 2; late++) {      /* how loud it is, then so that it fits */
        for (i = 0; i < voice->count; i++) {
            sum = 0.0f;
            for (k = 0; k < count; k++) {
                s32 there = i - (s32) (notes[k].tick * voice->rate / TICK_RATE);

                if (there >= 0 && there < notes[k].wave->count) {
                    sum += notes[k].wave->samples[there] * notes[k].loudness;
                }
            }
            if (late == 0) {
                loudest = fabsf(sum) > loudest ? fabsf(sum) : loudest;
            } else {
                samples[i] = (s16) lrintf(loudest > 32767.0f ? sum * 32767.0f / loudest : sum);
            }
        }
    }
    voice->samples = samples;
}

s32 conv_dsvoices(DsVoice *voices) {
    const u8 *row;
    s32 i;
    s32 k;

    if (!ds_present()) {
        return 0;
    }
    for (i = 0; i < NEW_RACERS; i++, voices += NEW_VOICES) {
        VoiceMake(le32(conv_select_row(i) + SELECT_VOICE), &voices[NEW_VOICE_CHOSEN]);
        row = ds_program(VOICES_AT + VOICES_ROW * conv_racer_number(i), VOICES_ROW);
        for (k = 0; k < NEW_VOICE_EACH; k++) {
            VoiceMake(le32(row + 4 * k), &voices[NEW_VOICE_CRY + k]);
            VoiceMake(le32(row + 4 * (NEW_VOICE_EACH + k)), &voices[NEW_VOICE_CHEER + k]);
        }
    }
    return NEW_RACERS * NEW_VOICES;
}

void conv_dstunes(void) {
    s32 i;

    if (!ds_present()) {
        return;
    }
    if (TRACK_TUNES != dstrack_count()) {
        conv_stop("the DS cartridge's %d tracks have %d tunes", dstrack_count(), TRACK_TUNES);
    }
    sSound.bytes = ds_card_file(SOUND_PATH, &sSound.size);
    if (memcmp(At(&sSound, 0, 0x30), "SDAT", 4) != 0) {
        conv_stop("the DS cartridge's file of sounds is of another kind");
    }
    for (i = 0; i < TRACK_TUNES; i++) {
        TuneMake(i, le16(ds_overlay(TRACKS_OVERLAY, sTrackInfos[i] + TUNE_FIELD, 2)));
    }
    TuneMake(TRACK_TUNES, le16(ds_overlay(FILM_OVERLAY, FILM_INFO + TUNE_FIELD, 2)));
}
