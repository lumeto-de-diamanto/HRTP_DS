void opening_laser_audit_oracle()
{
    const int speeds[]={68,72,76,80};int contacts=0,boundary_misses=0;
    player_initialize();shots_initialize();orb_set_position(10000,10000);
    // Reuse the independently source-transcribed laser iterator/advance already
    // used for A3, not production spawn/update/visit as the expected result.
    for(int difficulty=0;difficulty<4;++difficulty) for(int seed:{1273,31091}) for(bool protected_player:{false,true}) {
        rank=rank_t(difficulty);initialize_irand(seed);SarielOpening boss;boss.reset(true,true,true);
        ShootoutLaser reference[10]{};int xs[10]{},ys[10]{};
        const auto sounds=test_effects.size();const int score=stage_score;
        invincible=protected_player;
        for(int tick=1;tick<=300;++tick) {
            const auto before=irand_state();
            if(tick==50) for(int i=0;i<10;++i) {xs[i]=120+irand()%400;ys[i]=100+irand()%100;}
            if(tick>=59 && tick<=149 && tick%10==9) {
                const int slot=(tick-59)/10;
                arena3_source_spawn(reference[slot],xs[slot],ys[slot],irand()%640,speeds[difficulty],400,25,5);
            }
            const auto expected_rng=irand_state();irand_restore(before);
            if(tick<=200) boss.update(); // then let the final rays fully leave
            const auto after=irand_state();assert(!std::memcmp(&expected_rng,&after,sizeof(after)));
            int anchor=-1;
            for(auto &l:reference) {
                arena3_source_advance(l);
                arena3_source_laser_groups(l,[&](int x,int y,unsigned) {if(y>376 && anchor<0) anchor=x;});
            }
            // Exercise the source's strict/exclusive edges, not merely a
            // random walking player who might never touch an active ray.
            const int edges[]={24,23,4,3};
            auto &player=const_cast<PlayerState&>(player_get_state());
            player.x_position=anchor<0 ? tick*17%609 : std::max(0,std::min(608,anchor-edges[tick%4]));
            bool hit=false;
            for(const auto &l:reference) arena3_source_laser_groups(l,[&](int x,int y,unsigned) {
                hit|=!protected_player && y>376 && player.x_position+4<=x && player.x_position+24>x;
            });
            player_is_hit=false;boss.update_lasers();assert(player_is_hit==hit);
            contacts+=hit;boundary_misses+=!protected_player && anchor>=0 && !hit;
            for(int i=0;i<10;++i) arena3_assert_laser(boss.state().lasers[i],reference[i]);
            assert(boss.state().health.hp==18 && stage_score==score && !boss.state().checkpoint);
        }
        assert(test_effects.size()==sounds+10);
        for(const auto &l:reference) assert(!l.alive && l.width==5 && l.moveout_age==25 && l.speed==speeds[difficulty]/8);
    }
    assert(contacts>0 && boundary_misses>0);
    player_initialize();invincible=true;player_is_hit=false;shots_initialize();orb_set_position(10000,10000);
    std::fprintf(stderr,"Sariel opening laser audit:4 ranks/2 seeds/grace,10 random volleys at59..149 every10 updates,20 origin+10 target RNG draws, source68/72/76/80->8/9/9/10 speed/25-update growth/5-native-pixel width/Q8 moveout+clipping+omitted final flush, byte-group strict player edges (%d contacts/%d boundary misses), no HP/score changes; source difficulty preserved\n",contacts,boundary_misses);
}

