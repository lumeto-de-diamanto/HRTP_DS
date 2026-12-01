#pragma once
#include <cstdint>
#include "music.hpp"

// Original music-room wording and padding, using JIS glyphs from font.bmp.
// Corrected Engrish stays English; only translated Japanese titles revert.
namespace title_tracks {
inline constexpr uint16_t shrine[]={0x4977,0x244e,0x3f40,0x3c52}; // 風の神社
inline constexpr uint16_t maiden[]={0x314a,0x3173,0x244e,0x5660,0x3d77}; // 永遠の巫女
inline constexpr uint16_t strange[]={0x456c,0x4a7d,0x3278,0x3471,0x434c}; // 東方怪奇談
inline constexpr uint16_t blade[]={0x474b,0x3c59,0x244e,0x3e2e,0x4240,0x4561}; // 破邪の小太刀
inline constexpr uint16_t angel[]={0x4537,0x3b48,0x4541,0x4062}; // 天使伝説
inline constexpr uint16_t mirror[]={0x4b62,0x3640}; // 魔鏡
inline constexpr uint16_t fall[]={0x2424,0x2436,0x455d,0x246c,0x4042,0x242f,0x243d,0x244e,0x3b7e,0x245e,0x2447}; // いざ倒れ逝くその時まで
inline constexpr uint16_t die[]={0x3b60,0x244a,0x2450,0x2462,0x246d,0x2448,0x2462}; // 死なばもろとも
inline constexpr uint16_t swordsman[]={0x4031,0x4d29,0x3775,0x3b4e}; // 星幽剣士
inline constexpr uint16_t iris[]={0x2522,0x2524,0x256a,0x2539}; // アイリス
struct Song {NativeTrackId id;const char *english;const uint16_t *jis;unsigned length;int indent;const char *suffix=nullptr;};
template<unsigned N> constexpr Song japanese(NativeTrackId id,const uint16_t (&text)[N],int indent,const char *suffix=nullptr) {
    return {id,nullptr,text,N,indent,suffix};
}
inline constexpr Song songs[]={
    {NATIVE_REIMU,"A Sacred Lot",nullptr,0,32},
    japanese(NATIVE_ST7,shrine,48),japanese(NATIVE_ST0,maiden,40),
    {NATIVE_ST1,"Highly Responsive",nullptr,0,16},
    japanese(NATIVE_ST2,strange,40),{NATIVE_ST3,"Oriental Magician",nullptr,0,16},
    japanese(NATIVE_ST4,blade,32),{NATIVE_ST5,"The Legend of KAGE",nullptr,0,8},
    {NATIVE_POSITIVE,"Positive and Negative",nullptr,0,0},
    japanese(NATIVE_LEGEND,angel,48),japanese(NATIVE_KAMI,mirror,64),
    japanese(NATIVE_KAMI2,mirror,40," (Elis)"), // Track 11, separately playable Elis arrangement
    japanese(NATIVE_TENSI,fall,0),japanese(NATIVE_SHUGEN,die,32),
    japanese(NATIVE_ALICE,swordsman,48),japanese(NATIVE_IRIS,iris,48),
};
inline constexpr unsigned count=sizeof(songs)/sizeof(*songs);
static_assert(count==NATIVE_TRACK_COUNT,"Every soundtrack entry remains playable");
}
