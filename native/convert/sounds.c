/* sounds.c: the sound's records (PACK_SOUND, audio.h): the two banks with their samples decoded, the
 * tunes, the tables of how each sound, tune and engine is played, and the synthesizer's curves.
 *
 * Cartridge file 39 holds all of it, file 38 says where in it each part begins. A bank is as the
 * console's audio library had it: records that name each other by their place in the bank, and waves
 * packed four bits to a sample, 16 samples in 9 bytes.
 *
 * What the racers of the DS cartridge say comes behind this one's: the last sounds of the bank, and the last
 * rows of the table. How far one is heard is as with the racer of this cartridge they are like.
 */
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "convert.h"
#include "dsracers.h"
#include "audio.h"

/* the parts of file 39, words of file 38 */
enum {
    PART_MUSIC_SAMPLES,         /* the music bank is before them */
    PART_BANK,
    PART_BANK_SAMPLES,
    PART_UNUSED,
    PART_SEQUENCES,
    PART_MUSIC_TABLE,
    PART_SOUND_TABLE,
    PART_VEHICLES,
    PART_EFFECT,
    PART_END,
    PARTS
};

#define FILE_PARTS 38
#define FILE_SOUND 39

#define BANK_REVISION 0x4231
#define SEQUENCE_REVISION 0x5331
#define WAVE_PACKED 0
#define WAVE_PLAIN 1
#define FRAME_BYTES 9           /* a packed frame */
#define FRAME 16                /* its samples */
#define MOST_WAVES 1024

#define MIDDLE_C 60             /* the key of a wave that is played as fast as the sound goes */

#define SOUND_ROW 10            /* the tables' rows in the cartridge */
#define MUSIC_ROW 3
#define VEHICLE_ROW 0x4C
#define CHARACTERS_ROWS 32      /* three vehicles of ten characters, and what the game takes for the eleventh
                                   and twelfth of the last */

/* the program's data */
#define POWER_AT 0x800E37A0     /* the volume of a side by the pan */
#define TAPS_AT 0x800E99A0      /* the resampler's table: 64 places of four */
#define CENT_UP_AT 0x800E94C0
#define CENT_DOWN_AT 0x800E94C4
#define BIG_ROOM_AT 0x800DCF28  /* the sound effects' effect */

static const u8 *gFile;         /* file 39 */
static u32 gPart[PARTS];

/* a bank as it is read, and its waves made so far */
typedef struct BankFile {
    const u8 *bytes;
    u32 size;
    const u8 *samples;
    u32 samplesSize;
    s32 waves;
    u32 waveAt[MOST_WAVES];
    ALWaveTable *wave[MOST_WAVES];
} BankFile;

static BankFile gBank;

static DsVoice sVoices[NEW_RACERS * NEW_VOICES];
static ALWaveTable *sVoiceWaves[NEW_RACERS * NEW_VOICES];
static s32 sVoiceCount;
static const s8 sLike[NEW_RACERS] = NEW_LIKE;
static s32 sVoiceFirst;                 /* the number of the first in the bank */

static s16 bes16(const u8 *p) {
    return (s16) be16(p);
}

static s32 clamp16(s32 x) {
    return x > 32767 ? 32767 : x < -32768 ? -32768 : x;
}

/* bytes of the bank */
static const u8 *bankAt(u32 at, u32 size) {
    if (at > gBank.size || size > gBank.size - at) {
        conv_stop("sound: a bank's record at 0x%X is outside it", at);
    }
    return gBank.bytes + at;
}

/* one packed frame
   entry: its 9 bytes, the predictors (two rows of 8 each) and how many, the last two samples before it,
   where the 16 go; exit: the last two are its own */
