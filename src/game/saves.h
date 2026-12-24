#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

// Copies of the game's save folder, kept beside the mod's settings. Any thread.
namespace tdah::saves
{
    struct Copy
    {
        std::string name;
        std::filesystem::path folder;
        std::filesystem::file_time_type made;
    };

    std::vector<Copy> All();
    // Copies what the game last saved.
    bool Make();
    bool Delete(const std::string& name);

    // The game keeps its saves in memory and writes over them, so a copy only goes back before the game reads them.
    bool Queue(const std::string& name);
    std::string Queued();
    // Before the game reads its saves. Keeps a copy of what it replaces.
    void PutBack();
}
