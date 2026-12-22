/* lights.c: the lights a level's map places and those that hang on objects. Each frame their colours
 * and directions move on, and each object gets the colour, and for models the direction, of the
 * lights that reach it.
 */
#include "light.h"

#define COLOUR_LIGHTS 0xFF00FFFF        /* who asked for the memory */
#define ONE 0x10000
#define NORMAL_SCALE 8192.0f            /* a direction of length 1 in ObjectShading */
#define COLOUR_CYCLES 7

/* Light.mask */
#define SHINES_ON_MODELS 2
#define SHINES_ON_SPRITES 4

extern Light **gLights;                 /* those in use first */
extern Light *gLightMemory;
extern s32 gLightMax;
extern s32 gLightCount;
extern LightOnObject *gLightsOnObject;
extern Vec3f *gLightDirections;         /* to each of gLightsOnObject */
extern s32 gLightsOnObjectCount;
extern f32 gLightDistanceSquare;        /* from the object in hand to the light in hand */
extern f32 gLightDX;
extern f32 gLightDY;
extern f32 gLightDZ;

void *assetGet(s32 table);
LevelHeader *levelGetHeader(void);
void vecRotate(Transform *trans, Vec3f *point);
void vecRotateForward(Vec3s *angles, Vec3f *point);
f32 mathCosf(s16 angle);
void *memAllocSafe(s32 size, u32 colour);
void memFree(void *data);
f32 sqrtf(f32 x);

void lightUpdate(Light *light, s32 ticks);
void lightsMix(void);
f32 lightGetStrength(Light *light);
f32 lightGetFacing(Light *light);

/* @implements 0x80031B60 us lightsFree
   WHAT IT DOES: gives the memory of the lights back
   HOW: it is one piece
   WAITS: no
   entry: nothing; exit: no lights */
void lightsFree(void) {
    if (gLights != NULL) {
        memFree(gLights);
        gLights = NULL;
        gLightMemory = NULL;
        gLightsOnObject = NULL;
        gLightDirections = NULL;
    }
    gLightCount = 0;
    gLightMax = 0;
}

/* @implements 0x80031BB8 us lightsInit
   WHAT IT DOES: makes room for a number of lights
   HOW: one piece of memory: the pointers, the lights, the two lists for the object in hand
   WAITS: no
   entry: how many; exit: gLights and the rest */
void lightsInit(s32 count) {
    s32 i;
    u8 *memory;

    lightsFree();
    gLightMax = count;
    memory = memAllocSafe(gLightMax * (sizeof(Light *) + sizeof(Light) + sizeof(LightOnObject) + sizeof(Vec3f)),
                          COLOUR_LIGHTS);
    gLights = (Light **) memory;
    gLightMemory = (Light *) ((s32) memory + gLightMax * sizeof(Light *));
    gLightsOnObject = (LightOnObject *) ((u8 *) gLightMemory + gLightMax * sizeof(Light));
    gLightDirections = (Vec3f *) ((u8 *) gLightsOnObject + gLightMax * sizeof(LightOnObject));
    for (i = 0; i < gLightMax; i++) {
        gLights[i] = &gLightMemory[i];
    }
}

/* @implements 0x80031CAC us lightAddFromMap
   WHAT IT DOES: makes a light from the level's map
   HOW: takes the next of gLights. A colour that changes is one of the level's cycles. The pitch never
   turns: its time is set back to 0 at once
   WAITS: no
   entry: the object it stands at or NULL for the entry's place, the entry; exit: the light or NULL */
