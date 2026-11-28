#pragma once
// Shared harness declarations, not included oracle bodies. Each case is built
// exactly once in its own family translation unit and still runs in source order.
#include <nds.h>
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <vector>
#include "test_timing.hpp"
#include "sariel_render.hpp"
#include "camera.hpp"
#include "canvas.hpp"
#include "video.hpp"
#include "heap_probe.hpp"
#include "boss_render.hpp"
#include "boss_gfx.hpp"
#include "sound_effects.hpp"
#include "main/player/player.hpp"
#include "main/player/orb.hpp"
#include "main/player/shot.hpp"
#include "main/random.hpp"
#include "main/boss/sariel_form_change.hpp"
#include "main/boss/sariel_defeat.hpp"
#include "main/stage/stageobj.hpp"
#include "main/bullet/pellet.hpp"
#include "pellet_render.hpp"
#include "rank.h"
extern bool invincible;
extern std::vector<int> test_effects,test_effect_stops;
extern int test_mima_stops,test_mima_fades;

namespace sariel_test {
std::vector<u8> read_sariel(const char *name);
void vortex_initialize(int seed);
int vortex_seed(int first,int second,int quota=3);
void bos_source(std::vector<u8> &page,const std::vector<u8> &bos,int cel,int left,int top);
u16 average_sariel(const u8 *palette,const int (&samples)[4],bool flash,bool bomb=false,int inversion=0);
u16 sariel_scenery_pixel(int x,int y);
template<class Mask> void air_particle_reference(Mask &ink,const std::vector<u8> &source,int x,int y,int color=1)
{
    if(x<0 || x>=640 || y<64 || y>=400) return;
    const int px=x/2,py=y/2-8,at=(py*2+16)*640+px*2;
    if(source[at]==12 || source[at+1]==12 || source[at+640]==12 || source[at+641]==12) ink[py*320+px]=color;
}
void scaled_mask_reference(std::vector<u8> &plane,const std::vector<u8> &raw,int left,int top,int cel,int ink,bool hatch=false);
void scaled_ray_reference(std::vector<u8> &plane,const SarielOpeningState &s);
void scaled_flame_reference(std::vector<u8> &plane,const std::vector<u8> &page,const SarielOpeningState &s);
u16 solid_sariel(const u8 *pal,int ink,bool flash,bool bomb);
int transition_wind_texel(int x,int y);
unsigned transition_wind_colour(unsigned shape,unsigned variant,unsigned row);
void arena2_detonation_reference(std::vector<u8> &ink,const SarielSnowflake &f,const std::vector<u8> &shapes);
void arena3_source_spawn(ShootoutLaser &l,int x,int y,int target,int speed,int target_y=400,int moveout=50,int width=8);
void arena3_source_advance(ShootoutLaser &l);
void arena3_assert_laser(const ShootoutLaser &a,const ShootoutLaser &b);
#include "sariel_laser_reference.hpp"
#include "sariel_indexed_oracles.hpp"

void bird_oracle();
void bird_art_oracle();
void transition_oracle();
void transition_art_oracle();
void transition_performance_oracle();
void arena2_controller_oracle();
void arena2_art_oracle();
void arena2_performance_oracle();
void arena2_solid_detonation_oracle();
void sling_continuation_oracle();
void arena3_transition_controller_oracle();
void arena3_transition_art_oracle();
void arena3_transition_work_oracle();
void arena3_laser_controller_oracle();
void arena3_complete_art_oracle();
void arena3_rain_controller_oracle();
void arena3_shake_render_oracle();
void arena3_radial_controller_oracle();
void arena3_complete_controller_oracle();
void arena4_transition_controller_oracle();
void arena4_transition_art_oracle();
void arena4_bird_controller_oracle();
void arena4_inherited_art_oracle();
void arena4_spread_controller_oracle();
void arena4_complete_controller_oracle();
void arena4_complete_art_oracle();
void arena1_return_controller_oracle();
void arena1_return_art_oracle();
void form1_loop_controller_oracle();
void form1_loop_render_oracle();
void form_change_oracle();
void form2_controller_oracle();
void form2_render_oracle();
void form2_rain_controller_oracle();
void form2_rain_render_oracle();
void form2_double_controller_oracle();
void form2_double_render_oracle();
void form2_leaf_controller_oracle();
void form2_leaf_render_oracle();
void form2_sparse_controller_oracle();
void form2_sparse_render_oracle();
void form2_leaf_spray_controller_oracle();
void form2_leaf_spray_render_oracle();
void form2_leaf_rain_controller_oracle();
void form2_leaf_rain_render_oracle();
void form2_leaf_double_controller_oracle();
void form2_leaf_double_render_oracle();
void form2_loop_controller_oracle();
void form2_loop_render_oracle();
void defeat_oracle();
void opening_laser_audit_oracle();
void opening_laser_visibility_oracle();
void solid_particle_oracle();
void sariel_asset_load_oracle();
}
