#pragma once

void updateFrameRate(P b, const GraphicsConfig& c) {
    int current=read<int>(b+offsets().fpsSlot);
    // The native setter is only three instructions; a 16-byte inline hook
    // would overwrite the adjacent function. Mirror its validated store.
    if(c.active&&c.fps&&current!=c.fps){write<int>(b+offsets().fpsSlot,c.fps);current=c.fps;}
    graphicsFps=current;
}
