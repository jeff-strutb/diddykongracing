/* rdr_d3d12.c: the Direct3D 12 renderer, the Windows default (rdr_d3d_api.h;
 * rdr_d3d.c chooses, and gathers the draws).
 *
 * rdr_vulkan.c's design, call for call. Two pictures are in the making at a time, each
 * with its own command allocators and three rings in upload memory: its vertices, its
 * draws' constants, its textures' pixels. They start again when the picture's fence says
 * the card has finished with it; one that is full is replaced by one of twice the size, so
 * that a picture is never cut short. Only what changed is bound for a draw: the pipeline,
 * the constants (a root descriptor), the two textures (a table of one each, straight at the
 * texture's own descriptor), the scissor. There is a pipeline for each blend, depth test,
 * depth write and decal, all made at the start on a thread of their own, or when first
 * drawn with, if that is sooner; a decal's holds its depth bias, which goes with the
 * picture's height, so those are made again when that changes. Textures lie in heaps of
 * equal slots (4 to 64 KB), so that making one allocates no video memory; their uploads go
 * into a command list of their own, executed ahead of the picture's.
 *
 * DXGI's flip model, three buffers, each presented at the display's next refresh: nothing
 * torn, and the display's own rate, whatever it is. The swap chain's waitable object says
 * when it takes another picture, two waiting at the most. A picture is resolved straight
 * into the swap chain's buffer; one to be read back, or drawn without a window, into a
 * texture first.
 *
 * Built against the real Windows headers, like the OS layer. d3d12.dll is loaded at run
 * time: a Windows without it goes on to Direct3D 11. */
#define COBJMACROS
#define CINTERFACE
#define WIN32_LEAN_AND_MEAN
#define WIDL_EXPLICIT_AGGREGATE_RETURNS
#include <windows.h>
#include <initguid.h>                  /* (the interfaces' IDs defined here: no dxguid) */
#include <d3d12.h>
#include <dxgi1_4.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "rdr_d3d_api.h"
#include "d3d_common.h"

#define NF        2                                   /* pictures in the making */
#define NBACK     3                                   /* swap chain buffers */
#define FMT       DXGI_FORMAT_B8G8R8A8_UNORM
#define DFMT      DXGI_FORMAT_D32_FLOAT
#define SAMPLES   4                                   /* multisampling: the console's edge coverage */
#define VTX_RING  (4u << 20)                          /* the rings' first sizes */
#define CB_RING   (1u << 20)
#define TEX_RING  (4u << 20)
#define NTEX      RDR_NTEX
#define VSTRIDE   ((UINT)sizeof(RdrVtx))
#define POOL_HEAP (4u << 20)
#define NCLS      5
#define DESCS     65536                               /* the most textures at a time */
#define SHOW_MS   100                                 /* the longest the display is waited for */

#define REL(p) do { if (p) { IUnknown_Release((IUnknown *)(p)); (p) = NULL; } } while (0)

typedef struct tex12 {
    ID3D12Resource *res;
    int cls;                                          /* its slot's class, -1: a heap of its own */
    uint32_t slot;
    UINT desc;                                        /* its descriptor */
} tex12;
typedef struct ring {
    ID3D12Resource *buf;
    uint8_t *map;
    D3D12_GPU_VIRTUAL_ADDRESS gpu;
    UINT64 size, used;
} ring;
typedef struct fslot {                                /* one picture in the making */
    ID3D12CommandAllocator *alloc, *up_alloc;
    ring vtx, cb, stage;
    UINT64 fence;                                     /* signalled when the card is done with it */
    tex12 *dead;                                      /* textures freed, */
    int ndead, capdead;
    IUnknown **rel;                                   /* and rings and pipelines replaced, meanwhile */
    int nrel, caprel;
} fslot;
typedef struct tpool { ID3D12Heap **heaps; int nheaps, capheaps; uint32_t *free; int nfree, capfree; } tpool;
static const UINT64 k_cls[NCLS] = { 4096, 8192, 16384, 32768, 65536 };

static PFN_D3D12_CREATE_DEVICE           p_create;
static PFN_D3D12_SERIALIZE_ROOT_SIGNATURE p_serialize;

static void                  *s_hwnd;
static IDXGIFactory4         *s_factory;
static ID3D12Device          *s_dev;
static ID3D12CommandQueue    *s_queue;
static ID3D12Fence           *s_fence;
static HANDLE                 s_event;
static UINT64                 s_fval;
static fslot                  s_slot[NF];
static int                    s_cur, s_open;          /* the picture being made; its slot is ready */
static ID3D12GraphicsCommandList *s_list, *s_up;
static int                    s_up_rec;
static D3D12_RESOURCE_BARRIER *s_upb;                 /* the uploads' transitions, at the end of their list */
static int                    s_nupb, s_capupb;

static ID3D12RootSignature   *s_rs;
static void                  *s_vs, *s_ps;
static size_t                 s_vsn, s_psn;
static ID3D12PipelineState   *volatile s_pso[RDR_MODES];
static float                  s_slope;                /* the decals' depth bias in them */
static SRWLOCK                s_pso_lock = SRWLOCK_INIT;   /* for changing either */
static HANDLE                 s_warm;                 /* the thread making the pipelines */
static volatile LONG          s_warm_stop;

static ID3D12DescriptorHeap  *s_heap;                 /* shader visible: a descriptor for each texture */
static D3D12_CPU_DESCRIPTOR_HANDLE s_heap_cpu;
static D3D12_GPU_DESCRIPTOR_HANDLE s_heap_gpu;
static UINT                   s_inc;
static UINT                  *s_desc_free;            /* those given back */
static int                    s_ndesc_free, s_capdesc_free;
static UINT                   s_ndesc;                /* those ever taken */
static ID3D12DescriptorHeap  *s_rtvh, *s_dsvh;
static D3D12_CPU_DESCRIPTOR_HANDLE s_rtv, s_dsv;

static tex12                 *s_tex;                  /* by handle */
static int                    s_captex;
static tpool                  s_pool[NCLS];

/* the targets: s_ms (multisampled colour) and s_dep; s_color, a picture resolved for reading back */
static ID3D12Resource        *s_ms, *s_dep, *s_color;
static int                    s_tw, s_th;
static int                    s_show, s_keep;         /* begin's */

static IDXGISwapChain3       *s_swap;
static ID3D12Resource        *s_back[NBACK];
static int                    s_sw, s_sh;
static UINT                   s_swap_flags;
static HANDLE                 s_waitable;
static int                    s_waited, s_late;       /* it has let one more through; how often it did not */
static int                    s_occluded;             /* the last present said nobody sees it */

