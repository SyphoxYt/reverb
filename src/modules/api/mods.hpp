#pragma once
#include <functional.hpp>
#include <map>
#include <string>

namespace reverb::api {
    geode::utils::StringMap<geode::Function<bool()>>& getCheats();
}
