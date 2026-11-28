struct Arena4CompleteReference {
    Arena4BirdReference common;
    int pattern=0,done=0,target=0,y=0,interval=0,cel=0,columns=0,early=0,rain=0;
    SarielDebris debris[2]{};
    std::vector<int> cues;
    void tick(CPellets &pool,int difficulty,int player_left) {
        if(pattern==0) common.tick(pool,difficulty);else common.common();
        const int f=common.frame;
        if(pattern==0) {
            if(f>50 && f<100) debris[f%2]={common.debris_x,383,common.debris_cel,true};
            if(f==60 || f==70 || f==80 || f==90) cues.push_back(6);
        } else if(pattern==1) {
            for(const auto &v:arena4_semicircles) if(f==v[0])
                for(int i=0;i<v[1];++i) pool.add_single(320,160,v[2]+i*v[3],v[4]);
        } else {
            if(f==50) {const int rates[]={16,13,10,8};interval=rates[difficulty];target=2;y=399;}
            if(f>=51 && f<=129) {
                const int x=2+(f-51)*8,side=f%2;
                common.debris_x=side ? 632-x : x-24;common.debris_cel=cel;++common.debris_serial;
                debris[side]={common.debris_x,383,cel,true};
                common.ray_x=side ? 639-x : x;common.ray_y=399;common.ray_visible=true;
                if(side) cel=cel==5 ? 3 : cel+1;
                target=x+8;
            }
            if(f==130) {common.ray_visible=false;target=0;}
            if(f==350) {target=0;y=64;}
            const bool rain_frame=(f>=131 && f<=150) || (f>=351 && f<=549);
            if(rain_frame && f%interval==0) {
                for(int i=0;i<4;++i) {
                    const int a=iatan2(400-y,(irand()%640)-target);
                    pool.add_single(i%2 ? 639-target : target,y,a,48);
                    if(f<=150) ++early;else ++rain;
                }
                target+=32;
            }
            if(f>=160 && f<=340 && f%10==0) {
                for(int speed:{48,64,80,96}) for(int x:{target,639-target})
                    if(std::abs((player_left+16)-x)>32) pool.add_single(x,y-8,192,speed);
                ++columns;target+=32;cues.push_back(7);
            }
        }
        if((pattern==0 && f==300) || (pattern==1 && f==151) || (pattern==2 && f==601)) {
            common.frame=0;pattern=(pattern+1)%3;++done;
        }
    }
};
constexpr int arena4_end_ticks[]={451,1052,1352,1503,2104}; // quotas2..6