static ID3D12Resource        *s_read;                 /* where a kept picture is copied to */
static UINT64                 s_read_size, s_read_fence;
static int                    s_read_w, s_read_h;     /* 0: none */

#define OK(x) rdrd_ok((x), #x)

static D3D12_CPU_DESCRIPTOR_HANDLE desc_cpu(UINT i)
{
    D3D12_CPU_DESCRIPTOR_HANDLE h = s_heap_cpu;
    h.ptr += (SIZE_T)i * s_inc;
    return h;
}

static void transition(ID3D12GraphicsCommandList *l, ID3D12Resource *r, D3D12_RESOURCE_STATES from,
                       D3D12_RESOURCE_STATES to, D3D12_RESOURCE_BARRIER *out)
{
    D3D12_RESOURCE_BARRIER b;
    memset(&b, 0, sizeof b);
    b.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    b.Transition.pResource = r;
    b.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
    b.Transition.StateBefore = from;
    b.Transition.StateAfter = to;
    if (out)
        *out = b;
    else
        ID3D12GraphicsCommandList_ResourceBarrier(l, 1, &b);
}

/* ---- buffers and rings ------------------------------------------------------------- */
static int buffer_make(UINT64 size, D3D12_HEAP_TYPE type, ID3D12Resource **out)
{
    D3D12_HEAP_PROPERTIES hp;
    D3D12_RESOURCE_DESC d;
    memset(&hp, 0, sizeof hp);
    hp.Type = type;
    memset(&d, 0, sizeof d);
    d.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    d.Width = size;
    d.Height = d.DepthOrArraySize = d.MipLevels = 1;
    d.SampleDesc.Count = 1;
    d.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    return OK(ID3D12Device_CreateCommittedResource(s_dev, &hp, D3D12_HEAP_FLAG_NONE, &d,
                                                   type == D3D12_HEAP_TYPE_READBACK ? D3D12_RESOURCE_STATE_COPY_DEST
                                                                                    : D3D12_RESOURCE_STATE_GENERIC_READ,
                                                   NULL, &IID_ID3D12Resource, (void **)out));
}

static int ring_make(ring *r, UINT64 size)
{
    static const D3D12_RANGE none = { 0, 0 };         /* (it is never read) */
    void *m = NULL;
    memset(r, 0, sizeof *r);
    if (!buffer_make(size, D3D12_HEAP_TYPE_UPLOAD, &r->buf))
        return 0;
    if (!OK(ID3D12Resource_Map(r->buf, 0, &none, &m))) {
        REL(r->buf);
        return 0;
    }
    r->map = (uint8_t *)m;
    r->gpu = ID3D12Resource_GetGPUVirtualAddress(r->buf);
    r->size = size;
    return 1;
}

/* what the picture being made, or else the last one, may still use: let go when that has finished */
static void later(void *obj)
{
    fslot *f = &s_slot[s_open ? s_cur : (s_cur + NF - 1) % NF];
    f->rel = (IUnknown **)rdrd_room(f->rel, &f->caprel, f->nrel + 1, sizeof *f->rel);
    f->rel[f->nrel++] = (IUnknown *)obj;
}

/* Room for n bytes in one of the picture's rings: the offset, or -1 when there is no memory
 * for it. *anew: the ring is another, of twice the size. */
static int64_t ring_take(ring *r, UINT64 n, UINT64 align, int *anew)
{
    UINT64 o = (r->used + align - 1) / align * align;
    if (o + n > r->size) {
        ring big;
        UINT64 size = r->size * 2;
        while (size < n)
            size *= 2;
        if (!ring_make(&big, size))
            return -1;
        later(r->buf);
        *r = big;
        *anew = 1;
        o = 0;
    }
    r->used = o + n;
    return (int64_t)o;
}

/* ---- fences and pictures ------------------------------------------------------------ */
static void fence_wait(UINT64 v)
{
    if (v && ID3D12Fence_GetCompletedValue(s_fence) < v &&
        SUCCEEDED(ID3D12Fence_SetEventOnCompletion(s_fence, v, s_event)))
        WaitForSingleObject(s_event, INFINITE);
}

static void gpu_idle(void)
{
    if (s_queue && s_fence && SUCCEEDED(ID3D12CommandQueue_Signal(s_queue, s_fence, s_fval + 1)))
        fence_wait(++s_fval);
}

/* what the card holds of a texture, let go */
static void tex_release(tex12 *t)
{
    if (!t->res)
        return;
    REL(t->res);
    if (t->cls >= 0)
        s_pool[t->cls].free[s_pool[t->cls].nfree++] = t->slot;
    s_desc_free = (UINT *)rdrd_room(s_desc_free, &s_capdesc_free, s_ndesc_free + 1, sizeof *s_desc_free);
    s_desc_free[s_ndesc_free++] = t->desc;
}

static void reap(fslot *f)
{
    int i;
    for (i = 0; i < f->ndead; i++)
        tex_release(&f->dead[i]);
    for (i = 0; i < f->nrel; i++)
        REL(f->rel[i]);
    f->ndead = f->nrel = 0;
}

/* the next picture's slot, once the card has finished with the one that had it */
static void slot_open(void)
{
    fslot *f = &s_slot[s_cur];
    if (s_open)
        return;
    fence_wait(f->fence);
    reap(f);
    f->vtx.used = f->cb.used = f->stage.used = 0;
    OK(ID3D12CommandAllocator_Reset(f->alloc));
    OK(ID3D12CommandAllocator_Reset(f->up_alloc));
    s_open = 1;
}

/* the picture's commands, its uploads first, to the card; the next slot is next */
static void submit(void)
{
    ID3D12CommandList *l[2];
    UINT n = 0;
    if (s_up_rec) {
        if (s_nupb)
            ID3D12GraphicsCommandList_ResourceBarrier(s_up, (UINT)s_nupb, s_upb);
        s_nupb = 0;
        s_up_rec = 0;
        if (OK(ID3D12GraphicsCommandList_Close(s_up)))
            l[n++] = (ID3D12CommandList *)s_up;
    }
    if (OK(ID3D12GraphicsCommandList_Close(s_list)))
        l[n++] = (ID3D12CommandList *)s_list;
    if (n)
        ID3D12CommandQueue_ExecuteCommandLists(s_queue, n, l);
    OK(ID3D12CommandQueue_Signal(s_queue, s_fence, ++s_fval));
    s_slot[s_cur].fence = s_fval;
    s_cur = (s_cur + 1) % NF;
    s_open = 0;
}

