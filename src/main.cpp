
#include <Geode/Geode.hpp>

#include "core/Macro.hpp"
#include "core/WindowScanner.hpp"

using namespace geode::prelude;

$on_mod(Loaded) {
    log::info("FramePerfected loaded!");

    log::info(
        "Frame window scanner initialized."
    );
}