Light *lightAddFromMap(Object *obj, LightMapEntry *entry) {
    s32 i;
    Light *light;
    LevelHeader *header;

    light = NULL;
    if (gLightCount < gLightMax) {
        light = gLights[gLightCount];
        gLightCount++;
        light->kind = (entry->kindFalloff & 0xF0) >> 4;
        light->falloff = entry->kindFalloff & 0xF;
        light->shape = (entry->shapeMask & 0xE0) >> 5;
        light->mask = entry->shapeMask & 0x1F;
        light->on = 1;
        light->obj = NULL;
        light->homeX = 0;
        light->homeY = 0;
        light->homeZ = 0;
        if (obj != NULL) {
            light->x = obj->trans.x;
            light->y = obj->trans.y;
            light->z = obj->trans.z;
        } else {
            light->x = entry->common.x;
            light->y = entry->common.y;
            light->z = entry->common.z;
        }
        light->r = entry->r << 16;
        light->rStep = 0;
        light->rTime = 0;
        light->g = entry->g << 16;
        light->gStep = 0;
        light->gTime = 0;
        light->b = entry->b << 16;
        light->bStep = 0;
        light->bTime = 0;
        light->brightness = entry->brightness << 16;
        light->brightnessStep = 0;
        light->brightnessTime = 0;
        light->steps = NULL;
        if (entry->colourCycle < COLOUR_CYCLES) {
            header = levelGetHeader();
            if ((s32) header->colourCycles[entry->colourCycle] != -1) {
                light->steps = (LightStep *) header->colourCycles[entry->colourCycle];
                light->stepCount = ((ColourCycle *) light->steps)->count;
                light->stepIndex = 0;
                light->stepTime = 0;
                light->stepsLength = 0;
                light->steps = (LightStep *) ((ColourCycle *) light->steps)->steps;
                for (i = 0; i < light->stepCount; i++) { light->stepsLength += light->steps[i].time; }
            }
        }
        light->radius = entry->radius;
        light->radiusY = entry->radiusY;
        light->radiusZ = entry->radiusZ;
        light->radiusSquare = light->radius * light->radius;
        light->radiusInverse = 1.0f / light->radius;
        light->yaw = entry->yaw;
        light->yawStep = entry->yawStep;
        if (entry->yawStep != 0) {
            light->yawTime = LIGHT_FOREVER;
        } else {
            light->yawTime = 0;
        }
        light->pitch = entry->pitch;
        light->pitchStep = entry->pitchStep;
        if (entry->pitchStep != 0) {
            light->pitchTime = LIGHT_FOREVER;
        } else {
            light->pitchTime = 0;
        }
        light->pitchTime = 0;
        light->changed = 1;
        lightUpdate(light, 0);
    }
    return light;
}

/* @implements 0x80031F88 us lightAddToObject
   WHAT IT DOES: hangs a light on an object
   HOW: as lightAddFromMap; the cycle is one of the small tables of the ROM
   WAITS: no
   entry: the object, the light in its header; exit: the light or NULL */
Light *lightAddToObject(Object *obj, ObjectLight *entry) {
    s32 i;
    Light *light;
    ColourCycle *cycle;

    light = NULL;
    if (gLightCount < gLightMax) {
        light = gLights[gLightCount];
        gLightCount++;
        light->kind = entry->kind;
        light->shape = entry->shape;
        light->mask = entry->mask;
        light->falloff = entry->falloff;
        light->on = entry->on;
        light->obj = obj;
        light->homeX = entry->x;
        light->homeY = entry->y;
        light->homeZ = entry->z;
        light->x = light->homeX;
        light->y = light->homeY;
        light->z = light->homeZ;
        light->r = entry->r << 16;
        light->rStep = 0;
        light->rTime = 0;
        light->g = entry->g << 16;
        light->gStep = 0;
        light->gTime = 0;
        light->b = entry->b << 16;
        light->bStep = 0;
        light->bTime = 0;
        light->brightness = entry->brightness << 16;
        light->brightnessStep = 0;
        light->brightnessTime = 0;
        if (entry->colourCycle != 0xFFFF) {
            cycle = assetGet(entry->colourCycle);
            light->steps = (LightStep *) cycle;
            light->stepCount = cycle->count;
            light->stepIndex = 0;
            light->stepTime = 0;
            light->stepsLength = 0;
            light->steps = (LightStep *) cycle->steps;
            for (i = 0; i < light->stepCount; i++) { light->stepsLength += light->steps[i].time; }
        } else {
            light->steps = NULL;
        }
        light->radius = entry->radius;
        light->radiusY = entry->radiusY;
        light->radiusZ = entry->radiusZ;
        light->radiusSquare = light->radius * light->radius;
        light->radiusInverse = 1.0f / light->radius;
        light->yaw = entry->yaw << 8;
        light->yawStep = 0;
        light->yawTime = 0;
        light->pitch = entry->pitch << 8;
        light->pitchStep = 0;
        light->pitchTime = 0;
        light->changed = 1;
        lightUpdate(light, 0);
    }
    return light;
}

