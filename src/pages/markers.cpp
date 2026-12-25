#include "pages/pages.h"

#include "game/markers.h"
#include "pages/common.h"
#include "xt/ui/markers.h"

namespace tdah::pages
{
    void AddMarkers()
    {
        auto& page = catalog::AddPage("Markers", "eye");
        auto& tab = catalog::AddTab(page, "General");
        const auto kind = [](const std::string& key, const char* label, const char* help, float range, bool health = false) {
            const std::string id = "markers.show." + key;
            markers::Rows rows;
            rows.shown = catalog::Make<Toggle>(id, label, help);
            Lock(*rows.shown);
            rows.range = catalog::Make<Slider>(id + "range", "Range", "How far away they show", 10.0f, 1000.0f, 10.0f, range, " m");
            rows.style = xt::markers::ShowRow(id + "style");
            rows.shown->options = {rows.range, rows.style};
            if (health)
            {
                rows.health = catalog::Make<Toggle>(id + "health", "Health", "A ring for what's left once it's hurt", true);
                rows.shown->options.push_back(rows.health);
            }
            return rows;
        };
        const auto probes = kind("probes", "Furon Probes", "The ones you haven't found", 1000);
        const auto challenges = kind("challenges", "Challenges", "Play the farm's first to open the rest", 1000);
        const auto landing = kind("landing", "Landing Sites", "Where you can call the saucer", 1000);
        const auto pickups = kind("pickups", "Pickups", "Ammo and brain stems on the ground", 150);
        const auto enemies = kind("enemies", "Enemies", "Everyone armed, turrets and mines too", 150, true);
        const auto civilians = kind("civilians", "Civilians", "Everyone else on two legs", 60, true);
        const auto animals = kind("animals", "Animals", "Cows and chickens", 100, true);
        const auto vehicles = kind("vehicles", "Vehicles", "Cars, trucks and tanks", 100, true);
        catalog::Add(tab, "Things to Find", {probes.shown, challenges.shown, landing.shown, pickups.shown}).Look("search", "emerald");
        catalog::Add(tab, "Everyone", {enemies.shown, civilians.shown, animals.shown, vehicles.shown}).Look("users", "rose");
        xt::markers::AddRows(tab, "markers.look");
        markers::Use({probes, enemies, civilians, animals, vehicles, pickups, challenges, landing});
    }
}
