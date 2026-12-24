#include "pages/pages.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <fstream>
#include <mutex>
#include <optional>
#include <sstream>

#include "game/crypto.h"
#include "game/markers.h"
#include "game/progress.h"
#include "pages/common.h"
#include "xt/core/log.h"
#include "xt/core/paths.h"

namespace tdah::pages
{
    namespace
    {
        // The browser's categories. The kinds come first, in their own order.
        constexpr int SpotCategory = static_cast<int>(markers::Kinds);

        struct Spot
        {
            uint64_t key;
            std::string map;
            ue::FVector at;
            std::string name;
        };
        // Game thread, apart from the first read.
        std::vector<Spot> spots;

        std::filesystem::path SpotFile()
        {
            return paths::DataDir() / L"spots.txt";
        }

        void ReadSpots()
        {
            std::ifstream file(SpotFile());
            for (std::string line; std::getline(file, line);)
            {
                std::istringstream parts(line);
                Spot spot{};
                if (parts >> spot.key >> spot.map >> spot.at.X >> spot.at.Y >> spot.at.Z && std::getline(parts >> std::ws, spot.name))
                    spots.push_back(std::move(spot));
            }
        }

        void WriteSpots()
        {
            std::ofstream file(SpotFile(), std::ios::trunc);
            for (const auto& spot : spots)
                file << spot.key << ' ' << spot.map << ' ' << spot.at.X << ' ' << spot.at.Y << ' ' << spot.at.Z << ' ' << spot.name << '\n';
            if (!file)
                log::Warn("couldn't write the saved spots");
        }

        void Refill(Browser* browser)
        {
            std::vector<xt::browse::Entry> entries;
            for (auto& place : markers::Places())
            {
                xt::browse::Entry entry;
                entry.key = place.key;
                entry.name = std::move(place.label);
                entry.detail = std::move(place.detail);
                entry.category = static_cast<int>(place.kind);
                entry.symbol = place.glyph;
                entry.values[0] = place.metres;
                entries.push_back(std::move(entry));
            }
            const auto me = game::Where(game::Pawn());
            const auto here = progress::Here();
            for (const auto& spot : spots)
                if (me && here && spot.map == here->map)
                {
                    xt::browse::Entry entry;
                    entry.key = spot.key;
                    entry.name = spot.name;
                    entry.category = SpotCategory;
                    entry.values[0] = std::hypot(spot.at.X - me->X, spot.at.Y - me->Y, spot.at.Z - me->Z) / 100;
                    entries.push_back(std::move(entry));
                }
            browser->Set(std::move(entries));
        }

        xt::browse::Outcome Go(const xt::browse::Entry& entry)
        {
            std::optional<ue::FVector> to;
            if (entry.category == SpotCategory)
            {
                const auto spot = std::ranges::find(spots, entry.key, &Spot::key);
                if (spot != spots.end())
                    to = spot->at;
            }
            else
            {
                const auto places = markers::Places();
                if (const auto place = std::ranges::find(places, entry.key, &markers::Place::key); place != places.end())
                    to = place->at;
            }
            if (!to)
                return {"It's gone", true};
            return crypto::Move(*to) ? xt::browse::Outcome{} : xt::browse::Outcome{"No room to land there", true};
        }