void opening_laser_visibility_oracle()
{
    const auto blocks=test_heap_count,bytes=test_heap_bytes,objects=test_obj_count,used=test_obj_used;
    const auto random=irand_state();int fixtures=0;bool saw_warning=false,saw_ray=false;
    for(bool returned:{false,true}) {
        camera.snap_center();video_bomb_reset();SarielView view;assert(view.begin());
        SarielOpeningState s;s.phase=1;s.shield=s.dress=0;s.shield_puts=s.dress_puts=8;s.returned=returned;
        auto commit=[&]() {canvas_buffer_prepare();REG_VCOUNT=192;assert(view.present(0));};
        if(returned) { // Actual first-form cache reuse, not a flag-only replay.
            for(int arena:{1,2,3}) {s.arena=arena;s.phase=arena*2+1;canvas_begin_frame();assert(view.compose(s));commit();}
            s.arena=0;s.phase=1;
        }
        canvas_begin_frame();assert(view.compose(s));commit();
        const std::vector<u16> background(BG_BMP_RAM(4),BG_BMP_RAM(4)+65536),hud(BG_PALETTE+208,BG_PALETTE+256);
        const auto heaps=test_heap_attempts,objs=test_obj_attempts;const auto work=view.work();
        std::vector<u16> expected(256*192);
        for(int target:{0,320,639}) for(int cam:{0,32,64}) for(int mode=0;mode<4;++mode) {
            s.flash=mode&1;video_bomb_prepare(mode&2,(mode&2) ? 60 : -1,mode*40);
            camera.left=cam;s.circle=0;s.radius=48;s.spawner_x[0]=target==0 ? 120 : target==639 ? 519 : 320;s.spawner_y[0]=151;
            const u16 warning=0xffff;bool ray_phase=false;
            std::fill(expected.begin(),expected.end(),0);
            auto dot=[&](int x,int y,u16 ink) {
                const int px=half_floor(x)-cam,py=half_floor(y)-8;
                if(x>=0 && x<640 && y>=64 && y<400 && px>=0 && px<256 && py>=24 && py<192) {
                    expected[py*256+px]=ink;if(ray_phase) saw_ray=true;else saw_warning=true;
                }
            };
            int xs[256],ys[256];
            for(int a=0;a<256;++a) {xs[a]=s.spawner_x[0]+((48*Cos8(a))>>8);ys[a]=151+((48*Sin8(a))>>8);}
            for(int first=0,a=1;a<256;++a) if((xs[a]>>3)!=(xs[first]>>3) || ys[a]!=ys[first]) {
                if(xs[a]>=0 && xs[a]<640 && ys[first]>=0 && ys[first]<400) for(int n=first;n<a;++n) dot(xs[n],ys[n],warning);
                first=a;
            }
            s.lasers[0]={};arena3_source_spawn(s.lasers[0],s.spawner_x[0],151,target,80,400,25,5);
            for(int tick=0;tick<38;++tick) arena3_source_advance(s.lasers[0]);
            ray_phase=true;arena3_source_laser_groups(s.lasers[0],[&](int x,int y,unsigned mask) {
                for(int bit=0;bit<16;++bit) if(mask&(0x8000>>bit)) dot((x&~7)+bit,y,0xffff);
            });
            const auto frozen=s;canvas_begin_frame();canvas_playfield_clip(true);assert(view.compose(s));canvas_playfield_clip(false);commit();
            assert(std::equal(expected.begin(),expected.end(),g_canvas_target) && std::equal(expected.begin(),expected.end(),BG_BMP_RAM(CANVAS_BMP_BLOCK)));
            assert(std::equal(background.begin(),background.end(),BG_BMP_RAM(4)) && std::equal(hud.begin(),hud.end(),BG_PALETTE+208));
            assert(view.work().background_bytes==work.background_bytes && view.work().background_index_pixels==work.background_index_pixels && !view.work().background_stage_pixels);
            assert(test_heap_attempts==heaps && test_obj_attempts==objs && !std::memcmp(&frozen,&s,sizeof(s)));
            ++fixtures;video_bomb_reset();
        }
        view.end();assert(test_heap_count==blocks && test_heap_bytes==bytes && test_obj_count==objects && test_obj_used==used);
    }
    const auto after=irand_state();assert(!std::memcmp(&random,&after,sizeof(after)) && saw_warning && saw_ray && fixtures==72);
    camera.snap_center();
    std::fprintf(stderr,"Sariel opening laser visibility:%d initial/returned-A1 fixtures, steady white warnings+rays, identical source masks/width/clipping/layering at3 target angles/3 cameras/flash+bomb/HUD, static indexed scenery/no per-frame allocations or RNG passed\n",fixtures);
}
