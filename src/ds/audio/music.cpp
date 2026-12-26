/* music.cpp: which piece of music plays, and which is next: the old one fades out first. The sixteen tracks of a piece
   have volumes of their own; zones of a level can fade them, so that the music changes with the place. */
#include "ds.h"
#include "nitro.h"
#include "sound.h"
#include "trigger.h"

extern "C" {

#define MUSIC_LOUDEST (0x7F * FX_ONE)

typedef struct {
    s16 musicNo;                    /* 0: -1 none */
    u16 volume;                     /* 2 */
    u16 framesIn;                   /* 4 */
    u16 framesOut;                  /* 6 */
} MusicRequest;

typedef struct {
    fx32 volume;                    /* 0 */
    fx32 wanted;                    /* 4 */
    fx32 step;                      /* 8 */
    u16 frames;                     /* C: left */
} MusicTrack;

/* Fades some tracks when the player comes into a zone. */
struct MusicTrackAction : TriggerAction {
    u16 tracks;                     /* 10: a bit for each */
    u16 volume;                     /* 12 */
    u16 frames;                     /* 14 */
};

/* Changes the music. */
struct MusicPlayAction : TriggerAction {
    s16 musicNo;                    /* 10 */
    u16 volume;                     /* 12 */
    u16 frames;                     /* 14 */
};

typedef struct {
    s16 kind;                       /* 00 */
    u8 f02[6];
    Vec pos;                        /* 08 */
    s32 tracks;                     /* 14 */
    fx32 radius;                    /* 18 */
} MusicPlace;

typedef struct TriggerSet TriggerSet;

extern MusicRequest gMusicRequest;
extern u8 gMusicPaused;
extern MusicTrack gMusicTracks[16];
extern u8 vtMusicAddZone[];

s32 fxClamp(s32 x, s32 min, s32 max);
MusicPlace *spawnerFindFirst(void *list, s32 kind);
MusicPlace *spawnerFindNext(void *list);
void *objectNewTagged(u32 size, s32 tag);
void objectFree(void *memory);
void triggerSetAddZone(TriggerSet *self, TriggerZone *zone);

void soundMusicStart(s32 musicNo);
void soundMusicStop(s32 frames);
void soundMusicPause(BOOL pause);
void soundMusicSetTempo(fx32 tempo);
void soundMusicMoveVolume(s32 volume, s32 frames);
s32 soundMusicCountPlaying(s32 musicNo);
void soundMusicSetTrackVolume(u32 tracks, s32 volume);

void musicStop(s32 frames);
void musicSetVolume(s32 volume, s32 frames);
void musicUpdateRequest(void);
void musicUpdateTracks(void);

/* @implements main:0201CF48 ds musicInit */
void musicInit(void)
{
    musicStop(0);
    gMusicRequest.musicNo = -1;
    gSound.musicNo = -1;
}

/* @implements main:0201CF68 ds musicPlay
   begins when the old one has faded out */
void musicPlay(s32 musicNo, s32 volume, s32 framesIn, s32 framesOut)
{
    if (gSound.musicNo != musicNo) {
        gMusicRequest.musicNo = musicNo;
        gMusicRequest.volume = volume;
        gMusicRequest.framesIn = framesIn;
        gMusicRequest.framesOut = framesOut;
        if (gSound.musicNo != -1) {
            soundMusicStop(gMusicRequest.framesOut);
        }
    }
}

/* @implements main:0201CF94 ds musicStart */
void musicStart(s32 musicNo, s32 volume, s32 frames)
{
    for (s32 i = 0; i < 16; i++) {
        gMusicTracks[i].volume = MUSIC_LOUDEST;
        gMusicTracks[i].wanted = MUSIC_LOUDEST;
        gMusicTracks[i].frames = 0;
    }
    soundMusicStop(0);
    if (musicNo != -1) {
        soundMusicStart(musicNo);
        musicSetVolume(volume, frames);
    } else {
        soundMusicStop(0);
    }
}

/* @implements main:0201CFDC ds musicStop */
void musicStop(s32 frames)
{
    musicPlay(-1, 0, 0, frames);
}

/* @implements main:0201CFF0 ds musicPause */
void musicPause(BOOL pause)
{
    if (gSound.musicNo != -1) {
        gMusicPaused = pause;
        soundMusicPause(pause);
    }
}

/* @implements main:0201D010 ds musicUpdate */
void musicUpdate(void)
{
    if (!gMusicPaused) {
        musicUpdateRequest();
        musicUpdateTracks();
    }
}

/* @implements main:0201D028 ds musicIsOver */
BOOL musicIsOver(void)
{
    return soundMusicCountPlaying(gSound.musicNo) <= 0 ? TRUE : FALSE;
}

/* @implements main:0201D044 ds musicIsRequested */
BOOL musicIsRequested(void)
{
    return gMusicRequest.musicNo != -1 ? TRUE : FALSE;
}

/* @implements main:0201D058 ds musicSetVolume */
void musicSetVolume(s32 volume, s32 frames)
{
    soundMusicMoveVolume(volume, frames);
}

/* @implements main:0201D060 ds musicFadeTracks */
void musicFadeTracks(u32 tracks, s32 volume, s32 frames)
{
    if (gSound.musicNo == -1) {
        return;
    }
    if (frames != 0) {
        for (s32 i = 0; i < 16; i++) {
            if (tracks & (1 << i)) {
                gMusicTracks[i].wanted = volume << 12;
                gMusicTracks[i].step = FX_Div((volume << 12) - gMusicTracks[i].volume, frames << 12);
                gMusicTracks[i].frames = frames;
            }
        }
    } else {
        soundMusicSetTrackVolume(tracks, volume);
        for (s32 i = 0; i < 16; i++) {
            if (tracks & (1 << i)) {
                gMusicTracks[i].volume = volume << 12;
            }
        }
    }
}

/* @implements main:0201D0D8 ds musicSetTempo */
void musicSetTempo(fx32 tempo)
{
    soundMusicSetTempo(tempo);
}

/* @implements main:0201D0E0 ds musicAddZone
   inside of it all tracks but the given ones are silent */
void musicAddZone(TriggerSet *set, fx32 x, fx32 z, fx32 radius, u16 tracks, u16 volume, s32 frames, s32 id)
{
    TriggerZone *zone;
    MusicTrackAction *others;
    MusicTrackAction *own;

    zone = (TriggerZone *) objectNewTagged(sizeof(TriggerZone), 0x13);
    if (zone != NULL) {
        zone = triggerZoneInit2(zone);
    }
    others = (MusicTrackAction *) objectNewTagged(sizeof(MusicTrackAction), 0x13);
    if (others != NULL) {
        triggerActionInit(others);
        *(void **) others = vtMusicAddZone;
    }
    own = (MusicTrackAction *) objectNewTagged(sizeof(MusicTrackAction), 0x13);
    if (own != NULL) {
        triggerActionInit(own);
        *(void **) own = vtMusicAddZone;
    }
    others->tracks = 0xFFFF;
    others->volume = 0;
    others->frames = frames;
    own->tracks = tracks;
    own->volume = volume;
    own->frames = frames;
    triggerZonePlace(zone, x, z, radius, id);
    triggerZoneAddAction(zone, others);
    triggerZoneAddAction(zone, own);
    triggerSetAddZone(set, zone);
}

/* @implements main:0201D178 ds musicAddZones
   for all places of kind 0x64 in a level */
BOOL musicAddZones(TriggerSet *set, void *places, s32 id, s32 frames)
{
    MusicPlace *place = spawnerFindFirst(places, 0x64);

    while (place != NULL) {
        musicAddZone(set, place->pos.x, place->pos.z, place->radius, place->tracks, 0x7F, frames, id);
        place = spawnerFindNext(places);
    }
    return FALSE;
}

/* @implements main:0201D1BC ds musicUpdateRequest */
void musicUpdateRequest(void)
{
    if (soundMusicCountPlaying(gSound.musicNo) == 0) {
        if (gMusicRequest.musicNo != -1) {
            musicStart(gMusicRequest.musicNo, gMusicRequest.volume, gMusicRequest.framesIn);
            gMusicRequest.musicNo = -1;
        } else {
            gSound.musicNo = -1;
        }
    }
}

/* @implements main:0201D1F8 ds musicUpdateTracks */
void musicUpdateTracks(void)
{
    for (s32 i = 0; i < 16; i++) {
        if (gMusicTracks[i].frames != 0) {
            gMusicTracks[i].volume += gMusicTracks[i].step;
            gMusicTracks[i].volume = fxClamp(gMusicTracks[i].volume, 0, MUSIC_LOUDEST);
            soundMusicSetTrackVolume((u16) (1 << i), gMusicTracks[i].volume >> 12);
            gMusicTracks[i].frames--;
        }
    }
}

/* @implements main:0201D240 ds musicPlayActionEnter */
void musicPlayActionEnter(MusicPlayAction *self, s32 id)
{
    musicPlay(self->musicNo, self->volume, self->frames, self->frames);
}

/* @implements main:0201D254 ds musicTrackActionEnter */
void musicTrackActionEnter(MusicTrackAction *self, s32 id)
{
    musicFadeTracks(self->tracks, self->volume, self->frames);
}

/* @implements main:0201D264 ds musicActionDestroy
   of the class the two are built on */
TriggerAction *musicActionDestroy(TriggerAction *self)
{
    triggerActionDestroy2(self);
    return self;
}

/* @implements main:0201D270 ds musicActionDelete */
TriggerAction *musicActionDelete(TriggerAction *self)
{
    triggerActionDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements main:0201D284 ds musicTrackActionDestroy */
MusicTrackAction *musicTrackActionDestroy(MusicTrackAction *self)
{
    triggerActionDestroy2(self);
    return self;
}

/* @implements main:0201D290 ds musicTrackActionDelete */
MusicTrackAction *musicTrackActionDelete(MusicTrackAction *self)
{
    triggerActionDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements main:0201D2A4 ds musicPlayActionDestroy */
MusicPlayAction *musicPlayActionDestroy(MusicPlayAction *self)
{
    triggerActionDestroy2(self);
    return self;
}

/* @implements main:0201D2B0 ds musicPlayActionDelete */
MusicPlayAction *musicPlayActionDelete(MusicPlayAction *self)
{
    triggerActionDestroy2(self);
    objectFree(self);
    return self;
}

}
