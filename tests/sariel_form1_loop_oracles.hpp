void assert_loop_state(const SarielOpeningState &a,const SarielOpeningState &b)
{
    assert(a.phase==b.phase && a.frame==b.frame && a.pattern==b.pattern && a.patterns_done==b.patterns_done && a.patterns_until_next==b.patterns_until_next && a.arena==b.arena && a.hp_displayed==b.hp_displayed);
    assert(a.health.hp==b.health.hp && a.health.total==b.health.total && a.health.invincible==b.health.invincible && a.health.invincibility_frame==b.health.invincibility_frame && a.health.flashing==b.health.flashing);
    assert(a.shield==b.shield && a.dress==b.dress && a.shield_puts==b.shield_puts && a.dress_puts==b.dress_puts && a.wand==b.wand && a.circle==b.circle && a.radius==b.radius);
    assert(a.vortex_cel==b.vortex_cel && a.dir_first==b.dir_first && a.dir_second==b.dir_second && a.eggs==b.eggs && a.bird_group==b.bird_group);
    assert(a.star_x==b.star_x && a.star_y==b.star_y && a.star_vx==b.star_vx && a.star_vy==b.star_vy && a.star_visible==b.star_visible && a.star_departing==b.star_departing);
    assert(a.gust_serial==b.gust_serial && a.gust_column==b.gust_column && a.gust_index==b.gust_index && a.transition_updates==b.transition_updates);
    assert(a.ray_x==b.ray_x && a.ray_y==b.ray_y && a.ray_center_y==b.ray_center_y && a.ray_visible==b.ray_visible && a.shake==b.shake);
    assert(a.debris_serial==b.debris_serial && a.debris_x==b.debris_x && a.debris_cel==b.debris_cel && a.bird_setting==b.bird_setting && a.stacks_target==b.stacks_target && a.stacks_y==b.stacks_y && a.stacks_interval==b.stacks_interval);
    assert(a.flash==b.flash && a.returned==b.returned && a.checkpoint==b.checkpoint);
    assert(!std::memcmp(a.gust_offsets,b.gust_offsets,sizeof(a.gust_offsets)) && !std::memcmp(a.spawner_x,b.spawner_x,sizeof(a.spawner_x)) && !std::memcmp(a.spawner_y,b.spawner_y,sizeof(a.spawner_y)));
    assert(!std::memcmp(a.vortex_x,b.vortex_x,sizeof(a.vortex_x)) && !std::memcmp(a.vortex_y,b.vortex_y,sizeof(a.vortex_y)) && !std::memcmp(a.egg_x,b.egg_x,sizeof(a.egg_x)) && !std::memcmp(a.egg_y,b.egg_y,sizeof(a.egg_y)));
    const auto &f=a.flake,&g=b.flake;
    assert(f.phase==g.phase && f.x==g.x && f.y==g.y && f.vx==g.vx && f.vy==g.vy && f.star_x==g.star_x && f.star_y==g.star_y && f.outer1==g.outer1 && f.outer2==g.outer2 && f.inner==g.inner && f.center_y==g.center_y && f.moving==g.moving && f.detonating==g.detonating && f.star_visible==g.star_visible);
    for(int i=0;i<30;++i) {
        const auto &x=a.birds[i],&y=b.birds[i];assert(x.x==y.x && x.y==y.y && x.vx==y.vx && x.vy==y.vy && x.hatch==y.hatch && x.cel==y.cel && x.alive==y.alive && x.visible==y.visible);
        const auto &p=a.particles[i],&q=b.particles[i];assert(p.x==q.x && p.y==q.y && p.vy==q.vy && p.alive==q.alive && p.visible==q.visible);
        const auto &v=a.wavy_particles[i],&w=b.wavy_particles[i];assert(v.x==w.x && v.y==w.y && v.age==w.age && v.alive==w.alive && v.visible==w.visible);
    }
    for(int i=0;i<2;++i) {const auto &x=a.arena4_debris[i],&y=b.arena4_debris[i];assert(x.x==y.x && x.y==y.y && x.cel==y.cel && x.visible==y.visible);}
    for(int i=0;i<10;++i) arena3_assert_laser(a.lasers[i],b.lasers[i]);
}

