/* racehuddraw.c: what is drawn over all views at once, the map with it, and how an element is drawn:
 * its picture is loaded when it is first wanted and given back when it has not been for a second.
 */
#include "racehud.h"
#include "objectparts.h"
#include "model.h"
#include "netrace.h"

#define ROW_STEP 55.0f
#define MAP_SIZE 60.0f
#define MAP_SEE_THROUGH 160
#define FLAG_FLIPPED 4                  /* menuActiveCodes: the levels are mirrored */
#define ANGLE(degrees) ((degrees) * 65535 / 360)
#define ELEMENT_ID (gHudAssetIds[element->asset])
#define EMPTY_VIEW 3                    /* the part of the screen three players leave free */
#define WAITING_TEXTURES 128

/* the numbers of the map's marks (hudDrawNumber) */
#define MARK_GHOST 0
#define MARK_COURSE_GHOST 1
#define MARK_TAJ 2
#define MARK_RACERS 3                   /* and the racer's index */

/* A texture that waits to be drawn over all the rest */
typedef struct WaitingTexture {
    MenuTexture texture;
    const void *owner;
    s32 part;
} WaitingTexture;

f32 gHudWide = 1.0f;
f32 gHudTall = 1.0f;
s32 gHudMoveX;
s32 gHudMoveY;
u32 gHudSerial;

static WaitingTexture gHudWaiting[WAITING_TEXTURES];
static s32 gHudWaitingCount;

/* What the displays keep free at the window's edges by themselves */
#define MARGIN_ACROSS 14.0f
#define MARGIN_DOWN 8.0f

/* WHAT IT DOES: tells how far the displays at the window's edges move in, clear of a phone's camera and round
   corners
   HOW: by what those take beyond the margin the displays have anyway
   WAITS: no
   entry: where to put it; exit: each edge, 0 without any */
static void hudSafe(MachineEdges *safe) {
    MachineSafe(safe);
    safe->left = MAX(safe->left - MARGIN_ACROSS, 0.0f);
    safe->right = MAX(safe->right - MARGIN_ACROSS, 0.0f);
    safe->top = MAX(safe->top - MARGIN_DOWN, 0.0f);
    safe->bottom = MAX(safe->bottom - MARGIN_DOWN, 0.0f);
}

/* WHAT IT DOES: says with which edges of a view all that is drawn next moves in a window of another
   shape than 4:3
   HOW: a view's edges in the window's middle stay, those at the window's edges move out with them; what
   belongs to the centre or the middle moves with the view's own. At the window's edges it stays clear of a
   phone's camera (hudSafe); the centre and the middle are where they would be without one
   WAITS: no
   entry: the view, or HUD_WINDOW for the whole window; HUD_LEFT, HUD_CENTRE or HUD_RIGHT; HUD_TOP,
   HUD_MIDDLE or HUD_BOTTOM; exit: gHudMoveX and gHudMoveY */
void hudAnchor(s32 view, s32 across, s32 down) {
    f32 left;
    f32 right;
    f32 top;
    f32 bottom;
    s32 layout;
    MachineEdges safe;

    hudSafe(&safe);
    right = (gHudWide - 1.0f) * (HUD_WIDTH / 2);
    left = -right;
    bottom = (gHudTall - 1.0f) * (HUD_HEIGHT / 2);
    top = -bottom;
    layout = view == HUD_WINDOW ? 0 : cameraGetLayout();
    if (layout >= 2) {
        if (view & 1) {
            left = 0.0f;
            safe.left = 0.0f;
        } else {
            right = 0.0f;
            safe.right = 0.0f;
        }
        if (view >= 2) {
            top = 0.0f;
            safe.top = 0.0f;
        } else {
            bottom = 0.0f;
            safe.bottom = 0.0f;
        }
    } else if (layout == 1) {
        if (view == 1) {
            top = 0.0f;
            safe.top = 0.0f;
        } else {
            bottom = 0.0f;
            safe.bottom = 0.0f;
        }
    }
    gHudMoveX = floorf((across < 0 ? left + safe.left : across > 0 ? right - safe.right : (left + right) * 0.5f) + 0.5f);
    gHudMoveY = floorf((down < 0 ? top + safe.top : down > 0 ? bottom - safe.bottom : (top + bottom) * 0.5f) + 0.5f);
}

/* WHAT IT DOES: tells how much further out something is that slides over a view, so that it comes from
   the window's own edge and leaves over it, in the time it always took
   HOW: at the edge of the cartridge's view as far as that edge has moved, at its place of rest not at all
   WAITS: no
   entry: where it is and where it rests, both from the picture's middle; exit: what to add */
