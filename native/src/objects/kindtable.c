/* kindtable.c: what each kind of object (Object.behaviorId) asks for and which functions run it: the
 * size of its own data, the parts it hangs on the object, its init function and its function for each
 * tick.
 */
#include "objectparts.h"

/* @implements 0x800235DC us kindDataSize
   WHAT IT DOES: says how much a kind of object keeps for itself (Object.data)
   HOW: the size of its record; most kinds have none, and some hang something else there themselves
   when they are set up
   WAITS: no
   entry: the kind; exit: the bytes, 0: none */
size_t kindDataSize(s32 kind) {
    switch (kind) {
        case 1:
            return sizeof(Racer);
        case 14:
        case 111:
            return sizeof(DoorState);
        case 7:
        case 30:
        case 41:
        case 55:
            return sizeof(Gate);
        case 4:
            return sizeof(Animator);
        case 8:
            return sizeof(PointSound);
        case 9:
        case 19:
            return sizeof(LineSound);
        case 16:
            return sizeof(NodeData);
        case 27:
            return sizeof(ReverbCorner);
        case 29:
            return sizeof(TexScroll);
        case 5:
        case 18:
            return sizeof(WeaponState);
        case 17:
            return sizeof(WeaponBalloonState);
        case 32:
            return sizeof(BananaState);
        case 38:
            return sizeof(BridgeState);
        case 45:
            return sizeof(Egg);
        case 31:
        case 62:
        case 77:
            return sizeof(Walker);
        case 79:
            return sizeof(LaserGun);
        case 83:
            return sizeof(SwapData);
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
            return sizeof(ActorState);
        case 71:
            return sizeof(MusicFade);
        case 112:
            return sizeof(MusicPoint);
        case 118:
            return sizeof(MusicSet);
        case 61:
            return sizeof(Butterfly);
        case 3:
            return sizeof(Fish);
        case 47:
            return sizeof(CharacterFlag);
        case 74:
            return sizeof(TrophyCabinet);
        case 109:
            return sizeof(FrogState);
        case 116:
            return sizeof(ShotData);
    }
    return 0;
}

/* @implements 0x800238BC us kindInit
   WHAT IT DOES: runs the init function of a new object's kind
   HOW: takes the kind from the header
   WAITS: no
   entry: the object, the entry it is made from; exit: Object.behaviorId and what the kind sets */
