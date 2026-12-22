/* rdr_d3d11.c: the Direct3D 11 renderer, for a Windows PC where Direct3D 12 does not start
 * (rdr_d3d_api.h; rdr_d3d.c chooses, and gathers the draws; DKR_D3D=11 forces it).
 *
 * rdr_d3d12.c's design on the immediate context. The vertices go into one large dynamic
 * buffer, mapped without overwrite while a draw is gathered, and discarded when it is full.
 * A draw's state goes into a ring of constants bound at an offset (Direct3D 11.1's constant
 * buffer offsets), or, where the driver has none, one constant buffer rewritten for each.
 * Textures are immutable, made with their pixels; the driver keeps a freed one until the
 * card is done with it.
 *
 * DXGI's flip model (or, before Windows 8, the discard swap effect), presented at each of
 * the display's refreshes, with the swap chain's waitable object where there is one. */
#define COBJMACROS
#define CINTERFACE
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <initguid.h>                  /* (the interfaces' IDs defined here: no dxguid) */
#include <d3d11_1.h>
#include <dxgi1_3.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "rdr_d3d_api.h"
#include "d3d_common.h"

#define NBACK     3                                   /* swap chain buffers (flip model) */
#define FMT       DXGI_FORMAT_B8G8R8A8_UNORM
#define DFMT      DXGI_FORMAT_D32_FLOAT
#define SAMPLES   4                                   /* multisampling: the console's edge coverage */
#define VTX_RING  (16u << 20)
#define CB_RING   (2u << 20)
#define CB_STRIDE 512                                 /* sizeof(RdrdU) to the 256 an offset needs */
#define NTEX      RDR_NTEX
#define VSTRIDE   ((UINT)sizeof(RdrVtx))
#define SHOW_MS   100                                 /* the longest the display is waited for */

#define REL(p) do { if (p) { IUnknown_Release((IUnknown *)(p)); (p) = NULL; } } while (0)

typedef struct tex11 { ID3D11Texture2D *t; ID3D11ShaderResourceView *v; } tex11;

static void                    *s_hwnd;
static ID3D11Device            *s_dev;
static ID3D11DeviceContext     *s_ctx;
static ID3D11DeviceContext1    *s_ctx1;               /* for constant buffer offsets, where there are */
static int                      s_cbofs;
static IDXGIFactory            *s_factory;

static ID3D11VertexShader      *s_vs;
static ID3D11PixelShader       *s_ps;
static ID3D11InputLayout       *s_il;
static ID3D11BlendState        *s_bs[5];              /* the blender's four, and opaque with alpha to coverage */
static ID3D11DepthStencilState *s_ds[8];              /* [test][write][decal] */
static ID3D11RasterizerState   *s_rs[2];              /* [decal]: with its depth bias */
static float                    s_slope;              /* the bias's */

static ID3D11Buffer            *s_vb, *s_cb;
static UINT                     s_vsize;              /* the vertex buffer's size */
static uint8_t                 *s_vmap;               /* it, while a draw is gathered */
static UINT                     s_vpos, s_cpos;
static int                      s_vdiscard, s_cdiscard;

static tex11                   *s_tex;                /* by handle */
static int                      s_captex;

static ID3D11Texture2D         *s_ms, *s_dep, *s_color, *s_stage;   /* s_color, s_stage: a picture kept */
static ID3D11RenderTargetView  *s_ms_rtv;
static ID3D11DepthStencilView  *s_dsv;
static int                      s_tw, s_th;
static int                      s_show, s_keep, s_kept;   /* begin's; s_stage holds the last picture */

static IDXGISwapChain          *s_swap;
static ID3D11Texture2D         *s_back;
static int                      s_sw, s_sh;
static UINT                     s_swap_flags;
static HANDLE                   s_waitable;
static int                      s_waited, s_late;     /* it has let one more through; how often it did not */
static int                      s_occluded;           /* the last present said nobody sees it */

#define OK(x) rdrd_ok((x), #x)

