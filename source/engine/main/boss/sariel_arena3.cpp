#include "sariel_opening.hpp"
#include "main/player/player.hpp"
#include "main/math/vector.hpp"
#include "main/random.hpp"
#include "main/bullet/pellet.hpp"
#include "rank.h"
#include "sound_effects.hpp"

void SarielOpening::update_wavy_particles()
{
    auto &s=state_;
    if(s.frame%7==0) for(auto &p:s.wavy_particles) if(!p.alive) {
        p={irand()%640,400,0,true,false};break;
    }
    if(s.frame%2) return;
    for(auto &p:s.wavy_particles) if(p.alive) {
        --p.y;++p.age;p.alive=p.age<100;p.visible=p.alive;
    }
}
void SarielOpening::update_four_aimed_lasers()
{
    auto &s=state_;
    const int f=s.frame;
    if(f==50 || f==100 || f==150 || f==200) {
        const int slot=f/50-1;
        int target=player_get_state().x_position;
        if(f==50) {
            laser_target_first_=target;
            const int speeds[]={60,64,68,72},difficulty=int(rank)>=0 && int(rank)<4 ? int(rank) : 1;
            arena3_laser_speed_=speeds[difficulty];
        } else if(f==100) target=639-laser_target_first_;
        const int xs[]={460,180,608,24},ys[]={120,120,164,164};
        ray_origin_x_=xs[slot];ray_origin_y_=ys[slot];
        vector2_between(ray_origin_x_,ray_origin_y_,target,400,ray_vx_,ray_vy_,16);
        shootout_laser_spawn(s.lasers[slot],ray_origin_x_,ray_origin_y_,target,400,arena3_laser_speed_,50,8);
        mdrv2_se_play(SFX_ATTACK_6); // source plays even if the slot was still alive
    } else if(f>50 && f<250) {
        // Draw BEFORE advancing the integer emitter. On each firing frame the
        // source initializes the next emitter without putting a new spawn ray.
        s.ray_x=ray_origin_x_;s.ray_y=ray_origin_y_;
        s.ray_center_y=120;
        s.ray_visible=s.ray_x>=0 && s.ray_x<640 && s.ray_y>=0 && s.ray_y<400;
        ray_origin_x_+=ray_vx_;ray_origin_y_+=ray_vy_;
    }
    if(f>300) s.frame=0;
}
void SarielOpening::update_radial_stacks()
{
    auto &s=state_;const int f=s.frame;
    // Source spawnray_reset() at frames1..4 forgets its previous endpoint,
    // but does not erase any existing ink. The preceding ray has left VRAM.
    if(f<150) return;
    if(f==150) {
        radial_angle_=0;radial_velocity_=1;
        const int speeds[]={60,65,70,75},difficulty=int(rank)>=0 && int(rank)<4 ? int(rank) : 1;
        arena3_laser_speed_=speeds[difficulty];mdrv2_se_play(SFX_ATTACK_6);
    } else if(f<200) {
        s.ray_x=polar_x_fast(320,140,radial_angle_);s.ray_y=polar_y_fast(160,140,radial_angle_);
        s.ray_center_y=160;s.ray_visible=true;
        radial_angle_+=radial_velocity_;++radial_velocity_;
        if(f%10==0) mdrv2_se_play(SFX_ATTACK_6);
    } else if(f==200) {s.ray_visible=false;radial_angle_=0;}
    else if(f<=400 && f%5==0) {
        mdrv2_se_play(SFX_ATTACK_7);
        if(f%15==0) {
            // Signed integer division is deliberate:210 and225 both use0.
            const int slot=((f-215)/15)%SHOOTOUT_LASER_COUNT;
            shootout_laser_spawn(s.lasers[slot],320,160,polar_x_fast(320,600,radial_angle_),
                polar_y_fast(160,600,radial_angle_),arena3_laser_speed_,20,4);
        } else Pellets.add_single(320,160,radial_angle_,100);
        Pellets.add_single(320,160,static_cast<unsigned char>(radial_angle_-4),96);
        Pellets.add_single(320,160,static_cast<unsigned char>(radial_angle_+4),96);
        if(rank>=RANK_HARD) {
            Pellets.add_single(320,160,static_cast<unsigned char>(radial_angle_-4),64);
            Pellets.add_single(320,160,static_cast<unsigned char>(radial_angle_+4),64);
            if(rank==RANK_LUNATIC) {
                Pellets.add_single(320,160,radial_angle_,64);Pellets.add_single(320,160,radial_angle_,48);
            }
        }
        radial_angle_+=12;
    } else if(f==450) s.frame=0;
}
void SarielOpening::update_arena3(bool bomb_damage)
{
    auto &s=state_;
    const int last=arena3_complete_ ? 5 : arena3_radial_ ? 3 : arena3_rain_ ? 2 : 0;
    if(!arena3_lasers_ || s.pattern<0 || (s.pattern>last && !(arena3_complete_ && s.pattern==10))) {s.checkpoint=true;return;}
    if(s.hp_displayed<s.health.hp) ++s.hp_displayed;
    ++s.frame;++hit_clock_;
    if(s.frame%10==0) {s.shield=s.frame%40/10;++s.shield_puts;}
    if(s.frame%15==0) {s.dress=s.frame%60/15;++s.dress_puts;}
    update_wavy_particles();
    if(s.pattern==1 || s.pattern==4) {
        if(s.frame<50) {
            if(s.frame%8==0) s.shake=2;
            else if(s.frame%8==4) s.shake=-2;
            if(s.frame%4==0) mdrv2_se_play(SFX_ATTACK_7);
        } else if(s.frame==50) {s.shake=0;s.frame=0;}
    } else if(s.pattern==3) update_radial_stacks();
    else if(s.pattern==0 || s.pattern==2 || s.pattern==5) {
        update_four_aimed_lasers();
        if((s.pattern==2 || s.pattern==5) && s.frame%8==0) {
            // This also fires at frame0 after the laser helper's301 reset.
            // Group spawning preserves the cloud flag and pool-full RNG rules.
            Pellets.add_group(irand()%640,64,rank==RANK_LUNATIC ? PG_1_RANDOM_WIDE : PG_1,44);
        }
    }
    // Source pattern_next(10,5):5 jumps to10, not0. During damage grace
    // that unhandled pattern runs only common clocks, particles and live beams
    // until the normal quota gate below can enter phase6.
    if(s.frame==0) {s.pattern=s.pattern==5 ? 10 : s.pattern+1;++s.patterns_done;}
    update_hit(bomb_damage);
    if(s.health.hp<=0) {s.phase=99;s.checkpoint=true;return;}
    if(s.patterns_done>=s.patterns_until_next && !s.health.invincible) {
        s.phase=6;s.pattern=0;s.patterns_done=0;s.frame=0;s.checkpoint=!arena4_transition_;
        if(arena4_transition_) {s.gust_serial=0;s.gust_column=-1;s.gust_index=0;}
    } else if((s.pattern==1 && !arena3_rain_) || (s.pattern>=3 && !arena3_radial_) || (s.pattern>=4 && !arena3_complete_))
        s.checkpoint=true; // legacy isolated boundaries; complete A3 stops only before phase6, never victory
}
