void arena4_transition_controller_oracle()
{
    player_initialize();shots_initialize();invincible=true;orb_set_position(10000,10000);
    for(int difficulty=0;difficulty<4;++difficulty) for(int quota=3;quota<=6;++quota) for(int shake:{-2,0,2}) {
        rank=rank_t(difficulty);initialize_irand(351000+difficulty*61+quota);
        SarielOpening boss;boss.reset(false,false,false,false,false,false,false,false,false,false,true);
        auto &s=const_cast<SarielOpeningState&>(boss.state());s.phase=5;s.arena=2;s.pattern=quota-1;s.patterns_done=quota-1;s.patterns_until_next=quota;
        s.frame=quota==4 ? 449 : quota==5 ? 49 : 300;s.transition_updates=218;s.gust_serial=60;s.gust_column=19;s.gust_index=2;
        s.wand=2;s.shield=s.dress=0;s.shield_puts=s.dress_puts=40;s.hp_displayed=18;
        for(auto &p:s.wavy_particles) p={64,350,12,true,true};
        boss.update();assert(s.phase==6 && !s.checkpoint && !s.frame && !s.pattern && !s.patterns_done);
        assert(!s.gust_serial && s.gust_column==-1 && !s.gust_index);
        s.shake=shake;s.flash=true;orb_set_position(314,104);
        const auto health=s.health;const auto hp=s.hp_displayed,shield=s.shield,shield_puts=s.shield_puts,score=stage_score;
        SarielWavyParticle particles[30];std::copy(std::begin(s.wavy_particles),std::end(s.wavy_particles),particles);
        ShootoutLaser lasers[10];std::copy(std::begin(s.lasers),std::end(s.lasers),lasers);
        int dress=s.dress,puts=s.dress_puts,next=0;const auto sounds=test_effects.size(),stops=test_effect_stops.size();
        for(int tick=1;tick<=109;++tick) {
            const auto before=irand_state();unsigned char offsets[100]{};
            if(tick>=50) for(auto &v:offsets) v=irand()%8;
            if(tick==109) next=irand()%5+2;
            const auto expected=irand_state();irand_restore(before);boss.update(true);const auto actual=irand_state();
            assert(!std::memcmp(&expected,&actual,sizeof(expected)));
            const int frame=tick==109 ? 0 : tick==69 || tick==89 ? 49 : tick<50 ? tick : 50+(tick-50)%20;
            assert(s.frame==frame && s.phase==(tick==109 ? 7 : 6) && s.arena==(tick==109 ? 3 : 2) && s.checkpoint==(tick==109));
            assert(s.transition_updates==218+tick && !std::memcmp(&health,&s.health,sizeof(health)) && s.hp_displayed==hp && stage_score==score);
            assert(s.shield==shield && s.shield_puts==shield_puts && s.wand==(tick==109 ? 0 : 2));
            assert(s.shake==(tick>=50 ? 0 : (tick/4)%2 ? -2 : 2) && s.flash==(tick!=109));
            assert(!std::memcmp(particles,s.wavy_particles,sizeof(particles)));
            if(frame%15==0) {dress=frame%60/15;++puts;}
            assert(s.dress==dress && s.dress_puts==puts);
            if(tick>=50) {
                assert(s.gust_serial==tick-49 && s.gust_column==(tick-50)%20 && s.gust_index==(tick-50)/20);
                assert(!std::memcmp(offsets,s.gust_offsets,sizeof(offsets)));
            }
            assert(test_effects.size()==sounds+unsigned((tick>=50)+(tick>=70)+(tick>=90)));
            assert(test_effect_stops.size()==stops+(tick==109));
            if(tick==109) assert(test_effect_stops.back()==SFX_ATTACK_10);
            boss.update_lasers();if(tick<109) for(auto &l:lasers) arena3_source_advance(l);
            for(int i=0;i<10;++i) arena3_assert_laser(s.lasers[i],lasers[i]);
        }
        assert(s.patterns_until_next==next && next>=2 && next<=6);
        const auto frozen=boss;const auto random=irand_state();boss.update(true);boss.update_lasers();const auto after=irand_state();
        assert(!std::memcmp(&frozen,&boss,sizeof(boss)) && !std::memcmp(&random,&after,sizeof(random)) && test_effect_stops.size()==stops+1);
        orb_set_position(10000,10000);
    }
    Pellets.init();player_is_hit=false;
    std::puts("Sariel phase6: all ranks/A3 quotas, continuous lead-in shake/centered wind, unchanged109-update clock/6000 RNG draws+quota, dress-only clocks/frozen health/particles, live beams,3 SFX10 starts/final cutoff and phase7 checkpoint passed");
}

