#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "xt/unreal/ue.h"
#include "tdah.h"

// Areas, missions and upgrades. All on the game thread.
namespace tdah::progress
{
    struct Area
    {
        const char* name;
        // Its level, without the _Main every level ends in.
        const char* map;
    };
    const std::vector<Area>& Areas();
    // The area the player is in, or null on the mothership and in the menus.
    const Area* Here();
    // Leaves for another area. The game saves on the way.
    bool Go(const Area& area);
    bool GoMothership();

    struct Mission
    {
        uint64_t key = 0;
        // The lost mission is 13.5.
        double number = 0;
        std::string name;
        std::string about;
        const Area* area = nullptr;
        // The full path of its class.
        std::string path;
        ue::UObject* picture = nullptr;
        bool finished = false;
        // The one before it is finished.
        bool open = false;
        int optional = 0;
        int optionalDone = 0;
    };
    std::vector<Mission> Missions();
    bool Start(const Mission& mission);
    // What the running mission asks for right now, or empty between two objectives.
    std::string Objective();
    // Runs one of the game's own mission shortcuts by name.
    void Skip(std::string_view shortcut);
    // Each tick. Keeps a tutorial the shortcut set off from blocking the end of the mission.
    void Untangle();
    // Finishes the optional objectives that are open right now and returns how many. The game counts them a moment later.
    int FinishOptionals();

    struct Upgrade
    {
        uint64_t key = 0;
        std::string name;
        // What it's for, like Zap-O-Matic.
        std::string gear;
        std::string about;
        bool saucer = false;
        int cost = 0;
        ue::FName tag{};
        // The upgrade it builds on, by name, when that one is missing.
        std::string needs;
        // An owned upgrade that builds on this one, by name.
        std::string under;
        ue::UObject* picture = nullptr;
        bool owned = false;
        // Pox hasn't put it in the shop yet.
        bool hidden = false;
    };
    std::vector<Upgrade> Upgrades();
    bool Buy(const Upgrade& upgrade);
    // Takes it off again and gives its DNA back.
    bool Sell(const Upgrade& upgrade);

    ue::UObject* Quests();
    // The sprite a brush property shows.
    ue::UObject* BrushOf(const ue::UObject* object, std::string_view className, std::string_view property);
    std::string TextOf(const ue::UObject* object, std::string_view className, std::string_view property);
}