static void frameUnpack(const u8 *frame, const u8 *book, s32 predictors, s32 *before, s16 *out) {
    s32 scale;
    s32 predictor;
    s32 half;
    s32 i;
    s32 k;
    s32 sum;
    s32 step[8];
    s32 made[8];
    const u8 *older;
    const u8 *newer;

    scale = frame[0] >> 4;
    predictor = frame[0] & 15;
    if (predictor >= predictors) {
        conv_stop("sound: a wave asks for predictor %d of %d", predictor, predictors);
    }
    older = book + predictor * 32;
    newer = older + 16;
    for (half = 0; half < 2; half++) {
        for (i = 0; i < 8; i++) {
            k = frame[1 + half * 4 + i / 2];
            k = i & 1 ? k & 15 : k >> 4;
            step[i] = (k >= 8 ? k - 16 : k) * (1 << scale);
        }
        for (i = 0; i < 8; i++) {
            sum = step[i] * 2048 + bes16(older + 2 * i) * before[0] + bes16(newer + 2 * i) * before[1];
            for (k = 0; k < i; k++) {
                sum += bes16(newer + 2 * k) * step[i - 1 - k];
            }
            made[i] = clamp16(sum >> 11);
        }
        for (i = 0; i < 8; i++) {
            out[half * 8 + i] = made[i];
        }
        before[0] = made[6];
        before[1] = made[7];
    }
}

/* A wave of the bank, once however many sounds have it: its samples, and its loop.
   A packed loop goes on from a state of its own, 16 samples kept with it. Where they are those the wave
   itself has there, the loop reads the same samples again; where they are not, the part that repeats
   follows the wave a second time, made from the state */
static ALWaveTable *waveMake(u32 at) {
    ALWaveTable *wave;
    const u8 *row;
    const u8 *data;
    const u8 *loop;
    const u8 *book;
    s16 *samples;
    s16 *all;
    s16 state[FRAME];
    s32 before[2];
    u32 base;
    s32 length;
    s32 count;
    s32 frames;
    s32 predictors;
    s32 start;
    s32 end;
    s32 first;
    s32 i;
    u32 loopAt;

    for (i = 0; i < gBank.waves; i++) {
        if (gBank.waveAt[i] == at) {
            return gBank.wave[i];
        }
    }
    if (gBank.waves == MOST_WAVES) {
        conv_stop("sound: more than %d waves in a bank", MOST_WAVES);
    }
    row = bankAt(at, 16);
    base = be32(row);
    length = be32(row + 4);
    loopAt = be32(row + 12);
    if (length < 0 || base > gBank.samplesSize || (u32) length > gBank.samplesSize - base) {
        conv_stop("sound: the samples of the wave at 0x%X are outside the file", at);
    }
    data = gBank.samples + base;
    book = NULL;
    predictors = 0;
    if (row[8] == WAVE_PACKED) {
        frames = length / FRAME_BYTES;
        count = frames * FRAME;
        book = bankAt(be32(bankAt(at + 16, 4)), 8);
        predictors = be32(book + 4);
        if (be32(book) != 2 || predictors < 1 || predictors > 16) {
            conv_stop("sound: the wave at 0x%X has a book of order %u with %d predictors", at, be32(book), predictors);
        }
        book = bankAt(be32(bankAt(at + 16, 4)) + 8, predictors * 32);
        all = calloc(count + 1, sizeof(s16));
        before[0] = before[1] = 0;
        for (i = 0; all != NULL && i < frames; i++) {
            frameUnpack(data + i * FRAME_BYTES, book, predictors, before, all + i * FRAME);
        }
    } else if (row[8] == WAVE_PLAIN) {
        count = length / 2;
        all = calloc(count + 1, sizeof(s16));
        for (i = 0; all != NULL && i < count; i++) {
            all[i] = bes16(data + 2 * i);
        }
    } else {
        conv_stop("sound: the wave at 0x%X is of kind %d", at, row[8]);
    }
    if (all == NULL) {
        conv_stop("sound: no memory for a wave");
    }

    wave = dkr_pack_alloc(sizeof(ALWaveTable));
    wave->count = count;
    start = end = 0;
    if (loopAt != 0) {
        loop = bankAt(loopAt, 12);
        start = be32(loop);
        end = be32(loop + 4);
        if (be32(loop + 8) == 0) {
            end = 0;
        } else if (be32(loop + 8) != 0xFFFFFFFF || start < 0 || end <= start || end > count) {
            conv_stop("sound: the wave at 0x%X loops from %d to %d of %d, %d times", at, start, end, count,
                      (s32) be32(loop + 8));
        }
    }
    if (end != 0) {
        first = start & ~(FRAME - 1);
        if (row[8] == WAVE_PACKED) {
            loop = bankAt(loopAt + 12, 2 * FRAME);
            for (i = 0; i < FRAME; i++) {
                state[i] = bes16(loop + 2 * i);
            }
        }
        if (row[8] == WAVE_PLAIN || memcmp(state, all + first, sizeof(state)) == 0) {
            wave->count = end;
            wave->loopStart = start;
            wave->loopEnd = end;
        } else {
            wave->count = end + end - start;
            wave->loopStart = end;
            wave->loopEnd = wave->count;
        }
    }
    samples = dkr_pack_alloc((wave->count + 1) * sizeof(s16));
    memcpy(samples, all, (end != 0 ? end : count) * sizeof(s16));
    if (end != 0 && wave->loopStart == end) {
        /* the part again, from its state */
        memcpy(all + first, state, sizeof(state));
        before[0] = state[FRAME - 2];
        before[1] = state[FRAME - 1];
        for (i = first / FRAME + 1; i * FRAME < end; i++) {
            frameUnpack(data + i * FRAME_BYTES, book, predictors, before, all + i * FRAME);
        }
        memcpy(samples + end, all + start, (end - start) * sizeof(s16));
    }
    wave->samples = samples;
    free(all);
    gBank.waveAt[gBank.waves] = at;
    gBank.wave[gBank.waves] = wave;
    gBank.waves++;
    return wave;
}