void arena4_complete_controller_oracle()
{
    player_initialize();shots_initialize();invincible=true;player_is_hit=false;orb_set_position(10000,10000);
    const int old_speed=pellet_speed;
    for(int difficulty=0;difficulty<4;++difficulty) for(int quota=2;quota<=6;++quota)
    for(bool cloud:{false,true}) for(bool grace:{false,true}) {
        rank=rank_t(difficulty);pellet_speed=quota%2 ? -15 : 20;initialize_irand(931000+difficulty*31+quota);
        SarielOpening boss;boss.reset(false,false,false,false,false,false,false,false,false,false,false,false,false,true);
        auto &s=const_cast<SarielOpeningState&>(boss.state());s.phase=7;s.arena=3;s.patterns_until_next=quota;s.hp_displayed=18;
        Arena4CompleteReference ref;
        for(int i=0;i<2;++i) {
            s.birds[i]=ref.common.birds[i]={100+i*400,280,1,-1,0,6,true,false};
            s.particles[i]=ref.common.particles[i]={i*300,350,8+i,true,false};
        }
        Pellets.init();Pellets.spawn_with_cloud=cloud;const auto sounds=test_effects.size(),stops=test_effect_stops.size();
        const int end=arena4_end_ticks[quota-2],last=end+(grace ? 40 : 0);int shield=0,dress=0;
        for(int tick=1;tick<=last;++tick) {
            const int f=ref.common.frame+1;if(f%10==0) ++shield;if(f%15==0) ++dress;
            const int player=(tick*19)%609;const_cast<PlayerState&>(player_get_state()).x_position=player;
            if(grace && tick==end) {s.health.invincible=true;s.health.invincibility_frame=0;}
            const auto random=irand_state();CPellets expected=Pellets;ref.tick(expected,difficulty,player);const auto spawn=irand_state();
            if(tick<last) expected.update(true);
            const auto finished=irand_state();irand_restore(random);boss.update();const auto actual_spawn=irand_state();
            assert(!std::memcmp(&spawn,&actual_spawn,sizeof(spawn)));
            boss.update_lasers();if(tick<last) Pellets.update(true);const auto actual_end=irand_state();
            assert(!std::memcmp(&finished,&actual_end,sizeof(finished)) && !std::memcmp(&expected,&Pellets,sizeof(expected)));
            assert(s.phase==(tick==last ? 8 : 7) && s.checkpoint==(tick==last) && s.arena==3 && s.health.hp==18);
            assert(s.frame==(tick==last ? 0 : ref.common.frame) && s.pattern==(tick==last ? 0 : ref.pattern) && s.patterns_done==(tick==last ? 0 : ref.done));
            assert(s.shield_puts==shield && s.dress_puts==dress && !s.shake);
            assert(s.stacks_target==ref.target && s.stacks_y==ref.y && s.stacks_interval==ref.interval);
            assert(s.ray_x==ref.common.ray_x && s.ray_y==ref.common.ray_y && s.ray_visible==ref.common.ray_visible);
            assert(s.debris_serial==ref.common.debris_serial && s.debris_cel==ref.common.debris_cel && s.debris_x==ref.common.debris_x);
            for(int side=0;side<2;++side) {const auto &a=s.arena4_debris[side],&b=ref.debris[side];assert(a.x==b.x && a.y==b.y && a.cel==b.cel && a.visible==b.visible);}
            for(int i=0;i<30;++i) {
                const auto &a=s.birds[i],&b=ref.common.birds[i];assert(a.x==b.x && a.y==b.y && a.vx==b.vx && a.vy==b.vy && a.hatch==b.hatch && a.cel==b.cel && a.alive==b.alive && a.visible==b.visible);
                const auto &p=s.particles[i],&q=ref.common.particles[i];assert(p.x==q.x && p.y==q.y && p.vy==q.vy && p.alive==q.alive && p.visible==q.visible);
            }
            assert(test_effects.size()==sounds+ref.cues.size() && test_effect_stops.size()==stops);
            if(tick==last) for(unsigned i=0;i<ref.cues.size();++i) assert(test_effects[sounds+i]==ref.cues[i]);
        }
        const int passes=quota/3,early[]={4,4,8,8},rain[]={52,64,76,100};
        assert(ref.columns==19*passes && ref.early==early[difficulty]*passes && ref.rain==rain[difficulty]*passes);
        const auto frozen=boss;const auto random=irand_state();boss.update(true);boss.update_lasers();const auto after=irand_state();
        assert(!std::memcmp(&frozen,&boss,sizeof(boss)) && !std::memcmp(&random,&after,sizeof(random)));
    }
    // Saturation must not skip any target-angle RNG. Both moving and pending
    // cloud slots refuse all emissions; common particle draws still occur.
    for(int difficulty=0;difficulty<4;++difficulty) for(bool cloud:{false,true}) {
        rank=rank_t(difficulty);Pellets.init();for(auto &p:Pellets.p) {p.moving=!cloud;p.cloud_frame=cloud ? 1 : 0;}
        SarielOpening boss;boss.reset(false,false,false,false,false,false,false,false,false,false,false,false,false,true);
        auto &s=const_cast<SarielOpeningState&>(boss.state());s.phase=7;s.arena=3;s.pattern=2;s.patterns_done=2;s.patterns_until_next=3;
        Arena4CompleteReference ref;ref.pattern=2;ref.done=2;
        for(int f=1;f<=601;++f) {
            const auto pool=Pellets;const auto random=irand_state();CPellets expected=Pellets;ref.tick(expected,difficulty,player_get_state().x_position);const auto end=irand_state();
            irand_restore(random);boss.update();const auto actual=irand_state();assert(!std::memcmp(&end,&actual,sizeof(end)) && !std::memcmp(&pool,&Pellets,sizeof(pool)));
        }
        assert(s.phase==8 && s.checkpoint);
    }
    // The kindness test is strict >32 native pixels, recomputed for each side
    // and each speed. Verify all four speed layers and exact boundary offsets.
    for(int distance:{-33,-32,-31,31,32,33}) {
        Pellets.init();SarielOpening boss;boss.reset(false,false,false,false,false,false,false,false,false,false,false,false,false,true);
        auto &s=const_cast<SarielOpeningState&>(boss.state());s.phase=7;s.arena=3;s.pattern=2;s.frame=159;s.patterns_until_next=6;s.stacks_target=64;s.stacks_y=399;s.stacks_interval=16;
        for(auto &p:s.particles) p={0,200,0,true,true};
        const_cast<PlayerState&>(player_get_state()).x_position=64+distance-16;
        boss.update();assert(Pellets.alive_count()==(std::abs(distance)>32 ? 8 : 4));
        int slot=0;for(int speed:{48,64,80,96}) for(int x:{64,575}) if(x==575 || std::abs(distance)>32) {
            const auto &p=Pellets.p[slot++];const int base=speed+int(rank)*6,v=std::max(16,base+(pellet_speed*base)/40);
            assert(p.cur_left.v==x*16 && p.cur_top.v==391*16 && p.angle==192 && p.motion_type==PM_REGULAR && p.velocity.y.v==-v && !p.velocity.x.v);
        }
    }
    {
        Pellets.init();SarielOpening boss;boss.reset(false,false,false,false,false,false,false,false,false,false,false,false,false,true);
        auto &s=const_cast<SarielOpeningState&>(boss.state());s.phase=7;s.arena=3;s.pattern=2;s.frame=159;s.patterns_until_next=6;s.stacks_target=320;s.stacks_y=399;s.stacks_interval=16;
        for(auto &p:s.particles) p={0,200,0,true,true};
        const_cast<PlayerState&>(player_get_state()).x_position=304;const auto sounds=test_effects.size();boss.update();
        assert(!Pellets.alive_count() && s.stacks_target==352 && test_effects.size()==sounds+1 && test_effects.back()==SFX_ATTACK_7);
    }
    {SarielOpening boss;boss.reset(false,false,false,false,false,false,false,false,false,false,false,false,false,true);auto &s=const_cast<SarielOpeningState&>(boss.state());s.phase=7;s.arena=3;s.pattern=2;s.health.hp=1;boss.update(true);assert(s.phase==99 && s.checkpoint);}
    pellet_speed=old_speed;Pellets.init();player_initialize();shots_initialize();player_is_hit=false;orb_set_position(10000,10000);
    std::puts("Sariel A4 full ring: all ranks/quotas2..6/cloud/grace/live pools, early bottom rain + shifted19 columns, strict32px safety, unmirrored right angles/Lunatic offscreen origins, full-pool RNG, static vortex/debris cels,601-update stacks/phase8 frozen non-victory boundary passed");
}