f32 hudSlideOut(f32 x, f32 rest) {
    f32 half;
    f32 middle;
    f32 way;
    MachineEdges safe;

    half = HUD_WIDTH / 2;
    middle = 0.0f;
    if (gHudLayout >= 2) {
        half = HUD_WIDTH / 4;
        middle = (gHudView & 1) ? half : -half;
    }
    way = x < rest ? rest - (middle - half) : middle + half - rest;
    hudSafe(&safe);
    return (x - rest) * ((gHudWide - 1.0f) * half + (x < rest ? safe.left : safe.right)) / way;
}

/* WHAT IT DOES: draws an element some way to the right of where it is
   HOW: moves it and puts it back
   WAITS: no
   entry: the element and how far; exit: gHudDlist and the others are moved on */
void hudDrawMoved(HudElement *element, f32 move) {
    f32 x;

    x = element->x;
    element->x += move;
    hudDraw(element);
    element->x = x;
}

/* WHAT IT DOES: draws an element that slides in from a side
   HOW: hudSlideOut further out; a texture's place counts from the picture's left, not its middle
   WAITS: no
   entry: the element and the x where it rests; exit: gHudDlist and the others are moved on */
void hudDrawSliding(HudElement *element, f32 rest) {
    f32 middle;

    middle = (ELEMENT_ID & HUD_KIND) == HUD_IS_TEXTURE ? HUD_WIDTH / 2 : 0;
    hudDrawMoved(element, hudSlideOut(element->x - middle, rest - middle));
}

/* WHAT IT DOES: draws the textures that wait, over the rest
   HOW: each by itself, so that each is blended with its own place in the tick before
   WAITS: no
   entry: nothing; exit: none wait */
void hudDrawWaiting(void) {
    MenuTexture list[2];
    s32 i;

    list[1].texture = NULL;
    for (i = 0; i < gHudWaitingCount; i++) {
        list[0] = gHudWaiting[i].texture;
        gxKey(gHudDlist++, gHudWaiting[i].owner, gHudSerial, gHudWaiting[i].part);
        texturesDraw(&gHudDlist, list, 0, 0, 255, 255, 255, 255);
    }
    gHudWaitingCount = 0;
}

/* WHAT IT DOES: gives a picture back
   HOW: by its kind
   WAITS: no
   entry: its number in gHudAssets; exit: it is NULL there */
void hudFreeAsset(s32 asset) {
    if ((gHudAssetIds[asset] & HUD_KIND) == HUD_IS_TEXTURE) {
        textureFree(gHudAssets[asset]);
    } else if (gHudAssetIds[asset] & HUD_IS_SPRITE) {
        spriteFree(gHudAssets[asset]);
    } else if (gHudAssetIds[asset] & HUD_IS_OBJECT) {
        objectFree(gHudAssets[asset]);
    } else {
        modelFreeInstance(gHudAssets[asset]);
    }
    gHudAssets[asset] = NULL;
}

/* WHAT IT DOES: makes the object that is a picture of the displays
   HOW: from an entry that says only which; the kinds read fields after its first eight bytes, which
   are 0 here
   WAITS: no
   entry: its number in gHudAssets; exit: the object, or NULL */
Object *hudSpawnAsset(s32 asset) {
    static union {
        ObjectEntry entry;
        u8 room[72];
    } entries[4];
    static s32 next;
    ObjectEntry *entry;

    entry = &entries[next].entry;
    next = (next + 1) & 3;
    entry->objectId = gHudAssetIds[asset] & HUD_NUMBER;
    entry->size = ((gHudAssetIds[asset] & 0x100) >> 1) | sizeof(ObjectEntry);
    return objectSpawn(entry, 0);
}

/* @draft 0x800A8474 us hudDrawAll
   WHAT IT DOES: gives back pictures not used for long, draws what stands over all views in the
                 challenges, and then the map with a mark for each racer
   HOW: for two players the challenge's displays stand between the views, for three in the empty
        fourth, with the computer's racer; the map is left out when all players have finished
   WAITS: no
   entry: the display list, matrices, vertices and the ticks passed; exit: the three
   lists are moved on */
