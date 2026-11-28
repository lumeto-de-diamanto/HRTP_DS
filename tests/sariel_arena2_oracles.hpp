// Source b20m.cpp: phase3's first480-frame snowflake+orb-ring pair only.
void arena2_controller_oracle()
{
    const auto speed=pellet_speed;pellet_speed=0;orb_set_position(10000,10000);invincible=true;
    for(int difficulty=0;difficulty<4;++difficulty) for(int target:{0,100,320,608}) {
        player_initialize();auto &player=const_cast<PlayerState&>(player_get_state());player.x_position=target;
        rank=rank_t(difficulty);initialize_irand(17000+difficulty*100+target);
        SarielOpening boss;boss.reset(true,true,true,true);auto &s=const_cast<SarielOpeningState&>(boss.state());
        s.phase=3;s.arena=1;s.patterns_until_next=2;s.hp_displayed=18;
        SarielParticle particles[30]{};SarielSnowflake flake;int wand=0,wand_frame=0;unsigned char angle=0;
        const int interval=std::initializer_list<int>{18,12,10,8}.begin()[difficulty];
        std::vector<int> cues;const auto cue_start=test_effects.size(),stop_start=test_effect_stops.size();unsigned stops=0;
        for(int tick=1;tick<=480;++tick) {
            player.y_position=player_top-(tick%45<15 ? 16 : 0);
            const auto before=irand_state();
            if(tick%7==0) for(auto &p:particles) if(!p.alive) {p={irand()%640,0,irand()%15+2,true,false};break;}
            if(tick%2==0) for(auto &p:particles) if(p.alive) {p.y+=p.vy;p.alive=p.y<399;p.visible=p.alive;}
            if(tick<10) flake.phase=-1;
            if(tick%160==0) {flake.phase=0;wand_frame=0;}
            if(flake.phase==0) {
                ++wand_frame;if(wand_frame==2) wand=1;
                if(wand_frame==16) {wand=2;wand_frame=0;flake.phase=1;}
            }
            if(flake.phase==1) {
                const int a=iatan2(player_center_y()-4-64,player_center_x()-4-340);
                flake.x=5440;flake.y=1024;flake.vx=polar_x_fast(0,112,a);flake.vy=polar_y_fast(0,112,a);
                flake.phase=2;flake.star_visible=flake.detonating=false;cues.push_back(6);
            }
            bool early=false;
            if(flake.phase==2) {
                flake.moving=false;flake.y+=flake.vy;
                if(flake.y>=6336) {flake.phase=3;wand=0;early=true;}
                else {flake.x+=flake.vx;flake.moving=true;}
            }
            if(!early) {
                if(flake.phase==3) {
                    flake.outer1=48;flake.outer2=16;flake.inner=24;flake.center_y=player_center_y();
                    flake.star_x=flake.x;flake.star_y=400-irand()%48;
                    flake.detonating=true;flake.star_visible=false;cues.push_back(10);
                }
                if(flake.phase>=3) ++flake.phase;
                if(flake.phase>=5 && flake.phase%8==0) {
                    flake.outer1-=6;flake.outer2+=6;flake.inner+=4;
                    flake.star_x=irand()%64+(flake.x>>4)-28;flake.star_y=400-irand()%48;
                    if(flake.outer1<=8) {flake.phase=-1;flake.detonating=flake.star_visible=false;++stops;}
                    else {flake.center_y=player_center_y();flake.star_visible=true;}
                }
            }
            const auto expected_random=irand_state();irand_restore(before);
            CPellets expected{};expected.init();
            if(tick%interval==0) {
                expected.spawn_with_cloud=true;
                expected.add_single(568,160,static_cast<unsigned char>(-angle),56);
                expected.add_single(568,160,static_cast<unsigned char>(128-angle),56);
                expected.add_single(64,160,angle,56);
                expected.add_single(64,160,static_cast<unsigned char>(128+angle),56);
                angle=static_cast<unsigned char>(angle+interval);
            }
            Pellets.init();boss.update();const auto actual_random=irand_state();
            assert(!std::memcmp(&expected_random,&actual_random,sizeof(actual_random)));
            for(int i=0;i<PELLET_COUNT;++i) {
                const auto &a=expected.p[i],&b=Pellets.p[i];
                assert(a.moving==b.moving && a.cloud_frame==b.cloud_frame && a.cloud_released==b.cloud_released);
                if(a.moving || a.cloud_frame) assert(a.cur_left.v==b.cur_left.v && a.cur_top.v==b.cur_top.v && a.velocity.x.v==b.velocity.x.v && a.velocity.y.v==b.velocity.y.v && a.angle==b.angle);
            }
            const auto &f=s.flake;
            assert(f.phase==flake.phase && f.x==flake.x && f.y==flake.y && f.vx==flake.vx && f.vy==flake.vy && f.star_x==flake.star_x && f.star_y==flake.star_y);
            assert(f.outer1==flake.outer1 && f.outer2==flake.outer2 && f.inner==flake.inner && f.center_y==flake.center_y && f.moving==flake.moving && f.detonating==flake.detonating && f.star_visible==flake.star_visible && s.wand==wand);
            for(int i=0;i<30;++i) {
                const auto &a=particles[i],&b=s.particles[i];
                assert(a.x==b.x && a.y==b.y && a.vy==b.vy && a.alive==b.alive && a.visible==b.visible);
            }
            assert(s.phase==3 && s.arena==1 && s.frame==(tick==480 ? 0 : tick) && s.pattern==(tick==480) && s.checkpoint==(tick==480));
            assert(s.health.hp==18 && s.hp_displayed==18);
            assert(test_effects.size()==cue_start+cues.size());
            assert(test_effect_stops.size()==stop_start+stops);
            if(stops) assert(test_effect_stops.back()==SFX_ATTACK_10);
            for(unsigned i=0;i<cues.size();++i) assert(test_effects[cue_start+i]==cues[i]);
        }
        assert(cues==std::vector<int>({6,10,6,10}));
        const auto frozen=boss;boss.update(true);assert(!std::memcmp(&frozen,&boss,sizeof(boss)));
    }
    for(int x:{256,257,351,352}) {
        player_initialize();const_cast<PlayerState&>(player_get_state()).x_position=x;invincible=false;player_is_hit=false;
        SarielOpening boss;boss.reset(true,true,true,true);auto &s=const_cast<SarielOpeningState&>(boss.state());
        s.phase=3;s.arena=1;s.frame=200;s.patterns_until_next=2;s.flake.phase=3;s.flake.x=5120;
        boss.update();assert(player_is_hit==(x>256 && x<352));
    }
    invincible=true;player_is_hit=false;
    for(bool grace:{false,true}) {
        SarielOpening boss;boss.reset(true,true,true,true);auto &s=const_cast<SarielOpeningState&>(boss.state());
        s.phase=3;s.arena=1;s.frame=479;s.patterns_until_next=1;s.health.invincible=grace;
        boss.update();assert(s.checkpoint && s.phase==(grace ? 3 : 4) && s.pattern==(grace ? 1 : 0));
    }
    {
        SarielOpening boss;boss.reset(true,true,true,true);auto &s=const_cast<SarielOpeningState&>(boss.state());
        s.phase=3;s.arena=1;s.frame=479;s.patterns_until_next=1;s.health.invincible=true;s.health.invincibility_frame=40;
        boss.update();assert(s.phase==4 && s.checkpoint); // grace expiry precedes quota handoff
    }
    SarielOpening lethal;lethal.reset(true,true,true,true);auto &s=const_cast<SarielOpeningState&>(lethal.state());
    s.phase=3;s.arena=1;s.health.hp=1;lethal.update(true);assert(s.phase==99 && s.checkpoint && !s.health.hp);
    pellet_speed=speed;Pellets.init();player_initialize();orb_set_position(10000,10000);
    for(bool lethal:{false,true}) {
        SarielOpening boss;boss.reset(true,true,true,true,true,true);
        auto &s=const_cast<SarielOpeningState&>(boss.state());s.phase=3;s.arena=1;s.frame=200;
        s.flake.phase=8;s.flake.outer1=48;s.flake.detonating=true;
        s.patterns_until_next=1;s.patterns_done=lethal ? 0 : 1;s.health.hp=lethal ? 1 : 18;
        const auto stops=test_effect_stops.size();boss.update(lethal);
        assert(s.phase==(lethal ? 99 : 4) && test_effect_stops.size()==stops+1 && test_effect_stops.back()==SFX_ATTACK_10);
    }
    std::puts("Sariel arena2 controller: four ranks/four targets,480-frame clouded mirrored rings, Q4 snowflake/wand/cue/detonation/RNG/particle oracles, exact SFX10 cutoff at detonation end/abort, strict lateral hitbox, quota/grace/lethal ordering and non-victory checkpoints passed");
}