/* a sound of the bank, with its envelope and key map */
static ALSound *soundMake(u32 at) {
    ALSound *sound;
    ALEnvelope *envelope;
    ALKeyMap *keyMap;
    const u8 *row;
    const u8 *from;

    row = bankAt(at, 14);
    sound = dkr_pack_alloc(sizeof(ALSound));
    envelope = dkr_pack_alloc(sizeof(ALEnvelope));
    keyMap = dkr_pack_alloc(sizeof(ALKeyMap));
    from = bankAt(be32(row), 14);
    envelope->attackTime = be32(from);
    envelope->decayTime = be32(from + 4);
    envelope->releaseTime = be32(from + 8);
    envelope->attackVolume = from[12];
    envelope->decayVolume = from[13];
    from = bankAt(be32(row + 4), 6);
    keyMap->velocityMin = from[0];
    keyMap->velocityMax = from[1];
    keyMap->keyMin = from[2];
    keyMap->keyMax = from[3];
    keyMap->keyBase = from[4];
    keyMap->detune = (s8) from[5];
    sound->envelope = envelope;
    sound->keyMap = keyMap;
    sound->wavetable = waveMake(be32(row + 8));
    sound->samplePan = row[12];
    sound->sampleVolume = row[13];
    return sound;
}

/* the waves of the new racers' voices */
static void voicesMake(void) {
    s32 i;

    sVoiceCount = conv_dsvoices(sVoices);
    for (i = 0; i < sVoiceCount; i++) {
        sVoiceWaves[i] = dkr_pack_alloc(sizeof(ALWaveTable));
        sVoiceWaves[i]->count = sVoices[i].count;
        sVoiceWaves[i]->samples = (s16 *) sVoices[i].samples;
    }
}

/* one of them as a sound: played once, as high as it was recorded */
static ALSound *voiceSoundMake(s32 voice) {
    ALSound *sound;
    ALEnvelope *envelope;
    ALKeyMap *keyMap;
    s32 cents;

    sound = dkr_pack_alloc(sizeof(ALSound));
    envelope = dkr_pack_alloc(sizeof(ALEnvelope));
    keyMap = dkr_pack_alloc(sizeof(ALKeyMap));
    envelope->decayTime = (s32) (sVoices[voice].count * 1000000.0 / SOUND_RATE);
    envelope->attackVolume = envelope->decayVolume = 127;
    cents = (s32) floor(1200.0 * log2(sVoices[voice].rate / SOUND_RATE) + 0.5) + MIDDLE_C * 100;
    keyMap->keyBase = cents / 100;
    keyMap->detune = cents % 100;
    sound->envelope = envelope;
    sound->keyMap = keyMap;
    sound->wavetable = sVoiceWaves[voice];
    sound->samplePan = 64;
    sound->sampleVolume = 127;
    return sound;
}

/* A bank: first the waves, which many sounds share, then the record with all else.
   Some instruments ask for a tremble, bytes 4 to 11 of theirs; the game's players never did it
   entry: its record's number, its place and size in file 39, its samples' */
