#include "sariel_opening.hpp"
#include "main/math/vector.hpp"
#include "main/player/player.hpp"
#include "main/random.hpp"
#include "main/bullet/pellet.hpp"
#include "rank.h"
#include "sound_effects.hpp"

void SarielOpening::update_particles()
{
    auto &s=state_;
    if(s.frame%7==0) for(auto &p:s.particles) if(!p.alive) {
        p={irand()%640,0,irand()%15+2,true,false};break;
    }
    if(s.frame%2) return;
    for(auto &p:s.particles) if(p.alive) {
        p.y+=p.vy;p.alive=p.y<399;p.visible=p.alive;
    }
}
void SarielOpening::update_snowflake()
{
    auto &s=state_;auto &f=s.flake;
    if(s.frame<10) f.phase=-1;
    if(s.frame%160==0) f.phase=0; // source raise clock survives the intervening sling pattern
    if(f.phase==0) {
        ++flake_wand_clock_;
        if(flake_wand_clock_==2) s.wand=1;
        if(flake_wand_clock_==16) {s.wand=2;f.phase=1;flake_wand_clock_=0;}
    }
    if(f.phase==1) {
        mdrv2_se_play(SFX_ATTACK_6);f.x=TO_SP(340);f.y=TO_SP(64);
        vector2_between(340,64,player_center_x()-4,player_center_y()-4,f.vx,f.vy,TO_SP(7));
        f.phase=2;f.star_visible=f.detonating=false;
    }
    if(f.phase==2) {
        f.moving=false;f.y+=f.vy;
        if(f.y>=TO_SP(PLAYFIELD_BOTTOM-4)) {f.phase=3;s.wand=0;return;}
        f.x+=f.vx;f.moving=true;
    }
    if(f.phase==3) {
        f.outer1=48;f.outer2=16;f.inner=24;f.center_y=player_center_y();
        f.star_x=f.x; // source subpixel-to-pixel assignment; not drawn yet
        f.star_y=PLAYFIELD_BOTTOM-irand()%48;
        f.detonating=true;f.star_visible=false;mdrv2_se_play(SFX_ATTACK_10);
    }
    if(f.phase>=3) ++f.phase;
    if(f.phase>=5 && f.phase%8==0) {
        f.outer1-=6;f.outer2+=6;f.inner+=4;
        f.star_x=irand()%64+TO_PIXEL(f.x)-28;
        f.star_y=PLAYFIELD_BOTTOM-irand()%48;
        if(f.outer1<=8) {f.phase=-1;f.detonating=f.star_visible=false;sfx_stop(SFX_ATTACK_10);return;}
        f.center_y=player_center_y();f.star_visible=true;
    }
    const auto &p=player_get_state();
    if(!player_is_invincible() && TO_PIXEL(f.x)+48-PLAYER_W/2>p.x_position &&
        TO_PIXEL(f.x)-48-PLAYER_W/2<p.x_position && f.phase>=3) player_is_hit=true;
}
void SarielOpening::update_arena2(bool bomb_damage)
{
    auto &s=state_;
    if(!arena2_ || (s.pattern==1 && !slings_)) {s.checkpoint=true;return;}
    if(s.hp_displayed<s.health.hp) ++s.hp_displayed;
    ++s.frame;++hit_clock_;
    if(s.frame%10==0) {s.shield=s.frame%40/10;++s.shield_puts;}
    if(s.frame%15==0) {s.dress=s.frame%60/15;++s.dress_puts;}
    update_particles();
    const int difficulty=int(rank)>=0 && int(rank)<4 ? int(rank) : 1;
    if(s.pattern==0) update_snowflake();
    else {
        const int intervals[]={4,3,2,2};
        if(s.frame==10) sling_interval_=intervals[difficulty];
        if(s.frame%200>=150 && s.frame%sling_interval_==0) {
            const unsigned char angle=static_cast<unsigned char>(irand());
            // Inherit the persistent cloud flag from the preceding orb rings.
            Pellets.add_single(polar_y_fast(320,40,angle),polar_x_fast(180,40,angle),0,0,PM_SLING_AIMED,72);
        }
        if(s.frame>=299) s.frame=0; // rings below must see frame0 and emit a boundary volley
    }
    if(s.frame<5) {
        const int intervals[]={18,12,10,8};ring_interval_=intervals[difficulty];ring_angle_=0;
    }
    if(s.frame%ring_interval_==0) {
        // Byte wrap and the four spawn calls preserve the original order.
        const unsigned char angle=ring_angle_;
        Pellets.spawn_with_cloud=true;
        Pellets.add_single(568,160,static_cast<unsigned char>(-angle),56);
        Pellets.add_single(568,160,static_cast<unsigned char>(128-angle),56);
        Pellets.add_single(64,160,angle,56);
        Pellets.add_single(64,160,static_cast<unsigned char>(128+angle),56);
        ring_angle_=static_cast<unsigned char>(ring_angle_+ring_interval_);
    }
    if(s.frame>479) s.frame=0;
    if(s.frame==0) {s.pattern=1-s.pattern;++s.patterns_done;}
    update_hit(bomb_damage);
    if(s.health.hp<=0) {if(s.flake.detonating) sfx_stop(SFX_ATTACK_10);s.phase=99;s.checkpoint=true;return;}
    if(s.patterns_done>=s.patterns_until_next && !s.health.invincible) {
        if(s.flake.detonating) sfx_stop(SFX_ATTACK_10); // animation interrupted by arena handoff
        s.phase=4;s.pattern=0;s.patterns_done=0;s.frame=0;s.checkpoint=!arena3_transition_;
        if(arena3_transition_) {s.gust_serial=0;s.gust_column=-1;s.gust_index=0;}
    } else if(s.pattern==1 && !slings_) s.checkpoint=true; // legacy isolated first-pattern boundary
}
