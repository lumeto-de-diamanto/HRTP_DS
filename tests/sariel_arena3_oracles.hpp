void arena3_transition_controller_oracle()
{
    player_initialize();shots_initialize();invincible=true;orb_set_position(10000,10000);
    for(int difficulty=0;difficulty<4;++difficulty) for(int quota=1;quota<=5;++quota) {
        rank=rank_t(difficulty);initialize_irand(91500+difficulty*7+quota);
        SarielOpening boss;boss.reset(false,false,false,false,false,true);
        auto &s=const_cast<SarielOpeningState&>(boss.state());s.phase=3;s.arena=1;s.patterns_until_next=quota;
        s.gust_serial=60;s.gust_column=19;s.gust_index=2;s.transition_updates=109;
        int expected_ticks=0;for(int i=0;i<quota;++i) expected_ticks+=i%2 ? 299 : 480;
        for(int i=0;i<expected_ticks;++i) {Pellets.init();boss.update();assert(!s.checkpoint);}
        assert(s.phase==4 && !s.frame && !s.gust_serial && s.gust_column==-1 && !s.patterns_done);
        const auto health=s.health;const auto flake=s.flake;const auto score=stage_score;
        SarielParticle particles[30];std::copy(std::begin(s.particles),std::end(s.particles),particles);
        const int shield=s.shield,shield_puts=s.shield_puts,wand=s.wand,hp_displayed=s.hp_displayed;
        int dress=s.dress,puts=s.dress_puts,next_quota=0;const auto sounds=test_effects.size(),stops=test_effect_stops.size();
        orb_set_position(314,104);
        for(int tick=1;tick<=109;++tick) {
            const auto before=irand_state();unsigned char offsets[100]{};
            if(tick>=50) for(auto &v:offsets) v=irand()%8;
            if(tick==109) next_quota=irand()%4+3;
            const auto expected_rng=irand_state();irand_restore(before);
            boss.update(true);const auto actual_rng=irand_state();
            assert(!std::memcmp(&expected_rng,&actual_rng,sizeof(actual_rng)));
            const int f=tick==109 ? 0 : (tick==69 || tick==89) ? 49 : tick<50 ? tick : 50+(tick-50)%20;
            assert(s.frame==f && s.phase==(tick==109 ? 5 : 4) && s.arena==(tick==109 ? 2 : 1));
            assert(s.transition_updates==109+tick && s.checkpoint==(tick==109));
            assert(s.shield==shield && s.shield_puts==shield_puts && s.wand==(tick==109 ? 0 : wand));
            assert(!std::memcmp(&health,&s.health,sizeof(health)) && s.hp_displayed==hp_displayed && stage_score==score);
            assert(!std::memcmp(&flake,&s.flake,sizeof(flake)));
            for(int i=0;i<30;++i) {
                const auto &a=particles[i],&b=s.particles[i];assert(a.x==b.x && a.y==b.y && a.vy==b.vy && a.alive==b.alive && a.visible==b.visible);
            }
            if(f%15==0) {dress=f%60/15;++puts;}
            assert(s.dress==dress && s.dress_puts==puts);
            if(tick>=50) {
                assert(s.gust_serial==tick-49 && s.gust_column==(tick-50)%20 && s.gust_index==(tick-50)/20);
                assert(!std::memcmp(offsets,s.gust_offsets,sizeof(offsets)));
            }
            assert(test_effects.size()==sounds+unsigned((tick>=50)+(tick>=70)+(tick>=90)));
            assert(test_effect_stops.size()==stops+(tick==109));
            if(tick==109) assert(test_effect_stops.back()==SFX_ATTACK_10);
        }
        assert(s.patterns_until_next==next_quota && next_quota>=3 && next_quota<=6 && !s.flash && !s.wand);
        const auto frozen=boss;const auto rng=irand_state();boss.update(true);boss.update_lasers();const auto after=irand_state();
        assert(!std::memcmp(&frozen,&boss,sizeof(boss)) && !std::memcmp(&rng,&after,sizeof(rng)));
        orb_set_position(10000,10000);
    }
    Pellets.init();
    std::puts("Sariel phase4: all ranks/A2 quotas,109-update gust restart,6000 RNG draws+3..6 quota,three source cues/dress clocks, frozen attacks/health/contact/grace and phase5 non-victory boundary passed");
}

