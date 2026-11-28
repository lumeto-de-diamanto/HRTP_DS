struct Arena3RainReference {
    int frame=0,pattern=0,done=0,shake=0,first=0,ex=0,ey=0,vx=0,vy=0,ray_x=0,ray_y=0,volleys=0;
    bool ray_visible=false;
    SarielWavyParticle particles[30]{};
    ShootoutLaser lasers[10]{};
    std::vector<int> cues;
    void tick(CPellets &pool,int difficulty,int player_left) {
        ++frame;
        if(frame%7==0) for(auto &p:particles) if(!p.alive) {p={irand()%640,400,0,true,false};break;}
        if(frame%2==0) for(auto &p:particles) if(p.alive) {--p.y;++p.age;p.alive=p.age<100;p.visible=p.alive;}
        if(pattern==1) {
            if(frame==50) {shake=0;frame=0;}
            else if(frame%4==0) {shake=frame%8 ? -2 : 2;cues.push_back(7);}
        } else {
            if(frame==50 || frame==100 || frame==150 || frame==200) {
                const int slot=frame/50-1,xs[]={460,180,608,24},ys[]={120,120,164,164},speeds[]={60,64,68,72};
                int target=player_left;if(frame==50) first=target;else if(frame==100) target=639-first;
                ex=xs[slot];ey=ys[slot];const int a=iatan2(400-ey,target-ex);vx=(16*Cos8(a))>>8;vy=(16*Sin8(a))>>8;
                arena3_source_spawn(lasers[slot],ex,ey,target,speeds[difficulty]);cues.push_back(6);
            } else if(frame>50 && frame<250) {
                ray_x=ex;ray_y=ey;ray_visible=ex>=0 && ex<640 && ey>=0 && ey<400;ex+=vx;ey+=vy;
            }
            if(frame>300) frame=0;
            if(pattern==2 && frame%8==0) {
                const int left=irand()%640;
                pool.add_group(left,64,difficulty==3 ? PG_1_RANDOM_WIDE : PG_1,44);++volleys;
            }
        }
        if(!frame) {++pattern;++done;}
    }
};