/* ---- textures ----------------------------------------------------------------------- */
static int d11_texture(int idx, const uint8_t *rgba, int w, int h)
{
    D3D11_TEXTURE2D_DESC d;
    D3D11_SUBRESOURCE_DATA sd;
    tex11 t = { NULL, NULL };
    memset(&d, 0, sizeof d);
    d.Width = (UINT)w;
    d.Height = (UINT)h;
    d.MipLevels = d.ArraySize = 1;
    d.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    d.SampleDesc.Count = 1;
    d.Usage = D3D11_USAGE_IMMUTABLE;
    d.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    sd.pSysMem = rgba;
    sd.SysMemPitch = (UINT)w * 4;
    sd.SysMemSlicePitch = 0;
    if (!OK(ID3D11Device_CreateTexture2D(s_dev, &d, &sd, &t.t)))
        return 0;
    if (!OK(ID3D11Device_CreateShaderResourceView(s_dev, (ID3D11Resource *)t.t, NULL, &t.v))) {
        REL(t.t);
        return 0;
    }
    s_tex = (tex11 *)rdrd_room(s_tex, &s_captex, idx + 1, sizeof *s_tex);
    s_tex[idx] = t;
    return 1;
}

static void d11_texture_free(int tex)
{
    REL(s_tex[tex].v);                                /* (the driver keeps it while the card reads it) */
    REL(s_tex[tex].t);
}

/* ---- targets ------------------------------------------------------------------------ */
static void targets_destroy(void)
{
    if (s_ctx)
        ID3D11DeviceContext_OMSetRenderTargets(s_ctx, 0, NULL, NULL);
    REL(s_ms_rtv);
    REL(s_dsv);
    REL(s_ms);
    REL(s_dep);
    REL(s_color);
    REL(s_stage);
    s_kept = 0;
    s_tw = s_th = 0;
}

static int target(int w, int h, DXGI_FORMAT fmt, UINT samples, D3D11_USAGE usage, UINT bind, UINT cpu, ID3D11Texture2D **out)
{
    D3D11_TEXTURE2D_DESC d;
    memset(&d, 0, sizeof d);
    d.Width = (UINT)w;
    d.Height = (UINT)h;
    d.MipLevels = d.ArraySize = 1;
    d.Format = fmt;
    d.SampleDesc.Count = samples;
    d.Usage = usage;
    d.BindFlags = bind;
    d.CPUAccessFlags = cpu;
    return OK(ID3D11Device_CreateTexture2D(s_dev, &d, NULL, out));
}

static int targets_make(int w, int h)
{
    targets_destroy();
    if (!target(w, h, FMT, SAMPLES, D3D11_USAGE_DEFAULT, D3D11_BIND_RENDER_TARGET, 0, &s_ms) ||
        !OK(ID3D11Device_CreateRenderTargetView(s_dev, (ID3D11Resource *)s_ms, NULL, &s_ms_rtv)) ||
        !target(w, h, DFMT, SAMPLES, D3D11_USAGE_DEFAULT, D3D11_BIND_DEPTH_STENCIL, 0, &s_dep) ||
        !OK(ID3D11Device_CreateDepthStencilView(s_dev, (ID3D11Resource *)s_dep, NULL, &s_dsv))) {
        targets_destroy();
        return 0;
    }
    s_tw = w;
    s_th = h;
    return 1;
}

/* ---- the window ---------------------------------------------------------------------- */
static void swap_destroy(void)
{
    if (!s_swap)
        return;
    REL(s_back);
    if (s_waitable)
        CloseHandle(s_waitable);
    s_waitable = NULL;
    REL(s_swap);
    ID3D11DeviceContext_Flush(s_ctx);                 /* (or the window would keep it a while) */
}

/* the swap chain's buffer to draw into (with Direct3D 11 the first is always that one) */
static int back_get(void)
{
    return OK(IDXGISwapChain_GetBuffer(s_swap, 0, &IID_ID3D11Texture2D, (void **)&s_back));
}

