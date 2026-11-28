// Source graph_r_line: closed-form reference points, grouped into VRAM bytes;
// unlike a generic DS line, non-axis lines deliberately omit the final group.
void arena3_source_spawn(ShootoutLaser &l,int x,int y,int target,int speed,int target_y,int moveout,int width)
{
    if(l.alive) return;
    l={};l.start_x=x*256;l.start_y=y*256;
    const int angle=iatan2(target_y-y,target-x);l.step_x=Cos8(angle);l.step_y=Sin8(angle);
    l.speed=speed/8;l.moveout_age=moveout;l.width=width;l.alive=true;
}
void arena3_source_advance(ShootoutLaser &l)
{
    if(!l.alive) return;
    if(l.age<l.moveout_age) l.length+=l.speed;
    else {
        int previous_x=l.start_x>>8,previous_y=l.start_y>>8;
        for(int i=0;i<l.speed;++i) {
            if(previous_x/8!=(l.start_x>>11) || previous_y!=(l.start_y>>8)) {
                previous_x=l.start_x>>8;previous_y=l.start_y>>8;
                if(previous_x<0 || previous_x>638 || previous_y<64 || previous_y>399) break;
            }
            l.start_x+=l.step_x;l.start_y+=l.step_y;
        }
        if(l.start_x<0 || l.start_x>=640*256 || l.start_y<64*256 || l.start_y>=400*256) {l.alive=false;return;}
    }
    ++l.age;
}
void arena3_assert_laser(const ShootoutLaser &a,const ShootoutLaser &b)
{
    assert(a.alive==b.alive && a.damaging==b.damaging && a.start_x==b.start_x && a.start_y==b.start_y);
    assert(a.step_x==b.step_x && a.step_y==b.step_y && a.speed==b.speed && a.width==b.width);
    assert(a.age==b.age && a.moveout_age==b.moveout_age && a.length==b.length);
}

