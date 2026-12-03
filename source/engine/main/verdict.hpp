#pragma once
#include "ending.hpp"
#include "rank.h"
#include <cstdint>

struct VerdictRun {
    uint32_t score=0,highest=0,continues[4]{};
    rank_t difficulty=RANK_NORMAL;
    int players=4; // Configured total attempts, not lives remaining at clear.
    EndingRoute route=EndingRoute::Makai;
    uint64_t total_continues() const {
        uint64_t total=0;for(auto count:continues) total+=count;return total;
    }
};
struct VerdictGrade {int points;unsigned tier;};
inline VerdictGrade verdict_grade(const VerdictRun &run)
{
    // ReC98 th01/end/end.cpp:518. Use wide unsigned counters rather than the
    // original signed score comparisons/overflowing continue totals.
    int points=int(run.score/500000>5 ? 5 : run.score/500000)*2;
    if(run.highest>=1400000) {
        const auto bands=(run.highest-1000000)/400000;
        points+=int(bands>5 ? 5 : bands)*2;
    }
    const auto credits=run.total_continues();
    if(!credits) points+=30;
    else if(credits<=20) points+=12-int((credits+1)/2)*2;
    else points-=10;
    const int rank_points[]={-10,10,30,50};
    if(unsigned(run.difficulty)<4) points+=rank_points[unsigned(run.difficulty)];
    if(run.route==EndingRoute::Jigoku) points+=5;
    points+=10-5*(run.players-3);
    const unsigned tier=points<0 ? 0 : points>=80 ? 5 : unsigned(points/20)+1;
    return {points,tier};
}

// Each of the 18 original titles is inspectable without modifying a live run.
inline VerdictRun verdict_preview_sample(unsigned tier)
{
    VerdictRun run;run.score=run.highest=100000;run.players=5;
    run.difficulty=tier<3 ? RANK_EASY : tier==3 ? RANK_NORMAL : tier==4 ? RANK_HARD : RANK_LUNATIC;
    if(tier<2) run.continues[0]=tier==0 ? 21 : 1;
    return run;
}
