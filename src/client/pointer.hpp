#pragma once
// The mouse while it turns the view. WSLg shows the game's window through a
// remote desktop: X11 cannot move the Windows cursor, and its raw motion carries
// positions instead of steps. There, scripts/wsl-mouse.ps1 holds the cursor from
// the Windows side and sends the steps. Everywhere else this is raylib's own.
#include <raylib.h>

namespace lb::client::pointer
{
void start(); // ahead of the first match: the helper takes a second or two
void capture();
void release();
Vector2 delta(); // since the last call, once a frame
} // namespace lb::client::pointer
