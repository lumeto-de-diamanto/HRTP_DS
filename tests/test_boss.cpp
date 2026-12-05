// Run real shared boss, SinGyoku, orb, shot and pellet code without DS hardware.
#include <cstdint>
#include <cassert>
#include <cstdio>
#include <cstring>
#include <vector>
#include "main/boss/boss.hpp"
#include "main/boss/singyoku.hpp"
#include "main/player/player.hpp"
#include "main/player/orb.hpp"
#include "main/player/shot.hpp"
#include "main/bullet/pellet.hpp"
#include "main/math/vector.hpp"
#include "main/progression.hpp"
#include "main/random.hpp"
#include "sound_effects.hpp"

rank_t rank = RANK_NORMAL;
int stage_score;
bool player_is_hit;
static PlayerState player{PLAYER_LEFT_START, player_top, PLAYER, 0};
static bool invincible;
static std::vector<int> effects;
const PlayerState &player_get_state() { return player; }
bool player_is_invincible() { return invincible; }
bool player_is_deflecting() { return false; }
bool player_is_sliding() { return false; }
void stage_cardcombo_reset() {}
void mdrv2_se_play(int id) { effects.push_back(id); }

static void outside_orb() { orb_set_position(10000, 10000); }

static void shared_contact_regions()
{
    const int initial_score=stage_score;
    const auto initial_velocity=orb_get_velocity_x();
    const BossEntity regions[]={{100,100,96,96,8,8,88,88,true},
        {300,200,48,32,-8,-8,56,40,true}};
    const auto random=irand_state();
    for(const auto &region:regions) for(bool active:{false,true})
        for(int x=region.left+region.hit_left-1;x<=region.left+region.hit_right-SHOT_W+1;++x)
            for(int y=region.top+region.hit_top-1;y<=region.top+region.hit_bottom-SHOT_H+1;++y) {
                auto entity=region;entity.orb_active=active;
                // Align the physical16px footprints: the orb's collision box
                // begins8px inside its sprite, while ofuda use their top-left.
                const bool expected=entity.hits_orb(x-ORB_HITBOX_LEFT,y-ORB_HITBOX_TOP);
                BossHealth health;health.reset(8);outside_orb();shots_initialize();shots_add(x,y);effects.clear();
                const int score=stage_score;
                assert(!boss_hit_update(health,entity,3000));
                assert((shots_get_state().sprite_number[0]==1)==expected);
                assert(health.hp==8 && stage_score==score && effects.size()==unsigned(expected));
                if(expected) assert(effects[0]==SFX_SHOT_HIT);
            }
    BossHealth health;health.reset(8);shots_initialize();outside_orb();effects.clear();
    shots_add(110,110);shots_add(310,210);effects.clear();
    assert(!boss_hit_update(health,regions,2,3000));
    assert(shots_get_state().sprite_number[0]==1 && shots_get_state().sprite_number[1]==0 && effects.size()==1);
    assert(!boss_hit_update(health,regions,2,3000));
    assert(shots_get_state().sprite_number[1]==1 && effects.size()==2);
    // One health/grace update for a union, even when regions overlap.
    const BossEntity overlap[]={regions[0],regions[0]};
    shots_initialize();orb_set_position(110,110);const int score=stage_score;
    assert(boss_hit_update(health,overlap,2,3000,true));
    assert(health.hp==7 && stage_score==score+3000 && !health.invincibility_frame);
    assert(!boss_hit_update(health,overlap,2,3000) && health.invincibility_frame==1);
    const auto after=irand_state();assert(!std::memcmp(&random,&after,sizeof(random)));
    shots_initialize();outside_orb();stage_score=initial_score;orb_set_velocity_x(initial_velocity);
}

