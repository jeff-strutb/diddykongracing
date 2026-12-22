/* menuassets.c: the pictures of the menus: textures, sprites, objects and models, loaded and freed by
 * their numbers, and the sprites and models drawn at a place of their own.
 */
#include "menuscreens.h"
#include "objectparts.h"
#include "testprint.h"

/* the kind of a picture, in the top bits of its entry in the list */
#define PICTURE_KIND 0xC000
#define PICTURE_TEXTURE 0xC000
#define PICTURE_SPRITE 0x8000
#define PICTURE_OBJECT 0x4000           /* without either: a model */
#define PICTURE_NUMBER 0x3FFF

#define PICTURE_LIST 18                 /* the ROM's file with the list */
#define MENU_SPRITES_SIZE 576
#define MENU_SPRITES_COLOUR 0xFF0000FF

extern s16 *gPictureList;               /* the kind and number of each picture, -1 at the end */
extern s16 gPictureCount;
extern s16 gPicturesLoaded;
extern u8 gPictureLoaded[];             /* for each picture */
extern MenuSprite gMenuSpritesStart[];  /* gMenuSprites as a screen gets them */
/* gMenuTextures as numbers: a picture may be of any of the four kinds */
#define PICTURES ((s32 *) gMenuTextures)

extern s32 gMenuObjectsKeepFrame;                  /* the menus' objects keep their own frame */
extern s32 gMenuSpriteDrawFlags;                  /* how sprites are drawn */

/* @implements 0x8009C4A8 us menuTexturesFree
   WHAT IT DOES: frees the pictures of a list
   HOW: one by one
   WAITS: no
   entry: their numbers, -1 at the end; exit: nothing */
void menuTexturesFree(s16 *textures) {
    s32 i;

    i = 0;
    while (textures[i] != -1) {
        menuTextureFree(textures[i++]);
    }
}

/* @implements 0x8009C508 us menuTextureFree
   WHAT IT DOES: frees a picture, and with the last one the list and the sprites
   HOW: by its kind; a texture is freed at once, not some frames later
   WAITS: no
   entry: its number; exit: gMenuTextures */
void menuTextureFree(s32 texture) {
    if (gPictureLoaded[texture]) {
        if (PICTURES[texture]) {
            if ((gPictureList[texture] & PICTURE_KIND) == PICTURE_TEXTURE && PICTURES[texture]) {
                memSetFreeDelay(0);
                textureFree(gMenuTextures[texture]);
                memSetFreeDelay(2);
            } else if (gPictureList[texture] & PICTURE_SPRITE) {
                spriteFree((Sprite *) PICTURES[texture]);
            } else if (gPictureList[texture] & PICTURE_OBJECT) {
                objectFree((Object *) PICTURES[texture]);
            } else {
                modelFreeInstance((ModelInstance *) PICTURES[texture]);
            }
        }
        gMenuTextures[texture] = NULL;
        gPictureLoaded[texture] = 0;
        gPicturesLoaded--;
        objectsFlushFreed();
    }
    if (gPicturesLoaded == 0) {
        if (gMenuSprites != NULL) {
            memFree(gMenuSprites);
            gMenuSprites = NULL;
        }
        if (gPictureList != NULL) {
            memFree(gPictureList);
            gPictureList = NULL;
            gPictureCount = 0;
        }
    }
}

/* @implements 0x8009C674 us menuTexturesLoad
   WHAT IT DOES: loads the pictures of a list
   HOW: one by one
   WAITS: for the ROM
   entry: their numbers, -1 at the end; exit: nothing */
void menuTexturesLoad(s16 *textures) {
    s32 i;

    i = 0;
    while (textures[i] != -1) {
        menuTextureLoad(textures[i++]);
    }
}

/* @implements 0x8009C6D4 us menuTextureLoad
   WHAT IT DOES: loads a picture if it is not there, before the first one the list of them
   HOW: by its kind; an object is made from an entry at (0, 0, 0)
   WAITS: for the ROM
   entry: its number; exit: gMenuTextures */
