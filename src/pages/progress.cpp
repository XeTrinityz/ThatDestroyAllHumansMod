#include "pages/pages.h"

#include <algorithm>
#include <map>

#include "game/crypto.h"
#include "game/pictures.h"
#include "game/progress.h"
#include "pages/common.h"
#include "xt/core/log.h"

namespace tdah::pages
{
    namespace
    {
        namespace upgrades
        {
            enum State
            {
                Owned,
                Ready,
                Locked,
            };

            void Refill(Browser* browser)
            {
                std::vector<xt::browse::Entry> entries;
                for (const auto& upgrade : progress::Upgrades())
                {
                    xt::browse::Entry entry;
                    entry.key = upgrade.key;
                    entry.texture = pictures::Of(upgrade.key, upgrade.picture);
                    entry.name = upgrade.name;
                    entry.group = upgrade.gear;
                    entry.about = upgrade.about;
                    entry.category = upgrade.saucer ? 1 : 0;
                    entry.values[0] = static_cast<float>(upgrade.cost);
                    entry.state = upgrade.owned ? Owned : upgrade.hidden || !upgrade.needs.empty() ? Locked : Ready;
                    if (upgrade.owned && !upgrade.under.empty())
                        entry.about += "\nSell first: " + upgrade.under;
                    else if (!upgrade.owned && upgrade.hidden)
                        entry.about += "\nNeeds: Later in the story";
                    else if (!upgrade.owned && !upgrade.needs.empty())
                        entry.about += "\nNeeds: " + upgrade.needs;
                    entries.push_back(std::move(entry));
                }
                browser->Set(std::move(entries));
            }

            std::optional<progress::Upgrade> Find(uint64_t key)
            {
                const auto all = progress::Upgrades();
                const auto upgrade = std::ranges::find(all, key, &progress::Upgrade::key);
                return upgrade == all.end() ? std::nullopt : std::optional(*upgrade);
            }

            xt::browse::Outcome Buy(uint64_t key)
            {
                const auto upgrade = Find(key);
                if (!upgrade)
                    return {"Not in this game version. Check for an update", true};
                if (upgrade->owned)
                    return {"You already have it", true};
                if (upgrade->hidden)
                    return {"Pox offers it later in the story", true};
                if (!upgrade->needs.empty())
                    return {"Get " + upgrade->needs + " first", true};
                if (crypto::Dna() < upgrade->cost)
                    return {std::format("You need {} more DNA", upgrade->cost - crypto::Dna()), true};
                if (!progress::Buy(*upgrade))
                    return {"The game wouldn't sell it", true};
                log::Info("bought {} for {}", upgrade->name, upgrade->cost);
                return {std::format("Bought for {} DNA", upgrade->cost)};
            }

            void Add(catalog::Page& page)
            {
                auto* browser = catalog::Make<Browser>("progress.upgrades.list", "Upgrades", "Pox's lab, from anywhere");
                browser->categories = {{"Crypto", "alien", "emerald"}, {"Saucer", "saucer", "teal"}};
                browser->states = {"Owned", "Can Buy", "Locked"};
                browser->columns = {{"Cost", " DNA", {}}};
                browser->primary.label = "Buy";
                browser->primary.help = "At the game's own price";
                browser->primary.confirm = "It costs its DNA and stays in your save.";
                browser->primary.many = true;
                browser->primary.run = [browser](const xt::browse::Entry& entry, int) {
                    const auto said = Buy(entry.key);
                    Refill(browser);
                    return said;
                };
                browser->secondary.label = "Sell Back";
                browser->secondary.help = "Takes it off for its full price";
                browser->secondary.confirm = "You lose the upgrade and get its DNA back.";
                browser->secondary.run = [browser](const xt::browse::Entry& entry, int) -> xt::browse::Outcome {
                    const auto upgrade = Find(entry.key);
                    if (!upgrade || !upgrade->owned)
                        return {"You don't have it", true};
                    if (!upgrade->under.empty())
                        return {"Sell " + upgrade->under + " first", true};
                    const bool sold = progress::Sell(*upgrade);
                    Refill(browser);
                    if (!sold)
                        return {"The game wouldn't take it back", true};
                    log::Info("sold {} for {}", upgrade->name, upgrade->cost);
                    return {std::format("Got {} DNA back", upgrade->cost)};
                };
                browser->bulk = {{"Buy All", [browser](const std::vector<xt::browse::Entry>& shown, int) -> xt::browse::Outcome {
                                      int bought = 0;
                                      const int before = crypto::Dna();
                                      // Buying one can open the next.
                                      for (bool again = true; again;)
                                      {
                                          again = false;
                                          for (const auto& entry : shown)
                                              if (!Buy(entry.key).failed)
                                              {
                                                  ++bought;
                                                  again = true;
                                              }
                                      }
                                      Refill(browser);
                                      if (bought)
                                          return {std::format("Bought {} for {} DNA", bought, before - crypto::Dna())};
                                      int cheapest = 0;
                                      for (const auto& entry : shown)
                                          if (const auto upgrade = Find(entry.key); upgrade && !upgrade->owned && !upgrade->hidden && upgrade->needs.empty())
                                              cheapest = cheapest ? std::min(cheapest, upgrade->cost) : upgrade->cost;
                                      return {cheapest ? std::format("You need {} more DNA", cheapest - before) : "Nothing here you can buy now", true};
                                  },
                    "Every upgrade in this list you have the DNA for. They stay in your save.", "Everything in the list you can afford"}};
                browser->wait = &NeedsProgress;
                catalog::AddBrowser(page, "Upgrades", browser);
                browser->runSecond->block = Also(browser->runSecond->block, [browser]() -> std::string {
                    const auto entry = browser->SelectedEntry();
                    return entry && entry->state != Owned ? "You don't have it" : "";
                });
                ticker::WhileMenuOpen([browser, pace = Pace(1000)]() mutable {
                    if (browser->Listed() && game::HasProgress() && pace.Due())
                        Refill(browser);
                });
            }
        }

