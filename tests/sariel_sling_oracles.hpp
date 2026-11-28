// Source b20m.cpp phase3: persistent pattern state and exact call/RNG order.
struct Arena2Reference {
    int frame=0,pattern=0,done=0,wand=0,raise=0;
    int ring_interval=12,sling_interval=3;
    unsigned char angle=0;
    SarielParticle particles[30]{};
    SarielSnowflake f{};
    std::vector<int> cues;
    void tick(CPellets &pool,int difficulty) {
        ++frame;
        if(frame%7==0) for(auto &p:particles) if(!p.alive) {p={irand()%640,0,irand()%15+2,true,false};break;}
        if(frame%2==0) for(auto &p:particles) if(p.alive) {p.y+=p.vy;p.alive=p.y<399;p.visible=p.alive;}
        if(!pattern) {
            if(frame<10) f.phase=-1;
            if(frame%160==0) f.phase=0;
            if(f.phase==0) {
                ++raise;if(raise==2) wand=1;
                if(raise==16) {wand=2;raise=0;f.phase=1;}
            }
            if(f.phase==1) {
                const int a=iatan2(player_center_y()-68,player_center_x()-344);
                f.x=5440;f.y=1024;f.vx=(112*Cos8(a))>>8;f.vy=(112*Sin8(a))>>8;
                f.phase=2;f.star_visible=f.detonating=false;cues.push_back(6);
            }
            bool early=false;
            if(f.phase==2) {
                f.moving=false;f.y+=f.vy;
                if(f.y>=6336) {f.phase=3;wand=0;early=true;}
                else {f.x+=f.vx;f.moving=true;}
            }
            if(!early) {
                if(f.phase==3) {
                    f.outer1=48;f.outer2=16;f.inner=24;f.center_y=player_center_y();
                    f.star_x=f.x;f.star_y=400-irand()%48;
                    f.detonating=true;f.star_visible=false;cues.push_back(10);
                }
                if(f.phase>=3) ++f.phase;
                if(f.phase>=5 && f.phase%8==0) {
                    f.outer1-=6;f.outer2+=6;f.inner+=4;
                    f.star_x=irand()%64+(f.x>>4)-28;f.star_y=400-irand()%48;
                    if(f.outer1<=8) {f.phase=-1;f.detonating=f.star_visible=false;}
                    else {f.center_y=player_center_y();f.star_visible=true;}
                }
            }
        } else {
            const int intervals[]={4,3,2,2};if(frame==10) sling_interval=intervals[difficulty];
            if(frame%200>=150 && frame%sling_interval==0) {
                const unsigned char a=static_cast<unsigned char>(irand());
                pool.add_single(320+((40*Sin8(a))>>8),180+((40*Cos8(a))>>8),0,0,PM_SLING_AIMED,72);
            }
            if(frame>=299) frame=0;
        }
        if(frame<5) {const int intervals[]={18,12,10,8};ring_interval=intervals[difficulty];angle=0;}
        if(frame%ring_interval==0) {
            pool.spawn_with_cloud=true;
            pool.add_single(568,160,static_cast<unsigned char>(-angle),56);
            pool.add_single(568,160,static_cast<unsigned char>(128-angle),56);
            pool.add_single(64,160,angle,56);
            pool.add_single(64,160,static_cast<unsigned char>(128+angle),56);
            angle=static_cast<unsigned char>(angle+ring_interval);
        }
        if(frame>479) frame=0;
        if(!frame) {pattern=1-pattern;++done;}
    }
};

