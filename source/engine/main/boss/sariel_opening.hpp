#pragma once
#include "boss.hpp"
#include "main/bullet/shootout_laser.hpp"
#include "main/math/trig.hpp"

struct SarielIntroFrame {
    enum Phase { Scroll,Diagonal,Flash,Complete } phase=Scroll;
    int line=399,diagonal=-1,inversion=0,brightness=0;
};
class SarielIntro {
    int scroll_=399,step_=0,hold_=0,flash_=0;
    bool done_=false;
public:
    bool next(SarielIntroFrame &out) {
        if(done_) return false;
        if(scroll_>=0) {out={SarielIntroFrame::Scroll,scroll_--,-1,0,0};return true;}
        if(step_<130) {
            out={SarielIntroFrame::Diagonal,0,step_,0,0};
            if(++hold_==((step_+1)*12/5-step_*12/5)) {hold_=0;++step_;}
            return true; // source delay(40ms), rational60Hz holds, no cumulative drift
        }
        // User-requested Kikuri replacement: native white pulse, red-plane
        // palette inversion, then16-level recovery. No square-mask animation.
        done_=flash_==48;
        out={done_ ? SarielIntroFrame::Complete : SarielIntroFrame::Flash,0,129,
             flash_<16 ? 16 : flash_<48 ? 15-(flash_-16)/2 : 0,
             flash_<8 ? 16-flash_*2 : 0};
        ++flash_;return true;
    }
};

