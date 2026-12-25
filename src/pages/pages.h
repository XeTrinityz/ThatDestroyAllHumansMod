#pragma once

namespace xt::catalog
{
    struct Page;
}

namespace tdah::pages
{
    // Every page, in the order the menu shows them. The kit adds Settings after them.
    void Add();

    void AddCrypto();
    void AddWeapons();
    void AddSaucer();
    void AddProgress();
    void AddWorld();
    void AddMarkers();
    void AddTravel();
    void AddTools();
}
