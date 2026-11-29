#include "sariel_opening.hpp"
#include "main/bullet/pellet.hpp"
#include "main/random.hpp"
#include "main/math/vector.hpp"
#include "main/player/player.hpp"
#include "main/stage/stageobj.hpp"
#include "rank.h"
#include "sound_effects.hpp"
#include <cmath>

void SarielOpening::update_form2(bool bomb_damage)
{
    auto &s=state_;if(s.hp_displayed<s.health.hp) ++s.hp_displayed;
    ++s.frame;++hit_clock_;
    // Source horizontal helper precedes attack RNG and its frame reset. The
    // private pool persists between patterns, never shares A2/A3 particle clocks.
    if(s.frame%7==0) for(auto &p:s.horizontal) if(!p.alive) {
        p.x=irand()%640;p.y=irand()%400;p.vx=irand()%2==0 ? -6 : 6;
        p.alive=true;p.visible=false;break;
    }
    if(s.frame%2==0) for(auto &p:s.horizontal) if(p.alive) {
        p.x+=p.vx;p.vx+=p.vx<0 ? 0.1 : -0.1;
        p.alive=p.x>=0 && p.x<640 && std::abs(p.vx)>=0.5;p.visible=p.alive;
    }
    const int difficulty=int(rank)>=0 && int(rank)<4 ? int(rank) : 1;
    // Combined source patterns run retained leaves BEFORE the shared attack,
    // including leaf RNG/collision and the attack's terminal frame0 reset.
    if(s.pattern==6 || s.pattern==7) update_form2_leaves(500);
    else if(s.pattern==8) update_form2_leaves(32); // literal interval, NOT the spray's shared step
    if(s.pattern==0) {
        const int intervals[]={56,32,24,20};s.form2_interval=intervals[difficulty];
        if(s.frame>100) s.frame=0;
    } else if(s.pattern==1 || s.pattern==6) {
        // Source frame50 calls the warning helper TWICE with frame1: reset,
        // no ink. Subsequent multiples of4 hold the last radius between calls.
        if(s.frame==50) s.warning_radius=-1;
        if(s.frame>=50) {
            const int warning=s.frame-49;
            if(warning%4==0) s.warning_radius=warning>=90 ? -1 : warning/4*16+32;
        }
        if(s.frame==100) {
            const int steps[]={32,24,18,16};s.spray_target=0;s.spray_speed=112;
            s.spray_step=steps[difficulty];s.spray_returning=false;
        }
        if(s.frame>=100) {
            Pellets.add_single(320,185,iatan2(400-185,s.spray_target-320),s.spray_speed);
            s.spray_speed-=4;s.spray_target+=s.spray_returning ? -s.spray_step : s.spray_step;
            if(!s.spray_returning && s.spray_target>=640) {
                s.spray_returning=true;s.spray_target=640;s.spray_speed=112;
            } else if(s.spray_returning && s.spray_target<0) s.frame=0;
        }
    } else if(s.pattern==2 || s.pattern==7) {
        if(s.frame==50) {
            s.rain_target_y=399;s.rain_cel=3;s.rain_count=30+difficulty*5;
        }
        if(s.frame>=50) {
            if(s.rain_target_y>185) {
                const int side=s.frame%2;
                // The source helper has ONE previous ray, not one per side.
                // Debris persists independently on both sides between puts.
                s.ray_visible=true;s.ray_center_y=185;s.ray_x=side ? 639 : 0;s.ray_y=s.rain_target_y;
                s.rain_debris[side]={side ? 608 : 0,s.rain_target_y-16,s.rain_cel,true};
                if(side) {s.rain_cel=s.rain_cel==5 ? 3 : s.rain_cel+1;s.rain_target_y-=8;}
                if(s.frame%10==0) mdrv2_se_play(SFX_ATTACK_6);
            } else {
                mdrv2_se_play(SFX_BOSS_DAMAGE); // source reuses SFX3 for the rain release
                // Compose current opaque effects, not the native broken-unput
                // residue (as with the approved first-form ray renderer).
                s.ray_visible=false;for(auto &d:s.rain_debris) d.visible=false;
                for(int i=0;i<s.rain_count;++i)
                    Pellets.add_single((640/s.rain_count)*i,185,irand()&255,16,PM_GRAVITY,1);
                s.frame=0;
            }
        }
    } else if(s.pattern==3 || s.pattern==8) {
        // Source starts no new warning ring or attack cue. Four uninterrupted
        // sweeps start at80, resetting speed/target after EVERY turn (including
        // the final left sweep), unlike the first spray's terminal state.
        if(s.frame==80) {
            const int steps[]={32,24,18,16};s.spray_step=steps[difficulty];
            s.spray_target=0;s.spray_speed=112;s.spray_pass=0;s.spray_returning=false;
        }
        if(s.frame>=80) {
            Pellets.add_single(320,185,iatan2(215,s.spray_target-320),s.spray_speed);
            s.spray_speed-=4;s.spray_target+=s.spray_pass%2 ? -s.spray_step : s.spray_step;
            if(s.spray_pass%2==0 && s.spray_target>=640) {
                ++s.spray_pass;s.spray_target=640;s.spray_speed=112;
            } else if(s.spray_pass%2==1 && s.spray_target<0) {
                ++s.spray_pass;s.spray_target=0;s.spray_speed=112;
                if(s.spray_pass==4) s.frame=0;
            }
            s.spray_returning=s.spray_pass%2!=0;
        }
    } else if(s.pattern==4) {
        // Source union aliases double spray's velocity_x as this interval.
        update_form2_leaves(s.spray_step);
        if(s.frame>300) s.frame=0;
    } else if(s.pattern==5) {
        // Retain the SAME pool. Interval500 exceeds this201-update section:
        // no new sparks, but movement, transitions, RNG and collisions continue.
        update_form2_leaves(500);
        if(s.frame>200) s.frame=0;
    }
    if(s.frame==0) {
        if(s.pattern==8) {s.pattern=4;++s.form2_loops;} // source pattern_next(4,8), never invented pattern9
        else ++s.pattern;
        ++s.patterns_done; // union aliases pulse fade direction, including8->4!
    }
    update_hit(bomb_damage);
    if(s.frame%10==0) {
        s.flash=false; // source boss_palette_show() overrides even a same-frame hit flash
        if(s.patterns_done==0) {
            if(s.pulse_r<10) ++s.pulse_r;else s.patterns_done=1;
            if(s.pulse_b<6) ++s.pulse_b;
        } else {
            if(s.pulse_r>0) --s.pulse_r;else s.patterns_done=0;
            if(s.pulse_b>0) --s.pulse_b;
        }
    }
    if(s.health.hp<=0) {
        // User-requested Konngara policy: clear bonus on the lethal update,
        // separate from its ordinary10000 hit points, never after the movie.
        stage_score+=50000;s.phase=101;s.frame=0;s.checkpoint=true;return;
    }
#ifdef HRTP_HOST_TEST
    // Isolated host oracles can stop at attack boundaries. Production preserves
    // every live pool across4..8 rings and stops only at the HP0 boundary above.
    if(!form2_loop_ && (form2_leaf_double_ ? s.form2_loops>0 : s.pattern==form2_review_limit())) s.checkpoint=true;
#endif
}

