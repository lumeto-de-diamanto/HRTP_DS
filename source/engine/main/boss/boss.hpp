#pragma once

// Portable shared boss collision/health state. Coordinates are DS world units.
struct BossEntity {
    int left, top, width, height;
    int hit_left, hit_top, hit_right, hit_bottom; // shared relative orb/ofuda target bounds
    bool orb_active;
    bool hits_orb(int previous_left, int previous_top) const;
};

struct BossHealth {
    int hp, total;
    int invincibility_frame;
    bool invincible;
    bool flashing;
    void reset(int points);
};

// Caller invokes once per active gameplay frame, before moving the orb. Shots
// are contacts only; actual HP damage is from the orb or a qualifying bomb.
// Both projectiles use the same active target regions, with their own footprint.
// Bitmap bosses that historically ignore ofuda retain that explicit policy.
enum class BossOfuda { Stop, PassThrough };
bool boss_hit_update(BossHealth &health, const BossEntity &entity,
                     int hit_score, bool bomb_damage = false, BossOfuda ofuda = BossOfuda::Stop);
// Multiple disjoint regions still update grace/HP once and stop at most one
// ofuda per tick; their bounding envelope must not turn gaps into hit regions.
bool boss_hit_update(BossHealth &health, const BossEntity *entities, unsigned count,
                     int hit_score, bool bomb_damage = false, BossOfuda ofuda = BossOfuda::Stop);
bool boss_bomb_damage_allowed(bool active, int remaining_lives, int frame);
