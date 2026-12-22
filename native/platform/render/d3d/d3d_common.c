/* d3d_common.c: see d3d_common.h. */
#define WIN32_LEAN_AND_MEAN
#define COBJMACROS
#include <windows.h>
#include <d3dcompiler.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "d3d_common.h"

int d3dc_api_wanted(void)
{
    const char *e = getenv("DKR_D3D");
    if (e && !strcmp(e, "11"))
        return 11;
    if (e && !strcmp(e, "12"))
        return 12;
    return 0;
}

int d3dc_debug(void)
{
    const char *e = getenv("DKR_D3D_DEBUG");
    return e && *e && strcmp(e, "0");
}

typedef HRESULT (WINAPI *compile_fn)(LPCVOID, SIZE_T, LPCSTR, const D3D_SHADER_MACRO *, ID3DInclude *,
                                     LPCSTR, LPCSTR, UINT, UINT, ID3DBlob **, ID3DBlob **);

void *d3dc_compile(const char *src, const char *entry, const char *target, size_t *n)
{
    static compile_fn fn;
    static int tried;
    ID3DBlob *code = NULL, *err = NULL;
    void *out = NULL;
    HRESULT hr;
    if (!tried) {
        HMODULE m = LoadLibraryA("d3dcompiler_47.dll");
        tried = 1;
        if (m)
            fn = (compile_fn)(void *)GetProcAddress(m, "D3DCompile");
        if (!fn)
            fprintf(stderr, "d3d: no d3dcompiler_47.dll\n");
    }
    if (!fn)
        return NULL;
    hr = fn(src, strlen(src), entry, NULL, NULL, entry, target, D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &code, &err);
    if (FAILED(hr) || !code) {
        if (err)
            fprintf(stderr, "d3d: %s %s: %s\n", entry, target, (const char *)ID3D10Blob_GetBufferPointer(err));
        else
            fprintf(stderr, "d3d: %s %s: 0x%08lx\n", entry, target, (unsigned long)hr);
    } else {
        *n = ID3D10Blob_GetBufferSize(code);
        if ((out = malloc(*n)) != NULL)
            memcpy(out, ID3D10Blob_GetBufferPointer(code), *n);
    }
    if (code)
        ID3D10Blob_Release(code);
    if (err)
        ID3D10Blob_Release(err);
    return out;
}
