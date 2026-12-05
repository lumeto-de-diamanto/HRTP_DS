#pragma once

// Native scene/OBJ darkening (nearest BLDY step), including both HUDs.
// BG0 menu text stays bright; its shared HUD layer uses three private ink
// adjustments. The sub-engine HUD uses hardware master brightness.
// Unlike palette scaling, white gameplay pixels darken with their layer.
// Only a cleared foreground-only BG2 (route labels) may stay bright too.
void palette_dim(int tone, bool keep_canvas_bright = false); // 0..100; pause=40
void palette_restore();
// Applies the current round palette (BG_PALETTE[0..15], preserved from
// the stage's GRP by grp_to_bin.py) to the stage-object tiles and the
// item sprites. This is how the original works: PTN colors are raw
// indices into the hardware palette (ptn.hpp: "retaining the current
// hardware palette"), so cards/items recolor with every round. The point
// orb is pinned to round 1's palette; Bomb Up's playfield accent stays red.
// Call after load_background().
void palette_apply_round();