void arena2_detonation_reference(std::vector<u8> &ink,const SarielSnowflake &f,const std::vector<u8> &shapes)
{
    auto dot=[&](int x,int y,int color) {
        if(x>=0 && x<640 && y>=64 && y<400) ink[(y/2-8)*320+x/2]=color;
    };
    auto ellipse=[&](int rx,int ry,int color,int step) {
        int previous=-1;unsigned bits=0;
        for(int angle=0;angle<256;angle+=step) {
            const int x=(f.x>>4)+((rx*Cos8(angle))>>8),y=f.center_y+((ry*Sin8(angle))>>8),at=y*80+(x>>3);
            if(at!=previous) {
                if(x>=0 && x<640 && previous>=0 && previous<32000)
                    for(int bit=0;bit<8;++bit) if(bits&(128>>bit)) dot(previous%80*8+bit,previous/80,color);
                previous=at;bits=128>>(x&7);
            } else bits|=128>>(x&7);
        }
    };
    if(!f.detonating) return;
    ellipse(f.outer1,f.outer2,f.phase<8 ? 6 : 5,8);
    ellipse(f.outer2,f.outer1,f.phase<8 ? 6 : 5,8);ellipse(f.inner,f.inner,7,6);
    if(f.star_visible && f.star_x>=0 && f.star_x<640 && f.star_y>=0 && f.star_y<400)
        for(int y=0;y<8;++y) for(int x=0;x<8;++x) if(shapes[y]&(128>>x)) dot(f.star_x+x,f.star_y+y,7);
}