void menuTextureLoad(s32 texture) {
    s32 i;
    ObjectEntry entry;

    if (gPictureList == NULL) {
        gPictureList = romLoadFile(PICTURE_LIST);
        gPictureCount = 0;
        while (gPictureList[gPictureCount] != -1) {
            gPictureCount++;
        }
        gPicturesLoaded = 0;
        for (i = 0; i < gPictureCount; i++) {
            gPictureLoaded[i] = 0;
        }
    }
    if (texture < 0 || texture >= gPictureCount) {
        testPrint("loadFrontEndItem() - Item no %d out of range 0-%d\n", texture, gPictureCount);
    }
    if (!gPictureLoaded[texture]) {
        if ((gPictureList[texture] & PICTURE_KIND) == PICTURE_TEXTURE) {
            gMenuTextures[texture] = textureLoad(gPictureList[texture] & PICTURE_NUMBER);
        } else if (gPictureList[texture] & PICTURE_SPRITE) {
            gMenuTextures[texture] = (Texture *) spriteLoad(gPictureList[texture] & PICTURE_NUMBER, 0);
        } else if (gPictureList[texture] & PICTURE_OBJECT) {
            entry.objectId = gPictureList[texture] & PICTURE_NUMBER;
            entry.size = sizeof(ObjectEntry);
            entry.x = 0;
            entry.y = 0;
            entry.z = 0;
            gMenuTextures[texture] = (Texture *) objectSpawn(&entry, 0);
        } else {
            gMenuTextures[texture] = (Texture *) modelNew(gPictureList[texture] & PICTURE_NUMBER, 0);
        }
        gPictureLoaded[texture] = 1;
        gPicturesLoaded++;
    }
}

/* @implements 0x8009C8A4 us menuSpritesLoad
   WHAT IT DOES: puts the sprites of a list in their first places
   HOW: one by one
   WAITS: no
   entry: their numbers, -1 at the end; exit: gMenuSprites */
void menuSpritesLoad(s16 *sprites) {
    s32 i;

    i = 0;
    while (sprites[i] != -1) {
        menuSpriteReset(sprites[i++]);
    }
}

/* @implements 0x8009C904 us menuSpriteReset
   WHAT IT DOES: puts a sprite in its first place
   HOW: copied from the table, with three random numbers
   WAITS: no
   entry: its number; exit: gMenuSprites, made when there are none */
void menuSpriteReset(s32 sprite) {
    if (gMenuSprites == NULL) {
        gMenuSprites = memAllocSafe(MENU_SPRITES_SIZE, MENU_SPRITES_COLOUR);
    }
    gMenuSprites[sprite].trans.yaw = gMenuSpritesStart[sprite].trans.yaw;
    gMenuSprites[sprite].trans.pitch = gMenuSpritesStart[sprite].trans.pitch;
    gMenuSprites[sprite].trans.roll = gMenuSpritesStart[sprite].trans.roll;
    gMenuSprites[sprite].trans.flags = gMenuSpritesStart[sprite].trans.flags;
    gMenuSprites[sprite].trans.x = gMenuSpritesStart[sprite].trans.x;
    gMenuSprites[sprite].trans.y = gMenuSpritesStart[sprite].trans.y;
    gMenuSprites[sprite].trans.z = gMenuSpritesStart[sprite].trans.z;
    gMenuSprites[sprite].trans.scale = gMenuSpritesStart[sprite].trans.scale;
    gMenuSprites[sprite].frame = gMenuSpritesStart[sprite].frame;
    gMenuSprites[sprite].random1 = randomRange(0, 0xFFFF);
    gMenuSprites[sprite].random2 = randomRange(0, 0xFFFF);
    gMenuSprites[sprite].random3 = randomRange(0, 0xFFFF);
    gMenuSprites[sprite].animFrame = gMenuSpritesStart[sprite].animFrame;
}

/* @implements 0x8009CA58 us menuAssetsNothing (unreached)
   WHAT IT DOES: nothing
   HOW: an empty function
   WAITS: no
   entry: nothing; exit: nothing */
void menuAssetsNothing(void) {
}

/* @implements 0x8009CA60 us menuSpriteDraw
   WHAT IT DOES: draws a sprite, an object or a model at its place
   HOW: by the kind of its picture; a texture is not drawn; gMenuSpriteR, G, B and
        gMenuSpriteOpacity are its colour
   WAITS: no
   entry: its number; exit: gMenuDlist, gMenuMtx, gMenuVertices */
