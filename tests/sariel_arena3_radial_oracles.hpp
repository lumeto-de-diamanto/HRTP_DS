struct Arena3RadialReference : Arena3RainReference {
    int volley=0,attempts=0,center_y=120;
    void tick(CPellets &pool,int difficulty,int player_left) {
        if(pattern<3) {Arena3RainReference::tick(pool,difficulty,player_left);return;}
        ++frame;
        if(frame%7==0) for(auto &p:particles) if(!p.alive) {p={irand()%640,400,0,true,false};break;}
        if(frame%2==0) for(auto &p:particles) if(p.alive) {--p.y;++p.age;p.alive=p.age<100;p.visible=p.alive;}
        if(frame==150) cues.push_back(6);
        if(frame>150 && frame<200) {
            const unsigned char angle=(frame-151)*(frame-150)/2;
            ray_x=320+((140*Cos8(angle))>>8);ray_y=160+((140*Sin8(angle))>>8);ray_visible=true;center_y=160;
            if(frame%10==0) cues.push_back(6);
        }
        if(frame==200) ray_visible=false;
        if(frame>200 && frame<=400 && frame%5==0) {
            const unsigned char angle=volley*12;++volley;cues.push_back(7);
            if(frame%15==0) {
                const int slot=((frame-215)/15)%10,speeds[]={60,65,70,75};
                arena3_source_spawn(lasers[slot],320,160,320+((600*Cos8(angle))>>8),speeds[difficulty],160+((600*Sin8(angle))>>8),20,4);++attempts;
            } else pool.add_single(320,160,angle,100);
            const int speeds[]={96,96,64,64,64,48},offsets[]={-4,4,-4,4,0,0};
            const int count=difficulty<2 ? 2 : difficulty==2 ? 4 : 6;
            for(int i=0;i<count;++i) pool.add_single(320,160,(angle+offsets[i])&255,speeds[i]);
        }
        if(frame==450) {frame=0;++pattern;++done;}
    }
};

