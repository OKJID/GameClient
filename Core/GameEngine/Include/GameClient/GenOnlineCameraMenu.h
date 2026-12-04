#pragma once

#include "Lib/BaseType.h"

// The in-game camera menu that Insert opens: the live camera height, pitch and rotation, Save as default, and the capture tools.
// It only reads and moves the local camera and hides the local interface, so it never reaches the simulation.

// Opens or closes the menu during a match or replay. While the interface is hidden it shows the interface again instead.
void GenOnlineCameraMenuToggle();

// Runs once per engine update and applies the saved default view once per match.
void GenOnlineCameraMenuUpdate();

// Moves the camera to the view saved by Save as default. FALSE when no view is saved.
Bool GenOnlineCameraMenuApplyDefaultView();

// TRUE while the menu hides the interface and the unit icons.
Bool GenOnlineCameraMenuIsInterfaceHidden();