/* @implements 0x80032210 us lightTurnOff
   WHAT IT DOES: turns a light off (unreached)
   HOW: Light.on
   WAITS: no
   entry: the light; exit: it is off */
void lightTurnOff(Light *light) {
    light->on = 0;
}

/* @implements 0x80032218 us lightTurnOn
   WHAT IT DOES: turns a light on (unreached)
   HOW: Light.on
   WAITS: no
   entry: the light; exit: it is on */
void lightTurnOn(Light *light) {
    light->on = 1;
}

/* @implements 0x80032224 us lightToggle
   WHAT IT DOES: turns a light off when it is on, on when it is off (unreached)
   HOW: Light.on
   WAITS: no
   entry: the light; exit: the other state */
void lightToggle(Light *light) {
    if (light->on == 1) {
        light->on = 0;
    } else {
        light->on = 1;
    }
}

/* @implements 0x80032248 us lightFadeColour
   WHAT IT DOES: lets a light go over to another colour (unreached)
   HOW: a step for each tick; a time of 0 leaves that part as it is
   WAITS: no
   entry: the light, for red, green and blue the value and the ticks; exit: the steps */
void lightFadeColour(Light *light, s32 r, s32 rTime, s32 g, s32 gTime, s32 b, s32 bTime) {
    if (rTime > 0) {
        light->rStep = ((r << 16) - light->r) / rTime;
        light->rTime = rTime;
    }
    if (gTime > 0) {
        light->gStep = ((g << 16) - light->g) / gTime;
        light->gTime = gTime;
    }
    if (bTime > 0) {
        light->bStep = ((b << 16) - light->b) / bTime;
        light->bTime = bTime;
    }
}

/* @implements 0x80032344 us lightFadeBrightness
   WHAT IT DOES: lets a light go over to another brightness (unreached)
   HOW: a step for each tick
   WAITS: no
   entry: the light, the brightness, the ticks; exit: the step */
void lightFadeBrightness(Light *light, s32 brightness, s32 time) {
    if (time > 0) {
        light->brightnessTime = time;
        light->brightnessStep = ((brightness << 16) - light->brightness) / time;
    }
}

/* @implements 0x80032398 us lightsUpdate
   WHAT IT DOES: moves all lights on by one frame
   HOW: lightUpdate for each
   WAITS: no
   entry: ticks; exit: the lights */
void lightsUpdate(s32 ticks) {
    s32 i;

    for (i = 0; i < gLightCount; i++) {
        lightUpdate(gLights[i], ticks);
    }
}

/* @implements 0x80032424 us lightUpdate
   WHAT IT DOES: moves a light on: its place with its object, its colour, its direction
   HOW: a cycle of colours has a colour between two steps each tick; else the colour goes by its step
   until its time is over. When it moved or turned, the box around it is worked out again. The index
   is only set back when it is past the count, so the word after the last step is read as one more
   WAITS: no
   entry: the light, ticks; exit: the light */
