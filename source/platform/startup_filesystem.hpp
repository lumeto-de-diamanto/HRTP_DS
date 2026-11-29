#pragma once

// Success leaves video untouched. Failure shows resident artwork/text, waits
// for START, then returns false so main() can return to the ROM launcher.
bool startup_filesystem_init();