/* ---- textures ---------------------------------------------------------------------- */
static int pool_take(int c, ID3D12Heap **heap, UINT64 *off, uint32_t *slot)
{
    tpool *p = &s_pool[c];
    uint32_t s;
    if (!p->nfree) {
        D3D12_HEAP_DESC hd;
        ID3D12Heap *h;
        int n = (int)(POOL_HEAP / k_cls[c]), i;
        memset(&hd, 0, sizeof hd);
        hd.SizeInBytes = POOL_HEAP;
        hd.Properties.Type = D3D12_HEAP_TYPE_DEFAULT;
        hd.Alignment = D3D12_DEFAULT_RESOURCE_PLACEMENT_ALIGNMENT;
        hd.Flags = D3D12_HEAP_FLAG_ALLOW_ONLY_NON_RT_DS_TEXTURES;
        if (!OK(ID3D12Device_CreateHeap(s_dev, &hd, &IID_ID3D12Heap, (void **)&h)))
            return 0;
        p->heaps = (ID3D12Heap **)rdrd_room(p->heaps, &p->capheaps, p->nheaps + 1, sizeof *p->heaps);
        p->free = (uint32_t *)rdrd_room(p->free, &p->capfree, (p->nheaps + 1) * n, sizeof *p->free);
        for (i = n - 1; i >= 0; i--)
            p->free[p->nfree++] = ((uint32_t)p->nheaps << 16) | (uint32_t)i;
        p->heaps[p->nheaps++] = h;
    }
    s = p->free[--p->nfree];
    *heap = p->heaps[s >> 16];
    *off = (UINT64)(s & 0xFFFF) * k_cls[c];
    *slot = s;
    return 1;
}

static void up_begin(void)
{
    if (s_up_rec)
        return;
    slot_open();
    OK(ID3D12GraphicsCommandList_Reset(s_up, s_slot[s_cur].up_alloc, NULL));
    s_up_rec = 1;
}

static int d12_texture(int idx, const uint8_t *rgba, int w, int h)
{
    const UINT pitch = ((UINT)w * 4 + 255) & ~255u;
    tex12 t;
    D3D12_RESOURCE_DESC d;
    D3D12_RESOURCE_ALLOCATION_INFO ai;
    D3D12_SHADER_RESOURCE_VIEW_DESC sd;
    D3D12_TEXTURE_COPY_LOCATION src, dst;
    int64_t off;
    int c, y, anew = 0;
    if (!s_ndesc_free && s_ndesc == DESCS)
        return 0;
    up_begin();
    if ((off = ring_take(&s_slot[s_cur].stage, (UINT64)pitch * (UINT64)h, 512, &anew)) < 0)
        return 0;
    memset(&t, 0, sizeof t);
    t.cls = -1;
    memset(&d, 0, sizeof d);
    d.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
    d.Alignment = D3D12_SMALL_RESOURCE_PLACEMENT_ALIGNMENT;
    d.Width = (UINT64)w;
    d.Height = (UINT)h;
    d.DepthOrArraySize = 1;
    d.MipLevels = 1;
    d.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    d.SampleDesc.Count = 1;
    d.Layout = D3D12_TEXTURE_LAYOUT_UNKNOWN;
    s_dev->lpVtbl->GetResourceAllocationInfo(s_dev, &ai, 0, 1, &d);
    if (ai.Alignment != D3D12_SMALL_RESOURCE_PLACEMENT_ALIGNMENT) {   /* too big to be small */
        d.Alignment = 0;
        s_dev->lpVtbl->GetResourceAllocationInfo(s_dev, &ai, 0, 1, &d);
    }
    for (c = 0; c < NCLS; c++)
        if (ai.SizeInBytes <= k_cls[c] && ai.Alignment && k_cls[c] % ai.Alignment == 0)
            break;
    if (c < NCLS) {
        ID3D12Heap *heap;
        UINT64 hoff;
        if (!pool_take(c, &heap, &hoff, &t.slot))
            return 0;
        if (!OK(ID3D12Device_CreatePlacedResource(s_dev, heap, hoff, &d, D3D12_RESOURCE_STATE_COPY_DEST, NULL,
                                                  &IID_ID3D12Resource, (void **)&t.res))) {
            s_pool[c].free[s_pool[c].nfree++] = t.slot;
            return 0;
        }
        t.cls = c;
    } else {
        D3D12_HEAP_PROPERTIES hp;
        memset(&hp, 0, sizeof hp);
        hp.Type = D3D12_HEAP_TYPE_DEFAULT;
        d.Alignment = 0;
        if (!OK(ID3D12Device_CreateCommittedResource(s_dev, &hp, D3D12_HEAP_FLAG_NONE, &d,
                                                     D3D12_RESOURCE_STATE_COPY_DEST, NULL, &IID_ID3D12Resource,
                                                     (void **)&t.res)))
            return 0;
    }
    t.desc = s_ndesc_free ? s_desc_free[--s_ndesc_free] : s_ndesc++;
    for (y = 0; y < h; y++)
        memcpy(s_slot[s_cur].stage.map + off + (size_t)y * pitch, rgba + (size_t)y * (size_t)w * 4, (size_t)w * 4);
    memset(&src, 0, sizeof src);
    src.pResource = s_slot[s_cur].stage.buf;
    src.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
    src.PlacedFootprint.Offset = (UINT64)off;
    src.PlacedFootprint.Footprint.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    src.PlacedFootprint.Footprint.Width = (UINT)w;
    src.PlacedFootprint.Footprint.Height = (UINT)h;
    src.PlacedFootprint.Footprint.Depth = 1;
    src.PlacedFootprint.Footprint.RowPitch = pitch;
    memset(&dst, 0, sizeof dst);
    dst.pResource = t.res;
    dst.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
    ID3D12GraphicsCommandList_CopyTextureRegion(s_up, &dst, 0, 0, 0, &src, NULL);
    s_upb = (D3D12_RESOURCE_BARRIER *)rdrd_room(s_upb, &s_capupb, s_nupb + 1, sizeof *s_upb);
    transition(NULL, t.res, D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE,
               &s_upb[s_nupb++]);
    memset(&sd, 0, sizeof sd);
    sd.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    sd.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
    sd.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
    sd.Texture2D.MipLevels = 1;
    ID3D12Device_CreateShaderResourceView(s_dev, t.res, &sd, desc_cpu(t.desc));
    s_tex = (tex12 *)rdrd_room(s_tex, &s_captex, idx + 1, sizeof *s_tex);
    s_tex[idx] = t;
    return 1;
}