void arena2_art_oracle()
{
    const auto raw=read_sariel("sariel-arena2.bin"),pal=read_sariel("sariel-palettes.bin");
    const auto shield=read_sariel("BOSS6_1.BOS"),dress=read_sariel("BOSS6_3.BOS"),wand=read_sariel("BOSS6_2.BOS"),shapes=read_sariel("sariel-shapes.bin");
    std::vector<u8> page=raw,painted=raw,coverage(320*192),solid(320*192),particles(320*192);bos_source(page,dress,0,280,192);
    const auto blocks=test_heap_count,bytes=test_heap_bytes,count=test_obj_count,used=test_obj_used,old_limit=test_heap_limit;
    test_heap_limit=bytes+1400000;camera.snap_center();SarielView view;assert(view.begin());
    const auto heaps=test_heap_attempts,objects=test_obj_attempts;
    IndexedOracle indexed;
    SarielOpening boss;boss.reset(true,true,true,true);auto &s=const_cast<SarielOpeningState&>(boss.state());
    s.phase=3;s.arena=1;s.patterns_until_next=2;s.shield_puts=s.dress_puts=8;s.shield=s.dress=0;
    invincible=true;orb_set_position(10000,10000);player_initialize();int last_wand=0,old_camera=32;bool old_flash=false,old_bomb=false;
    auto commit=[&]() {canvas_buffer_prepare();REG_VCOUNT=192;assert(view.present(0));};
    for(int tick=0;tick<=480;++tick) {
        if(tick) {
            Pellets.init();boss.update();
            if(tick%10==0) bos_source(page,shield,tick%40/10,304,144);
            if(tick%15==0) bos_source(page,dress,tick%60/15,280,192);
        }
        if(s.wand!=last_wand) {
            if(!s.wand) for(int y=48;y<144;++y) for(int x=296;x<392;++x) page[y*640+x]=raw[y*640+x];
            else bos_source(page,wand,s.wand-1,296,48);
            last_wand=s.wand;
        }
        painted=page;std::fill(coverage.begin(),coverage.end(),0);std::fill(solid.begin(),solid.end(),0);std::fill(particles.begin(),particles.end(),0);
        auto dot=[&](int x,int y,int ink) {
            if(x<0 || x>=640 || y<64 || y>=400) return;
            painted[y*640+x]=ink;coverage[(y/2-8)*320+x/2]=1;
        };
        for(const auto &p:s.particles) if(p.alive && p.visible) {
            const int left=(p.x%8==7) ? p.x-7 : p.x;
            air_particle_reference(particles,page,left,p.y);
        }
        auto shape=[&](int left,int top,int cel) {
            if(left<0 || left>=640 || top<0 || top>=400) return;
            for(int y=0;y<8;++y) for(int x=0;x<8;++x) if(shapes[cel*8+y]&(128>>x)) dot(left+x,top+y,7);
        };
        const auto &f=s.flake;
        if(f.moving) shape(f.x>>4,f.y>>4,1);
        arena2_detonation_reference(solid,f,shapes);
        auto state=s;state.flash=tick%17==0;const bool bomb=tick%23==0;video_bomb_prepare(bomb,bomb ? 60 : -1,tick*40);
        const int cameras[]={0,32,64};camera.left=cameras[tick%3];
        const auto before=view.work();const auto rng=irand_state();canvas_begin_frame();assert(view.compose(state));commit();
        indexed.compose(state);indexed.check();
        assert(view.work().arena2_pixels-before.arena2_pixels<=300 && view.work().arena2_tiles-before.arena2_tiles<=192);
        assert(view.work().arena2_solid_pixels-before.arena2_solid_pixels<=171);
        assert(view.work().particle_mask_checks-before.particle_mask_checks<=30 && view.work().particle_pixels-before.particle_pixels<=30);
        if(tick && old_flash==state.flash && old_bomb==bomb) assert(view.work().background_stage_pixels-before.background_stage_pixels<=unsigned(5184+std::abs(camera.left-old_camera)*192));
        old_flash=state.flash;old_bomb=bomb;old_camera=camera.left;
        const auto after=irand_state();assert(!std::memcmp(&rng,&after,sizeof(rng)));
        assert(test_objs[BOSS_OAM_SLOT].hidden && test_objs[BOSS_OAM_SLOT+1].hidden);
        for(int y=0;y<192;++y) for(int x=0;x<256;++x) {
            const int wx=(camera.left+x)*2,wy=16+y*2;
            const int fx[]={painted[wy*640+wx],painted[wy*640+wx+1],painted[(wy+1)*640+wx],painted[(wy+1)*640+wx+1]};
            assert(sariel_scenery_pixel(x,y)==indexed.color(x,y,state.flash,bomb));
            const int at=y*320+camera.left+x;
            const u16 expected=solid[at] ? solid_sariel(pal.data()+96,solid[at],state.flash,bomb) : coverage[at] ? average_sariel(pal.data()+96,fx,state.flash,bomb) : particles[at] ? solid_sariel(pal.data()+96,4,state.flash,bomb) : 0;
            assert(g_canvas_target[y*256+x]==expected && BG_BMP_RAM(CANVAS_BMP_BLOCK)[y*256+x]==expected);
        }
        const auto work=view.work();canvas_begin_frame();assert(view.compose(state));commit();
        assert(view.work().background_bytes==work.background_bytes && view.work().background_stage_pixels==work.background_stage_pixels && view.work().sprite_bytes==work.sprite_bytes);
        assert(test_heap_attempts==heaps && test_obj_attempts==objects);video_bomb_reset();
    }
    view.end();test_heap_limit=old_limit;
    assert(test_heap_count==blocks && test_heap_bytes==bytes && test_obj_count==count && test_obj_used==used);camera.snap_center();
    std::puts("Sariel arena2 pixels: unchanged A2/BOS/moving flake, solid single-pixel Air-masked particles+full-ink detonation rings/star with source draw order, all cameras/flash/bomb/frozen replays, unchanged OBJ and1.4MB renderer budget passed");
}

