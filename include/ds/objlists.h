/* objlists.h: the hardware objects of both screens: their palettes, the lists of the frame, and the pictures to be sent. */
#ifndef DS_OBJLISTS_H
#define DS_OBJLISTS_H
#include "ds.h"

extern "C" {
void objPalettesInit(void);
s32 objPaletteTake(s32 file, BOOL big);
s32 objPaletteTakeSub(s32 file, BOOL big);
void objPaletteFree(s32 slot);
void objPaletteFreeSub(s32 slot);
s32 objPaletteFile(s32 slot);
s32 objPaletteFileSub(s32 slot);
void objPut(u32 place, u16 picture);
void objPutSub(u32 place, u16 picture);
void objRepeat(u32 **objs, s32 count, s32 dx, s32 dy);
void objRepeatSub(u32 **objs, s32 count, s32 dx, s32 dy);
void objSetPriority(s32 priority);
s32 objGetPriority(void);
void objUseLists(s32 which);
BOOL objSharedScreens(void);
s32 objPutMatrix(fx32 a, fx32 b, fx32 c, fx32 d);
s32 objPutMatrixSub(fx32 a, fx32 b, fx32 c, fx32 d);
void objSendImage(const void *src, s32 place, s32 size, BOOL packed);
void objSendImageSub(const void *src, s32 place, s32 size, BOOL packed);
void objSetMapping(BOOL shared);
void objSetMappingSub(BOOL shared);

/* the lists being filled, and how many bytes a step of the picture's number is: 1 << 5 to 1 << 8 */
extern u32 *objListMain, *objListSub;
extern u32 *objListMainAt, *objListSubAt;
extern u8 objTileShiftMain, objTileShiftSub;
extern u8 spritesAllFresh;                                           /* every sprite makes its objects anew in this frame */
}
#endif
