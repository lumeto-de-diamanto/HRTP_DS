#pragma once
#include <cstdint>

// Resident ending data, independent of the session HI score. Title Continue
// retains this run; either NEW GAME clears it. Original continue_menu() counts
// a Game Over credit, not a pause-to-title visit.
struct RunHistory {
    uint32_t continues[4]{}; // Shrine, route stages6-10,11-15,16-20
    int highest_score=0;
    void record(int score) {if(score>highest_score) highest_score=score;}
    void use_continue(int scene,int score) {
        record(score);
        const unsigned round=scene<=0 ? 0 : scene<=2 ? 1 : scene<=4 ? 2 : 3;
        if(continues[round]!=UINT32_MAX) ++continues[round];
    }
    bool good_ending() const {
        for(auto count:continues) if(count) return false;
        return true;
    }
};
