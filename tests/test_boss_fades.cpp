// Real SinGyoku/Mima renderers: native light, timing, ownership and handoffs.
// Snapshot comparisons below only check that a fade does not mutate palettes;
// they are this run's live state, not artwork references or approval colors.
static void singyoku_fades()
{
    start_new_game();
    const auto heap=test_heap_bytes,blocks=test_heap_count,objects=test_obj_count;
    stage_load(0,4);
    const auto random=irand_state();
    const auto game_frame=frame,speed_frame=pellet_speed_frame;
    u16 stable[16];std::copy(BG_PALETTE,BG_PALETTE+16,stable);
    for(int tick=0;tick<200;++tick) {
        gameplay_tick(0,0);
        for(int i=0;i<16;++i) if(i!=5 && i!=9 && i!=15) assert(BG_PALETTE[i]==stable[i]);
        assert(!REG_MASTER_BRIGHT && frame==game_frame && pellet_speed_frame==speed_frame);
    }
    assert(singyoku_state().phase==SG_SPHERE && singyoku_state().entity.orb_active);
    const auto after=irand_state();assert(!std::memcmp(&random,&after,sizeof(random)));
    for(bool jigoku:{false,true}) {
        stage_load(0,4);
        auto &s=const_cast<SinGyokuState&>(singyoku_state());s.phase=SG_DEFEATED;s.health.hp=0;
        boss_render_frame();oamUpdate(&oamMain);
        const auto rng=irand_state();
        const auto clock=frame,speed=pellet_speed_frame;
        const auto attempts=test_heap_attempts,obj_attempts=test_obj_attempts,effects=test_effects.size();
        const u16 control=REG_BLDCNT,alpha=REG_BLDALPHA,amount=video_fade();
        const u16 window_in=REG_WININ,window_out=REG_WINOUT,sub_master=REG_MASTER_BRIGHT_SUB;
        static u16 bg[256],obj[256];
        std::copy(BG_PALETTE,BG_PALETTE+256,bg);std::copy(SPRITE_PALETTE,SPRITE_PALETTE+256,obj);
        static unsigned ticks,lines,last;
        static bool partial,white,select_jigoku;
        ticks=0;last=0;partial=white=false;select_jigoku=jigoku;
        const int center=s.entity.top+48,first=PLAYFIELD_TOP-UPPER_HUD_H*2;
        lines=std::max(center-first,PLAYFIELD_BOTTOM-1-center)+1;
        test_vblank_hook=[]() {
            test_keys_down=test_keys_held=0;++ticks;assert(ticks<lines+300);
            if(ticks<=lines+240) {
                assert(std::equal(std::begin(bg),std::end(bg),BG_PALETTE));
                assert(std::equal(std::begin(obj),std::end(obj),SPRITE_PALETTE));
                const unsigned light=REG_MASTER_BRIGHT&31;
                assert((!light || (REG_MASTER_BRIGHT>>14)==1) && light<=16);
                if(ticks<=lines) assert(light>=last);else assert(light<=last);
                last=light;partial|=light>0 && light<16;white|=light==16;
            } else {
                assert(!REG_MASTER_BRIGHT && video_fade()==10);
                assert(!(REG_BLDCNT&BLEND_SRC_BG2)); // route ink remains bright
                // Hold the old shot past the50-frame grace; only release and
                // a later fresh press may confirm. Route navigation stays silent.
                if(ticks<=lines+291) test_keys_held=KEY_A;
                if(ticks==lines+293 && select_jigoku) test_keys_down=KEY_DOWN;
                if(ticks==lines+295) test_keys_down=test_keys_held=KEY_A;
            }
        };
        assert(boss_defeat_and_select_route()==(jigoku ? ROUTE_JIGOKU : ROUTE_MAKAI));
        test_vblank_hook=nullptr;test_keys_down=test_keys_held=0;
        assert(ticks==lines+295 && partial && white && !last);
        assert(REG_BLDCNT==control && REG_BLDALPHA==alpha && video_fade()==amount);
        assert(REG_WININ==window_in && REG_WINOUT==window_out && REG_MASTER_BRIGHT_SUB==sub_master);
        assert(frame==clock && pellet_speed_frame==speed);
        assert(test_heap_attempts==attempts && test_obj_attempts==obj_attempts);
        assert(test_effects.size()==effects+1 && test_effects.back()==SFX_ROUTE_CONFIRM);
        const auto rng_after=irand_state();assert(!std::memcmp(&rng,&rng_after,sizeof(rng)));
    }
    start_new_game();
    assert(test_heap_bytes==heap && test_heap_count==blocks && test_obj_count==objects);
    std::puts("SinGyoku: selective200-frame entrance, native white-out/fade-back without palette mutation, original holds, both routes/fresh-input gating, frozen clocks/RNG and flat ownership passed");
}

