#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "xt/unreal/ue.h"
#include "tdah.h"

// People, animals, vehicles and pickups by the names a player knows them by.
namespace tdah::things
{
    enum class Kind
    {
        Enemy,
        Machine,
        Civilian,
        Famous,
        Animal,
        Vehicle,
        Pickup,
        Explosive,
    };

    struct Thing
    {
        uint64_t key;
        Kind kind;
        const char* name;
        // Under /Game/Blueprints.
        const char* package;
    };
    const std::vector<Thing>& All();

    // Game thread. What to call an actor of the area.
    std::string NameOf(const ue::UObject* actor);

    // Game thread. Puts one on the ground near `at`. Null when the game wouldn't.
    ue::UObject* Spawn(const Thing& thing, const ue::FVector& at);
}
