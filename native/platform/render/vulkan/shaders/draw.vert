#version 450
/* draw.vert: a vertex, in the picture's pixels times w -> Vulkan's clip space
 * (y down, depth 0..1); the same mapping as rdr_metal.m's vs. The shade is linear
 * on the screen, as the console's was; the texture coordinates are in perspective. */
#extension GL_GOOGLE_include_directive : require
#include "draw_u.glsl"
layout(location = 0) in vec4 a_pos;
layout(location = 1) in vec2 a_st;
layout(location = 2) in vec4 a_rgba;
layout(location = 0) out vec2 v_st;
layout(location = 1) noperspective out vec4 v_rgba;
layout(location = 2) out float v_w;
void main()
{
    float w = a_pos.w;
    gl_Position = vec4(a_pos.x / u.fb.x * 2.0 - w, a_pos.y / u.fb.y * 2.0 - w, (a_pos.z + w) * 0.5, w);
    v_st = a_st;
    v_rgba = a_rgba;
    v_w = w;
}
