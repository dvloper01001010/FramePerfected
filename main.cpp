#include <Geode/Geode.hpp>

using namespace geode::prelude;

// First milestone: confirm that the mod is discovered and loaded.
// The macro parser, Android folder picker, and live replay integration
// are deliberately kept separate from this entry point.
$on_mod(Loaded) {
    log::info("FramePerfected v0.1.0 loaded.");
    log::info("Analysis core initialized; replay validation is not connected yet.");
}
