struct Arena4BirdReference {
    SarielBird birds[30]{};SarielParticle particles[30]{};
    int frame=0,ray_x=0,ray_y=0,debris_x=0,debris_cel=3,debris_serial=0,cues=0,setting=0,rain=0;
    bool ray_visible=false;
    void common() {
        ++frame;
        if(frame%7==0) for(auto &p:particles) if(!p.alive) {const int x=irand()%640,v=-8-irand()%15;p={x,397,v,true,false};break;}
        if(frame%2==0) for(auto &p:particles) if(p.alive) {p.y+=p.vy;p.alive=p.y>=0 && p.y<399;p.visible=p.alive;}
        for(auto &b:birds) if(b.alive) {b.visible=b.hatch>0;if(b.hatch) {b.cel=1+(25-b.hatch)/5;--b.hatch;}}
        for(auto &b:birds) if(b.alive && !b.hatch) {
            b.x+=b.vx;b.y+=b.vy;b.alive=b.x>=0 && b.x<640 && b.y>=0 && b.y<400;
            b.visible=b.alive;if(b.alive) b.cel=6+(frame/5)%2;
        }
    }
    void tick(CPellets &pool,int difficulty) {
        common();
        if(frame==50) setting=6+difficulty;
        if(frame>50 && frame<100) {
            const int x=(frame-50)*2;ray_x=frame%2 ? 639-x : x;ray_y=399;ray_visible=true;
            debris_x=frame%2 ? 632-x : x-24;debris_cel=3+((frame-50)/2)%3;++debris_serial;
            if(frame%10==0) {
                ++cues;const int angle=iatan2(-367,(frame-60)*10),vx=(4*Cos8(angle))>>8,vy=(4*Sin8(angle))>>8;
                for(int side=0;side<2;++side) for(auto &b:birds) if(!b.alive) {
                    const int left=(frame-49)*2;b={side ? 639-left : left,367,side ? -vx : vx,vy,25,0,true,false};break;
                }
            }
        }
        if(frame==100) ray_visible=false;
        if((frame>50 && frame<100 && frame%6==0) || (frame>100 && frame%10==0))
            for(const auto &b:birds) if(b.alive && !b.hatch) {
                const int angle=(irand()&127)+128;pool.add_single(b.x+12,b.y+12,angle,64,PM_GRAVITY,1);++rain;
            }
    }
};