        namespace missions
        {
            enum State
            {
                Finished,
                Next,
                Locked,
            };

            void Refill(Browser* browser)
            {
                std::vector<xt::browse::Entry> entries;
                for (const auto& mission : progress::Missions())
                {
                    xt::browse::Entry entry;
                    entry.key = mission.key;
                    entry.texture = pictures::Of(mission.key, mission.picture);
                    entry.name = mission.name;
                    entry.values[0] = static_cast<float>(mission.number);
                    entry.about = mission.about + "\nArea: " + mission.area->name;
                    if (mission.optional)
                        entry.about += std::format("\nOptional objectives: {} of {}", mission.optionalDone, mission.optional);
                    entry.category = static_cast<int>(mission.area - progress::Areas().data());
                    entry.state = mission.finished ? Finished : mission.open ? Next : Locked;
                    entries.push_back(std::move(entry));
                }
                browser->Set(std::move(entries));
            }

            void Add(catalog::Page& page)
            {
                auto* browser = catalog::Make<Browser>("progress.missions.list", "Missions", "Start or replay one from here");
                const char* hues[] = {"amber", "emerald", "cyan", "rose", "blue", "purple"};
                for (size_t i = 0; i < progress::Areas().size(); ++i)
                    browser->categories.push_back({progress::Areas()[i].name, "flag", hues[i % std::size(hues)]});
                browser->states = {"Finished", "Next Up", "Locked"};
                browser->columns = {{"Mission", "", [](float number) { return number == 13.5f ? std::string("Lost") : std::format("{:.0f}", number); }}};
                browser->primary.label = "Start";
                browser->primary.help = "Loads its area and begins";
                browser->primary.confirm = "You leave where you are and the mission begins.";
                browser->primary.run = [](const xt::browse::Entry& entry, int) -> xt::browse::Outcome {
                    const auto all = progress::Missions();
                    const auto mission = std::ranges::find(all, entry.key, &progress::Mission::key);
                    if (mission == all.end())
                        return {"Not in this game version. Check for an update", true};
                    if (!mission->open)
                        return {"Finish the mission before it first", true};
                    if (!progress::Start(*mission))
                        return {"Not during a cutscene or menu", true};
                    log::Info("started {}", mission->path);
                    return {"Off to " + std::string(mission->area->name)};
                };
                browser->wait = &NeedsProgress;
                browser->lock = [](const xt::browse::Entry& entry) -> std::string { return entry.state == Locked ? "Finish the mission before it" : ""; };
                catalog::AddBrowser(page, "Missions", browser);
                // In the order of the story, until the player picks another.
                browser->sort->Pick(2);
                ticker::WhileMenuOpen([browser, pace = Pace(1000)]() mutable {
                    if (browser->Listed() && game::HasProgress() && pace.Due())
                        Refill(browser);
                });
            }