void hudDrawAll(Gfx **dlist, Mtx **mtx, Vertex **vertices, s32 updateRate) {
    Camera *camera;
    LevelModel *level;
    Sprite *mapSprite;
    Object **racers;
    Object *mark;
    Racer *racer;
    s32 i;
    s32 count;
    SpritePlace map;
    f32 ratio;
    f32 cosine;
    f32 sine;
    u8 allFinished;
    s32 opacity;
    s32 fullOpacity;

    MachineView(&gHudWide, &gHudTall);
    hudUpdateSounds(updateRate);
    gHudAssetAges[1] = 0;
    gHudAssetAges[23] = 0;
    gHudAssetAges[8] = 0;
    gHudAssetAges[17] = 0;
    gHudWaitingCount = 0;
    if (gHudLeave & HUD_LEAVE_FADE) {
        opacity = 255.0f - gHudSlide * 255.0f / gHudSlideEnd;
    } else {
        opacity = 255;
    }
    for (i = 0; i < gHudAssetCount; i++) {
        if (gHudAssets[i] != NULL && i != ASSET_MAGNET && !netRaceIsOn()) {     /* (memFreeShown gives those back) */
            gHudAssetAges[i] += gTickWhole;
            if (gHudAssetAges[i] > ASSET_KEEP_FRAMES) {
                hudFreeAsset(i);
            }
        }
    }
    gHudLevel = levelGetHeader();
    racers = racersGetByPlayer(&count);
    gHudDlist = *dlist;
    gHudMtx = *mtx;
    gHudVertices = *vertices;
    if (gHudLevel->raceType == RACE_EGGS) {
        if (gHudViews == 2 && gHudShowsMap[gHudLayout] == 0) {
            hudDrawEggs(NULL, updateRate);
            drawReset(&gHudDlist);
        } else if (gHudViews == 3) {
            s32 j;
            Racer *fourth;

            fourth = NULL;
            for (j = 0; j < count; j++) {
                if (racers[j]->data.racer->playerIndex == -1) {
                    fourth = racers[j]->data.racer;
                }
            }
            if (fourth != NULL) {
                s32 x;
                s32 y;
                s32 eggX;
                s32 eggY;

                x = gHud[HUD_PORTRAIT].x;
                y = gHud[HUD_PORTRAIT].y;
                eggX = gHud[HUD_EGG].x;
                eggY = gHud[HUD_EGG].y;
                gHud[HUD_PORTRAIT].x = 225.0f;
                gHud[HUD_EGG].x = 221.0f;
                gHud[HUD_EGG].y = 197.0f;
                gHud[HUD_PORTRAIT].y = 165.0f;
                hudAnchor(EMPTY_VIEW, HUD_CENTRE, HUD_MIDDLE);
                hudDrawRacerEggs(fourth, updateRate);
                gHudColour = HUD_NO_COLOUR;
                gHud[HUD_PORTRAIT].x = x;
                gHud[HUD_PORTRAIT].y = y;
                gHud[HUD_EGG].x = eggX;
                gHud[HUD_EGG].y = eggY;
            }
        }
    } else if (gHudLevel->raceType == RACE_BATTLE) {
        if (gHudViews == 2 && gHudShowsMap[gHudLayout] == 0) {
            spriteSetFrameDirect(1);
            spriteSetMode(0);
            cameraDrawFlat(&gHudDlist, &gHudMtx);
            hudDrawLives(NULL, updateRate);
            spriteSetFrameDirect(0);
            drawReset(&gHudDlist);
            spriteSetMode(1);
        } else if (gHudViews == 3) {
            s32 j;
            Racer *fourth;

            fourth = NULL;
            for (j = 0; j < count; j++) {
                if (racers[j]->data.racer->playerIndex == -1) {
                    fourth = racers[j]->data.racer;
                }
            }
            if (fourth != NULL) {
                s32 x;
                s32 y;
                s32 moveX;
                s32 moveY;

                gHud = gHudViewSets[3];
                x = gHud[HUD_PORTRAIT].x;
                y = gHud[HUD_PORTRAIT].y;
                spriteSetMode(0);
                cameraDrawFlat(&gHudDlist, &gHudMtx);
                spriteSetFrameDirect(1);
                gHud[HUD_PORTRAIT].x = 225.0f;
                gHud[HUD_PORTRAIT].y = 165.0f;
                moveX = 66.0f - gHud[HUD_BANANA_STILL].x;
                moveY = -100.0f - gHud[HUD_BANANA_STILL].y;
                gHud[HUD_BANANA_STILL].x += moveX;
                gHud[HUD_BANANA_STILL].y += moveY;
                gHud[HUD_BANANA].x += moveX;
                gHud[HUD_BANANA].y += moveY;
                gHud[HUD_BANANA_SPARKLE].x += moveX;
                gHud[HUD_BANANA_SPARKLE].y += moveY;
                gHud[HUD_BANANA_DIGIT].x += moveX;
                gHud[HUD_BANANA_DIGIT].y -= moveY + 1;
                gHud[HUD_BANANA_DIGIT_2].x += moveX;
                gHud[HUD_BANANA_DIGIT_2].y -= moveY + 1;
                gHud[HUD_BANANA_CROSS].x += moveX;
                gHud[HUD_BANANA_CROSS].y -= moveY;
                gHud[HUD_PORTRAIT].asset = characterHudPortrait(fourth->characterId);
                hudAnchor(EMPTY_VIEW, HUD_CENTRE, HUD_MIDDLE);
                hudDraw(&gHud[HUD_PORTRAIT]);
                if (gHud[HUD_BANANA].u.banana.shown == 0 && fourth->bananas == 10) {
                    gHud[HUD_BANANA].u.banana.shown = fourth->bananas;
                }
                hudDrawBananasAt(fourth, updateRate);
                gHud[HUD_BANANA_STILL].x -= moveX;
                gHud[HUD_BANANA_STILL].y -= moveY;
                gHud[HUD_BANANA].x -= moveX;
                gHud[HUD_BANANA].y -= moveY;
                gHud[HUD_BANANA_SPARKLE].x -= moveX;
                gHud[HUD_BANANA_SPARKLE].y -= moveY;
                gHud[HUD_BANANA_DIGIT].x -= moveX;
                gHud[HUD_BANANA_DIGIT].y += moveY + 1;
                gHud[HUD_BANANA_DIGIT_2].x -= moveX;
                gHud[HUD_BANANA_DIGIT_2].y += moveY + 1;
                gHud[HUD_BANANA_CROSS].x -= moveX;
                gHud[HUD_BANANA_CROSS].y += moveY;
                gHud[HUD_PORTRAIT].x = x;
                gHud[HUD_PORTRAIT].y = y;
                spriteSetMode(1);
                drawReset(&gHudDlist);
                spriteSetFrameDirect(0);
            }
        }
    } else if (gHudLevel->raceType == RACE_BANANAS) {
        if (gHudViews == 2 && gHudShowsMap[gHudLayout] == 0) {
            Object **others;
            s32 j;
            s32 number;
            s32 x;
            s32 y;
            s32 bananaX;
            s32 bananaY;

            x = gHud[HUD_PORTRAIT].x;
            y = gHud[HUD_PORTRAIT].y;
            bananaX = gHud[HUD_CHALLENGE_BANANA].x;
            bananaY = gHud[HUD_CHALLENGE_BANANA].y;
            others = racersGet(&number);
            for (j = 0; j < number; j++) {
                racer = others[j]->data.racer;
                hudAnchor(HUD_WINDOW, HUD_RIGHT, HUD_MIDDLE);
                hudDrawChallengeBananas(racer);
                gHud[HUD_PORTRAIT].y += ROW_STEP;
                gHud[HUD_CHALLENGE_BANANA].y += ROW_STEP;
            }
            gHud[HUD_PORTRAIT].x = x;
            gHud[HUD_PORTRAIT].y = y;
            gHud[HUD_CHALLENGE_BANANA].x = bananaX;
            gHud[HUD_CHALLENGE_BANANA].y = bananaY;
        } else if (gHudViews == 3) {
            s32 j;
            Racer *fourth;

            fourth = NULL;
            for (j = 0; j < count; j++) {
                if (racers[j]->data.racer->playerIndex == -1) {
                    fourth = racers[j]->data.racer;
                }
            }
            if (fourth != NULL) {
                s32 x;
                s32 y;
                s32 bananaX;
                s32 bananaY;

                x = gHud[HUD_PORTRAIT].x;
                y = gHud[HUD_PORTRAIT].y;
                bananaX = gHud[HUD_CHALLENGE_BANANA].x;
                bananaY = gHud[HUD_CHALLENGE_BANANA].y;
                gHud[HUD_PORTRAIT].x = 225.0f;
                gHud[HUD_PORTRAIT].y = 165.0f;
                gHud[HUD_CHALLENGE_BANANA].x = 209.0f;
                gHud[HUD_CHALLENGE_BANANA].y = 193.0f;
                hudAnchor(EMPTY_VIEW, HUD_CENTRE, HUD_MIDDLE);
                hudDrawChallengeBananas(fourth);
                gHud[HUD_PORTRAIT].x = x;
                gHud[HUD_PORTRAIT].y = y;
                gHud[HUD_CHALLENGE_BANANA].x = bananaX;
                gHud[HUD_CHALLENGE_BANANA].y = bananaY;
            }
        }
    }
    hudDrawWaiting();
    *dlist = gHudDlist;
    *mtx = gHudMtx;
    *vertices = gHudVertices;
    if (gHudLevel->hudOff & 1) {
        return;
    }
    allFinished = 1;
    for (i = 0; i < count; i++) {
        racer = racers[i]->data.racer;
        if (racer != NULL && racer->playerIndex != -1 && racer->finished == 0) {
            allFinished = 0;
        }
    }
    if (gHudLayout == 2 && gameIsAfterRace()) {
        return;
    }
    if (cameraInCutscene()) {
        return;
    }
    if (allFinished || gHudShowsMap[gHudLayout] != 1) {
        return;
    }
    drawReset(&gHudDlist);
    cameraDrawFlat(&gHudDlist, &gHudMtx);
    level = trackGetLevelModel();
    if (level == NULL) {
        return;
    }
    camera = cameraGet();
    spriteSetFrameDirect(1);
    mapSprite = level->minimap;
    switch (gHudLayout) {
        default:
            gHudMapX = 135;
            gHudMapY = -98;
            hudAnchor(HUD_WINDOW, HUD_RIGHT, HUD_BOTTOM);
            break;
        case 1:
            gHudMapX = 135;
            gHudMapY = -gHudMapHeight / 2;
            hudAnchor(HUD_WINDOW, HUD_RIGHT, HUD_MIDDLE);
            break;
        case 2:
            if (levelGetType() == RACE_EGGS || levelGetType() == RACE_BATTLE || levelGetType() == RACE_BANANAS) {
                gHudMapX = gHudMapWidth / 2 - 8;
                gHudMapY = -gHudMapHeight / 2;
                hudAnchor(HUD_WINDOW, HUD_CENTRE, HUD_MIDDLE);
            } else {
                gHudMapX = gHudMapWidth / 2 + 72;
                gHudMapY = -60 - gHudMapHeight / 2;
                hudAnchor(EMPTY_VIEW, HUD_CENTRE, HUD_MIDDLE);
            }
            break;
        case 3:
            gHudMapX = gHudMapWidth / 2 - 8;
            gHudMapY = -gHudMapHeight / 2;
            hudAnchor(HUD_WINDOW, HUD_CENTRE, HUD_MIDDLE);
            break;
    }
    spriteSetMode(0);
    map.trans.x = gHudMapX + gHudMoveX + (s32) (gHudOffsetX * gHudWide) + gHudBounceX;
    map.trans.y = gHudMapY - gHudMoveY;
    map.trans.roll = -camera->trans.roll;
    map.trans.pitch = 0;
    if (menuActiveCodes() & FLAG_FLIPPED) {
        map.trans.yaw = -0x8000;
        map.trans.x -= gHudMapWidth;
    } else {
        map.trans.yaw = 0;
    }
    map.trans.z = 0.0f;
    map.trans.scale = 1.0f;
    map.trans.flags = 0;
    map.frame = 0;
    map.nearer = 0;
    gxKey(gHudDlist++, &gHudMapX, gHudSerial, 0);
    fullOpacity = opacity;
    if (opacity > MAP_SEE_THROUGH) {
        opacity = MAP_SEE_THROUGH;
    }
    if (gHudViews == 3) {
        hudColour(255, 255, 255, opacity);
    } else {
        hudColour(gHudMapR, gHudMapG, gHudMapB, opacity);
    }
    spriteDrawFlat(&gHudDlist, &gHudMtx, &gHudVertices, &map.trans, map.frame, mapSprite, 0);
    ratio = (f32) (level->xMax - level->xMin) / (f32) (level->zMax - level->zMin);
    cosine = mathCosf(ANGLE(level->minimapAngle));
    sine = mathSinf(ANGLE(level->minimapAngle));
    if (raceIsTimeTrial() && ghostFits()) {
        s32 faded;

        mark = ghostGetObject();
        if (mark != NULL) {
            hudPlaceMapMark(mark->trans.x, mark->trans.z, sine, cosine, ratio);
            gHud[HUD_MAP_MARK].asset = ASSET_MAP_DOT;
            gHud[HUD_MAP_MARK].roll = 0;
            gHud[HUD_MAP_MARK].scale = 1.0f;
            faded = (f32) fullOpacity * mark->opacity / 128.0;
            hudColour(60, 60, 60, faded);
            hudDrawNumber(&gHud[HUD_MAP_MARK], MARK_GHOST);
        }
    }
    mark = courseGhostGetLevel();
    if (mark != NULL) {
        s32 faded;

        hudPlaceMapMark(mark->trans.x, mark->trans.z, sine, cosine, ratio);
        gHud[HUD_MAP_MARK].roll = 0;
        faded = (f32) fullOpacity * mark->opacity / 128.0;
        hudColour(gHudRacerColours[8][0], gHudRacerColours[8][1], gHudRacerColours[8][2], faded);
        gHud[HUD_MAP_MARK].scale = 1.0f;
        gHud[HUD_MAP_MARK].asset = ASSET_MAP_DOT;
        hudDrawNumber(&gHud[HUD_MAP_MARK], MARK_COURSE_GHOST);
    }
    if (gHudLevel->raceType == RACE_HUB) {
        mark = objectFindKind62();
        if (mark != NULL) {
            gHud[HUD_MAP_MARK].asset = ASSET_MAP_DOT;
            hudPlaceMapMark(mark->trans.x, mark->trans.z, sine, cosine, ratio);
            gHud[HUD_MAP_MARK].roll = 0;
            hudColour(255, 0, 255, fullOpacity);
            gHud[HUD_MAP_MARK].scale = 1.0f;
            hudDrawNumber(&gHud[HUD_MAP_MARK], MARK_TAJ);
        }
    }
    for (i = count - 1; i >= 0; i--) {
        s32 red;
        s32 green;
        s32 blue;
        s32 shade;

        racer = racers[i]->data.racer;
        if (racer != NULL) {
            hudPlaceMapMark(racers[i]->trans.x, racers[i]->trans.z, sine, cosine, ratio);
            if (racer->playerIndex != -1) {
                gHud[HUD_MAP_MARK].y -= 1.0f;
                gHud[HUD_MAP_MARK].asset = ASSET_MAP_ARROW;
                gHud[HUD_MAP_MARK].roll = (racers[i]->trans.yaw - ANGLE(level->minimapAngle)) & 0xFFFF;
                if (menuActiveCodes() & FLAG_FLIPPED) {
                    gHud[HUD_MAP_MARK].roll = 0xFFFF - gHud[HUD_MAP_MARK].roll;
                }
                spriteSetMode(1);
            } else {
                gHud[HUD_MAP_MARK].roll = 0;
                gHud[HUD_MAP_MARK].asset = ASSET_MAP_DOT;
            }
            if (challengeGet() && racer->vehicle == 10) {
                hudColour(255, 0, 255, fullOpacity);
            } else {
                hudColour(characterColour(racer->characterId)[0], characterColour(racer->characterId)[1],
                          characterColour(racer->characterId)[2], fullOpacity);
            }
            if (!(levelGetType() & RACE_CHALLENGE) || racer->finished == 0) {
                if (levelGetType() == RACE_BATTLE) {
                    switch (racer->arenaFloor) {
                        case 0:
                            gHud[HUD_MAP_MARK].scale = 0.8f;
                            break;
                        case 1:
                            gHud[HUD_MAP_MARK].scale = 1.0f;
                            break;
                        case 2:
                        case 3:
                            gHud[HUD_MAP_MARK].scale = 1.2f;
                            break;
                    }
                } else {
                    gHud[HUD_MAP_MARK].scale = 1.0f;
                }
                hudDrawNumber(&gHud[HUD_MAP_MARK], MARK_RACERS + racer->racerIndex);
            }
            spriteSetMode(0);
        }
    }
    gDPPipeSync(gHudDlist++);
    spriteSetFrameDirect(0);
    spriteSetMode(1);
    *dlist = gHudDlist;
    *mtx = gHudMtx;
    *vertices = gHudVertices;
}

