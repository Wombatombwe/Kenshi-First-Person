#pragma once

namespace kfpc {

// Validates only the measured Kenshi 1.0.68 image layout. It installs no hooks.
bool validate_1_0_68_integration_profile();

// Installs an observation-only OGRE frame listener after the executable
// profile passes. No game objects or state are modified.
bool start_ogre_frame_observer();
void stop_ogre_frame_observer();

}  // namespace kfpc
