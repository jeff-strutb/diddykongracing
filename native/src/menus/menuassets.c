/* menuassets.c: the pictures of the menus: textures, sprites, objects and models, loaded and freed by
 * their numbers, and the sprites and models drawn at a place of their own.
 */
#include "menuscreens.h"
#include "model.h"
#include "objectmap.h"
#include "objectparts.h"
#include "testprint.h"

/* the kind of a picture, in the top bits of its entry in the list */
#define PICTURE_KIND 0xC000
#define PICTURE_TEXTURE 0xC000
#define PICTURE_SPRITE 0x8000
#define PICTURE_OBJECT 0x4000           /* without either: a model */
#define PICTURE_NUMBER 0x3FFF

#define MENU_SPRITES 18                 /* in gMenuSpritesStart and gMenuSprites */
#define MENU_SPRITES_COLOUR 0xFF0000FF

/* the kind and number of each picture, from the pack; NULL while no picture is loaded */
static const PictureList *gPictureList;
extern s16 gPicturesLoaded;
extern u8 gPictureLoaded[MENU_TEXTURES];   /* for each picture */
extern MenuSprite gMenuSpritesStart[];  /* gMenuSprites as a screen gets them */

/* A picture may be of any of the four kinds: gMenuTextures holds a Texture, a Sprite, an Object or a
 * ModelInstance, as its entry in the list says */
#define PICTURE_ENTRY(n) ((u16) gPictureList->pictures[n])

