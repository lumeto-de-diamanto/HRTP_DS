// Literal closed-form shot schedule, independent of controller advancement.
// Forward excludes640; backward includes0 only for ranks whose step divides640.
Form2DoubleShot form2_double_shot(int difficulty,int shot)
{
    const int steps[]={32,24,18,16},step=steps[difficulty];
    const int forward=(640+step-1)/step,backward=640/step+1,cycle=forward+backward;
    const int within=shot%cycle,pass=(shot/cycle)*2+int(within>=forward);
    const int index=within>=forward ? within-forward : within;
    return {pass,index,pass%2 ? 640-index*step : index*step,112-4*index,
        index+1==(pass%2 ? backward : forward)};
}

void form2_double_controller_oracle()
{
    const int first_ends[]={140,153,171,180},ends[]={161,187,223,241},counts[]={82,108,144,162},steps[]={32,24,18,16};
    const int old_speed=pellet_speed;
    player_initialize();shots_initialize();orb_set_position(10000,10000);invincible=true;
    for(int difficulty=0;difficulty<4;++difficulty) for(int knob:{-15,0,20}) for(bool cloud:{false,true}) {
        rank=rank_t(difficulty);pellet_speed=knob;initialize_irand(843201+difficulty*39+knob+cloud);
        SarielOpening boss;boss.start_form2(true,cloud,true); // double implies rain even if rain=false
        Pellets.init();Pellets.spawn_with_cloud=cloud;
        const int lead=101+first_ends[difficulty]+104;
        for(int tick=1;tick<=lead;++tick) {boss.update();assert(!boss.state().checkpoint);Pellets.update(true);}
        const auto begin=boss.state();assert(begin.pattern==3 && !begin.frame && !begin.ray_visible);
        assert(begin.warning_radius==(difficulty==0 ? 384 : -1)); // Easy's first spray ends before the final ring erase
        SarielHorizontalParticle particles[30];std::copy(std::begin(begin.horizontal),std::end(begin.horizontal),particles);
        int r=begin.pulse_r,b=begin.pulse_b,direction=begin.patterns_done,shots=0;
        const auto sounds=test_effects.size(),stops=test_effect_stops.size();
        for(int f=1;f<=ends[difficulty];++f) {
            const auto random=irand_state();const auto pool=Pellets;
            if(f%7==0) for(auto &p:particles) if(!p.alive) {
                p={double(irand()%640),0.0,irand()%400,true,false};p.vx=(irand()%2)*12-6;break;
            }
            if(f%2==0) for(auto &p:particles) if(p.alive) {
                p.x+=p.vx;p.vx+=p.vx<0 ? 0.1 : -0.1;
                p.alive=p.x>=0 && p.x<640 && std::abs(p.vx)>=0.5;p.visible=p.alive;
            }
            if(f>=80) {
                const auto shot=form2_double_shot(difficulty,f-80);
                Pellets.add_single(320,185,iatan2(215,shot.target-320),shot.speed);++shots;
            }
            const int frame=f==ends[difficulty] ? 0 : f;
            if(!frame) ++direction;
            if(frame%10==0) {
                if(!direction) {if(r<10) ++r;else direction=1;if(b<6) ++b;}
                else {if(r>0) --r;else direction=0;if(b>0) --b;}
            }
            const auto spawn_rng=irand_state();const auto spawned=Pellets;
            if(frame) Pellets.update(true);
            const auto moved=Pellets;const auto end_rng=irand_state();
            irand_restore(random);Pellets=pool;boss.update();const auto actual_rng=irand_state();const auto &s=boss.state();
            assert(!std::memcmp(&spawn_rng,&actual_rng,sizeof(actual_rng)) && !std::memcmp(&spawned,&Pellets,sizeof(Pellets)));
            assert(s.frame==frame && s.pattern==(frame ? 3 : 4) && s.checkpoint==!frame && s.phase==100 && s.health.hp==9);
            assert(s.pulse_r==r && s.pulse_b==b && s.patterns_done==direction && !s.flash && s.warning_radius==begin.warning_radius && !s.ray_visible);
            for(const auto &d:s.rain_debris) assert(!d.visible);
            if(f<80) assert(s.spray_target==begin.spray_target && s.spray_speed==begin.spray_speed && s.spray_step==begin.spray_step && !s.spray_pass);
            else {
                const auto shot=form2_double_shot(difficulty,f-80);const int pass=shot.pass+int(shot.turn);
                const int target=shot.turn ? (pass%2 ? 640 : 0) : shot.target+(shot.pass%2 ? -steps[difficulty] : steps[difficulty]);
                assert(s.spray_step==steps[difficulty] && s.spray_pass==pass && s.spray_target==target);
                assert(s.spray_speed==(shot.turn ? 112 : shot.speed-4) && s.spray_returning==bool(pass%2));
            }
            for(int i=0;i<30;++i) {
                const auto &a=s.horizontal[i],&p=particles[i];
                assert(a.x==p.x && a.vx==p.vx && a.y==p.y && a.alive==p.alive && a.visible==p.visible);
            }
            assert(test_effects.size()==sounds && test_effect_stops.size()==stops);
            if(frame) Pellets.update(true);
            const auto after=irand_state();assert(!std::memcmp(&end_rng,&after,sizeof(after)) && !std::memcmp(&moved,&Pellets,sizeof(Pellets)));
        }
        assert(shots==counts[difficulty] && boss.state().spray_pass==4 && boss.state().spray_target==0 && boss.state().spray_speed==112);
        const auto frozen=boss;const auto random=irand_state();boss.update(true);boss.update_lasers();const auto after=irand_state();
        assert(!std::memcmp(&frozen,&boss,sizeof(boss)) && !std::memcmp(&random,&after,sizeof(after)));
    }
    // Every attempted shot is independently checked with empty, full, one-free
    // and pending-cloud pools; horizontal RNG is suppressed, not bypassed.
    for(int difficulty=0;difficulty<4;++difficulty) for(int knob:{-15,0,20}) for(bool cloud:{false,true})
    for(int occupied=0;occupied<4;++occupied) for(int shot_id=0;shot_id<counts[difficulty];++shot_id) {
        rank=rank_t(difficulty);pellet_speed=knob;Pellets.init();Pellets.spawn_with_cloud=cloud;
        for(int slot=0;slot<100;++slot) {
            auto &p=Pellets.p[slot];p.moving=occupied==1 || (occupied==2 && slot!=71);p.cloud_frame=occupied==3 ? 3 : 0;
            p.sling_direction=slot%3;p.angle=255;
        }
        SarielOpening boss;boss.start_form2(true,true,true);auto &s=const_cast<SarielOpeningState&>(boss.state());
        const auto shot=form2_double_shot(difficulty,shot_id);
        s.pattern=3;s.frame=79+shot_id;s.spray_pass=shot.pass;s.spray_target=shot.target;s.spray_speed=shot.speed;s.spray_step=steps[difficulty];
        if(!shot_id) {s.spray_pass=3;s.spray_target=99;s.spray_speed=-999;s.spray_step=1;}
        for(auto &p:s.horizontal) p={320.0,6.0,120,true,true};
        const auto random=irand_state();const auto pool=Pellets;const auto sounds=test_effects.size();boss.update();const auto after=irand_state();
        assert(!std::memcmp(&random,&after,sizeof(after)) && test_effects.size()==sounds);
        const int chosen=occupied==0 ? 0 : occupied==2 ? 71 : -1;
        for(int slot=0;slot<100;++slot) {
            const auto &p=Pellets.p[slot],&old=pool.p[slot];
            if(slot!=chosen) {assert(!std::memcmp(&p,&old,sizeof(p)));continue;}
            const int base=shot.speed+6*difficulty,speed=std::max(16,base+(knob*base)/40),angle=iatan2(215,shot.target-320);
            assert(p.moving==!cloud && p.cloud_frame==(cloud ? 1 : 0) && !p.cloud_released);
            assert(p.cur_left.v==320*16 && p.cur_top.v==185*16 && p.prev_left.v==p.cur_left.v && p.prev_top.v==p.cur_top.v);
            assert(p.angle==angle && p.velocity.x.v==((speed*Cos8(angle))>>8) && p.velocity.y.v==((speed*Sin8(angle))>>8));
            assert(p.motion_type==PM_REGULAR && !p.speed.v && p.from_group==PG_NONE && !p.decay_frame && p.sling_direction==old.sling_direction);
        }
        assert(s.checkpoint==(shot_id==counts[difficulty]-1) && s.pattern==(s.checkpoint ? 4 : 3));
    }
    // Hits do not gate turns/final reset. At frame80 and reset frame0, the
    // source palette pulse still overrides a simultaneous (even lethal) flash.
    for(int difficulty=0;difficulty<4;++difficulty) for(int f:{80,ends[difficulty]}) for(bool lethal:{false,true}) {
        rank=rank_t(difficulty);Pellets.init();SarielOpening boss;boss.start_form2(true,true,true);
        auto &s=const_cast<SarielOpeningState&>(boss.state());const auto shot=form2_double_shot(difficulty,f-80);
        s.pattern=3;s.frame=f-1;s.spray_pass=shot.pass;s.spray_target=shot.target;s.spray_speed=shot.speed;s.spray_step=steps[difficulty];
        s.health.hp=lethal ? 1 : 9;s.pulse_r=5;s.pulse_b=3;s.patterns_done=0;
        boss.update(true);assert(s.health.hp==(lethal ? 0 : 8) && !s.flash && s.phase==(lethal ? 101 : 100));
        assert(s.checkpoint==(lethal || f==ends[difficulty]));
        if(f==ends[difficulty]) assert(s.pattern==4 && !s.frame && s.spray_pass==4 && s.spray_target==0 && s.spray_speed==112 && s.pulse_r==4 && s.pulse_b==2);
    }
    pellet_speed=old_speed;Pellets.init();shots_initialize();orb_set_position(10000,10000);
    std::puts("Sariel form2 double spray:4 ranks/3 speed knobs/clouds, real rain handoff+161/187/223/241 updates,82/108/144/162 shots/4 exact turns including final reset, zero+negative base speeds, every shot/empty+full+one-slot+pending pools, live RNG/particles/projectiles/pulse/hit clocks, silent cues and frozen non-victory leaf limit passed");
}

