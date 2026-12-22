/* kindtable.c: what each kind of object (Object.behaviorId) asks for and which functions run it: the
 * size of its own data, the parts it hangs on the object, its init function and its function for each
 * frame. Behind it the log of the last objects made, for the crash screen.
 */
#include "game.h"
#include "actor.h"

/* what a kind asks for besides its models */
#define PART_SHADING 0x01
#define PART_SHADOW 0x02
#define PART_WATER_EFFECT 0x04
#define PART_8 0x08
#define PART_INTERACTION 0x10
#define PART_COLLISION 0x20

/* The data of three kinds hold matrices and start at 16 bytes: what is added to get there counts too */
#define TO_16(address) (16 - ((s32) (address) & 0xF))

#define OBJECT_LOG_SIZE 128

extern s32 gObjectLogNext;
extern s16 gObjectLog[OBJECT_LOG_SIZE];

void crashNoteObject(s32 slot, s32 value);

void racerInit(Object *obj, ObjectEntry *entry);
void sceneryInit(Object *obj, ObjectEntry *entry);
void fishInit(Object *obj, ObjectEntry *entry);
void animatorInit(Object *obj, ObjectEntry *entry);
void smokeInit(Object *obj, ObjectEntry *entry);
void burstInit(Object *obj, ObjectEntry *entry);
void explosionInit(Object *obj, ObjectEntry *entry);
void exitInit(Object *obj, ObjectEntry *entry);
void pointSoundInit(Object *obj, ObjectEntry *entry);
void lineSoundInit(Object *obj, ObjectEntry *entry);
void reverbInit(Object *obj, ObjectEntry *entry);
void cameraControlInit(Object *obj, ObjectEntry *entry);
void setupPointInit(Object *obj, ObjectEntry *entry);
void dinosaurInit(Object *obj, ObjectEntry *entry);
void checkpointInit(Object *obj, ObjectEntry *entry);
void vehicleGateInit(Object *obj, ObjectEntry *entry);
void bonusGateInit(Object *obj, ObjectEntry *entry);
void doorInit(Object *obj, ObjectEntry *entry);
void ttDoorInit(Object *obj, ObjectEntry *entry);
void cameraNodeInit(Object *obj, ObjectEntry *entry);
void nodeInit(Object *obj, ObjectEntry *entry);
void weaponBalloonInit(Object *obj, ObjectEntry *entry);
void kind23Init(Object *obj, ObjectEntry *entry);
void weaponInit(Object *obj, ObjectEntry *entry);
void skyControlInit(Object *obj, ObjectEntry *entry);
void torchInit(Object *obj, ObjectEntry *entry);
void texScrollInit(Object *obj, ObjectEntry *entry);
void timekeeperInit(Object *obj, ObjectEntry *entry);
void bananaInit(Object *obj, ObjectEntry *entry);
void lightInit(Object *obj, ObjectEntry *entry);
void buoyInit(Object *obj, ObjectEntry *entry);
void logInit(Object *obj, ObjectEntry *entry);
void weatherZoneInit(Object *obj, ObjectEntry *entry);
void bridgeInit(Object *obj, ObjectEntry *entry);
void bridgeSwitchInit(Object *obj, ObjectEntry *entry);
void kind40Init(Object *obj, ObjectEntry *entry);
void lensFlareInit(Object *obj, ObjectEntry *entry);
void lensFlareSwitchInit(Object *obj, ObjectEntry *entry);
void eggInit(Object *obj, ObjectEntry *entry);
void eggCreatorInit(Object *obj, ObjectEntry *entry);
void characterFlagInit(Object *obj, ObjectEntry *entry);
void animationInit(Object *obj, ObjectEntry *entry);
void infoPointInit(Object *obj, ObjectEntry *entry);
void triggerInit(Object *obj, ObjectEntry *entry);
void airZipperInit(Object *obj, ObjectEntry *entry);
void ghostInit(Object *obj, ObjectEntry *entry);
void waveGeneratorInit(Object *obj, ObjectEntry *entry);
void butterflyInit(Object *obj, ObjectEntry *entry);
void wardenInit(Object *obj, ObjectEntry *entry);
void worldKeyInit(Object *obj, ObjectEntry *entry);
void bananaSpawnerInit(Object *obj, ObjectEntry *entry);
void bananaThiefInit(Object *obj, ObjectEntry *entry);
void lavaSpurtInit(Object *obj, ObjectEntry *entry);
void positionArrowInit(Object *obj, ObjectEntry *entry);
void solidAnimatedInit(Object *obj, ObjectEntry *entry);
void solidPlainInit(Object *obj, ObjectEntry *entry);
void solidNoisyInit(Object *obj, ObjectEntry *entry);
void solidPlainNoisyInit(Object *obj, ObjectEntry *entry);
void musicFadeInit(Object *obj, ObjectEntry *entry);
void musicPointInit(Object *obj, ObjectEntry *entry);
void musicSetInit(Object *obj, ObjectEntry *entry);
void effectBoxInit(Object *obj, ObjectEntry *entry);
void trophyCabinetInit(Object *obj, ObjectEntry *entry);
void bubblerInit(Object *obj, ObjectEntry *entry);
void flyingBananaInit(Object *obj, ObjectEntry *entry);
void goldenBalloonInit(Object *obj, ObjectEntry *entry);
void laserBoltInit(Object *obj, ObjectEntry *entry);
void laserGunInit(Object *obj, ObjectEntry *entry);
void groundZipperInit(Object *obj, ObjectEntry *entry);
void overridePositionInit(Object *obj, ObjectEntry *entry);
void pigShipInit(Object *obj, ObjectEntry *entry);
void boostInit(Object *obj, ObjectEntry *entry);
void silverCoinInit(Object *obj, ObjectEntry *entry);
void wardenSmokeInit(Object *obj, ObjectEntry *entry);
void kind94Init(Object *obj, ObjectEntry *entry);
void warpInit(Object *obj, ObjectEntry *entry);
void hornPlaceInit(Object *obj, ObjectEntry *entry);
void nearEmitterInit(Object *obj, ObjectEntry *entry);
void shotInit(Object *obj, ObjectEntry *entry);
void frogInit(Object *obj, ObjectEntry *entry);
void silverCoinInit2(Object *obj, ObjectEntry *entry);
void levelNameInit(Object *obj, ObjectEntry *entry);

