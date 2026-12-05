#pragma once

// Hold both displays black before any filesystem/save initialization. No VRAM,
// heap or OBJ resources are needed for this initial normal-output backdrop.
// Failure shows resident artwork/text, waits for START, then returns false so
// main() can return to the ROM launcher. Success retains black for the logo.
bool startup_filesystem_init();