static int swap_make(int w, int h)
{
    IDXGIFactory2 *f2 = NULL;
    HRESULT hr = E_FAIL;
    IDXGISwapChain2 *sc2 = NULL;
    if (SUCCEEDED(IDXGIFactory_QueryInterface(s_factory, &IID_IDXGIFactory2, (void **)&f2))) {
        /* the flip model (Windows 10's discard, 8's sequential), else the discard effect */
        static const struct { DXGI_SWAP_EFFECT fx; UINT flags, n; } tries[] = {
            { DXGI_SWAP_EFFECT_FLIP_DISCARD, DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT, NBACK },
            { DXGI_SWAP_EFFECT_FLIP_DISCARD, 0, NBACK },
            { DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL, DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT, NBACK },
            { DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL, 0, NBACK },
            { DXGI_SWAP_EFFECT_DISCARD, 0, 1 },
        };
        unsigned i;
        for (i = 0; i < sizeof tries / sizeof tries[0]; i++) {
            DXGI_SWAP_CHAIN_DESC1 d;
            IDXGISwapChain1 *sc1 = NULL;
            memset(&d, 0, sizeof d);
            d.Width = (UINT)w;
            d.Height = (UINT)h;
            d.Format = FMT;
            d.SampleDesc.Count = 1;
            d.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
            d.BufferCount = tries[i].n;
            d.Scaling = tries[i].n > 1 ? DXGI_SCALING_NONE : DXGI_SCALING_STRETCH;   /* (while it is resized) */
            d.SwapEffect = tries[i].fx;
            d.AlphaMode = DXGI_ALPHA_MODE_IGNORE;
            d.Flags = tries[i].flags;
            hr = IDXGIFactory2_CreateSwapChainForHwnd(f2, (IUnknown *)s_dev, (HWND)s_hwnd, &d, NULL, NULL, &sc1);
            if (SUCCEEDED(hr)) {
                s_swap = (IDXGISwapChain *)sc1;
                s_swap_flags = d.Flags;
                break;
            }
        }
        REL(f2);
    } else {                                          /* (Windows 7 without its platform update) */
        DXGI_SWAP_CHAIN_DESC d;
        memset(&d, 0, sizeof d);
        d.BufferDesc.Width = (UINT)w;
        d.BufferDesc.Height = (UINT)h;
        d.BufferDesc.Format = FMT;
        d.SampleDesc.Count = 1;
        d.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
        d.BufferCount = 1;
        d.OutputWindow = (HWND)s_hwnd;
        d.Windowed = TRUE;
        d.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;
        hr = IDXGIFactory_CreateSwapChain(s_factory, (IUnknown *)s_dev, &d, &s_swap);
        s_swap_flags = 0;
    }
    if (!rdrd_ok(hr, "CreateSwapChain") || !s_swap)
        return 0;
    IDXGIFactory_MakeWindowAssociation(s_factory, (HWND)s_hwnd, DXGI_MWA_NO_ALT_ENTER);   /* the host's Alt+Enter */
    if ((s_swap_flags & DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT) &&
        SUCCEEDED(IDXGISwapChain_QueryInterface(s_swap, &IID_IDXGISwapChain2, (void **)&sc2))) {
        IDXGISwapChain2_SetMaximumFrameLatency(sc2, 2);
        s_waitable = IDXGISwapChain2_GetFrameLatencyWaitableObject(sc2);
        REL(sc2);
    } else {
        IDXGIDevice1 *xd = NULL;
        if (SUCCEEDED(ID3D11Device_QueryInterface(s_dev, &IID_IDXGIDevice1, (void **)&xd))) {
            IDXGIDevice1_SetMaximumFrameLatency(xd, 2);
            REL(xd);
        }
    }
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
    REL(s_back);
    if (!OK(IDXGISwapChain_ResizeBuffers(s_swap, 0, (UINT)w, (UINT)h, DXGI_FORMAT_UNKNOWN, s_swap_flags)) ||
        !back_get()) {
        swap_destroy();
        return 0;
    }
    s_sw = w;
    s_sh = h;
    return 1;
}