struct SarielBird {
    int x=0,y=0,vx=0,vy=0,hatch=0,cel=0;
    bool alive=false,visible=true;
};
struct SarielParticle {
    int x=0,y=0,vy=0;
    bool alive=false,visible=false;
};
struct SarielSnowflake {
    int phase=-1,x=0,y=0,vx=0,vy=0; // phase also aliases the source detonation counter
    int star_x=0,star_y=0,outer1=0,outer2=0,inner=0,center_y=0;
    bool moving=false,detonating=false,star_visible=false;
};
struct SarielWavyParticle {
    int x=0,y=0,age=0;
    bool alive=false,visible=false;
};
struct SarielDebris {
    int x=0,y=383,cel=3;
    bool visible=false;
};
struct SarielHorizontalParticle {
    double x=0,vx=0; // source stores double after each update (including0.1 drag)
    int y=0;
    bool alive=false,visible=false;
};
struct SarielLeaf {
    enum {Free=0,Spark=1,Splash=2,SplashDone=5,Leaf=6};
    int flag=Free,x=0,y=0,vx=0,vy=0; // source decimal subpixels: 10 units/pixel, NOT Q4
    int cel=-1; // held render descriptor: spark/left/right, then splash0..2
    bool visible=false;
};
struct SarielOpeningState {
    BossEntity entity{304,144,48,48,-16,-16,64,64,true};
    BossHealth health{};
    int phase=1,frame=0,pattern=0,patterns_done=0,patterns_until_next=0,hp_displayed=0;
    int shield=-1,dress=-1,circle=-1,radius=0;
    int shield_puts=0,dress_puts=0; // chronological native alpha puts, not render clocks
    int spawner_x[10]{},spawner_y[10]{};
    int vortex_x[2]{},vortex_y[2]{},vortex_cel=-1,wand=0;
    int dir_first=-1,dir_second=-1;
    int arena=0,transition_updates=0,gust_serial=0,gust_column=-1,gust_index=0;
    unsigned char gust_offsets[100]{};
    SarielBird birds[30]{};
    int egg_x[30]{},egg_y[30]{},eggs=0,bird_group=0;
    int star_x=0,star_y=0,star_vx=0,star_vy=0; // Q4, native source integrator
    bool star_visible=false,star_departing=false;
    SarielParticle particles[30]{};
    SarielSnowflake flake{};
    SarielWavyParticle wavy_particles[30]{};
    int ray_x=0,ray_y=0,ray_center_y=120;
    bool ray_visible=false;
    int shake=0; // signed DS-pixel displacement; source +/-4 native pixels
    int debris_serial=0,debris_x=0,debris_cel=3,bird_setting=0;
    SarielDebris arena4_debris[2]{};
    int stacks_target=0,stacks_y=0,stacks_interval=0;
    ShootoutLaser lasers[SHOOTOUT_LASER_COUNT]{};
    bool flash=false,checkpoint=false,returned=false;
    SarielHorizontalParticle horizontal[30]{};
    int pulse_r=0,pulse_b=0,form2_interval=0,spray_target=0,spray_speed=112,spray_step=0;
    int spray_pass=0; // second spray: right/left/right/left, then reset at4
    bool spray_returning=false;
    int warning_radius=-1;
    int rain_target_y=399,rain_cel=3,rain_count=0;
    SarielDebris rain_debris[2]{};
    SarielLeaf leaves[30]{};
    int form2_loops=0; // source8->4 returns; never reset between combat rings
};
// Complete two-form encounter. Optional isolated boundaries are host-test-only;
// production runs both complete first-form rings and second-form loops to HP0.
class SarielOpening {
    SarielOpeningState state_{};
    int hit_clock_=0;
    int wand_clock_=0,approach_end_=145,bird_interval_=15;
    bool wand_done_=false;
#ifdef HRTP_HOST_TEST
    bool vortices_=false,birds_=false,transition_=false,arena2_=false;
#else
    static constexpr bool vortices_=true,birds_=true,transition_=true,arena2_=true;
#endif
    int flake_wand_clock_=0,sling_interval_=3,ring_interval_=12;
    unsigned char ring_angle_=0;
#ifdef HRTP_HOST_TEST
    bool slings_=false,arena3_transition_=false;
    bool arena3_lasers_=false,arena3_rain_=false,arena3_radial_=false,arena3_complete_=false;
    bool arena4_transition_=false,arena4_birds_=false,arena4_spreads_=false,arena4_complete_=false;
    bool arena1_return_=false,form1_loop_=false;
    bool form2_rain_=false,form2_double_spray_=false,form2_leaves_=false,form2_sparse_=false;
    bool form2_leaf_spray_=false,form2_leaf_rain_=false,form2_leaf_double_=false;
    bool form2_loop_=false;
#else
    static constexpr bool slings_=true,arena3_transition_=true;
    static constexpr bool arena3_lasers_=true,arena3_rain_=true,arena3_radial_=true,arena3_complete_=true;
    static constexpr bool arena4_transition_=true,arena4_birds_=true,arena4_spreads_=true,arena4_complete_=true;
    static constexpr bool arena1_return_=true,form1_loop_=true;
#endif
    int bottom_target_=2,bottom_debris_=3;
    int stacks_cel_=0; // source static starts with vortex cels; persists across attack rings
    unsigned char radial_angle_=0,radial_velocity_=0;
    int ray_origin_x_=0,ray_origin_y_=0,ray_vx_=0,ray_vy_=0,laser_target_first_=0,arena3_laser_speed_=64;
    int gust_next_column_=0,gust_next_index_=0;
    void update_vortices();
    void raise_wand();
    void update_birds();
    void update_bird_pattern();
    void advance_star();
    void update_transition();
    void update_hit(bool bomb_damage);
    void update_arena2(bool bomb_damage);
    void update_snowflake();
    void update_particles();
    void update_arena3(bool bomb_damage);
    void update_wavy_particles();
    void update_four_aimed_lasers();
    void update_radial_stacks();
    void update_arena4(bool bomb_damage);
    void update_vertical_stacks();
    void update_form2(bool bomb_damage);
    void update_form2_leaves(int interval);
public:
    void reset_full();
#ifdef HRTP_HOST_TEST
    void reset(bool vortices=false,bool birds=false,bool transition=false,bool arena2=false,bool slings=false,bool arena3_transition=false,bool arena3_lasers=false,bool arena3_rain=false,bool arena3_radial=false,bool arena3_complete=false,bool arena4_transition=false,bool arena4_birds=false,bool arena4_spreads=false,bool arena4_complete=false,bool arena1_return=false,bool form1_loop=false);
#endif
    void update(bool bomb_damage=false);
    void update_lasers();
    void clear_form1_projectiles();
#ifdef HRTP_HOST_TEST
    bool form2_checkpoint(); // isolated transition boundary for host oracles
#endif
    void start_form2();
#ifdef HRTP_HOST_TEST
    void start_form2(bool run,bool rain=false,bool double_spray=false,bool leaves=false,bool sparse=false,bool leaf_spray=false,bool leaf_rain=false,bool leaf_double=false,bool loop=false);
    // -1: no attack boundary; source rings continue until the separate HP0 limit.
    int form2_review_limit() const {return form2_loop_ ? -1 : form2_leaf_double_ ? 4 : form2_leaf_rain_ ? 8 : form2_leaf_spray_ ? 7 : form2_sparse_ ? 6 : form2_leaves_ ? 5 : form2_double_spray_ ? 4 : form2_rain_ ? 3 : 2;}
#endif
    const SarielOpeningState &state() const {return state_;}
};