void sceneryLoop(Object *obj, s32 ticks);
void fishLoop(Object *obj, s32 ticks);
void animatorLoop(Object *obj, s32 ticks);
void smokeLoop(Object *obj, s32 ticks);
void burstLoop(Object *obj, s32 ticks);
void explosionLoop(Object *obj, s32 ticks);
void exitLoop(Object *obj, s32 ticks);
void cameraControlLoop(Object *obj, s32 ticks);
void setupPointLoop(Object *obj, s32 ticks);
void dinosaurLoop(Object *obj, s32 ticks);
void checkpointLoop(Object *obj, s32 ticks);
void vehicleGateLoop(Object *obj, s32 ticks);
void bananaGateUpdate(Object *obj, s32 ticks);
void doorUpdate(Object *obj, s32 ticks);
void fogChangerUpdate(Object *obj);
void nodeUpdate(Object *obj, s32 ticks);
void weaponBalloonUpdate(Object *obj, s32 ticks);
void kind23Update(Object *obj, s32 ticks);
void weaponUpdate(Object *obj, s32 ticks);
void skyControlUpdate(Object *obj, s32 ticks);
void torchLoop(Object *obj, s32 ticks);
void texScrollUpdate(Object *obj, s32 ticks);
void timekeeperLoop(Object *obj, s32 ticks);
void bananaUpdate(Object *obj, s32 ticks);
void buoyUpdate(Object *obj, s32 ticks);
void logUpdate(Object *obj, s32 ticks);
void weatherZoneUpdate(Object *obj, s32 ticks);
void bridgeUpdate(Object *obj, s32 ticks);
void bridgeSwitchUpdate(Object *obj, s32 ticks);
void kind40Update(Object *obj, s32 ticks);
void eggLoop(Object *obj, s32 ticks);
void eggCreatorLoop(Object *obj, s32 ticks);
void characterFlagLoop(Object *obj, s32 ticks);
void animatedLoop(Object *obj, s32 ticks);
void turningThingUpdate(Object *obj, s32 ticks);
void cameraAnimatedLoop(Object *obj, s32 ticks);
void infoPointLoop(Object *obj, s32 ticks);
void carAnimatedLoop(Object *obj, s32 ticks);
void characterSelectLoop(Object *obj, s32 ticks);
void triggerUpdate(Object *obj, s32 ticks);
void hoverAnimatedLoop(Object *obj, s32 ticks);
void airZipperLoop(Object *obj, s32 ticks);
void ghostLoop(Object *obj, s32 ticks);
void wavePowerUpdate(Object *obj);
void butterflyUpdate(Object *obj, s32 ticks);
void wardenLoop(Object *obj, s32 ticks);
void worldKeyUpdate(Object *obj, s32 ticks);
void bananaSpawnerUpdate(Object *obj, s32 ticks);
void bananaThiefUpdate(Object *obj, s32 ticks);
void lavaSpurtLoop(Object *obj, s32 ticks);
void positionArrowLoop(Object *obj, s32 ticks);
void solidAnimatedLoop(Object *obj, s32 ticks);
void solidNoisyLoop(Object *obj, s32 ticks);
void effectBoxLoop(Object *obj, s32 ticks);
void trophyCabinetLoop(Object *obj, s32 ticks);
void bubblerUpdate(Object *obj, s32 ticks);
void flyingBananaUpdate(Object *obj, s32 ticks);
void goldenBalloonUpdate(Object *obj, s32 ticks);
void laserBoltLoop(Object *obj, s32 ticks);
void laserGunLoop(Object *obj, s32 ticks);
void goldenWardenLoop(Object *obj, s32 ticks);
void groundZipperLoop(Object *obj, s32 ticks);
void pigShipLoop(Object *obj, s32 ticks);
void silverCoinUpdate(Object *obj, s32 ticks);
void wardenSmokeLoop(Object *obj, s32 ticks);
void kind94Update(Object *obj, s32 ticks);
void warpLoop(Object *obj, s32 ticks);
void nearEmitterUpdate(Object *obj, s32 ticks);
void hornPlaceLoop(Object *obj, s32 ticks);
void shotLoop(Object *obj, s32 ticks);
void frogUpdate(Object *obj, s32 ticks);
void ttDoorUpdate(Object *obj, s32 ticks);
void doorOpenerLoop(Object *obj, s32 ticks);
void boostedThingUpdate(Object *obj, s32 ticks);
void levelNameUpdate(Object *obj, s32 ticks);