static int d11_wait(int w, int h)
{
    if (!s_swap) {
        if (!swap_make(w, h))
            return 0;
    } else if ((w != s_sw || h != s_sh) && !swap_resize(w, h)) {
        return 0;
    }
    if (s_occluded) {                                 /* (the screen is locked, or another's) */
        if (IDXGISwapChain_Present(s_swap, 0, DXGI_PRESENT_TEST) == DXGI_STATUS_OCCLUDED)
            return 0;
        s_occluded = 0;
    }
    /* (without the object it is Present that waits, SetMaximumFrameLatency's two on their way) */
    if (s_waitable && !s_waited) {
        /* (after a second of nothing it is presented to all the same) */
        if (WaitForSingleObjectEx(s_waitable, SHOW_MS, FALSE) != WAIT_OBJECT_0 && ++s_late < 1000 / SHOW_MS)
            return 0;
        s_waited = 1;
        s_late = 0;
    }
    return 1;
}

/* ---- start-up ------------------------------------------------------------------------- */
static void d11_release(void)
{
    int i;
    if (s_ctx) {
        if (s_vmap)
            ID3D11DeviceContext_Unmap(s_ctx, (ID3D11Resource *)s_vb, 0);
        ID3D11DeviceContext_ClearState(s_ctx);
    }
    s_vmap = NULL;
    targets_destroy();
    swap_destroy();
    for (i = 0; i < s_captex; i++) {
        REL(s_tex[i].v);
        REL(s_tex[i].t);
    }
    free(s_tex);
    s_tex = NULL;
    s_captex = 0;
    for (i = 0; i < 5; i++)
        REL(s_bs[i]);
    for (i = 0; i < 8; i++)
        REL(s_ds[i]);
    REL(s_rs[0]);
    REL(s_rs[1]);
    REL(s_vb);
    REL(s_cb);
    REL(s_il);
    REL(s_vs);
    REL(s_ps);
    REL(s_factory);
    REL(s_ctx1);
    REL(s_ctx);
    REL(s_dev);
    s_cbofs = 0;
}

static int make_device(char *gpu, int ngpu)
{
    static const D3D_FEATURE_LEVEL lv[2] = { D3D_FEATURE_LEVEL_11_1, D3D_FEATURE_LEVEL_11_0 };
    UINT flags = D3D11_CREATE_DEVICE_BGRA_SUPPORT;
    D3D_FEATURE_LEVEL got;
    D3D11_FEATURE_DATA_D3D11_OPTIONS op;
    IDXGIDevice *xd = NULL;
    IDXGIAdapter *ad = NULL;
    HRESULT hr;
    int k;
    if (d3dc_debug())
        flags |= D3D11_CREATE_DEVICE_DEBUG;
    for (k = 0; k < 2; k++) {
        hr = D3D11CreateDevice(NULL, D3D_DRIVER_TYPE_HARDWARE, NULL, flags, lv, 2, D3D11_SDK_VERSION, &s_dev, &got, &s_ctx);
        if (hr == E_INVALIDARG)                       /* (a runtime without 11.1) */
            hr = D3D11CreateDevice(NULL, D3D_DRIVER_TYPE_HARDWARE, NULL, flags, lv + 1, 1, D3D11_SDK_VERSION, &s_dev,
                                   &got, &s_ctx);
        if (SUCCEEDED(hr) || !(flags & D3D11_CREATE_DEVICE_DEBUG))
            break;
        flags &= ~(UINT)D3D11_CREATE_DEVICE_DEBUG;    /* (no debug layer installed) */
    }
    if (!rdrd_ok(hr, "D3D11CreateDevice"))
        return 0;
    if (SUCCEEDED(ID3D11Device_QueryInterface(s_dev, &IID_IDXGIDevice, (void **)&xd))) {
        if (SUCCEEDED(IDXGIDevice_GetAdapter(xd, &ad))) {
            DXGI_ADAPTER_DESC desc;
            if (SUCCEEDED(IDXGIAdapter_GetDesc(ad, &desc)))
                WideCharToMultiByte(CP_UTF8, 0, desc.Description, -1, gpu, ngpu, NULL, NULL);
            IDXGIAdapter_GetParent(ad, &IID_IDXGIFactory, (void **)&s_factory);
            REL(ad);
        }
        REL(xd);
    }
    if (!s_factory)
        return 0;
    memset(&op, 0, sizeof op);
    if (SUCCEEDED(ID3D11Device_CheckFeatureSupport(s_dev, D3D11_FEATURE_D3D11_OPTIONS, &op, sizeof op)) &&
        op.ConstantBufferOffsetting && op.MapNoOverwriteOnDynamicConstantBuffer &&
        SUCCEEDED(ID3D11DeviceContext_QueryInterface(s_ctx, &IID_ID3D11DeviceContext1, (void **)&s_ctx1)))
        s_cbofs = 1;
    return 1;
}

