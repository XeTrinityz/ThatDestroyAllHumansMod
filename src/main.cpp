#include <windows.h>

#include "pages/pages.h"
#include "start.h"
#include "xt/entry.h"

XT_MOD({
    .game = "Destroy All Humans!",
    .version = MOD_VERSION,
    .pages = &tdah::pages::Add,
    .start = &tdah::start::Start,
    .stop = &tdah::start::Stop,
    .ticks = {
        .refresh = &tdah::start::Refresh,
        .stopped = &tdah::start::Stopped,
        .second = &tdah::start::Second,
    },
});