void arena2_solid_detonation_oracle()
{
    const auto pal=read_sariel("sariel-palettes.bin"),shapes=read_sariel("sariel-shapes.bin");
    const auto blocks=test_heap_count,bytes=test_heap_bytes,objects=test_obj_count,used=test_obj_used;
    camera.snap_center();video_bomb_reset();SarielView view;assert(view.begin());IndexedOracle indexed;
    SarielOpeningState s;s.phase=3;s.arena=1;s.shield=s.dress=0;s.shield_puts=s.dress_puts=8;s.frame=200;
    const auto heaps=test_heap_attempts,objs=test_obj_attempts;std::vector<u8> ink(320*192);unsigned painted=0;int trial=0;
    for(int phase:{4,7,8,16,32,48,55}) for(int left:{0,1,319,320,639}) for(int top:{65,164,399}) for(int palette=0;palette<4;++palette) {
        ++trial;auto &f=s.flake;f.phase=phase;f.x=left*16;f.center_y=top;f.outer1=48-6*(phase/8);f.outer2=16+6*(phase/8);f.inner=24+4*(phase/8);
        f.detonating=f.star_visible=true;f.star_x=left-3;f.star_y=top-3;
        std::fill(ink.begin(),ink.end(),0);arena2_detonation_reference(ink,f,shapes);
        s.flash=palette&1;const bool bomb=palette&2;video_bomb_prepare(bomb,bomb ? 60 : -1,trial*40);
        const int cameras[]={0,1,32,63,64};camera.left=cameras[trial%5];const auto before=view.work();const auto frozen=s;const auto random=irand_state();
        canvas_begin_frame();assert(view.compose(s));canvas_buffer_prepare();REG_VCOUNT=192;assert(view.present());indexed.compose(s);indexed.check();
        const auto after=irand_state();assert(!std::memcmp(&random,&after,sizeof(random)) && !std::memcmp(&frozen,&s,sizeof(s)));
        assert(view.work().source_quad_reads==before.source_quad_reads && view.work().arena2_effect_scan_pixels==before.arena2_effect_scan_pixels);
        assert(view.work().arena2_solid_pixels-before.arena2_solid_pixels<=171);
        for(int y=0;y<192;++y) for(int x=0;x<256;++x) {
            const int color=ink[y*320+camera.left+x];const u16 expected=color ? solid_sariel(pal.data()+96,color,s.flash,bomb) : 0;
            assert(g_canvas_target[y*256+x]==expected && BG_BMP_RAM(CANVAS_BMP_BLOCK)[y*256+x]==expected && sariel_scenery_pixel(x,y)==indexed.color(x,y,s.flash,bomb));painted+=color!=0;
        }
        const std::vector<u16> pixels(g_canvas_target,g_canvas_target+256*192);const auto work=view.work();
        canvas_begin_frame();assert(view.compose(s));canvas_buffer_prepare();REG_VCOUNT=192;assert(view.present());
        assert(std::equal(pixels.begin(),pixels.end(),g_canvas_target) && view.work().background_bytes==work.background_bytes);
        assert(test_heap_attempts==heaps && test_obj_attempts==objs);video_bomb_reset();
    }
    assert(painted>0);view.end();camera.snap_center();
    assert(test_heap_count==blocks && test_heap_bytes==bytes && test_obj_count==objects && test_obj_used==used);
    std::puts("Sariel A2 explosion clouds: pure source ink5/6/7, original ellipse points/star mask/overlap order, odd/edge/BOS positions, all flash/bomb palettes, zero scenery reads/mixtures, frozen canvas/VRAM/RNG and allocation checks passed");
}