static int make_states(void)
{
    D3D11_BLEND_DESC bd;
    D3D11_DEPTH_STENCIL_DESC dd;
    int b, k;
    for (b = 0; b < 5; b++) {
        D3D11_RENDER_TARGET_BLEND_DESC *rt = &bd.RenderTarget[0];
        memset(&bd, 0, sizeof bd);
        bd.AlphaToCoverageEnable = b == 4;
        rt->SrcBlend = rt->SrcBlendAlpha = D3D11_BLEND_ONE;
        rt->DestBlend = rt->DestBlendAlpha = D3D11_BLEND_ZERO;
        rt->BlendOp = rt->BlendOpAlpha = D3D11_BLEND_OP_ADD;
        rt->RenderTargetWriteMask = b == RDR_BLEND_MEM ? 0 : D3D11_COLOR_WRITE_ENABLE_ALL;
        if (b == RDR_BLEND_ALPHA || b == RDR_BLEND_ADD) {
            rt->BlendEnable = TRUE;
            rt->SrcBlend = D3D11_BLEND_SRC_ALPHA;
            rt->DestBlend = b == RDR_BLEND_ADD ? D3D11_BLEND_ONE : D3D11_BLEND_INV_SRC_ALPHA;
            rt->SrcBlendAlpha = D3D11_BLEND_ZERO;     /* the target's alpha is kept */
            rt->DestBlendAlpha = D3D11_BLEND_ONE;
        }
        if (!OK(ID3D11Device_CreateBlendState(s_dev, &bd, &s_bs[b])))
            return 0;
    }
    for (k = 0; k < 8; k++) {
        int test = (k >> 2) & 1, write = (k >> 1) & 1, decal = k & 1;
        memset(&dd, 0, sizeof dd);
        dd.DepthEnable = TRUE;
        dd.DepthWriteMask = write ? D3D11_DEPTH_WRITE_MASK_ALL : D3D11_DEPTH_WRITE_MASK_ZERO;
        dd.DepthFunc = !test ? D3D11_COMPARISON_ALWAYS : decal ? D3D11_COMPARISON_LESS_EQUAL : D3D11_COMPARISON_LESS;
        if (!OK(ID3D11Device_CreateDepthStencilState(s_dev, &dd, &s_ds[k])))
            return 0;
    }
    return 1;
}

/* the decals' depth bias for a picture of this height, and the state without one */
static int slope_set(float slope)
{
    D3D11_RASTERIZER_DESC rd;
    int k;
    if (s_rs[0] && s_rs[1] && slope == s_slope)
        return 1;
    memset(&rd, 0, sizeof rd);
    rd.FillMode = D3D11_FILL_SOLID;
    rd.CullMode = D3D11_CULL_NONE;                    /* the drawer culls */
    rd.DepthClipEnable = FALSE;                       /* (the drawer has clipped) */
    rd.ScissorEnable = TRUE;
    rd.MultisampleEnable = TRUE;
    for (k = 0; k < 2; k++) {
        REL(s_rs[k]);
        rd.DepthBias = k ? RDR_DECAL_UNITS : 0;
        rd.SlopeScaledDepthBias = k ? slope : 0;
        if (!OK(ID3D11Device_CreateRasterizerState(s_dev, &rd, &s_rs[k])))
            return 0;
    }
    s_slope = slope;
    return 1;
}

