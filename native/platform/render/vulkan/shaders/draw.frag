#version 450
/* draw.frag: the texturing, colour combiner, alpha compare and fog, for each
 * pixel: rdr_metal.m's fs, line for line. t0t, t1t: the two tiles. */
#extension GL_GOOGLE_include_directive : require
#include "draw_u.glsl"
layout(set = 1, binding = 0) uniform sampler2D t0t;
layout(set = 2, binding = 0) uniform sampler2D t1t;
layout(location = 0) in vec2 v_st;
layout(location = 1) noperspective in vec4 v_rgba;
layout(location = 2) in float v_w;
layout(location = 0) out vec4 o_col;

float noise8(vec2 p, int sd)     /* the console's random value for each pixel, 0..1, new each frame */
{
    uint h = uint(p.x) * 1973u + uint(p.y) * 9277u + uint(sd) * 26699u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return float((h ^ (h >> 16)) & 255u) / 255.0;
}

int wrapi(int i, int n, int clampv, int mirror, int mask, int cw)
{
    if (clampv != 0 && cw > 0)
        i = clamp(i, 0, cw - 1);
    if (mask > 0) {
        int m = ((i % mask) + mask) % mask;
        if (mirror != 0 && (((i < 0 ? -i - 1 : i) / mask) & 1) != 0)
            m = mask - 1 - m;
        return min(m, n - 1);
    }
    return clamp(i, 0, n - 1);
}

/* (a point-sampled texel fetches one, not four) */
vec4 texel(sampler2D t, Tile tl, vec2 st, int filt)
{
    float x = st.x * tl.org.z - tl.org.x, y = st.y * tl.org.w - tl.org.y;
    int w = tl.size.x, h = tl.size.y;
    int x0 = int(floor(x)), y0 = int(floor(y));
    int xa = wrapi(x0, w, tl.wrap.x, tl.wrap.z, tl.size.z, tl.cl.x);
    int ya = wrapi(y0, h, tl.wrap.y, tl.wrap.w, tl.size.w, tl.cl.y);
    vec4 p00 = texelFetch(t, ivec2(xa, ya), 0);
    if (filt == 0)
        return p00;
    float fx = x - floor(x), fy = y - floor(y);
    int xb = wrapi(x0 + 1, w, tl.wrap.x, tl.wrap.z, tl.size.z, tl.cl.x);
    int yb = wrapi(y0 + 1, h, tl.wrap.y, tl.wrap.w, tl.size.w, tl.cl.y);
    vec4 p10 = texelFetch(t, ivec2(xb, ya), 0), p01 = texelFetch(t, ivec2(xa, yb), 0), p11 = texelFetch(t, ivec2(xb, yb), 0);
    if (filt == 2)
        return mix(mix(p00, p10, fx), mix(p01, p11, fx), fy);
    return fx + fy < 1.0 ? p00 + fx * (p10 - p00) + fy * (p01 - p00)
                         : p11 + (1.0 - fx) * (p01 - p11) + (1.0 - fy) * (p10 - p11);
}

vec4 inp(int c, vec4 comb, vec4 t0, vec4 t1, vec4 sh)
{
    switch (c) {
    case 0: return comb;
    case 1: return t0;
    case 2: return t1;
    case 3: return u.prim;
    case 4: return sh;
    case 5: return u.env;
    case 6: return vec4(1.0);
    case 8: return vec4(0.5);
    case 11: return vec4(comb.a);
    case 12: return vec4(t0.a);
    case 13: return vec4(t1.a);
    case 14: return vec4(u.prim.a);
    case 15: return vec4(sh.a);
    case 16: return vec4(u.env.a);
    case 18: return vec4(u.plod);
    default: return vec4(0.0);
    }
}

/* how much of a pixel so far away is fog */
float fog_of(float w)
{
    float at = clamp((w - u.fog_at.x) / u.fog_at.y, 0.0, 31.0);
    int i = min(int(at), 30);
    return mix(u.fog_share[i >> 2][i & 3], u.fog_share[(i + 1) >> 2][(i + 1) & 3], at - float(i));
}

void main()
{
    vec4 t0 = vec4(0.0), t1 = vec4(0.0), comb = vec4(0.0);
    vec4 sh = clamp(v_rgba, 0.0, 1.0);     /* (a pixel an edge cuts has its middle outside) */
    if ((u.ntex & 1) != 0)
        t0 = texel(t0t, u.tile[0], v_st, u.filt);
    if ((u.ntex & 2) != 0)
        t1 = texel(t1t, u.tile[1], v_st, u.filt);
    for (int c = 0; c < u.cycle; c++) {
        ivec4 r = u.cc[c * 2], al = u.cc[c * 2 + 1];
        vec3 rgb = (inp(r.x, comb, t0, t1, sh).rgb - inp(r.y, comb, t0, t1, sh).rgb) *
                   inp(r.z, comb, t0, t1, sh).rgb + inp(r.w, comb, t0, t1, sh).rgb;
        float alpha = (inp(al.x, comb, t0, t1, sh).a - inp(al.y, comb, t0, t1, sh).a) *
                      inp(al.z, comb, t0, t1, sh).a + inp(al.w, comb, t0, t1, sh).a;
        comb = clamp(vec4(rgb, alpha), 0.0, 1.0);
    }
    if (u.alpha_cmp == 1 && comb.a < u.blendc.a) discard;
    if (u.alpha_cmp == 2 && comb.a < noise8(floor(gl_FragCoord.xy / u.scale), u.seed)) discard;
    if (u.alpha_cmp == 3 && comb.a < 0.5) discard;
    if (u.alpha_cmp == 4 && comb.a < 1.0 / 255.0) discard;
    if (u.fog_blend != 0)
        comb.rgb = mix(comb.rgb, u.fog.rgb, u.fog_at.z != 0.0 ? fog_of(v_w) : sh.a);
    if (u.balpha == 1)
        comb.a = u.fog.a;
    else if (u.balpha == 2)
        comb.a = sh.a;
    o_col = comb;
}
