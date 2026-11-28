void arena1_return_controller_oracle()
{
    player_initialize();shots_initialize();invincible=true;player_is_hit=false;orb_set_position(10000,10000);
    for(int difficulty=0;difficulty<4;++difficulty) for(int quota=2;quota<=6;++quota) for(bool grace:{false,true}) for(bool cloud:{false,true}) {
        rank=rank_t(difficulty);initialize_irand(1071000+difficulty*31+quota);
        SarielOpening boss;boss.reset(false,false,false,false,false,false,false,false,false,false,false,false,false,false,true);
        auto &s=const_cast<SarielOpeningState&>(boss.state());s.phase=7;s.arena=3;s.pattern=(quota-1)%3;s.patterns_done=quota-1;s.patterns_until_next=quota;
        s.frame=s.pattern==0 ? 299 : s.pattern==1 ? 150 : 600;s.shield=s.dress=0;s.shield_puts=s.dress_puts=48;s.hp_displayed=18;
        for(auto &p:s.particles) p={100,350,0,true,true};
        s.birds[0]={100,280,0,0,0,6,true,true};s.birds[1]={500,180,0,0,12,2,true,true};
        s.health.invincible=grace;s.health.invincibility_frame=0;
        boss.update();int wait=0;while(s.phase!=8 && ++wait<50) boss.update();
        assert(s.phase==8 && !s.frame && !s.pattern && !s.patterns_done && !s.checkpoint);
        assert(!s.gust_serial && s.gust_column==-1 && !s.gust_index);
        s.transition_updates=327;s.flash=true;s.shake=(quota%3-1)*2;
        s.health.invincible=true;s.health.invincibility_frame=17;const auto health=s.health;
        SarielBird birds[30];std::copy(std::begin(s.birds),std::end(s.birds),birds);
        SarielParticle particles[30];std::copy(std::begin(s.particles),std::end(s.particles),particles);
        s.arena4_debris[0]={64,383,2,true};s.arena4_debris[1]={568,383,5,true};
        arena3_source_spawn(s.lasers[0],320,120,300,64);ShootoutLaser laser=s.lasers[0];
        Pellets.init();Pellets.spawn_with_cloud=cloud;Pellets.add_single(32,64,64,32,PM_GRAVITY,1);
        const auto sounds=test_effects.size(),stops=test_effect_stops.size();const int shield=s.shield,shield_puts=s.shield_puts,shake=s.shake,score=stage_score;
        int dress=s.dress,puts=s.dress_puts,next=0;orb_set_position(314,104);
        for(int tick=1;tick<=109;++tick) {
            const auto random=irand_state();unsigned char offsets[100]{};
            if(tick>=50) for(auto &offset:offsets) offset=irand()%8;
            if(tick==109) next=irand()%6+1;
            const auto spawn=irand_state();CPellets expected=Pellets;if(tick<109) expected.update(true);const auto finished=irand_state();
            irand_restore(random);const auto pool=Pellets;boss.update(true);const auto actual_spawn=irand_state();
            assert(!std::memcmp(&spawn,&actual_spawn,sizeof(spawn)) && !std::memcmp(&pool,&Pellets,sizeof(pool)));
            boss.update_lasers();if(tick<109) {Pellets.update(true);arena3_source_advance(laser);}const auto actual_end=irand_state();
            assert(!std::memcmp(&finished,&actual_end,sizeof(finished)) && !std::memcmp(&expected,&Pellets,sizeof(expected)));
            arena3_assert_laser(s.lasers[0],laser);
            const int frame=tick==109 ? 0 : tick==69 || tick==89 ? 49 : tick<50 ? tick : 50+(tick-50)%20;
            assert(s.phase==(tick==109 ? 1 : 8) && s.arena==(tick==109 ? 0 : 3) && s.frame==frame && s.checkpoint==(tick==109) && s.returned==(tick==109));
            assert(!std::memcmp(&health,&s.health,sizeof(health)) && s.hp_displayed==18 && stage_score==score && s.transition_updates==327+tick);
            assert(s.shield==shield && s.shield_puts==shield_puts && s.shake==(tick==109 ? 0 : shake) && s.flash==(tick!=109));
            if(frame%15==0) {dress=frame%60/15;++puts;}assert(s.dress==dress && s.dress_puts==puts);
            if(tick==109) {
                for(auto &b:birds) b.visible=false;
                for(auto &p:particles) p.visible=false;
                assert(!s.arena4_debris[0].visible && !s.arena4_debris[1].visible && !s.wand && !s.star_visible);
            }
            for(int i=0;i<30;++i) {const auto &a=s.birds[i],&b=birds[i];assert(a.x==b.x && a.y==b.y && a.vx==b.vx && a.vy==b.vy && a.hatch==b.hatch && a.cel==b.cel && a.alive==b.alive && a.visible==b.visible);const auto &p=s.particles[i],&q=particles[i];assert(p.x==q.x && p.y==q.y && p.vy==q.vy && p.alive==q.alive && p.visible==q.visible);}
            if(tick>=50) {assert(s.gust_serial==tick-49 && s.gust_column==(tick-50)%20 && s.gust_index==(tick-50)/20 && !std::memcmp(offsets,s.gust_offsets,sizeof(offsets)));}
            assert(test_effects.size()==sounds+unsigned((tick>=50)+(tick>=70)+(tick>=90)) && test_effect_stops.size()==stops+(tick==109));
        }
        assert(s.patterns_until_next==next && next>=1 && next<=6 && puts==s.dress_puts && test_effect_stops.back()==SFX_ATTACK_10);
        for(unsigned i=sounds;i<test_effects.size();++i) assert(test_effects[i]==SFX_ATTACK_10);
        const auto frozen=boss;const auto pool=Pellets;const auto random=irand_state();
        boss.update(true);boss.update_lasers();const auto after=irand_state();assert(!std::memcmp(&frozen,&boss,sizeof(boss)) && !std::memcmp(&pool,&Pellets,sizeof(pool)) && !std::memcmp(&random,&after,sizeof(random)));
        orb_set_position(10000,10000);
    }
    Pellets.init();player_initialize();shots_initialize();player_is_hit=false;
    std::puts("Sariel phase8 return: four ranks/A4 quotas2..6/grace/cloud/live pools+beams, frozen health/birds/particles,109 updates/6000 gust draws+1..6 quota, exact dress-only clocks/three cue10 starts/final cutoff, copy visibility reset and frozen phase1 non-victory checkpoint passed");
}

