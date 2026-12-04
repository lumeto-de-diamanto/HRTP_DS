#pragma once
#include "main/scores.hpp"

// Caller releases gameplay/large artwork first. The initial view is staged;
// internal text-only handoffs retain the live backdrop without black fades.
// Gameplay/title boundaries fade; the verdict uses KeepBackdrop on entry.
// Uses Shrine of the Wind, obeys Music OFF, and leaves both screens black.
// Rows are noninteractive; only this visit's qualified run is highlighted.
enum class ScoreScreenResult {Done,Error};
enum class ScoreEntrance {FadeIn,KeepBackdrop};
ScoreScreenResult score_screen_run(rank_t difficulty,const ScoreEntry *entry=nullptr,bool game_over=false,
    ScoreEntrance entrance=ScoreEntrance::FadeIn);
enum class ContinueResult {Retry,Title,Error};
ContinueResult score_continue_run();
// Registration hands directly to Continue on the same live backdrop/music.
ContinueResult score_gameover_run(rank_t difficulty,const ScoreEntry &entry);
const char *score_screen_error();
