/* d3d_common.h: what the two Direct3D renderers (rdr_d3d11.c, rdr_d3d12.c) ask of
 * the system.
 *
 * Windows draws with Direct3D 12 where the machine has it (a D3D12 device at
 * feature level 11_0), else Direct3D 11; DKR_D3D=11 or 12 in the environment
 * forces one, and DKR_D3D_DEBUG=1 turns on the debug layer. Shaders are HLSL kept as
 * text (rdr_hlsl.h) and compiled at start-up by the system's d3dcompiler_47.dll (in
 * every Windows from 8.1 on), shader model 5.0, which both APIs take.
 *
 * Built like the OS layer: against the real Windows headers. */
#ifndef DKR_D3D_COMMON_H
#define DKR_D3D_COMMON_H
#include <stddef.h>

/* the API asked for: 11, 12, or 0 (the best the machine has) */
int d3dc_api_wanted(void);
/* 1 when the debug layer is asked for */
int d3dc_debug(void);

/* HLSL to bytecode: a malloc'd copy of the compiled shader (free() it), its
 * size in *n; NULL with the compiler's message on stderr if it fails.
 * target: "vs_5_0", "ps_5_0" */
void *d3dc_compile(const char *src, const char *entry, const char *target, size_t *n);
#endif
