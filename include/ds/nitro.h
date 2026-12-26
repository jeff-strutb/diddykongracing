/* nitro.h: the library functions, registers and structures the game uses, grouped by library.
   Every name here has a row in config/ds/symbols.d/library.csv. */
#ifndef NITRO_H
#define NITRO_H
#include "ds.h"

#ifdef __cplusplus
extern "C" {
#endif


/* ---- the compiler's runtime ----
   Arithmetic (_ll_mul, _s32_div_f, _fmul, ...) is called by the compiler for the operators: write a * b, a / b.
   s64 a / b, a % b, shifts and all float and double operators likewise. These are the ones a source writes out: */
typedef void *(*NitroCtor)(void *self);         /* constructors return self */
typedef void *(*NitroDtor)(void *self);
typedef struct NitroDtorLink { struct NitroDtorLink *next; NitroDtor dtor; void *object; } NitroDtorLink;
/* a global or a static local with a destructor; link is three words of its own in the bss */
void __register_global_object(void *object, NitroDtor dtor, NitroDtorLink *link);
/* new T[count]; padding 8 keeps the size and the count in front of the array */
void *__cxa_vec_new(u32 count, u32 size, u32 padding, NitroCtor ctor, NitroDtor dtor);
void *__cxa_vec_newinit(void *block, u32 count, u32 size, u32 padding, NitroCtor ctor, NitroDtor dtor);
void __cxa_vec_ctor(void *array, u32 count, u32 size, NitroCtor ctor, NitroDtor dtor);
void __cxa_vec_cleanup(void *array, u32 count, u32 size, NitroDtor dtor);
void __cxa_vec_delete(void *array, u32 size, u32 padding, NitroDtor dtor);      /* delete[] */
int snprintf(char *s, u32 n, const char *format, ...);

int vsnprintf(char *s, u32 n, const char *format, void *args);

/* ---- FX: fixed point, divider and root unit ---- */
typedef s64 fx64;
typedef s64 fx64c;                              /* 32.32 */
typedef u16 GXRgb;                              /* 5 bits each: red lowest */
#define FX32_MAX ((fx32) 0x7FFFFFFF)
#define FX32_MIN ((fx32) 0x80000000)
#define FX16_ONE ((fx16) 0x1000)
#define FX32_CONST(x) ((fx32) (((x) >= 0) ? ((x) * 4096 + 0.5) : ((x) * 4096 - 0.5)))
#define FX16_CONST(x) ((fx16) (((x) >= 0) ? ((x) * 4096 + 0.5) : ((x) * 4096 - 0.5)))
#define FX_Whole(x) ((x) >> 12)
#define GX_RGB(r, g, b) ((GXRgb) ((r) | (g) << 5 | (b) << 10))
extern const fx16 FX_SinCosTable_[4096 * 2];    /* sine, cosine, sine, ...; 4096 pairs to a turn */
#define FX_SinIdx(idx) (FX_SinCosTable_[((u16) (idx) >> 4) * 2])        /* idx: 65536 to a turn */
#define FX_CosIdx(idx) (FX_SinCosTable_[((u16) (idx) >> 4) * 2 + 1])
void FX_Init(void);
fx32 FX_MulFunc(fx32 a, fx32 b);                /* rounded; FX_MUL in ds.h is the inline form */
fx32 FX_Mul32x64c(fx32 a, fx64c b);
fx32 FX_Div(fx32 a, fx32 b);
fx64c FX_DivFx64c(fx32 a, fx32 b);
fx32 FX_Inv(fx32 a);
fx32 FX_Sqrt(fx32 a);
void FX_DivAsync(fx32 a, fx32 b);
void FX_InvAsync(fx32 a);
void FX_SqrtAsync(fx32 a);
fx32 FX_GetDivResult(void);
fx64c FX_GetDivResultFx64c(void);
fx32 FX_GetSqrtResult(void);
s32 FX_ModS32(s32 a, s32 b);
fx16 FX_Atan2(fx32 y, fx32 x);                  /* radians, 4.12 */
u16 FX_Atan2Idx(fx32 y, fx32 x);                /* 65536 to a turn */

/* ---- MATH ---- */
u32 MATH_CountLeadingZerosFunc(u32 x);
u8 MATH_CountPopulation(u32 x);
int libLowestBitIndex(int bitmap);              /* described name; belongs to MB */
/* The random generators as the game has them inline: one step, then the upper half, or that half scaled to 0 .. max-1.
   The game's states: gRandom (Random of ds.h) and gRandom16 (Random16). */
typedef struct { u32 x, mul, add; } Random16;
static inline u32 MATH_Rand32(Random *r, u32 max) {
    u32 x;
    r->x = (s64) r->mul * (s64) r->x + r->add;  /* the signed product calls _ll_mul as the ROM does */
    x = (u32) (r->x >> 32);
    if (max)
        x = (u32) ((s64) x * max >> 32);
    return x;
}
static inline u16 MATH_Rand16(Random16 *r, u16 max) {
    r->x = r->mul * r->x + r->add;
    if (max == 0)
        return (u16) (r->x >> 16);
    return (u16) (((r->x >> 16) * max) >> 16);
}

/* ---- VEC ---- */
void VEC_Add(const Vec *a, const Vec *b, Vec *ab);
void VEC_Subtract(const Vec *a, const Vec *b, Vec *ab);
void VEC_Fx16Add(const Vec16 *a, const Vec16 *b, Vec16 *ab);
fx32 VEC_DotProduct(const Vec *a, const Vec *b);
void VEC_CrossProduct(const Vec *a, const Vec *b, Vec *axb);
fx32 VEC_Mag(const Vec *v);
fx32 VEC_Distance(const Vec *a, const Vec *b);
void VEC_Normalize(const Vec *src, Vec *dst);
void VEC_Fx16Normalize(const Vec16 *src, Vec16 *dst);
void VEC_MultAdd(fx32 a, const Vec *v1, const Vec *v2, Vec *dst);       /* dst = v1 * a + v2 */

/* ---- MTX ---- */
void MTX_Identity43_(Mtx43 *m);
void MTX_Identity44_(Mtx44 *m);
void MTX_Copy43To44_(const Mtx43 *src, Mtx44 *dst);
void MTX_RotX33_(Mtx33 *m, fx32 sinVal, fx32 cosVal);
void MTX_RotY33_(Mtx33 *m, fx32 sinVal, fx32 cosVal);
void MTX_RotZ33_(Mtx33 *m, fx32 sinVal, fx32 cosVal);
void MTX_RotX43_(Mtx43 *m, fx32 sinVal, fx32 cosVal);
void MTX_RotY43_(Mtx43 *m, fx32 sinVal, fx32 cosVal);
void MTX_RotZ43_(Mtx43 *m, fx32 sinVal, fx32 cosVal);
void MTX_RotAxis33(Mtx33 *m, const Vec *axis, fx32 sinVal, fx32 cosVal);
void MTX_Scale43_(Mtx43 *m, fx32 x, fx32 y, fx32 z);
void MTX_ScaleApply33(const Mtx33 *src, Mtx33 *dst, fx32 x, fx32 y, fx32 z);
void MTX_ScaleApply43(const Mtx43 *src, Mtx43 *dst, fx32 x, fx32 y, fx32 z);
void MTX_TransApply43(const Mtx43 *src, Mtx43 *dst, fx32 x, fx32 y, fx32 z);
void MTX_MultVec33(const Vec *v, const Mtx33 *m, Vec *dst);
void MTX_MultVec43(const Vec *v, const Mtx43 *m, Vec *dst);
void MTX_Concat43(const Mtx43 *a, const Mtx43 *b, Mtx43 *ab);
int MTX_Inverse43(const Mtx43 *src, Mtx43 *dst);                        /* -1: singular */

/* ---- OS and SVC: threads, interrupts, caches, arenas ---- */
typedef int OSIntrMode;
typedef struct OSThread OSThread;
typedef struct OSMutex OSMutex;
typedef struct { OSThread *head, *tail; } OSThreadQueue;
typedef struct {
    u32 cpsr, r[13], sp, lr, pc_plus4, sp_svc;
    u64 div_numer, div_denom, sqrt;
    u16 div_mode, sqrt_mode;
} __attribute__((packed)) OSContext;            /* 0x64 */
struct OSThread {
    OSContext context;
    /* 64 */ int state;                         /* 0 waiting, 1 ready, 2 terminated */
    /* 68 */ OSThread *next;
    /* 6C */ u32 id;
    /* 70 */ u32 priority;                      /* 0 highest, 31 lowest */
    /* 74 */ void *profiler;
    /* 78 */ OSThreadQueue *queue;
    /* 7C */ OSThread *link_prev, *link_next;
    /* 84 */ OSMutex *mutex;
    /* 88 */ OSMutex *mutex_head, *mutex_tail;
    /* 90 */ u32 stackTop, stackBottom, stackWarningOffset;
    /* 9C */ OSThreadQueue joinQueue;
    /* A4 */ void *specific[3];
    /* B0 */ void *alarmForSleep;
    /* B4 */ void (*destructor)(void *arg);
    /* B8 */ void *userParameter;
    /* BC */ int systemErrno;
};                                              /* 0xC0 */
struct OSMutex { OSThreadQueue queue; OSThread *thread; s32 count; OSMutex *next, *prev; };     /* 0x18 */
typedef struct { u32 f0; OSThread *current; } OSThreadInfo;     /* only the start is laid out */
extern OSThreadInfo OSi_ThreadInfo;
#define OS_GetCurrentThread() (OSi_ThreadInfo.current)
void OS_Init(void);
void SVC_WaitByLoop(s32 count);
void OS_SpinWait(u32 cycles);
void OS_Terminate(void);
OSIntrMode OS_EnableInterrupts(void);
OSIntrMode OS_DisableInterrupts(void);
OSIntrMode OS_RestoreInterrupts(OSIntrMode state);
void OS_SetIrqFunction(u32 mask, void (*function)(void));
u32 OS_EnableIrqMask(u32 mask);                 /* these return the old mask */
u32 OS_DisableIrqMask(u32 mask);
void OS_WaitVBlankIntr(void);
void OS_InitTick(void);
void OS_InitAlarm(void);
void OS_EndAlarm(void);
int OS_SPrintf(char *dst, const char *format, ...);
int OS_VSPrintf(char *dst, const char *format, void *args);
s32 OS_GetLockID(void);                         /* -3 when none is left */
void OS_ReleaseLockID(u16 lockID);
void OS_InitThread(void);
void OS_CreateThread(OSThread *thread, void (*function)(void *arg), void *arg, void *stackTop, u32 stackSize, u32 priority);  /* stackTop: the high end */
void OS_KillThread(OSThread *thread, void *arg);
BOOL OS_IsThreadTerminated(const OSThread *thread);
void OS_SleepThread(OSThreadQueue *queue);
void OS_WakeupThread(OSThreadQueue *queue);
void OS_WakeupThreadDirect(OSThread *thread);
void OS_RescheduleThread(void);
void OS_YieldThread(void);
u32 OS_GetThreadPriority(const OSThread *thread);
void OS_InitMutex(OSMutex *mutex);
void OS_LockMutex(OSMutex *mutex);
void OS_UnlockMutex(OSMutex *mutex);
u32 DC_Enable(void);
u32 IC_Enable(void);
void DC_StoreAll(void);
void DC_InvalidateRange(void *start, u32 size);
void DC_StoreRange(const void *start, u32 size);
void DC_FlushRange(const void *start, u32 size);
void DC_WaitWriteBufferEmpty(void);
void OS_EnableITCM(void);
void OS_EnableDTCM(void);
void *OS_GetArenaHi(int arena);                 /* arena 0: main memory */
void *OS_GetArenaLo(int arena);
void OS_SetArenaLo(int arena, void *lo);
void *OS_AllocFromArenaLo(int arena, u32 size, u32 align);
void *OS_InitAlloc(int arena, void *start, void *end, int maxHeaps);
void OS_InitReset(void);
void OS_ResetSystem(u32 parameter);
void OS_GetMacAddress(u8 *address);
typedef struct {
    u8 language, favoriteColor, birthMonth, birthDay;
    /* 04 */ u16 nickName[10];
    /* 18 */ u16 nickNameLength;
    /* 1A */ u16 comment[26];
    /* 4E */ u16 commentLength;
} OSOwnerInfo;                                  /* 0x50 */
void OS_GetOwnerInfo(OSOwnerInfo *info);

/* ---- MI and SVC: memory, DMA, unpacking ---- */
typedef void (*MIDmaCallback)(void *arg);
void SVC_CpuSet(const void *src, void *dst, u32 control);
void SVC_UncompressRL8(const void *src, void *dst);
void SVC_UncompressLZ8(const void *src, void *dst);
void MIi_CpuCopy16(const void *src, void *dst, u32 size);
void MIi_CpuCopy32(const void *src, void *dst, u32 size);
void MIi_CpuCopyFast(const void *src, void *dst, u32 size);
void MIi_CpuClear16(u16 data, void *dst, u32 size);
void MIi_CpuClear32(u32 data, void *dst, u32 size);
void MIi_CpuClearFast(u32 data, void *dst, u32 size);
#define MI_CpuCopy16(src, dst, size) MIi_CpuCopy16(src, dst, size)
#define MI_CpuCopy32(src, dst, size) MIi_CpuCopy32(src, dst, size)
#define MI_CpuCopyFast(src, dst, size) MIi_CpuCopyFast(src, dst, size)
#define MI_CpuFill16(dst, data, size) MIi_CpuClear16(data, dst, size)
#define MI_CpuFill32(dst, data, size) MIi_CpuClear32(data, dst, size)
#define MI_CpuFillFast(dst, data, size) MIi_CpuClearFast(data, dst, size)
#define MI_CpuClear16(dst, size) MIi_CpuClear16(0, dst, size)
#define MI_CpuClear32(dst, size) MIi_CpuClear32(0, dst, size)
#define MI_CpuClearFast(dst, size) MIi_CpuClearFast(0, dst, size)
#define MI_CpuClear8(dst, size) MI_CpuFill8(dst, 0, size)
void MI_CpuFill8(void *dst, u8 data, u32 size);
void MI_CpuCopy8(const void *src, void *dst, u32 size);
void MI_Copy32B(const void *src, void *dst);
void MI_Copy36B(const void *src, void *dst);
void MI_UncompressLZ8(const void *src, void *dst);
void MI_UncompressHuffman(const void *src, void *dst);
void MI_UncompressRL8(const void *src, void *dst);
void MI_DmaFill32(u32 dmaNo, void *dst, u32 data, u32 size);
void MI_DmaCopy32(u32 dmaNo, const void *src, void *dst, u32 size);
void MI_DmaCopy16(u32 dmaNo, const void *src, void *dst, u32 size);
void MI_DmaCopy32Async(u32 dmaNo, const void *src, void *dst, u32 size, MIDmaCallback callback, void *arg);
void MI_WaitDma(u32 dmaNo);
void MI_StopDma(u32 dmaNo);
void MI_SendGXCommand(u32 dmaNo, const void *src, u32 size);
void MI_SendGXCommandAsync(u32 dmaNo, const void *src, u32 size, MIDmaCallback callback, void *arg);

/* ---- registers and shared memory ---- */
#define REG16(a) (*(volatile u16 *) (a))
#define REG32(a) (*(volatile u32 *) (a))
#define REG64(a) (*(volatile u64 *) (a))
#define reg_GX_DISPCNT REG32(0x04000000)
#define reg_GX_DISPSTAT REG16(0x04000004)
#define reg_GX_VCOUNT REG16(0x04000006)
#define reg_G2_BG0CNT REG16(0x04000008)
#define reg_G2_BG1CNT REG16(0x0400000A)
#define reg_G2_BG2CNT REG16(0x0400000C)
#define reg_G2_BG3CNT REG16(0x0400000E)
#define reg_G2_BG0OFS REG32(0x04000010)         /* x in the lower half, y in the upper */
#define reg_G2_BG1OFS REG32(0x04000014)
#define reg_G2_BG2OFS REG32(0x04000018)
#define reg_G2_BG3OFS REG32(0x0400001C)
#define reg_G2_WIN0H REG16(0x04000040)
#define reg_G2_WIN1H REG16(0x04000042)
#define reg_G2_WIN0V REG16(0x04000044)
#define reg_G2_WIN1V REG16(0x04000046)
#define reg_G2_WININ REG16(0x04000048)
#define reg_G2_WINOUT REG16(0x0400004A)
#define reg_G2_BLDCNT REG16(0x04000050)
#define reg_G2_BLDALPHA REG16(0x04000052)
#define reg_G2_BLDY REG16(0x04000054)
#define reg_G3X_DISP3DCNT REG16(0x04000060)
#define reg_GX_DISPCAPCNT REG32(0x04000064)
#define reg_PAD_KEYINPUT REG16(0x04000130)
#define reg_OS_IME REG16(0x04000208)
#define reg_OS_IE REG32(0x04000210)
#define reg_CP_DIVCNT REG16(0x04000280)
#define reg_CP_DIV_NUMER REG64(0x04000290)
#define reg_CP_DIV_NUMER_L REG32(0x04000290)
#define reg_CP_DIV_NUMER_H REG32(0x04000294)
#define reg_CP_DIV_DENOM REG64(0x04000298)
#define reg_CP_DIV_DENOM_L REG32(0x04000298)
#define reg_CP_DIV_DENOM_H REG32(0x0400029C)
#define reg_CP_DIV_RESULT REG64(0x040002A0)
#define reg_CP_DIV_RESULT_L REG32(0x040002A0)
#define reg_CP_DIVREM_RESULT REG64(0x040002A8)
#define reg_CP_SQRTCNT REG16(0x040002B0)
#define reg_CP_SQRT_RESULT REG32(0x040002B4)
#define reg_CP_SQRT_PARAM REG64(0x040002B8)
#define reg_GX_POWCNT REG16(0x04000304)
#define reg_G3X_CLEAR_COLOR REG32(0x04000350)
#define reg_G3X_CLEAR_DEPTH REG16(0x04000354)
#define reg_G3X_FOG_COLOR REG32(0x04000358)
#define reg_G3X_FOG_OFFSET REG16(0x0400035C)
#define reg_G3_MTX_MODE REG32(0x04000440)
#define reg_G3_MTX_PUSH REG32(0x04000444)
#define reg_G3_MTX_POP REG32(0x04000448)
#define reg_G3_MTX_STORE REG32(0x0400044C)
#define reg_G3_MTX_RESTORE REG32(0x04000450)
#define reg_G3_MTX_IDENTITY REG32(0x04000454)
#define reg_G3_MTX_LOAD_4x4 REG32(0x04000458)
#define reg_G3_MTX_LOAD_4x3 REG32(0x0400045C)
#define reg_G3_MTX_MULT_4x4 REG32(0x04000460)
#define reg_G3_MTX_MULT_4x3 REG32(0x04000464)
#define reg_G3_MTX_MULT_3x3 REG32(0x04000468)
#define reg_G3_MTX_SCALE REG32(0x0400046C)
#define reg_G3_MTX_TRANS REG32(0x04000470)
#define reg_G3_COLOR REG32(0x04000480)
#define reg_G3_NORMAL REG32(0x04000484)
#define reg_G3_TEXCOORD REG32(0x04000488)
#define reg_G3_VTX_16 REG32(0x0400048C)
#define reg_G3_VTX_10 REG32(0x04000490)
#define reg_G3_VTX_XY REG32(0x04000494)
#define reg_G3_VTX_XZ REG32(0x04000498)
#define reg_G3_VTX_YZ REG32(0x0400049C)
#define reg_G3_VTX_DIFF REG32(0x040004A0)
#define reg_G3_POLYGON_ATTR REG32(0x040004A4)
#define reg_G3_TEXIMAGE_PARAM REG32(0x040004A8)
#define reg_G3_TEXPLTT_BASE REG32(0x040004AC)
#define reg_G3_DIF_AMB REG32(0x040004C0)
#define reg_G3_SPE_EMI REG32(0x040004C4)
#define reg_G3_LIGHT_VECTOR REG32(0x040004C8)
#define reg_G3_LIGHT_COLOR REG32(0x040004CC)
#define reg_G3_SHININESS REG32(0x040004D0)
#define reg_G3_BEGIN_VTXS REG32(0x04000500)
#define reg_G3_END_VTXS REG32(0x04000504)
#define reg_G3_SWAP_BUFFERS REG32(0x04000540)
#define reg_G3_VIEWPORT REG32(0x04000580)
#define reg_G3X_GXSTAT REG32(0x04000600)
#define reg_GXS_DB_DISPCNT REG32(0x04001000)
#define reg_G2S_DB_BG0CNT REG16(0x04001008)
#define reg_G2S_DB_BG1CNT REG16(0x0400100A)
#define reg_G2S_DB_BG2CNT REG16(0x0400100C)
#define reg_G2S_DB_BG3CNT REG16(0x0400100E)
#define reg_G2S_DB_BG0OFS REG32(0x04001010)
#define reg_G2S_DB_BG1OFS REG32(0x04001014)
#define reg_G2S_DB_BG2OFS REG32(0x04001018)
#define reg_G2S_DB_BG3OFS REG32(0x0400101C)
#define reg_G2S_DB_WIN0H REG16(0x04001040)
#define reg_G2S_DB_WIN0V REG16(0x04001044)
#define reg_G2S_DB_WININ REG16(0x04001048)
#define reg_G2S_DB_WINOUT REG16(0x0400104A)
#define reg_G2S_DB_BLDCNT REG16(0x04001050)
#define reg_G2S_DB_BLDALPHA REG16(0x04001052)
#define reg_G2S_DB_BLDY REG16(0x04001054)
#define HW_RESET_PARAMETER REG32(0x027FFC20)
#define HW_VBLANK_COUNT REG32(0x027FFC3C)
#define HW_BOOT_TYPE REG16(0x027FFC40)          /* 2: started by download play */
#define HW_BUTTON_XY REG16(0x027FFFA8)          /* X, Y at 0x400, 0x800; lid closed at 0x8000 */
#define PAD_BUTTON_A 0x001
#define PAD_BUTTON_B 0x002
#define PAD_BUTTON_SELECT 0x004
#define PAD_BUTTON_START 0x008
#define PAD_KEY_RIGHT 0x010
#define PAD_KEY_LEFT 0x020
#define PAD_KEY_UP 0x040
#define PAD_KEY_DOWN 0x080
#define PAD_BUTTON_R 0x100
#define PAD_BUTTON_L 0x200
#define PAD_BUTTON_X 0x400
#define PAD_BUTTON_Y 0x800
static inline u16 PAD_Read(void) { return (u16) (((reg_PAD_KEYINPUT | HW_BUTTON_XY) ^ 0x2FFF) & 0x2FFF); }
static inline BOOL PAD_DetectFold(void) { return (HW_BUTTON_XY & 0x8000) >> 15; }
/* the unused read of the old value stays in the code */
static inline BOOL OS_EnableIrq(void) { u16 old = reg_OS_IME; reg_OS_IME = 1; return old; }
static inline BOOL OS_DisableIrq(void) { u16 old = reg_OS_IME; reg_OS_IME = 0; return old; }
static inline BOOL OS_RestoreIrq(BOOL state) { u16 old = reg_OS_IME; reg_OS_IME = (u16) state; return old; }

/* ---- GX: screens, video memory, loading ---- */
/* bank masks: A 1, B 2, C 4, D 8, E 0x10, F 0x20, G 0x40, H 0x80, I 0x100 */
void GX_Init(void);
u32 GX_HBlankIntr(BOOL enable);
u32 GX_VBlankIntr(BOOL enable);
void GX_DispOff(void);
void GX_DispOn(void);
void GX_SetGraphicsMode(int dispMode, int bgMode, int bg0_2d3d);
void GXS_SetGraphicsMode(int bgMode);
u32 GX_SetDefaultDMA(u32 dmaNo);                /* returns the old one */
extern u32 GXi_DmaId;                           /* -1: none */
void GX_SetBankForLCDC(int banks);
void GX_SetBankForBG(int banks);
void GX_SetBankForOBJ(int banks);
void GX_SetBankForOBJExtPltt(int banks);
void GX_SetBankForTex(int banks);
void GX_SetBankForTexPltt(int banks);
void GX_SetBankForSubBG(int banks);
void GX_SetBankForSubOBJ(int banks);
void GX_SetBankForSubOBJExtPltt(int banks);
int GX_ResetBankForOBJExtPltt(void);            /* the old banks */
int GX_ResetBankForTex(void);
int GX_ResetBankForTexPltt(void);
int GX_ResetBankForSubBG(void);
int GX_ResetBankForSubOBJ(void);
int GX_ResetBankForSubOBJExtPltt(void);
void GX_LoadBGPltt(const void *src, u32 offset, u32 size);
void GXS_LoadBGPltt(const void *src, u32 offset, u32 size);
void GX_LoadOBJPltt(const void *src, u32 offset, u32 size);
void GXS_LoadOBJPltt(const void *src, u32 offset, u32 size);
void GX_LoadOAM(const void *src, u32 offset, u32 size);
void GXS_LoadOAM(const void *src, u32 offset, u32 size);
void GX_LoadOBJ(const void *src, u32 offset, u32 size);
void GXS_LoadOBJ(const void *src, u32 offset, u32 size);
void GX_LoadBG0Scr(const void *src, u32 offset, u32 size);
void GXS_LoadBG0Scr(const void *src, u32 offset, u32 size);
void GX_LoadBG1Scr(const void *src, u32 offset, u32 size);
void GXS_LoadBG1Scr(const void *src, u32 offset, u32 size);
void GX_LoadBG2Scr(const void *src, u32 offset, u32 size);
void GXS_LoadBG2Scr(const void *src, u32 offset, u32 size);
void GX_LoadBG3Scr(const void *src, u32 offset, u32 size);
void GXS_LoadBG3Scr(const void *src, u32 offset, u32 size);
void GX_BeginLoadOBJExtPltt(void);
void GX_LoadOBJExtPltt(const void *src, u32 offset, u32 size);
void GX_EndLoadOBJExtPltt(void);
void GXS_BeginLoadOBJExtPltt(void);
void GXS_LoadOBJExtPltt(const void *src, u32 offset, u32 size);
void GXS_EndLoadOBJExtPltt(void);
void GX_BeginLoadTex(void);
void GX_EndLoadTex(void);
void GX_BeginLoadTexPltt(void);
void GX_EndLoadTexPltt(void);
#define GX_SetVisiblePlane(plane) (reg_GX_DISPCNT = (reg_GX_DISPCNT & ~0x1F00) | ((plane) << 8))    /* BG0 to BG3 1 2 4 8, OBJ 0x10 */
#define GXS_SetVisiblePlane(plane) (reg_GXS_DB_DISPCNT = (reg_GXS_DB_DISPCNT & ~0x1F00) | ((plane) << 8))
#define GX_SetVisibleWnd(window) (reg_GX_DISPCNT = (reg_GX_DISPCNT & ~0xE000) | ((window) << 13))
#define GXS_SetVisibleWnd(window) (reg_GXS_DB_DISPCNT = (reg_GXS_DB_DISPCNT & ~0xE000) | ((window) << 13))
#define GX_SetOBJVRamModeChar(mode) (reg_GX_DISPCNT = (reg_GX_DISPCNT & ~0x300010) | (mode))
#define GXS_SetOBJVRamModeChar(mode) (reg_GXS_DB_DISPCNT = (reg_GXS_DB_DISPCNT & ~0x300010) | (mode))
#define GXS_DispOn() (reg_GXS_DB_DISPCNT |= 0x10000)
#define GXS_DispOff() (reg_GXS_DB_DISPCNT &= ~0x10000)
#define GX_SetDispSelect(select) (reg_GX_POWCNT = (u16) ((reg_GX_POWCNT & ~0x8000) | (select)))     /* 0x8000: main engine on the upper screen */

/* ---- G2 and G2S: backgrounds, windows, blending ---- */
void *G2_GetBG0ScrPtr(void);
void *G2_GetBG1ScrPtr(void);
void *G2_GetBG2ScrPtr(void);
void *G2_GetBG3ScrPtr(void);
void *G2S_GetBG0ScrPtr(void);
void *G2S_GetBG1ScrPtr(void);
void *G2S_GetBG2ScrPtr(void);
void *G2S_GetBG3ScrPtr(void);
/* addr: 0x04000050 main, 0x04001050 sub */
void G2x_SetBlendAlpha_(u32 addr, int plane1, int plane2, int ev1, int ev2);
void G2x_SetBlendBrightness_(u32 addr, int plane, int brightness);
void G2x_SetBlendBrightnessExt_(u32 addr, int plane1, int plane2, int ev1, int ev2, int brightness);
void G2x_ChangeBlendBrightness_(u32 addr, int brightness);
#define G2_SetBlendAlpha(p1, p2, ev1, ev2) G2x_SetBlendAlpha_(0x04000050, p1, p2, ev1, ev2)
#define G2S_SetBlendAlpha(p1, p2, ev1, ev2) G2x_SetBlendAlpha_(0x04001050, p1, p2, ev1, ev2)
#define G2_SetBlendBrightness(plane, b) G2x_SetBlendBrightness_(0x04000050, plane, b)
#define G2S_SetBlendBrightness(plane, b) G2x_SetBlendBrightness_(0x04001050, plane, b)
#define G2_ChangeBlendBrightness(b) G2x_ChangeBlendBrightness_(0x04000050, b)
#define G2S_ChangeBlendBrightness(b) G2x_ChangeBlendBrightness_(0x04001050, b)
#define G2_BlendNone() (reg_G2_BLDCNT = 0)
#define G2S_BlendNone() (reg_G2S_DB_BLDCNT = 0)
#define G2_SetBGPriority(cnt, p) ((cnt) = (u16) (((cnt) & ~3) | (p)))   /* cnt: reg_G2_BG0CNT, ... */
#define G2_SetBGOffset(ofs, h, v) ((ofs) = (u32) (((h) & 0x1FF) | (((v) << 16) & 0x1FF0000)))   /* ofs: reg_G2_BG0OFS, ... */

/* ---- G3X, G3i: the 3D engine as a whole, projections ---- */
void G3X_Init(void);
void G3X_Reset(void);
void G3X_ClearFifo(void);
void G3X_SetFog(BOOL enable, int alphaOnly, int slope, int offset);
void G3X_SetFogTable(const u32 *table);         /* 32 bytes */
void G3X_SetClearColor(u32 rgb, int alpha, int depth, int polygonID, BOOL fog);
void G3X_SetDisp1DotDepth(fx32 w);
void G3i_PerspectiveW_(fx32 fovSin, fx32 fovCos, fx32 aspect, fx32 n, fx32 f, fx32 scaleW, BOOL draw, Mtx44 *m);
void G3i_OrthoW_(fx32 t, fx32 b, fx32 l, fx32 r, fx32 n, fx32 f, fx32 scaleW, BOOL draw, Mtx44 *m);
void G3i_LookAt_(const Vec *camPos, const Vec *camUp, const Vec *target, BOOL draw, Mtx43 *m);
#define G3X_SetShading(mode) (reg_G3X_DISP3DCNT = (u16) ((reg_G3X_DISP3DCNT & ~0x3002) | ((mode) << 1)))
#define G3X_AntiAlias(on) (reg_G3X_DISP3DCNT = (u16) ((on) ? (reg_G3X_DISP3DCNT & ~0x3000) | 0x10 : reg_G3X_DISP3DCNT & ~0x3010))
#define G3X_AlphaBlend(on) (reg_G3X_DISP3DCNT = (u16) ((on) ? (reg_G3X_DISP3DCNT & ~0x3000) | 8 : reg_G3X_DISP3DCNT & ~0x3008))
#define G3X_EdgeMarking(on) (reg_G3X_DISP3DCNT = (u16) ((on) ? (reg_G3X_DISP3DCNT & ~0x3000) | 0x20 : reg_G3X_DISP3DCNT & ~0x3020))

/* ---- G3: geometry commands straight to the ports ---- */
/* matrix mode: 0 projection, 1 position, 2 position and direction, 3 texture.  Begin: 0 triangles, 1 quads, 2 and 3 strips */
#define G3_MtxMode(mode) (reg_G3_MTX_MODE = (u32) (mode))
#define G3_PushMtx() (reg_G3_MTX_PUSH = 0)
#define G3_PopMtx(num) (reg_G3_MTX_POP = (u32) (num))
#define G3_StoreMtx(num) (reg_G3_MTX_STORE = (u32) (num))
#define G3_RestoreMtx(num) (reg_G3_MTX_RESTORE = (u32) (num))
#define G3_Identity() (reg_G3_MTX_IDENTITY = 0)
#define G3_Color(rgb) (reg_G3_COLOR = (u32) (rgb))
#define G3_TexCoord(s, t) (reg_G3_TEXCOORD = (u32) (((u32) (s) << 8 >> 16) | ((u32) (t) << 8 & 0xFFFF0000)))
#define G3_Normal(x, y, z) (reg_G3_NORMAL = (u32) ((((x) >> 3) & 0x3FF) | ((((y) >> 3) & 0x3FF) << 10) | ((((z) >> 3) & 0x3FF) << 20)))
#define G3_TexPlttBase(addr, fmt) (reg_G3_TEXPLTT_BASE = (u32) ((addr) >> (4 - ((fmt) == 2))))
#define G3_Begin(primitive) (reg_G3_BEGIN_VTXS = (u32) (primitive))
#define G3_End() (reg_G3_END_VTXS = 0)
#define G3_SwapBuffers(sortMode, bufferMode) (reg_G3_SWAP_BUFFERS = (u32) ((sortMode) | (bufferMode) << 1))
#define G3_ViewPort(x1, y1, x2, y2) (reg_G3_VIEWPORT = (u32) ((x1) | (y1) << 8 | (x2) << 16 | (y2) << 24))
static inline void G3_Vtx(fx16 x, fx16 y, fx16 z) { reg_G3_VTX_16 = (u32) ((u16) x | (u16) y << 16); reg_G3_VTX_16 = (u32) (u16) z; }
static inline void G3_Scale(fx32 x, fx32 y, fx32 z) { reg_G3_MTX_SCALE = (u32) x; reg_G3_MTX_SCALE = (u32) y; reg_G3_MTX_SCALE = (u32) z; }
static inline void G3_Translate(fx32 x, fx32 y, fx32 z) { reg_G3_MTX_TRANS = (u32) x; reg_G3_MTX_TRANS = (u32) y; reg_G3_MTX_TRANS = (u32) z; }

/* ---- G3B, G3C: geometry commands into a buffer (B: one command each, C: packed four at a time) ---- */
typedef struct { u8 *curr_cmd; u32 *curr_param; u32 *bottom; u32 length; BOOL param0_cmd_flg; } GXDLInfo;
void G3_BeginMakeDL(GXDLInfo *info, void *buffer, u32 length);
u32 G3_EndMakeDL(GXDLInfo *info);               /* bytes used */
void G3B_MtxMode(GXDLInfo *info, int mode);
void G3B_PushMtx(GXDLInfo *info);
void G3B_PopMtx(GXDLInfo *info, int num);
void G3B_StoreMtx(GXDLInfo *info, int num);
void G3B_LoadMtx44(GXDLInfo *info, const Mtx44 *m);
void G3B_LoadMtx43(GXDLInfo *info, const Mtx43 *m);
void G3B_Color(GXDLInfo *info, u32 rgb);
void G3B_PolygonAttr(GXDLInfo *info, int light, int polyMode, int cullMode, int polygonID, int alpha, int misc);
void G3B_TexImageParam(GXDLInfo *info, int texFmt, int texGen, int s, int t, int repeat, int flip, int pltt0, u32 addr);
void G3B_LightColor(GXDLInfo *info, int lightID, u32 rgb);
void G3B_Begin(GXDLInfo *info, int primitive);
void G3B_SwapBuffers(GXDLInfo *info, int sortMode, int bufferMode);
void G3CS_Direct0(GXDLInfo *info, int op);
void G3CS_Direct1(GXDLInfo *info, int op, u32 param0);
void G3CS_Direct2(GXDLInfo *info, int op, u32 param0, u32 param1);
void G3C_MtxMode(GXDLInfo *info, int mode);
void G3C_PushMtx(GXDLInfo *info);
void G3C_PopMtx(GXDLInfo *info, int num);
void G3C_RestoreMtx(GXDLInfo *info, int num);
void G3C_LoadMtx44(GXDLInfo *info, const Mtx44 *m);
void G3C_LoadMtx43(GXDLInfo *info, const Mtx43 *m);
void G3C_MultMtx43(GXDLInfo *info, const Mtx43 *m);
void G3C_Scale(GXDLInfo *info, fx32 x, fx32 y, fx32 z);
void G3C_Translate(GXDLInfo *info, fx32 x, fx32 y, fx32 z);
void G3C_Color(GXDLInfo *info, u32 rgb);
void G3C_Normal(GXDLInfo *info, fx16 x, fx16 y, fx16 z);
void G3C_VtxYZ(GXDLInfo *info, fx16 y, fx16 z);
void G3C_VtxDiff(GXDLInfo *info, fx16 x, fx16 y, fx16 z);
void G3C_PolygonAttr(GXDLInfo *info, int light, int polyMode, int cullMode, int polygonID, int alpha, int misc);
void G3C_TexImageParam(GXDLInfo *info, int texFmt, int texGen, int s, int t, int repeat, int flip, int pltt0, u32 addr);
void G3C_TexPlttBase(GXDLInfo *info, u32 addr, int texFmt);
void G3C_MaterialColorDiffAmb(GXDLInfo *info, u32 diffuse, u32 ambient, BOOL setVtxColor);
void G3C_MaterialColorSpecEmi(GXDLInfo *info, u32 specular, u32 emission, BOOL shininess);
void G3C_LightColor(GXDLInfo *info, int lightID, u32 rgb);
void G3C_Begin(GXDLInfo *info, int primitive);
void G3C_End(GXDLInfo *info);
void G3C_UpdateGXDLInfo(GXDLInfo *info, int numParams);

/* ---- FS: files and overlays ---- */
typedef struct FSFile FSFile;
struct FSFile {
    FSFile *link_next, *link_prev;
    /* 08 */ void *arc;
    /* 0C */ u32 flags;
    /* 10 */ int command;
    /* 14 */ int error;
    /* 18 */ OSThreadQueue queue;
    /* 20 */ u32 f20;
    /* 24 */ u32 top, bottom, pos;              /* places in the archive */
    /* 30 */ u32 arg[6];
};                                              /* 0x48 */
typedef struct { void *arc; u32 file_id; } FSFileID;
typedef struct {
    u32 id;
    void *ram_address;
    u32 ram_size, bss_size;
    void *sinit_init, *sinit_init_end;
    /* 18 */ u32 file_id;
    /* 1C */ u32 compressed : 24, flag : 8;
    /* 20 */ int target;                        /* 0: this processor */
    /* 24 */ u32 file_pos, file_length;
} FSOverlayInfo;                                /* 0x2C */
void FS_InitFile(FSFile *file);
BOOL FS_ConvertPathToFileID(FSFileID *id, const char *path);
BOOL FS_OpenFileFast(FSFile *file, FSFileID id);
BOOL FS_OpenFile(FSFile *file, const char *path);
BOOL FS_CloseFile(FSFile *file);
s32 FS_ReadFile(FSFile *file, void *dst, s32 length);
BOOL FS_SeekFile(FSFile *file, int offset, int origin);                 /* origin: 0 start, 1 here, 2 end */
#define FS_SeekFileToBegin(file) FS_SeekFile(file, 0, 0)
#define FS_GetLength(file) ((file)->bottom - (file)->top)
#define FS_GetPosition(file) ((file)->pos - (file)->top)
BOOL FS_ChangeDir(const char *path);
void *FS_FindArchive(const char *name, int length);
u32 FS_LoadTable(void *memory, u32 size);       /* memory 0: returns the size needed */
void *FS_UnloadArchiveTables(void *arc);
BOOL FS_LoadOverlayInfo(FSOverlayInfo *info, int target, u32 id);
BOOL FS_LoadOverlayImage(FSOverlayInfo *info);
void FS_StartOverlay(FSOverlayInfo *info);
BOOL FS_UnloadOverlayImage(FSOverlayInfo *info);
BOOL FS_LoadOverlay(int target, u32 id);

/* ---- CARD: the save chip ---- */
int CARD_GetResultCode(void);                   /* 0: success */
void CARD_LockBackup(u16 lockID);
void CARD_UnlockBackup(u16 lockID);
u32 CARD_GetBackupTotalSize(void);
u32 CARD_GetBackupPageSize(void);
BOOL CARD_IdentifyBackup(int type);
BOOL CARD_TryWaitBackupAsync(void);             /* TRUE: nothing under way */
BOOL CARDi_RequestStreamCommand(u32 src, u32 dst, u32 length, void (*callback)(void *arg), void *arg, BOOL async, int request, int retry, int mode);
#define CARD_ReadBackup(src, dst, length) CARDi_RequestStreamCommand((u32) (src), (u32) (dst), length, NULL, NULL, FALSE, 6, 1, 0)
#define CARD_WriteAndVerifyBackup(dst, src, length) CARDi_RequestStreamCommand((u32) (src), (u32) (dst), length, NULL, NULL, FALSE, 7, 10, 2)
#define CARD_WriteAndVerifyBackupAsync(dst, src, length, cb, arg) CARDi_RequestStreamCommand((u32) (src), (u32) (dst), length, cb, arg, TRUE, 7, 10, 2)

/* ---- PXI: words to the other processor ---- */
void PXI_Init(void);
int PXI_SendWordByFifo(int tag, u32 data, BOOL err);                    /* 0: sent */

/* ---- CTRDG, VIB: the lower slot and its rumble pack ---- */
void CTRDG_SetPulledOutCallback(BOOL (*callback)(void));
void CTRDG_TerminateForPulledOut(void);
typedef struct { u32 count, rest_time, on_time[6], off_time[6], repeat_count; } VIBPulseState;  /* 0x3C */
BOOL VIB_Init(void);
BOOL VIB_IsExist(void);
void VIB_StartPulse(const VIBPulseState *state);
void VIB_StopPulse(void);

/* ---- TP, MIC, PM, RTC: touch, microphone, power, clock ---- */
typedef struct { u16 x, y, touch, validity; } TPData;                   /* validity 0: both good */
typedef struct { s16 x0, y0, xDotSize, yDotSize; } TPCalibrateParam;
void TP_Init(void);
BOOL TP_GetUserInfo(TPCalibrateParam *calibrate);
void TP_SetCalibrateParam(const TPCalibrateParam *calibrate);
void TP_RequestSamplingAsync(void);
u32 TP_WaitCalibratedResult(TPData *result);
u32 TP_GetCalibratedResult(TPData *result);
typedef void (*MICCallback)(int result, void *arg);
typedef struct { int type; void *buffer; u32 size, rate; BOOL loop; MICCallback full; void *full_arg; } MICAutoParam;   /* 0x1C */
void MIC_Init(void);
int MIC_StartAutoSamplingAsync(const MICAutoParam *param, MICCallback callback, void *arg);
int MIC_StopAutoSampling(void);
void *MIC_GetLastSamplingAddress(void);
typedef struct PMSleepCallbackInfo { void (*callback)(void *arg); void *arg; struct PMSleepCallbackInfo *next; } PMSleepCallbackInfo;
u32 PM_ForceToPowerOff(void);
u32 PM_SetAmp(int on);
u32 PM_SetAmpGain(int gain);
void PM_GoSleepMode(int trigger, int logic, u16 keyPattern);
BOOL PM_SetLCDPower(int on);
int PM_GetLCDPower(void);
void PM_AppendPreSleepCallback(PMSleepCallbackInfo *info);
void PM_AppendPostSleepCallback(PMSleepCallbackInfo *info);
void RTC_Init(void);

/* ---- WM: wireless; each call answers through its callback ---- */
typedef void (*WMCallback)(void *arg);          /* arg: a record that starts with u16 apiid, errcode */
typedef struct {
    u16 *userGameInfo;
    u16 userGameInfoLength, f06;
    /* 08 */ u32 ggid;
    /* 0C */ u16 tgid, entryFlag, maxEntry, multiBootFlag, KS_Flag, CS_Flag, beaconPeriod;
    /* 1A */ u16 f1A[12];
    /* 32 */ u16 channel, parentMaxSize, childMaxSize;
    /* 38 */ u16 f38[4];
} WMParentParam;                                /* 0x40 */
typedef struct {
    u16 magicNumber;
    u8 ver, platform;
    u32 ggid;
    u16 tgid;
    u8 userGameInfoLength, attribute;
    u16 parentMaxSize, childMaxSize;
    u16 userGameInfo[56];
} __attribute__((packed)) WMGameInfo;           /* 0x80 */
typedef struct {
    u16 length, rssi;
    u8 bssid[6];
    /* 0A */ u16 ssidLength;
    u8 ssid[32];
    /* 2C */ u16 capaInfo, rateBasic, rateSupport, beaconPeriod, dtimPeriod, channel, cfpPeriod, cfpMaxDuration;
    /* 3C */ u16 gameInfoLength, otherElementCount;
    /* 40 */ WMGameInfo gameInfo;
} WMBssDesc;                                    /* 0xC0 */
typedef struct { WMBssDesc *scanBuf; u16 channel, maxChannelTime; u8 bssid[6]; u16 f0E; } WMScanParam;  /* 0x10 */
typedef struct {
    u16 apiid, errcode, state, port;
    /* 08 */ void *recvBuf;
    /* 0C */ u16 *data;
    /* 10 */ u16 length, aid;
    /* 14 */ u8 macAddress[6];
    /* 1A */ u16 seqNo;
    /* 1C */ void *arg;
    /* 20 */ u16 myAid, connectedAidBitmap;
} WMPortRecvCallback;                           /* laid out as far as the game reads it */
int WM_Init(void *work, u16 dmaNo);             /* all int results: 0 done, 2 answer follows, others errors */
int WM_Finish(void);
int WM_SetPortCallback(u16 port, WMCallback callback, void *arg);
u16 WM_GetAllowedChannel(void);                 /* bit 0: channel 1 */
u16 WM_GetDispersionBeaconPeriod(void);
u16 WM_GetDispersionScanPeriod(void);
u16 WM_GetNextTgid(void);
int WM_Enable(WMCallback callback);
int WM_Disable(WMCallback callback);
int WM_PowerOn(WMCallback callback);
int WM_PowerOff(WMCallback callback);
int WM_Reset(WMCallback callback);
int WM_SetParentParameter(WMCallback callback, const WMParentParam *param);
int WM_StartParent(WMCallback callback);
int WM_EndParent(WMCallback callback);
int WM_StartScan(WMCallback callback, const WMScanParam *param);
int WM_EndScan(WMCallback callback);
int WM_StartConnectEx(WMCallback callback, const WMBssDesc *parent, const u8 *ssid, BOOL powerSave, u16 authMode);
int WM_Disconnect(WMCallback callback, u16 aid);
int WM_StartMP(WMCallback callback, u16 *recvBuf, u16 recvSize, u16 *sendBuf, u16 sendSize, u16 mpFreq);
int WM_SetMPFrequency(WMCallback callback, u16 mpFreq);
int WM_SetMPDataToPortEx(WMCallback callback, void *arg, const u16 *data, u16 size, u16 destBitmap, u16 port, u16 priority);
int WM_EndMP(WMCallback callback);
int WM_SetGameInfo(WMCallback callback, const u16 *userGameInfo, u16 size, u32 ggid, u16 tgid, u8 attribute);
int WM_MeasureChannel(WMCallback callback, u16 ccaMode, u16 edThreshold, u16 channel, u16 time);
int WM_SetEntry(WMCallback callback, BOOL allowed);

/* ---- MB: download play, the sending side ---- */
typedef struct { u8 favoriteColor : 4, playerNo : 4; u8 nameLength; u16 name[10]; } MBUserInfo;         /* 0x16 */
typedef void (*MBCommStateCallback)(u16 childAid, u32 state, void *arg);
int MB_Init(void *work, const MBUserInfo *user, u32 ggid, u32 tgid, u32 dmaNo);         /* tgid 0x10000: any */
BOOL MB_SetParentCommParam(u16 sendSize, int maxChildren);
void MB_CommSetParentStateCallback(MBCommStateCallback callback);
int MB_StartParent(int channel);
void MB_End(void);
void MB_DisconnectChild(u16 aid);
const MBUserInfo *MB_CommGetChildUser(u16 childAid);
BOOL MB_CommResponseRequest(u16 childAid, int answer);
u32 MB_GetSegmentLength(FSFile *file);
BOOL MB_ReadSegment(FSFile *file, void *buffer, u32 length);
BOOL MB_RegisterFile(const void *gameRegistry, const void *segment);
void MB_ReadMultiBootParentBssDesc(WMBssDesc *desc, u16 parentMaxSize, u16 childMaxSize, BOOL ks, BOOL cs);

/* ---- SND, NNS_Snd: sound ---- */
typedef struct { void *player; } NNSSndHandle;
typedef void *NNSSndHeapHandle;
typedef void *NNSSndWaveOutHandle;
typedef struct {
    u8 header[0x30];
    /* 30 */ BOOL file_open;
    /* 34 */ FSFile file;
    /* 7C */ FSFileID fileId;
    /* 84 */ void *fat, *symbol, *info;
} NNSSndArc;                                    /* 0x90 */
void SND_InvalidateBankData(const void *start, const void *end);
void SND_DestroyBank(void *bank);
void NNS_SndInit(void);
void NNS_SndMain(void);
BOOL NNS_SndUpdateDriverInfo(void);
void NNS_SndHandleInit(NNSSndHandle *handle);
void NNS_SndPlayerSetPlayableSeqCount(int playerNo, int count);
void NNS_SndPlayerSetTempoRatio(NNSSndHandle *handle, int ratio);       /* 256: as written */
void NNS_SndPlayerSetTrackPan(NNSSndHandle *handle, u32 trackMask, int pan);
void NNS_SndPlayerSetTrackPitch(NNSSndHandle *handle, u32 trackMask, int pitch);        /* 64 to a semitone */
void NNS_SndPlayerSetTrackVolume(NNSSndHandle *handle, u32 trackMask, int volume);
void NNS_SndPlayerSetInitialVolume(NNSSndHandle *handle, int volume);
void NNS_SndPlayerSetVolume(NNSSndHandle *handle, int volume);
void NNS_SndPlayerMoveVolume(NNSSndHandle *handle, int target, int frames);
void NNS_SndPlayerPause(NNSSndHandle *handle, BOOL pause);
void NNS_SndPlayerStopSeq(NNSSndHandle *handle, int fadeFrames);
NNSSndWaveOutHandle NNS_SndWaveOutAllocChannel(int channel);
void NNS_SndWaveOutFreeChannel(NNSSndWaveOutHandle handle);
BOOL NNS_SndWaveOutStart(NNSSndWaveOutHandle handle, int format, const void *data, BOOL loop, int loopStart, int samples, int sampleRate, int volume, int speedRatio, int pan);
void NNS_SndWaveOutStop(NNSSndWaveOutHandle handle);
BOOL NNS_SndWaveOutIsPlaying(NNSSndWaveOutHandle handle);
NNSSndHeapHandle NNS_SndHeapCreate(void *start, u32 size);
void NNS_SndHeapDestroy(NNSSndHeapHandle heap);
void *NNS_SndHeapAlloc(NNSSndHeapHandle heap, u32 size, void (*disposed)(void *mem, u32 size, u32 a, u32 b), u32 a, u32 b);
u32 NNS_SndHeapGetFreeSize(NNSSndHeapHandle heap);
void NNS_SndArcInit(NNSSndArc *arc, const char *path, NNSSndHeapHandle heap, BOOL symbols);
NNSSndArc *NNS_SndArcSetCurrent(NNSSndArc *arc);
NNSSndArc *NNS_SndArcGetCurrent(void);
void *NNS_SndArcGetFileAddress(u32 fileId);
void NNS_SndArcSetFileAddress(u32 fileId, void *address);
u32 NNS_SndArcGetFileSize(u32 fileId);
s32 NNS_SndArcReadFile(u32 fileId, void *dst, s32 size, s32 offset);
const void *NNS_SndArcGetBankInfo(int bankNo);
const void *NNS_SndArcGetSeqArcInfo(int seqArcNo);
int NNSi_SndArcLoadBank(int bankNo, u32 flags, NNSSndHeapHandle heap, BOOL setAddress, void **bank);
int NNSi_SndArcLoadSeq(int seqNo, u32 flags, NNSSndHeapHandle heap, BOOL setAddress, void **seq);
BOOL NNS_SndArcLoadSeq(int seqNo, NNSSndHeapHandle heap);
BOOL NNS_SndArcLoadSeqArc(int seqArcNo, NNSSndHeapHandle heap);
BOOL NNS_SndArcPlayerStartSeqEx(NNSSndHandle *handle, int playerNo, int bankNo, int priority, int seqNo);               /* -1: as the archive says */
BOOL NNS_SndArcPlayerStartSeqArcEx(NNSSndHandle *handle, int playerNo, int bankNo, int priority, int seqArcNo, int index);
const void *NNSi_SndSeqArcGetSeqInfo(const void *seqArc, int index);

/* ---- DWC: friends and network play (in main) ---- */
typedef struct { u32 flags, w4, w8; } DWCFriendData;    /* 0xC; flags bits 0-1: 0 empty, 1 login id, 2 friend key, 3 profile */
typedef struct {
    u32 size;
    DWCFriendData pseudo, authentic;
    /* 1C */ int gs_profile_id;
    /* 20 */ u32 flag, gamecode, reserved[5], crc32;
} DWCUserData;                                  /* 0x40 */
int DWC_Init(void *work);                       /* work: 0x700 bytes on a 32-byte line */
BOOL DWC_CheckFriendKey(const DWCUserData *user, u64 key);
BOOL DWC_CheckUserData(const DWCUserData *user);
BOOL DWC_CheckHasProfile(const DWCUserData *user);
BOOL DWC_CheckValidConsole(const DWCUserData *user);
void DWC_ClearDirtyFlag(DWCUserData *user);
int DWC_GetFriendDataType(const DWCFriendData *data);
BOOL DWC_IsValidFriendData(const DWCFriendData *data);
BOOL DWC_IsEqualFriendData(const DWCFriendData *a, const DWCFriendData *b);
u64 DWC_GetFriendKey(const DWCFriendData *data);
int DWC_GetGsProfileId(const DWCUserData *user, const DWCFriendData *data);
u64 DWC_CreateFriendKey(const DWCUserData *user);
void DWC_CreateFriendKeyToken(DWCFriendData *data, u64 key);
void DWC_CreateExchangeToken(const DWCUserData *user, DWCFriendData *data);

/* ---- DWC in overlay 5; loaded only for network play, so the listings show these calls as bare addresses ---- */
typedef struct { u16 f0, f2, state, online, dmaNo, powerMode; } DWCInetControl;         /* 0xC */
typedef void (*DWCLoginCallback)(int error, int profileID, void *param);
typedef void (*DWCUpdateServersCallback)(int error, BOOL changed, void *param);
typedef void (*DWCFriendStatusCallback)(int index, u8 status, const char *statusString, void *param);
typedef void (*DWCDeleteFriendListCallback)(int deletedIndex, int srcIndex, void *param);
typedef void (*DWCMatchedCallback)(int error, BOOL cancel, BOOL self, BOOL isServer, int index, void *param);
typedef void (*DWCNewClientCallback)(int index, void *param);
typedef int (*DWCEvalPlayerCallback)(int index, void *param);
typedef void (*DWCConnectionClosedCallback)(int error, BOOL isLocal, BOOL isServer, u8 aid, int index, void *param);
typedef void (*DWCBuddyFriendCallback)(int index, void *param);
int DWC_GetLastErrorEx(int *errorCode, int *errorType);
void DWC_ClearError(void);
void DWC_SetMemFunc(void *(*alloc)(u32 name, u32 size, int align), void (*release)(u32 name, void *ptr, u32 size));
int DWC_StartUtility(void *work, int language, int option);
void DWC_InitInetEx(DWCInetControl *control, u16 dmaNo, u16 powerMode, u16 sslPriority);
void DWC_SetAuthServer(int server);
void DWC_ConnectInetAsync(void);
BOOL DWC_CheckInet(void);
void DWC_ProcessInet(void);
int DWC_GetInetStatus(void);
void DWC_CleanupInetAsync(void);
void DWC_InitFriendsMatch(void *control, DWCUserData *user, int productID, const char *gameName, const char *secretKey, int sendBufSize, int recvBufSize, DWCFriendData *friends, int friendCount);
void DWC_ShutdownFriendsMatch(void);
void DWC_ProcessFriendsMatch(void);
BOOL DWC_LoginAsync(const u16 *playerName, const void *reserved, DWCLoginCallback callback, void *param);
BOOL DWC_UpdateServersAsync(const char *playerName, DWCUpdateServersCallback callback, void *param, DWCFriendStatusCallback status, void *statusParam, DWCDeleteFriendListCallback removed, void *removedParam);
BOOL DWC_ConnectToAnybodyAsync(u8 count, const char *filter, DWCMatchedCallback callback, void *param, DWCEvalPlayerCallback eval, void *evalParam);
BOOL DWC_ConnectToFriendsAsync(const u8 *indexList, int indexCount, u8 count, BOOL distantFriend, DWCMatchedCallback callback, void *param, DWCEvalPlayerCallback eval, void *evalParam);
BOOL DWC_SetupGameServer(u8 maxEntry, DWCMatchedCallback callback, void *param, DWCNewClientCallback newClient, void *newClientParam);
BOOL DWC_ConnectToGameServerAsync(int serverIndex, DWCMatchedCallback callback, void *param, DWCNewClientCallback newClient, void *newClientParam);
BOOL DWC_SetConnectionClosedCallback(DWCConnectionClosedCallback callback, void *param);
int DWC_CloseAllConnectionsHard(void);
int DWC_GetNumConnectionHost(void);
u8 DWC_GetMyAID(void);
u32 DWC_GetAIDBitmap(void);
u8 DWC_GetFriendStatus(const DWCFriendData *data, char *statusString);
u8 DWC_GetFriendStatusDataSC(const DWCFriendData *data, u8 *maxEntry, u8 *numEntry, void *statusData, int *size);
int DWC_GetNumFriend(const DWCFriendData *friends, int count);
BOOL DWC_SetOwnStatusData(const void *data, u32 size);
void DWC_DeleteBuddyFriendData(DWCFriendData *data);
BOOL DWC_SetBuddyFriendCallback(DWCBuddyFriendCallback callback, void *param);
int DWC_AddMatchKeyInt(u8 id, const char *key, const int *value);
int DWC_AddMatchKeyString(u8 id, const char *key, const char *value);
int DWC_GetMatchIntValue(int index, const char *key, int defaultValue);
int DWC_SetMatchingOption(int option, const void *value, int length);
BOOL DWC_SendReliable(u8 aid, const void *buffer, int size);
u32 DWC_SendReliableBitmap(u32 bitmap, const void *buffer, int size);
BOOL DWC_SendUnreliable(u8 aid, const void *buffer, int size);
u32 DWC_SendUnreliableBitmap(u32 bitmap, const void *buffer, int size);
BOOL DWC_SetRecvBuffer(u8 aid, void *buffer, int size);
BOOL DWC_SetUserSendCallback(void (*callback)(int size, u8 aid));
BOOL DWC_SetUserRecvCallback(void (*callback)(u8 aid, u8 *buffer, int size));
BOOL DWC_SetUserRecvTimeoutCallback(void (*callback)(u8 aid));
BOOL DWC_SetRecvTimeoutTime(u8 aid, u32 milliseconds);
/* described names: these have no known public one */
int libDwcGetLoginResultWord(void);
BOOL libDwcStartReporting(void);
int libDwcCancelMatching(void);
BOOL libDwcCanCancelMatching(void);
void libDwcClearConnectBlock(void);
int libDwcGetMatchState(void);

#ifdef __cplusplus
}
#endif

#endif