static void bankMake(s32 record, u32 at, u32 size, u32 samples, u32 samplesSize) {
    ALBank *bank;
    ALInstrument *instrument;
    const u8 *header;
    const u8 *row;
    s32 instruments;
    s32 sounds;
    s32 more;
    s32 i;
    s32 j;

    gBank.bytes = gFile + at;
    gBank.size = size;
    gBank.samples = gFile + samples;
    gBank.samplesSize = samplesSize;
    gBank.waves = 0;
    header = bankAt(0, 8);
    if (be16(header) != BANK_REVISION || be16(header + 2) != 1) {
        conv_stop("sound: a bank file of revision 0x%X with %d banks", be16(header), be16(header + 2));
    }
    header = bankAt(be32(header + 4), 12);
    instruments = be16(header);
    if (be32(header + 8) != 0) {
        conv_stop("sound: a bank with an instrument for percussion");
    }
    bankAt((u32) (header - gBank.bytes) + 12, instruments * 4);
    for (i = 0; i < instruments; i++) {
        row = bankAt(be32(header + 12 + 4 * i), 16);
        sounds = be16(row + 14);
        bankAt((u32) (row - gBank.bytes) + 16, sounds * 4);
        for (j = 0; j < sounds; j++) {
            waveMake(be32(bankAt(be32(row + 16 + 4 * j), 14) + 8));
        }
    }

    if (record == PACK_SOUND_BANK) {
        voicesMake();
    }

    dkr_pack_begin(PACK_ID(PACK_SOUND, record));
    bank = dkr_pack_alloc(sizeof(ALBank) + instruments * sizeof(bank->instArray[0]));
    bank->instCount = instruments;
    for (i = 0; i < instruments; i++) {
        row = bankAt(be32(header + 12 + 4 * i), 16);
        sounds = be16(row + 14);
        more = record == PACK_SOUND_BANK && i == 0 ? sVoiceCount : 0;
        instrument = dkr_pack_alloc(sizeof(ALInstrument) + (sounds + more) * sizeof(instrument->soundArray[0]));
        instrument->volume = row[0];
        instrument->pan = row[1];
        instrument->priority = row[2];
        instrument->bendRange = bes16(row + 12);
        instrument->soundCount = sounds + more;
        for (j = 0; j < sounds; j++) {
            instrument->soundArray[j] = soundMake(be32(row + 16 + 4 * j));
        }
        if (more != 0) {
            sVoiceFirst = sounds + 1;
            for (j = 0; j < more; j++) {
                instrument->soundArray[sounds + j] = voiceSoundMake(j);
            }
        }
        bank->instArray[i] = instrument;
    }
    dkr_pack_end(bank);
}

s32 conv_tune_count(void) {
    const u8 *parts;
    const u8 *file;
    u32 size;
    u32 at;

    parts = conv_file(FILE_PARTS, &size);
    if (size < 4 * PARTS) {
        conv_stop("sound: file %d has %u bytes", FILE_PARTS, size);
    }
    at = be32(parts + 4 * PART_SEQUENCES);
    file = conv_file(FILE_SOUND, &size);
    if (size < 4 || at > size - 4) {
        conv_stop("sound: the tunes begin at 0x%X of 0x%X", at, size);
    }
    return be16(file + at + 2);
}

/* the tunes: the 16 places and the division at the head of each are read, its bytes stay as they are */
static void sequencesMake(void) {
    SequenceTable *table;
    ALSequence *tune;
    const u8 *from;
    u8 *bytes;
    u32 size;
    u32 at;
    s32 count;
    s32 i;
    s32 j;

    from = gFile + gPart[PART_SEQUENCES];
    size = gPart[PART_MUSIC_TABLE] - gPart[PART_SEQUENCES];
    count = be16(from + 2);
    if (be16(from) != SEQUENCE_REVISION || 4 + (u32) count * 8 > size) {
        conv_stop("sound: %d tunes of revision 0x%X", count, be16(from));
    }
    dkr_pack_begin(PACK_ID(PACK_SOUND, PACK_SOUND_SEQUENCES));
    table = dkr_pack_alloc(sizeof(SequenceTable) + count * sizeof(ALSequence));
    table->count = count;
    for (i = 0; i < count; i++) {
        tune = &table->sequences[i];
        at = be32(from + 4 + 8 * i);
        tune->size = be32(from + 8 + 8 * i);
        if (tune->size < 68 || at > size || (u32) tune->size > size - at) {
            conv_stop("sound: tune %d is outside the file", i);
        }
        bytes = dkr_pack_alloc(tune->size);
        memcpy(bytes, from + at, tune->size);
        for (j = 0; j < 16; j++) {
            tune->trackOffset[j] = be32(bytes + 4 * j);
            if (tune->trackOffset[j] >= (u32) tune->size) {
                conv_stop("sound: track %d of tune %d is outside it", j, i);
            }
        }
        tune->division = be32(bytes + 64);
        tune->bytes = bytes;
    }
    dkr_pack_end(table);
}