void menuSpriteDraw(s32 sprite) {
    Object *object;
    Sprite *image;
    ModelInstance *model;
    MenuSprite *place;

    if (gMenuTextures[gMenuSprites[sprite].trans.flags]) {
        if ((gPictureList[gMenuSprites[sprite].trans.flags] & PICTURE_KIND) == PICTURE_TEXTURE) {
            return;
        }
        if (gPictureList[gMenuSprites[sprite].trans.flags] & PICTURE_OBJECT) {
                place = &gMenuSprites[sprite];
                object = (Object *) gMenuTextures[gMenuSprites[sprite].trans.flags];
                object->trans.yaw = place->trans.yaw;
                object->trans.pitch = place->trans.pitch;
                object->trans.roll = place->trans.roll;
                object->trans.x = place->trans.x;
                object->trans.y = place->trans.y;
                object->trans.z = place->trans.z;
                object->trans.scale = place->trans.scale;
                if (gMenuObjectsKeepFrame == 0) {
                    object->animFrame = place->animFrame;
                    object->modelIndex = place->frame;
                }
                object->opacity = gMenuSpriteOpacity;
                objectDraw(&gMenuDlist, &gMenuMtx, &gMenuVertices, object);
            } else if (gPictureList[gMenuSprites[sprite].trans.flags] & PICTURE_SPRITE) {
                image = (Sprite *) gMenuTextures[gMenuSprites[sprite].trans.flags];
                gDPSetPrimColor(gMenuDlist++, 0, 0, gMenuSpriteR, gMenuSpriteG, gMenuSpriteB, gMenuSpriteOpacity);
                gDPSetEnvColor(gMenuDlist++, 255, 255, 255, 0);
                spriteDrawFlat(&gMenuDlist, &gMenuMtx, &gMenuVertices, &gMenuSprites[sprite].trans, image, gMenuSpriteDrawFlags);
                gDPSetPrimColor(gMenuDlist++, 0, 0, 255, 255, 255, 255);
            } else {
                if (gMenuSpriteOpacity < 255) {
                    gDPSetPrimColor(gMenuDlist++, 0, 0, 255, 255, 255, gMenuSpriteOpacity);
                } else {
                    gDPSetPrimColor(gMenuDlist++, 0, 0, 255, 255, 255, 255);
                }
                gDPSetEnvColor(gMenuDlist++, 255, 255, 255, 0);
                matrixPush(&gMenuDlist, &gMenuMtx, &gMenuSprites[sprite].trans, gMenuModelStretch, 0.0f);
                model = (ModelInstance *) gMenuTextures[gMenuSprites[sprite].trans.flags];
                menuModelDraw(model->model);
                matrixPop(&gMenuDlist);
                if (gMenuSpriteOpacity < 255) {
                    gDPSetPrimColor(gMenuDlist++, 0, 0, 255, 255, 255, 255);
                }
            }
    }
}

/* @implements 0x8009CD7C us menuModelDraw
   WHAT IT DOES: draws the triangles of a model
   HOW: batch by batch, each with its texture; hidden ones are left out
   BUG: a batch without a texture has 255 as its number, but it is compared with -1
   WAITS: no
   entry: the model; exit: gMenuDlist */
void menuModelDraw(ObjectModel *model) {
    s32 i;
    s32 vertexCount;
    s32 triangleCount;
    s32 textured;
    s32 flags;
    s32 frame;
    s32 textureIndex;
    Texture *texture;
    TriangleBatch *batch;
    Vertex *vertices;
    Triangle *triangles;

    flags = 9;
    if (gMenuSpriteOpacity != 255) {
        flags = 13;
    }
    for (i = 0; i < model->numberOfBatches; i++) {
        batch = &((TriangleBatch *) model->batches)[i];
        if (!(batch->flags & BATCH_HIDDEN)) {
            vertexCount = batch[1].vertexStart - batch[0].vertexStart;
            triangleCount = batch[1].triangleStart - batch[0].triangleStart;
            vertices = &model->vertices[batch->vertexStart];
            triangles = &model->triangles[batch->triangleStart];
            textureIndex = batch->textureIndex;
            if (textureIndex == -1) {
                texture = NULL;
                textured = 0;
                frame = 0;
            } else {
                texture = ((ModelTexture *) model->textures)[textureIndex].texture;
                textured = 1;
                frame = batch->frame << 14;
            }
            textureSetFrame(&gMenuDlist, texture, flags, frame);
            gSPVertices(gMenuDlist++, OS_K0_TO_PHYSICAL(vertices), vertexCount);
            gSPTriangles(gMenuDlist++, OS_K0_TO_PHYSICAL(triangles), triangleCount, textured);
        }
    }
}
