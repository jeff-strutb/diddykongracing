/* speeddrag.cpp: what holds a car back that goes faster than it can. */
#include "ds.h"

extern "C" {
#include "nitro.h"

extern fx32 fxCos(fx32 angle);          /* cosine; 0x40000 is a quarter turn */

/* @implements main:0202B3B0 ds speedGetDrag
   what is taken off a speed above the top one: once the engine's power, or as much as twice that near the top, but
   never below it; more than range above it only the engine's power. All by the share of the grip */
fx32 speedGetDrag(fx32 speed, fx32 top, fx32 range, fx32 power, fx32 grip)
{
    fx32 over, drag;

    if (speed > top + range)
        return -FX_MulFunc(power, grip);
    over = speed - top;
    drag = power + FX_MulFunc(fxCos(FX_MulFunc(FX_Div(over, range), 0x40000)), power);
    if (speed - drag < top)
        drag = over;
    return -FX_MulFunc(drag, grip);
}

}