/* @implements 0x800235DC us kindDataSize
   WHAT IT DOES: gives an object the place for its kind's own data and says how much it needs
   HOW: a number for each kind; a kind with none gets no place. The size is rounded up to 4, a size that
   needed no rounding gets 4 more
   WAITS: no
   entry: the object, the place; exit: the bytes, Object.data */
s32 kindDataSize(Object *obj, void *data) {
    s32 size;
    s32 pad;

    obj->data.any = data;
    size = 0;
    switch (obj->header->behaviorId) {
        case 1:
            size = sizeof(Racer);
            break;
        case 14:
        case 111:
            size = 24;
            break;
        case 7:
            size = 24;
            break;
        case 4:
            size = 12;
            break;
        case 8:
            size = 16;
            break;
        case 9:
        case 19:
            size = 20;
            break;
        case 16:
            size = 28;
            break;
        case 30:
        case 41:
        case 55:
            size = 24;
            break;
        case 27:
            size = 6;
            break;
        case 29:
            size = 12;
            break;
        case 5:
        case 18:
            size = 32;
            break;
        case 17:
            size = 8;
            break;
        case 32:
            size = 12;
            break;
        case 38:
            size = 8;
            break;
        case 40:
            size = 24;
            break;
        case 45:
            size = 12;
            break;
        case 31:
        case 62:
        case 77:
            size = 56;
            break;
        case 79:
            size = 20;
            break;
        case 83:
            size = 16;
            break;
        case 12:
        case 50:
        case 51:
        case 53:
        case 54:
        case 56:
        case 70:
        case 72:
        case 80:
        case 81:
        case 84:
        case 85:
        case 86:
        case 96:
        case 97:
        case 101:
        case 102:
        case 103:
        case 104:
        case 113:
        case 115:
        case 119:
            size = sizeof(ActorState);
            break;
        case 71:
            size = 68;
            break;
        case 112:
            size = 32;
            break;
        case 118:
            size = 4;
            break;
        case 61:
            pad = TO_16(data);
            obj->data.any = (u8 *) data + pad;
            size = pad + 272;
            break;
        case 3:
            pad = TO_16(data);
            obj->data.any = (u8 *) data + pad;
            size = pad + 288;
            break;
        case 47:
            pad = TO_16(data);
            obj->data.any = (u8 *) data + pad;
            size = pad + 40;
            break;
        case 94:
            size = 96;
            break;
        case 74:
            size = 8;
            break;
        case 109:
            size = 52;
            break;
        case 116:
            size = 32;
            break;
        default:
            obj->data.any = NULL;
            break;
    }
    return (size & ~3) + 4;
}