void lightUpdate(Light *light, s32 ticks) {
    Vec3s angles;
    LightStep *step;
    LightStep *next;
    s32 fraction;
    s32 time;

    if (light->obj != NULL) {
        light->x = light->homeX;
        light->y = light->homeY;
        light->z = light->homeZ;
        vecRotate(&light->obj->trans, (Vec3f *) &light->x);
        light->x += light->obj->trans.x;
        light->y += light->obj->trans.y;
        light->z += light->obj->trans.z;
        light->changed = 1;
    }
    if (light->steps != NULL) {
        light->stepTime += ticks;
        while (light->stepTime >= light->steps[light->stepIndex].time) {
            light->stepTime -= light->steps[light->stepIndex].time;
            light->stepIndex++;
            if (light->stepIndex > light->stepCount) {
                light->stepIndex = 0;
            }
        }
        step = &light->steps[light->stepIndex];
        if (light->stepIndex < light->stepCount - 1) {
            next = &light->steps[light->stepIndex + 1];
        } else {
            next = light->steps;
        }
        fraction = ONE / step->time;
        light->r = (next->r - step->r) * light->stepTime * fraction + (step->r << 16);
        light->g = (next->g - step->g) * light->stepTime * fraction + (step->g << 16);
        light->b = (next->b - step->b) * light->stepTime * fraction + (step->b << 16);
        light->brightness = (next->a - step->a) * light->stepTime * fraction + (step->a << 16);
    } else {
        if (light->rTime != 0) {
            time = light->rTime;
            if (ticks < time) {
                light->r += light->rStep * ticks;
                light->rTime = time - ticks;
            } else {
                light->r += light->rStep * time;
                light->rTime = 0;
            }
        }
        if (light->gTime != 0) {
            time = light->gTime;
            if (ticks < time) {
                light->g += light->gStep * ticks;
                light->gTime = time - ticks;
            } else {
                light->g += light->gStep * time;
                light->gTime = 0;
            }
        }
        if (light->bTime != 0) {
            time = light->bTime;
            if (ticks < time) {
                light->b += light->bStep * ticks;
                light->bTime = time - ticks;
            } else {
                light->b += light->bStep * time;
                light->bTime = 0;
            }
        }
        if (light->brightnessTime != 0) {
            time = light->brightnessTime;
            if (ticks < time) {
                light->brightness += light->brightnessStep * ticks;
                light->brightnessTime = time - ticks;
            } else {
                light->brightness += light->brightnessStep * time;
                light->brightnessTime = 0;
            }
        }
    }
    if (light->yawTime != 0) {
        time = light->yawTime;
        if (time == LIGHT_FOREVER) {
            light->yaw += light->yawStep * ticks;
        } else if (ticks < time) {
            light->yaw += light->yawStep * ticks;
            light->yawTime = time - ticks;
        } else {
            light->yaw += light->yawStep * time;
            light->yawTime = 0;
        }
        light->changed = 1;
    }
    if (light->pitchTime != 0) {
        time = light->pitchTime;
        if (time == LIGHT_FOREVER) {
            light->pitch += light->pitchStep * ticks;
        } else if (ticks < time) {
            light->pitch += light->pitchStep * ticks;
            light->pitchTime = time - ticks;
        } else {
            light->pitch += light->pitchStep * time;
            light->pitchTime = 0;
        }
        light->changed = 1;
    }
    if (light->changed) {
        light->x1 = light->x - light->radius;
        light->x2 = light->x + light->radius;
        if (light->kind == LIGHT_BALL) {
            light->y1 = light->y - light->radius;
            light->y2 = light->y + light->radius;
        } else {
            light->y1 = light->y - light->radiusY;
            light->y2 = light->y + light->radiusY;
        }
        if (light->kind == LIGHT_BOX) {
            light->z1 = light->z - light->radiusZ;
            light->z2 = light->z + light->radiusZ;
        } else {
            light->z1 = light->z - light->radius;
            light->z2 = light->z + light->radius;
        }
        if (light->shape == LIGHT_ONE_WAY) {
            light->dirZ = -1.0f;
            angles.x = light->yaw;
            angles.y = light->pitch;
            angles.z = 0;
            vecRotateForward(&angles, (Vec3f *) &light->dirX);
            if (light->obj != NULL) {
                vecRotate(&light->obj->trans, (Vec3f *) &light->dirX);
            }
            light->dirX = -light->dirX;
            light->dirY = -light->dirY;
            light->dirZ = -light->dirZ;
        }
        light->changed = 0;
    }
}

