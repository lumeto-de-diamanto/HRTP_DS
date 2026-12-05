#pragma once
#include <cstdint>

static const int SHOT_COUNT = 8;
static const int SHOT_W = 16;
static const int SHOT_H = 16;

struct ShotsState {
	bool alive[SHOT_COUNT];
    int x_position[SHOT_COUNT];
    int y_position[SHOT_COUNT];
	int sprite_number[SHOT_COUNT];
};

void shots_initialize();
void shots_add(int new_left, int new_top);
void shots_update();

// Stops the first moving shot overlapping the pellet and starts its impact
// animation (ReC98's CShots::hittest_pellet). Returns true on contact.
bool shots_hit_pellet(int pellet_left, int pellet_top);
// Contact/decay only, never HP damage. The full ofuda footprint must fit inside
// the boss target, just as the orb's own footprint must fit its target region.
// Wide endpoints avoid overflow with intentionally unbounded legacy regions.
bool shots_hit_boss(int64_t boss_left, int64_t boss_top, int64_t boss_width, int64_t boss_height);
const ShotsState &shots_get_state();