void arena3_rain_controller_oracle()
{
    player_initialize();shots_initialize();invincible=true;player_is_hit=false;orb_set_position(10000,10000);
    const int speed=pellet_speed;
    for(int difficulty=0;difficulty<4;++difficulty) for(int quota=3;quota<=6;++quota) for(bool cloud:{false,true}) for(bool grace:{false,true}) {
        rank=rank_t(difficulty);pellet_speed=quota%2 ? -15 : 20;initialize_irand(81000+difficulty*31+quota);
        SarielOpening boss;boss.reset(false,false,false,false,false,false,false,true);
        auto &s=const_cast<SarielOpeningState&>(boss.state());s.phase=5;s.arena=2;s.patterns_until_next=quota;s.hp_displayed=18;
        Pellets.init();Pellets.spawn_with_cloud=cloud;Arena3RainReference ref;const auto sounds=test_effects.size();int shield_puts=0,dress_puts=0;
        for(int tick=1;tick<=652;++tick) {
            auto &p=const_cast<PlayerState&>(player_get_state());p.x_position=(tick*17)%609;p.y_position=player_top;
            const int f=ref.frame+1;if(f%10==0) ++shield_puts;if(f%15==0) ++dress_puts;
            if(grace && tick==652) {s.health.invincible=true;s.health.invincibility_frame=0;}
            const auto random=irand_state();CPellets expected=Pellets;ref.tick(expected,difficulty,p.x_position);const auto expected_spawn_rng=irand_state();
            const bool end=tick==652;
            if(!end) {expected.update(true);for(auto &l:ref.lasers) arena3_source_advance(l);}
            const auto expected_rng=irand_state();irand_restore(random);boss.update();const auto actual_spawn_rng=irand_state();
            assert(!std::memcmp(&expected_spawn_rng,&actual_spawn_rng,sizeof(expected_spawn_rng)));
            boss.update_lasers();if(!end) Pellets.update(true);const auto actual_rng=irand_state();
            assert(!std::memcmp(&expected_rng,&actual_rng,sizeof(actual_rng)) && !std::memcmp(&expected,&Pellets,sizeof(expected)));
            for(int i=0;i<10;++i) arena3_assert_laser(s.lasers[i],ref.lasers[i]);
            for(int i=0;i<30;++i) {
                const auto &a=s.wavy_particles[i],&b=ref.particles[i];assert(a.x==b.x && a.y==b.y && a.age==b.age && a.alive==b.alive && a.visible==b.visible);
            }
            const bool transition=end && quota==3 && !grace;
            assert(s.checkpoint==end && s.phase==(transition ? 6 : 5));
            assert(s.frame==ref.frame && s.pattern==(transition ? 0 : ref.pattern) && s.patterns_done==(transition ? 0 : ref.done));
            assert(s.shake==ref.shake && s.ray_visible==ref.ray_visible && s.ray_x==ref.ray_x && s.ray_y==ref.ray_y);
            assert(s.shield_puts==shield_puts && s.dress_puts==dress_puts && s.health.hp==18);
            assert(test_effects.size()==sounds+ref.cues.size());
            for(unsigned i=0;i<ref.cues.size();++i) assert(test_effects[sounds+i]==ref.cues[i]);
            if(tick==301) assert(s.pattern==1 && !s.frame && !s.checkpoint);
            if(tick==351) assert(s.pattern==2 && !s.frame && !s.shake && !s.checkpoint);
        }
        assert(ref.volleys==38 && std::count(ref.cues.begin(),ref.cues.end(),7)==12 && std::count(ref.cues.begin(),ref.cues.end(),6)==8);
        const auto frozen=boss;boss.update(true);boss.update_lasers();assert(!std::memcmp(&frozen,&boss,sizeof(boss)));
    }
    // The frame0 boundary draw happens even with a saturated pool; Lunatic's
    // angle draw occurs only when add_group finds a usable slot.
    for(int difficulty=0;difficulty<4;++difficulty) for(int full=0;full<3;++full) for(bool cloud:{false,true}) {
        rank=rank_t(difficulty);pellet_speed=20;Pellets.init();Pellets.spawn_with_cloud=cloud;
        for(auto &p:Pellets.p) {p.moving=full==1;p.cloud_frame=full==2 ? 1 : 0;p.sling_direction=2;}
        SarielOpening boss;boss.reset(true,true,true,true,true,true,true,true);auto &s=const_cast<SarielOpeningState&>(boss.state());
        s.phase=5;s.arena=2;s.pattern=2;s.frame=300;s.patterns_until_next=6;
        for(auto &p:s.wavy_particles) p={0,400,0,true,false};
        const auto random=irand_state();const int x=irand()%640,a=(difficulty==3 && !full) ? (irand()&63)+32 : 64;
        const auto expected_rng=irand_state();irand_restore(random);boss.update();const auto actual_rng=irand_state();
        assert(!std::memcmp(&expected_rng,&actual_rng,sizeof(expected_rng)) && s.checkpoint && s.pattern==3 && !s.frame);
        if(!full) {
            const auto &p=Pellets.p[0];const int rank_base[]={0,6,12,18},base=44+rank_base[difficulty],velocity=base+(20*base)/40;
            assert(p.cur_left.v==x*16 && p.cur_top.v==64*16 && p.speed.v==velocity && p.sling_direction==2);
            assert(p.moving==!cloud && p.cloud_frame==(cloud ? 1 : 0) && p.motion_type==PM_REGULAR);
            assert(p.from_group==(difficulty==3 ? PG_1_RANDOM_WIDE : PG_1));
            assert(p.velocity.x.v==((velocity*Cos8(a))>>8) && p.velocity.y.v==((velocity*Sin8(a))>>8));
        } else for(const auto &p:Pellets.p) assert(p.from_group==PG_NONE);
    }
    for(int expiry:{4,8,12,40}) {
        SarielOpening boss;boss.reset(true,true,true,true,true,true,true,true);auto &s=const_cast<SarielOpeningState&>(boss.state());
        s.phase=5;s.arena=2;s.pattern=1;s.patterns_done=1;s.patterns_until_next=1;s.health.invincible=true;s.health.invincibility_frame=41-expiry;
        int shake=0;
        for(int f=1;f<=expiry;++f) {if(f%4==0) shake=f%8 ? -2 : 2;boss.update();assert(s.shake==shake && s.checkpoint==(f==expiry) && s.phase==(f==expiry ? 6 : 5));}
    }
    for(int pattern=0;pattern<=2;++pattern) {
        SarielOpening boss;boss.reset(true,true,true,true,true,true,true,true);auto &s=const_cast<SarielOpeningState&>(boss.state());
        s.phase=5;s.arena=2;s.pattern=pattern;s.health.hp=1;s.patterns_until_next=6;boss.update(true);assert(s.phase==99 && s.checkpoint && !s.health.hp);
    }
    pellet_speed=speed;Pellets.init();player_initialize();orb_set_position(10000,10000);player_is_hit=false;
    std::puts("Sariel A3 continuation: four ranks/quotas3..6/cloud inheritance/grace,652 active updates,12 shake cues/38 rain volleys including frame0, source-ordered live-pool RNG/trajectories/lasers/wavy clocks, speed extrema/full-pool/retained slots, mid-shake grace and lethal/next-pattern non-victory boundaries passed");
}

