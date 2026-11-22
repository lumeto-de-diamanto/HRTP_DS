#pragma once
#include <cmath>

// Rational/double reference, separate from the renderer's floor division.
static int kikuri_visual_axis(int native,int from,int to,const KikuriMotion &m)
{
    return m.active ? int(std::floor(from+(to-from)*double(m.frame)/m.duration)) : native;
}
static KikuriSoul kikuri_visual_soul(const KikuriPhase1State &s,int i)
{
    auto soul=s.souls[i];const auto &m=s.soul_motion[i];
    soul.left=kikuri_visual_axis(soul.left,m.from_left,m.to_left,m);
    soul.top=kikuri_visual_axis(soul.top,m.from_top,m.to_top,m);return soul;
}