void arena3_radial_controller_oracle()
{
    player_initialize();shots_initialize();invincible=true;orb_set_position(10000,10000);player_is_hit=false;
    const int saved_speed=pellet_speed;
    for(int difficulty=0;difficulty<4;++difficulty) for(int quota=4;quota<=6;++quota) for(bool cloud:{false,true}) for(bool grace:{false,true}) {
        rank=rank_t(difficulty);pellet_speed=quota%2 ? -15 : 20;initialize_irand(189000+difficulty*39+quota);
        SarielOpening boss;boss.reset(false,false,false,false,false,false,false,false,true);
        auto &s=const_cast<SarielOpeningState&>(boss.state());s.phase=5;s.arena=2;s.patterns_until_next=quota;s.hp_displayed=18;
        Pellets.init();Pellets.spawn_with_cloud=cloud;Arena3RadialReference ref;
        const auto sounds=test_effects.size(),stops=test_effect_stops.size();int shield=0,dress=0;
        for(int tick=1;tick<=1102;++tick) {
            auto &p=const_cast<PlayerState&>(player_get_state());p.x_position=(tick*23)%609;
            const int f=ref.frame+1;if(f%10==0) ++shield;if(f%15==0) ++dress;
            if(grace && tick==1102) {s.health.invincible=true;s.health.invincibility_frame=0;}
            const auto random=irand_state();CPellets expected=Pellets;ref.tick(expected,difficulty,p.x_position);
            const auto spawn_rng=irand_state();
            if(tick<1102) {expected.update(true);for(auto &l:ref.lasers) arena3_source_advance(l);}
            const auto end_rng=irand_state();irand_restore(random);boss.update();const auto actual_spawn=irand_state();
            assert(!std::memcmp(&spawn_rng,&actual_spawn,sizeof(spawn_rng)));
            boss.update_lasers();if(tick<1102) Pellets.update(true);const auto actual_end=irand_state();
            assert(!std::memcmp(&end_rng,&actual_end,sizeof(end_rng)) && !std::memcmp(&expected,&Pellets,sizeof(expected)));
            for(int i=0;i<10;++i) arena3_assert_laser(s.lasers[i],ref.lasers[i]);
            for(int i=0;i<30;++i) {
                const auto &a=s.wavy_particles[i],&b=ref.particles[i];
                assert(a.x==b.x && a.y==b.y && a.age==b.age && a.alive==b.alive && a.visible==b.visible);
            }
            const bool transition=tick==1102 && quota==4 && !grace;
            assert(s.checkpoint==(tick==1102) && s.phase==(transition ? 6 : 5));
            assert(s.frame==ref.frame && s.pattern==(transition ? 0 : ref.pattern) && s.patterns_done==(transition ? 0 : ref.done));
            assert(s.ray_x==ref.ray_x && s.ray_y==ref.ray_y && s.ray_visible==ref.ray_visible && s.ray_center_y==ref.center_y && s.shake==ref.shake);
            assert(s.shield_puts==shield && s.dress_puts==dress && s.health.hp==18);
            assert(test_effects.size()==sounds+ref.cues.size() && test_effect_stops.size()==stops);
            for(unsigned i=0;i<ref.cues.size();++i) assert(test_effects[sounds+i]==ref.cues[i]);
        }
        assert(ref.volley==40 && ref.attempts==13 && ref.volleys==38);
        const auto frozen=boss;boss.update(true);boss.update_lasers();assert(!std::memcmp(&frozen,&boss,sizeof(boss)));
    }
    // Check every stack's raw spawn order/speeds/byte-wrapped angles without
    // reusing add_single as an oracle, including one available and full pools.
    for(int difficulty=0;difficulty<4;++difficulty) for(int offset:{-15,20}) for(bool cloud:{false,true}) for(int capacity:{0,1,100}) {
        rank=rank_t(difficulty);pellet_speed=offset;
        SarielOpening boss;boss.reset(false,false,false,false,false,false,false,false,true);
        auto &s=const_cast<SarielOpeningState&>(boss.state());s.phase=5;s.arena=2;s.pattern=3;s.patterns_done=3;s.patterns_until_next=6;
        for(auto &p:s.wavy_particles) p={0,350,1,true,true}; // no particle RNG draws
        int emitted=0;const auto sounds=test_effects.size();
        for(int f=1;f<=400;++f) {
            for(auto &p:s.wavy_particles) p={0,350,1,true,true};
            Pellets.init();Pellets.spawn_with_cloud=cloud;
            for(int i=capacity;i<100;++i) {Pellets.p[i].moving=true;Pellets.p[i].cur_left.v=-1000;}
            const auto random=irand_state();boss.update();const auto after=irand_state();
            assert(!std::memcmp(&random,&after,sizeof(random)));
            if(f<205 || f%5) continue;
            const unsigned char a=emitted*12;++emitted;
            int speeds[7]{},angles[7]{},count=0;
            if(f%15) {speeds[count]=100;angles[count++]=a;}
            for(int pair=0;pair<(difficulty>=2 ? 2 : 1);++pair) for(int sign:{-1,1}) {
                speeds[count]=pair ? 64 : 96;angles[count++]=(a+sign*4)&255;
            }
            if(difficulty==3) for(int speed:{64,48}) {speeds[count]=speed;angles[count++]=a;}
            assert(Pellets.alive_count()==100-capacity+std::min(capacity,count));
            for(int i=0;i<std::min(capacity,count);++i) {
                const auto &p=Pellets.p[i];const int base=speeds[i]+difficulty*6,speed=base+offset*base/40;
                assert(p.cur_left.v==5120 && p.cur_top.v==2560 && p.angle==angles[i] && p.motion_type==PM_REGULAR && p.from_group==PG_NONE);
                assert(p.moving==!cloud && p.cloud_frame==(cloud ? 1 : 0) && p.speed.v==0);
                assert(p.velocity.x.v==((speed*Cos8(angles[i]))>>8) && p.velocity.y.v==((speed*Sin8(angles[i]))>>8));
            }
        }
        assert(emitted==40 && test_effects.size()==sounds+45);
        // With no laser advancement the repeated0 and modulo-wrapped0/1 are
        // refused, retaining the FIRST occupant rather than replacing it.
        assert(s.lasers[0].age==0 && s.lasers[0].width==4 && s.lasers[0].moveout_age==20);
        const int angle=iatan2((600*Sin8(12))>>8,(600*Cos8(12))>>8);
        assert(s.lasers[0].step_x==Cos8(angle) && s.lasers[0].step_y==Sin8(angle));
    }
    for(bool grace:{false,true}) {
        Pellets.init();SarielOpening boss;boss.reset(false,false,false,false,false,false,false,false,true);
        auto &s=const_cast<SarielOpeningState&>(boss.state());s.phase=5;s.arena=2;s.pattern=2;s.frame=300;s.patterns_done=2;s.patterns_until_next=3;
        s.health.invincible=grace;s.health.invincibility_frame=0;boss.update();
        assert(s.checkpoint==!grace && s.phase==(grace ? 5 : 6) && s.pattern==(grace ? 3 : 0) && !s.frame);
    }
    for(bool lethal:{false,true}) {
        Pellets.init();SarielOpening boss;boss.reset(false,false,false,false,false,false,false,false,true);
        auto &s=const_cast<SarielOpeningState&>(boss.state());s.phase=5;s.arena=2;s.pattern=3;s.frame=166;s.patterns_done=3;s.patterns_until_next=3;
        s.health.hp=lethal ? 1 : 18;s.health.invincible=!lethal;s.health.invincibility_frame=40;
        boss.update(lethal);assert(s.checkpoint && s.phase==(lethal ? 99 : 6));
    }
    // Independent4px laser contact masks for every radial direction and rank.
    for(int difficulty=0;difficulty<4;++difficulty) for(int shot=0;shot<40;++shot) {
        const unsigned char angle=shot*12;
        rank=rank_t(difficulty);SarielOpening boss;boss.reset(false,false,false,false,false,false,false,false,true);
        auto &s=const_cast<SarielOpeningState&>(boss.state());s.phase=5;s.arena=2;
        const int speeds[]={60,65,70,75};ShootoutLaser ref;
        arena3_source_spawn(ref,320,160,320+((600*Cos8(angle))>>8),speeds[difficulty],160+((600*Sin8(angle))>>8),20,4);s.lasers[0]=ref;
        invincible=false;
        for(int tick=0;tick<100;++tick) {
            auto &p=const_cast<PlayerState&>(player_get_state());p.x_position=(tick*29)%609;
            arena3_source_advance(ref);bool hit=false;
            arena3_source_laser_groups(ref,[&](int left,int y,unsigned) {hit|=y>player_top+8 && p.x_position+4<=left && p.x_position+24>left;});
            player_is_hit=false;boss.update_lasers();assert(player_is_hit==hit);arena3_assert_laser(s.lasers[0],ref);
        }
        invincible=true;
    }
    pellet_speed=saved_speed;Pellets.init();player_initialize();shots_initialize();orb_set_position(10000,10000);player_is_hit=false;
    std::puts("Sariel radial stacks:1102-update live-pool four-rank/quota4..6/cloud/grace/RNG continuation;49 accelerating warning frames atY160,40 ordered byte-wrapped rank stacks,13 modulo laser attempts/live-slot refusal,4px20-age beams/contact, speed extrema/full/one-slot pools and next-shake/arena/lethal boundaries passed");
}
