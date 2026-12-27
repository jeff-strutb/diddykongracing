/* audio.h: the game's sound: the banks, tables and sequences as the pack has them, the sounds with a
 * place, the engine sounds, and what a sound can be told. How the players and the synthesizer
 * work is alibrary.h's.
 */
#ifndef AUDIO_H
#define AUDIO_H

#include "types.h"

/* The sound the synthesizer makes, frames of left and right a second: what the console's clock
 * gave when it was asked for 22050 */
#define SOUND_RATE 22047

/* Makes the next frames of sound, left and right between -1 and 1, and runs the music and the sound
 * effects on by their time. The mixer's thread calls it (platform/audio/mixer.c) */
void SoundMix(f32 *lr, s32 frames);

/* The records of the kind PACK_SOUND (files.h), made by convert/sounds.c */
enum {
    PACK_SOUND_MUSIC_BANK,      /* ALBank: the instruments of the tunes */
    PACK_SOUND_BANK,            /* ALBank: one instrument, whose sounds are the sound effects */
    PACK_SOUND_SEQUENCES,       /* SequenceTable: the tunes and jingles */
    PACK_SOUND_TABLE,           /* SoundTable: how each sound effect of the game is played */
    PACK_SOUND_MUSIC_TABLE,     /* MusicTable: how each tune is played */
    PACK_SOUND_VEHICLES,        /* VehicleSoundTable: the engines */
    PACK_SOUND_SYNTH            /* SynthTables: the synthesizer's curves and its two effects */
};

typedef s32 ALMicroTime;
typedef u8 ALPan;

#define AL_STOPPED 0
#define AL_PLAYING 1
#define AL_STOPPING 2
#define AL_VOL_FULL 127
#define AL_PAN_CENTER 64

/* Banks */
typedef struct ALWaveTable {
    const s16 *samples;
    s32 count;                  /* past them the wave is silent */
    s32 loopStart;
    s32 loopEnd;                /* 0: it does not loop; else it goes on at loopStart from here, for ever */
} ALWaveTable;

typedef struct ALKeyMap {
    u8 velocityMin;             /* a sound effect: low bits of the next sound of its chain */
    u8 velocityMax;             /* a sound effect: the console's frames until that sound starts */
    u8 keyMin;                  /* a sound effect: volume group, top 2 bits of the next sound */
    u8 keyMax;                  /* a sound effect: effect mix, flags in the high 4 bits */
    u8 keyBase;
    s8 detune;
} ALKeyMap;

typedef struct ALEnvelope {
    ALMicroTime attackTime;
    ALMicroTime decayTime;      /* -1: sounds until stopped */
    ALMicroTime releaseTime;
    u8 attackVolume;
    u8 decayVolume;
} ALEnvelope;

typedef struct ALSound {
    const ALEnvelope *envelope;
    const ALKeyMap *keyMap;
    const ALWaveTable *wavetable;
    ALPan samplePan;
    u8 sampleVolume;
} ALSound;

typedef struct ALInstrument {
    u8 volume;
    ALPan pan;
    u8 priority;
    s16 bendRange;
    s16 soundCount;
    const ALSound *soundArray[];
} ALInstrument;

typedef struct ALBank {
    s16 instCount;
    const ALInstrument *instArray[];
} ALBank;

/* A tune in the compact form: 16 tracks of MIDI events, the later turns of what repeats told by
 * their distance back. A track is a stream of bytes; a loop's count is kept in it, so what plays is
 * a copy */
typedef struct ALSequence {
    u32 trackOffset[16];        /* into the bytes; 0: no such track */
    u32 division;               /* ticks to a quarter note */
    s32 size;
    const u8 *bytes;
} ALSequence;

/* A tune of the DS cartridge (tuneplayer.c), as that console's own sound program has it. Loudness is in
 * its unit there: 128 parts of a tenth of a decibel, 0 the full one */
#define TUNE_LOUDNESS 128
#define TUNE_PROGRAMS 128
#define TUNE_RATE 16756991              /* that console's clock for samples: a second of a period of 1 */

/* what a program plays on some keys */
typedef struct TuneSound {
    const s16 *samples;
    s32 count;                  /* past them the wave is silent */
    s32 loopStart;              /* or goes on from here; -1: it does not */
    s32 period;                 /* of a sample, on the key that is its own */
    s32 sustain;                /* loudness the note falls to */
    u16 decay;                  /* and by how much each time the player runs */
    u16 release;                /* the same when the key is let go */
    u8 attack;                  /* 256ths of the quietness that are left each time */
    u8 keyMin;
    u8 keyMax;
    u8 keyBase;
    s8 pan;
} TuneSound;

typedef struct TuneProgram {
    s32 count;                  /* 0: silent */
    TuneSound *sounds;
} TuneProgram;

typedef struct Tune {
    s32 volume;                 /* 0 to 127 */
    s32 size;
    const u8 *events;           /* the first track begins them; the others by their place in them */
    TuneProgram programs[TUNE_PROGRAMS];
} Tune;

typedef struct SequenceTable {
    s32 count;
    ALSequence sequences[];
} SequenceTable;

/* How a sound effect is played */
typedef struct SoundDef {
    u16 soundId;                /* its first sound in the bank, from 1; 0: no sound */
    u8 volume;
    u8 minVolume;               /* never quieter than this, however far */
    u8 pitch;                   /* percent */
    u8 pad5;
    u16 range;                  /* how far it is heard */
    u8 priority;                /* the console's: who was cut off for whom; not used */
    u8 pad9;
} SoundDef;