void arena4_complete_art_oracle()
{
    const auto pal=read_sariel("sariel-arena4-palette.bin"),birds=read_sariel("BOSS6GR2.GRC"),debris=read_sariel("BOSS6GR1.GRC");
    const auto blocks=test_heap_count,bytes=test_heap_bytes,limit=test_heap_limit,objects=test_obj_count,used=test_obj_used;
    test_heap_limit=bytes+1400000;camera.snap_center();video_bomb_reset();SarielView view;assert(view.begin());IndexedOracle indexed;
    SarielOpening boss;boss.reset(false,false,false,false,false,false,false,false,false,false,false,false,false,true);
    auto &s=const_cast<SarielOpeningState&>(boss.state());s.phase=7;s.arena=3;s.patterns_until_next=6;s.shield=s.dress=0;s.shield_puts=s.dress_puts=8;s.hp_displayed=18;
    rank=RANK_LUNATIC;player_initialize();shots_initialize();invincible=true;orb_set_position(10000,10000);Pellets.init();Pellets.spawn_with_cloud=true;
    Arena4CompleteReference ref;std::vector<u8> ink(320*192);const auto heaps=test_heap_attempts,objs=test_obj_attempts;
    unsigned peak_checks=0,peak_bg=0;size_t peak_dma=0;unsigned cels=0;
    for(int tick=0;tick<=2109;++tick) {
        if(tick && tick<=2104) {
            const auto random=irand_state();CPellets expected=Pellets;ref.tick(expected,3,player_get_state().x_position);irand_restore(random);
            boss.update();boss.update_lasers();if(!s.checkpoint) Pellets.update(true);
        }
        std::fill(ink.begin(),ink.end(),0);
        if(tick && tick<2104) {
            for(const auto &p:ref.common.particles) if(p.alive && p.visible && p.x>=0 && p.x<640 && p.y>=64 && p.y<400) ink[(p.y/2-8)*320+p.x/2]=4;
            for(const auto &b:ref.common.birds) if(b.alive && b.visible) scaled_mask_reference(ink,birds,b.x,b.y,b.cel,15,true);
            for(const auto &d:ref.debris) if(d.visible) {scaled_mask_reference(ink,debris,d.x,d.y,d.cel,7);cels|=1u<<d.cel;}
            auto ray=s;ray.ray_x=ref.common.ray_x;ray.ray_y=ref.common.ray_y;ray.ray_visible=ref.common.ray_visible;scaled_ray_reference(ink,ray);
        }
        auto state=s;state.flash=tick%11==0;const bool bomb=tick%17==0;video_bomb_prepare(bomb,bomb ? 60 : -1,tick*40);
        const int cameras[]={0,1,32,63,64,32};camera.left=cameras[tick%6];const auto before=view.work();const auto dma=test_dma_copy_bytes;const auto random=irand_state();
        canvas_begin_frame();assert(view.compose(state));canvas_buffer_prepare();REG_VCOUNT=192;assert(view.present());indexed.compose(state);indexed.check();
        const auto after=irand_state();assert(!std::memcmp(&random,&after,sizeof(random)));
        for(int y=0;y<192;++y) for(int x=0;x<256;++x) {
            const int color=ink[y*320+camera.left+x];const u16 expected=color ? solid_sariel(pal.data(),color,state.flash,bomb) : 0;
            assert(g_canvas_target[y*256+x]==expected && BG_BMP_RAM(CANVAS_BMP_BLOCK)[y*256+x]==expected && sariel_scenery_pixel(x,y)==indexed.color(x,y,state.flash,bomb));
        }
        if(tick && tick<2104) {peak_checks=std::max(peak_checks,view.work().effect_mask_checks-before.effect_mask_checks);peak_bg=std::max(peak_bg,view.work().background_bytes-before.background_bytes);peak_dma=std::max(peak_dma,test_dma_copy_bytes-dma);}
        assert(!view.work().source_quad_reads && !view.work().background_stage_pixels && test_heap_attempts==heaps && test_obj_attempts==objs);
        const std::vector<u16> frozen(g_canvas_target,g_canvas_target+256*192);const auto work=view.work();canvas_begin_frame();assert(view.compose(state));canvas_buffer_prepare();REG_VCOUNT=192;assert(view.present());
        assert(std::equal(frozen.begin(),frozen.end(),g_canvas_target) && view.work().background_bytes==work.background_bytes);video_bomb_reset();
    }
    assert(cels==63 && peak_checks<=10*256 && peak_bg<=3264 && peak_dma<=32768);
    std::fprintf(stderr,"Sariel A4 full ring moving camera/flash/bomb: mask checks=%u BG=%u DMA=%zu, all6 original GRC cels and frozen VRAM; native background reads0\n",peak_checks,peak_bg,peak_dma);
    view.end();test_heap_limit=limit;camera.snap_center();Pellets.init();
    assert(test_heap_count==blocks && test_heap_bytes==bytes && test_obj_count==objects && test_obj_used==used);
}