int main()
{
    initialize_irand(1234); orb_initialize(); shots_initialize(); Pellets.init();
    BossEntity entity{100, 100, 96, 96, 8, 8, 88, 88, true};
    assert(entity.hits_orb(100, 100) && entity.hits_orb(164, 164));
    assert(!entity.hits_orb(99, 100) && !entity.hits_orb(165, 164));
    entity.orb_active = false; assert(!entity.hits_orb(100, 100)); entity.orb_active = true;
    BossHealth health{}; health.reset(8);
    orb_set_position(120, 120); orb_set_velocity_x(OVX_8_LEFT);
    assert(boss_hit_update(health, entity, 3000));
    assert(health.hp == 7 && health.invincible && stage_score == 3000);
    assert(orb_get_velocity_x() == OVX_4_RIGHT && effects.back() == SFX_BOSS_DAMAGE);
    for (int i = 1; i <= 41; ++i) {
        assert(!boss_hit_update(health, entity, 3000));
        assert(health.invincible == (i <= 40));
    }
    assert(boss_hit_update(health, entity, 3000) && health.hp == 6);
    outside_orb();
    assert(boss_hit_update(health, entity, 3000, true) && health.hp == 5);
    health.reset(1);
    assert(boss_hit_update(health, entity, 3000, true) && health.hp==0);
    const int zero_score=stage_score;const auto zero_sounds=effects.size();
    for(int i=1;i<=41;++i) {
        assert(!boss_hit_update(health, entity, 3000, true));
        assert(health.invincible==(i<=40) && health.hp==0 && stage_score==zero_score && effects.size()==zero_sounds);
    }
    // Zero HP only gates damage/score, not ordinary ofuda contact. Test both
    // sides of grace expiry, strict shot bounds, and one-time contact sound.
    for(bool grace:{false,true}) {
        health.reset(0);health.invincible=grace;health.invincibility_frame=grace ? 40 : 0;
        shots_initialize();shots_add(99,110);shots_add(110,110);effects.clear();
        orb_set_position(120,120);const auto velocity=orb_get_velocity_x();
        assert(!boss_hit_update(health,entity,3000,true));
        const auto &shots=shots_get_state();
        assert(shots.alive[0] && shots.sprite_number[0]==0 && shots.sprite_number[1]==1);
        assert(health.hp==0 && !health.invincible && !health.invincibility_frame);
        assert(stage_score==zero_score && orb_get_velocity_x()==velocity && effects==std::vector<int>{SFX_SHOT_HIT});
        assert(!boss_hit_update(health,entity,3000,true));
        assert(stage_score==zero_score && effects.size()==1 && !shots_hit_boss(100,100,96,96));
        for(int i=0;i<7;++i) shots_update();
        assert(!shots.alive[1]);
    }
    shots_initialize();outside_orb();
    shared_contact_regions();
    for (int i = 0; i < 200; ++i) {
        assert(boss_bomb_damage_allowed(true, 0, i) == (i % 50 == 0));
        assert(!boss_bomb_damage_allowed(true, 1, i));
        assert(!boss_bomb_damage_allowed(false, 0, i));
    }
    health.reset(8); effects.clear(); shots_initialize();
    shots_add(110, 110);
    assert(!boss_hit_update(health, entity, 3000));
    assert(health.hp == 8 && effects == (std::vector<int>{SFX_SHOT, SFX_SHOT_HIT}));
    assert(shots_get_state().alive[0] && shots_get_state().sprite_number[0] == 1);
    assert(!shots_hit_boss(100, 100, 96, 96) && !shots_hit_pellet(110, 110));
    for (int i = 0; i < 7; ++i) shots_update();
    assert(!shots_get_state().alive[0]);

    Pellets.init(); outside_orb(); invincible = true; pellet_speed = 0;
    Pellets.add_single(100, 100, 0, 16, PM_CHASE, 64);
    auto &pel = Pellets.at(0);
    const int initial_x = pel.velocity.x.v, initial_y = pel.velocity.y.v;
    int vx, vy; vector2_between(100, 100, player_center_x() - PELLET_W, player_center_y(), vx, vy, 64);
    Pellets.update();
    assert(pel.speed.v == 64 && pel.velocity.x.v == initial_x + (vx > initial_x) - (vx < initial_x));
    assert(pel.velocity.y.v == initial_y + (vy > initial_y) - (vy < initial_y));
    pel.cur_top.v = (PLAYFIELD_BOTTOM - 80) * 16;
    vx = pel.velocity.x.v; vy = pel.velocity.y.v; Pellets.update();
    assert(pel.velocity.x.v == vx && pel.velocity.y.v == vy);
    Pellets.init(); Pellets.add_single(100, 100, 0, 0, PM_SLING_AIMED, 48);
    Pellets.at(0).sling_direction = 1;
    for (int i = 0; i < 32; ++i) Pellets.update();
    assert(Pellets.at(0).angle == 256 && Pellets.at(0).from_group == PG_NONE);
    Pellets.update(); assert(Pellets.at(0).from_group == PG_1_AIMED);
    vx = Pellets.at(0).velocity.x.v; vy = Pellets.at(0).velocity.y.v;
    Pellets.update(); assert(Pellets.at(0).velocity.x.v == vx && Pellets.at(0).velocity.y.v == vy);
    for (bool grace : {false, true}) {
        invincible = grace; Pellets.init();
        Pellets.add_single(player.x_position + 8, player_top + 1, 64, 16);
        assert(Pellets.update() == !grace);
    }

    // Sleeve rain's new motion: independent pre-move integer-Y oracle, including
    // the70.9375 boundary and clamp to65 before the fixed3px descent.
    invincible=true;outside_orb();shots_initialize();
    for(int difficulty=0;difficulty<4;++difficulty) for(int offset:{-15,20})
        for(int top:{64,70,71,200}) for(int fraction:{0,15}) for(int angle=0;angle<10;++angle) {
            rank=rank_t(difficulty);pellet_speed=offset;Pellets.init();
            Pellets.add_single(290,200,(-angle*12)&255,32,PM_FALL_STRAIGHT_FROM_TOP_THEN_REGULAR,48);
            auto &p=Pellets.at(0);p.cur_top.v=top*16+fraction;
            int x=p.cur_left.v,y=p.cur_top.v,dx=p.velocity.x.v,dy=p.velocity.y.v;
            bool fall=true,alive=true;
            for(int frame=0;frame<700 && alive;++frame) {
                if(fall && (y>>4)<=70) {
                    dx=0;dy=48;fall=false;if((y>>4)<=64) y=65*16;
                }
                x+=dx;y+=dy;
                alive=x>=-8*16 && x<=640*16 && y>=56*16 && y<=400*16;
                assert(!Pellets.update());
                assert(p.cur_left.v==x && p.cur_top.v==y && p.velocity.x.v==dx && p.velocity.y.v==dy && p.moving==alive);
                assert(p.motion_type==(fall ? PM_FALL_STRAIGHT_FROM_TOP_THEN_REGULAR : PM_REGULAR));
            }
            assert(!alive);
        }
    rank=RANK_NORMAL;pellet_speed=0;

    invincible = true; outside_orb(); shots_initialize(); Pellets.init(); effects.clear();
    singyoku_init();
    for (int i = 0; i < 199; ++i) singyoku_update();
    assert(singyoku_state().phase == SG_ENTRANCE && singyoku_state().health.hp == 8);
    assert(Pellets.alive_count() == 0 && effects.empty());
    singyoku_update(); assert(singyoku_state().phase == SG_SPHERE && singyoku_state().frame == 0);
    for (int i = 0; i < 160; ++i) singyoku_update();
    assert(singyoku_state().pattern == 1 && singyoku_state().frame == 0);
    assert(Pellets.alive_count() == 15 && effects == (std::vector<int>{SFX_BOMB_START}));

    // Damage may not transition out of the slam halfway down the screen.
    for (int i = 0; i < 101; ++i) singyoku_update();
    while (singyoku_state().health.hp > 6) {
        const auto &e = singyoku_state().entity;
        orb_set_position(e.left + 24, e.top + 24); singyoku_update();
    }
    assert(singyoku_state().phase == SG_SPHERE && singyoku_state().pattern == 1);
    outside_orb();
    for (int i = 0; i < 500 && singyoku_state().phase != SG_TRANSFORM; ++i) singyoku_update();
    assert(singyoku_state().phase == SG_TRANSFORM && singyoku_state().entity.top < 96);
    unsigned seen = 0;
    for (int i = 0; i < 30000 && seen != 31; ++i) {
        seen |= 1u << singyoku_state().pattern;
        singyoku_update(); Pellets.update();
        assert(singyoku_state().entity.left >= 0 && singyoku_state().entity.left <= PLAYFIELD_RIGHT - 96);
        assert(singyoku_state().cel >= 0 && singyoku_state().cel < (singyoku_state().sheet == SG_SHEET_SPHERE ? 8 : singyoku_state().sheet == SG_SHEET_FLASH ? 3 : 5));
    }
    assert(seen == 31);
    while (singyoku_state().phase != SG_DEFEATED) {
        const auto &e = singyoku_state().entity;
        orb_set_position(e.left + 24, e.top + 24); singyoku_update();
    }
    assert(effects.back() == SFX_MISS && singyoku_state().health.hp == 0);
    const auto requests = effects.size();
    for (int i = 0; i < 60; ++i) singyoku_update();
    assert(effects.size() == requests);
    singyoku_init(); assert(singyoku_state().health.hp == 8 && singyoku_state().frame == 0);
    assert(scene_stage_count(0) == 5 && scene_stage_count(1) == 5);
    assert(stage_number(1,4)==10 && stage_has_yuugenmagan(1,4));
    assert(scene_stage_count(6)==5 && stage_number(6,4)==20 && stage_has_konngara(6,4));
    assert(scene_stage_count(2)==5 && stage_number(2,4)==10 && stage_has_mima(2,4));
    assert(scene_stage_count(4)==5 && stage_number(4,4)==15 && stage_has_kikuri(4,4));
    assert(scene_stage_count(3)==5 && stage_number(3,4)==15 && stage_has_elis(3,4));
    for(int scene=0;scene<7;++scene) for(int stage=0;stage<5;++stage) {
        assert(stage_has_konngara(scene,stage)==(scene==6 && stage==4));
        assert(stage_has_mima(scene,stage)==(scene==2 && stage==4));
        assert(stage_has_kikuri(scene,stage)==(scene==4 && stage==4));
        assert(stage_has_yuugenmagan(scene,stage)==(scene==1 && stage==4));
        assert(stage_has_elis(scene,stage)==(scene==3 && stage==4));
        assert(stage_has_sariel(scene,stage)==(scene==5 && stage==4));
        assert(stage_has_boss(scene,stage)==(stage==4));
        assert(scene_stage_count(scene)==5);
    }
    assert(stage_has_singyoku(0, 4) && !stage_has_singyoku(1, 4));
    assert(stage_number(0, 4) == 5 && stage_number(1, 0) == 6 && stage_number(2, 0) == 6);
    assert(route_first_scene(ROUTE_MAKAI) == 1 && route_first_scene(ROUTE_JIGOKU) == 2);
    std::puts("Boss tests: hitboxes, HP/zero-HP grace and ofuda contact without damage/score, shot/bomb policy, chase/sling/top-fall motion, SinGyoku phases/patterns/defeat and route indexing passed");
}
