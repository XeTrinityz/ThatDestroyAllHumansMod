#include "pages/pages.h"

#include <vector>

#include "game/crypto.h"
#include "game/saves.h"
#include "pages/common.h"

namespace tdah::pages
{
    namespace
    {
        uint64_t KeyOf(const std::string& name)
        {
            return std::hash<std::string>{}(name) | 1;
        }

        void Refill(Browser* browser)
        {
            std::vector<xt::browse::Entry> entries;
            const auto queued = saves::Queued();
            const auto now = std::filesystem::file_time_type::clock::now();
            for (const auto& copy : saves::All())
            {
                xt::browse::Entry entry;
                entry.key = KeyOf(copy.name);
                entry.name = copy.name;
                entry.detail = copy.name == queued ? "Goes back when the game next starts" : "";
                entry.category = copy.name.starts_with("Before") ? 1 : 0;
                entry.values[0] = std::chrono::duration<float, std::ratio<3600>>(now - copy.made).count();
                entries.push_back(std::move(entry));
            }
            browser->Set(std::move(entries));
        }

        void AddSaves(catalog::Page& page)
        {
            auto* browser = catalog::Make<Browser>("tools.saves.list", "Save Backups", "Copies of every save");
            browser->categories = {{"Mine", "save", "emerald"}, {"Before a Restore", "clock", "blue"}};
            browser->columns = {{"Age", "", [](float hours) {
                return hours < 0.02f ? std::string("Just now") : hours < 1 ? std::format("{:.0f} min", hours * 60)
                     : hours < 48 ? std::format("{:.0f} h", hours) : std::format("{:.0f} days", hours / 24);
            }}};
            browser->primary.label = "Restore";
            browser->primary.help = "Goes back when the game next starts";
            browser->primary.confirm = "Every save goes back to this copy when you next start the game. What you have then is backed up first.";
            browser->primary.run = [browser](const xt::browse::Entry& entry, int) -> xt::browse::Outcome {
                const bool queued = saves::Queue(entry.name);
                Refill(browser);
                return queued ? xt::browse::Outcome{"Restart the game to finish"} : xt::browse::Outcome{"That backup is gone", true};
            };
            browser->secondary.label = "Delete";
            browser->secondary.help = "Only this copy";
            browser->secondary.many = true;
            browser->secondary.confirm = "The backup is gone for good.";
            browser->secondary.run = [browser](const xt::browse::Entry& entry, int) -> xt::browse::Outcome {
                const bool gone = saves::Delete(entry.name);
                Refill(browser);
                return gone ? xt::browse::Outcome{"Deleted"} : xt::browse::Outcome{"Couldn't delete it", true};
            };
            auto* now = JobButton("tools.saves.now", "Back Up Now", "Copies what the game last saved", [browser] {
                PostJob([browser] {
                    const bool made = saves::Make();
                    Refill(browser);
                    if (!made)
                        return Alert(L"Couldn't copy the saves. Check the log");
                    Tell(L"Backed up");
                });
            });
            browser->extras = {now};
            catalog::AddBrowser(page, "Save Backups", browser);
            browser->runSecond->danger = true;
            ticker::WhileMenuOpen([browser, pace = Pace(1000)]() mutable {
                if (browser->Listed() && pace.Due())
                    Refill(browser);
            });
        }

        Slider* FieldOfView()
        {
            auto* row = catalog::Make<Slider>("tools.view.fov", "Field of View", "How much you see on foot and in the air", 70.0f, 150.0f, 5.0f, 100.0f, "%");
            Hold(row, {{"BFGActorComponent_CameraHandle", "m_fNormalFOV"}}, [](Slider* slider, double original) { return original * slider->Value() / 100.0; });
            return row;
        }

        Toggle* HideHud()
        {
            auto* row = catalog::Make<Toggle>("tools.view.hud", "Hide HUD", "For screenshots. Markers stay");
            Lock(*row);
            const auto show = [](bool on) {
                const auto cheats = crypto::Cheats();
                if (game::Return<bool>(cheats, "IsHUDVisible").value_or(on) != on)
                    game::Call(cheats, "ToggleHUD");
            };
            row->tick = [show] { show(false); };
            row->restore = [show] { show(true); };
            return row;
        }

        Slider* FrameLimit()
        {
            auto* row = catalog::Make<Slider>("tools.view.fps", "Frame Limit", "Goes past the game's own 120", 20.0f, 360.0f, 10.0f, 20.0f, " FPS");
            row->text = [](float value) { return value <= 20 ? std::string("Game") : std::format("{:.0f} FPS", value); };
            row->wait = []() -> std::string { return gamethread::Running() ? "" : NoHook; };
            const auto before = std::make_shared<std::optional<float>>();
            row->tick = [row, before] {
                const auto limit = cvar::Find(L"t.MaxFPS");
                if (!limit)
                    return;
                const float now = cvar::Get(limit);
                if (now == row->Value())
                    return;
                if (!*before)
                    *before = now;
                cvar::Set(limit, row->Value());
            };
            row->restore = [before] {
                if (const auto limit = cvar::Find(L"t.MaxFPS"); limit && *before)
                    cvar::Set(limit, **before);
                before->reset();
            };
            return row;
        }
    }

    void AddTools()
    {
        auto& page = catalog::AddPage("Tools", "wrench");
        AddSaves(page);
        auto& tab = catalog::AddTab(page, "Screen");
        catalog::Add(tab, "Picture", {FieldOfView(), FrameLimit(), HideHud()}).Look("monitor", "cyan");
    }
}