void arena4_bird_controller_oracle()
{
    player_initialize();shots_initialize();invincible=true;orb_set_position(10000,10000);player_is_hit=false;
    const int speed=pellet_speed;
    for(int difficulty=0;difficulty<4;++difficulty) for(int quota=2;quota<=6;++quota) for(bool cloud:{false,true}) for(bool inherited:{false,true}) {
        rank=rank_t(difficulty);pellet_speed=quota%2 ? -15 : 20;initialize_irand(491000+difficulty*19+quota);
        SarielOpening boss;boss.reset(false,false,false,false,false,false,false,false,false,false,false,true);
        auto &s=const_cast<SarielOpeningState&>(boss.state());s.phase=7;s.arena=3;s.patterns_until_next=quota;s.hp_displayed=18;
        Arena4BirdReference ref;
        if(inherited) {
            for(int i=0;i<6;++i) s.particles[i]=ref.particles[i]={i*80,350+i,8+i,true,false};
            for(int i=0;i<4;++i) s.birds[i]=ref.birds[i]={100+i*80,280-i*20,i%2 ? -1 : 1,-2,0,6,true,false};
        }
        for(auto &p:s.wavy_particles) p={100,350,99,true,true};
        Pellets.init();Pellets.spawn_with_cloud=cloud;const auto sounds=test_effects.size(),stops=test_effect_stops.size();
        for(int f=1;f<=300;++f) {
            const auto random=irand_state();CPellets expected=Pellets;ref.tick(expected,difficulty);const auto spawn=irand_state();
            if(f<300) expected.update(true);
            const auto end=irand_state();irand_restore(random);boss.update();const auto actual=irand_state();
            assert(!std::memcmp(&spawn,&actual,sizeof(spawn)));boss.update_lasers();if(f<300) Pellets.update(true);const auto actual_end=irand_state();
            assert(!std::memcmp(&end,&actual_end,sizeof(end)) && !std::memcmp(&expected,&Pellets,sizeof(expected)));
            assert(s.phase==7 && s.arena==3 && s.frame==(f==300 ? 0 : f) && s.pattern==(f==300) && s.patterns_done==(f==300) && s.checkpoint==(f==300));
            assert(s.health.hp==18 && s.hp_displayed==18 && s.shield_puts==f/10 && s.dress_puts==f/15);
            assert(s.ray_x==ref.ray_x && s.ray_y==ref.ray_y && s.ray_visible==ref.ray_visible && s.ray_center_y==120);
            assert(s.debris_serial==ref.debris_serial && s.debris_x==ref.debris_x && s.debris_cel==ref.debris_cel && s.bird_setting==ref.setting);
            for(int i=0;i<30;++i) {
                const auto &a=s.birds[i],&b=ref.birds[i];assert(a.alive==b.alive && a.visible==b.visible && a.x==b.x && a.y==b.y && a.vx==b.vx && a.vy==b.vy && a.hatch==b.hatch && a.cel==b.cel);
                const auto &p=s.particles[i],&q=ref.particles[i];assert(p.alive==q.alive && p.visible==q.visible && p.x==q.x && p.y==q.y && p.vy==q.vy);
            }
            for(const auto &p:s.wavy_particles) assert(p.age==99 && p.y==350); // separate persistent pool
            assert(test_effects.size()==sounds+ref.cues && test_effect_stops.size()==stops);
            for(int i=0;i<ref.cues;++i) assert(test_effects[sounds+i]==SFX_ATTACK_6);
        }
        assert(ref.cues==4 && ref.debris_serial==49 && ref.rain>0);
        const auto frozen=boss;boss.update(true);boss.update_lasers();assert(!std::memcmp(&frozen,&boss,sizeof(boss)));
    }
    for(bool cloud:{false,true}) {
        Pellets.init();Pellets.spawn_with_cloud=cloud;for(auto &p:Pellets.p) p.moving=true;
        SarielOpening boss;boss.reset(false,false,false,false,false,false,false,false,false,false,false,true);
        auto &s=const_cast<SarielOpeningState&>(boss.state());s.phase=7;s.arena=3;s.frame=109;s.patterns_until_next=6;
        for(auto &b:s.birds) b={100,100,0,0,0,6,true,true};
        for(auto &p:s.particles) p={0,200,1,true,true};
        const auto before=irand_state();for(int i=0;i<30;++i) irand();const auto expected=irand_state();irand_restore(before);
        const auto pool=Pellets;boss.update();const auto after=irand_state();assert(!std::memcmp(&expected,&after,sizeof(expected)) && !std::memcmp(&pool,&Pellets,sizeof(pool)));
    }
    for(int x:{292,293,300,307,308}) {
        Pellets.init();SarielOpening boss;boss.reset(false,false,false,false,false,false,false,false,false,false,false,true);
        auto &s=const_cast<SarielOpeningState&>(boss.state());s.phase=7;s.arena=3;s.frame=100;s.patterns_until_next=6;
        s.birds[0]={x,player_top,0,0,0,6,true,true};s.birds[1]={400,100,1,-1,0,6,true,true};
        const_cast<PlayerState&>(player_get_state()).x_position=300;invincible=false;player_is_hit=false;boss.update();
        const bool hit=x>292 && x<308;assert(player_is_hit==hit && s.birds[1].x==(hit ? 400 : 401) && s.birds[1].visible==!hit);invincible=true;
    }
    for(bool grace:{false,true}) {
        Pellets.init();SarielOpening boss;boss.reset(false,false,false,false,false,false,false,false,false,false,false,true);
        auto &s=const_cast<SarielOpeningState&>(boss.state());s.phase=7;s.arena=3;s.frame=299;s.patterns_until_next=2;s.patterns_done=1;
        s.health.invincible=grace;boss.update();assert(s.checkpoint && s.phase==(grace ? 7 : 8) && s.pattern==(grace ? 1 : 0));
    }
    {SarielOpening boss;boss.reset(false,false,false,false,false,false,false,false,false,false,false,true);auto &s=const_cast<SarielOpeningState&>(boss.state());s.phase=7;s.arena=3;s.health.hp=1;boss.update(true);assert(s.phase==99 && s.checkpoint);}
    pellet_speed=speed;Pellets.init();player_initialize();shots_initialize();orb_set_position(10000,10000);player_is_hit=false;
    std::puts("Sariel A4 birds: four ranks/quotas2..6/cloud/inherited vertical pools,300 source updates/4 symmetric pairs/25-frame hatch/49 debris puts, native RNG/PM_GRAVITY rain/live pools, full-pool angle draws/contact early return and next-attack/quota/grace/lethal boundaries passed");
}