void form1_loop_controller_oracle()
{
    const int old_speed=pellet_speed,old_score=stage_score;pellet_speed=0;
    player_initialize();shots_initialize();invincible=true;player_is_hit=false;orb_set_position(10000,10000);
    // Existing source-verified attack implementations must remain identical to
    // the15-flag path, with ONLY its returned review checkpoint released.
    for(int difficulty=0;difficulty<4;++difficulty) {
        rank=rank_t(difficulty);initialize_irand(1193000+difficulty*97);const auto random=irand_state();
        SarielOpening legacy;legacy.reset(false,false,false,false,false,false,false,false,false,false,false,false,false,false,true);
        irand_restore(random);SarielOpening loop;loop.reset(false,false,false,false,false,false,false,false,false,false,false,false,false,false,false,true);
        auto &s=const_cast<SarielOpeningState&>(loop.state());auto &r=const_cast<SarielOpeningState&>(legacy.state());s=r;
        Pellets.init();int copies=0;bool phases[9]{};bool lethal=false;
        for(int tick=1;;++tick) {
            assert(tick<20000);const int old_phase=s.phase;const bool damage=copies==2;
            if(damage) {s.health.hp=r.health.hp=1;s.health.invincible=r.health.invincible=false;}
            const auto input=irand_state();const CPellets pool=Pellets;const int score=stage_score;
            const auto sounds=test_effects.size(),stops=test_effect_stops.size();
            legacy.update(damage);
            if(r.checkpoint && r.phase==1 && r.returned) r.checkpoint=false;
            legacy.update_lasers();if(!r.checkpoint) Pellets.update(true);
            const auto expected_rng=irand_state();const CPellets expected_pool=Pellets;const int expected_score=stage_score;
            const std::vector<int> expected_sounds(test_effects.begin()+sounds,test_effects.end()),expected_stops(test_effect_stops.begin()+stops,test_effect_stops.end());
            const auto actual_sounds=test_effects.size(),actual_stops=test_effect_stops.size();
            irand_restore(input);Pellets=pool;stage_score=score;loop.update(damage);loop.update_lasers();if(!s.checkpoint) Pellets.update(true);const auto actual_rng=irand_state();
            assert_loop_state(s,r);
            assert(!std::memcmp(&expected_rng,&actual_rng,sizeof(actual_rng)) && !std::memcmp(&expected_pool,&Pellets,sizeof(Pellets)) && stage_score==expected_score);
            assert(test_effects.size()==actual_sounds+expected_sounds.size() && std::equal(expected_sounds.begin(),expected_sounds.end(),test_effects.begin()+actual_sounds));
            assert(test_effect_stops.size()==actual_stops+expected_stops.size() && std::equal(expected_stops.begin(),expected_stops.end(),test_effect_stops.begin()+actual_stops));
            if(s.phase<9) phases[s.phase]=true;
            if(s.phase%2==0 && s.phase!=old_phase) assert(!s.frame && !s.gust_serial && s.gust_column==-1 && !s.gust_index);
            if(old_phase==8 && s.phase==1) {++copies;assert(s.returned && !s.checkpoint && s.patterns_until_next>=1 && s.patterns_until_next<=6);}
            if(s.checkpoint) {assert(copies==2 && s.phase==99 && !s.health.hp);lethal=true;break;}
        }
        for(int phase=1;phase<=8;++phase) assert(phases[phase]);
        assert(lethal && s.transition_updates==872);
        const auto frozen=loop;const auto rng=irand_state();loop.update(true);loop.update_lasers();const auto after=irand_state();assert(!std::memcmp(&frozen,&loop,sizeof(loop)) && !std::memcmp(&rng,&after,sizeof(rng)));
    }
    for(int arena=0;arena<4;++arena) {
        SarielOpening boss;boss.reset(false,false,false,false,false,false,false,false,false,false,false,false,false,false,false,true);
        auto &s=const_cast<SarielOpeningState&>(boss.state());s.arena=arena;s.phase=arena*2+1;s.patterns_until_next=6;s.health.hp=1;
        if(arena==1) s.flake.detonating=true;
        const auto stops=test_effect_stops.size();boss.update(true);assert(s.phase==99 && s.checkpoint && !s.health.hp && test_effect_stops.size()==stops+(arena==1));
    }
    pellet_speed=old_speed;stage_score=old_score;Pellets.init();player_initialize();shots_initialize();player_is_hit=false;orb_set_position(10000,10000);
    std::puts("Sariel form1 loop: four ranks/two complete cycles, all source-verified attacks/persistent clocks/live pools/RNG/cues identical to released legacy checkpoint path,8 gust restarts/872 transition updates, resumed1..6 quotas, HP0 in all4 arenas and frozen form99 non-victory boundary passed");
}

