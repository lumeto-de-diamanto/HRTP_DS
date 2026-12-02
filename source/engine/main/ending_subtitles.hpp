#pragma once
#include "ending.hpp"

// Original Japanese annotations transcribed from the alternate HDI's ED*.GRP
// cels, cross-checked against the English artwork in assets/th01.hdi. Preserve
// the source kana (e.g. 地球ほうかい), not a translation or added narration.
// JIS codes use the user's font.bmp, just like the Japanese music-room titles.
// Parenthesize descriptive annotations/thought labels; quote spoken dialogue.
// A wrapped spoken line gets one opening/closing pair, not a pair per row.
enum class EndingSubtitle : uint8_t {None,Boom,JustKidding,StillKidding,Remnants,
    WhatTheHeck,Small,Universe,Destruction,Wishes,Count};
namespace ending_subtitles {
inline constexpr uint16_t boom[]={0x2549,0x252b,0x213c,0x2573}; // ドカーン
inline constexpr uint16_t just_kidding[]={0x2156,0x2426,0x243d,0x2447,0x2439,0x2157}; // 「うそです」
inline constexpr uint16_t still_kidding[]={0x2156,0x2426,0x243d,0x2440,0x2443,0x2446,0x2450,0x2141,0x2157}; // 「うそだってば～」
inline constexpr uint16_t remnants[]={0x214a,0x2424,0x246d,0x2424,0x246d,0x244f,0x242b,0x2424,0x2437,0x2446,0x2424,0x2443,0x243f,0x2422,0x2448,0x214b}; // （いろいろはかいしていったあと）
inline constexpr uint16_t having_fun[]={0x214a,0x243f,0x244e,0x2437,0x243d,0x2426,0x214b}; // （たのしそう）
inline constexpr uint16_t what_the_heck[]={0x2156,0x244a,0x2473,0x244a,0x244e,0x2468,0x2141,0x2157}; // 「なんなのよ～」
inline constexpr uint16_t small[]={0x214a,0x3c42,0x244f,0x3e2e,0x2435,0x2424,0x214b}; // （実は小さい）
inline constexpr uint16_t universe[]={0x214a,0x3127,0x4368,0x244e,0x3f3f,0x4d7d,0x214b}; // （宇宙の真理）
inline constexpr uint16_t destruction[]={0x214a,0x434f,0x3565,0x245b,0x2426,0x242b,0x2424,0x214b}; // （地球ほうかい）
inline constexpr uint16_t wishes1[]={0x2156,0x2144,0x432f,0x242c,0x346a,0x2424,0x3b76,0x2472,0x242b,0x244a,0x2428,0x246b,0x2448}; // 「…誰が願い事をかなえると
inline constexpr uint16_t wishes2[]={0x2424,0x2443,0x243f,0x212a,0x212a,0x2157}; // いった！！」
struct Line {const uint16_t *jis=nullptr;unsigned length=0;};
template<unsigned N> constexpr Line line(const uint16_t (&text)[N]) {
    static_assert(N<=16,"Ending subtitle exceeds screen width");
    return {text,N};
}
inline constexpr Line lines[][3]={
    {},
    {line(boom)},
    {line(just_kidding)},
    {line(still_kidding)},
    {line(remnants),line(having_fun)},
    {line(what_the_heck)},
    {line(small)},
    {line(universe)},
    {line(destruction)},
    {line(destruction),line(wishes1),line(wishes2)}
};
static_assert(sizeof(lines)/sizeof(*lines)==unsigned(EndingSubtitle::Count));
}

inline constexpr EndingSubtitle ending_picture_subtitle(EndingSheet sheet,unsigned quarter)
{
    using S=EndingSheet;using T=EndingSubtitle;
    switch(sheet) {
    case S::ED2A: return quarter==2 ? T::Boom : quarter==3 ? T::JustKidding : T::None;
    case S::ED4A: return quarter==3 ? T::StillKidding : T::None;
    case S::ED3B: return quarter==1 ? T::Remnants : quarter==3 ? T::WhatTheHeck : T::None;
    case S::ED5A: return quarter==1 || quarter==2 ? T::Small : T::None;
    case S::ED5C: return quarter==0 ? T::Universe : quarter==1 ? T::Destruction : quarter==2 ? T::Wishes : T::None;
    default: return T::None;
    }
}