        void AddNearby(catalog::Page& page)
        {
            ReadSpots();
            auto* browser = catalog::Make<Browser>("travel.places.list", "Teleport", "Everything worth going to in this area");
            browser->categories = {{"Furon Probes", "probe", "teal"}, {"Enemies", "skull", "rose"}, {"Civilians", "user", "emerald"}, {"Animals", "cow", "amber"},
                {"Vehicles", "car", "blue"}, {"Pickups", "ammo", "amber"}, {"Challenges", "trophy", "purple"}, {"Landing Sites", "saucer", "cyan"},
                {"My Spots", "map-pin", "amber"}};
            browser->columns = {{"Distance", "", [](float metres) { return Distance(metres); }}};
            browser->primary.label = "Teleport";
            browser->primary.help = "On foot or with the saucer";
            browser->primary.run = [browser](const xt::browse::Entry& entry, int) {
                const auto said = Go(entry);
                Refill(browser);
                return said;
            };
            browser->secondary.label = "Forget Spot";
            browser->secondary.help = "Takes it off the list";
            browser->secondary.many = true;
            browser->secondary.run = [browser](const xt::browse::Entry& entry, int) -> xt::browse::Outcome {
                std::erase_if(spots, [&entry](const Spot& spot) { return spot.key == entry.key; });
                WriteSpots();
                Refill(browser);
                return {"Forgotten"};
            };
            auto* mark = JobButton("travel.places.mark", "Mark Spot", "Keeps where you stand on the list", [browser] {
                PostJob([browser] {
                    const auto at = game::Where(game::Pawn());
                    const auto here = progress::Here();
                    if (!at || !here)
                        return Alert(L"You aren't anywhere right now");
                    constexpr float Close = 300;
                    const auto marked = std::ranges::find_if(spots, [&](const Spot& spot) {
                        return spot.map == here->map && std::hypot(spot.at.X - at->X, spot.at.Y - at->Y, spot.at.Z - at->Z) < Close;
                    });
                    if (marked != spots.end())
                        return Alert(L"You already marked this spot");
                    const auto taken = [here](const std::string& name) {
                        return std::ranges::any_of(spots, [&](const Spot& spot) { return spot.map == here->map && spot.name == name; });
                    };
                    int number = 1;
                    while (taken(std::format("Spot {}", number)))
                        ++number;
                    spots.push_back({GetTickCount64() << 20 | static_cast<uint64_t>(spots.size()) << 1 | 1, here->map, *at, std::format("Spot {}", number)});
                    WriteSpots();
                    Refill(browser);
                    Tell(std::format(L"Marked Spot {}", number));
                });
            });
            Lock(*mark);
            browser->extras = {mark};
            auto* rename = catalog::Make<TextField>("travel.places.rename", "Name", "What the spot is called", [browser]() -> std::string {
                const auto entry = browser->SelectedEntry();
                return entry ? entry->name : std::string{};
            }, [browser](std::string name) {
                const auto entry = browser->SelectedEntry();
                if (!entry || name.empty())
                    return;
                gamethread::Post([browser, key = entry->key, name = std::move(name)] {
                    const auto spot = std::ranges::find(spots, key, &Spot::key);
                    if (spot == spots.end())
                        return;
                    spot->name = name;
                    WriteSpots();
                    Refill(browser);
                });
            });
            browser->more = [rename](const xt::browse::Entry& entry) {
                return entry.category == SpotCategory ? std::vector<Feature*>{rename} : std::vector<Feature*>{};
            };
            browser->wait = NeedsGame();
            catalog::AddBrowser(page, "Teleport", browser);
            browser->runSecond->block = Also(browser->runSecond->block, [browser]() -> std::string {
                const auto entry = browser->SelectedEntry();
                return entry && entry->category != SpotCategory ? "Not one of your spots" : "";
            });
            // Nearest first, until the player picks another order.
            browser->sort->Pick(2);
            ticker::WhileMenuOpen([browser, pace = Pace(500)]() mutable {
                if (browser->Listed() && game::HasSave() && pace.Due())
                    Refill(browser);
            });
        }

        enum class Reach
        {
            Unknown,
            Open,
            Closed,
            Here,
        };
        std::array<std::atomic<Reach>, 6> reach{};

        Button* AreaButton(size_t index, const char* id, const char* help)
        {
            const auto& area = progress::Areas()[index];
            auto* row = JobButton(std::string("travel.areas.") + id, area.name, help, [&area] {
                PostJob([&area] {
                    if (!progress::Go(area))
                        return Alert(L"Not during a cutscene or menu");
                    Tell(L"Off we go");
                });
            });
            row->wait = Also(&NeedsProgress, [index]() -> std::string {
                switch (reach[index].load())
                {
                case Reach::Here:
                    return "You're here";
                case Reach::Closed:
                    return "Finish a mission there first";
                default:
                    return {};
                }
            });
            row->confirm = "You leave for " + std::string(area.name) + ". A mission you're on ends.";
            return row;
        }

        Button* Mothership()
        {
            auto* row = JobButton("travel.areas.mothership", "Mothership", "To Pox and the mission map", [] {
                PostJob([] {
                    if (!progress::GoMothership())
                        return Alert(L"Not during a cutscene or menu");
                    Tell(L"Going home");
                });
            });
            Lock(*row);
            row->confirm = "You leave for the mothership. A mission you're on ends.";
            return row;
        }
    }

    void AddTravel()
    {
        auto& page = catalog::AddPage("Travel", "map-pin");
        AddNearby(page);
        auto& tab = catalog::AddTab(page, "Areas");
        catalog::Add(tab, "Areas",
            {AreaButton(0, "farm", "Cows, corn and the first landing"), AreaButton(1, "rockwell", "The small town with the fair"),
                AreaButton(2, "santamodesta", "Suburbs by the sea"), AreaButton(3, "area42", "The base in the desert"),
                AreaButton(4, "uniontown", "The harbour city"), AreaButton(5, "capitol", "The seat of the government"), Mothership()})
            .Look("globe", "cyan");
        ticker::WhileMenuOpen([pace = Pace(1000)]() mutable {
            if (!game::HasProgress() || !pace.Due())
                return;
            const auto missions = progress::Missions();
            const auto here = progress::Here();
            for (size_t i = 0; i < reach.size(); ++i)
            {
                const auto& area = progress::Areas()[i];
                const bool open = std::ranges::any_of(missions, [&area](const progress::Mission& mission) { return mission.area == &area && mission.finished; });
                reach[i] = here == &area ? Reach::Here : open ? Reach::Open : Reach::Closed;
            }
        });
    }
}