void form1_loop_render_oracle()
{
    const auto source=read_sariel("sariel-pages.bin"),raw2=read_sariel("sariel-arena2.bin"),pal=read_sariel("sariel-palettes.bin"),native=read_sariel("nitro:/sariel_arena2_native.bin");
    const auto shield=read_sariel("BOSS6_1.BOS"),dress=read_sariel("BOSS6_3.BOS"),wand=read_sariel("BOSS6_2.BOS"),grc=read_sariel("BOSS6GR1.GRC"),shapes=read_sariel("sariel-shapes.bin");
    assert(sariel_arena2_native_asset_valid(native.data(),native.size()));
    for(unsigned field:{0u,4u,8u,12u,16u}) {auto bad=native;bad[field]^=255;assert(!sariel_arena2_native_asset_valid(bad.data(),bad.size()));}
    assert(!sariel_arena2_native_asset_valid(nullptr,native.size()) && !sariel_arena2_native_asset_valid(native.data(),native.size()-1));
    const auto blocks=test_heap_count,bytes=test_heap_bytes,limit=test_heap_limit,objects=test_obj_count,used=test_obj_used;
    camera.snap_center();video_bomb_reset();test_heap_limit=bytes+1400000;SarielView view;assert(view.begin());IndexedOracle indexed;
    SarielOpeningState s;s.shield=s.dress=0;s.shield_puts=s.dress_puts=8;s.hp_displayed=18;
    const auto heaps=test_heap_attempts,objs=test_obj_attempts;std::vector<u8> body,painted,coverage(320*192),solid(320*192),particles(320*192);
    auto commit=[&]() {canvas_buffer_prepare();REG_VCOUNT=192;assert(view.present());indexed.compose(s);indexed.check();};
    unsigned peak_native=0;size_t peak_dma=0;
    for(int pass=0;pass<3;++pass) {
        for(int arena:{2,3}) {s.arena=arena;s.phase=arena*2+1;s.wand=0;s.vortex_cel=-1;s.flake={};for(auto &p:s.particles) p.alive=false;canvas_begin_frame();assert(view.compose(s));commit();}
        for(int arena:{0,1}) {
            s.arena=arena;s.phase=arena*2+1;s.returned=true;s.frame=0;s.pattern=0;s.patterns_done=0;s.shield=s.dress=0;s.wand=0;s.vortex_cel=-1;s.flake={};for(auto &p:s.particles) p.alive=false;
            body=arena ? raw2 : std::vector<u8>(source.begin()+512000,source.end());
            const auto raw=body;bos_source(body,dress,0,280,192);int old_wand=0;
            for(int f=0;f<=120;++f) {
                s.frame=f;
                if(f && f%10==0) {s.shield=f%40/10;++s.shield_puts;bos_source(body,shield,s.shield,304,144);}
                if(f && f%15==0) {s.dress=f%60/15;++s.dress_puts;bos_source(body,dress,s.dress,280,192);}
                s.wand=f/10%3;
                if(s.wand!=old_wand) {
                    if(!s.wand) for(int y=48;y<144;++y) for(int x=296;x<392;++x) body[y*640+x]=raw[y*640+x];
                    else bos_source(body,wand,s.wand-1,296,48);
                    old_wand=s.wand;
                }
                painted=body;std::fill(coverage.begin(),coverage.end(),0);std::fill(solid.begin(),solid.end(),0);std::fill(particles.begin(),particles.end(),0);
                if(!arena) {
                    s.vortex_cel=f ? f%3 : -1;s.vortex_x[0]=301+(f&1);s.vortex_y[0]=f%3==0 ? 65 : f%3==1 ? 161 : 197;s.vortex_x[1]=479;s.vortex_y[1]=335;
                    if(f) for(int i=0;i<2;++i) for(int y=0;y<32;++y) for(int x=0;x<32;++x) if(grc[64+s.vortex_cel*128+y*4+x/8]&(128>>(x%8))) {
                        const int wx=s.vortex_x[i]+x,wy=s.vortex_y[i]+y;if(wx<0 || wx>=640 || wy<64 || wy>=400) continue;
                        painted[wy*640+wx]=7;coverage[(wy/2-8)*320+wx/2]=1;
                    }
                } else {
                    s.vortex_cel=-1;
                    for(int i=0;i<30;++i) {
                        s.particles[i]={i*21+(f&1),65+(i*11)%330,0,true,true};const auto &p=s.particles[i];const int left=(p.x&7)==7 ? p.x-7 : p.x;
                        air_particle_reference(particles,body,left,p.y);
                    }
                    auto &flake=s.flake;flake.moving=true;flake.x=(301+(f&1))*16;flake.y=(65+(f%3)*68)*16;
                    for(int y=0;y<8;++y) for(int x=0;x<8;++x) if(shapes[8+y]&(128>>x)) {const int wx=(flake.x>>4)+x,wy=(flake.y>>4)+y;painted[wy*640+wx]=7;coverage[(wy/2-8)*320+wx/2]=1;}
                    flake.detonating=f%3==0;flake.phase=f%48+4;flake.outer1=48;flake.outer2=16;flake.inner=24;flake.center_y=369;flake.star_visible=true;flake.star_x=301;flake.star_y=359;arena2_detonation_reference(solid,flake,shapes);
                }
                s.flash=f%11==0;const bool bomb=f%17==0;video_bomb_prepare(bomb,bomb ? 60 : -1,f*40);const int cameras[]={0,1,32,63,64};camera.left=cameras[f%5];
                const auto before=view.work();const auto dma=test_dma_copy_bytes;const auto rng=irand_state();canvas_begin_frame();assert(view.compose(s));commit();const auto after=irand_state();assert(!std::memcmp(&rng,&after,sizeof(rng)));
                for(int y=0;y<192;++y) for(int x=0;x<256;++x) {
                    const int at=y*320+camera.left+x,wx=(camera.left+x)*2,wy=16+y*2;const int samples[]={painted[wy*640+wx],painted[wy*640+wx+1],painted[(wy+1)*640+wx],painted[(wy+1)*640+wx+1]};
                    const u16 expected=solid[at] ? solid_sariel(pal.data()+96,solid[at],s.flash,bomb) : coverage[at] ? average_sariel(pal.data()+96,samples,s.flash,bomb) : particles[at] ? solid_sariel(pal.data()+96,4,s.flash,bomb) : 0;
                    assert(g_canvas_target[y*256+x]==expected && BG_BMP_RAM(CANVAS_BMP_BLOCK)[y*256+x]==expected && sariel_scenery_pixel(x,y)==indexed.color(x,y,s.flash,bomb));
                }
                assert(test_objs[BOSS_OAM_SLOT].hidden && test_objs[BOSS_OAM_SLOT+1].hidden && !view.work().background_stage_pixels);
                assert(view.work().arena2_preload_bytes==native.size() && view.work().arena1_decode_quads==unsigned((pass+1)*61440));
                assert(view.work().arena2_decode_quads==unsigned((pass+(arena==1))*61440) && view.work().arena3_decode_quads==unsigned((pass+1)*61440));
                if(f) {peak_native=std::max(peak_native,view.work().arena2_native_checks-before.arena2_native_checks);peak_dma=std::max(peak_dma,test_dma_copy_bytes-dma);}
                const std::vector<u16> frozen(g_canvas_target,g_canvas_target+256*192);const auto work=view.work();canvas_begin_frame();assert(view.compose(s));commit();assert(std::equal(frozen.begin(),frozen.end(),g_canvas_target) && view.work().background_bytes==work.background_bytes && view.work().arena1_decode_quads==work.arena1_decode_quads && view.work().arena2_decode_quads==work.arena2_decode_quads);
                assert(test_heap_attempts==heaps && test_obj_attempts==objs);video_bomb_reset();
            }
        }
    }
    assert(peak_native<=5184 && peak_dma<=32768);
    std::fprintf(stderr,"Sariel repeated A1/A2/A3/A4 cache reuse:3 returns/restores, fresh BOS/native vortex/particle masks + solid clouds, peak native checks=%u DMA=%zu, transition allocation/I/O0, renderer heap unchanged\n",peak_native,peak_dma);
    view.end();test_heap_limit=limit;camera.snap_center();
    assert(test_heap_count==blocks && test_heap_bytes==bytes && test_obj_count==objects && test_obj_used==used);
}