void kindInit(Object *obj, ObjectEntry *entry) {
    void *place;                        /* the entry, as the kind knows it */

    place = entry;
    obj->behaviorId = obj->header->behaviorId;
    switch (obj->behaviorId) {
        case 1:
            racerInit(obj, place);
            break;
        case 2:
            sceneryInit(obj, place);
            break;
        case 3:
            fishInit(obj, place, 0);
            break;
        case 4:
            animatorInit(obj, place, 0);
            break;
        case 6:
            smokeInit(obj, place);
            break;
        case 25:
            burstInit(obj, place);
            break;
        case 22:
            explosionInit(obj, place);
            break;
        case 7:
            exitInit(obj, place);
            break;
        case 8:
            pointSoundInit(obj, place);
            break;
        case 9:
        case 19:
            lineSoundInit(obj, place);
            break;
        case 27:
            reverbInit(obj, place);
            break;
        case 10:
            cameraControlInit(obj, place);
            break;
        case 11:
            setupPointInit(obj, place);
            break;
        case 12:
            dinosaurInit(obj, place);
            break;
        case 13:
            checkpointInit(obj, place, 0);
            break;
        case 30:
            vehicleGateInit(obj, place);
            break;
        case 41:
            bonusGateInit(obj, place);
            break;
        case 14:
            doorInit(obj, place);
            break;
        case 111:
            ttDoorInit(obj, place);
            break;
        case 15:
            cameraNodeInit(obj, place);
            break;
        case 16:
            nodeInit(obj, place);
            break;
        case 17:
            weaponBalloonInit(obj, place);
            break;
        case 23:
            kind23Init(obj, place);
            break;
        case 5:
        case 18:
            weaponInit(obj, place);
            break;
        case 26:
            skyControlInit(obj, place);
            break;
        case 28:
            torchInit(obj, place);
            break;
        case 29:
            texScrollInit(obj, place, 0);
            break;
        case 31:
            timekeeperInit(obj, place);
            break;
        case 32:
            bananaInit(obj, place);
            break;
        case 33:
            lightInit(obj, place, 0);
            break;
        case 36:
            buoyInit(obj, place, 0);
            break;
        case 67:
            logInit(obj, place, 0);
            break;
        case 37:
            weatherZoneInit(obj, place);
            break;
        case 38:
            bridgeInit(obj, place);
            break;
        case 39:
            bridgeSwitchInit(obj, place);
            break;
        case 40:
            kind40Init(obj, place);
            break;
        case 43:
            lensFlareInit(obj, place);
            break;
        case 44:
            lensFlareSwitchInit(obj, place, 0);
            break;
        case 45:
            eggInit(obj, place);
            break;
        case 46:
            eggCreatorInit(obj, place);
            break;
        case 47:
            characterFlagInit(obj, place);
            break;
        case 49:
            animationInit(obj, place, 0);
            break;
        case 52:
            infoPointInit(obj, place);
            break;
        case 55:
            triggerInit(obj, place);
            break;
        case 57:
        case 93:
            airZipperInit(obj, place);
            break;
        case 58:
            ghostInit(obj, place);
            break;
        case 59:
            waveGeneratorInit(obj, place, 0);
            break;
        case 61:
            butterflyInit(obj, place, 0);
            break;
        case 62:
            wardenInit(obj, place);
            break;
        case 64:
            worldKeyInit(obj, place);
            break;
        case 65:
            bananaSpawnerInit(obj, place);
            break;
        case 66:
            bananaThiefInit(obj, place);
            break;
        case 68:
            lavaSpurtInit(obj, place);
            break;
        case 69:
            positionArrowInit(obj, place);
            break;
        case 70:
        case 103:
            solidAnimatedInit(obj, place);
            break;
        case 72:
        case 95:
        case 104:
            solidPlainInit(obj, place);
            break;
        case 96:
        case 101:
            solidNoisyInit(obj, place);
            break;
        case 97:
        case 102:
            solidPlainNoisyInit(obj, place);
            break;
        case 71:
            musicFadeInit(obj, place);
            break;
        case 112:
            musicPointInit(obj, place);
            break;
        case 118:
            musicSetInit(obj, place);
            break;
        case 73:
            effectBoxInit(obj, place);
            break;
        case 74:
            trophyCabinetInit(obj, place);
            break;
        case 75:
            bubblerInit(obj, place);
            break;
        case 76:
            flyingBananaInit(obj, place);
            break;
        case 77:
            goldenBalloonInit(obj, place);
            break;
        case 78:
            laserBoltInit(obj, place);
            break;
        case 79:
            laserGunInit(obj, place);
            break;
        case 82:
            groundZipperInit(obj, place);
            break;
        case 83:
            overridePositionInit(obj, place);
            break;
        case 84:
            pigShipInit(obj, place);
            break;
        case 89:
            boostInit(obj, place);
            break;
        case 88:
            silverCoinInit(obj, place);
            break;
        case 90:
            wardenSmokeInit(obj, place);
            break;
        case 94:
            kind94Init(obj, place, 0);
            break;
        case 98:
            warpInit(obj, place);
            break;
        case 99:
        case 100:
            hornPlaceInit(obj, place);
            break;
        case 105:
            nearEmitterInit(obj, place);
            break;
        case 108:
        case 116:
            shotInit(obj, place);
            break;
        case 109:
            frogInit(obj, place);
            break;
        case 110:
            silverCoinInit2(obj, place);
            break;
        case 117:
            levelNameInit(obj, place);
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
            parts = PART_SHADING | PART_SHADOW | PART_WATER_EFFECT | PART_ANIMATION | PART_INTERACTION;
            break;
        case 2:
            parts = PART_SHADING | PART_SHADOW | PART_INTERACTION;
            break;
        case 5:
            parts = PART_SHADOW | PART_WATER_EFFECT | PART_INTERACTION;
            break;
        case 12:
            parts = PART_SHADING | PART_SHADOW | PART_ANIMATION | PART_INTERACTION;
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
            parts = PART_SHADING | PART_SHADOW | PART_ANIMATION | PART_INTERACTION | PART_COLLISION;
            break;
        case 101:
        case 102:
        case 103:
        case 104:
            parts = PART_SHADOW | PART_ANIMATION | PART_INTERACTION | PART_COLLISION;
            break;
        case 24:
            parts = PART_WATER_EFFECT;
            break;
        case 31:
            parts = PART_SHADING | PART_SHADOW | PART_ANIMATION | PART_INTERACTION;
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
            parts = PART_SHADING | PART_ANIMATION | PART_INTERACTION | PART_COLLISION;
            break;
        case 39:
            parts = PART_SHADOW | PART_INTERACTION;
            break;
        case 40:
            parts = PART_SHADING | PART_ANIMATION;
            break;
        case 45:
            parts = PART_SHADOW | PART_INTERACTION;
            break;
        case 48:
            parts = PART_SHADING | PART_ANIMATION;
            break;
        case 63:
            parts = PART_SHADING | PART_ANIMATION;
            break;
        case 50:
        case 56:
        case 80:
        case 84:
        case 86:
        case 115:
            parts = PART_SHADING | PART_SHADOW | PART_ANIMATION;
            break;
        case 54:
            parts = PART_SHADING | PART_SHADOW | PART_ANIMATION;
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
            parts = PART_SHADOW | PART_ANIMATION;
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
            parts = PART_SHADING | PART_SHADOW | PART_ANIMATION | PART_INTERACTION;
            break;
        case 109:
            parts = PART_SHADING | PART_SHADOW | PART_ANIMATION;
            break;
        case 114:
            parts = PART_SHADING;
            break;
    }
    return parts;
}

/* @implements 0x80023F48 us kindUpdate
   WHAT IT DOES: runs an object's kind for one tick
   HOW: takes the kind from the object; some kinds have nothing to do
   WAITS: no
   entry: the object, ticks; exit: what the kind does */
void kindUpdate(Object *obj, s32 ticks) {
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
}