/* @implements 0x80032BAC us lightRemove
   WHAT IT DOES: takes a light out of use
   HOW: those behind it move up and it goes behind the last
   WAITS: no
   entry: the light; exit: gLights, gLightCount */
void lightRemove(Light *light) {
    s32 i;
    Light *found;

    found = NULL;
    for (i = 0; i < gLightCount && found == NULL; i++) {
        if (light == gLights[i]) {
            found = gLights[i];
        }
    }
    if (found != NULL) {
        gLightCount--;
        i--;
        while (i < gLightCount) {
            gLights[i] = gLights[i + 1];
            i++;
        }
        gLights[gLightCount] = found;
    }
}

/* @implements 0x80032C6C us lightsGetCount
   WHAT IT DOES: how many lights are in use
   HOW: gLightCount
   WAITS: no
   entry: nothing; exit: the number */
s32 lightsGetCount(void) {
    return gLightCount;
}

/* @implements 0x80032C7C us objectSetLights
   WHAT IT DOES: works out which lights reach an object and writes their light into its shading
   HOW: a light counts when the object is in its box and nearer than its radius. An object whose kind
   can be lit from a side gets the two brightest with their directions, any other all mixed into one
   colour
   WAITS: no
   entry: the object; exit: Object.shading, gLightsOnObject */