void sling_continuation_oracle()
{
    const int speed=pellet_speed;pellet_speed=0;invincible=true;player_initialize();shots_initialize();orb_set_position(10000,10000);
    for(int difficulty=0;difficulty<4;++difficulty) for(int quota=1;quota<=5;++quota) for(bool grace:{false,true}) {
        rank=rank_t(difficulty);initialize_irand(78301+difficulty*71+quota);
        SarielOpening boss;boss.reset(false,false,false,false,true);
        auto &s=const_cast<SarielOpeningState&>(boss.state());s.phase=3;s.arena=1;s.patterns_until_next=quota;
        Arena2Reference ref;Pellets.init();const auto sounds=test_effects.size();int tick=0,grace_left=-1;
        while(!s.checkpoint) {
            assert(++tick<2500);
            auto &player=const_cast<PlayerState&>(player_get_state());player.x_position=80+(tick*3)%480;
            const int length=ref.pattern ? 299 : 480;
            if(grace && ref.done==quota-1 && ref.frame==length-1) {
                s.health.invincible=true;s.health.invincibility_frame=0;grace_left=41;
            }
            CPellets expected=Pellets;const auto before=irand_state();ref.tick(expected,difficulty);
            const auto spawn_rng=irand_state();expected.update(true);const auto final_rng=irand_state();
            irand_restore(before);boss.update();const auto actual_spawn_rng=irand_state();
            assert(!std::memcmp(&spawn_rng,&actual_spawn_rng,sizeof(spawn_rng)));
            Pellets.update(true);const auto actual_rng=irand_state();
            assert(!std::memcmp(&final_rng,&actual_rng,sizeof(final_rng)));
            assert(!std::memcmp(&expected,&Pellets,sizeof(expected))); // copied pool, including retained slot fields
            assert(s.wand==ref.wand && !std::memcmp(&s.flake,&ref.f,sizeof(ref.f)));
            for(int i=0;i<30;++i) {
                const auto &a=s.particles[i],&b=ref.particles[i];
                assert(a.x==b.x && a.y==b.y && a.vy==b.vy && a.alive==b.alive && a.visible==b.visible);
            }
            assert(test_effects.size()==sounds+ref.cues.size());
            for(unsigned i=0;i<ref.cues.size();++i) assert(test_effects[sounds+i]==ref.cues[i]);
            if(grace_left>0) --grace_left;
            const bool end=ref.done>=quota && (!grace || grace_left==0);
            assert(s.checkpoint==end && s.phase==(end ? 4 : 3));
            assert(s.frame==(end ? 0 : ref.frame) && s.pattern==(end ? 0 : ref.pattern) && s.patterns_done==(end ? 0 : ref.done));
            if(ref.done==2 && ref.frame==174) assert(ref.f.phase==2 && ref.wand==2); // retained raise clock
        }
        assert(s.health.hp==18);
        const auto frozen=boss;boss.update(true);assert(!std::memcmp(&frozen,&boss,sizeof(boss)));
    }
    // Pool saturation still consumes the random origin; sling never forces the cloud flag.
    for(bool full:{false,true}) for(bool cloud:{false,true}) {
        rank=RANK_LUNATIC;SarielOpening boss;boss.reset(true,true,true,true,true);
        auto &s=const_cast<SarielOpeningState&>(boss.state());s.phase=3;s.arena=1;s.pattern=1;s.patterns_until_next=5;
        Pellets.init();boss.update();s.frame=9;boss.update();s.frame=149;
        Pellets.init();Pellets.spawn_with_cloud=cloud;
        for(int i=0;i<PELLET_COUNT;++i) {Pellets.p[i].moving=full;Pellets.p[i].sling_direction=2;}
        const auto rng=irand_state();const unsigned char a=static_cast<unsigned char>(irand());const auto expected_rng=irand_state();
        irand_restore(rng);boss.update();const auto after=irand_state();assert(!std::memcmp(&after,&expected_rng,sizeof(after)));
        if(!full) {
            const auto &p=Pellets.p[0];assert(p.motion_type==PM_SLING_AIMED && p.speed.v==72 && p.sling_direction==2);
            assert(p.cur_left.to_pixel()==320+((40*Sin8(a))>>8) && p.cur_top.to_pixel()==180+((40*Cos8(a))>>8));
            assert(p.cloud_frame==(cloud ? 1 : 0) && p.moving==!cloud);
        }
    }
    // Independent Q4 trajectory for each rotation, nine-frame cloud and final player aim.
    for(int direction=0;direction<=2;++direction) {
        Pellets.init();Pellets.spawn_with_cloud=true;Pellets.p[0].sling_direction=direction;
        Pellets.add_single(320,180,0,0,PM_SLING_AIMED,72);
        int x=5120,y=2880,chosen=direction,vx=0,vy=0;
        for(int tick=1;tick<=43;++tick) {
            const auto rng=irand_state();
            if(tick==9 && !chosen) chosen=(irand()&1)+1;
            const auto expected_rng=irand_state();irand_restore(rng);
            if(tick>=9) {
                const int n=tick-9;
                if(n<32) {vx=(72*Cos8(n*8))>>8;vy=(72*Sin8(n*8))>>8;if(chosen==2) std::swap(vx,vy);}
                else if(n==32) {const int a=iatan2(player_center_y()-(y>>4),player_center_x()-8-(x>>4));vx=(72*Cos8(a))>>8;vy=(72*Sin8(a))>>8;}
                x+=vx;y+=vy;
            }
            Pellets.update(true);const auto after=irand_state();const auto &p=Pellets.p[0];
            assert(!std::memcmp(&after,&expected_rng,sizeof(after)) && p.cur_left.v==x && p.cur_top.v==y);
            assert(p.from_group==(tick>=41 ? PG_1_AIMED : PG_NONE));
            if(tick==8) assert(p.cloud_released && p.moving && !p.angle);
        }
    }
    for(int pattern=0;pattern<2;++pattern) {
        SarielOpening boss;boss.reset(true,true,true,true,true);auto &s=const_cast<SarielOpeningState&>(boss.state());
        s.phase=3;s.arena=1;s.pattern=pattern;s.health.hp=1;s.patterns_until_next=5;
        boss.update(true);assert(s.phase==99 && s.checkpoint && !s.health.hp);
    }
    pellet_speed=speed;Pellets.init();player_initialize();orb_set_position(10000,10000);
    std::puts("Sariel sling continuation: four ranks, quotas1..5/grace, live copied-pool RNG/spawns/trajectories, frame0 boundary rings, persistent wand clock, full-pool/cloud/retained directions, independent Q4 rotation/aim and lethal checkpoints passed");
}
