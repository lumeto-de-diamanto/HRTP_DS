// Source dispatch reuses exactly the first shake and laser/rain helpers for
// patterns4/5. Reuse their independent reference too, preserving all live state.
struct Arena3CompleteReference : Arena3RadialReference {
    void tick(CPellets &pool,int difficulty,int player_left) {
        if(pattern<=3) {Arena3RadialReference::tick(pool,difficulty,player_left);return;}
        if(pattern==4 || pattern==5) {
            const int original=pattern,previous_done=done,next_frame=frame+1;
            pattern=original==4 ? 1 : 2;
            Arena3RainReference::tick(pool,difficulty,player_left);
            pattern=done==previous_done ? original : original==4 ? 5 : 10;
            if(original==5 && next_frame==51) center_y=120;
            return;
        }
        assert(pattern==10);
        ++frame;
        if(frame%7==0) for(auto &p:particles) if(!p.alive) {p={irand()%640,400,0,true,false};break;}
        if(frame%2==0) for(auto &p:particles) if(p.alive) {--p.y;++p.age;p.alive=p.age<100;p.visible=p.alive;}
    }
};

void arena3_complete_controller_oracle()
{
    player_initialize();shots_initialize();invincible=true;orb_set_position(10000,10000);player_is_hit=false;
    const int saved_speed=pellet_speed;
    const int ends[]={652,1102,1152,1453};
    for(int difficulty=0;difficulty<4;++difficulty) for(int quota=3;quota<=6;++quota) for(bool cloud:{false,true}) for(bool grace:{false,true}) {
        rank=rank_t(difficulty);pellet_speed=quota%2 ? -15 : 20;initialize_irand(276000+difficulty*43+quota);
        SarielOpening boss;boss.reset(false,false,false,false,false,false,false,false,false,true);
        auto &s=const_cast<SarielOpeningState&>(boss.state());s.phase=5;s.arena=2;s.patterns_until_next=quota;s.hp_displayed=18;
        Pellets.init();Pellets.spawn_with_cloud=cloud;Arena3CompleteReference ref;
        const auto sounds=test_effects.size(),stops=test_effect_stops.size();int shield=0,dress=0;
        const int nominal=ends[quota-3],last=nominal+(grace ? 40 : 0);
        for(int tick=1;tick<=last;++tick) {
            auto &p=const_cast<PlayerState&>(player_get_state());p.x_position=(tick*31)%609;
            const int f=ref.frame+1;if(f%10==0) ++shield;if(f%15==0) ++dress;
            if(grace && tick==nominal) {s.health.invincible=true;s.health.invincibility_frame=0;}
            const auto random=irand_state();CPellets expected=Pellets;ref.tick(expected,difficulty,p.x_position);
            const auto spawn_rng=irand_state();
            if(tick<last) {expected.update(true);for(auto &l:ref.lasers) arena3_source_advance(l);}
            const auto end_rng=irand_state();irand_restore(random);boss.update();const auto actual_spawn=irand_state();
            assert(!std::memcmp(&spawn_rng,&actual_spawn,sizeof(spawn_rng)));
            boss.update_lasers();if(tick<last) Pellets.update(true);const auto actual_end=irand_state();
            assert(!std::memcmp(&end_rng,&actual_end,sizeof(end_rng)) && !std::memcmp(&expected,&Pellets,sizeof(expected)));
            for(int i=0;i<10;++i) arena3_assert_laser(s.lasers[i],ref.lasers[i]);
            for(int i=0;i<30;++i) {
                const auto &a=s.wavy_particles[i],&b=ref.particles[i];
                assert(a.x==b.x && a.y==b.y && a.age==b.age && a.alive==b.alive && a.visible==b.visible);
            }
            const bool end=tick==last;
            assert(s.checkpoint==end && s.phase==(end ? 6 : 5));
            assert(s.frame==(end ? 0 : ref.frame) && s.pattern==(end ? 0 : ref.pattern) && s.patterns_done==(end ? 0 : ref.done));
            assert(s.ray_x==ref.ray_x && s.ray_y==ref.ray_y && s.ray_visible==ref.ray_visible && s.ray_center_y==ref.center_y && s.shake==ref.shake);
            assert(s.shield_puts==shield && s.dress_puts==dress && s.health.hp==18 && Pellets.spawn_with_cloud==cloud);
            assert(test_effects.size()==sounds+ref.cues.size() && test_effect_stops.size()==stops);
            for(unsigned i=0;i<ref.cues.size();++i) assert(test_effects[sounds+i]==ref.cues[i]);
            if(grace && quota==6 && tick>=nominal && !end) {
                assert(s.pattern==10 && s.patterns_done==6 && s.frame==tick-nominal);
                assert(ref.volleys==76 && ref.cues.size()==81); // no invented wrap/repeated attacks
            }
        }
        if(quota==6) {
            assert(ref.volleys==76 && ref.volley==40 && ref.attempts==13);
            assert(std::count(ref.cues.begin(),ref.cues.end(),6)==17 && std::count(ref.cues.begin(),ref.cues.end(),7)==64);
        }
        assert(!s.health.invincible && !s.patterns_done && !s.pattern && !s.frame && s.arena==2);
        const auto frozen=boss;const auto random=irand_state();const auto pool=Pellets;
        boss.update(true);boss.update_lasers();const auto after=irand_state();
        assert(!std::memcmp(&frozen,&boss,sizeof(boss)) && !std::memcmp(&random,&after,sizeof(random)) && !std::memcmp(&pool,&Pellets,sizeof(pool)));
    }
    // Actual simultaneous fire/damage ordering on the repeated laser attack.
    {
        Pellets.init();SarielOpening boss;boss.reset(false,false,false,false,false,false,false,false,false,true);
        auto &s=const_cast<SarielOpeningState&>(boss.state());s.phase=5;s.arena=2;s.pattern=5;s.frame=49;s.patterns_done=5;s.patterns_until_next=6;
        const auto sounds=test_effects.size();boss.update(true);
        assert(s.health.hp==17 && s.lasers[0].alive && !s.checkpoint && s.pattern==5);
        assert(test_effects.size()==sounds+2 && test_effects[sounds]==SFX_ATTACK_6 && test_effects[sounds+1]==SFX_BOSS_DAMAGE);
    }
    for(int pattern:{4,5,10}) {
        Pellets.init();SarielOpening boss;boss.reset(false,false,false,false,false,false,false,false,false,true);
        auto &s=const_cast<SarielOpeningState&>(boss.state());s.phase=5;s.arena=2;s.pattern=pattern;s.patterns_done=pattern==4 ? 4 : pattern==5 ? 5 : 6;s.patterns_until_next=6;
        s.health.hp=1;boss.update(true);assert(s.phase==99 && s.checkpoint && !s.health.hp);
    }
    pellet_speed=saved_speed;Pellets.init();player_initialize();shots_initialize();orb_set_position(10000,10000);player_is_hit=false;
    std::puts("Sariel complete A3: all ranks/quotas3..6/cloud/grace through1453+40 updates, retained radial pool/lasers/wavy clocks/RNG, second50-frame shake and38-volley laser/rain including frame0, source5->10 empty grace dispatch, exact cues/damage/lethal ordering and frozen phase6 non-victory checkpoint passed");
}