void arena1_return_art_oracle()
{
    const auto cache=read_sariel("nitro:/sariel_return.bin"),pal=read_sariel("sariel-arena4-palette.bin"),birds=read_sariel("BOSS6GR2.GRC"),debris=read_sariel("BOSS6GR1.GRC");
    assert(sariel_return_asset_valid(cache.data(),cache.size()));
    for(unsigned field:{0u,4u,8u,12u,16u,2705u}) {auto bad=cache;bad[field]=255;assert(!sariel_return_asset_valid(bad.data(),bad.size()));}
    assert(!sariel_return_asset_valid(nullptr,cache.size()) && !sariel_return_asset_valid(cache.data(),cache.size()-1));
    const auto blocks=test_heap_count,bytes=test_heap_bytes,limit=test_heap_limit,objects=test_obj_count,used=test_obj_used;
    const bool visible=bool(REG_DISPCNT&(1<<9));test_heap_limit=bytes+1400000;camera.snap_center();video_bomb_reset();SarielView view;assert(view.begin());IndexedOracle indexed;
    SarielOpening boss;boss.reset(false,false,false,false,false,false,false,false,false,false,false,false,false,false,true);
    auto &s=const_cast<SarielOpeningState&>(boss.state());s.shield=s.dress=0;s.shield_puts=s.dress_puts=8;s.hp_displayed=18;
    auto commit=[&]() {canvas_buffer_prepare();REG_VCOUNT=191;assert(!view.present());REG_VCOUNT=192;assert(view.present());};
    // Exercise actual cache reuse: an A1 opening, A2 native page, A3 decode,
    // and A4 indexed scene all precede the return to the overwritten intro RAM.
    for(int arena=0;arena<4;++arena) {s.arena=arena;s.phase=arena*2+1;canvas_begin_frame();assert(view.compose(s));commit();indexed.compose(s);indexed.check();}
    s.phase=8;s.frame=0;s.gust_serial=0;s.gust_column=-1;s.gust_index=0;
    s.birds[0]={100,280,0,0,0,6,true,true};s.particles[0]={100,350,0,true,true};
    s.arena4_debris[0]={64,383,2,true};s.arena4_debris[1]={568,383,5,true};
    std::vector<u8> ink(320*192);const auto heaps=test_heap_attempts,objs=test_obj_attempts;const auto preload=view.work().return_preload_bytes;
    unsigned revealed=0;unsigned peak_bg=0;size_t peak_dma=0;
    for(int tick=0;tick<=114;++tick) {
        if(tick && tick<=109) boss.update();
        std::fill(ink.begin(),ink.end(),0);
        if(tick<109) {ink[(350/2-8)*320+100/2]=4;scaled_mask_reference(ink,birds,100,280,6,15,true);scaled_mask_reference(ink,debris,64,383,2,7);scaled_mask_reference(ink,debris,568,383,5,7);}
        auto state=s;state.flash=tick%11==0;const bool bomb=tick%17==0;video_bomb_prepare(bomb,bomb ? 60 : -1,tick*40);
        const int cameras[]={0,1,32,63,64,32};camera.left=cameras[tick%6];const auto before=view.work();const auto dma=test_dma_copy_bytes;const auto random=irand_state();
        canvas_begin_frame();assert(view.compose(state));commit();indexed.compose(state);indexed.check();const auto after=irand_state();assert(!std::memcmp(&random,&after,sizeof(random)));
        const bool wind=tick>=50 && tick<109;
        assert(test_objs[BOSS_OAM_SLOT].hidden && test_objs[BOSS_OAM_SLOT+1].hidden);
        assert(test_bgs[g_bg_id_tiles].visible==(tick>=109 ? visible : wind));
        if(wind) assert(test_bgs[g_bg_id_tiles].x==-(tick-50)*8 && bgGetPriority(g_bg_id_background)==2);
        for(int y=0;y<192;++y) for(int x=0;x<256;++x) {
            const int color=ink[y*320+camera.left+x];const u16 expected=color ? solid_sariel(pal.data(),color,state.flash,bomb) : 0;
            assert(g_canvas_target[y*256+x]==expected && BG_BMP_RAM(CANVAS_BMP_BLOCK)[y*256+x]==expected && sariel_scenery_pixel(x,y)==indexed.color(x,y,state.flash,bomb));
            const int texel=wind && y>=24 ? transition_wind_texel((x+test_bgs[g_bg_id_tiles].x+1024)%512,y) : 0;
            if(texel && !indexed.index(x,y)) {const int samples[]={texel+1,texel+1,12,12};assert((0x8000|BG_PALETTE[240+texel])==average_sariel(pal.data(),samples,state.flash,bomb));++revealed;}
        }
        if(tick>0 && tick<109) {peak_bg=std::max(peak_bg,view.work().background_bytes-before.background_bytes);peak_dma=std::max(peak_dma,test_dma_copy_bytes-dma);}
        if(tick==109) {indexed.check_padding();assert(bgGetPriority(g_bg_id_background)==3 && s.returned);}
        assert(view.work().return_preload_bytes==preload && preload==cache.size() && !view.work().background_stage_pixels && test_heap_attempts==heaps && test_obj_attempts==objs);
        const std::vector<u16> pixels(g_canvas_target,g_canvas_target+256*192);const auto work=view.work();canvas_begin_frame();assert(view.compose(state));commit();
        assert(std::equal(pixels.begin(),pixels.end(),g_canvas_target) && view.work().background_bytes==work.background_bytes && view.work().wind_tile_bytes==work.wind_tile_bytes && view.work().wind_map_bytes==work.wind_map_bytes);video_bomb_reset();
    }
    assert(revealed>100 && peak_bg<=2688 && peak_dma<=32768);
    std::fprintf(stderr,"Sariel A4->A1 return: peak BG=%u DMA=%zu, RGB0; fourth-arena wind palette + fresh indexed GRP/dress0, no old OBJ/bird ghosts, transition I/O/allocation0\n",peak_bg,peak_dma);
    view.end();test_heap_limit=limit;camera.snap_center();
    assert(test_heap_count==blocks && test_heap_bytes==bytes && test_obj_count==objects && test_obj_used==used);
}