void arena4_transition_art_oracle()
{
    const auto raw3=read_sariel("sariel-arena3.bin"),raw4=read_sariel("sariel-arena4.bin"),pal3=read_sariel("sariel-arena3-palette.bin");
    const auto dress=read_sariel("BOSS6_3.BOS"),wand=read_sariel("BOSS6_2.BOS"),cache=read_sariel("nitro:/sariel_arena4.bin");
    assert(sariel_arena4_asset_valid(cache.data(),cache.size()));
    for(unsigned field:{0u,4u,8u,12u,16u,20u,24u,28u,32u,36u,40u,44u}) {
        auto bad=cache;bad[field]^=255;assert(!sariel_arena4_asset_valid(bad.data(),bad.size()));
    }
    assert(!sariel_arena4_asset_valid(nullptr,cache.size()) && !sariel_arena4_asset_valid(cache.data(),cache.size()-1));
    {auto bad=cache;bad.back()|=128;assert(!sariel_arena4_asset_valid(bad.data(),bad.size()));}
    {auto bad=cache;bad[16+1072+20*12+8]^=255;assert(!sariel_arena4_asset_valid(bad.data(),bad.size()));}
    const auto blocks=test_heap_count,bytes=test_heap_bytes,limit=test_heap_limit,objects=test_obj_count,used=test_obj_used;
    const bool old_visible=bool(REG_DISPCNT&(1<<9));video_bomb_reset();test_heap_limit=bytes+1400000;camera.snap_center();
    SarielView view;assert(view.begin());SarielOpening boss;boss.reset(false,false,false,false,false,false,false,false,false,false,true);
    auto &s=const_cast<SarielOpeningState&>(boss.state());s.phase=5;s.arena=2;s.shield=s.dress=0;s.shield_puts=s.dress_puts=8;
    auto page=raw3;bos_source(page,dress,0,280,192);IndexedOracle indexed;
    auto commit=[&]() {canvas_buffer_prepare();REG_VCOUNT=191;assert(!view.present());REG_VCOUNT=192;assert(view.present());};
    canvas_begin_frame();assert(view.compose(s));commit();indexed.compose(s);indexed.check();
    for(int i=1;i<=2;++i) {s.wand=i;bos_source(page,wand,i-1,296,48);canvas_begin_frame();assert(view.compose(s));commit();indexed.compose(s);indexed.check();}
    for(int i=0;i<10;++i) s.wavy_particles[i]={i*32,350+i*3,12,true,true};
    // Old A2 transients must NOT reappear when A4's GRP replaces the screen.
    s.particles[0]={300,300,7,true,true};s.flake.detonating=true;s.flake.phase=32;s.flake.outer1=48;s.flake.outer2=16;s.flake.inner=24;
    assert(view.work().arena4_preload_bytes==cache.size() && view.work().arena3_decode_quads==61440);
    const auto preload3=view.work().arena3_preload_bytes,preload4=view.work().arena4_preload_bytes;
    const auto heaps=test_heap_attempts,objs=test_obj_attempts;s.phase=6;s.frame=0;s.gust_serial=0;s.gust_column=-1;s.gust_index=0;s.shake=-2;
    int last_puts=s.dress_puts;unsigned revealed=0,ink_pixels=0,peak_bg=0;size_t peak_dma=0;
    std::vector<u8> covered(320*192);
    for(int tick=0;tick<=114;++tick) {
        if(tick && tick<=109) boss.update();
        if(tick==109) {page=raw4;bos_source(page,dress,0,280,192);}
        else if(s.dress_puts!=last_puts) bos_source(page,dress,s.dress,280,192);
        last_puts=s.dress_puts;std::fill(covered.begin(),covered.end(),0);
        if(tick<109) scaled_flame_reference(covered,page,s);
        auto state=s;state.flash=tick%11==0;const bool bomb=tick%17==0;video_bomb_prepare(bomb,bomb ? 60 : -1,tick*40);
        const int cameras[]={0,1,32,63,64,32};camera.left=cameras[tick%6];
        const auto random=irand_state();const auto before=view.work();const auto dma=test_dma_copy_bytes;
        canvas_begin_frame();assert(view.compose(state));commit();indexed.compose(state);indexed.check();
        const auto after=irand_state();assert(!std::memcmp(&random,&after,sizeof(random)));
        const bool wind=tick>=50 && tick<109;
        const int shake=state.shake+video_bomb_shake();for(int id:{g_bg_id_background,g_bg_id_canvas,g_bg_id_tiles}) assert(test_bgs[id].y==-shake);
        for(int y=0;y<192;++y) for(int x=0;x<256;++x) {
            const int at=y*320+camera.left+x;
            assert(sariel_scenery_pixel(x,y)==indexed.color(x,y,state.flash,bomb));
            const u16 expected=covered[at] ? solid_sariel(pal3.data(),4,state.flash,bomb) : 0;
            assert(g_canvas_target[y*256+x]==expected && BG_BMP_RAM(CANVAS_BMP_BLOCK)[y*256+x]==expected);ink_pixels+=expected!=0;
            const int index=reinterpret_cast<const u8*>(BG_BMP_RAM(4))[y*512+camera.left+x];
            const int ink=wind && y>=24 ? transition_wind_texel((x+test_bgs[g_bg_id_tiles].x+1024)%512,y) : 0;
            if(!index && ink) {++revealed;const int colors[]={ink+1,ink+1,12,12};assert((0x8000|BG_PALETTE[240+ink])==average_sariel(pal3.data(),colors,state.flash,bomb));}
        }
        assert(test_objs[BOSS_OAM_SLOT].hidden && test_objs[BOSS_OAM_SLOT+1].hidden);
        assert(test_bgs[g_bg_id_tiles].visible==(tick>=109 ? old_visible : wind));
        if(wind) assert(test_bgs[g_bg_id_tiles].x==-(tick-50)*8);
        assert(view.work().arena3_preload_bytes==preload3 && view.work().arena4_preload_bytes==preload4 && view.work().arena3_decode_quads==61440);
        assert(!view.work().background_stage_pixels && test_heap_attempts==heaps && test_obj_attempts==objs);
        if(tick>50 && tick<109) {
            assert(view.work().wind_map_bytes==before.wind_map_bytes && view.work().wind_tile_bytes==before.wind_tile_bytes);
            peak_bg=std::max(peak_bg,view.work().background_bytes-before.background_bytes);peak_dma=std::max(peak_dma,test_dma_copy_bytes-dma);
        }
        if(tick==109) indexed.check_padding();
        const auto frozen=view.work();canvas_begin_frame();assert(view.compose(state));commit();
        assert(view.work().background_bytes==frozen.background_bytes && view.work().background_index_pixels==frozen.background_index_pixels && view.work().arena4_preload_bytes==preload4);
        video_bomb_reset();
    }
    assert(revealed>100 && ink_pixels>0 && peak_bg<=2688 && peak_dma<=32768);
    std::fprintf(stderr,"Sariel A3->A4 moving camera/flash/bomb/shake: ordinary peak BG=%u DMA=%zu, RGB resolution=0; preloads A3=%u A4=%u share intro256000 bytes, no transition I/O/allocation\n",peak_bg,peak_dma,preload3,preload4);
    view.end();test_heap_limit=limit;camera.snap_center();
    assert(test_heap_count==blocks && test_heap_bytes==bytes && test_obj_count==objects && test_obj_used==used);
    std::puts("Sariel A4 pixels: independent original GRP/BOS/diffusion/palette, A3-coloured wind/Air underlay, frozen wavy particles erased at copy, signed shake reset, indexed/flash/bomb/camera/VRAM/padding, invalid-cache guards and1.4MB renderer budget passed");
}