static int make_vertices(UINT size)
{
    D3D11_BUFFER_DESC bd;
    ID3D11Buffer *b = NULL;
    memset(&bd, 0, sizeof bd);
    bd.ByteWidth = size;
    bd.Usage = D3D11_USAGE_DYNAMIC;
    bd.BindFlags = D3D11_BIND_VERTEX_BUFFER;
    bd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    if (!OK(ID3D11Device_CreateBuffer(s_dev, &bd, NULL, &b)))
        return 0;
    REL(s_vb);
    s_vb = b;
    s_vsize = size;
    s_vpos = 0;
    s_vdiscard = 1;
    return 1;
}

static int make_constants(void)
{
    D3D11_BUFFER_DESC bd;
    memset(&bd, 0, sizeof bd);
    bd.ByteWidth = s_cbofs ? CB_RING : CB_STRIDE;
    bd.Usage = D3D11_USAGE_DYNAMIC;
    bd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    bd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    s_cpos = 0;
    s_cdiscard = 1;
    return OK(ID3D11Device_CreateBuffer(s_dev, &bd, NULL, &s_cb));
}

static int make_shaders(void)
{
    static const D3D11_INPUT_ELEMENT_DESC ie[3] = {
        { "POSITION", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, offsetof(RdrVtx, x), D3D11_INPUT_PER_VERTEX_DATA, 0 },
        { "TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, offsetof(RdrVtx, s), D3D11_INPUT_PER_VERTEX_DATA, 0 },
        { "COLOR", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, offsetof(RdrVtx, r), D3D11_INPUT_PER_VERTEX_DATA, 0 },
    };
    size_t nv = 0, np = 0;
    void *vs = d3dc_compile(rdrd_hlsl, "vs_draw", "vs_5_0", &nv);
    void *ps = d3dc_compile(rdrd_hlsl, "ps_draw", "ps_5_0", &np);
    int ok = vs && ps && OK(ID3D11Device_CreateVertexShader(s_dev, vs, nv, NULL, &s_vs)) &&
             OK(ID3D11Device_CreateInputLayout(s_dev, ie, 3, vs, nv, &s_il)) &&
             OK(ID3D11Device_CreatePixelShader(s_dev, ps, np, NULL, &s_ps));
    free(vs);
    free(ps);
    return ok;
}

static int d11_init(void *hwnd, int w, int h, char *gpu, int ngpu)
{
    UINT q = 0;
    s_hwnd = hwnd;
    if (!make_device(gpu, ngpu))
        return 0;
    if (FAILED(ID3D11Device_CheckMultisampleQualityLevels(s_dev, FMT, SAMPLES, &q)) || !q) {
        fprintf(stderr, "rdr: %s cannot multisample 4x\n", gpu);
        return 0;
    }
    return make_states() && make_vertices(VTX_RING) && make_constants() && make_shaders() &&
           (!hwnd || w <= 0 || h <= 0 || swap_make(w, h));
}

/* ---- a picture ----------------------------------------------------------------------------- */
static void vertices_bind(void)
{
    UINT stride = VSTRIDE, off = 0;
    ID3D11DeviceContext_IASetVertexBuffers(s_ctx, 0, 1, &s_vb, &stride, &off);
}

static int d11_begin(int w, int h, float slope, int show, int keep)
{
    static const float black[4] = { 0, 0, 0, 1 };
    D3D11_VIEWPORT v;
    if ((w != s_tw || h != s_th) && !targets_make(w, h))
        return 0;
    if (keep && ((!s_color && !target(w, h, FMT, 1, D3D11_USAGE_DEFAULT, D3D11_BIND_SHADER_RESOURCE, 0, &s_color)) ||
                 (!s_stage && !target(w, h, FMT, 1, D3D11_USAGE_STAGING, 0, D3D11_CPU_ACCESS_READ, &s_stage))))
        return 0;
    if (!slope_set(slope))
        return 0;
    s_show = show;
    s_keep = keep;
    ID3D11DeviceContext_IASetInputLayout(s_ctx, s_il);
    ID3D11DeviceContext_IASetPrimitiveTopology(s_ctx, D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    vertices_bind();
    ID3D11DeviceContext_VSSetShader(s_ctx, s_vs, NULL, 0);
    ID3D11DeviceContext_PSSetShader(s_ctx, s_ps, NULL, 0);
    if (!s_cbofs) {
        ID3D11DeviceContext_VSSetConstantBuffers(s_ctx, 0, 1, &s_cb);
        ID3D11DeviceContext_PSSetConstantBuffers(s_ctx, 0, 1, &s_cb);
    }
    v.TopLeftX = v.TopLeftY = 0;
    v.Width = (float)w;
    v.Height = (float)h;
    v.MinDepth = 0;
    v.MaxDepth = 1;
    ID3D11DeviceContext_RSSetViewports(s_ctx, 1, &v);
    ID3D11DeviceContext_OMSetRenderTargets(s_ctx, 1, &s_ms_rtv, s_dsv);
    ID3D11DeviceContext_ClearDepthStencilView(s_ctx, s_dsv, D3D11_CLEAR_DEPTH, 1.0f, 0);
    ID3D11DeviceContext_ClearRenderTargetView(s_ctx, s_ms_rtv, black);
    return 1;
}

static void unmap(void)
{
    if (s_vmap)
        ID3D11DeviceContext_Unmap(s_ctx, (ID3D11Resource *)s_vb, 0);
    s_vmap = NULL;
}

static int d11_fits(int n)
{
    return s_vpos + (UINT64)n * VSTRIDE <= s_vsize;
}

static RdrVtx *d11_vertices(int n, uint32_t *first)
{
    const UINT64 bytes = (UINT64)n * VSTRIDE;
    RdrVtx *to;
    if (!d11_fits(n)) {                               /* full: from its start again, in new memory */
        unmap();
        s_vpos = 0;
        s_vdiscard = 1;
        if (bytes > s_vsize) {
            if (bytes > 1u << 30 || !make_vertices((UINT)bytes * 2))
                return NULL;
            vertices_bind();
        }
    }
    if (!s_vmap) {
        D3D11_MAPPED_SUBRESOURCE m;
        if (!OK(ID3D11DeviceContext_Map(s_ctx, (ID3D11Resource *)s_vb, 0,
                                        s_vdiscard ? D3D11_MAP_WRITE_DISCARD : D3D11_MAP_WRITE_NO_OVERWRITE, 0, &m)))
            return NULL;
        s_vmap = (uint8_t *)m.pData;
        s_vdiscard = 0;
    }
    to = (RdrVtx *)(void *)(s_vmap + s_vpos);
    *first = s_vpos / VSTRIDE;
    s_vpos += (UINT)bytes;
    return to;
}

static int constants(const RdrdU *u)
{
    D3D11_MAPPED_SUBRESOURCE m;
    D3D11_MAP how = D3D11_MAP_WRITE_DISCARD;
    if (s_cbofs) {
        if (s_cdiscard || s_cpos + CB_STRIDE > CB_RING)
            s_cpos = 0;
        else
            how = D3D11_MAP_WRITE_NO_OVERWRITE;
    }
    if (!OK(ID3D11DeviceContext_Map(s_ctx, (ID3D11Resource *)s_cb, 0, how, 0, &m)))
        return 0;
    memcpy((uint8_t *)m.pData + s_cpos, u, sizeof *u);
    ID3D11DeviceContext_Unmap(s_ctx, (ID3D11Resource *)s_cb, 0);
    if (s_cbofs) {
        UINT first = s_cpos / 16, num = CB_STRIDE / 16;
        ID3D11DeviceContext1_VSSetConstantBuffers1(s_ctx1, 0, 1, &s_cb, &first, &num);
        ID3D11DeviceContext1_PSSetConstantBuffers1(s_ctx1, 0, 1, &s_cb, &first, &num);
        s_cdiscard = 0;
        s_cpos += CB_STRIDE;
    }
    return 1;
}

static int d11_draw(const RdrdDraw *d, int changed)
{
    unmap();
    if (changed & RDRD_MODE) {
        ID3D11DeviceContext_OMSetBlendState(s_ctx, s_bs[d->mode >> 3], NULL, 0xFFFFFFFFu);
        ID3D11DeviceContext_OMSetDepthStencilState(s_ctx, s_ds[d->mode & 7], 0);
        ID3D11DeviceContext_RSSetState(s_ctx, s_rs[d->mode & 1]);
    }
    if ((changed & RDRD_U) && !constants(&d->u))
        return 0;
    if (changed & RDRD_TEX) {
        ID3D11ShaderResourceView *v[NTEX];
        int k;
        for (k = 0; k < NTEX; k++)
            v[k] = s_tex[d->tex[k]].v;
        ID3D11DeviceContext_PSSetShaderResources(s_ctx, 0, NTEX, v);
    }
    if (changed & RDRD_SC) {
        D3D11_RECT r;
        r.left = d->sc[0];
        r.top = d->sc[1];
        r.right = d->sc[2];
        r.bottom = d->sc[3];
        ID3D11DeviceContext_RSSetScissorRects(s_ctx, 1, &r);
    }
    ID3D11DeviceContext_Draw(s_ctx, d->count, d->first);
    return 1;
}

static void d11_clear_depth(void)
{
    ID3D11DeviceContext_ClearDepthStencilView(s_ctx, s_dsv, D3D11_CLEAR_DEPTH, 1.0f, 0);
}

static int d11_end(void)
{
    HRESULT hr;
    unmap();
    if (s_keep) {
        ID3D11DeviceContext_ResolveSubresource(s_ctx, (ID3D11Resource *)s_color, 0, (ID3D11Resource *)s_ms, 0, FMT);
        ID3D11DeviceContext_CopyResource(s_ctx, (ID3D11Resource *)s_stage, (ID3D11Resource *)s_color);
        if (s_show)
            ID3D11DeviceContext_CopyResource(s_ctx, (ID3D11Resource *)s_back, (ID3D11Resource *)s_color);
    } else if (s_show) {
        ID3D11DeviceContext_ResolveSubresource(s_ctx, (ID3D11Resource *)s_back, 0, (ID3D11Resource *)s_ms, 0, FMT);
    }
    s_kept = s_keep;
    if (!s_show) {
        ID3D11DeviceContext_Flush(s_ctx);             /* (to the card now) */
        return 0;
    }
    hr = IDXGISwapChain_Present(s_swap, 1, 0);
    s_waited = 0;
    s_occluded = hr == DXGI_STATUS_OCCLUDED;
    return rdrd_ok(hr, "Present") && !s_occluded;
}

/* the last picture, if it was kept (it waits for the card) */
static const uint32_t *d11_pixels(int *w, int *h)
{
    D3D11_MAPPED_SUBRESOURCE m;
    uint32_t *to;
    int y;
    if (!s_kept || !(to = rdrd_pixels(s_tw, s_th)) ||
        !OK(ID3D11DeviceContext_Map(s_ctx, (ID3D11Resource *)s_stage, 0, D3D11_MAP_READ, 0, &m)))
        return NULL;
    for (y = 0; y < s_th; y++)                        /* BGRA = 0xAARRGGBB little-endian */
        memcpy(to + (size_t)y * (size_t)s_tw, (const uint8_t *)m.pData + (size_t)y * m.RowPitch, (size_t)s_tw * 4);
    ID3D11DeviceContext_Unmap(s_ctx, (ID3D11Resource *)s_stage, 0);
    *w = s_tw;
    *h = s_th;
    return to;
}

const rdr_d3d_api rdr_d3d11_api = {
    "direct3d 11", d11_init, d11_release, d11_texture, d11_texture_free, d11_wait, d11_begin, d11_fits, d11_vertices,
    d11_draw, d11_clear_depth, d11_end, d11_pixels,
};