void arena3_laser_controller_oracle()
{
    player_initialize();shots_initialize();invincible=true;orb_set_position(10000,10000);
    for(int difficulty=0;difficulty<4;++difficulty) for(int target:{0,100,320,608}) for(bool blocked:{false,true}) {
        rank=rank_t(difficulty);initialize_irand(172500+difficulty*13+target);
        SarielOpening boss;boss.reset(false,false,false,false,false,false,true);
        auto &s=const_cast<SarielOpeningState&>(boss.state());s.phase=5;s.arena=2;s.patterns_until_next=3;s.hp_displayed=18;
        ShootoutLaser expected[10]{};SarielWavyParticle particles[30]{};
        int emitter_x=0,emitter_y=0,vx=0,vy=0,first=0,ray_x=0,ray_y=0;bool visible=false;
        const int speeds[]={60,64,68,72};const auto sounds=test_effects.size();int cues=0;
        for(int f=1;f<=301;++f) {
            auto &player=const_cast<PlayerState&>(player_get_state());player.x_position=(target+f*13)%609;
            const auto before=irand_state();
            if(f%7==0) for(auto &p:particles) if(!p.alive) {p={irand()%640,400,0,true,false};break;}
            if(f%2==0) for(auto &p:particles) if(p.alive) {--p.y;++p.age;p.alive=p.age<100;p.visible=p.alive;}
            const auto expected_random=irand_state();irand_restore(before);
            if(f==50 || f==100 || f==150 || f==200) {
                const int slot=f/50-1,xs[]={460,180,608,24},ys[]={120,120,164,164};
                int tx=player.x_position;if(f==50) first=tx;else if(f==100) tx=639-first;
                emitter_x=xs[slot];emitter_y=ys[slot];
                const int a=iatan2(400-emitter_y,tx-emitter_x);vx=(16*Cos8(a))>>8;vy=(16*Sin8(a))>>8;
                if(blocked && f==50) {
                    // A live slot is not replaced, but the source cue and ray
                    // initialization still happen. Use a real pre-existing ray.
                    arena3_source_spawn(s.lasers[0],300,150,player.x_position,64);expected[0]=s.lasers[0];
                }
                arena3_source_spawn(expected[slot],emitter_x,emitter_y,tx,speeds[difficulty]);++cues;
            } else if(f>50 && f<250) {
                ray_x=emitter_x;ray_y=emitter_y;visible=ray_x>=0 && ray_x<640 && ray_y>=0 && ray_y<400;
                emitter_x+=vx;emitter_y+=vy;
            }
            boss.update();const auto actual_random=irand_state();
            assert(!std::memcmp(&expected_random,&actual_random,sizeof(actual_random)));
            assert(s.ray_visible==visible && s.ray_x==ray_x && s.ray_y==ray_y);
            for(int i=0;i<30;++i) {
                const auto &a=particles[i],&b=s.wavy_particles[i];assert(a.x==b.x && a.y==b.y && a.age==b.age && a.alive==b.alive && a.visible==b.visible);
            }
            for(int i=0;i<10;++i) arena3_assert_laser(s.lasers[i],expected[i]);
            assert(test_effects.size()==sounds+unsigned(cues));
            for(int i=0;i<cues;++i) assert(test_effects[sounds+i]==6);
            assert(s.phase==5 && s.arena==2 && s.frame==(f==301 ? 0 : f) && s.pattern==(f==301) && s.patterns_done==(f==301));
            assert(s.checkpoint==(f==301) && s.health.hp==18 && s.hp_displayed==18);
            assert(s.shield_puts==f/10 && s.dress_puts==f/15 && !s.wand);
            boss.update_lasers();if(f<301) for(auto &l:expected) arena3_source_advance(l);
            for(int i=0;i<10;++i) arena3_assert_laser(s.lasers[i],expected[i]);
        }
        assert(cues==4);const auto frozen=boss;boss.update(true);boss.update_lasers();assert(!std::memcmp(&frozen,&boss,sizeof(boss)));
    }
    for(int quota=1;quota<=6;++quota) for(bool grace:{false,true}) {
        SarielOpening boss;boss.reset(true,true,true,true,true,true,true);auto &s=const_cast<SarielOpeningState&>(boss.state());
        s.phase=5;s.arena=2;s.frame=300;s.patterns_until_next=quota;s.health.invincible=grace;
        boss.update();assert(s.checkpoint && !s.frame && s.phase==(quota==1 && !grace ? 6 : 5));
        assert(s.pattern==(quota==1 && !grace ? 0 : 1));
    }
    {
        SarielOpening boss;boss.reset(true,true,true,true,true,true,true);auto &s=const_cast<SarielOpeningState&>(boss.state());
        s.phase=5;s.arena=2;s.frame=300;s.patterns_until_next=1;s.health.invincible=true;s.health.invincibility_frame=40;
        boss.update();assert(s.phase==6 && s.checkpoint && !s.health.invincible); // expiry before quota gate
    }
    {
        SarielOpening boss;boss.reset(true,true,true,true,true,true,true);auto &s=const_cast<SarielOpeningState&>(boss.state());
        s.phase=5;s.arena=2;s.frame=49;s.patterns_until_next=3;const auto sounds=test_effects.size();
        boss.update(true);assert(s.health.hp==17 && s.health.invincible && s.lasers[0].alive);
        assert(test_effects.size()==sounds+2 && test_effects[sounds]==SFX_ATTACK_6 && test_effects[sounds+1]==SFX_BOSS_DAMAGE);
    }
    {
        SarielOpening boss;boss.reset(true,true,true,true,true,true,true);auto &s=const_cast<SarielOpeningState&>(boss.state());
        s.phase=5;s.arena=2;s.frame=6;s.patterns_until_next=3;
        for(auto &p:s.wavy_particles) p={639,301,99,true,true};
        const auto before=irand_state();boss.update();const auto after=irand_state();assert(!std::memcmp(&before,&after,sizeof(before)));
        boss.update();for(const auto &p:s.wavy_particles) assert(!p.alive && !p.visible && p.age==100 && p.y==300);
    }
    SarielOpening lethal;lethal.reset(true,true,true,true,true,true,true);auto &s=const_cast<SarielOpeningState&>(lethal.state());
    s.phase=5;s.arena=2;s.health.hp=1;s.patterns_until_next=3;lethal.update(true);assert(s.checkpoint && s.phase==99 && !s.health.hp);
    for(int difficulty=0;difficulty<4;++difficulty) for(int target:{0,320,608}) {
        rank=rank_t(difficulty);SarielOpening boss;boss.reset(true,true,true,true,true,true,true);auto &state=const_cast<SarielOpeningState&>(boss.state());
        state.phase=5;state.arena=2;state.frame=49;state.patterns_until_next=3;
        const_cast<PlayerState&>(player_get_state()).x_position=target;boss.update();
        ShootoutLaser expected=state.lasers[0];invincible=false;
        for(int tick=0;tick<130;++tick) {
            auto &p=const_cast<PlayerState&>(player_get_state());p.x_position=(tick*29)%609;p.y_position=player_top-(tick%2)*24;
            arena3_source_advance(expected);bool hit=false;
            arena3_source_laser_groups(expected,[&](int left,int y,unsigned) {hit|=y>player_top+8 && p.x_position+4<=left && p.x_position+24>left;});
            player_is_hit=false;boss.update_lasers();assert(player_is_hit==hit);
            arena3_assert_laser(state.lasers[0],expected);
        }
        invincible=true;
    }
    player_is_hit=false;player_initialize();orb_set_position(10000,10000);
    std::puts("Sariel A3 lasers: four ranks/moving targets/live-slot refusal, exact snapshot+mirror origins/speeds/cues, independent Q8 extension/moveout/clipping/player hits, integer pre-move spawn rays,301-frame boundary/quota/grace/lethal and wavy particle RNG/ages/full-pool checks passed");
}

