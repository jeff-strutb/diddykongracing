/* racehuddraw.c: what is drawn over all views at once, the map with it, and how an element is drawn:
 * its picture is loaded when it is first wanted and given back when it has not been for a second.
 */
#include "racehud.h"
#include "objectparts.h"

#define PAL_STEP 66.0
#define ROW_STEP 55.0f
#define PAL_TALLER 1.1
#define MAP_SIZE 60.0f
#define MAP_SEE_THROUGH 160
#define FLAG_FLIPPED 4                  /* menuActiveCodes: the levels are mirrored */
#define ANGLE(degrees) ((degrees) * 65535 / 360)
#define BATCHES(model) ((TriangleBatch *) (model)->batches)
#define ELEMENT_ID (gHudAssetIds[element->asset])
#define NO_TEXTURE 255

/* taken from a byte address, which is how the ROM adds it up */

/* @implements 0x800A8474 us hudDrawAll
   WHAT IT DOES: gives back pictures not used for long, draws what stands over all views in the
                 challenges, and then the map with a mark for each racer
   HOW: for two players the challenge's displays stand between the views, for three in the empty
        fourth, with the computer's racer; the map is left out when all players have finished
   WAITS: no
   entry: the display list, matrices, vertices and the ticks since the last frame; exit: the three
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
    HudElement map;
    f32 ratio;
    f32 cosine;
    f32 sine;
    u8 allFinished;
    s32 opacity;
    s32 fullOpacity;

    hudUpdateSounds(updateRate);
    gHudAssetAges[1] = 0;
    gHudAssetAges[23] = 0;
    gHudAssetAges[8] = 0;
    gHudAssetAges[17] = 0;
    gHudTextureCount = 0;
    if (gHudLeave & HUD_LEAVE_FADE) {
        opacity = 255.0f - gHudSlide * 255.0f / gHudSlideEnd;
    } else {
        opacity = 255;
    }
    for (i = 0; i < gHudAssetCount; i++) {
        if (gHudAssets[i] != NULL && i != ASSET_MAGNET) {
            gHudAssetAges[i]++;
            if (gHudAssetAges[i] > ASSET_KEEP_FRAMES) {
                if ((gHudAssetIds[i] & HUD_KIND) == HUD_IS_TEXTURE) {
                    textureFree(gHudAssets[i]);
                } else if (gHudAssetIds[i] & HUD_IS_SPRITE) {
                    spriteFree(gHudAssets[i]);
                } else if (gHudAssetIds[i] & HUD_IS_OBJECT) {
                    objectFree(gHudAssets[i]);
                } else {
                    modelFreeInstance(gHudAssets[i]);
                }
                gHudAssets[i] = NULL;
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
                if (osTvType == 0) {
                    gHud[HUD_PORTRAIT].x -= 4.0f;
                    gHud[HUD_EGG].x -= 4.0f;
                    gHud[HUD_PORTRAIT].y *= PAL_TALLER;
                    gHud[HUD_EGG].y *= PAL_TALLER;
                }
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
                if (osTvType == 0) {
                    gHud[HUD_PORTRAIT].y = 181.5f;
                } else {
                    gHud[HUD_PORTRAIT].y = 165.0f;
                }
                if (osTvType == 0) {
                    moveX = 66.0f - gHud[HUD_BANANA_STILL].x - 4.0f;
                    moveY = -114.0f - gHud[HUD_BANANA_STILL].y;
                } else {
                    moveX = 66.0f - gHud[HUD_BANANA_STILL].x;
                    moveY = -100.0f - gHud[HUD_BANANA_STILL].y;
                }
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
                gHud[HUD_PORTRAIT].asset = fourth->characterId + ASSET_PORTRAITS;
                if (osTvType == 0) {
                    gHud[HUD_PORTRAIT].x -= 4.0f;
                    gHud[HUD_EGG].x -= 4.0f;
                }
                gHudStretch = 1;
                hudDraw(&gHud[HUD_PORTRAIT]);
                gHudStretch = 0;
                if (gHud[HUD_BANANA].u.banana.shown == 0 && fourth->bananas == 10) {
                    gHud[HUD_BANANA].u.banana.shown = fourth->bananas;
                }
                hudDrawBananas(fourth, updateRate);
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
                hudDrawChallengeBananas(racer);
                if (osTvType == 0) {
                    gHud[HUD_PORTRAIT].y += PAL_STEP;
                    gHud[HUD_CHALLENGE_BANANA].y += PAL_STEP;
                } else {
                    gHud[HUD_PORTRAIT].y += ROW_STEP;
                    gHud[HUD_CHALLENGE_BANANA].y += ROW_STEP;
                }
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
                if (osTvType == 0) {
                    gHud[HUD_PORTRAIT].x -= 4.0f;
                    gHud[HUD_CHALLENGE_BANANA].x -= 4.0f;
                    gHud[HUD_PORTRAIT].y *= PAL_TALLER;
                    gHud[HUD_CHALLENGE_BANANA].y *= PAL_TALLER;
                    gHud[HUD_PORTRAIT].y = (s32) gHud[HUD_PORTRAIT].y;
                    gHud[HUD_CHALLENGE_BANANA].y = (s32) gHud[HUD_CHALLENGE_BANANA].y;
                }
                hudDrawChallengeBananas(fourth);
                gHud[HUD_PORTRAIT].x = x;
                gHud[HUD_PORTRAIT].y = y;
                gHud[HUD_CHALLENGE_BANANA].x = bananaX;
                gHud[HUD_CHALLENGE_BANANA].y = bananaY;
            }
        }
    }
    if (gHudTextureCount != 0) {
        gHudTextures[gHudTextureCount].texture = NULL;
        texturesDraw(&gHudDlist, gHudTextures, 0, 0, 255, 255, 255, 255);
    }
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
    level = NULL;
    if (allFinished || gHudShowsMap[gHudLayout] != 1) {
        if (level != NULL);                 /* a test that left no code; that it was on level is a guess */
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
        case 1:
            gHudMapX = 135;
            gHudMapY = -gHudMapHeight / 2;
            break;
        case 2:
            if (levelGetType() == RACE_EGGS || levelGetType() == RACE_BATTLE || levelGetType() == RACE_BANANAS) {
                gHudMapX = gHudMapWidth / 2 - 8;
                gHudMapY = -gHudMapHeight / 2;
            } else {
                gHudMapX = gHudMapWidth / 2 + 72;
                gHudMapY = -60 - gHudMapHeight / 2;
            }
            break;
        case 3:
            gHudMapX = gHudMapWidth / 2 - 8;
            gHudMapY = -gHudMapHeight / 2;
            break;
        default:
            gHudMapX = 135;
            gHudMapY = -98;
            break;
    }
    if (osTvType == 0) {
        gHudMapY *= 1.2;
    }
    spriteSetMode(0);
    map.x = gHudMapX + gHudOffsetX + gHudBounceX;
    map.y = gHudMapY;
    if (osTvType == 0) {
        map.x -= 4.0f;
    }
    map.roll = -camera->trans.roll;
    map.pitch = 0;
    if (menuActiveCodes() & FLAG_FLIPPED) {
        map.yaw = -0x8000;
        map.x -= gHudMapWidth;
    } else {
        map.yaw = 0;
    }
    map.z = 0.0f;
    map.scale = 1.0f;
    map.frame = 0;
    fullOpacity = opacity;
    if (opacity > MAP_SEE_THROUGH) {
        opacity = MAP_SEE_THROUGH;
    }
    if (gHudViews == 3) {
        hudColour(255, 255, 255, opacity);
    } else {
        hudColour(gHudMapR, gHudMapG, gHudMapB, opacity);
    }
    spriteDrawFlat(&gHudDlist, &gHudMtx, &gHudVertices, (Transform *) &map, mapSprite, 0);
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
            hudDraw(&gHud[HUD_MAP_MARK]);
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
        hudDraw(&gHud[HUD_MAP_MARK]);
    }
    if (gHudLevel->raceType == RACE_HUB) {
        mark = objectFindKind62();
        if (mark != NULL) {
            gHud[HUD_MAP_MARK].asset = ASSET_MAP_DOT;
            hudPlaceMapMark(mark->trans.x, mark->trans.z, sine, cosine, ratio);
            gHud[HUD_MAP_MARK].roll = 0;
            hudColour(255, 0, 255, fullOpacity);
            gHud[HUD_MAP_MARK].scale = 1.0f;
            hudDraw(&gHud[HUD_MAP_MARK]);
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
                hudColour(gHudRacerColours[racer->characterId][0], gHudRacerColours[racer->characterId][1],
                          gHudRacerColours[racer->characterId][2], fullOpacity);
            }
            if (!(levelGetType() & RACE_CHALLENGE) || racer->finished == 0) {
                if (osTvType == 0) {
                    gHud[HUD_MAP_MARK].x -= 4.0f;
                }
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
                hudDraw(&gHud[HUD_MAP_MARK]);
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
   HOW: by the kind of picture: a texture, a sprite, an object or a model. All but the map's marks and
        the magnet move with the start and the leaving. Textures at their own size wait in gHudTextures
        and are drawn together. The element is put back where it was
   WAITS: for the ROM, when it loads
   entry: the display list, matrices, vertices and the element; exit: the three lists are moved on */
void hudDrawElement(Gfx **dlist, Mtx **mtx, Vertex **vertices, HudElement *element) {
    ModelInstance *instance;
    Object *obj;
    Sprite *sprite;
    Camera *camera;
    s32 slide;
    ObjectEntry entry;

    if ((ELEMENT_ID & HUD_KIND) == HUD_IS_TEXTURE) {
        slide = -gHudSlide;
    } else {
        slide = gHudSlide;
    }
    if (gHudAssets[element->asset] == NULL) {
        if ((ELEMENT_ID & HUD_KIND) == HUD_IS_TEXTURE) {
            gHudAssets[element->asset] = textureLoad(ELEMENT_ID & HUD_NUMBER);
        } else if (ELEMENT_ID & HUD_IS_SPRITE) {
            gHudAssets[element->asset] = spriteLoad(ELEMENT_ID & HUD_NUMBER, 1);
        } else if (ELEMENT_ID & HUD_IS_OBJECT) {
            entry.objectId = ELEMENT_ID & HUD_NUMBER;
            entry.size = ((ELEMENT_ID & 0x100) >> 1) | sizeof(ObjectEntry);
            entry.x = 0;
            entry.y = 0;
            entry.z = 0;
            gHudAssets[element->asset] = objectSpawn(&entry, 0);
        } else {
            gHudAssets[element->asset] = modelNew(ELEMENT_ID, 0);
        }
        if (gHudAssets[element->asset] == NULL) {
            return;
        }
    }
    gHudAssetAges[element->asset] = 0;
    gHudDlist = *dlist;
    gHudMtx = *mtx;
    gHudVertices = *vertices;
    if (element->asset != ASSET_MAGNET) {
        if (element->asset != ASSET_MAP_DOT && element->asset != ASSET_MAP_ARROW
            && (element->asset < HUD_FINISH_POSITION || element->asset >= HUD_LIFE_DIGIT)
            && element->asset != HUD_COIN && (gHudLeave & HUD_LEAVE_SLIDE)) {
            element->y += slide;
        }
        element->x += gHudOffsetX + gHudBounceX;
    }
    if ((ELEMENT_ID & HUD_KIND) == HUD_IS_TEXTURE) {
        if (element->asset >= HUD_FINISH_POSITION && element->asset < HUD_LIFE_DIGIT) {
            s32 opacity;
            MenuTexture words[2];
            Texture *texture;
            u32 colour;

            if (osTvType == 0) {
                element->y -= 8.0f;
            }
            if (gHudLeave & HUD_LEAVE_FADE) {
                opacity = 255.0f - gHudSlide * 255.0f / gHudSlideEnd;
            } else {
                opacity = 255;
            }
            texture = gHudAssets[element->asset];
            texture = (Texture *) ((u8 *) texture + element->frame * texture->textureSize);
            words[0].texture = texture;
            words[0].x = element->x;
            words[0].y = element->y;
            words[1].texture = NULL;
            if (osTvType == 0) {
                if (element->asset == 53) {
                    if (opacity == 255) {
                        colour = HUD_NO_COLOUR;
                    } else {
                        colour = opacity | 0xFFFFFF00;
                    }
                    words[0].x = 0;
                    words[0].y = 0;
                    texturesDrawScaled(&gHudDlist, words, element->x, element->y, 1.0f, 1.1f, colour, 1);
                } else {
                    texturesDraw(&gHudDlist, words, 0, 0, 255, 255, 255, opacity);
                }
            } else {
                texturesDraw(&gHudDlist, words, 0, 0, 255, 255, 255, opacity);
            }
            if (osTvType == 0) {
                element->y += 8.0f;
            }
        } else if (gHudStretch && osTvType == 0) {
            MenuTexture taller[2];
            Texture *texture;

            texture = gHudAssets[element->asset];
            texture = (Texture *) ((u8 *) texture + element->frame * texture->textureSize);
            taller[0].texture = texture;
            taller[0].x = 0;
            taller[0].y = 0;
            taller[1].texture = NULL;
            texturesDrawScaled(&gHudDlist, taller, element->x, element->y, element->scale, element->scale * PAL_TALLER,
                          gHudColour, 1);
        } else if (element->scale == 1.0) {
            Texture *texture;

            texture = gHudAssets[element->asset];
            texture = (Texture *) ((u8 *) texture + element->frame * texture->textureSize);
            if (gHudColour == HUD_NO_COLOUR) {
                gHudTextures[gHudTextureCount].texture = texture;
                gHudTextures[gHudTextureCount].x = element->x;
                gHudTextures[gHudTextureCount].y = element->y;
                gHudTextureCount++;
            } else {
                MenuTexture tinted[2];

                tinted[0].texture = texture;
                tinted[0].x = element->x;
                tinted[0].y = element->y;
                tinted[1].texture = NULL;
                texturesDraw(&gHudDlist, tinted, 0, 0, (gHudColour >> 24) & 0xFF, (gHudColour >> 16) & 0xFF,
                              (gHudColour >> 8) & 0xFF, gHudColour & 0xFF);
                drawReset(&gHudDlist);
            }
        } else {
            MenuTexture scaled[2];
            Texture *texture;

            texture = gHudAssets[element->asset];
            texture = (Texture *) ((u8 *) texture + element->frame * texture->textureSize);
            scaled[0].texture = texture;
            scaled[0].x = 0;
            scaled[0].y = 0;
            scaled[1].texture = NULL;
            texturesDrawScaled(&gHudDlist, scaled, element->x, element->y, element->scale, element->scale, gHudColour, 1);
            drawReset(&gHudDlist);
        }
    } else if (ELEMENT_ID & HUD_IS_SPRITE) {
        camera = cameraGet();
        sprite = gHudAssets[element->asset];
        element->roll -= camera->trans.roll;
        spriteDrawFlat(&gHudDlist, &gHudMtx, &gHudVertices, (Transform *) element, sprite, 0);
        element->roll += camera->trans.roll;
    } else if (ELEMENT_ID & HUD_IS_OBJECT) {
        obj = gHudAssets[element->asset];
        obj->trans.yaw = element->yaw;
        obj->trans.pitch = element->pitch;
        obj->trans.roll = element->roll;
        obj->trans.x = element->x;
        obj->trans.y = element->y;
        obj->trans.z = element->z;
        obj->trans.scale = element->scale;
        obj->modelIndex = 0;
        obj->opacity = 255;
        objectDraw(&gHudDlist, &gHudMtx, &gHudVertices, obj);
    } else {
        matrixPush(&gHudDlist, &gHudMtx, (Transform *) element, 1.0f, 0.0f);
        instance = gHudAssets[element->asset];
        hudDrawModel(instance->model);
        matrixPop(&gHudDlist);
    }
    if (element->asset != ASSET_MAGNET) {
        if (element->asset != ASSET_MAP_DOT && element->asset != ASSET_MAP_ARROW
            && (element->asset < HUD_FINISH_POSITION || element->asset >= HUD_LIFE_DIGIT)
            && element->asset != HUD_COIN && (gHudLeave & HUD_LEAVE_SLIDE)) {
            element->y -= slide;
        }
        element->x -= gHudOffsetX + gHudBounceX;
    }
    *dlist = gHudDlist;
    *mtx = gHudMtx;
    *vertices = gHudVertices;
}

/* @implements 0x800AAFD0 us hudDrawModel
   WHAT IT DOES: draws a model's batches
   HOW: hidden ones are left out; the next batch's starts say how much each has
   WAITS: no
   entry: the model; exit: gHudDlist is moved on */
void hudDrawModel(ObjectModel *model) {
    s32 i;
    s32 vertexCount;
    s32 triangleCount;
    s32 vertexStart;
    s32 triangleStart;
    TriangleBatch *batch;
    Vertex *vertices;
    s32 textured;
    Triangle *triangles;
    Texture *texture;
    u32 flags;

    for (i = 0; i < model->numberOfBatches; i++) {
        batch = &BATCHES(model)[i];
        flags = batch->flags;
        if (!(flags & BATCH_HIDDEN)) {
            vertexStart = batch[0].vertexStart;
            triangleStart = batch[0].triangleStart;
            vertexCount = batch[1].vertexStart - vertexStart;
            triangleCount = batch[1].triangleStart - triangleStart;
            vertices = &model->vertices[vertexStart];
            triangles = &model->triangles[triangleStart];
            textured = 1;
            if (batch->textureIndex == NO_TEXTURE) {
                texture = NULL;
            } else {
                texture = ((ModelTexture *) model->textures)[batch->textureIndex].texture;
            }
            textureSet(&gHudDlist, texture, flags & ~2);
            gSPVertices(gHudDlist++, OS_K0_TO_PHYSICAL(vertices), vertexCount);
            if (texture == NULL) {
                textured = 0;
            }
            gSPTriangles(gHudDlist++, OS_K0_TO_PHYSICAL(triangles), triangleCount, textured);
        }
    }
}

/* @implements 0x800AB194 us hudHide
   WHAT IT DOES: lets the displays go this frame; they come back when it is not called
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