/* @implements 0x800AA3EC us hudPlaceMapMark
   WHAT IT DOES: puts the map's mark at a place of the level
   HOW: the place is taken as a part of the level's box, scaled to the map and turned by its angle;
        in the mirrored levels the map has another origin
   WAITS: no
   entry: the place, the map's angle as sine and cosine, and the box's width by its depth; exit: x and
   y of HUD_MAP_MARK */
void hudPlaceMapMark(f32 x, f32 z, f32 sine, f32 cosine, f32 ratio) {
    LevelModel *level;
    s32 width;
    s32 depth;
    f32 right;
    f32 down;

    level = trackGetLevelModel();
    width = level->xMax - level->xMin;
    depth = level->zMax - level->zMin;
    right = MAP_SIZE * ratio * level->minimapScaleX * (x - level->xMin) / width;
    down = level->minimapScaleZ * -MAP_SIZE * (z - level->zMin) / depth;
    if (menuActiveCodes() & FLAG_FLIPPED) {
        gHud[HUD_MAP_MARK].x = gHudMapX - (right * cosine + down * sine) + level->minimapX - gHudMapWidth;
        gHud[HUD_MAP_MARK].y = (level->minimapY + gHudMapY) - (right * sine - down * cosine) + gHudMapHeight;
    } else {
        gHud[HUD_MAP_MARK].x = gHudMapX + (right * cosine + down * sine) + level->minimapOriginX - gHudMapWidth;
        gHud[HUD_MAP_MARK].y = (level->minimapOriginY + gHudMapY) - (right * sine - down * cosine) + gHudMapHeight;
    }
}