void objectSetLights(Object *obj) {
    u8 mask;
    s32 i;
    Light *light;
    s16 x;
    s16 y;
    s16 z;
    s16 first;
    s16 second;
    f32 strength;
    f32 factor;

    if (obj->header->neverLit != 0) {
        return;
    }
    switch (obj->header->modelType) {
        case 0:
            mask = SHINES_ON_MODELS;
            break;
        case 1:
            mask = SHINES_ON_SPRITES;
            break;
        case 2:
            mask = SHINES_ON_SPRITES;
            break;
        case 3:
            mask = SHINES_ON_SPRITES;
            break;
        default:
            mask = 0;
            break;
    }
    x = obj->trans.x;
    y = obj->trans.y;
    z = obj->trans.z;
    gLightsOnObjectCount = 0;
    for (i = 0; i < gLightCount; i++) {
        light = gLights[i];
        if ((light->mask & mask) && light->on == 1 && x >= light->x1 && x <= light->x2 && y >= light->y1
            && y <= light->y2 && z >= light->z1 && z <= light->z2) {
            if (light->kind == LIGHT_BOX) {
                if (light->brightness >= ONE) {
                    gLightsOnObject[gLightsOnObjectCount].light = light;
                    gLightsOnObject[gLightsOnObjectCount].r = light->r >> 16;
                    gLightsOnObject[gLightsOnObjectCount].g = light->g >> 16;
                    gLightsOnObject[gLightsOnObjectCount].b = light->b >> 16;
                    gLightsOnObject[gLightsOnObjectCount].brightness = light->brightness >> 16;
                    gLightsOnObjectCount++;
                }
            } else {
                gLightDX = light->x - obj->trans.x;
                gLightDY = light->y - obj->trans.y;
                gLightDZ = light->z - obj->trans.z;
                if (light->kind == LIGHT_PILLAR) {
                    gLightDY = 0.0f;
                }
                gLightDistanceSquare = gLightDX * gLightDX + gLightDY * gLightDY + gLightDZ * gLightDZ;
                if (gLightDistanceSquare < light->radiusSquare) {
                    if (light->shape == LIGHT_ONE_WAY) {
                        strength = lightGetFacing(light);
                    } else {
                        strength = 1.0f;
                    }
                    if (strength > 0.0f) {
                        factor = lightGetStrength(light);
                        strength *= factor;
                        if (strength > 0.0f) {
                            if (obj->header->litFromSides != 0) {
                                if (gLightDistanceSquare > 0.0f) {
                                    factor = 1.0f / sqrtf(gLightDistanceSquare);
                                    gLightDX *= factor;
                                    gLightDY *= factor;
                                    gLightDZ *= factor;
                                } else {
                                    gLightDX = 0;
                                    gLightDY = 0;
                                    gLightDZ = -1.0f;
                                }
                                gLightDirections[gLightsOnObjectCount].x = gLightDX;
                                gLightDirections[gLightsOnObjectCount].y = gLightDY;
                                gLightDirections[gLightsOnObjectCount].z = gLightDZ;
                            }
                            gLightsOnObject[gLightsOnObjectCount].light = light;
                            gLightsOnObject[gLightsOnObjectCount].r = light->r >> 16;
                            gLightsOnObject[gLightsOnObjectCount].g = light->g >> 16;
                            gLightsOnObject[gLightsOnObjectCount].b = light->b >> 16;
                            gLightsOnObject[gLightsOnObjectCount].brightness = (u8) strength;
                            gLightsOnObjectCount++;
                        }
                    }
                }
            }
        }
    }
    if (obj->header->litFromSides != 0) {
        if (gLightsOnObjectCount == 0) {
            obj->shading->a = 0;
            obj->shading->brightness = 0;
        } else if (gLightsOnObjectCount == 1) {
            obj->shading->r = gLightsOnObject[0].r;
            obj->shading->g = gLightsOnObject[0].g;
            obj->shading->b = gLightsOnObject[0].b;
            obj->shading->a = gLightsOnObject[0].brightness;
            obj->shading->brightness = 0;
            obj->shading->lightX = gLightDirections[0].x * NORMAL_SCALE;
            obj->shading->lightY = gLightDirections[0].y * NORMAL_SCALE;
            obj->shading->lightZ = gLightDirections[0].z * NORMAL_SCALE;
        } else {
            if (gLightsOnObject[1].brightness < gLightsOnObject[0].brightness) {
                first = 0;
                second = 1;
            } else {
                first = 1;
                second = 0;
            }
            for (i = 2; i < gLightsOnObjectCount; i++) {
                if (gLightsOnObject[second].brightness < gLightsOnObject[i].brightness) {
                    if (gLightsOnObject[first].brightness < gLightsOnObject[i].brightness) {
                        second = first;
                        first = i;
                    } else {
                        second = i;
                    }
                }
            }
            obj->shading->r = gLightsOnObject[first].r;
            obj->shading->g = gLightsOnObject[first].g;
            obj->shading->b = gLightsOnObject[first].b;
            obj->shading->a = gLightsOnObject[first].brightness;
            obj->shading->lightX = gLightDirections[first].x * NORMAL_SCALE;
            obj->shading->lightY = gLightDirections[first].y * NORMAL_SCALE;
            obj->shading->lightZ = gLightDirections[first].z * NORMAL_SCALE;
            obj->shading->secondR = gLightsOnObject[second].r;
            obj->shading->secondG = gLightsOnObject[second].g;
            obj->shading->secondB = gLightsOnObject[second].b;
            obj->shading->brightness = gLightsOnObject[second].brightness;
            obj->shading->shadowX = gLightDirections[second].x * NORMAL_SCALE;
            obj->shading->shadowY = gLightDirections[second].y * NORMAL_SCALE;
            obj->shading->shadowZ = gLightDirections[second].z * NORMAL_SCALE;
        }
    } else {
        if (gLightsOnObjectCount > 0) {
            if (gLightsOnObjectCount >= 2) {
                lightsMix();
            }
            obj->shading->r = gLightsOnObject[0].r;
            obj->shading->g = gLightsOnObject[0].g;
            obj->shading->b = gLightsOnObject[0].b;
            obj->shading->a = gLightsOnObject[0].brightness;
        } else {
            obj->shading->r = 255;
            obj->shading->g = 255;
            obj->shading->b = 255;
            obj->shading->a = 0;
        }
    }
}