typedef struct SoundTable {
    s32 count;
    SoundDef sounds[];          /* one more than count, for the game takes that number as well */
} SoundTable;

/* How a tune is played */
typedef struct MusicDef {
    u8 volume;
    u8 tempo;                   /* beats a minute; 0: the tune's own */
    u8 reverb;
} MusicDef;

typedef struct MusicTable {
    s32 count;
    MusicDef tunes[];
} MusicTable;

/* The synthesizer's curves, and the numbers of an effect: how many delays, the length of its ring in
 * samples, then for each delay: its newer end and its older end, in samples back; how much of the older
 * goes into the newer and of the newer into the older; how much is heard; the rate and the depth of its
 * sway; what its low-pass is made for (0: none) */
typedef struct SynthTables {
    s16 power[128];             /* the volume of a side by the pan, of equal power: from 32767 to 0 */
    s16 taps[64][4];            /* how much of four samples goes into one that lies between the middle
                                   two, by 64ths of the way */
    f32 centUp;                 /* the ratio of a hundredth of a semitone, up and down */
    f32 centDown;
    const s32 *effects[2];      /* the tunes' and the sound effects' */
} SynthTables;

/* What a sound can be told (soundSend) */
#define SOUND_EVT_PLAY 0x0001
#define SOUND_EVT_STOP 0x0002
#define SOUND_EVT_PAN 0x0004            /* 0 to 127 */
#define SOUND_EVT_VOLUME 0x0008         /* 0 to 32767 */
#define SOUND_EVT_PITCH 0x0010          /* the bits of a float, 1.0 for its own */
#define SOUND_EVT_FRAME 0x0020
#define SOUND_EVT_DECAY 0x0040
#define SOUND_EVT_END 0x0080
#define SOUND_EVT_FXMIX 0x0100
#define SOUND_EVT_CHAIN 0x0200
#define SOUND_EVT_RELEASE 0x0400
#define SOUND_EVT_GROUP 0x0800
#define SOUND_EVT_STOP_LOOPED 0x1000

/* A sound that plays (alibrary.h). Its owner holds a pointer to it, which is cleared when it ends */
typedef struct SoundState SoundState;

/* what is heard of one: in a network race that is kept apart from the race (src/net/netsound.c) */
typedef struct SoundPointReal {
    SoundState *handle;
    u8 near;
    u8 played;
} SoundPointReal;

/* A sound that stays at a place in the world */
typedef struct SoundPoint {
    f32 x;
    f32 y;
    f32 z;
    u16 soundId;
    u8 volume;
    u8 pitch;                   /* percent */
    u8 minVolume;
    u8 flags;                   /* 2: one shot at coming near, 4: removed when it has played */
    s32 range;
    SoundPointReal real;
    struct SoundPoint **owner;
    u8 squared;                 /* the volume falls with the square */
    u32 serial;                 /* no other has it */
    s32 born;                   /* a network race's: the tick it began in */
    s32 length;                 /* and how many it lasts, -1: until stopped */
} SoundPoint;

/* The engine sounds of a character's vehicle */
typedef struct VehicleSoundDef {
    u16 sounds[2];
    u8 pitchSpeeds[2][5];       /* the speeds (percent) the pitches are given for */
    u8 volumeSpeeds[2][5];      /* the speeds the volumes are given for */
    u16 pitches[2][5];          /* pitch * 10000 */
    u8 volumes[2][5];
    u8 idleSound;
    u8 idleVolume;
    u8 idlePitchSlow;           /* percent */
    u8 idlePitchFast;
    u8 vs_3A;
    u8 vs_3B;
    s16 slidePitch;
    s16 throttleUp;
    s16 throttleDown;
    s16 rollPitch;
    s16 climbPitch;
    s16 throttleMax;
    s16 speedPitch;
    u8 basePitch;               /* percent */
} VehicleSoundDef;

typedef struct VehicleSoundTable {
    s32 count;
    VehicleSoundDef rows[];     /* by the vehicle times 10 and the character */
} VehicleSoundTable;

/* A racer's engine sounds (Racer.vehicleSound) */
typedef struct VehicleSound {
    u16 sounds[2];
    u8 pitchSpeeds[2][5];
    u8 volumeSpeeds[2][5];
    u16 pitches[2][5];
    u8 volumes[2][5];
    u8 idleSound;
    u8 idleVolume;
    u8 idlePitchSlow;
    u8 idlePitchFast;
    f32 boostPitch;             /* bananas raises it */
    f32 jumpPitch;
    u8 engineFlags;             /* bit 0: the first engine sound is off */
    SoundState *engines[2];
    SoundState *idle;
    f32 volume[2];
    f32 pitch[2];
    u8 vs_64;
    f32 doppler;
    f32 lastDistance[4];        /* to each player */
    u8 slotState;               /* 0: no slot, 1: starts next frame, 2: sounds */
    f32 x;
    f32 y;
    f32 z;
    f32 distance;
    u8 otherVolume;             /* as the players hear another racer */
    f32 otherPitch;
    s8 jitter;
    u8 pan;
    f32 holdPitch;
    u8 acceleratedVolume;
    u8 speed;                   /* percent */
    f32 throttle;
    SoundState *skid;
    u16 skidVolume;
    f32 throttleUp;
    f32 throttleDown;
    u8 vs_B8;
    f32 slidePitch;
    f32 rollPitch;
    f32 climbPitch;
    f32 throttleMax;
    f32 speedPitch;
    u8 skidTime;
    f32 basePitch;
    u8 diving;
    SoundState *dive;
} VehicleSound;

#endif