/* @implements 0x800AA600 us hudDrawElement
   WHAT IT DOES: draws one element, loading its picture first when it is not there
   HOW: by the kind of picture: a texture, a sprite, an object or a model. It is drawn where hudAnchor
        says; all but the magnet move with the start, and all but the map's marks and a few others with
        the leaving. Textures at their own size wait and are drawn over the rest
   WAITS: no
   entry: the element, and for what is blended from tick to tick whose it is and which of its parts;
   exit: gHudDlist, gHudMtx and gHudVertices are moved on */
void hudDrawElement(const HudElement *element, const void *owner, s32 part) {
    ModelInstance *instance;
    Object *obj;
    Texture *texture;
    SpritePlace place;
    MenuTexture list[2];
    s32 opacity;
    s32 isTexture;
    f32 x;
    f32 y;

    isTexture = (ELEMENT_ID & HUD_KIND) == HUD_IS_TEXTURE;
    if (gHudAssets[element->asset] == NULL) {
        if (isTexture) {
            gHudAssets[element->asset] = textureLoad(ELEMENT_ID & HUD_NUMBER);
        } else if (ELEMENT_ID & HUD_IS_SPRITE) {
            gHudAssets[element->asset] = spriteLoad(ELEMENT_ID & HUD_NUMBER, 1);
        } else if (ELEMENT_ID & HUD_IS_OBJECT) {
            gHudAssets[element->asset] = hudSpawnAsset(element->asset);
        } else {
            gHudAssets[element->asset] = modelNew(ELEMENT_ID, 0);
        }
        if (gHudAssets[element->asset] == NULL) {
            return;
        }
    }
    gHudAssetAges[element->asset] = 0;
    x = element->x;
    y = element->y;
    if (element->asset != ASSET_MAGNET) {
        x += gHudMoveX + (s32) (gHudOffsetX * gHudWide) + gHudBounceX;
        y += isTexture ? gHudMoveY : -gHudMoveY;
        if (element->asset != ASSET_MAP_DOT && element->asset != ASSET_MAP_ARROW
            && (element->asset < HUD_FINISH_POSITION || element->asset >= HUD_LIFE_DIGIT)
            && element->asset != HUD_COIN && (gHudLeave & HUD_LEAVE_SLIDE)) {
            y += isTexture ? -gHudSlide : gHudSlide;
        }
    }
    if (isTexture) {
        texture = textureFrame(gHudAssets[element->asset], element->frame << 16);
        list[0].texture = texture;
        list[1].texture = NULL;
        if (element->asset >= HUD_FINISH_POSITION && element->asset < HUD_LIFE_DIGIT) {
            if (gHudLeave & HUD_LEAVE_FADE) {
                opacity = 255.0f - gHudSlide * 255.0f / gHudSlideEnd;
            } else {
                opacity = 255;
            }
            list[0].x = x;
            list[0].y = y;
            gxKey(gHudDlist++, owner, gHudSerial, part);
            texturesDraw(&gHudDlist, list, 0, 0, 255, 255, 255, opacity);
        } else if (element->scale == 1.0) {
            list[0].x = x;
            list[0].y = y;
            if (gHudColour == HUD_NO_COLOUR && gHudWaitingCount < WAITING_TEXTURES) {
                gHudWaiting[gHudWaitingCount].texture = list[0];
                gHudWaiting[gHudWaitingCount].owner = owner;
                gHudWaiting[gHudWaitingCount].part = part;
                gHudWaitingCount++;
            } else {
                gxKey(gHudDlist++, owner, gHudSerial, part);
                texturesDraw(&gHudDlist, list, 0, 0, (gHudColour >> 24) & 0xFF, (gHudColour >> 16) & 0xFF,
                             (gHudColour >> 8) & 0xFF, gHudColour & 0xFF);
                drawReset(&gHudDlist);
            }
        } else {
            list[0].x = 0;
            list[0].y = 0;
            gxKey(gHudDlist++, owner, gHudSerial, part);
            texturesDrawScaled(&gHudDlist, list, x, y, element->scale, element->scale, gHudColour, 1);
            drawReset(&gHudDlist);
        }
        return;
    }
    place.trans.yaw = element->yaw;
    place.trans.pitch = element->pitch;
    place.trans.roll = element->roll;
    place.trans.flags = 0;
    place.trans.scale = element->scale;
    place.trans.x = x;
    place.trans.y = y;
    place.trans.z = element->z;
    place.frame = element->frame;
    place.nearer = 0;
    if (ELEMENT_ID & HUD_IS_SPRITE) {
        place.trans.roll -= cameraGet()->trans.roll;
        gxKey(gHudDlist++, owner, gHudSerial, part);
        spriteDrawFlat(&gHudDlist, &gHudMtx, &gHudVertices, &place.trans, place.frame, gHudAssets[element->asset], 0);
    } else if (ELEMENT_ID & HUD_IS_OBJECT) {
        obj = gHudAssets[element->asset];
        obj->trans.yaw = place.trans.yaw;
        obj->trans.pitch = place.trans.pitch;
        obj->trans.roll = place.trans.roll;
        obj->trans.x = place.trans.x;
        obj->trans.y = place.trans.y;
        obj->trans.z = place.trans.z;
        obj->trans.scale = place.trans.scale;
        obj->modelIndex = 0;
        obj->opacity = 255;
        /* one object is drawn for several parts: each is a thing of its own to be blended */
        obj->serial ^= (u32) part << 31;
        objectDraw(&gHudDlist, &gHudMtx, &gHudVertices, obj);
        obj->serial ^= (u32) part << 31;
    } else {
        gxKey(gHudDlist++, owner, gHudSerial, part);
        matrixPush(&gHudDlist, &gHudMtx, &place.trans, 1.0f, 0.0f);
        instance = gHudAssets[element->asset];
        hudDrawModel(instance->model);
        matrixPop(&gHudDlist);
    }
}