void arena3_shake_render_oracle()
{
    video_bomb_reset();camera.snap_center();
    const auto player=test_objs[0],arrow=test_objs[OAM_SLOT_ORB_ARROW],hud=test_objs[OAM_SLOT_HUD_LIVES];
    const int text_y=test_bgs[0].y;const auto sub_master=REG_MASTER_BRIGHT_SUB;
    SarielView view;assert(view.begin());SarielOpeningState s;s.phase=5;s.arena=2;s.pattern=1;s.frame=4;
    s.shield=s.dress=0;s.shield_puts=s.dress_puts=8;
    canvas_begin_frame();assert(view.compose(s));canvas_buffer_prepare();REG_VCOUNT=192;assert(view.present());
    const std::vector<u16> bitmap(BG_BMP_RAM(4),BG_BMP_RAM(4)+65536);const auto work=view.work();
    for(int shake:{-2,0,2}) for(bool bomb:{false,true}) for(bool miss:{false,true}) {
        s.shake=shake;video_bomb_prepare(bomb,bomb ? 64 : -1,100);
        canvas_begin_frame();assert(view.compose(s));canvas_buffer_prepare();
        // Main normally republishes actor shadows before every presentation.
        oamSetXY(&oamMain,0,80,100);oamSetXY(&oamMain,OAM_SLOT_ORB_ARROW,20,30);oamSetXY(&oamMain,OAM_SLOT_HUD_LIVES,10,20);
        REG_VCOUNT=192;assert(view.present(miss ? 4 : -1));
        const int expected=miss ? 4 : shake+video_bomb_shake();
        for(int id:{g_bg_id_background,g_bg_id_canvas,g_bg_id_tiles}) assert(test_bgs[id].y==-expected);
        assert(test_objs[0].y==100+expected && test_objs[0].x==80);
        assert(test_objs[OAM_SLOT_ORB_ARROW].y==30 && test_objs[OAM_SLOT_HUD_LIVES].y==20 && test_bgs[0].y==text_y);
        assert(REG_MASTER_BRIGHT_SUB==sub_master && s.shake==shake);
        assert(view.work().background_bytes==work.background_bytes && view.work().background_index_pixels==work.background_index_pixels);
        assert(std::equal(bitmap.begin(),bitmap.end(),BG_BMP_RAM(4)));video_bomb_reset();
    }
    auto bad=s;bad.shake=3;assert(!view.compose(bad));view.end();
    test_objs[0]=player;test_objs[OAM_SLOT_ORB_ARROW]=arrow;test_objs[OAM_SLOT_HUD_LIVES]=hud;
    std::puts("Sariel source shake: signed2px held scroll, gameplay actors/BG1/BG2/BG3 alignment, additive bomb shake/explicit miss override, stable HUD/arrows/subscreen and byte-identical indexed bitmap passed");
}