void arena3_complete_art_oracle()
{
    const auto raw=read_sariel("sariel-arena3.bin"),pal=read_sariel("sariel-arena3-palette.bin"),shield=read_sariel("BOSS6_1.BOS"),dress=read_sariel("BOSS6_3.BOS");
    auto page=raw;bos_source(page,dress,0,280,192);std::vector<u8> covered(320*192),beams(320*192);
    const auto blocks=test_heap_count,bytes=test_heap_bytes,limit=test_heap_limit,objects=test_obj_count,used=test_obj_used;
    test_heap_limit=bytes+1400000;camera.snap_center();SarielView view;assert(view.begin());IndexedOracle indexed;
    const auto heaps=test_heap_attempts,objs=test_obj_attempts;
    SarielOpening boss;boss.reset(true,true,true,true,true,true,true,false,false,true);auto &s=const_cast<SarielOpeningState&>(boss.state());
    s.phase=5;s.arena=2;s.pattern=0;s.patterns_done=0;
    s.patterns_until_next=6;s.shield=s.dress=0;s.shield_puts=s.dress_puts=8;
    rank=RANK_NORMAL;player_initialize();shots_initialize();invincible=true;orb_set_position(10000,10000);
    Pellets.init();Pellets.spawn_with_cloud=true;const int active_ticks=1493;
    unsigned peak_fx=0,peak_ray=0,peak_bg=0;size_t peak_dma=0;
    for(int tick=0;tick<=active_ticks+9;++tick) {
        if(tick && tick<=active_ticks) {
            if(tick==1453) {s.health.invincible=true;s.health.invincibility_frame=0;}
            const int f=s.frame+1;
            const_cast<PlayerState&>(player_get_state()).x_position=(tick*19)%609;
            boss.update();if(f%10==0) bos_source(page,shield,f%40/10,304,144);if(f%15==0) bos_source(page,dress,f%60/15,280,192);
            boss.update_lasers();
            if(!s.checkpoint) Pellets.update(true);
        }
        if(tick>active_ticks) {
            const int ends[][2]={{320,399},{0,120},{639,120},{0,399},{639,0},{321,121},{319,119},{320,120},{320,0}};
            s.ray_visible=true;s.ray_x=ends[tick-active_ticks-1][0];s.ray_y=ends[tick-active_ticks-1][1];
            for(int i=0;i<30;++i) s.wavy_particles[i]={i%2 ? 639 : 635,397+i%3,64,true,true};
        }
        std::fill(covered.begin(),covered.end(),0);std::fill(beams.begin(),beams.end(),0);
        scaled_flame_reference(covered,page,s);scaled_ray_reference(covered,s);
        for(const auto &l:s.lasers) arena3_source_laser_groups(l,[&](int left,int y,unsigned bits) {
            if(y<64 || y>=400) return;
            for(int bit=0;bit<16;++bit) if(bits&(0x8000>>bit)) {const int x=(left&~7)+bit;if(x>=0 && x<640) beams[(y/2-8)*320+x/2]=1;}
        });
        auto state=s;state.flash=tick%11==0;const bool bomb=tick%17==0;video_bomb_prepare(bomb,bomb ? 60 : -1,tick*40);
        const int cameras[]={0,1,32,63,64};camera.left=cameras[tick%5];const auto random=irand_state();const auto before=view.work();const auto dma=test_dma_copy_bytes;
        canvas_begin_frame();assert(view.compose(state));canvas_buffer_prepare();REG_VCOUNT=192;assert(view.present());
        const int shake=state.shake+video_bomb_shake();
        for(int id:{g_bg_id_background,g_bg_id_canvas,g_bg_id_tiles}) assert(test_bgs[id].y==-shake);
        indexed.compose(state);indexed.check();const auto after=irand_state();assert(!std::memcmp(&random,&after,sizeof(random)));
        for(int y=0;y<192;++y) for(int x=0;x<256;++x) {
            const int at=y*320+camera.left+x,ink=beams[at] ? 7 : covered[at];
            const u16 expected=ink ? solid_sariel(pal.data(),ink,state.flash,bomb) : 0;
            assert(g_canvas_target[y*256+x]==expected && BG_BMP_RAM(CANVAS_BMP_BLOCK)[y*256+x]==expected && sariel_scenery_pixel(x,y)==indexed.color(x,y,state.flash,bomb));
        }
        if(tick && tick<=active_ticks) {
            peak_fx=std::max(peak_fx,view.work().arena3_pixels-before.arena3_pixels);
            peak_ray=std::max(peak_ray,view.work().arena3_ray_samples-before.arena3_ray_samples);
            peak_bg=std::max(peak_bg,view.work().background_bytes-before.background_bytes);peak_dma=std::max(peak_dma,test_dma_copy_bytes-dma);
        }
        assert(!view.work().background_stage_pixels && test_heap_attempts==heaps && test_obj_attempts==objs);
        assert(view.work().source_quad_reads-before.source_quad_reads<=30); // Air mask only, never a per-ray-pixel background lookup
        const auto frozen=view.work();canvas_begin_frame();assert(view.compose(state));canvas_buffer_prepare();REG_VCOUNT=192;assert(view.present());
        assert(view.work().background_bytes==frozen.background_bytes && view.work().background_index_pixels==frozen.background_index_pixels);
        video_bomb_reset();
    }
    std::fprintf(stderr,"Sariel A3 complete+grace moving-camera/flash/bomb/shake: peak solid particles=%u DS ray samples=%u BG bytes=%u DMA=%zu; no particle/ray background blending\n",peak_fx,peak_ray,peak_bg,peak_dma);
    assert(peak_fx<=30 && peak_ray<=161 && peak_bg<=3264 && peak_dma<=32768);
    view.end();test_heap_limit=limit;camera.snap_center();Pellets.init();
    assert(test_heap_count==blocks && test_heap_bytes==bytes && test_obj_count==objects && test_obj_used==used);
    std::puts("Sariel A3 pixels: independent solid1px flame/Air mask and DS-resolution rays, source white8px laser masks, palette/flash/bomb/camera/BOS/frozen/heap work caps passed");
}