static void d12_texture_free(int tex)
{
    fslot *f = &s_slot[s_open ? s_cur : (s_cur + NF - 1) % NF];   /* (the last that may read it) */
    f->dead = (tex12 *)rdrd_room(f->dead, &f->capdead, f->ndead + 1, sizeof *f->dead);
    f->dead[f->ndead++] = s_tex[tex];
    memset(&s_tex[tex], 0, sizeof s_tex[tex]);
}

/* ---- targets ------------------------------------------------------------------------- */
static void targets_destroy(void)
{
    if (s_ms || s_dep || s_color)
        gpu_idle();
    REL(s_ms);
    REL(s_dep);
    REL(s_color);
    s_tw = s_th = 0;
}

static int target(int w, int h, DXGI_FORMAT fmt, UINT samples, D3D12_RESOURCE_FLAGS flags, D3D12_RESOURCE_STATES state,
                  const D3D12_CLEAR_VALUE *cv, ID3D12Resource **out)
{
    D3D12_HEAP_PROPERTIES hp;
    D3D12_RESOURCE_DESC d;
    memset(&hp, 0, sizeof hp);
    hp.Type = D3D12_HEAP_TYPE_DEFAULT;
    memset(&d, 0, sizeof d);
    d.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
    d.Width = (UINT64)w;
    d.Height = (UINT)h;
    d.DepthOrArraySize = 1;
    d.MipLevels = 1;
    d.Format = fmt;
    d.SampleDesc.Count = samples;
    d.Layout = D3D12_TEXTURE_LAYOUT_UNKNOWN;
    d.Flags = flags;
    return OK(ID3D12Device_CreateCommittedResource(s_dev, &hp, D3D12_HEAP_FLAG_NONE, &d, state, cv, &IID_ID3D12Resource,
                                                   (void **)out));
}

static int targets_make(int w, int h)
{
    D3D12_CLEAR_VALUE cv;
    targets_destroy();
    memset(&cv, 0, sizeof cv);
    cv.Format = FMT;
    cv.Color[3] = 1.0f;
    if (!target(w, h, FMT, SAMPLES, D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET, D3D12_RESOURCE_STATE_RENDER_TARGET, &cv, &s_ms))
        return 0;
    memset(&cv, 0, sizeof cv);
    cv.Format = DFMT;
    cv.DepthStencil.Depth = 1.0f;
    if (!target(w, h, DFMT, SAMPLES, D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL | D3D12_RESOURCE_FLAG_DENY_SHADER_RESOURCE,
                D3D12_RESOURCE_STATE_DEPTH_WRITE, &cv, &s_dep)) {
        targets_destroy();
        return 0;
    }
    ID3D12Device_CreateRenderTargetView(s_dev, s_ms, NULL, s_rtv);
    ID3D12Device_CreateDepthStencilView(s_dev, s_dep, NULL, s_dsv);
    s_tw = w;
    s_th = h;
    return 1;
}