            // Why the mission can't be moved along right now, or null. The game hangs in its newspaper for good when a
            // step is finished behind it.
            const wchar_t* Busy()
            {
                if (game::Return<bool>(progress::Quests(), "DetermineIfOpenWorld").value_or(true))
                    return L"No mission is running";
                if (!game::Playing())
                    return L"Not during a cutscene or menu";
                return progress::Objective().empty() ? L"Wait for the next objective" : nullptr;
            }

            // One of the shortcuts the game's makers used on the mission that's running.
            Button* Shortcut(const char* id, const char* label, const char* help, const char* confirm, const char* function, const wchar_t* done,
                uint64_t settle = 0)
            {
                auto* row = JobButton(id, label, help, [function, done, settle] {
                    PostJob([function, done, settle] {
                        if (const auto busy = Busy())
                            return Alert(busy);
                        if (game::PlayingFor() < settle)
                            return Alert(L"Play for a few seconds first");
                        progress::Skip(function);
                        Tell(done);
                    });
                });
                Lock(*row);
                row->confirm = confirm;
                return row;
            }

            Button* Optional()
            {
                auto* row = JobButton("progress.mission.optional", "Finish Optional Objectives", "All that are open right now", [] {
                    PostJob([] {
                        if (const auto busy = Busy())
                            return Alert(busy);
                        const int done = progress::FinishOptionals();
                        if (!done)
                            return Alert(L"None open right now");
                        Tell(done == 1 ? std::wstring(L"1 objective done") : std::format(L"{} objectives done", done));
                    });
                });
                Lock(*row);
                row->confirm = "They count as done, with their rewards.";
                return row;
            }

            Toggle* StopTimers()
            {
                auto* row = catalog::Make<Toggle>("progress.mission.timers", "Stop Timers", "Missions and challenges can't run out");
                Lock(*row);
                const auto left = std::make_shared<std::map<ue::UObject*, int64_t>>();
                row->tick = [left] {
                    // The time left sits right before this one and has no property of its own.
                    const auto after = reflect::Offset("BFGQuest_Timer", "m_pVariable");
                    const auto running = game::List<ue::UObject*>(progress::Quests(), "BFGQuest_Manager", "m_aRunningTimers");
                    std::erase_if(*left, [&running](const auto& one) { return std::ranges::find(running, one.first) == running.end(); });
                    for (const auto timer : running)
                    {
                        if (!timer || !after)
                            continue;
                        auto& now = *reinterpret_cast<int64_t*>(reinterpret_cast<uint8_t*>(timer) + *after - 8);
                        const auto [kept, added] = left->try_emplace(timer, now);
                        if (now > kept->second)
                            kept->second = now;
                        else if (now > 0)
                            now = kept->second;
                    }
                };
                row->restore = [left] { left->clear(); };
                return row;
            }
        }

        Button* AddDna()
        {
            auto* amount = catalog::Make<Slider>("progress.dna.amount", "Amount", "How much one press adds", 500.0f, 50000.0f, 500.0f, 5000.0f, "");
            auto* row = JobButton("progress.dna.add", "Add DNA", "For upgrades at Pox's lab", [amount] {
                PostJob([amount] {
                    const int before = crypto::Dna();
                    if (!crypto::AddDna(static_cast<int>(amount->Value())))
                        return Alert(L"The game wouldn't add it");
                    Tell(std::format(L"Added {} DNA", crypto::Dna() - before));
                });
            });
            row->options.push_back(amount);
            row->wait = &NeedsProgress;
            row->confirm = "The DNA stays in your save.";
            row->read = [] { return std::format("{} DNA", crypto::Dna()); };
            return row;
        }
    }

    void AddProgress()
    {
        auto& page = catalog::AddPage("Progress", "trophy");
        upgrades::Add(page);
        missions::Add(page);
        auto& tab = catalog::AddTab(page, "Shortcuts");
        catalog::Add(tab, "DNA", {AddDna()}).Look("dna", "emerald");
        catalog::Add(tab, "This Mission",
            {missions::Shortcut("progress.mission.step", "Finish This Step", "On to the next part of the mission", "The current step counts as done.",
                 "CheatCompleteMissionStep", L"On to the next one"),
                missions::Optional(),
                missions::Shortcut("progress.mission.skip", "Finish the Mission", "Straight to the end", "The whole mission counts as done in your save.",
                    "CheatCompleteMission", L"Mission finished",
                    // The game can crash when a mission ends while its people are still being put in place.
                    5000),
                missions::StopTimers()})
            .Look("flag", "rose");
    }
}