/* @implements 0x800337E4 us lightsMix
   WHAT IT DOES: mixes all lights on the object in hand into the first
   HOW: adds each other one's colour, the weaker of the two by its part of the stronger's brightness
   WAITS: no
   entry: gLightsOnObject; exit: its first entry, no colour above 255 */
void lightsMix(void) {
    s32 i;
    s32 part;

    for (i = 1; i < gLightsOnObjectCount; i++) {
        if (gLightsOnObject[i].brightness >= 2) {
            if (gLightsOnObject[0].brightness >= gLightsOnObject[i].brightness) {
                part = (gLightsOnObject[i].brightness << 16) / gLightsOnObject[0].brightness;
                gLightsOnObject[0].r += (gLightsOnObject[i].r * part) >> 16;
                gLightsOnObject[0].g += (gLightsOnObject[i].g * part) >> 16;
                gLightsOnObject[0].b += (gLightsOnObject[i].b * part) >> 16;
            } else {
                part = (gLightsOnObject[0].brightness << 16) / gLightsOnObject[i].brightness;
                gLightsOnObject[0].r = ((gLightsOnObject[0].r * part) >> 16) + gLightsOnObject[i].r;
                gLightsOnObject[0].g = ((gLightsOnObject[0].g * part) >> 16) + gLightsOnObject[i].g;
                gLightsOnObject[0].b = ((gLightsOnObject[0].b * part) >> 16) + gLightsOnObject[i].b;
                gLightsOnObject[0].brightness = gLightsOnObject[i].brightness;
            }
            if (gLightsOnObject[0].r > 255) {
                gLightsOnObject[0].r = 255;
            }
            if (gLightsOnObject[0].g > 255) {
                gLightsOnObject[0].g = 255;
            }
            if (gLightsOnObject[0].b > 255) {
                gLightsOnObject[0].b = 255;
            }
        }
    }
}

/* @implements 0x80033A14 us lightGetStrength
   WHAT IT DOES: how bright a light is at the object in hand
   HOW: by one of five curves over the distance's part of the radius
   WAITS: no
   entry: the light, gLightDistanceSquare; exit: 0 to 255 */
f32 lightGetStrength(Light *light) {
    f32 strength;
    f32 part;

    strength = light->brightness / 65536.0f;
    switch (light->falloff) {
        case FALLOFF_LINEAR:
            part = 1.0f - sqrtf(gLightDistanceSquare) * light->radiusInverse;
            strength *= part;
            break;
        case FALLOFF_ROOT:
            strength *= 1.0f - sqrtf(sqrtf(gLightDistanceSquare) * light->radiusInverse);
            break;
        case FALLOFF_COSINE:
            strength *= mathCosf(sqrtf(gLightDistanceSquare) * light->radiusInverse * 16384.0f);
            break;
        case FALLOFF_COSINE_SQUARE:
            part = mathCosf(sqrtf(gLightDistanceSquare) * light->radiusInverse * 16384.0f);
            strength *= part * part;
            break;
        case FALLOFF_SQUARE:
            part = 1.0f - sqrtf(gLightDistanceSquare) * light->radiusInverse;
            part *= part;
            strength *= part;
            break;
    }
    return strength;
}

/* @implements 0x80033C08 us lightGetFacing
   WHAT IT DOES: how much a light that shines to one side turns to the object in hand
   HOW: the cosine between its direction and the way to the object, nothing behind it
   WAITS: no
   entry: the light, gLightDX and the rest; exit: 0 to 1, 1 at the light itself */
f32 lightGetFacing(Light *light) {
    f32 facing;
    f32 inverse;

    if (gLightDistanceSquare > 0.0f) {
        inverse = 1.0f / sqrtf(gLightDistanceSquare);
        facing = gLightDX * inverse * light->dirX + gLightDY * inverse * light->dirY
                 + gLightDZ * inverse * light->dirZ;
        if (facing < 0.0f) {
            facing = 0.0f;
        }
    } else {
        facing = 1.0f;
    }
    return facing;
}
