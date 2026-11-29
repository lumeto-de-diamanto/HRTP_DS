#pragma once
// Legacy interactive harnesses retained only for their lifecycle regressions.
// No production source/header includes this file or links these implementations.
#include "konngara_combat_render.hpp"
#include "mima_combat_render.hpp"

bool konngara_combat_review(int start_set=0);
bool mima_art_review(int lives,int bombs,unsigned timer);
bool mima_phase1_review();
bool mima_death_animate(MimaCombatView &view,const MimaPhase1 &boss,bool fatal);
