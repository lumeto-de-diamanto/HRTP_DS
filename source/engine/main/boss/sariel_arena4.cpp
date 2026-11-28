#include "sariel_opening.hpp"
#include "main/bullet/pellet.hpp"
#include "main/math/vector.hpp"
#include "main/player/player.hpp"
#include "main/random.hpp"
#include "rank.h"
#include "sound_effects.hpp"
#include <cstdlib>

void SarielOpening::update_arena4(bool bomb_damage)
{
    auto &s=state_;
    const int last=arena4_complete_ ? 2 : arena4_spreads_ ? 1 : 0;
    if(!arena4_birds_ || s.pattern<0 || s.pattern>last) {s.checkpoint=true;return;}
    if(s.hp_displayed<s.health.hp) ++s.hp_displayed;
    ++s.frame;++hit_clock_;
    if(s.frame%10==0) {s.shield=s.frame%40/10;++s.shield_puts;}
    if(s.frame%15==0) {s.dress=s.frame%60/15;++s.dress_puts;}
    // Same static vertical pool used in arena2, not the arena3 wavy pool.
    if(s.frame%7==0) for(auto &p:s.particles) if(!p.alive) {
        const int x=irand()%640,vy=(-irand()%15)-8;p={x,397,vy,true,false};break;
    }
    if(s.frame%2==0) for(auto &p:s.particles) if(p.alive) {
        p.y+=p.vy;p.alive=p.y>=0 && p.y<399;p.visible=p.alive;
    }
    update_birds(); // source hatches/moves/tests BEFORE new spawns and rain
    const int f=s.frame;
    if(s.pattern==0) {
        if(f==50) {
            const int difficulty=int(rank)>=0 && int(rank)<4 ? int(rank) : 1;
            s.bird_setting=6+difficulty; // original unused rank selection; not a firing interval
            bottom_target_=2;bottom_debris_=3;
        } else if(f>50 && f<100) {
            const bool right=f%2!=0;
            s.debris_x=right ? 632-bottom_target_ : bottom_target_-24;s.debris_cel=bottom_debris_;++s.debris_serial;
            s.arena4_debris[right ? 1 : 0]={s.debris_x,383,s.debris_cel,true};
            s.ray_x=right ? 639-bottom_target_ : bottom_target_;s.ray_y=399;s.ray_center_y=120;s.ray_visible=true;
            if(right) bottom_debris_=bottom_debris_==5 ? 3 : bottom_debris_+1;
            bottom_target_+=2;
            if(f%10==0) {
                mdrv2_se_play(SFX_ATTACK_6);int vx,vy;
                vector2_between(bottom_target_,367,(f-60)*10+bottom_target_,0,vx,vy,4);
                for(int side=0;side<2;++side) for(auto &b:s.birds) if(!b.alive) {
                    b={side ? 639-bottom_target_ : bottom_target_,367,side ? -vx : vx,vy,25,0,true,false};break;
                }
            }
        } else if(f==100) s.ray_visible=false;
        if((f>50 && f<100 && f%6==0) || (f>100 && f%10==0))
            for(const auto &b:s.birds) if(b.alive && !b.hatch) {
                const unsigned char angle=(irand()&127)+128;
                Pellets.add_single(b.x+12,b.y+12,angle,64,PM_GRAVITY,1);
            }
        if(f>=300) s.frame=0;
    } else if(s.pattern==1) {
        // b20m.cpp pattern_four_semicircle_spreads(): deliberately silent,
        // regular (not bird-gravity) pellets, inherited cloud/rank speed rules.
        int count=0,angle=0,step=0,speed=0;
        if(f==50) {count=20;angle=0;step=7;speed=32;}
        else if(f==60) {count=10;angle=4;step=12;speed=48;}
        else if(f==70) {count=8;angle=4;step=14;speed=64;}
        else if(f==80) {count=10;angle=14;step=10;speed=48;}
        for(int i=0;i<count;++i,angle+=step) Pellets.add_single(320,160,static_cast<unsigned char>(angle),speed);
        if(f>150) s.frame=0;
    } else update_vertical_stacks();
    if(!s.frame) {s.pattern=s.pattern==2 ? 0 : s.pattern+1;++s.patterns_done;}
    update_hit(bomb_damage);
    if(s.health.hp<=0) {s.phase=99;s.checkpoint=true;return;}
    if(s.patterns_done>=s.patterns_until_next && !s.health.invincible) {
        s.phase=8;s.frame=s.pattern=s.patterns_done=0;s.checkpoint=!arena1_return_;
        if(arena1_return_) {s.gust_serial=0;s.gust_column=-1;s.gust_index=0;}
    } else if(s.pattern>last) s.checkpoint=true; // legacy isolated limits; full A4 stops before phase8, never victory
}

void SarielOpening::update_vertical_stacks()
{
    auto &s=state_;const int f=s.frame;
    if(f<50) return;
    if(f==50) {
        const int intervals[]={16,13,10,8},difficulty=int(rank)>=0 && int(rank)<4 ? int(rank) : 1;
        s.stacks_interval=intervals[difficulty];s.stacks_target=2;s.stacks_y=399;
    } else if(f<130) {
        const bool right=f%2!=0;const int x=s.stacks_target;
        s.debris_x=right ? 632-x : x-24;s.debris_cel=stacks_cel_;++s.debris_serial;
        s.arena4_debris[right ? 1 : 0]={s.debris_x,s.stacks_y-16,s.debris_cel,true};
        s.ray_x=right ? 639-x : x;s.ray_y=s.stacks_y;s.ray_center_y=120;s.ray_visible=true;
        if(right) stacks_cel_=stacks_cel_==5 ? 3 : stacks_cel_+1;
        s.stacks_target+=8;
    } else if(f==130) {s.ray_visible=false;s.stacks_target=0;}
    else if(f>150 && f<350) {
        if(f%10==0) {
            for(int speed=48;speed<112;speed+=16) for(int side=0;side<2;++side) {
                const int x=side ? 639-s.stacks_target : s.stacks_target;
                if(std::abs(player_center_x()-x)>PLAYER_W) Pellets.add_single(x,s.stacks_y-8,192,speed);
            }
            s.stacks_target+=32;mdrv2_se_play(SFX_ATTACK_7);
        }
    } else if(f==350) {s.stacks_target=0;s.stacks_y=64;}
    else if(f<550) {
        // Deliberately includes131..150: the source else-if chain fires an
        // early bottom-edge burst and advances the subsequent column origins.
        if(f%s.stacks_interval==0) {
            for(int pair=0;pair<2;++pair) for(int side=0;side<2;++side) {
                const unsigned char angle=iatan2(400-s.stacks_y,(irand()%640)-s.stacks_target);
                Pellets.add_single(side ? 639-s.stacks_target : s.stacks_target,s.stacks_y,angle,48);
            }
            s.stacks_target+=32;
        }
    } else if(f>600) s.frame=0;
}