/* @implements 0x800238BC us kindInit
   WHAT IT DOES: runs the init function of a new object's kind
   HOW: takes the kind from the header
   WAITS: no
   entry: the object, the entry it is made from; exit: Object.behaviorId and what the kind sets */
void kindInit(Object *obj, ObjectEntry *entry) {
    obj->behaviorId = obj->header->behaviorId;
    switch (obj->behaviorId) {
        case 1:
            racerInit(obj, entry);
            break;
        case 2:
            sceneryInit(obj, entry);
            break;
        case 3:
            fishInit(obj, entry);
            break;
        case 4:
            animatorInit(obj, entry);
            break;
        case 6:
            smokeInit(obj, entry);
            break;
        case 25:
            burstInit(obj, entry);
            break;
        case 22:
            explosionInit(obj, entry);
            break;
        case 7:
            exitInit(obj, entry);
            break;
        case 8:
            pointSoundInit(obj, entry);
            break;
        case 9:
        case 19:
            lineSoundInit(obj, entry);
            break;
        case 27:
            reverbInit(obj, entry);
            break;
        case 10:
            cameraControlInit(obj, entry);
            break;
        case 11:
            setupPointInit(obj, entry);
            break;
        case 12:
            dinosaurInit(obj, entry);
            break;
        case 13:
            checkpointInit(obj, entry);
            break;
        case 30:
            vehicleGateInit(obj, entry);
            break;
        case 41:
            bonusGateInit(obj, entry);
            break;
        case 14:
            doorInit(obj, entry);
            break;
        case 111:
            ttDoorInit(obj, entry);
            break;
        case 15:
            cameraNodeInit(obj, entry);
            break;
        case 16:
            nodeInit(obj, entry);
            break;
        case 17:
            weaponBalloonInit(obj, entry);
            break;
        case 23:
            kind23Init(obj, entry);
            break;
        case 5:
        case 18:
            weaponInit(obj, entry);
            break;
        case 26:
            skyControlInit(obj, entry);
            break;
        case 28:
            torchInit(obj, entry);
            break;
        case 29:
            texScrollInit(obj, entry);
            break;
        case 31:
            timekeeperInit(obj, entry);
            break;
        case 32:
            bananaInit(obj, entry);
            break;
        case 33:
            lightInit(obj, entry);
            break;
        case 36:
            buoyInit(obj, entry);
            break;
        case 67:
            logInit(obj, entry);
            break;
        case 37:
            weatherZoneInit(obj, entry);
            break;
        case 38:
            bridgeInit(obj, entry);
            break;
        case 39:
            bridgeSwitchInit(obj, entry);
            break;
        case 40:
            kind40Init(obj, entry);
            break;
        case 43:
            lensFlareInit(obj, entry);
            break;
        case 44:
            lensFlareSwitchInit(obj, entry);
            break;
        case 45:
            eggInit(obj, entry);
            break;
        case 46:
            eggCreatorInit(obj, entry);
            break;
        case 47:
            characterFlagInit(obj, entry);
            break;
        case 49:
            animationInit(obj, entry);
            break;
        case 52:
            infoPointInit(obj, entry);
            break;
        case 55:
            triggerInit(obj, entry);
            break;
        case 57:
        case 93:
            airZipperInit(obj, entry);
            break;
        case 58:
            ghostInit(obj, entry);
            break;
        case 59:
            waveGeneratorInit(obj, entry);
            break;
        case 61:
            butterflyInit(obj, entry);
            break;
        case 62:
            wardenInit(obj, entry);
            break;
        case 64:
            worldKeyInit(obj, entry);
            break;
        case 65:
            bananaSpawnerInit(obj, entry);
            break;
        case 66:
            bananaThiefInit(obj, entry);
            break;
        case 68:
            lavaSpurtInit(obj, entry);
            break;
        case 69:
            positionArrowInit(obj, entry);
            break;
        case 70:
        case 103:
            solidAnimatedInit(obj, entry);
            break;
        case 72:
        case 95:
        case 104:
            solidPlainInit(obj, entry);
            break;
        case 96:
        case 101:
            solidNoisyInit(obj, entry);
            break;
        case 97:
        case 102:
            solidPlainNoisyInit(obj, entry);
            break;
        case 71:
            musicFadeInit(obj, entry);
            break;
        case 112:
            musicPointInit(obj, entry);
            break;
        case 118:
            musicSetInit(obj, entry);
            break;
        case 73:
            effectBoxInit(obj, entry);
            break;
        case 74:
            trophyCabinetInit(obj, entry);
            break;
        case 75:
            bubblerInit(obj, entry);
            break;
        case 76:
            flyingBananaInit(obj, entry);
            break;
        case 77:
            goldenBalloonInit(obj, entry);
            break;
        case 78:
            laserBoltInit(obj, entry);
            break;
        case 79:
            laserGunInit(obj, entry);
            break;
        case 82:
            groundZipperInit(obj, entry);
            break;
        case 83:
            overridePositionInit(obj, entry);
            break;
        case 84:
            pigShipInit(obj, entry);
            break;
        case 89:
            boostInit(obj, entry);
            break;
        case 88:
            silverCoinInit(obj, entry);
            break;
        case 90:
            wardenSmokeInit(obj, entry);
            break;
        case 94:
            kind94Init(obj, entry);
            break;
        case 98:
            warpInit(obj, entry);
            break;
        case 99:
        case 100:
            hornPlaceInit(obj, entry);
            break;
        case 105:
            nearEmitterInit(obj, entry);
            break;
        case 108:
        case 116:
            shotInit(obj, entry);
            break;
        case 109:
            frogInit(obj, entry);
            break;
        case 110:
            silverCoinInit2(obj, entry);
            break;
        case 117:
            levelNameInit(obj, entry);
            break;
    }
}

