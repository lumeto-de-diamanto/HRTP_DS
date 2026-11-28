// Literal b20m.cpp volley table: frame, count, first angle, delta, Q4 speed.
constexpr int arena4_semicircles[4][5]={{50,20,0,7,32},{60,10,4,12,48},{70,8,4,14,64},{80,10,14,10,48}};

void arena4_spread_controller_oracle()
{
    player_initialize();shots_initialize();invincible=true;player_is_hit=false;orb_set_position(10000,10000);
    const int old_speed=pellet_speed;
    // Independently inspect every accepted pellet, including sparse/full pools,
    // pending clouds, first-free-slot order and all rank/global speed settings.
    for(int difficulty=0;difficulty<4;++difficulty) for(int knob:{-15,0,20}) for(bool cloud:{false,true})
    for(int occupied=0;occupied<4;++occupied) for(const auto &volley:arena4_semicircles) {
        rank=rank_t(difficulty);pellet_speed=knob;Pellets.init();Pellets.spawn_with_cloud=cloud;
        for(int i=0;i<100;++i) {
            auto &p=Pellets.p[i];p.moving=occupied==2 || (occupied==1 && i%17!=0);
            p.cloud_frame=occupied==3 ? 2 : 0;p.sling_direction=i%3;p.angle=201;
        }
        SarielOpening boss;boss.reset(false,false,false,false,false,false,false,false,false,false,false,false,true);
        auto &s=const_cast<SarielOpeningState&>(boss.state());s.phase=7;s.arena=3;s.pattern=1;s.patterns_done=1;s.patterns_until_next=6;s.frame=volley[0]-1;
        for(auto &p:s.particles) p={0,200,0,true,true}; // suppress common spawn draws
        const auto pool=Pellets;const auto random=irand_state();const auto sounds=test_effects.size(),stops=test_effect_stops.size();
        boss.update();const auto after=irand_state();assert(!std::memcmp(&random,&after,sizeof(random)));
        int accepted=0;
        for(int i=0;i<100;++i) {
            const auto &a=Pellets.p[i],&before=pool.p[i];
            if(before.moving || before.cloud_frame || accepted==volley[1]) {assert(!std::memcmp(&a,&before,sizeof(a)));continue;}
            const int angle=volley[2]+accepted*volley[3],base=volley[4]+difficulty*6;
            const int speed=std::max(16,base+(knob*base)/40);
            assert(a.moving==!cloud && a.cloud_frame==(cloud ? 1 : 0) && !a.cloud_released);
            assert(a.cur_left.v==320*16 && a.cur_top.v==160*16 && a.prev_left.v==320*16 && a.prev_top.v==160*16);
            assert(a.angle==angle && a.velocity.x.v==((speed*Cos8(angle))>>8) && a.velocity.y.v==((speed*Sin8(angle))>>8));
            assert(a.motion_type==PM_REGULAR && !a.speed.v && a.from_group==PG_NONE && !a.decay_frame && a.sling_direction==before.sling_direction);
            ++accepted;
        }
        assert(accepted==(occupied>=2 ? 0 : occupied==1 ? 6 : volley[1]));
        assert(Pellets.spawn_with_cloud==cloud && test_effects.size()==sounds && test_effect_stops.size()==stops);
        assert(s.frame==volley[0] && !s.checkpoint && s.pattern==1 && s.patterns_done==1);
    }
    // Real birds -> spreads continuation. Common particles and survivors keep
    // their clocks; only the bird-rain firing stops when pattern1 begins.
    for(int difficulty=0;difficulty<4;++difficulty) for(int quota=2;quota<=6;++quota)
    for(bool cloud:{false,true}) for(bool grace:{false,true}) {
        rank=rank_t(difficulty);pellet_speed=quota%2 ? -15 : 20;initialize_irand(681000+difficulty*31+quota);
        SarielOpening boss;boss.reset(false,false,false,false,false,false,false,false,false,false,false,false,true);
        auto &s=const_cast<SarielOpeningState&>(boss.state());s.phase=7;s.arena=3;s.patterns_until_next=quota;s.hp_displayed=18;
        Arena4BirdReference ref;
        for(int i=0;i<4;++i) {
            s.birds[i]=ref.birds[i]={100+i*80,280-i*20,i%2 ? -1 : 1,-1,0,6,true,false};
            s.particles[i]=ref.particles[i]={i*80,350+i,8+i,true,false};
        }
        Pellets.init();Pellets.spawn_with_cloud=cloud;const auto sounds=test_effects.size(),stops=test_effect_stops.size();
        int shield_puts=0,dress_puts=0,shots=0;
        for(int tick=1;tick<=451;++tick) {
            const int f=tick<=300 ? tick : tick-300;
            if(f%10==0) ++shield_puts;
            if(f%15==0) ++dress_puts;
            if(grace && tick==451) {s.health.invincible=true;s.health.invincibility_frame=0;}
            const auto random=irand_state();CPellets expected=Pellets;
            if(tick<=300) ref.tick(expected,difficulty);
            else {
                ref.common();
                for(const auto &v:arena4_semicircles) if(f==v[0]) for(int i=0;i<v[1];++i) {
                    expected.add_single(320,160,v[2]+i*v[3],v[4]);++shots;
                }
            }
            const auto spawn_rng=irand_state();if(tick<451) expected.update(true);const auto end_rng=irand_state();
            irand_restore(random);boss.update();const auto actual_spawn=irand_state();
            assert(!std::memcmp(&spawn_rng,&actual_spawn,sizeof(spawn_rng)));
            boss.update_lasers();if(tick<451) Pellets.update(true);const auto actual_end=irand_state();
            assert(!std::memcmp(&end_rng,&actual_end,sizeof(end_rng)) && !std::memcmp(&expected,&Pellets,sizeof(expected)));
            const bool transition=tick==451 && quota==2 && !grace;
            assert(s.checkpoint==(tick==451) && s.phase==(transition ? 8 : 7) && s.arena==3);
            assert(s.frame==((tick==300 || tick==451) ? 0 : f));
            assert(s.pattern==(transition ? 0 : tick==451 ? 2 : tick>=300 ? 1 : 0));
            assert(s.patterns_done==(transition ? 0 : tick==451 ? 2 : tick>=300 ? 1 : 0));
            assert(s.shield_puts==shield_puts && s.dress_puts==dress_puts && s.health.hp==18 && !s.shake);
            for(int i=0;i<30;++i) {
                const auto &a=s.birds[i],&b=ref.birds[i];assert(a.x==b.x && a.y==b.y && a.vx==b.vx && a.vy==b.vy && a.hatch==b.hatch && a.cel==b.cel && a.alive==b.alive && a.visible==b.visible);
                const auto &p=s.particles[i],&q=ref.particles[i];assert(p.x==q.x && p.y==q.y && p.vy==q.vy && p.alive==q.alive && p.visible==q.visible);
            }
            assert(s.ray_visible==ref.ray_visible && s.debris_serial==ref.debris_serial && test_effects.size()==sounds+ref.cues && test_effect_stops.size()==stops);
            if(tick==300) ref.frame=0;
        }
        assert(shots==48 && ref.cues==4 && shield_puts==45 && dress_puts==30);
        const auto frozen=boss;const auto pool=Pellets;const auto random=irand_state();boss.update(true);boss.update_lasers();const auto after=irand_state();
        assert(!std::memcmp(&frozen,&boss,sizeof(boss)) && !std::memcmp(&pool,&Pellets,sizeof(pool)) && !std::memcmp(&random,&after,sizeof(random)));
    }
    {SarielOpening boss;boss.reset(false,false,false,false,false,false,false,false,false,false,false,false,true);auto &s=const_cast<SarielOpeningState&>(boss.state());s.phase=7;s.arena=3;s.pattern=1;s.health.hp=1;boss.update(true);assert(s.phase==99 && s.checkpoint);}
    pellet_speed=old_speed;Pellets.init();player_initialize();shots_initialize();player_is_hit=false;orb_set_position(10000,10000);
    std::puts("Sariel A4 semicircles: exact four silent volleys/48 regular pellets/origins/angles/rank speeds, sparse+full+cloud slot rules, continued birds/particles/live pools/RNG,151-update quota/grace/lethal and frozen non-victory boundaries passed");
}