void arena3_transition_art_oracle()
{
    const auto raw2=read_sariel("sariel-arena2.bin"),raw3=read_sariel("sariel-arena3.bin"),palettes=read_sariel("sariel-palettes.bin"),pal3=read_sariel("sariel-arena3-palette.bin");
    const auto dress=read_sariel("BOSS6_3.BOS"),wand=read_sariel("BOSS6_2.BOS");
    const auto blocks=test_heap_count,bytes=test_heap_bytes,limit=test_heap_limit,objects=test_obj_count,used=test_obj_used;
    const bool old_visible=bool(REG_DISPCNT&(1<<9));
    test_heap_limit=bytes+1400000;camera.snap_center();SarielView view;assert(view.begin());
    SarielOpening boss;boss.reset(true,true,true,true,true,true);auto &s=const_cast<SarielOpeningState&>(boss.state());
    s.phase=3;s.arena=1;s.shield=s.dress=0;s.shield_puts=s.dress_puts=8;
    auto page=raw2;bos_source(page,dress,0,280,192);
    IndexedOracle indexed;
    auto commit=[&]() {canvas_buffer_prepare();REG_VCOUNT=191;assert(!view.present());REG_VCOUNT=192;assert(view.present());};
    canvas_begin_frame();assert(view.compose(s));commit();
    indexed.compose(s);indexed.check();
    for(int i=1;i<=2;++i) {s.wand=i;bos_source(page,wand,i-1,296,48);canvas_begin_frame();assert(view.compose(s));commit();indexed.compose(s);indexed.check();}
    const auto cache=read_sariel("nitro:/sariel_arena3.bin");assert(sariel_arena3_asset_valid(cache.data(),cache.size()));
    assert(view.work().arena3_preload_bytes==cache.size() && !view.work().arena3_decode_quads);
    const auto heaps=test_heap_attempts,objs=test_obj_attempts;
    s.phase=4;s.frame=0;s.gust_serial=0;s.gust_column=-1;s.gust_index=0;
    int last_puts=s.dress_puts;unsigned revealed=0,opaque_black=0;
    for(int tick=0;tick<=114;++tick) {
        if(tick && tick<=109) boss.update();
        if(tick==109) {page=raw3;bos_source(page,dress,0,280,192);}
        else if(s.dress_puts!=last_puts) bos_source(page,dress,s.dress,280,192);
        last_puts=s.dress_puts;
        auto state=s;state.flash=tick%11==0;const bool bomb=tick%17==0;video_bomb_prepare(bomb,bomb ? 60 : -1,tick*40);
        const int cameras[]={0,1,32,63,64,32};camera.left=cameras[tick%6];
        const auto rng=irand_state();const auto before=view.work();canvas_begin_frame();assert(view.compose(state));commit();
        indexed.compose(state);indexed.check();
        const auto after=irand_state();assert(!std::memcmp(&rng,&after,sizeof(rng)));
        const bool wind=tick>=50 && tick<109;const auto *pal=tick<109 ? palettes.data()+96 : pal3.data();
        for(int y=0;y<192;++y) for(int x=0;x<256;++x) {
            const int wx=(camera.left+x)*2,wy=16+y*2;
            const int samples[]={page[wy*640+wx],page[wy*640+wx+1],page[(wy+1)*640+wx],page[(wy+1)*640+wx+1]};
            const bool air=samples[0]==12 && samples[1]==12 && samples[2]==12 && samples[3]==12;
            const int raw=reinterpret_cast<const u8*>(BG_BMP_RAM(4))[y*512+camera.left+x];
            assert(bool(raw)==!air);
            assert(sariel_scenery_pixel(x,y)==indexed.color(x,y,state.flash,bomb));
            if(!air && !BG_PALETTE[raw]) ++opaque_black;
            assert(!g_canvas_target[y*256+x]);
            const int ink=wind && y>=24 ? transition_wind_texel((x+test_bgs[g_bg_id_tiles].x+1024)%512,y) : 0;
            if(air && ink) {++revealed;const int colors[]={ink+1,ink+1,12,12};assert((0x8000|BG_PALETTE[240+ink])==average_sariel(pal,colors,state.flash,bomb));}
        }
        assert(test_objs[BOSS_OAM_SLOT].hidden && test_objs[BOSS_OAM_SLOT+1].hidden);
        assert(test_bgs[g_bg_id_tiles].visible==(tick>=109 ? old_visible : wind));
        if(wind) assert(test_bgs[g_bg_id_tiles].x==-(tick-50)*8);
        if(tick<109) assert(!view.work().arena3_decode_quads);
        else assert(view.work().arena3_decode_quads==61440);
        assert(view.work().arena3_preload_bytes==cache.size());
        if(tick>50 && tick<109) assert(view.work().wind_map_bytes==before.wind_map_bytes && view.work().wind_tile_bytes==before.wind_tile_bytes);
        const auto frozen=view.work();canvas_begin_frame();assert(view.compose(state));commit();
        assert(view.work().background_bytes==frozen.background_bytes && view.work().background_stage_pixels==frozen.background_stage_pixels);
        assert(view.work().arena3_decode_quads==frozen.arena3_decode_quads && view.work().wind_tile_bytes==frozen.wind_tile_bytes && view.work().wind_map_bytes==frozen.wind_map_bytes);
        assert(test_heap_attempts==heaps && test_obj_attempts==objs);video_bomb_reset();
    }
    assert(revealed>100 && opaque_black>0);
    for(unsigned field:{0u,4u,8u,12u,16u,20u,24u,28u,32u,36u}) {auto bad=cache;bad[field]^=255;assert(!sariel_arena3_asset_valid(bad.data(),bad.size()));}
    assert(!sariel_arena3_asset_valid(cache.data(),cache.size()-1));
    assert(!sariel_arena3_asset_valid(nullptr,cache.size()));
    {auto bad=cache;bad[40]=bad[41]=255;assert(!sariel_arena3_asset_valid(bad.data(),bad.size()));}
    {
        auto bad=cache;auto field=[&](int at) {return unsigned(cache[at])|(unsigned(cache[at+1])<<8)|(unsigned(cache[at+2])<<16)|(unsigned(cache[at+3])<<24);};
        std::fill(bad.begin()+field(20),bad.begin()+field(20)+field(24),0);
        assert(!sariel_arena3_asset_valid(bad.data(),bad.size())); // malformed/short decoded image
    }
    view.end();test_heap_limit=limit;camera.snap_center();
    assert(test_heap_count==blocks && test_heap_bytes==bytes && test_obj_count==objects && test_obj_used==used);
    std::puts("Sariel A2->A3 pixels: exact source palette/native BOS copy, frozen raised wand+dress animation, approved wind/Air-only alpha, all camera/flash/bomb states, one preload/decode in reused intro RAM, frozen zero-upload replays and1.4MB allocation cap passed");
}