/* @implements 0x80023E30 us kindParts
   WHAT IT DOES: says what a kind of object needs besides its models
   HOW: bits for the light, the shadow, the ripples on water, the touch and the solid model
   WAITS: no
   entry: the kind; exit: the PART_ bits */
s32 kindParts(s32 kind) {
    s32 parts;

    parts = 0;
    switch (kind) {
        case 1:
            parts = PART_SHADING | PART_SHADOW | PART_WATER_EFFECT | PART_8 | PART_INTERACTION;
            break;
        case 2:
            parts = PART_SHADING | PART_SHADOW | PART_INTERACTION;
            break;
        case 5:
            parts = PART_SHADOW | PART_WATER_EFFECT | PART_INTERACTION;
            break;
        case 12:
            parts = PART_SHADING | PART_SHADOW | PART_8 | PART_INTERACTION;
            break;
        case 14:
        case 111:
            parts = PART_INTERACTION | PART_COLLISION;
            break;
        case 17:
        case 77:
            parts = PART_SHADOW | PART_INTERACTION;
            break;
        case 70:
        case 72:
        case 96:
        case 97:
            parts = PART_SHADING | PART_SHADOW | PART_8 | PART_INTERACTION | PART_COLLISION;
            break;
        case 101:
        case 102:
        case 103:
        case 104:
            parts = PART_SHADOW | PART_8 | PART_INTERACTION | PART_COLLISION;
            break;
        case 24:
            parts = PART_WATER_EFFECT;
            break;
        case 31:
            parts = PART_SHADING | PART_SHADOW | PART_8 | PART_INTERACTION;
            break;
        case 32:
        case 64:
        case 88:
        case 110:
            parts = PART_SHADOW | PART_INTERACTION;
            break;
        case 67:
            parts = PART_INTERACTION | PART_COLLISION;
            break;
        case 38:
            parts = PART_SHADING | PART_8 | PART_INTERACTION | PART_COLLISION;
            break;
        case 39:
            parts = PART_SHADOW | PART_INTERACTION;
            break;
        case 40:
            parts = PART_SHADING | PART_8;
            break;
        case 45:
            parts = PART_SHADOW | PART_INTERACTION;
            break;
        case 48:
            parts = PART_SHADING | PART_8;
            break;
        case 63:
            parts = PART_SHADING | PART_8;
            break;
        case 50:
        case 56:
        case 80:
        case 84:
        case 86:
        case 115:
            parts = PART_SHADING | PART_SHADOW | PART_8;
            break;
        case 54:
            parts = PART_SHADING | PART_SHADOW | PART_8;
            break;
        case 74:
        case 95:
        case 99:
        case 100:
            parts = PART_SHADING | PART_INTERACTION | PART_COLLISION;
            break;
        case 91:
            parts = PART_SHADING;
            break;
        case 81:
            parts = PART_SHADOW | PART_8;
            break;
        case 7:
        case 13:
        case 18:
        case 26:
        case 30:
        case 36:
        case 41:
        case 52:
        case 55:
        case 57:
        case 68:
        case 78:
        case 79:
        case 93:
        case 98:
        case 108:
        case 116:
            parts = PART_INTERACTION;
            break;
        case 82:
            parts = PART_SHADOW | PART_INTERACTION;
            break;
        case 49:
        case 51:
        case 61:
            parts = PART_SHADOW;
            break;
        case 62:
            parts = PART_SHADING | PART_SHADOW | PART_8 | PART_INTERACTION;
            break;
        case 109:
            parts = PART_SHADING | PART_SHADOW | PART_8;
            break;
        case 114:
            parts = PART_SHADING;
            break;
    }
    return parts;
}