void form2_double_render_oracle()
{
    const auto source=read_sariel("sariel-form2-source.bin"),palette=read_sariel("sariel-form2-palette.bin");
    const auto blocks=test_heap_count,bytes=test_heap_bytes,objects=test_obj_count,used=test_obj_used;
    const int old_speed=pellet_speed;pellet_speed=0;rank=RANK_LUNATIC;
    camera.snap_center();video_bomb_reset();SarielView view;assert(view.begin() && view.begin_form2() && view.enable_form2());
    const auto heaps=test_heap_attempts,objs=test_obj_attempts;
    SarielOpening boss;boss.start_form2(true,true,true);const_cast<SarielOpeningState&>(boss.state()).pattern=3;Pellets.init();Pellets.spawn_with_cloud=false;
    std::vector<u16> resident;size_t peak=0;int checks=0;
    for(int f=1;f<=241;++f) {
        boss.update();if(f<241) Pellets.update(true);
        if(f!=79 && f!=80 && f!=120 && f!=160 && f!=200 && f!=241) continue;
        for(int cam:{0,32,64}) for(int state=0;state<4;++state) {
            camera.left=cam;auto s=boss.state();s.flash=state&1;s.pulse_r=f%11;s.pulse_b=f%7;
            video_bomb_prepare(state&2,(state&2) ? 60 : -1,0);const bool bomb=video_bomb_inverted();
            auto pal=palette;pal[18]=pal[19]=s.pulse_r;pal[20]=s.pulse_b;
            std::vector<bool> touched(320*192),pellets(256*192);
            for(const auto &p:s.horizontal) if(p.alive && p.visible) {
                int left=int(p.x);if((left&7)==7) left-=7;
                air_particle_reference(touched,source,left,p.y);
            }
            // Approved4x4 intact pellet silhouette; no new sprite/colour path.
            const bool mask[16]={0,1,1,0,1,1,1,1,1,1,1,1,0,1,1,0};
            for(const auto &p:Pellets.p) if(p.moving) {
                assert(!p.decay_frame && !p.cloud_frame && !p.cloud_released);
                const int wx=p.cur_left.v>>4,wy=p.cur_top.v>>4;
                const int left=wx/2-int(wx<0 && wx%2!=0)-cam,top=wy/2-int(wy<0 && wy%2!=0)-8;
                for(int dy=0;dy<4;++dy) for(int dx=0;dx<4;++dx) if(mask[dy*4+dx]) {
                    const int x=left+dx,y=top+dy;if(x>=0 && x<256 && y>=24 && y<192) pellets[y*256+x]=true;
                }
            }
            const auto random=irand_state();const auto dma=test_dma_copy_bytes;
            canvas_begin_frame();assert(view.compose(s));pellet_render_frame();canvas_buffer_prepare();REG_VCOUNT=192;assert(view.present());
            const auto after=irand_state();assert(!std::memcmp(&random,&after,sizeof(after)));
            if(resident.empty()) resident.assign(BG_BMP_RAM(4),BG_BMP_RAM(4)+65536);
            else {assert(std::equal(resident.begin(),resident.end(),BG_BMP_RAM(4)));peak=std::max(peak,test_dma_copy_bytes-dma);}
            assert(!view.work().form2_pixels && view.work().form2_upload_bytes==320*212);
            for(int y=0;y<192;++y) for(int x=0;x<256;++x) {
                const u16 expected=pellets[y*256+x] ? 0xffff : touched[y*320+x+cam] ? solid_sariel(pal.data(),4,s.flash,bomb) : 0;
                assert(g_canvas_target[y*256+x]==expected && BG_BMP_RAM(CANVAS_BMP_BLOCK)[y*256+x]==expected);
            }
            assert(test_heap_attempts==heaps && test_obj_attempts==objs && test_bgs[3].type==BgType_Bmp8 && REG_WININ==0x1919);
            ++checks;
        }
    }
    assert(peak<=60000);view.end();video_bomb_reset();camera.snap_center();pellet_speed=old_speed;Pellets.init();
    assert(test_heap_count==blocks && test_heap_bytes==bytes && test_obj_count==objects && test_obj_used==used);
    std::fprintf(stderr,"Sariel form2 double pixels: %d live launch/turn/final frames, independent pellet silhouette+Air composition/flash+pulse+bomb/3 cameras/HUD+erase cleanup, static indexed background/0 combat RGB scans+uploads/no heap or OBJ leases; peak effects DMA=%zu passed\n",checks,peak);
}
