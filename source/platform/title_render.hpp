#pragma once
#include "main/title_menu.hpp"

// Standalone two-screen title. Caller releases scene leases before entry and
// rebuilds game BG/HUD state afterward; resident OBJ graphics are never touched.
// One 512x512 orb texture loads into BG3 once; only its affine matrix animates.
TitleAction title_menu_run(TitleSettings &settings,bool can_continue);
const char *title_error();
