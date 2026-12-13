#pragma once

namespace kfpc {

// CameraController, stage 3 prototype.
// First person = the game's own Ogre camera is moved to the selected character's eyes by
// overriding the camera's *local* position under its parent node. The game rewrites the
// node transforms every frame but never the camera's own local transform, so restoring the
// saved local position returns the normal camera exactly. Rotation stays with the game's
// own camera controls in this version.
bool camera_init(void* ogre_module);
void camera_frame(void* player_interface, void* character, const char* source);
void camera_shutdown();

}  // namespace kfpc