void arena2_performance_oracle()
{
    const int score=stage_score;bool bounded=true;
    for(int damage=0;damage<2;++damage) for(int moving=0;moving<2;++moving) {
        player_initialize();shots_initialize();invincible=true;rank=RANK_NORMAL;initialize_irand(71231);
        camera.snap_center();int direction=3;
        SarielView view;assert(view.begin());SarielOpening boss;boss.reset(true,true,true,true,true);
        auto &s=const_cast<SarielOpeningState&>(boss.state());s.phase=3;s.arena=1;s.patterns_until_next=5;s.hp_displayed=18;
        unsigned max_rgb=0,max_bg=0,max_native=0,max_scan=0,max_tiles=0;size_t max_dma=0,total_bg=0,total_rgb=0;
        for(int tick=0;tick<=2038;++tick) {
            const bool hit=damage && tick<1200 && tick%80==60;
            orb_set_position(hit ? 314 : 10000,hit ? 104 : 10000);
            if(tick) {Pellets.init();boss.update();}
            if(moving && tick) {if(camera.left+direction<0 || camera.left+direction>64) direction=-direction;camera.left+=direction;}
            const auto before=view.work();const auto dma=test_dma_copy_bytes;const auto random=irand_state();
            canvas_begin_frame();assert(view.compose(s));canvas_buffer_prepare();REG_VCOUNT=192;assert(view.present(0));
            const auto after=irand_state();assert(!std::memcmp(&random,&after,sizeof(random)));
            if(!tick) continue;
            const auto &work=view.work();
            max_rgb=std::max(max_rgb,work.background_stage_pixels-before.background_stage_pixels);
            max_bg=std::max(max_bg,work.background_bytes-before.background_bytes);
            max_native=std::max(max_native,work.arena2_native_checks-before.arena2_native_checks);
            max_scan=std::max(max_scan,work.arena2_effect_scan_pixels-before.arena2_effect_scan_pixels);
            max_tiles=std::max(max_tiles,work.arena2_tiles-before.arena2_tiles);
            max_dma=std::max(max_dma,test_dma_copy_bytes-dma);
            total_bg+=work.background_bytes-before.background_bytes;total_rgb+=work.background_stage_pixels-before.background_stage_pixels;
        }
        std::fprintf(stderr,"Sariel A2 %s/%s camera: worst RGB=%u BG bytes=%u native checks=%u effect scan=%u tile blits=%u DMA=%zu; total BG=%zu RGB=%zu\n",damage ? "hit flashes" : "no hits",moving ? "moving" : "fixed",max_rgb,max_bg,max_native,max_scan,max_tiles,max_dma,total_bg,total_rgb);
        bounded&=max_rgb==0 && max_bg<=3264 && max_scan<=300 && max_tiles==0 && max_dma<=16384;
        view.end();
    }
    camera.snap_center();orb_set_position(10000,10000);stage_score=score;
    assert(bounded); // sparse pixels, not full-flash frames or generic8x8 blits
}