void SarielOpening::update_form2_leaves(int interval)
{
    auto &s=state_;
    if(interval>0 && s.frame%interval==0) for(auto &p:s.leaves) if(p.flag==SarielLeaf::Free) {
        p.x=irand()%6400;p.y=1200+irand()%1000;
        const int target=irand()%640;
        vector2_between(p.x/10,p.y/10,target,64,p.vx,p.vy,40);
        p.flag=SarielLeaf::Spark;p.visible=false;p.cel=-1;break;
    }
    if(s.frame%2) return;
    for(auto &p:s.leaves) {
        if(p.flag==SarielLeaf::Spark) {
            p.x+=p.vx;p.y+=p.vy;
            if(p.y<640) p.flag=SarielLeaf::Splash;
        } else if(p.flag>=SarielLeaf::Splash && p.flag<=SarielLeaf::SplashDone) {
            if(p.flag==SarielLeaf::SplashDone) {
                p.flag=SarielLeaf::Leaf;p.vy=3+irand()%2;p.vx=2;
            }
        } else if(p.flag==SarielLeaf::Leaf) {
            p.x+=p.vx;p.y+=p.vy;--p.vy;
            if(p.vy< -1) {p.vy=30+irand()%20;p.vx=p.vx<0 ? 20 : -20;}
            if(p.y/10>400) p.flag=SarielLeaf::Free;
        }
    }
    for(auto &p:s.leaves) {
        p.visible=p.flag!=SarielLeaf::Free && p.x>=0 && p.x<6320 && p.y>=0 && p.y<3920;
        if(p.flag==SarielLeaf::Free) continue;
        if(p.flag==SarielLeaf::Spark) p.cel=0;
        else if(p.flag<=SarielLeaf::SplashDone) {
            p.cel=3+p.flag-SarielLeaf::Splash;
            if(s.frame%4==0) ++p.flag; // render BEFORE flag increment; hold cel on odd frames
        } else {
            p.cel=p.vx<0 ? 1 : 2;
            // Source uses strict decimal Y bounds but integer-truncated X;
            // neither sparks, splashes, the Orb nor shots damage these leaves.
            const int player_left=player_get_state().x_position;
            if(p.y>player_top*10 && p.y<(player_top+PLAYER_H-8)*10 &&
                p.x/10>player_left && p.x/10<player_left+PLAYER_W-8 && !player_is_invincible()) player_is_hit=true;
        }
    }
}