/* ---- pipelines ------------------------------------------------------------------------- */
/* rdr_mode's mode; slope: a decal's depth bias by its slope */
static ID3D12PipelineState *make_pso(int mode, float slope)
{
    static const D3D12_INPUT_ELEMENT_DESC ie[3] = {
        { "POSITION", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, offsetof(RdrVtx, x), D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
        { "TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, offsetof(RdrVtx, s), D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
        { "COLOR", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, offsetof(RdrVtx, r), D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
    };
    const int b = mode >> 3, test = (mode >> 2) & 1, write = (mode >> 1) & 1, decal = mode & 1;
    D3D12_GRAPHICS_PIPELINE_STATE_DESC d;
    D3D12_RENDER_TARGET_BLEND_DESC *rt = &d.BlendState.RenderTarget[0];
    ID3D12PipelineState *p = NULL;
    memset(&d, 0, sizeof d);
    d.pRootSignature = s_rs;
    d.VS.pShaderBytecode = s_vs;
    d.VS.BytecodeLength = s_vsn;
    d.PS.pShaderBytecode = s_ps;
    d.PS.BytecodeLength = s_psn;
    d.InputLayout.pInputElementDescs = ie;
    d.InputLayout.NumElements = 3;
    d.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
    d.NumRenderTargets = 1;
    d.RTVFormats[0] = FMT;
    d.DSVFormat = DFMT;
    d.SampleDesc.Count = SAMPLES;
    d.SampleMask = UINT_MAX;
    d.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID;
    d.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;  /* the drawer culls */
    d.RasterizerState.DepthClipEnable = FALSE;          /* (the drawer has clipped) */
    d.RasterizerState.MultisampleEnable = TRUE;
    if (decal) {
        d.RasterizerState.DepthBias = RDR_DECAL_UNITS;
        d.RasterizerState.SlopeScaledDepthBias = slope;
    }
    d.DepthStencilState.DepthEnable = TRUE;
    d.DepthStencilState.DepthWriteMask = write ? D3D12_DEPTH_WRITE_MASK_ALL : D3D12_DEPTH_WRITE_MASK_ZERO;
    d.DepthStencilState.DepthFunc = !test ? D3D12_COMPARISON_FUNC_ALWAYS
                                  : decal ? D3D12_COMPARISON_FUNC_LESS_EQUAL : D3D12_COMPARISON_FUNC_LESS;
    d.BlendState.AlphaToCoverageEnable = b == 4;        /* a texture's edges */
    rt->SrcBlend = rt->SrcBlendAlpha = D3D12_BLEND_ONE;
    rt->DestBlend = rt->DestBlendAlpha = D3D12_BLEND_ZERO;
    rt->BlendOp = rt->BlendOpAlpha = D3D12_BLEND_OP_ADD;
    rt->LogicOp = D3D12_LOGIC_OP_NOOP;
    rt->RenderTargetWriteMask = b == RDR_BLEND_MEM ? 0 : D3D12_COLOR_WRITE_ENABLE_ALL;
    if (b == RDR_BLEND_ALPHA || b == RDR_BLEND_ADD) {
        rt->BlendEnable = TRUE;
        rt->SrcBlend = D3D12_BLEND_SRC_ALPHA;
        rt->DestBlend = b == RDR_BLEND_ADD ? D3D12_BLEND_ONE : D3D12_BLEND_INV_SRC_ALPHA;
        rt->SrcBlendAlpha = D3D12_BLEND_ZERO;           /* the target's alpha is kept */
        rt->DestBlendAlpha = D3D12_BLEND_ONE;
    }
    if (FAILED(ID3D12Device_CreateGraphicsPipelineState(s_dev, &d, &IID_ID3D12PipelineState, (void **)&p))) {
        static volatile LONG told;
        if (!InterlockedExchange(&told, 1))
            fprintf(stderr, "rdr: no pipeline for mode %d\n", mode);
        return NULL;
    }
    return p;
}

/* a pipeline, made now if the thread making them all has not come to it yet (whichever is
 * second lets its own go, as does one whose depth bias is no longer the picture's) */
static ID3D12PipelineState *pso_for(int mode)
{
    ID3D12PipelineState *p = s_pso[mode];
    float slope;
    if (p)
        return p;
    AcquireSRWLockExclusive(&s_pso_lock);
    slope = s_slope;
    ReleaseSRWLockExclusive(&s_pso_lock);
    p = make_pso(mode, slope);
    AcquireSRWLockExclusive(&s_pso_lock);
    if (p && !s_pso[mode] && (!(mode & 1) || slope == s_slope)) {
        s_pso[mode] = p;
        p = NULL;
    }
    ReleaseSRWLockExclusive(&s_pso_lock);
    REL(p);
    return s_pso[mode];
}

/* every pipeline made ahead, so that no picture waits for the driver to compile one */
static DWORD WINAPI pso_warm(void *arg)
{
    int m;
    (void)arg;
    for (m = 0; m < RDR_MODES && !s_warm_stop; m++)
        pso_for(m);
    return 0;
}

/* the decals' pipelines for pictures of another height */
static void slope_set(float slope)
{
    int m;
    if (slope == s_slope)
        return;
    AcquireSRWLockExclusive(&s_pso_lock);
    s_slope = slope;
    for (m = 1; m < RDR_MODES; m += 2)
        if (s_pso[m]) {
            later(s_pso[m]);
            s_pso[m] = NULL;
        }
    ReleaseSRWLockExclusive(&s_pso_lock);
}

static int make_root(void)
{
    D3D12_DESCRIPTOR_RANGE range[NTEX];
    D3D12_ROOT_PARAMETER p[1 + NTEX];
    D3D12_ROOT_SIGNATURE_DESC rd;
    ID3DBlob *blob = NULL, *err = NULL;
    HRESULT hr;
    int k;
    memset(range, 0, sizeof range);
    memset(p, 0, sizeof p);
    p[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV;      /* b0: the draw's state */
    p[0].ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;
    for (k = 0; k < NTEX; k++) {                             /* t0, t1: a table of one each */
        range[k].RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
        range[k].NumDescriptors = 1;
        range[k].BaseShaderRegister = (UINT)k;
        p[1 + k].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
        p[1 + k].DescriptorTable.NumDescriptorRanges = 1;
        p[1 + k].DescriptorTable.pDescriptorRanges = &range[k];
        p[1 + k].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
    }
    memset(&rd, 0, sizeof rd);
    rd.NumParameters = 1 + NTEX;
    rd.pParameters = p;
    rd.Flags = D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT;
    hr = p_serialize(&rd, D3D_ROOT_SIGNATURE_VERSION_1, &blob, &err);
    if (FAILED(hr)) {
        fprintf(stderr, "rdr: root signature: %s\n", err ? (const char *)ID3D10Blob_GetBufferPointer(err) : "?");
        REL(err);
        return 0;
    }
    REL(err);
    hr = ID3D12Device_CreateRootSignature(s_dev, 0, ID3D10Blob_GetBufferPointer(blob), ID3D10Blob_GetBufferSize(blob),
                                          &IID_ID3D12RootSignature, (void **)&s_rs);
    REL(blob);
    return rdrd_ok(hr, "CreateRootSignature");
}

/* ---- the window ---------------------------------------------------------------------- */
static void back_release(void)
{
    int i;
    for (i = 0; i < NBACK; i++)
        REL(s_back[i]);
}

static int back_get(void)
{
    int i;
    for (i = 0; i < NBACK; i++)
        if (!OK(IDXGISwapChain3_GetBuffer(s_swap, (UINT)i, &IID_ID3D12Resource, (void **)&s_back[i])))
            return 0;
    return 1;
}

static void swap_destroy(void)
{
    if (!s_swap)
        return;
    gpu_idle();
    back_release();
    if (s_waitable)
        CloseHandle(s_waitable);
    s_waitable = NULL;
    REL(s_swap);
}

static int swap_make(int w, int h)
{
    DXGI_SWAP_CHAIN_DESC1 d;
    IDXGISwapChain1 *sc1 = NULL;
    HRESULT hr;
    memset(&d, 0, sizeof d);
    d.Width = (UINT)w;
    d.Height = (UINT)h;
    d.Format = FMT;
    d.SampleDesc.Count = 1;
    d.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    d.BufferCount = NBACK;
    d.Scaling = DXGI_SCALING_NONE;                    /* (while it is resized: never stretched) */
    d.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
    d.AlphaMode = DXGI_ALPHA_MODE_IGNORE;
    d.Flags = DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT;
    hr = IDXGIFactory4_CreateSwapChainForHwnd(s_factory, (IUnknown *)s_queue, (HWND)s_hwnd, &d, NULL, NULL, &sc1);
    if (!rdrd_ok(hr, "CreateSwapChainForHwnd"))
        return 0;
    hr = IDXGISwapChain1_QueryInterface(sc1, &IID_IDXGISwapChain3, (void **)&s_swap);
    REL(sc1);
    if (!rdrd_ok(hr, "IDXGISwapChain3"))
        return 0;
    IDXGIFactory4_MakeWindowAssociation(s_factory, (HWND)s_hwnd, DXGI_MWA_NO_ALT_ENTER);   /* the host's Alt+Enter */
    s_swap_flags = d.Flags;
    OK(IDXGISwapChain3_SetMaximumFrameLatency(s_swap, 2));
    s_waitable = IDXGISwapChain3_GetFrameLatencyWaitableObject(s_swap);
    s_waited = s_late = s_occluded = 0;
    s_sw = w;
    s_sh = h;
    if (!back_get()) {
        swap_destroy();
        return 0;
    }
    return 1;
}

static int swap_resize(int w, int h)
{
    gpu_idle();
    back_release();
    if (!OK(IDXGISwapChain3_ResizeBuffers(s_swap, NBACK, (UINT)w, (UINT)h, FMT, s_swap_flags)) || !back_get()) {
        swap_destroy();
        return 0;
    }
    s_sw = w;
    s_sh = h;
    return 1;
}

static int d12_wait(int w, int h)
{
    if (!s_swap) {
        if (!swap_make(w, h))
            return 0;
    } else if ((w != s_sw || h != s_sh) && !swap_resize(w, h)) {
        return 0;
    }
    if (s_occluded) {                                 /* (the screen is locked, or another's) */
        if (IDXGISwapChain3_Present(s_swap, 0, DXGI_PRESENT_TEST) == DXGI_STATUS_OCCLUDED)
            return 0;
        s_occluded = 0;
    }
    slot_open();                                      /* (what waits for the card waits here too, not in begin) */
    if (s_waitable && !s_waited) {
        /* (after a second of nothing it is presented to all the same) */
        if (WaitForSingleObjectEx(s_waitable, SHOW_MS, FALSE) != WAIT_OBJECT_0 && ++s_late < 1000 / SHOW_MS)
            return 0;
        s_waited = 1;
        s_late = 0;
    }
    return 1;
}

/* ---- start-up ------------------------------------------------------------------------ */
static void d12_release(void)
{
    int i, j;
    if (s_warm) {
        s_warm_stop = 1;
        WaitForSingleObject(s_warm, INFINITE);
        CloseHandle(s_warm);
        s_warm = NULL;
        s_warm_stop = 0;
    }
    gpu_idle();
    swap_destroy();
    targets_destroy();
    for (i = 0; i < NF; i++) {
        fslot *f = &s_slot[i];
        reap(f);
        free(f->dead);
        free(f->rel);
        REL(f->vtx.buf);
        REL(f->cb.buf);
        REL(f->stage.buf);
        REL(f->alloc);
        REL(f->up_alloc);
        memset(f, 0, sizeof *f);
    }
    for (i = 0; i < s_captex; i++)
        tex_release(&s_tex[i]);
    free(s_tex);
    s_tex = NULL;
    s_captex = 0;
    for (i = 0; i < NCLS; i++) {
        for (j = 0; j < s_pool[i].nheaps; j++)
            REL(s_pool[i].heaps[j]);
        free(s_pool[i].heaps);
        free(s_pool[i].free);
        memset(&s_pool[i], 0, sizeof s_pool[i]);
    }
    s_ndesc = 0;
    s_ndesc_free = 0;
    for (i = 0; i < RDR_MODES; i++)
        if (s_pso[i]) {
            ID3D12PipelineState_Release(s_pso[i]);
            s_pso[i] = NULL;
        }
    REL(s_rs);
    REL(s_list);
    REL(s_up);
    REL(s_heap);
    REL(s_rtvh);
    REL(s_dsvh);
    REL(s_read);
    s_read_size = 0;
    s_read_w = s_read_h = 0;
    REL(s_fence);
    s_fval = 0;
    REL(s_queue);
    REL(s_dev);
    REL(s_factory);
    if (s_event)
        CloseHandle(s_event);
    s_event = NULL;
    free(s_vs);
    free(s_ps);
    s_vs = s_ps = NULL;
    s_cur = s_open = s_up_rec = s_nupb = 0;
}

static int make_device(char *gpu, int ngpu)
{
    IDXGIAdapter1 *ad = NULL;
    UINT i;
    if (FAILED(CreateDXGIFactory1(&IID_IDXGIFactory4, (void **)&s_factory)))
        return 0;
    for (i = 0; SUCCEEDED(IDXGIFactory4_EnumAdapters1(s_factory, i, &ad)); i++) {
        DXGI_ADAPTER_DESC1 desc;
        memset(&desc, 0, sizeof desc);
        IDXGIAdapter1_GetDesc1(ad, &desc);
        if (!(desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) &&
            SUCCEEDED(p_create((IUnknown *)ad, D3D_FEATURE_LEVEL_11_0, &IID_ID3D12Device, (void **)&s_dev))) {
            WideCharToMultiByte(CP_UTF8, 0, desc.Description, -1, gpu, ngpu, NULL, NULL);
            REL(ad);
            return 1;
        }
        REL(ad);
    }
    return 0;
}

static int make_heap(D3D12_DESCRIPTOR_HEAP_TYPE type, UINT n, D3D12_DESCRIPTOR_HEAP_FLAGS flags,
                     ID3D12DescriptorHeap **heap, D3D12_CPU_DESCRIPTOR_HANDLE *cpu)
{
    D3D12_DESCRIPTOR_HEAP_DESC hd;
    memset(&hd, 0, sizeof hd);
    hd.Type = type;
    hd.NumDescriptors = n;
    hd.Flags = flags;
    if (!OK(ID3D12Device_CreateDescriptorHeap(s_dev, &hd, &IID_ID3D12DescriptorHeap, (void **)heap)))
        return 0;
    (*heap)->lpVtbl->GetCPUDescriptorHandleForHeapStart(*heap, cpu);
    return 1;
}

static int d12_init(void *hwnd, int w, int h, char *gpu, int ngpu)
{
    HMODULE m = LoadLibraryA("d3d12.dll");
    D3D12_COMMAND_QUEUE_DESC qd;
    D3D12_FEATURE_DATA_MULTISAMPLE_QUALITY_LEVELS ms;
    int i;
    if (!m)
        return 0;
    p_create = (PFN_D3D12_CREATE_DEVICE)(void *)GetProcAddress(m, "D3D12CreateDevice");
    p_serialize = (PFN_D3D12_SERIALIZE_ROOT_SIGNATURE)(void *)GetProcAddress(m, "D3D12SerializeRootSignature");
    if (!p_create || !p_serialize)
        return 0;
    if (d3dc_debug()) {
        PFN_D3D12_GET_DEBUG_INTERFACE gd = (PFN_D3D12_GET_DEBUG_INTERFACE)(void *)GetProcAddress(m, "D3D12GetDebugInterface");
        ID3D12Debug *dbg = NULL;
        if (gd && SUCCEEDED(gd(&IID_ID3D12Debug, (void **)&dbg))) {
            ID3D12Debug_EnableDebugLayer(dbg);
            REL(dbg);
        }
    }
    s_hwnd = hwnd;
    if (!make_device(gpu, ngpu))
        return 0;
    memset(&ms, 0, sizeof ms);
    ms.Format = FMT;
    ms.SampleCount = SAMPLES;
    if (FAILED(ID3D12Device_CheckFeatureSupport(s_dev, D3D12_FEATURE_MULTISAMPLE_QUALITY_LEVELS, &ms, sizeof ms)) ||
        !ms.NumQualityLevels) {
        fprintf(stderr, "rdr: %s cannot multisample 4x\n", gpu);
        return 0;
    }
    memset(&qd, 0, sizeof qd);
    qd.Type = D3D12_COMMAND_LIST_TYPE_DIRECT;
    if (!OK(ID3D12Device_CreateCommandQueue(s_dev, &qd, &IID_ID3D12CommandQueue, (void **)&s_queue)) ||
        !OK(ID3D12Device_CreateFence(s_dev, 0, D3D12_FENCE_FLAG_NONE, &IID_ID3D12Fence, (void **)&s_fence)) ||
        !(s_event = CreateEventA(NULL, FALSE, FALSE, NULL)))
        return 0;
    for (i = 0; i < NF; i++) {
        fslot *f = &s_slot[i];
        if (!OK(ID3D12Device_CreateCommandAllocator(s_dev, D3D12_COMMAND_LIST_TYPE_DIRECT, &IID_ID3D12CommandAllocator,
                                                    (void **)&f->alloc)) ||
            !OK(ID3D12Device_CreateCommandAllocator(s_dev, D3D12_COMMAND_LIST_TYPE_DIRECT, &IID_ID3D12CommandAllocator,
                                                    (void **)&f->up_alloc)) ||
            !ring_make(&f->vtx, VTX_RING) || !ring_make(&f->cb, CB_RING) || !ring_make(&f->stage, TEX_RING))
            return 0;
    }
    if (!OK(ID3D12Device_CreateCommandList(s_dev, 0, D3D12_COMMAND_LIST_TYPE_DIRECT, s_slot[0].alloc, NULL,
                                           &IID_ID3D12GraphicsCommandList, (void **)&s_list)) ||
        !OK(ID3D12Device_CreateCommandList(s_dev, 0, D3D12_COMMAND_LIST_TYPE_DIRECT, s_slot[0].up_alloc, NULL,
                                           &IID_ID3D12GraphicsCommandList, (void **)&s_up)))
        return 0;
    ID3D12GraphicsCommandList_Close(s_list);
    ID3D12GraphicsCommandList_Close(s_up);
    if (!make_heap(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV, DESCS, D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE, &s_heap,
                   &s_heap_cpu) ||
        !make_heap(D3D12_DESCRIPTOR_HEAP_TYPE_RTV, 1, D3D12_DESCRIPTOR_HEAP_FLAG_NONE, &s_rtvh, &s_rtv) ||
        !make_heap(D3D12_DESCRIPTOR_HEAP_TYPE_DSV, 1, D3D12_DESCRIPTOR_HEAP_FLAG_NONE, &s_dsvh, &s_dsv))
        return 0;
    s_heap->lpVtbl->GetGPUDescriptorHandleForHeapStart(s_heap, &s_heap_gpu);
    s_inc = ID3D12Device_GetDescriptorHandleIncrementSize(s_dev, D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
    if (!(s_vs = d3dc_compile(rdrd_hlsl, "vs_draw", "vs_5_0", &s_vsn)) ||
        !(s_ps = d3dc_compile(rdrd_hlsl, "ps_draw", "ps_5_0", &s_psn)) || !make_root())
        return 0;
    s_slope = rdr_decal_slope((float)h / 240);        /* (a guess: begin says) */
    if (!pso_for(0) || (hwnd && w > 0 && h > 0 && !swap_make(w, h)))
        return 0;
    if ((s_warm = CreateThread(NULL, 0, pso_warm, NULL, 0, NULL)) != NULL)
        SetThreadPriority(s_warm, THREAD_PRIORITY_BELOW_NORMAL);
    return 1;
}

/* ---- a picture ----------------------------------------------------------------------------- */
static void vertices_bind(void)
{
    D3D12_VERTEX_BUFFER_VIEW vb;                      /* the whole ring: a draw starts at its first vertex */
    vb.BufferLocation = s_slot[s_cur].vtx.gpu;
    vb.SizeInBytes = (UINT)(s_slot[s_cur].vtx.size / VSTRIDE * VSTRIDE);
    vb.StrideInBytes = VSTRIDE;
    ID3D12GraphicsCommandList_IASetVertexBuffers(s_list, 0, 1, &vb);
}

static int d12_begin(int w, int h, float slope, int show, int keep)
{
    static const float black[4] = { 0, 0, 0, 1 };
    D3D12_VIEWPORT v;
    slot_open();
    if ((w != s_tw || h != s_th) && !targets_make(w, h))
        return 0;
    if ((keep || !show) && !s_color &&
        !target(w, h, FMT, 1, D3D12_RESOURCE_FLAG_NONE, D3D12_RESOURCE_STATE_RESOLVE_DEST, NULL, &s_color))
        return 0;
    slope_set(slope);
    s_show = show;
    s_keep = keep;
    if (!OK(ID3D12GraphicsCommandList_Reset(s_list, s_slot[s_cur].alloc, NULL)))
        return 0;
    ID3D12GraphicsCommandList_SetDescriptorHeaps(s_list, 1, &s_heap);
    ID3D12GraphicsCommandList_SetGraphicsRootSignature(s_list, s_rs);
    ID3D12GraphicsCommandList_IASetPrimitiveTopology(s_list, D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    vertices_bind();
    v.TopLeftX = v.TopLeftY = 0;
    v.Width = (float)w;
    v.Height = (float)h;
    v.MinDepth = 0;
    v.MaxDepth = 1;
    ID3D12GraphicsCommandList_RSSetViewports(s_list, 1, &v);
    ID3D12GraphicsCommandList_OMSetRenderTargets(s_list, 1, &s_rtv, FALSE, &s_dsv);
    ID3D12GraphicsCommandList_ClearDepthStencilView(s_list, s_dsv, D3D12_CLEAR_FLAG_DEPTH, 1.0f, 0, 0, NULL);
    ID3D12GraphicsCommandList_ClearRenderTargetView(s_list, s_rtv, black, 0, NULL);
    return 1;
}

static int d12_fits(int n)
{
    const ring *r = &s_slot[s_cur].vtx;
    return r->used + (UINT64)n * VSTRIDE <= r->size;
}

static RdrVtx *d12_vertices(int n, uint32_t *first)
{
    int anew = 0;
    int64_t o = ring_take(&s_slot[s_cur].vtx, (UINT64)n * VSTRIDE, VSTRIDE, &anew);
    if (o < 0)
        return NULL;
    if (anew)
        vertices_bind();
    *first = (uint32_t)(o / VSTRIDE);
    return (RdrVtx *)(void *)(s_slot[s_cur].vtx.map + o);
}

static int d12_draw(const RdrdDraw *d, int changed)
{
    int k;
    if (changed & RDRD_MODE) {
        ID3D12PipelineState *p = pso_for(d->mode);
        if (!p)
            return 0;
        ID3D12GraphicsCommandList_SetPipelineState(s_list, p);
    }
    if (changed & RDRD_U) {
        ring *r = &s_slot[s_cur].cb;
        int anew = 0;
        int64_t o = ring_take(r, sizeof d->u, 256, &anew);   /* (bound by its address: another ring will do) */
        if (o < 0)
            return 0;
        memcpy(r->map + o, &d->u, sizeof d->u);
        ID3D12GraphicsCommandList_SetGraphicsRootConstantBufferView(s_list, 0, r->gpu + (UINT64)o);
    }
    if (changed & RDRD_TEX)
        for (k = 0; k < NTEX; k++) {
            D3D12_GPU_DESCRIPTOR_HANDLE g;
            g.ptr = s_heap_gpu.ptr + (UINT64)s_tex[d->tex[k]].desc * s_inc;
            ID3D12GraphicsCommandList_SetGraphicsRootDescriptorTable(s_list, (UINT)(1 + k), g);
        }
    if (changed & RDRD_SC) {
        D3D12_RECT r;
        r.left = d->sc[0];
        r.top = d->sc[1];
        r.right = d->sc[2];
        r.bottom = d->sc[3];
        ID3D12GraphicsCommandList_RSSetScissorRects(s_list, 1, &r);
    }
    ID3D12GraphicsCommandList_DrawInstanced(s_list, d->count, 1, d->first, 0);
    return 1;
}

static void d12_clear_depth(void)
{
    ID3D12GraphicsCommandList_ClearDepthStencilView(s_list, s_dsv, D3D12_CLEAR_FLAG_DEPTH, 1.0f, 0, 0, NULL);
}

/* s_color, for the processor to read */
static void read_record(void)
{
    const UINT pitch = ((UINT)s_tw * 4 + 255) & ~255u;
    const UINT64 n = (UINT64)pitch * (UINT64)s_th;
    D3D12_TEXTURE_COPY_LOCATION src, dst;
    s_read_w = s_read_h = 0;
    if (n > s_read_size) {
        gpu_idle();                                   /* (a picture before may be on its way there) */
        REL(s_read);
        s_read_size = 0;
        if (!buffer_make(n, D3D12_HEAP_TYPE_READBACK, &s_read))
            return;
        s_read_size = n;
    }
    memset(&src, 0, sizeof src);
    src.pResource = s_color;
    src.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
    memset(&dst, 0, sizeof dst);
    dst.pResource = s_read;
    dst.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
    dst.PlacedFootprint.Footprint.Format = FMT;
    dst.PlacedFootprint.Footprint.Width = (UINT)s_tw;
    dst.PlacedFootprint.Footprint.Height = (UINT)s_th;
    dst.PlacedFootprint.Footprint.Depth = 1;
    dst.PlacedFootprint.Footprint.RowPitch = pitch;
    ID3D12GraphicsCommandList_CopyTextureRegion(s_list, &dst, 0, 0, 0, &src, NULL);
    s_read_w = s_tw;
    s_read_h = s_th;
}

static int d12_end(void)
{
    const int own = s_keep || !s_show;                /* resolved into s_color first */
    ID3D12Resource *bb = s_show ? s_back[IDXGISwapChain3_GetCurrentBackBufferIndex(s_swap)] : NULL;
    HRESULT hr;
    transition(s_list, s_ms, D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_RESOLVE_SOURCE, NULL);
    if (!own) {
        transition(s_list, bb, D3D12_RESOURCE_STATE_PRESENT, D3D12_RESOURCE_STATE_RESOLVE_DEST, NULL);
        ID3D12GraphicsCommandList_ResolveSubresource(s_list, bb, 0, s_ms, 0, FMT);
        transition(s_list, bb, D3D12_RESOURCE_STATE_RESOLVE_DEST, D3D12_RESOURCE_STATE_PRESENT, NULL);
    } else {
        ID3D12GraphicsCommandList_ResolveSubresource(s_list, s_color, 0, s_ms, 0, FMT);
        transition(s_list, s_color, D3D12_RESOURCE_STATE_RESOLVE_DEST, D3D12_RESOURCE_STATE_COPY_SOURCE, NULL);
        if (bb) {
            transition(s_list, bb, D3D12_RESOURCE_STATE_PRESENT, D3D12_RESOURCE_STATE_COPY_DEST, NULL);
            ID3D12GraphicsCommandList_CopyResource(s_list, bb, s_color);
            transition(s_list, bb, D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_PRESENT, NULL);
        }
        if (s_keep)
            read_record();
        transition(s_list, s_color, D3D12_RESOURCE_STATE_COPY_SOURCE, D3D12_RESOURCE_STATE_RESOLVE_DEST, NULL);
    }
    transition(s_list, s_ms, D3D12_RESOURCE_STATE_RESOLVE_SOURCE, D3D12_RESOURCE_STATE_RENDER_TARGET, NULL);
    if (!s_keep)
        s_read_w = s_read_h = 0;
    submit();
    s_read_fence = s_fval;
    if (!bb)
        return 0;
    hr = IDXGISwapChain3_Present(s_swap, 1, 0);
    s_waited = 0;
    s_occluded = hr == DXGI_STATUS_OCCLUDED;
    return rdrd_ok(hr, "Present") && !s_occluded;
}

/* the last picture, if it was kept (it waits for the card) */
static const uint32_t *d12_pixels(int *w, int *h)
{
    const size_t pitch = ((size_t)s_read_w * 4 + 255) & ~(size_t)255;
    D3D12_RANGE rr;
    uint32_t *to;
    void *m = NULL;
    int y;
    if (!s_read_w)
        return NULL;
    fence_wait(s_read_fence);
    rr.Begin = 0;
    rr.End = pitch * (size_t)s_read_h;
    if (!(to = rdrd_pixels(s_read_w, s_read_h)) || !OK(ID3D12Resource_Map(s_read, 0, &rr, &m)))
        return NULL;
    for (y = 0; y < s_read_h; y++)                    /* BGRA = 0xAARRGGBB little-endian */
        memcpy(to + (size_t)y * (size_t)s_read_w, (const uint8_t *)m + (size_t)y * pitch, (size_t)s_read_w * 4);
    rr.End = 0;
    ID3D12Resource_Unmap(s_read, 0, &rr);
    *w = s_read_w;
    *h = s_read_h;
    return to;
}

const rdr_d3d_api rdr_d3d12_api = {
    "direct3d 12", d12_init, d12_release, d12_texture, d12_texture_free, d12_wait, d12_begin, d12_fits, d12_vertices,
    d12_draw, d12_clear_depth, d12_end, d12_pixels,
};
