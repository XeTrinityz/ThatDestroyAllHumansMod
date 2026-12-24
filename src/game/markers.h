#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "xt/unreal/ue.h"
#include "tdah.h"

namespace xt
{
    class Choice;
    class Slider;
    class Toggle;
}

// People, vehicles, pickups and places in the area, drawn over the game by the kit.
namespace tdah::markers
{
    enum class Kind
    {
        Probe,
        Enemy,
        Civilian,
        Animal,
        Vehicle,
        Pickup,
        Challenge,
        Landing,
        Count,
    };
    inline constexpr size_t Kinds = static_cast<size_t>(Kind::Count);

    // The rows of one kind. `range` is in metres and null for a kind that shows at any distance.
    struct Rows
    {
        xt::Toggle* shown = nullptr;
        xt::Slider* range = nullptr;
        xt::Choice* style = nullptr;
        // Only for kinds that can be hurt.
        xt::Toggle* health = nullptr;
    };

    // Before the first frame. In the order of Kind.
    void Use(const std::array<Rows, Kinds>& rows);

    struct Place
    {
        uint64_t key = 0;
        Kind kind{};
        std::string label;
        // One more line, like a challenge's best score.
        std::string detail;
        const char* glyph = nullptr;
        ue::FVector at;
        float metres = 0;
    };

    // Game thread. Everything in the area that isn't used up, whether its row is on or not.
    std::vector<Place> Places();

    // Game thread, every tick. Does nothing while every row is off.
    void Update();
}