void arena4_inherited_art_oracle()
{
    const auto pal=read_sariel("sariel-arena4-palette.bin"),effects=read_sariel("nitro:/sariel_effects.bin");
    const auto birds=read_sariel("BOSS6GR2.GRC"),debris=read_sariel("BOSS6GR1.GRC");
    assert(sariel_effects_asset_valid(effects.data(),effects.size()));
    for(unsigned field:{0u,4u,8u,12u,16u}) {auto bad=effects;bad[field]^=255;assert(!sariel_effects_asset_valid(bad.data(),bad.size()));}
    assert(!sariel_effects_asset_valid(nullptr,effects.size()) && !sariel_effects_asset_valid(effects.data(),effects.size()-1));
    const auto blocks=test_heap_count,bytes=test_heap_bytes,limit=test_heap_limit,objects=test_obj_count,used=test_obj_used;
    test_heap_limit=bytes+1400000;camera.snap_center();video_bomb_reset();SarielView view;assert(view.begin());
    SarielOpening boss;boss.reset(false,false,false,false,false,false,false,false,false,false,false,true,true);
    auto &s=const_cast<SarielOpeningState&>(boss.state());s.phase=7;s.arena=3;s.patterns_until_next=6;s.shield=s.dress=0;s.shield_puts=s.dress_puts=8;s.hp_displayed=18;
    rank=RANK_NORMAL;player_initialize();shots_initialize();invincible=true;orb_set_position(10000,10000);Pellets.init();Pellets.spawn_with_cloud=true;
    s.birds[0]={100,280,1,-2,0,6,true,false};s.birds[1]={480,180,-1,-1,0,6,true,false};
    for(int i=0;i<4;++i) s.particles[i]={i*100,350+i,8+i,true,false};
    IndexedOracle indexed;std::vector<u8> ink(320*192);int debris_x[2]{},debris_cel[2]{-1,-1};
    const auto heaps=test_heap_attempts,objs=test_obj_attempts;unsigned peak_pixels=0,peak_checks=0,peak_bg=0;size_t peak_dma=0;unsigned source_ink=0;
    const int active=451;
    for(int f=0;f<=active+21;++f) {
        if(f && f<=active) {
            boss.update();boss.update_lasers();if(!s.checkpoint) Pellets.update(true);
            if(f>50 && f<100) {debris_x[f%2]=s.debris_x;debris_cel[f%2]=s.debris_cel;}
        }
        if(f>active+5) {
            // Maximum live pool, every hatch/fly cel, odd positions and all
            // clipping edges. Use a different rendered pose without changing
            // controller physics or requiring any prior render history.
            s.frame=150;s.pattern=0;s.patterns_done=0;
            for(int i=0;i<30;++i) s.birds[i]={-15+(i%6)*126+(f&1),61+(i/6)*81+(f&1),0,0,0,(i+f)%8,true,true};
            for(int i=0;i<30;++i) s.particles[i]={i*21,64+(i*11)%336,0,true,true};
            const int ends[][2]={{0,0},{639,399},{320,120},{320,399}};
            s.ray_visible=true;s.ray_x=ends[f%4][0];s.ray_y=ends[f%4][1];
        }
        std::fill(ink.begin(),ink.end(),0);
        if(f) {
            for(const auto &p:s.particles) if(p.alive && p.visible && p.x>=0 && p.x<640 && p.y>=64 && p.y<400) ink[(p.y/2-8)*320+p.x/2]=4;
            for(const auto &b:s.birds) if(b.alive && b.visible) scaled_mask_reference(ink,birds,b.x,b.y,b.cel,15,true);
            for(int side=0;side<2;++side) if(debris_cel[side]>=0) scaled_mask_reference(ink,debris,debris_x[side],383,debris_cel[side],7);
            scaled_ray_reference(ink,s);
        }
        auto state=s;state.flash=f%11==0;const bool bomb=f%17==0;video_bomb_prepare(bomb,bomb ? 60 : -1,f*40);
        const int cameras[]={0,1,32,63,64,32};camera.left=cameras[f%6];const auto random=irand_state();const auto before=view.work();const auto dma=test_dma_copy_bytes;
        canvas_begin_frame();assert(view.compose(state));canvas_buffer_prepare();REG_VCOUNT=192;assert(view.present());indexed.compose(state);indexed.check();
        const auto after=irand_state();assert(!std::memcmp(&random,&after,sizeof(random)));
        for(int y=0;y<192;++y) for(int x=0;x<256;++x) {
            const int color=ink[y*320+camera.left+x];
            const u16 expected=color ? solid_sariel(pal.data(),color,state.flash,bomb) : 0;
            assert(g_canvas_target[y*256+x]==expected && BG_BMP_RAM(CANVAS_BMP_BLOCK)[y*256+x]==expected);
            assert(sariel_scenery_pixel(x,y)==indexed.color(x,y,state.flash,bomb));source_ink+=expected!=0;
        }
        if(f && f<=active) {peak_pixels=std::max(peak_pixels,view.work().arena4_pixels-before.arena4_pixels);peak_checks=std::max(peak_checks,view.work().effect_mask_checks-before.effect_mask_checks);peak_bg=std::max(peak_bg,view.work().background_bytes-before.background_bytes);peak_dma=std::max(peak_dma,test_dma_copy_bytes-dma);}
        assert(view.work().effects_preload_bytes==effects.size() && !view.work().background_stage_pixels && !view.work().arena2_native_checks && !view.work().source_quad_reads);
        assert(view.work().effect_mask_checks-before.effect_mask_checks<=32*256 && view.work().arena3_ray_samples-before.arena3_ray_samples<=161);
        assert(test_heap_attempts==heaps && test_obj_attempts==objs);
        const auto frozen=view.work();const std::vector<u16> frozen_pixels(g_canvas_target,g_canvas_target+256*192);
        canvas_begin_frame();assert(view.compose(state));canvas_buffer_prepare();REG_VCOUNT=192;assert(view.present());
        assert(view.work().background_bytes==frozen.background_bytes && view.work().effects_preload_bytes==frozen.effects_preload_bytes);
        assert(std::equal(frozen_pixels.begin(),frozen_pixels.end(),g_canvas_target));
        for(int y=0;y<192;++y) for(int x=0;x<256;++x) assert(BG_BMP_RAM(CANVAS_BMP_BLOCK)[y*256+x]==g_canvas_target[y*256+x]);
        video_bomb_reset();
    }
    assert(source_ink>0 && peak_pixels<=5000 && peak_checks<=12*256 && peak_bg<=3264 && peak_dma<=32768);
    std::fprintf(stderr,"Sariel A4 birds+spreads inherited: peak solid pixels=%u mask checks=%u BG bytes=%u DMA=%zu; no native compositor/cache/erase/history work\n",peak_pixels,peak_checks,peak_bg,peak_dma);
    view.end();test_heap_limit=limit;camera.snap_center();Pellets.init();
    assert(test_heap_count==blocks && test_heap_bytes==bytes && test_obj_count==objects && test_obj_used==used);
    std::puts("Sariel A4 pixels: independent source-derived scaled hatch/fly/debris masks and DS rays, opaque particles, flash/bomb RGB, unchanged indexed scenery, frozen replay and published VRAM passed");
}