/* how each sound effect is played; the row past the last is what lies there in the cartridge */
static void soundTableMake(void) {
    SoundTable *table;
    SoundDef *row;
    const u8 *from;
    s32 count;
    s32 kind;
    s32 like;
    s32 i;

    count = (gPart[PART_VEHICLES] - gPart[PART_SOUND_TABLE]) / SOUND_ROW;
    dkr_pack_begin(PACK_ID(PACK_SOUND, PACK_SOUND_TABLE));
    table = dkr_pack_alloc(sizeof(SoundTable) + (count + sVoiceCount + 1) * sizeof(SoundDef));
    table->count = count + sVoiceCount;
    for (i = 0; i <= count; i++) {
        row = &table->sounds[i];
        from = gFile + gPart[PART_SOUND_TABLE] + i * SOUND_ROW;
        row->soundId = be16(from);
        row->volume = from[2];
        row->minVolume = from[3];
        row->pitch = from[4];
        row->pad5 = from[5];
        row->range = be16(from + 6);
        row->priority = from[8];
        row->pad9 = from[9];
    }
    for (i = 0; i < sVoiceCount; i++) {
        kind = i % NEW_VOICES;
        row = &table->sounds[count + 1 + i];
        like = kind == NEW_VOICE_CHOSEN ? SOUND_TAKEN
               : kind < NEW_VOICE_CRY   ? SOUND_CHEER + VOICE_STEP * (kind - NEW_VOICE_CHEER)
                                        : SOUND_CRY + VOICE_STEP * (kind - NEW_VOICE_CRY);
        *row = table->sounds[like + sLike[i / NEW_VOICES]];
        row->soundId = sVoiceFirst + i;
        row->volume = 127;              /* there they are all as loud */
        row->pitch = 100;
    }
    dkr_pack_end(table);
}

/* how each tune is played */
static void musicTableMake(void) {
    MusicTable *table;
    const u8 *from;
    s32 count;
    s32 i;

    count = (gPart[PART_SOUND_TABLE] - gPart[PART_MUSIC_TABLE]) / MUSIC_ROW;
    dkr_pack_begin(PACK_ID(PACK_SOUND, PACK_SOUND_MUSIC_TABLE));
    table = dkr_pack_alloc(sizeof(MusicTable) + count * sizeof(MusicDef));
    table->count = count;
    for (i = 0; i < count; i++) {
        from = gFile + gPart[PART_MUSIC_TABLE] + i * MUSIC_ROW;
        table->tunes[i].volume = from[0];
        table->tunes[i].tempo = from[1];
        table->tunes[i].reverb = from[2];
    }
    dkr_pack_end(table);
}