static void mima_fades()
{
    start_new_game();
    const auto heap=test_heap_bytes,blocks=test_heap_count,objects=test_obj_count;
    const int centers[]={0,200,399};
    for(unsigned scenario=0;scenario<3;++scenario) {
        stage_load(2,4);
        MimaPhase1State s=mima.state();s.phase=3;s.checkpoint=true;s.health.hp=0;
        s.darkness=scenario*8;s.flash=scenario!=0;s.flash_darkness=scenario==1 ? 8 : 0;
        orb_set_position(320,centers[scenario]-ORB_H/2);
        const auto clock=frame,speed=pellet_speed_frame;
        const auto score=stage_score,players=lives,bombs=rem_bombs;
        const auto rng=irand_state();
        const auto attempts=test_heap_attempts,obj_attempts=test_obj_attempts;
        const u16 control=REG_BLDCNT,alpha=REG_BLDALPHA,amount=video_fade();
        const u16 window_in=REG_WININ,window_out=REG_WINOUT,sub_master=REG_MASTER_BRIGHT_SUB;
        REG_MASTER_BRIGHT=(1<<14)|2; // caller state must also survive early errors
        auto bad=s;bad.darkness=1;assert(!mima_view.defeat(bad));
        bad=s;bad.image=47;assert(!mima_view.defeat(bad));
        assert(REG_MASTER_BRIGHT==((1<<14)|2) && REG_WININ==window_in && REG_WINOUT==window_out);
        static unsigned ticks;
        static bool partial,white,returned;
        ticks=0;partial=white=returned=false;
        title_track_calls.clear();title_track_trace=true;
        const auto fades=music_fade_calls;
        test_vblank_hook=[]() {
            assert(++ticks<300);
            if(ticks==1) return; // observes the caller before the first commit
            const unsigned light=REG_MASTER_BRIGHT&31;
            assert(light<=16 && (!light || (REG_MASTER_BRIGHT>>14)==1));
            partial|=light>0 && light<16;white|=light==16;
            returned|=white && light==0;
            assert(test_objs[BOSS_OAM_SLOT].hidden && test_objs[BOSS_OAM_SLOT+1].hidden);
            assert(test_objs[OAM_SLOT_BOSS_ARROW].hidden);
        };
        assert(mima_view.defeat(s));test_vblank_hook=nullptr;title_track_trace=false;
        const int center=centers[scenario],lines=std::max(center,399-center)/2+1;
        assert(ticks==unsigned(lines+79) && partial && white && returned);
        assert(music_fade_calls==fades+1 && title_track_calls.empty());
        assert(REG_MASTER_BRIGHT==((1<<14)|2) && REG_MASTER_BRIGHT_SUB==sub_master);
        assert(REG_BLDCNT==control && REG_BLDALPHA==alpha && video_fade()==amount);
        assert(REG_WININ==window_in && REG_WINOUT==window_out);
        assert(frame==clock && pellet_speed_frame==speed && stage_score==score && lives==players && rem_bombs==bombs);
        assert(test_heap_attempts==attempts && test_obj_attempts==obj_attempts);
        const auto rng_after=irand_state();assert(!std::memcmp(&rng,&rng_after,sizeof(rng)));
        for(int slot=1;slot<48;++slot) assert(test_objs[slot].hidden);
        assert(!mima_view.defeat(s));mima_view.end();mima_view.end();
        REG_MASTER_BRIGHT=0;start_new_game();
        assert(test_heap_bytes==heap && test_heap_count==blocks && test_obj_count==objects);
    }
    // The normal final-hit controller must release the movie's light/buffer
    // before capturing round results, then reveal the next route stage normally.
    for(int scene:{0,2}) {
        stage_load(scene,4);
        if(scene==0) {
            auto &s=const_cast<SinGyokuState&>(singyoku_state());s.phase=SG_DEFEATED;s.health.hp=0;
        } else {
            auto &s=const_cast<MimaPhase1State&>(mima.state());s.phase=3;s.checkpoint=true;s.health.hp=0;
        }
        static unsigned ticks;static bool captured;
        ticks=0;captured=false;
        test_capture_source=[](int,int)->u16 {assert(!REG_MASTER_BRIGHT);captured=true;return 0x8000;};
        test_vblank_hook=[](){assert(++ticks<2000);test_keys_down=test_keys_held=ticks%4==0 ? KEY_A : 0;};
        gameplay_tick(0,0);test_vblank_hook=nullptr;test_capture_source=nullptr;
        test_keys_down=test_keys_held=0;
        assert(captured && current_scene==(scene==0 ? 1 : 4) && current_stage==0);
        assert(!REG_MASTER_BRIGHT && !REG_MASTER_BRIGHT_SUB && !g_canvas_target);
        start_new_game();
        assert(test_heap_bytes==heap && test_heap_count==blocks && test_obj_count==objects);
    }
    std::puts("Mima: native white-out/fade-back across orb heights/dark-hit states, original line/hold timing, single music fade/no restart, safe errors, frozen gameplay/RNG, restored light/ownership and both bosses' real results/next-stage handoffs passed");
}