/* @implements 0x800AAFD0 us hudDrawModel
   WHAT IT DOES: draws a model's batches
   HOW: hidden ones are left out; the next batch's starts say how much each has
   WAITS: no
   entry: the model; exit: gHudDlist is moved on */
void hudDrawModel(ObjectModel *model) {
    s32 i;
    ModelBatch *batch;
    Texture *texture;

    for (i = 0; i < model->numberOfBatches; i++) {
        batch = &model->batches[i];
        if (!(batch->flags & BATCH_HIDDEN)) {
            if (batch->textureIndex == MODEL_NO_TEXTURE) {
                texture = NULL;
            } else {
                texture = model->textures[batch->textureIndex].texture;
            }
            textureSet(&gHudDlist, texture, batch->flags & ~2);
            gSPVertices(gHudDlist++, &model->vertices[batch[0].vertexStart],
                        batch[1].vertexStart - batch[0].vertexStart);
            gSPTriangles(gHudDlist++, &model->triangles[batch[0].triangleStart],
                         batch[1].triangleStart - batch[0].triangleStart, texture != NULL);
        }
    }
}

/* @implements 0x800AB194 us hudHide
   WHAT IT DOES: lets the displays go this tick; they come back when it is not called
   HOW: gHudSlide grows while gHudLeaving is set
   WAITS: no
   entry: HUD_LEAVE_SLIDE, HUD_LEAVE_FADE or both; exit: nothing */
void hudHide(s32 leave) {
    gHudLeaving = 1;
    gHudLeave = leave;
}

/* @implements 0x800AB1AC us hudHideNow
   WHAT IT DOES: takes the displays away at once, so that they come back
   HOW: gHudSlide at its end
   WAITS: no
   entry: HUD_LEAVE_SLIDE, HUD_LEAVE_FADE or both; exit: nothing */
void hudHideNow(s32 leave) {
    gHudSlide = gHudSlideEnd;
    gHudLeave = leave;
}

/* @implements 0x800AB1C8 us hudRestart
   WHAT IT DOES: has the start's sounds counted from the first again (unreached)
   HOW: gHudStartStage
   WAITS: no
   entry: nothing; exit: nothing */
void hudRestart(void) {
    gHudStartStage = 0;
}

/* @implements 0x800AB1D4 us hudSetOn
   WHAT IT DOES: turns the displays of the views on or off
   HOW: gHudOff is the opposite
   WAITS: no
   entry: 1: on; exit: nothing */
void hudSetOn(u8 on) {
    gHudOff = 1 - on;
}