/* @implements 0x80023F48 us kindUpdate
   WHAT IT DOES: runs an object's kind for one frame
   HOW: tells the crash screen which object it is as long as the function runs
   WAITS: no
   entry: the object, ticks; exit: what the kind does */
void kindUpdate(Object *obj, s32 ticks) {
    crashNoteObject(1, obj->objectId);
    switch (obj->behaviorId) {
        case 2:
            sceneryLoop(obj, ticks);
            break;
        case 3:
            fishLoop(obj, ticks);
            break;
        case 4:
            animatorLoop(obj, ticks);
            break;
        case 6:
            smokeLoop(obj, ticks);
            break;
        case 25:
            burstLoop(obj, ticks);
            break;
        case 22:
            explosionLoop(obj, ticks);
            break;
        case 7:
            exitLoop(obj, ticks);
            break;
        case 10:
            cameraControlLoop(obj, ticks);
            break;
        case 11:
            setupPointLoop(obj, ticks);
            break;
        case 12:
            dinosaurLoop(obj, ticks);
            break;
        case 13:
            checkpointLoop(obj, ticks);
            break;
        case 30:
            vehicleGateLoop(obj, ticks);
            break;
        case 41:
            bananaGateUpdate(obj, ticks);
            break;
        case 14:
            doorUpdate(obj, ticks);
            break;
        case 15:
            fogChangerUpdate(obj);
            break;
        case 16:
            nodeUpdate(obj, ticks);
            break;
        case 17:
            weaponBalloonUpdate(obj, ticks);
            break;
        case 23:
            kind23Update(obj, ticks);
            break;
        case 5:
        case 18:
            weaponUpdate(obj, ticks);
            break;
        case 26:
            skyControlUpdate(obj, ticks);
            break;
        case 28:
            torchLoop(obj, ticks);
            break;
        case 29:
            texScrollUpdate(obj, ticks);
            break;
        case 31:
            timekeeperLoop(obj, ticks);
            break;
        case 32:
            bananaUpdate(obj, ticks);
            break;
        case 36:
            buoyUpdate(obj, ticks);
            break;
        case 67:
            logUpdate(obj, ticks);
            break;
        case 37:
            weatherZoneUpdate(obj, ticks);
            break;
        case 38:
            bridgeUpdate(obj, ticks);
            break;
        case 39:
            bridgeSwitchUpdate(obj, ticks);
            break;
        case 40:
            kind40Update(obj, ticks);
            break;
        case 45:
            eggLoop(obj, ticks);
            break;
        case 46:
            eggCreatorLoop(obj, ticks);
            break;
        case 47:
            characterFlagLoop(obj, ticks);
            break;
        case 50:
        case 81:
        case 85:
        case 86:
            animatedLoop(obj, ticks);
            break;
        case 119:
            turningThingUpdate(obj, ticks);
            break;
        case 51:
            cameraAnimatedLoop(obj, ticks);
            break;
        case 52:
            infoPointLoop(obj, ticks);
            break;
        case 53:
            carAnimatedLoop(obj, ticks);
            break;
        case 54:
            characterSelectLoop(obj, ticks);
            break;
        case 55:
            triggerUpdate(obj, ticks);
            break;
        case 56:
            hoverAnimatedLoop(obj, ticks);
            break;
        case 57:
        case 93:
            airZipperLoop(obj, ticks);
            break;
        case 58:
            ghostLoop(obj, ticks);
            break;
        case 60:
            wavePowerUpdate(obj);
            break;
        case 61:
            butterflyUpdate(obj, ticks);
            break;
        case 62:
            wardenLoop(obj, ticks);
            break;
        case 64:
            worldKeyUpdate(obj, ticks);
            break;
        case 65:
            bananaSpawnerUpdate(obj, ticks);
            break;
        case 66:
            bananaThiefUpdate(obj, ticks);
            break;
        case 68:
            lavaSpurtLoop(obj, ticks);
            break;
        case 69:
            positionArrowLoop(obj, ticks);
            break;
        case 70:
        case 72:
        case 103:
        case 104:
            solidAnimatedLoop(obj, ticks);
            break;
        case 96:
        case 97:
        case 101:
        case 102:
            solidNoisyLoop(obj, ticks);
            break;
        case 73:
            effectBoxLoop(obj, ticks);
            break;
        case 74:
            trophyCabinetLoop(obj, ticks);
            break;
        case 75:
            bubblerUpdate(obj, ticks);
            break;
        case 76:
            flyingBananaUpdate(obj, ticks);
            break;
        case 77:
            goldenBalloonUpdate(obj, ticks);
            break;
        case 78:
            laserBoltLoop(obj, ticks);
            break;
        case 79:
            laserGunLoop(obj, ticks);
            break;
        case 80:
            goldenWardenLoop(obj, ticks);
            break;
        case 82:
            groundZipperLoop(obj, ticks);
            break;
        case 84:
            pigShipLoop(obj, ticks);
            break;
        case 88:
        case 110:
            silverCoinUpdate(obj, ticks);
            break;
        case 90:
            wardenSmokeLoop(obj, ticks);
            break;
        case 94:
            kind94Update(obj, ticks);
            break;
        case 98:
            warpLoop(obj, ticks);
            break;
        case 105:
            nearEmitterUpdate(obj, ticks);
            break;
        case 100:
            hornPlaceLoop(obj, ticks);
            break;
        case 108:
        case 116:
            shotLoop(obj, ticks);
            break;
        case 109:
            frogUpdate(obj, ticks);
            break;
        case 111:
            ttDoorUpdate(obj, ticks);
            break;
        case 113:
            doorOpenerLoop(obj, ticks);
            break;
        case 115:
            boostedThingUpdate(obj, ticks);
            break;
        case 117:
            levelNameUpdate(obj, ticks);
            break;
    }
    crashNoteObject(1, -1);
}

/* @implements 0x8002458C us kindNothing
   WHAT IT DOES: nothing (unreached)
   HOW: empty
   WAITS: no
   entry: one word; exit: nothing */
void kindNothing(s32 a) {
}

/* @implements 0x80024594 us objectLogGet
   WHAT IT DOES: gives the numbers of the last objects made, for the crash screen
   HOW: the ring objectLogAdd fills
   WAITS: no
   entry: where the next place and the size go; exit: the ring */
s16 *objectLogGet(s32 *next, s32 *size) {
    *next = gObjectLogNext;
    *size = OBJECT_LOG_SIZE;
    return gObjectLog;
}

/* @implements 0x800245B4 us objectLogAdd
   WHAT IT DOES: writes an object's number into the log
   HOW: a ring of 128
   WAITS: no
   entry: the number; exit: gObjectLog, gObjectLogNext */
void objectLogAdd(s16 id) {
    gObjectLog[gObjectLogNext++] = id;
    if (gObjectLogNext >= OBJECT_LOG_SIZE) {
        gObjectLogNext = 0;
    }
}
