#include "sariel_opening.hpp"
#include "main/player/orb.hpp"
#include "main/player/player.hpp"
#include "main/random.hpp"
#include "main/bullet/pellet.hpp"
#include "rank.h"
#include "sound_effects.hpp"

void SarielOpening::reset_full()
{
#ifdef HRTP_HOST_TEST
    reset(true,true,true,true,true,true,true,true,true,true,true,true,true,true,true,true);
#else
    *this=SarielOpening{};state_.health.reset(18);
    state_.patterns_until_next=irand()%6+1;
#endif
}
#ifdef HRTP_HOST_TEST
void SarielOpening::reset(bool vortices,bool birds,bool transition,bool arena2,bool slings,bool arena3_transition,bool arena3_lasers,bool arena3_rain,bool arena3_radial,bool arena3_complete,bool arena4_transition,bool arena4_birds,bool arena4_spreads,bool arena4_complete,bool arena1_return,bool form1_loop)
{
    *this=SarielOpening{};state_.health.reset(18);
    form1_loop_=form1_loop;arena1_return_=arena1_return || form1_loop_;arena4_complete_=arena4_complete || arena1_return_;arena4_spreads_=arena4_spreads || arena4_complete_;arena4_birds_=arena4_birds || arena4_spreads_;arena4_transition_=arena4_transition || arena4_birds_;arena3_complete_=arena3_complete || arena4_transition_;arena3_radial_=arena3_radial || arena3_complete_;arena3_rain_=arena3_rain || arena3_radial_;arena3_lasers_=arena3_lasers || arena3_rain_;arena3_transition_=arena3_transition || arena3_lasers_;slings_=slings || arena3_transition_;arena2_=arena2 || slings_;
    vortices_=vortices || birds || transition || arena2_;birds_=birds || transition || arena2_;transition_=transition || arena2_;
    state_.patterns_until_next=irand()%6+1; // source phase0's single pattern-count draw
}
#endif
void SarielOpening::update(bool bomb_damage)
{
    auto &s=state_;if(s.checkpoint) return;
    if(s.phase==100) {update_form2(bomb_damage);return;}
    if(s.phase==7) {update_arena4(bomb_damage);return;}
    if(s.phase==6 && !arena4_transition_) {s.checkpoint=true;return;}
    if(s.phase==8 && !arena1_return_) {s.checkpoint=true;return;}
    if(s.phase==2 || s.phase==4 || s.phase==6 || s.phase==8) {update_transition();return;}
    if(s.phase==3) {update_arena2(bomb_damage);return;}
    if(s.phase==5) {update_arena3(bomb_damage);return;}
    if(s.hp_displayed<s.health.hp) ++s.hp_displayed;
    ++s.frame;++hit_clock_;
    if(s.frame%10==0) {s.shield=s.frame%40/10;++s.shield_puts;}
    if(s.frame%15==0) {s.dress=s.frame%60/15;++s.dress_puts;}
    update_birds();
    if(s.star_departing) advance_star();
    s.circle=-1;
    if(s.pattern==1) update_vortices();
    else if(s.pattern==2) update_bird_pattern();
    else {
        if(s.frame==50) for(int i=0;i<10;++i) {
            s.spawner_x[i]=120+irand()%400;s.spawner_y[i]=100+irand()%100;
        }
        if(s.frame>=50 && s.frame<150) {
            const int i=(s.frame-50)/10,part=s.frame%10;
            if(part<8) {s.circle=i;s.radius=64-part*8;}
            else if(part==9) {
                mdrv2_se_play(SFX_ATTACK_6);
                const int speeds[]={68,72,76,80},difficulty=int(rank)>=0 && int(rank)<4 ? int(rank) : 1;
                shootout_laser_spawn(s.lasers[i],s.spawner_x[i],s.spawner_y[i],irand()%640,400,speeds[difficulty],25,5);
            }
        }
        if(s.frame>200) {s.frame=0;s.pattern=1;++s.patterns_done;}
    }
    update_hit(bomb_damage);
    if(s.health.hp<=0) {s.phase=99;s.checkpoint=true;return;}
    if(s.patterns_done>=s.patterns_until_next && !s.health.invincible) {
        s.phase=2;s.pattern=0;s.patterns_done=0;s.frame=0;s.checkpoint=!transition_;
        if(transition_) {s.gust_serial=0;s.gust_column=-1;s.gust_index=0;}
    }
    if((s.pattern==2 && !birds_) || (s.pattern==1 && !vortices_)) s.checkpoint=true;
}
void SarielOpening::start_form2()
{
    state_=SarielOpeningState{};state_.phase=100;state_.entity.orb_active=true;
    state_.health.reset(9);hit_clock_=0; // approved tuning; source had6
#ifdef HRTP_HOST_TEST
    form2_loop_=form2_leaf_double_=form2_leaf_rain_=form2_leaf_spray_=true;
    form2_sparse_=form2_leaves_=form2_double_spray_=form2_rain_=true;
#endif
}
#ifdef HRTP_HOST_TEST
bool SarielOpening::form2_checkpoint()
{
    if(state_.phase!=99 || !state_.checkpoint || state_.health.hp!=0) return false;
    start_form2(false);
    return true;
}
void SarielOpening::start_form2(bool run,bool rain,bool double_spray,bool leaves,bool sparse,bool leaf_spray,bool leaf_rain,bool leaf_double,bool loop)
{
    start_form2();state_.checkpoint=!run;
    form2_loop_=loop;form2_leaf_double_=leaf_double || loop;
    form2_leaf_rain_=leaf_rain || form2_leaf_double_;form2_leaf_spray_=leaf_spray || form2_leaf_rain_;
    form2_sparse_=sparse || form2_leaf_spray_;form2_leaves_=leaves || form2_sparse_;
    form2_double_spray_=double_spray || form2_leaves_;form2_rain_=rain || form2_double_spray_;
    state_.entity.orb_active=run;state_.health.reset(9);hit_clock_=0; // user-approved publication tuning; source had6
}
#endif
void SarielOpening::clear_form1_projectiles()
{
    for(auto &laser:state_.lasers) laser={};
}
void SarielOpening::update_hit(bool bomb_damage)
{
    auto &s=state_;const auto &orb=orb_get_state();
    constexpr BossEntity face{314,104,64,64,8,8,56,56,true}; // literal inclusive face-vs-orb32 rectangle
    const auto &contact=face.hits_orb(orb.x_position,orb.y_position) ? face : s.entity;
    if(boss_hit_update(s.health,contact,10000,314,104,80,48,bomb_damage)) {hit_clock_=0;s.flash=true;}
    if(s.health.invincible && hit_clock_<40) {
        if(hit_clock_%4==2) s.flash=true;else if(hit_clock_%4==0) s.flash=false;
    } else if(hit_clock_>40) {s.flash=false;hit_clock_=0;}
    if(s.hp_displayed>s.health.hp) s.hp_displayed=s.health.hp;
}
void SarielOpening::update_transition()
{
    auto &s=state_;const int target=s.phase==8 ? 0 : s.phase==6 ? 3 : s.phase==4 ? 2 : 1;
    ++s.frame;++s.transition_updates;
    // Presentation-only: don't freeze the last shake offset for the quiet
    // lead-in. Continue shaking, then center exactly at the first wind frame.
    // The source dress, gust, RNG and SFX clocks below remain unchanged.
    if(target==3) s.shake=s.gust_serial || s.frame>=50 ? 0 : (s.frame/4)%2 ? -2 : 2;
    if(s.frame==20) gust_next_index_=0; // source gust_id restarts for every arena transition
    if(s.frame>=50) {
        if(s.frame==50) {gust_next_column_=0;mdrv2_se_play(SFX_ATTACK_10);}
        s.gust_column=gust_next_column_;s.gust_index=gust_next_index_;++s.gust_serial;
        for(auto &offset:s.gust_offsets) offset=irand()%8;
        if(++gust_next_column_==20) {
            ++gust_next_index_;s.frame=49;
            if(gust_next_index_==3) {s.arena=target;s.frame=0;}
        }
    }
    // frame_bg_transition() animates ONLY the dress, AFTER bg_transition may
    // rewind the clock to49 or copy the new GRP/reset it to0. No hit/grace,
    // shield or bird updates occur in the source's transition phase.
    if(s.frame%15==0) {s.dress=s.frame%60/15;++s.dress_puts;}
    if(s.arena==target) {
        sfx_stop(SFX_ATTACK_10); // user-requested wind-animation cutoff, not a new source cue
        s.phase=target*2+1;s.patterns_until_next=target==0 ? irand()%6+1 : target==1 ? irand()%5+1 : target==2 ? irand()%4+3 : irand()%5+2;
        s.wand=0;s.flash=false;s.shake=0;
        s.vortex_cel=-1;s.circle=-1;s.star_visible=s.star_departing=false;
        if(target==3 || target==0) {
            for(auto &p:s.particles) p.visible=false;
            for(auto &b:s.birds) b.visible=false;
            for(auto &d:s.arena4_debris) d.visible=false;
        }
        if(target==0) s.returned=true;
        s.checkpoint=target==0 ? !form1_loop_ : target==3 ? !arena4_birds_ : target==2 ? !arena3_lasers_ : !arena2_; // older isolated limits; full form1 stops only at HP0, never victory
    }
}
void SarielOpening::raise_wand()
{
    if(wand_done_) return;
    ++wand_clock_;
    if(wand_clock_==2) state_.wand=1;
    if(wand_clock_==16) {state_.wand=2;wand_clock_=0;wand_done_=true;}
}
void SarielOpening::update_vortices()
{
    auto &s=state_;const int f=s.frame;
    raise_wand();
    if(f<50) return;
    if(f>=320) {
        s.vortex_cel=-1;s.wand=0;s.frame=0;s.pattern=2;++s.patterns_done;wand_done_=false;return;
    }
    if(f==50) {
        const int difficulty=int(rank)>=0 && int(rank)<4 ? int(rank) : 1;
        approach_end_=140+difficulty*5;
    }
    if(f==200) {s.dir_first=irand()%2;if(s.dir_first==1) s.wand=0;}
    if(f==240) {
        s.dir_second=irand()%2;
        if(s.dir_second==s.dir_first) {
            if(s.dir_second==0) s.wand=0;else wand_done_=false;
        }
    }
    s.vortex_cel=f%3;
    for(int i=0;i<2;++i) {
        if(f<100) {s.vortex_x[i]=i*608;s.vortex_y[i]=200;}
        else if(f<approach_end_) {s.vortex_x[i]+=i ? -5 : 5;s.vortex_y[i]-=2;}
        else if(f>=200 && f<240) s.vortex_x[i]+=2-s.dir_first*4;
        else if(f>=240) s.vortex_x[i]-=s.dir_second!=s.dir_first ? 2-s.dir_second*4 : 4-s.dir_second*8;
        if(f%4) continue;
        const int x=s.vortex_x[i]+12,y=s.vortex_y[i]+12;
        if(f<approach_end_) {
            Pellets.add_group(x,y,PG_1,TO_SP(7));
            if(f>=100) Pellets.add_single(x,y,iatan2(412-s.vortex_y[i],i*160-68),TO_SP(7));
        } else {
            // Deliberately sequential: i=0 aims against vortex1's PREVIOUS X.
            const int angle=iatan2(388-s.vortex_y[i],s.vortex_x[1-i]-s.vortex_x[i]);
            Pellets.add_single(x,y,0x40,TO_SP(7));
            Pellets.add_single(x,y,angle,TO_SP(7));
            Pellets.add_single(x,y,0x80-angle,TO_SP(7));
        }
    }
}
void SarielOpening::update_birds()
{
    auto &s=state_;
    // Source first hatches EVERY slot, then moves/tests the flying slots. A
    // bird moves and can fire on the same update that hatch reaches zero.
    for(auto &b:s.birds) if(b.alive) {b.visible=s.arena!=3 || b.hatch>0;if(b.hatch>0) {b.cel=1+(25-b.hatch)/5;--b.hatch;}}
    for(auto &b:s.birds) {
        if(!b.alive || b.hatch) continue;
        b.x+=b.vx;b.y+=b.vy;
        if(b.x<0 || b.x>639 || b.y<0 || b.y>399) {b.alive=false;b.visible=false;continue;}
        b.visible=true;
        b.cel=6+(s.frame/5)%2;
        const auto &p=player_get_state();
        if(!player_is_invincible() && b.x>p.x_position-8 && b.x<p.x_position+8 &&
            b.y>p.y_position-24 && b.y<p.y_position+16) {player_is_hit=true;return;}
    }
}
void SarielOpening::advance_star()
{
    auto &s=state_;if(!s.star_visible) return;
    s.star_x+=s.star_vx;s.star_y+=s.star_vy;
    s.star_visible=s.star_x>=-32*16 && s.star_x<=640*16 && s.star_y>=-32*16 && s.star_y<=400*16;
    if(!s.star_visible) s.star_departing=false;
}
void SarielOpening::update_bird_pattern()
{
    auto &s=state_;const int f=s.frame;
    if(f<40) return;
    raise_wand();
    if(f<50) return;
    if(f==50) {
        s.eggs=0;s.star_x=340*16;s.star_y=64*16;
        s.star_vx=(4-(irand()%2)*8)*16;s.star_vy=(2-(irand()%2)*4)*16;
        const int intervals[]={20,15,10,8},difficulty=int(rank)>=0 && int(rank)<4 ? int(rank) : 1;
        bird_interval_=intervals[difficulty];
        s.star_departing=false;s.star_visible=false;mdrv2_se_play(SFX_BOMB_START); // original cue8
    } else if(f<200) {
        s.star_vx+=s.star_x<320*16 ? 1 : -1;s.star_vy+=s.star_y<164*16 ? 1 : -1;
        s.star_x+=s.star_vx;s.star_y+=s.star_vy;s.star_visible=true;
        if(f%bird_interval_==0 && s.star_x>=0 && s.star_x<=608*16 && s.star_y>=0 && s.star_y<=368*16 && s.eggs<30) {
            s.egg_x[s.eggs]=s.star_x>>4;s.egg_y[s.eggs]=s.star_y>>4;++s.eggs;
        }
    } else if(f<400) {
        if(f==200) {
            if(s.star_vx>-4 && s.star_vx<4) s.star_vx=s.star_vx<0 ? -4 : 4;
            if(s.star_vy>-4 && s.star_vy<4) s.star_vy=s.star_vy<0 ? -4 : 4;
            for(int i=s.eggs-1;i>=0;--i) {
                const int a=(irand()&127)+128;
                for(auto &b:s.birds) if(!b.alive) {
                    b={s.egg_x[i],s.egg_y[i],polar_x_fast(0,3,a),polar_y_fast(0,3,a),25,0,true};break;
                }
            }
            s.wand=0;s.bird_group=irand()%2;s.star_departing=true;advance_star();
        }
        if(f%16==0 || f%16==2) for(const auto &b:s.birds) {
            if(!b.alive || b.hatch) continue;
            if(s.bird_group==0) Pellets.add_group(b.x+12,b.y+12,PG_1_AIMED,TO_SP(3));
            else for(int j=0;j<6;++j) Pellets.add_single(b.x+12,b.y+12,j*42,TO_SP(4));
        }
    } else {
        s.frame=0;s.pattern=0;++s.patterns_done;wand_done_=false;
    }
}
void SarielOpening::update_lasers()
{
    if(!state_.checkpoint) for(auto &laser:state_.lasers) shootout_laser_update(laser);
}
