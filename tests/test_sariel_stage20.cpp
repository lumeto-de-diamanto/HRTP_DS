// Included after the real main.cpp statics: normal Stage19->20 handoff, not a
// parallel practice loop, with all gameplay frozen during the blocking intro.
namespace {int sariel_intro_seen,sariel_intro_start;unsigned sariel_intro_frame;size_t sariel_intro_objects;}
namespace {u16 sariel_intro_strip[256*UPPER_HUD_H];int sariel_intro_hud_commits;}
namespace {unsigned sariel_change_frame,sariel_change_timer;int sariel_change_lives,sariel_change_bombs,sariel_change_holds;}
static void sariel_form2_hud_check(int displayed)
{
    assert(displayed>=0 && displayed<=9);
    for(int block=0;block<OAM_HUD_HP_COUNT;++block) {
        const auto &obj=test_objs[OAM_SLOT_HUD_HP+block];
        assert(obj.hidden==(block*8>=displayed));
        const auto *gfx=static_cast<const u16*>(obj.gfx);
        for(int y=0;y<32;++y) for(int x=0;x<64;++x) {
            const int point=block*8+x/8;
            const int word=((y/8)*8+x/8)*16+(y%8)*2+(x%8)/4;
            const int expected=point<displayed && y<15 && x%8<7 ? (point<3 ? 1 : 2) : 0;
            assert(int((gfx[word]>>((x%4)*4))&15)==expected);
        }
    }
}
static void sariel_checkpoint_text_check(int row,const char *text,int column=2)
{
    for(int x=0;text[x];++x) for(int half=0;half<2;++half) {
        const unsigned tile=1+(unsigned(text[x])-32)*2+half;
        assert(BG_MAP_RAM(30)[(row*2+half)*32+x+column]==(tile|TILE_PALETTE(TEXT_PAL_WHITE)));
    }
}
static void sariel_checkpoint_diagnostics_oracle()
{
    const auto random=irand_state();const auto heaps=test_heap_attempts,objects=test_obj_attempts;
    const std::vector<u16> background(BG_BMP_RAM(4),BG_BMP_RAM(4)+65536);
    SarielOpening boss;
    boss.start_form2(true);assert(boss.form2_review_limit()==2);
    boss.start_form2(true,true);assert(boss.form2_review_limit()==3);
    boss.start_form2(true,false,true);assert(boss.form2_review_limit()==4);
    boss.start_form2(true,false,false,true);assert(boss.form2_review_limit()==5);
    boss.start_form2(true,false,false,false,true);assert(boss.form2_review_limit()==6);
    boss.start_form2(true,false,false,false,false,true);assert(boss.form2_review_limit()==7);
    boss.start_form2(true,false,false,false,false,false,true);assert(boss.form2_review_limit()==8);
    boss.start_form2(true,false,false,false,false,false,false,true);assert(boss.form2_review_limit()==4 && !boss.state().form2_loops);
    boss.start_form2(true,false,false,false,false,false,false,false,true);assert(boss.form2_review_limit()==-1 && !boss.state().form2_loops);
    SarielOpeningState s;s.phase=100;s.checkpoint=true;s.health.reset(9);
    const char *labels[]={"SECOND FORM RAIN CHECKPOINT","DOUBLE SPRAY CHECKPOINT","LEAF ATTACK CHECKPOINT",
        "SPARSE LEAF CHECKPOINT","LEAF + SPRAY CHECKPOINT","LEAF + RAIN CHECKPOINT","LEAF + DOUBLE SPRAY CHECKPOINT"};
    for(int pattern=2;pattern<=8;++pattern) {
        s.pattern=pattern;text_layer_clear();const auto frozen=s;
        // Always pass newest cap8: caption MUST still describe the actual stop.
        sariel_checkpoint_text(s,8);assert(!std::memcmp(&frozen,&s,sizeof(s)));
        assert(!std::strcmp(sariel_checkpoint_label(s),labels[pattern-2]));
        sariel_checkpoint_text_check(5,labels[pattern-2]);
        char line[48];snprintf(line,sizeof(line),"PHASE 100 PATTERN %d",pattern);
        sariel_checkpoint_text_check(7,line);sariel_checkpoint_text_check(8,"LIMIT 8 HP 9 FRAME 0");
        sariel_checkpoint_text_check(9,"LOOPS 0");
    }
    s.pattern=4;s.form2_loops=1;text_layer_clear();sariel_checkpoint_text(s,4);
    sariel_checkpoint_text_check(5,"SECOND FORM LOOP CHECKPOINT");
    sariel_checkpoint_text_check(7,"PHASE 100 PATTERN 4");sariel_checkpoint_text_check(8,"LIMIT 4 HP 9 FRAME 0");
    sariel_checkpoint_text_check(9,"LOOPS 1");
    s.phase=101;s.health.hp=0;text_layer_clear();sariel_checkpoint_text(s,4);
    sariel_checkpoint_text_check(5,"SECOND FORM DEFEAT CHECKPOINT");
    sariel_checkpoint_text_check(7,"PHASE 101 PATTERN 4");sariel_checkpoint_text_check(8,"LIMIT 4 HP 0 FRAME 0");
    sariel_checkpoint_text_check(9,"LOOPS 1");
    s.form2_loops=3;text_layer_clear();sariel_checkpoint_text(s,-1);
    sariel_checkpoint_text_check(5,"SECOND FORM DEFEAT CHECKPOINT");
    sariel_checkpoint_text_check(8,"LIMIT NONE HP 0 FRAME 0");sariel_checkpoint_text_check(9,"LOOPS 3");
    const auto after=irand_state();assert(!std::memcmp(&random,&after,sizeof(after)));
    assert(test_heap_attempts==heaps && test_obj_attempts==objects && std::equal(background.begin(),background.end(),BG_BMP_RAM(4)));
    text_layer_clear();std::puts("Sariel checkpoint diagnostics: actual pattern2..8 + loop-return4 labels independent of cap, phase/pattern/limit/HP/frame/LOOPS glyphs+0HP defeat distinction, no simulation/RNG/background/heap/OBJ work passed");
}
void test_sariel_stage20()
{
    test_vblank_hook=nullptr;test_keys_down=test_keys_held=0;
    stage_load(5,3);
    sariel_checkpoint_diagnostics_oracle();
    const auto heap_before=test_heap_bytes,blocks_before=test_heap_count,limit_before=test_heap_limit;
    // ARM9 linker heap is about3.06MB. Host music is stubbed, so explicitly
    // reserve the real SFX bank, largest scene song and64KiB runtime headroom.
    test_heap_limit=heap_before+3060000;
    void *resident_audio[]={test_heap_reserve(718148),test_heap_reserve(790640),test_heap_reserve(65536)};
    for(auto p:resident_audio) assert(p);
    const auto blocks=test_heap_count,bytes=test_heap_bytes,objects=test_obj_attempts,count=test_obj_count,used=test_obj_used;
    stage_score=32100;lives=6;rem_bombs=4;const int starts=test_sariel_music_starts;
    sariel_intro_frame=frame;sariel_intro_seen=0;sariel_intro_objects=objects+1;sariel_intro_start=starts;
    sariel_intro_hud_commits=0;
    test_oam_update_hook=[]() {
        if(sariel_intro_seen<761) return;
        if((REG_WININ&0x0404)==0x0404) return; // opaque intro still owns both HUD windows
        // Restoring normal windows excludes BG2. The first complete combat
        // background, not a hidden/stale regular scene, must already be there.
        assert(sariel_view.work().background_bytes>0 && test_bgs[3].visible);
        assert(test_bgs[3].type==BgType_Bmp8 && REG_WININ==0x1919);
        assert(REG_VCOUNT>=192 && REG_VCOUNT<263);
        assert(bgGetPriority(0)==0 && test_objs[OAM_SLOT_HUD_LIVES].priority==0);
        ++sariel_intro_hud_commits;
    };
    test_vblank_hook=[]() {
        if(current_scene!=5 || current_stage!=4 || test_sariel_music_starts==sariel_intro_start) return;
        ++sariel_intro_seen;assert(sariel_intro_seen<800 && stage_score==32100 && lives==6 && rem_bombs==4 && frame==sariel_intro_frame);
        assert(stage_timer==6000 && sariel.state().frame==0 && sariel.state().health.hp==18 && !sariel.state().hp_displayed);
        assert(test_obj_attempts==sariel_intro_objects);
        if(sariel_intro_seen==761) {
            std::copy(BG_BMP_RAM(CANVAS_BMP_BLOCK),BG_BMP_RAM(CANVAS_BMP_BLOCK)+256*UPPER_HUD_H,sariel_intro_strip);
            REG_VCOUNT=260; // last intro hold returns late; preparation can cross visible scanout
        } else if(sariel_intro_seen>=762) {
            assert((REG_WININ&0x0404)==0x0404 && bgGetPriority(0)==1);
            assert(!test_bgs[3].visible && !sariel_intro_hud_commits);
            assert(std::equal(std::begin(sariel_intro_strip),std::end(sariel_intro_strip),BG_BMP_RAM(CANVAS_BMP_BLOCK)));
            if(sariel_intro_seen==762) REG_VCOUNT=205; // reject one late combat commit without exposing the strip
        }
    };
    // Enter through the same load called after Stage19's clear; source entrance
    // tests separately cover normal stage bonus credit before this handoff.
    initialize_irand(2);while(true) {const auto state=irand_state();if(irand()%6+1==3) {irand_restore(state);break;}}
    video_stage_fade_out();stage_load(5,4,false,true);test_vblank_hook=nullptr;test_oam_update_hook=nullptr;
    assert(sariel_intro_seen==763 && sariel_intro_hud_commits==1 && REG_WININ==0x1919);
    assert(test_sariel_music_starts==starts+1 && stage_score==32100 && !wait_for_shot);
    assert(test_bgs[3].type==BgType_Bmp8 && test_bgs[3].size==BgSize_B8_512x256 && test_bgs[3].wrap && stage_has_sariel(current_scene,current_stage));
    const auto allocations=test_heap_attempts;
    assert(test_obj_count==count+1 && test_obj_used==used+1024);
    {
        const auto frozen=sariel;const auto old_frame=frame,timer=stage_timer;
        const std::vector<u16> pixels(BG_BMP_RAM(4),BG_BMP_RAM(4)+65536);
        music_pause();test_vblank_hook=[](){check_pause_dimming();test_keys_down=KEY_B;};
        assert(!pause_menu_run());music_resume();test_vblank_hook=nullptr;test_keys_down=0;
        assert(!std::memcmp(&frozen,&sariel,sizeof(sariel)) && old_frame==frame && timer==stage_timer);
        assert(std::equal(pixels.begin(),pixels.end(),BG_BMP_RAM(4)) && test_bgs[3].x==camera.left);
    }
    const auto initial=frame;
    assert(sariel.state().patterns_until_next==3);
    for(int f=1;f<=1030;++f) {
        invincible=true;orb_set_position(10000,10000);Pellets.init();shots_initialize();
        int pellet_y=0,pellet_vy=0;
        if(f==970) {Pellets.add_single(100,100,64,TO_SP(2));pellet_y=Pellets.p[0].cur_top.v;pellet_vy=Pellets.p[0].velocity.y.v;}
        gameplay_tick(0,0);
        if(f==970) assert(Pellets.p[0].moving && Pellets.p[0].cur_top.v==pellet_y+pellet_vy);
        assert(!sariel.state().checkpoint && test_sariel_music_starts==starts+1);
        if(f==921) assert(sariel.state().phase==2 && !sariel.state().frame && !sariel.state().arena);
        if(f==60 || f==401 || f==760 || f==985) {
            const auto frozen=sariel;const auto timer=stage_timer,old_frame=frame;
            player_death_animate(false);
            assert(!std::memcmp(&frozen,&sariel,sizeof(sariel)) && timer==stage_timer && old_frame==frame);
        }
        if(f==401 || f==760 || f==985) {
            const auto frozen=sariel;const auto timer=stage_timer,old_frame=frame;
            const auto work=sariel_view.work();
            music_pause();test_vblank_hook=[](){check_pause_dimming();test_keys_down=KEY_B;};
            assert(!pause_menu_run());music_resume();test_vblank_hook=nullptr;test_keys_down=0;
            assert(!std::memcmp(&frozen,&sariel,sizeof(sariel)) && timer==stage_timer && old_frame==frame);
            assert(sariel_view.work().background_bytes==work.background_bytes && sariel_view.work().sprite_bytes==work.sprite_bytes);
            assert(sariel_view.work().gust_writes==work.gust_writes);
            assert(sariel_view.work().wind_tile_bytes==work.wind_tile_bytes && sariel_view.work().wind_map_bytes==work.wind_map_bytes);
            if(f==985) assert(test_bgs[g_bg_id_tiles].x==-(sariel.state().gust_serial-1)*8 && !test_bgs[g_bg_id_tiles].y);
            if(f==985) assert(bgGetPriority(g_bg_id_tiles)==3 && bgGetPriority(g_bg_id_background)==2);
        }
    }
    assert(frame==initial+1030 && sariel.state().phase==3 && !sariel.state().frame && sariel.state().arena==1 && sariel.state().pattern==0);
    const int quota=sariel.state().patterns_until_next;
    int arena_ticks=0;
    for(int pattern=0;pattern<quota;++pattern) for(int tick=1;tick<=(pattern%2 ? 299 : 480);++tick) {
        ++arena_ticks;
        invincible=true;orb_set_position(10000,10000);shots_initialize();gameplay_tick(0,0);
        assert(!sariel.state().checkpoint);
        if(tick==190 || tick==225 || (pattern%2 && tick==166)) {
            const auto frozen=sariel;const auto timer=stage_timer,old_frame=frame;
            player_death_animate(false);
            assert(!std::memcmp(&frozen,&sariel,sizeof(sariel)) && timer==stage_timer && old_frame==frame);
            music_pause();test_vblank_hook=[](){check_pause_dimming();test_keys_down=KEY_B;};
            assert(!pause_menu_run());music_resume();test_vblank_hook=nullptr;test_keys_down=0;
            assert(!std::memcmp(&frozen,&sariel,sizeof(sariel)) && timer==stage_timer && old_frame==frame);
        }
    }
    assert(frame==initial+1030+arena_ticks && sariel.state().phase==4 && !sariel.state().frame && !sariel.state().pattern);
    assert(!sariel.state().gust_serial && sariel.state().gust_column==-1);
    const auto health=sariel.state().health;
    const auto preload=sariel_view.work().arena3_preload_bytes;assert(preload>0 && preload<=256000);
    for(int tick=1;tick<=109;++tick) {
        invincible=true;orb_set_position(10000,10000);shots_initialize();gameplay_tick(0,0);
        assert(!sariel.state().checkpoint && !std::memcmp(&health,&sariel.state().health,sizeof(health)));
        assert(sariel_view.work().arena3_preload_bytes==preload);
        if(tick==60) {
            const auto frozen=sariel;const auto timer=stage_timer,old_frame=frame;const auto work=sariel_view.work();
            player_death_animate(false);
            music_pause();test_vblank_hook=[](){check_pause_dimming();test_keys_down=KEY_B;};
            assert(!pause_menu_run());music_resume();test_vblank_hook=nullptr;test_keys_down=0;
            assert(!std::memcmp(&frozen,&sariel,sizeof(sariel)) && timer==stage_timer && old_frame==frame);
            assert(sariel_view.work().wind_tile_bytes==work.wind_tile_bytes && sariel_view.work().wind_map_bytes==work.wind_map_bytes);
            assert(sariel_view.work().arena3_decode_quads==work.arena3_decode_quads && sariel_view.work().arena3_preload_bytes==work.arena3_preload_bytes);
            assert(test_bgs[g_bg_id_tiles].x==-(sariel.state().gust_serial-1)*8);
        }
    }
    assert(frame==initial+1030+arena_ticks+109 && sariel.state().phase==5 && sariel.state().arena==2 && !sariel.state().frame && !sariel.state().pattern);
    assert(sariel_view.work().arena3_decode_quads==61440);
    const int arena3_ends[]={652,1102,1152,1453};
    const int arena4_ends[]={451,1052,1352,1503,2104};
    const int arena3_active=arena3_ends[sariel.state().patterns_until_next-3];int arena3_ticks=arena3_active+109+451+109;
    const auto fourth_preload=sariel_view.work().arena4_preload_bytes;assert(fourth_preload>0);
    for(int tick=1;tick<=arena3_ticks;++tick) {
        invincible=true;orb_set_position(10000,10000);shots_initialize();gameplay_tick(0,0);
        assert(!sariel.state().checkpoint);
        assert(sariel_view.work().arena4_preload_bytes==fourth_preload);
        if(tick==arena3_active) assert(sariel.state().phase==6 && !sariel.state().frame && !sariel.state().checkpoint && !sariel.state().gust_serial);
        if(tick==arena3_active+109) {
            assert(sariel.state().phase==7 && !sariel.state().frame && !sariel.state().checkpoint);
            arena3_ticks=arena3_active+109+arena4_ends[sariel.state().patterns_until_next-2]+109;
        }
        if(tick==arena3_active+409) assert(sariel.state().pattern==1 && !sariel.state().frame && sariel.state().patterns_done==1 && !sariel.state().checkpoint);
        if(tick==arena3_ticks-109) assert(sariel.state().phase==8 && !sariel.state().frame && !sariel.state().checkpoint && !sariel.state().gust_serial);
        if((tick>301 && tick<=351) || (arena3_active>1102 && tick>1102 && tick<=1152)) {
            const int f=tick-(tick>1102 ? 1102 : 301),shake=f<4 || f==50 ? 0 : (f/4)%2 ? -2 : 2;
            assert(sariel.state().shake==shake);
            for(int id:{g_bg_id_background,g_bg_id_canvas,g_bg_id_tiles}) assert(test_bgs[id].y==-shake);
        }
        const bool stacks_pause=sariel.state().phase==7 && sariel.state().pattern==2 && (sariel.state().frame==128 || sariel.state().frame==160 || sariel.state().frame==352 || sariel.state().frame==544);
        if(stacks_pause || tick==arena3_ticks-49 || tick==75 || tick==175 || tick==225 || tick==307 || tick==426 || tick==818 || tick==893 || tick==1108 || tick==1227 || tick==arena3_active+60 || tick==arena3_active+184 || tick==arena3_active+259 || tick==arena3_active+459 || tick==arena3_active+489) {
            const auto frozen=sariel;const auto timer=stage_timer,old_frame=frame;const auto work=sariel_view.work();
            player_death_animate(false);
            music_pause();test_vblank_hook=[](){check_pause_dimming();test_keys_down=KEY_B;};
            assert(!pause_menu_run());music_resume();test_vblank_hook=nullptr;test_keys_down=0;
            assert(!std::memcmp(&frozen,&sariel,sizeof(sariel)) && timer==stage_timer && old_frame==frame);
            assert(sariel_view.work().background_bytes==work.background_bytes && sariel_view.work().background_index_pixels==work.background_index_pixels);
        }
    }
    assert(frame==initial+1030+arena_ticks+109+arena3_ticks && sariel.state().phase==1 && !sariel.state().arena && sariel.state().returned && !sariel.state().frame && !sariel.state().pattern && !sariel.state().patterns_done && current_scene==5 && current_stage==4 && !jigoku_cleared && stage_score==32100);
    assert(sariel.state().patterns_until_next>=1 && sariel.state().patterns_until_next<=6 && sariel.state().transition_updates==436);
    // Resume through another COMPLETE live four-arena cycle. This catches A2
    // native-page reuse after A3, fresh A1 poses and stale gust descriptors.
    const auto restore_preload=sariel_view.work().arena2_preload_bytes;assert(restore_preload>0);
    const auto second_start=frame;bool visited[4]{};int second_ticks=0;
    for(;;) {
        assert(++second_ticks<10000);const int old_phase=sariel.state().phase;
        invincible=true;orb_set_position(10000,10000);shots_initialize();gameplay_tick(0,0);
        const auto &s=sariel.state();visited[s.arena]=true;
        assert(!s.checkpoint && s.health.hp==18 && frame==second_start+second_ticks && stage_score==32100 && !jigoku_cleared);
        assert(sariel_view.work().arena2_preload_bytes==restore_preload);
        if((s.phase==1 && (s.frame==15 || s.frame==30 || s.frame==45)) || (s.phase==3 && s.frame==225) || (s.phase==2 && s.gust_serial==11)) {
            const auto frozen=sariel;const auto work=sariel_view.work();const auto timer=stage_timer,old_frame=frame;
            player_death_animate(false);music_pause();test_vblank_hook=[](){check_pause_dimming();test_keys_down=KEY_B;};
            assert(!pause_menu_run());music_resume();test_vblank_hook=nullptr;test_keys_down=0;
            assert(!std::memcmp(&frozen,&sariel,sizeof(sariel)) && timer==stage_timer && old_frame==frame && sariel_view.work().background_bytes==work.background_bytes);
        }
        if(old_phase==8 && s.phase==1) break;
    }
    for(bool seen:visited) assert(seen);
    assert(sariel_view.work().arena1_decode_quads==2*61440 && sariel_view.work().arena2_decode_quads==61440 && sariel_view.work().arena3_decode_quads==2*61440);
    assert(sariel.state().transition_updates==872 && sariel.state().returned && !sariel.state().checkpoint);
    // Real gameplay hit enters the blocking transition. Review stops at A6 /
    // phase100 BEFORE attacks, never victory, route clear or a stage bonus.
    auto &lethal=const_cast<SarielOpeningState&>(sariel.state());lethal.health.hp=lethal.hp_displayed=1;lethal.health.invincible=false;
    Pellets.init();Pellets.p[0].cloud_frame=3;Pellets.p[0].cur_left.v=1600;Pellets.p[0].cur_top.v=1600;
    Pellets.add_single(400,100,64,48); // moving pellet removed; pending cloud survives
    CPellets expected_pool=Pellets;expected_pool.reset_nonclouds();
    camera.left=64;sariel_change_frame=frame;sariel_change_timer=stage_timer;sariel_change_lives=lives;sariel_change_bombs=rem_bombs;sariel_change_holds=0;
    test_vblank_hook=[]() {
        ++sariel_change_holds;
        assert(frame==sariel_change_frame && stage_timer==sariel_change_timer && lives==sariel_change_lives && rem_bombs==sariel_change_bombs);
        assert(camera.left==32 && stage_score==42100 && !player_is_hit && !jigoku_cleared);
        assert(sariel.state().phase==99 ? sariel.state().checkpoint : sariel.state().phase==100 && !sariel.state().checkpoint && !sariel.state().frame);
        // The hook runs BEFORE each commit. From the second wait onward, the
        // lethal frame has hidden HUD text/OBJ while allowing BG2 in both halves.
        if(sariel_change_holds>1) assert(REG_WININ==0x0c0c);
    };
    orb_set_position(314,104);gameplay_tick(0,0);
    test_vblank_hook=nullptr;
    assert(lethal.phase==100 && !lethal.checkpoint && lethal.health.hp==9 && lethal.health.total==9 && !lethal.hp_displayed && stage_score==42100 && !jigoku_cleared);
    sariel_form2_hud_check(0);
    assert(sariel.form2_review_limit()==-1 && !sariel.state().form2_loops);
    assert(sariel_change_holds>=237 && sariel_change_holds<250 && !std::memcmp(&expected_pool,&Pellets,sizeof(Pellets)));
    assert(camera.left==32 && test_bgs[3].type==BgType_Bmp8 && sariel_view.work().form_change_steps==130);
    assert(sariel_view.work().form_change_frames==233 && test_sariel_form2_starts>0);
    assert(sariel_view.work().form_change_pixels==256*192 && REG_WININ==0x1919);
    assert(!test_objs[OAM_SLOT_HUD_LIVES].hidden && !test_objs[OAM_SLOT_HUD_BOMBS].hidden);
    const auto frozen=sariel;const auto timer=stage_timer;const auto end_frame=frame;
    {
        const std::vector<u16> image(BG_BMP_RAM(4),BG_BMP_RAM(4)+256*192);
        music_pause();test_vblank_hook=[](){check_pause_dimming();test_keys_down=KEY_B;};
        assert(!pause_menu_run());music_resume();test_vblank_hook=nullptr;test_keys_down=0;
        assert(!std::memcmp(&frozen,&sariel,sizeof(sariel)) && timer==stage_timer && end_frame==frame);
        assert(std::equal(image.begin(),image.end(),BG_BMP_RAM(4)) && test_bgs[3].x==32 && !test_bgs[3].y && camera.left==32);
    }
    const int spray_frames[]={140,153,171,180};
    const int double_frames[]={161,187,223,241};
    const int rain_end=101+spray_frames[int(rank)]+104,double_end=rain_end+double_frames[int(rank)],dense_end=double_end+301,sparse_end=dense_end+201,leaf_spray_end=sparse_end+spray_frames[int(rank)],leaf_rain_end=leaf_spray_end+104,review_end=leaf_rain_end+double_frames[int(rank)];
    SarielLeaf dense_leaf_hold[30]{},sparse_leaf_hold[30]{},spray_leaf_hold[30]{},rain_leaf_hold[30]{};
    const std::vector<u16> form2_indices(BG_BMP_RAM(4),BG_BMP_RAM(4)+65536);
    const auto form2_uploads=sariel_view.work().form2_upload_bytes;
    for(int i=1;i<=review_end;++i) {
        invincible=true;orb_set_position(10000,10000);shots_initialize();gameplay_tick(0,0);
        assert(sariel.state().health.hp==9 && sariel.state().health.total==9 && sariel.state().phase==100);
        if(i<=9) {assert(sariel.state().hp_displayed==i);sariel_form2_hud_check(i);}
        assert(sariel_view.work().form2_upload_bytes==form2_uploads && !sariel_view.work().form2_pixels);
        assert(std::equal(form2_indices.begin(),form2_indices.end(),BG_BMP_RAM(4)));
        assert(!sariel.state().checkpoint);
        assert(sariel.state().form2_loops==int(i==review_end));
        if(i==101+spray_frames[int(rank)]) assert(sariel.state().pattern==2 && !sariel.state().frame && !sariel.state().checkpoint);
        if(i==rain_end) assert(sariel.state().pattern==3 && !sariel.state().frame && !sariel.state().checkpoint);
        if(i==double_end) assert(sariel.state().pattern==4 && !sariel.state().frame && !sariel.state().checkpoint);
        if(i==dense_end) {
            assert(sariel.state().pattern==5 && !sariel.state().frame && !sariel.state().checkpoint);
            std::copy(std::begin(sariel.state().leaves),std::end(sariel.state().leaves),dense_leaf_hold);
            assert(std::any_of(std::begin(dense_leaf_hold),std::end(dense_leaf_hold),[](const SarielLeaf &p){return p.flag!=0;}));
        }
        if(i==dense_end+1) assert(!std::memcmp(dense_leaf_hold,sariel.state().leaves,sizeof(dense_leaf_hold)));
        if(i==sparse_end) {
            assert(sariel.state().pattern==6 && !sariel.state().frame && !sariel.state().checkpoint);
            std::copy(std::begin(sariel.state().leaves),std::end(sariel.state().leaves),sparse_leaf_hold);
        }
        if(i==sparse_end+1) assert(!std::memcmp(sparse_leaf_hold,sariel.state().leaves,sizeof(sparse_leaf_hold)));
        if(i==leaf_spray_end) {
            assert(sariel.state().pattern==7 && !sariel.state().frame && !sariel.state().checkpoint);
            std::copy(std::begin(sariel.state().leaves),std::end(sariel.state().leaves),spray_leaf_hold);
        }
        if(i==leaf_spray_end+1) assert(!std::memcmp(spray_leaf_hold,sariel.state().leaves,sizeof(spray_leaf_hold)));
        if(i==leaf_rain_end) {
            assert(sariel.state().pattern==8 && !sariel.state().frame && !sariel.state().checkpoint && !sariel.state().form2_loops);
            std::copy(std::begin(sariel.state().leaves),std::end(sariel.state().leaves),rain_leaf_hold);
        }
        if(i==leaf_rain_end+1) assert(!std::memcmp(rain_leaf_hold,sariel.state().leaves,sizeof(rain_leaf_hold)));
        if(i==101) assert(sariel.state().pattern==1 && !sariel.state().frame && sariel.state().pulse_r==9 && sariel.state().pulse_b==5);
        if(i==176 || i==101+spray_frames[int(rank)]+77 || i==rain_end+80 || i==double_end-1 || i==double_end+64 || i==double_end+164 || i==dense_end-1 || i==dense_end+1 || i==dense_end+100 || i==sparse_end-1 || i==sparse_end+1 || i==sparse_end+53 || i==sparse_end+100 || i==leaf_spray_end-1 || i==leaf_spray_end+1 || i==leaf_spray_end+50 || i==leaf_spray_end+100 || i==leaf_rain_end-1 || i==leaf_rain_end+1 || i==leaf_rain_end+32 || i==leaf_rain_end+80 || i==leaf_rain_end+128 || i==review_end-1) {
            const auto held=sariel;const auto f=frame;const auto t=stage_timer;
            player_death_animate(false);assert(!std::memcmp(&held,&sariel,sizeof(sariel)) && f==frame && t==stage_timer);
            if(i!=176) {
                const std::vector<u16> ink(BG_BMP_RAM(CANVAS_BMP_BLOCK),BG_BMP_RAM(CANVAS_BMP_BLOCK)+256*192);
                music_pause();test_vblank_hook=[](){check_pause_dimming();test_keys_down=KEY_B;};
                assert(!pause_menu_run());music_resume();test_vblank_hook=nullptr;test_keys_down=0;
                assert(!std::memcmp(&held,&sariel,sizeof(sariel)) && f==frame && t==stage_timer);
                assert(std::equal(ink.begin(),ink.end(),BG_BMP_RAM(CANVAS_BMP_BLOCK)));
            }
        }
    }
    assert(sariel.state().pattern==4 && sariel.state().form2_loops==1 && !sariel.state().checkpoint && frame==end_frame+review_end);
    const int cycle_frames=502+spray_frames[int(rank)]+104+double_frames[int(rank)];
    const int form2_songs=test_sariel_form2_starts;
    for(int ring=2;ring<=3;++ring) {
        const auto handoff=sariel.state();
        for(int tick=1;tick<=cycle_frames;++tick) {
            invincible=true;orb_set_position(10000,10000);shots_initialize();gameplay_tick(0,0);
            const auto &s=sariel.state();assert(s.phase==100 && s.health.hp==9 && !s.checkpoint && s.form2_loops==(tick==cycle_frames ? ring : ring-1));
            assert(s.pattern>=4 && s.pattern<=8 && sariel.form2_review_limit()==-1 && test_sariel_form2_starts==form2_songs);
            assert(sariel_view.work().form2_upload_bytes==form2_uploads && !sariel_view.work().form2_pixels && std::equal(form2_indices.begin(),form2_indices.end(),BG_BMP_RAM(4)));
            if(tick==1) assert(s.pattern==4 && s.frame==1 && !std::memcmp(s.leaves,handoff.leaves,sizeof(s.leaves)));
            if(tick==1 || tick==32 || tick==301 || tick==602 || tick==cycle_frames-1) {
                const auto held=sariel;const auto random=irand_state();const auto f=frame,t=stage_timer;
                irand();const auto expected=irand_state();irand_restore(random); // original miss variant draw
                player_death_animate(false);
                const auto missed=irand_state();assert(!std::memcmp(&expected,&missed,sizeof(missed)));
                music_pause();test_vblank_hook=[](){check_pause_dimming();test_keys_down=KEY_B;};
                assert(!pause_menu_run());music_resume();test_vblank_hook=nullptr;test_keys_down=0;
                const auto after=irand_state();assert(!std::memcmp(&held,&sariel,sizeof(sariel)) && !std::memcmp(&missed,&after,sizeof(after)) && f==frame && t==stage_timer);
            }
        }
    }
    assert(sariel.state().form2_loops==3 && sariel.state().pattern==4 && !sariel.state().frame && !sariel.state().checkpoint);
    assert(frame==end_frame+review_end+2*cycle_frames);
    // Real Orb hit:50000 bonus is awarded NOW alongside10000 ordinary hit
    // points, like Konngara. Extends wait until the frozen movie finishes.
    {
        auto &s=const_cast<SarielOpeningState&>(sariel.state());s.health.hp=s.hp_displayed=1;s.health.invincible=false;
        static unsigned f,t;static int expected_score,old_lives,old_bombs,observed;
        static IrandState random;static SarielOpening held;
        f=frame;t=stage_timer;expected_score=score_extends.next_score();
        stage_score=expected_score-60000;lives=5;old_lives=lives;old_bombs=rem_bombs;observed=0;
        random=irand_state();orb_set_position(314,104);shots_initialize();player_is_hit=true;
        test_vblank_hook=[]() {
            ++observed;
            assert(frame==f && stage_timer==t && stage_score==expected_score && hiscore>=stage_score && !jigoku_cleared);
            assert(!player_is_hit && rem_bombs==old_bombs && !Pellets.alive_count());
            const auto after=irand_state();assert(!std::memcmp(&random,&after,sizeof(after)));
            if(observed==1) held=sariel;
            else assert(!std::memcmp(&held,&sariel,sizeof(sariel)));
            assert(lives==(sariel_view.work().defeat_frames==231 ? old_lives+1 : old_lives));
        };
        gameplay_tick(0,0);test_vblank_hook=nullptr;
        assert(observed==581 && sariel_view.work().defeat_frames==231 && sariel_view.work().defeat_vblanks==461);
        assert(s.phase==101 && s.checkpoint && !s.health.hp && s.form2_loops==3 && s.pattern==4 && !s.frame && stage_score==expected_score && frame==f && stage_timer==t && jigoku_cleared);
        assert(lives==6 && score_extends.next_score()==expected_score+SCORE_PER_EXTEND);
    }
    sariel_checkpoint_text_check(4,"MAKAI CLEARED",7);
    sariel_checkpoint_text_check(6,"ENDING NOT IMPLEMENTED",3);
    sariel_checkpoint_text_check(9,"A/B/START: NEW GAME",4);
    assert(!sariel.state().ray_visible && sariel.state().rain_target_y==183);
    assert(sariel.state().spray_pass==4 && !sariel.state().spray_target && sariel.state().spray_speed==112 && !sariel.state().spray_returning);
    const auto limit=sariel;const auto limit_frame=frame;const auto limit_timer=stage_timer;const int clear_score=stage_score;
    for(int i=0;i<10;++i) gameplay_tick(KEY_B|KEY_LEFT,KEY_X);
    assert(!std::memcmp(&limit,&sariel,sizeof(sariel)) && frame==limit_frame && stage_timer==limit_timer && stage_score==clear_score);
    assert(test_heap_attempts==allocations && test_obj_attempts==objects+1);
    stage_load(5,0);
    if(g_canvas_target || test_heap_count!=blocks || test_heap_bytes!=bytes || test_obj_attempts!=objects+1 || test_obj_count!=count || test_obj_used!=used)
        std::fprintf(stderr,"Sariel cleanup: canvas=%p heap=%zu/%zu blocks=%zu/%zu obj attempts=%zu/%zu count=%zu/%zu used=%zu/%zu\n",static_cast<void*>(g_canvas_target),test_heap_bytes,bytes,test_heap_count,blocks,test_obj_attempts,objects+1,test_obj_count,count,test_obj_used,used);
    assert(!g_canvas_target && test_heap_count==blocks && test_heap_bytes==bytes && test_obj_attempts==objects+1 && test_obj_count==count && test_obj_used==used);
    assert(test_bgs[3].type==BgType_Bmp8 && test_bgs[3].size==BgSize_B8_512x256);
    auto removed_shortcut=[]() {
        const auto frozen=sariel;const auto random=irand_state();
        const int scene=current_scene,stage=current_stage,score=stage_score;
        const int music=test_sariel_music_starts,form2_music=test_sariel_form2_starts,prepares=test_sariel_form2_prepares;
        const auto blanks=test_vblank_count,heaps=test_heap_attempts,objects=test_obj_attempts;
        assert(!stage_navigate(KEY_A,KEY_A) && !stage_navigate(KEY_SELECT|KEY_A,0));
        assert(!stage_navigate(KEY_SELECT,KEY_A) && !stage_navigate(KEY_SELECT|KEY_A,KEY_A));
        const auto after=irand_state();
        assert(current_scene==scene && current_stage==stage && stage_score==score);
        assert(!std::memcmp(&frozen,&sariel,sizeof(sariel)) && !std::memcmp(&random,&after,sizeof(random)));
        assert(test_sariel_music_starts==music && test_sariel_form2_starts==form2_music && test_sariel_form2_prepares==prepares);
        assert(test_vblank_count==blanks && test_heap_attempts==heaps && test_obj_attempts==objects);
    };
    removed_shortcut(); // regular stage: SELECT+A must not load Sariel
    // Ordinary Select+d-pad navigation still wraps Stage16 directly to Stage20.
    // Repeating it also exercises freeing/reusing the large cache and OBJ lease.
    for(int retry=0;retry<2;++retry) {
        assert(stage_navigate(KEY_SELECT,KEY_LEFT));
        assert(current_scene==5 && current_stage==4 && !sariel.state().frame && g_canvas_target);
        removed_shortcut(); // first form: no skip, reset, music load or RNG draw
        assert(test_heap_bytes<=test_heap_limit && test_obj_count==count+1 && test_obj_used==used+1024);
        // Explicit quota5/6 fixtures through the REAL gameplay/render loop:
        // run radial first, retaining its live pools into the second shake and
        // final laser/rain. Do not depend on the normal run drawing quota6.
        auto &review=const_cast<SarielOpeningState&>(sariel.state());
        review.phase=5;review.arena=2;review.pattern=3;review.patterns_done=3;review.patterns_until_next=5+retry;
        review.shield=review.dress=0;review.shield_puts=review.dress_puts=8;review.hp_displayed=18;
        invincible=true;orb_set_position(10000,10000);shots_initialize();render_frame();
        const auto replay_allocations=test_heap_attempts,replay_objects=test_obj_attempts;
        const int handoff=(retry ? 801 : 500)+109,last=handoff+arena4_ends[(retry ? 6 : 3)-2]+109;
        for(int tick=1;tick<=last;++tick) {
            invincible=true;orb_set_position(10000,10000);shots_initialize();gameplay_tick(0,0);
            if(tick==handoff) {assert(review.phase==7 && !review.frame);review.patterns_until_next=retry ? 6 : 3;}
            assert(!review.checkpoint && review.health.hp==18);
            if(tick>450 && tick<=500) {
                const int f=tick-450,shake=f<4 || f==50 ? 0 : (f/4)%2 ? -2 : 2;
                assert(review.shake==shake);
                for(int id:{g_bg_id_background,g_bg_id_canvas,g_bg_id_tiles}) assert(test_bgs[id].y==-shake);
            }
            const bool stacks_pause=review.phase==7 && review.pattern==2 && (review.frame==128 || review.frame==160 || review.frame==352 || review.frame==544);
            if(stacks_pause || tick==last-49 || tick==456 || tick==575 || tick==handoff+75 || tick==handoff+150 || tick==handoff+350 || tick==handoff+380) {
                const auto frozen=sariel;const auto work=sariel_view.work();const auto timer=stage_timer,old_frame=frame;
                player_death_animate(false);
                music_pause();test_vblank_hook=[](){check_pause_dimming();test_keys_down=KEY_B;};
                assert(!pause_menu_run());music_resume();test_vblank_hook=nullptr;test_keys_down=0;
                assert(!std::memcmp(&frozen,&sariel,sizeof(sariel)) && timer==stage_timer && old_frame==frame);
                assert(sariel_view.work().background_bytes==work.background_bytes && sariel_view.work().background_index_pixels==work.background_index_pixels);
            }
        }
        assert(review.phase==1 && !review.arena && review.returned && !review.frame && !review.pattern && !review.patterns_done && !review.shake && !jigoku_cleared);
        for(int tick=1;tick<=60;++tick) {invincible=true;orb_set_position(10000,10000);shots_initialize();gameplay_tick(0,0);assert(review.phase==1 && review.frame==tick && !review.checkpoint);}
        const auto next_extend=score_extends.next_score();
        if(retry) {stage_score=int(next_extend)-10000;lives=5;}
        review.health.hp=review.hp_displayed=1;review.health.invincible=false;orb_set_position(314,104);gameplay_tick(0,0);
        assert(review.phase==100 && !review.checkpoint && review.health.hp==9 && review.health.total==9 && !jigoku_cleared);
        if(retry) assert(stage_score==next_extend && lives==6 && score_extends.next_score()==next_extend+SCORE_PER_EXTEND);
        assert(test_heap_attempts==replay_allocations && test_obj_attempts==replay_objects);
        if(!retry) {
            assert(stage_navigate(KEY_SELECT,KEY_RIGHT));
            assert(current_stage==0 && !g_canvas_target && test_heap_count==blocks && test_heap_bytes==bytes && test_obj_count==count && test_obj_used==used);
        }
    }
    removed_shortcut(); // natural second form: SELECT+A must not reload it
    { // Genuine gameplay damage: no background texture writes on any flash.
        const std::vector<u16> indices(BG_BMP_RAM(4),BG_BMP_RAM(4)+65536);
        const auto upload=sariel_view.work().form2_upload_bytes;
        invincible=true;orb_set_position(314,104);shots_initialize();gameplay_tick(0,0);
        assert(sariel.state().health.hp==8);
        for(int i=0;i<12;++i) {
            invincible=true;orb_set_position(10000,10000);shots_initialize();gameplay_tick(0,0);
            assert(sariel_view.work().form2_upload_bytes==upload && !sariel_view.work().form2_pixels);
            assert(std::equal(indices.begin(),indices.end(),BG_BMP_RAM(4)) && test_bgs[3].type==BgType_Bmp8);
        }
        sariel_form2_hud_check(8);
    }
    for(int pattern:{4,5,6,7,8}) { // Leaf collision through the real gameplay/miss path. Leaf motion
      // advances once, then freezes throughout miss presentation and survives.
        player_initialize();invincible=false;orb_set_position(10000,10000);shots_initialize();Pellets.init();
        auto &s=const_cast<SarielOpeningState&>(sariel.state());s.pattern=pattern;s.frame=pattern==8 ? 79 : pattern>=6 ? 99 : 1;s.spray_step=24;
        if(pattern==7) {s.rain_target_y=199;s.rain_count=35;s.rain_cel=4;}
        auto &leaf=s.leaves[0];leaf={};leaf.flag=SarielLeaf::Leaf;leaf.x=(player_get_state().x_position+1)*10;leaf.y=3700;
        const int hp=s.health.hp,old_lives=lives;assert(old_lives>0);
        const auto upload=sariel_view.work().form2_upload_bytes;gameplay_tick(0,0);
        assert(lives==old_lives-1 && s.health.hp==hp && s.pattern==pattern && s.frame==(pattern==8 ? 80 : pattern>=6 ? 100 : 2) && !s.checkpoint);
        assert(leaf.flag==SarielLeaf::Leaf && leaf.y==3700 && leaf.vy==-1 && !player_is_hit && player_is_invincible());
        assert(sariel_view.work().form2_upload_bytes==upload && !sariel_view.work().form2_pixels);
        if(pattern==6 || pattern==8) assert(Pellets.alive_count()>0); // spray still commits on the leaf-hit frame
        if(pattern==7) assert(s.ray_visible && s.ray_y==199); // rain animation still commits before the miss
    }
    assert(stage_navigate(KEY_SELECT,KEY_RIGHT));
    assert(!g_canvas_target && test_heap_count==blocks && test_heap_bytes==bytes && test_obj_count==count && test_obj_used==used);
    for(auto p:resident_audio) test_heap_release(p);
    test_heap_limit=limit_before;assert(test_heap_bytes==heap_before && test_heap_count==blocks_before);
    start_new_game();
    std::printf("Sariel Stage20: DS-sized3.06MB heap/audio reserve, normal handoff+%d-update A3/A4/return +%d-update second full cycle, removed SELECT+A leaves regular/first/second-form state+music+RNG+allocations unchanged, natural form2 fresh9HP/9-update HUD fill+ninth point in second OBJ strip/8HP cleanup/3 live rings/no audio restart/retained pools+indexed background/pause+miss, real Orb HP0+immediate60000 points/one extend after461-VBlank victory+120 ending hold/MAKAI clear terminal freeze, simultaneous miss suppression/all5 leaf collision/miss paths and fresh reset+BG8/OBJ cleanup passed\n",arena3_ticks,second_ticks);
}
