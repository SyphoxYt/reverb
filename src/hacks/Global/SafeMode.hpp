#pragma once

namespace reverb::hacks::Global {
    // 0 = no active flag, 1 = review/uncertain, 2 = known gameplay-changing hack.
    // This is only for the on-screen indicator; it never gates gameplay.
    int getCheatIndicatorStatus();
}