void arena3_transition_work_oracle()
{
    video_bomb_reset();camera.snap_center();
    for(bool moving:{false,true}) {
        SarielView view;assert(view.begin());SarielOpening boss;boss.reset(true,true,true,true,true,true);
        auto &s=const_cast<SarielOpeningState&>(boss.state());s.phase=3;s.arena=1;s.shield=s.dress=0;s.shield_puts=s.dress_puts=8;
        auto commit=[&]() {canvas_buffer_prepare();REG_VCOUNT=192;assert(view.present());};
        canvas_begin_frame();assert(view.compose(s));commit();
        const auto preload=view.work().arena3_preload_bytes;const auto heaps=test_heap_attempts,objs=test_obj_attempts;
        s.phase=4;canvas_begin_frame();assert(view.compose(s));commit(); // one-time Air-key change, during quiet lead-in
        unsigned peak_rgb=0,peak_bg=0;size_t peak_dma=0;int direction=3;
        for(int tick=1;tick<=109;++tick) {
            boss.update();auto state=s;state.flash=tick%4>=2;
            if(moving) {if(camera.left+direction<0 || camera.left+direction>64) direction=-direction;camera.left+=direction;}
            const auto before=view.work();const auto dma=test_dma_copy_bytes;const auto random=irand_state();
            canvas_begin_frame();assert(view.compose(state));commit();const auto after=irand_state();
            assert(!std::memcmp(&random,&after,sizeof(random)) && view.work().arena3_preload_bytes==preload);
            if(tick<109) {
                peak_rgb=std::max(peak_rgb,view.work().background_stage_pixels-before.background_stage_pixels);
                peak_bg=std::max(peak_bg,view.work().background_bytes-before.background_bytes);
                peak_dma=std::max(peak_dma,test_dma_copy_bytes-dma);
                assert(!view.work().arena3_decode_quads && !view.work().arena2_tiles);
            } else assert(view.work().arena3_decode_quads==61440);
            assert(test_heap_attempts==heaps && test_obj_attempts==objs);
        }
        assert(peak_rgb==0 && peak_bg<=2688 && peak_dma<=11904);
        std::fprintf(stderr,"Sariel phase4 %s camera/flash: ordinary peak RGB=%u BG bytes=%u DMA=%zu; source copy/decode only at A3 handoff; resident allocation unchanged\n",moving ? "moving" : "fixed",peak_rgb,peak_bg,peak_dma);
        view.end();camera.snap_center();
    }
}