/* the engines */
static void vehiclesMake(void) {
    VehicleSoundTable *table;
    VehicleSoundDef *row;
    const u8 *from;
    s32 i;
    s32 j;
    s32 k;

    dkr_pack_begin(PACK_ID(PACK_SOUND, PACK_SOUND_VEHICLES));
    table = dkr_pack_alloc(sizeof(VehicleSoundTable) + CHARACTERS_ROWS * sizeof(VehicleSoundDef));
    table->count = CHARACTERS_ROWS;
    for (i = 0; i < CHARACTERS_ROWS; i++) {
        row = &table->rows[i];
        from = gFile + gPart[PART_VEHICLES] + i * VEHICLE_ROW;
        for (j = 0; j < 2; j++) {
            row->sounds[j] = be16(from + 2 * j);
            for (k = 0; k < 5; k++) {
                row->pitchSpeeds[j][k] = from[0x04 + 5 * j + k];
                row->volumeSpeeds[j][k] = from[0x0E + 5 * j + k];
                row->pitches[j][k] = be16(from + 0x18 + 2 * (5 * j + k));
                row->volumes[j][k] = from[0x2C + 5 * j + k];
            }
        }
        row->idleSound = from[0x36];
        row->idleVolume = from[0x37];
        row->idlePitchSlow = from[0x38];
        row->idlePitchFast = from[0x39];
        row->vs_3A = from[0x3A];
        row->vs_3B = from[0x3B];
        row->slidePitch = bes16(from + 0x3C);
        row->throttleUp = bes16(from + 0x3E);
        row->throttleDown = bes16(from + 0x40);
        row->rollPitch = bes16(from + 0x42);
        row->climbPitch = bes16(from + 0x44);
        row->throttleMax = bes16(from + 0x46);
        row->speedPitch = bes16(from + 0x48);
        row->basePitch = from[0x4A];
    }
    dkr_pack_end(table);
}

/* the numbers of an effect: how many delays, the ring's length, eight for each delay */
static const s32 *effectMake(const u8 *from) {
    s32 *effect;
    s32 count;
    s32 i;

    count = be32(from);
    if (count < 1 || count > 16) {
        conv_stop("sound: an effect of %d delays", count);
    }
    count = 2 + 8 * count;
    effect = dkr_pack_alloc(count * sizeof(s32));
    for (i = 0; i < count; i++) {
        effect[i] = be32(from + 4 * i);
    }
    return effect;
}

/* the synthesizer's curves and effects */
static void synthMake(void) {
    SynthTables *tables;
    const u8 *from;
    s32 i;
    s32 j;

    dkr_pack_begin(PACK_ID(PACK_SOUND, PACK_SOUND_SYNTH));
    tables = dkr_pack_alloc(sizeof(SynthTables));
    from = dkr_data_bytes(POWER_AT, sizeof(tables->power));
    for (i = 0; i < 128; i++) {
        tables->power[i] = bes16(from + 2 * i);
    }
    from = dkr_data_bytes(TAPS_AT, sizeof(tables->taps));
    for (i = 0; i < 64; i++) {
        for (j = 0; j < 4; j++) {
            tables->taps[i][j] = bes16(from + 2 * (4 * i + j));
        }
    }
    tables->centUp = bef32(dkr_data_bytes(CENT_UP_AT, 4));
    tables->centDown = bef32(dkr_data_bytes(CENT_DOWN_AT, 4));
    tables->effects[0] = effectMake(gFile + gPart[PART_EFFECT]);
    from = dkr_data_bytes(BIG_ROOM_AT, 4);
    tables->effects[1] = effectMake(dkr_data_bytes(BIG_ROOM_AT, 8 + 32 * be32(from)));
    dkr_pack_end(tables);
}

void conv_sounds(void) {
    const u8 *parts;
    u32 size;
    s32 i;

    parts = conv_file(FILE_PARTS, &size);
    if (size < 4 * PARTS) {
        conv_stop("sound: file %d has %u bytes", FILE_PARTS, size);
    }
    gFile = conv_file(FILE_SOUND, &size);
    for (i = 0; i < PARTS; i++) {
        gPart[i] = be32(parts + 4 * i);
        if (gPart[i] > size) {
            conv_stop("sound: part %d begins at 0x%X of 0x%X", i, gPart[i], size);
        }
    }
    bankMake(PACK_SOUND_MUSIC_BANK, 0, gPart[PART_MUSIC_SAMPLES], gPart[PART_MUSIC_SAMPLES],
             gPart[PART_BANK] - gPart[PART_MUSIC_SAMPLES]);
    bankMake(PACK_SOUND_BANK, gPart[PART_BANK], gPart[PART_BANK_SAMPLES] - gPart[PART_BANK], gPart[PART_BANK_SAMPLES],
             gPart[PART_SEQUENCES] - gPart[PART_BANK_SAMPLES]);
    sequencesMake();
    soundTableMake();
    musicTableMake();
    vehiclesMake();
    synthMake();
}
