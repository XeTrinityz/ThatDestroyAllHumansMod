#pragma once

#include <cstdint>

#include "xt/unreal/ue.h"
#include "tdah.h"

// The game's own pictures for the lists. The engine draws each one on a small canvas of its own and the menu shows that
// canvas, so nothing is taken out of the paks or read back from the graphics card.
namespace tdah::pictures
{
    // Game thread. What Entry::texture wants for a sprite or a texture. Null until it's drawn, so ask again.
    void* Of(uint64_t key, ue::UObject* resource);
    // Game thread, every tick.
    void Update();
}