/* What an object that is a picture is made from: at (0, 0, 0), all the fields of its kind 0 */
static struct {
    ObjectEntry common;
    u8 fields[MAP_ENTRY_SIZE];
} gPictureObject;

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
    rosterWithDiddy(texture, menuTextureFree);
    if (gPictureLoaded[texture]) {
        if (gMenuTextures[texture] != NULL) {
            if ((PICTURE_ENTRY(texture) & PICTURE_KIND) == PICTURE_TEXTURE) {
                memSetFreeDelay(0);
                textureFree(gMenuTextures[texture]);
                memSetFreeDelay(2);
            } else if (PICTURE_ENTRY(texture) & PICTURE_SPRITE) {
                spriteFree((Sprite *) gMenuTextures[texture]);
            } else if (PICTURE_ENTRY(texture) & PICTURE_OBJECT) {
                objectFree((Object *) gMenuTextures[texture]);
            } else {
                modelFreeInstance((ModelInstance *) gMenuTextures[texture]);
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
        gPictureList = NULL;
    }
}

/* @implements 0x8009C674 us menuTexturesLoad
   WHAT IT DOES: loads the pictures of a list
   HOW: one by one
   WAITS: no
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
   WAITS: no
   entry: its number; exit: gMenuTextures */
void menuTextureLoad(s32 texture) {
    s32 i;

    rosterWithDiddy(texture, menuTextureLoad);
    if (gPictureList == NULL) {
        gPictureList = packFile(PACK_PICTURE_LIST, 0);
        gPicturesLoaded = 0;
        for (i = 0; i < gPictureList->count; i++) {
            gPictureLoaded[i] = 0;
        }
    }
    if (texture < 0 || texture >= gPictureList->count) {
        testPrint("loadFrontEndItem() - Item no %d out of range 0-%d\n", texture, gPictureList->count);
    }
    if (!gPictureLoaded[texture]) {
        if ((PICTURE_ENTRY(texture) & PICTURE_KIND) == PICTURE_TEXTURE) {
            gMenuTextures[texture] = textureLoad(PICTURE_ENTRY(texture) & PICTURE_NUMBER);
        } else if (PICTURE_ENTRY(texture) & PICTURE_SPRITE) {
            gMenuTextures[texture] = (Texture *) spriteLoad(PICTURE_ENTRY(texture) & PICTURE_NUMBER, 0);
        } else if (PICTURE_ENTRY(texture) & PICTURE_OBJECT) {
            gPictureObject.common.objectId = PICTURE_ENTRY(texture) & PICTURE_NUMBER;
            gPictureObject.common.size = sizeof(ObjectEntry);
            gMenuTextures[texture] = (Texture *) objectSpawn(&gPictureObject.common, 0);
        } else {
            gMenuTextures[texture] = (Texture *) modelNew(PICTURE_ENTRY(texture) & PICTURE_NUMBER, 0);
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
        gMenuSprites = memAllocSafe(MENU_SPRITES * sizeof(MenuSprite), MENU_SPRITES_COLOUR);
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
   HOW: by the kind of its picture; a texture is not drawn. gMenuSpriteR, G, B and
        gMenuSpriteOpacity are its colour. The caller says whose drawing it is (menuKey)
   WAITS: no
   entry: its number; exit: gMenuDlist, gMenuMtx, gMenuVertices */
void menuSpriteDraw(s32 sprite) {
    Object *object;
    Sprite *image;
    ModelInstance *model;
    MenuSprite *place;

    place = &gMenuSprites[sprite];
    if (gMenuTextures[place->trans.flags] == NULL) {
        return;
    }
    if ((PICTURE_ENTRY(place->trans.flags) & PICTURE_KIND) == PICTURE_TEXTURE) {
        return;
    }
    if (PICTURE_ENTRY(place->trans.flags) & PICTURE_OBJECT) {
        object = (Object *) gMenuTextures[place->trans.flags];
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
    } else if (PICTURE_ENTRY(place->trans.flags) & PICTURE_SPRITE) {
        image = (Sprite *) gMenuTextures[place->trans.flags];
        gDPSetPrimColor(gMenuDlist++, 0, 0, gMenuSpriteR, gMenuSpriteG, gMenuSpriteB, gMenuSpriteOpacity);
        gDPSetEnvColor(gMenuDlist++, 255, 255, 255, 0);
        spriteDrawFlat(&gMenuDlist, &gMenuMtx, &gMenuVertices, &place->trans, place->frame, image, gMenuSpriteDrawFlags);
        gDPSetPrimColor(gMenuDlist++, 0, 0, 255, 255, 255, 255);
    } else {
        if (gMenuSpriteOpacity < 255) {
            gDPSetPrimColor(gMenuDlist++, 0, 0, 255, 255, 255, gMenuSpriteOpacity);
        } else {
            gDPSetPrimColor(gMenuDlist++, 0, 0, 255, 255, 255, 255);
        }
        gDPSetEnvColor(gMenuDlist++, 255, 255, 255, 0);
        matrixPush(&gMenuDlist, &gMenuMtx, &place->trans, gMenuModelStretch, 0.0f);
        model = (ModelInstance *) gMenuTextures[place->trans.flags];
        menuModelDraw(model->model);
        matrixPop(&gMenuDlist);
        if (gMenuSpriteOpacity < 255) {
            gDPSetPrimColor(gMenuDlist++, 0, 0, 255, 255, 255, 255);
        }
    }
}

/* @implements 0x8009CD7C us menuModelDraw
   WHAT IT DOES: draws the triangles of a model
   HOW: batch by batch, each with its texture; hidden ones are left out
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
        batch = &model->batches[i];
        if (!(batch->flags & BATCH_HIDDEN)) {
            vertexCount = batch[1].vertexStart - batch[0].vertexStart;
            triangleCount = batch[1].triangleStart - batch[0].triangleStart;
            vertices = &model->vertices[batch->vertexStart];
            triangles = &model->triangles[batch->triangleStart];
            textureIndex = batch->textureIndex;
            if (textureIndex == BATCH_NO_TEXTURE) {
                texture = NULL;
                textured = 0;
                frame = 0;
            } else {
                texture = model->textures[textureIndex].texture;
                textured = 1;
                frame = batch->frame << 14;
            }
            textureSetFrame(&gMenuDlist, texture, flags, frame);
            gSPVertices(gMenuDlist++, vertices, vertexCount);
            gSPTriangles(gMenuDlist++, triangles, triangleCount, textured);
        }
    }
}
