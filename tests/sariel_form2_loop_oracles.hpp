void form2_loop_controller_oracle()
{
    const int once[]={140,153,171,180},twice[]={161,187,223,241},steps[]={32,24,18,16};
    const int old_speed=pellet_speed;
    player_initialize();invincible=true;player_is_hit=false;shots_initialize();orb_set_position(10000,10000);
    for(int difficulty=0;difficulty<4;++difficulty) for(int knob:{-15,0,20}) for(bool cloud:{false,true}) {
        rank=rank_t(difficulty);pellet_speed=knob;initialize_irand(972213+difficulty*71+knob+cloud);
        SarielOpening boss;boss.start_form2(true,false,false,false,false,false,false,false,true);
        Pellets.init();Pellets.spawn_with_cloud=cloud;
        const int cycle=502+once[difficulty]+104+twice[difficulty];
        const int lead=101+once[difficulty]+104+twice[difficulty]+cycle;
        for(int tick=1;tick<=lead;++tick) {
            // A genuine hit on the first return must NOT be reset by the next
            // ring. The first40 following updates retain its grace/flash clock.
            boss.update(tick==lead);assert(!boss.state().checkpoint);Pellets.update(true);
        }
        const auto begin=boss.state();assert(begin.pattern==4 && !begin.frame && begin.form2_loops==1 && begin.health.hp==8);
        assert(boss.form2_review_limit()==-1 && begin.health.invincible && !begin.health.invincibility_frame);
        Form2LeafReference ref;
        for(int i=0;i<30;++i) {const auto &a=begin.leaves[i];ref.p[i]={a.flag,a.x,a.y,a.vx,a.vy,a.cel,a.visible};}
        SarielHorizontalParticle particles[30];std::copy(std::begin(begin.horizontal),std::end(begin.horizontal),particles);
        int r=begin.pulse_r,b=begin.pulse_b,direction=begin.patterns_done,warning=begin.warning_radius;
        int target=begin.spray_target,speed=begin.spray_speed,pass=begin.spray_pass,cues=0;
        bool returning=begin.spray_returning,flash=false;
        const auto sounds=test_effects.size(),stops=test_effect_stops.size();const int score=stage_score;
        for(int tick=1;tick<=3*cycle;++tick) {
            const int within=(tick-1)%cycle+1;
            const int pattern=within<=301 ? 4 : within<=502 ? 5 : within<=502+once[difficulty] ? 6 : within<=606+once[difficulty] ? 7 : 8;
            const int start=pattern==4 ? 0 : pattern==5 ? 301 : pattern==6 ? 502 : pattern==7 ? 502+once[difficulty] : 606+once[difficulty];
            const int f=within-start,length=pattern==4 ? 301 : pattern==5 ? 201 : pattern==6 ? once[difficulty] : pattern==7 ? 104 : twice[difficulty];
            const bool boundary=f==length;const auto previous=boss.state();
            const auto random=irand_state();const auto pool=Pellets;
            if(f%7==0) for(auto &p:particles) if(!p.alive) {
                p={double(irand()%640),0.0,irand()%400,true,false};p.vx=(irand()%2)*12-6;break;
            }
            if(f%2==0) for(auto &p:particles) if(p.alive) {
                p.x+=p.vx;p.vx+=p.vx<0 ? 0.1 : -0.1;
                p.alive=p.x>=0 && p.x<640 && std::abs(p.vx)>=0.5;p.visible=p.alive;
            }
            assert(!ref.tick(f,pattern==4 ? steps[difficulty] : pattern==8 ? 32 : 500));
            if(pattern==6) {
                if(f>=50) {const int last=(f-49)/4*4;warning=last>=4 && last<92 ? last/4*16+32 : -1;}
                if(f>=100) {
                    const int index=f-100,forward=(640+steps[difficulty]-1)/steps[difficulty];
                    const bool back=index>=forward,turn=index==forward-1;const int k=back ? index-forward : index;
                    const int before=back ? 640-k*steps[difficulty] : k*steps[difficulty];
                    Pellets.add_single(320,185,iatan2(215,before-320),112-k*4);
                    target=turn ? 640 : before+(back ? -steps[difficulty] : steps[difficulty]);speed=turn ? 112 : 108-k*4;returning=turn || back;
                }
            } else if(pattern==7) {
                if(f>=50 && f<=100 && f%10==0) ++cues;
                if(f==104) {
                    for(int i=0;i<30+5*difficulty;++i) Pellets.add_single((640/(30+5*difficulty))*i,185,irand()%256,16,PM_GRAVITY,1);
                    ++cues;
                }
            } else if(pattern==8 && f>=80) {
                const auto shot=form2_double_shot(difficulty,f-80);
                Pellets.add_single(320,185,iatan2(215,shot.target-320),shot.speed);
                pass=shot.pass+int(shot.turn);target=shot.turn ? (pass%2 ? 640 : 0) : shot.target+(shot.pass%2 ? -steps[difficulty] : steps[difficulty]);
                speed=shot.turn ? 112 : shot.speed-4;returning=pass%2!=0;
            }
            const int frame=boundary ? 0 : f;
            if(boundary) ++direction;
            if(tick<40) {if(tick%4==2) flash=true;else if(tick%4==0) flash=false;}
            else if(tick>40) flash=false;
            if(frame%10==0) {
                flash=false;
                if(!direction) {if(r<10) ++r;else direction=1;if(b<6) ++b;}
                else {if(r>0) --r;else direction=0;if(b>0) --b;}
            }
            const auto attack_rng=irand_state();const auto spawned=Pellets;
            Pellets.update(true);const auto moved=Pellets;const auto end_rng=irand_state();
            irand_restore(random);Pellets=pool;boss.update();const auto actual=irand_state();const auto &s=boss.state();ref.check(s);
            assert(!std::memcmp(&attack_rng,&actual,sizeof(actual)) && !std::memcmp(&spawned,&Pellets,sizeof(Pellets)));
            const int next=boundary ? (pattern==8 ? 4 : pattern+1) : pattern;
            assert(s.phase==100 && s.pattern==next && s.frame==frame && !s.checkpoint && s.form2_loops==1+tick/cycle);
            assert(s.health.hp==8 && s.hp_displayed==8 && s.health.invincible==(tick<=40) && s.health.invincibility_frame==(tick<=40 ? tick : 0));
            assert(s.flash==flash && s.pulse_r==r && s.pulse_b==b && s.patterns_done==direction && !player_is_hit && stage_score==score);
            assert(s.warning_radius==warning && s.spray_step==steps[difficulty] && s.spray_target==target && s.spray_speed==speed && s.spray_pass==pass && s.spray_returning==returning);
            const bool ray=pattern==7 && f>=50 && f<=103;assert(s.ray_visible==ray);
            if(ray) assert(s.ray_center_y==185 && s.ray_x==(f%2 ? 639 : 0) && s.ray_y==399-((f-50)/2)*8);
            if(pattern==4 && f==1) assert(!std::memcmp(s.leaves,previous.leaves,sizeof(s.leaves)));
            for(int i=0;i<30;++i) {
                const auto &a=s.horizontal[i],&p=particles[i];
                assert(a.x==p.x && a.vx==p.vx && a.y==p.y && a.alive==p.alive && a.visible==p.visible);
            }
            assert(test_effects.size()==sounds+cues && test_effect_stops.size()==stops);
            if(pattern==7 && f>=50 && f<=100 && f%10==0) assert(test_effects.back()==SFX_ATTACK_6);
            if(pattern==7 && f==104) assert(test_effects.back()==SFX_BOSS_DAMAGE);
            Pellets.update(true);const auto after=irand_state();
            assert(!std::memcmp(&end_rng,&after,sizeof(after)) && !std::memcmp(&moved,&Pellets,sizeof(Pellets)));
        }
        assert(boss.state().form2_loops==4 && boss.state().pattern==4 && !boss.state().frame && !boss.state().checkpoint && cues==21 && ref.spawned>0);
        // Real Orb hit after four returns reaches the SAME separate defeat
        // checkpoint, not victory or an attack boundary. No repeat hit score.
        auto &s=const_cast<SarielOpeningState&>(boss.state());s.health.hp=s.hp_displayed=1;s.health.invincible=false;
        orb_set_position(314,104);boss.update();assert(s.phase==101 && s.checkpoint && !s.health.hp && !s.frame && s.form2_loops==4 && stage_score==score+60000);
        const auto frozen=boss;const auto pool=Pellets;const auto random=irand_state();const int final_score=stage_score;
        boss.update(true);boss.update_lasers();const auto after=irand_state();
        assert(!std::memcmp(&frozen,&boss,sizeof(boss)) && !std::memcmp(&pool,&Pellets,sizeof(pool)) && !std::memcmp(&random,&after,sizeof(after)) && stage_score==final_score);
        orb_set_position(10000,10000);
    }
    pellet_speed=old_speed;Pellets.init();player_initialize();invincible=true;player_is_hit=false;shots_initialize();orb_set_position(10000,10000);
    std::puts("Sariel continuous form2:4 ranks/3 speed knobs/clouds, complete lead-in+first ring then3 independent907/946/1000/1027-update repeated rings,4 returns/no attack checkpoints/no health reset, live leaves/particles/pools/RNG/union pulses/hit-grace/21 rain cues, exact4..8 schedule and real Orb HP0-only defeat freeze passed");
}

void form2_loop_render_oracle()
{
    const auto raw=read_sariel("sariel-leaf-native.bin"),splash=read_sariel("BOSS6GR4.GRC");
    const auto source=read_sariel("sariel-form2-source.bin"),palette=read_sariel("sariel-form2-palette.bin");
    const auto blocks=test_heap_count,bytes=test_heap_bytes,objects=test_obj_count,used=test_obj_used;
    const int old_speed=pellet_speed;rank=RANK_LUNATIC;pellet_speed=0;player_initialize();invincible=true;shots_initialize();orb_set_position(10000,10000);
    camera.snap_center();video_bomb_reset();SarielView view;assert(view.begin() && view.begin_form2() && view.enable_form2());
    const auto heaps=test_heap_attempts,objs=test_obj_attempts;initialize_irand(649901);
    SarielOpening boss;boss.start_form2(true,true,true,true,true,true,true,true,true);auto &state=const_cast<SarielOpeningState&>(boss.state());state.pattern=4;state.spray_step=16;
    Pellets.init();Pellets.spawn_with_cloud=false;
    std::vector<u16> resident;size_t peak=0;int checks=0;bool overlap=false;
    for(int tick=1;tick<=3082;++tick) {
        if(tick==3082) {state.health.hp=state.hp_displayed=1;state.health.invincible=false;orb_set_position(314,104);}
        boss.update();if(tick<3082) Pellets.update(true);
        const int within=(tick-1)%1027+1;
        const bool sample=tick==1027 || (tick>1027 && tick<=2054 && (within==1 || within==2 || within==32 || within==301 || within==1027)) ||
            (tick>2054 && (within==1 || within==32 || within==1027));
        if(!sample) continue;
        assert(!state.ray_visible && state.warning_radius==-1);
        for(int cam:{0,32,64}) for(int mode=0;mode<4;++mode) {
            camera.left=cam;auto s=boss.state();s.pulse_r=(tick+cam)%11;s.pulse_b=(tick+cam)%7;s.flash=mode&1;
            for(const auto &p:Pellets.p) if(p.moving) {
                const int x=p.cur_left.v>>4,y=p.cur_top.v>>4;if(x<0 || x>=632 || y<64 || y>=392) continue;
                auto &l=s.leaves[29];l.flag=6;l.x=x*10;l.y=y*10;l.cel=1;l.visible=true;break;
            }
            video_bomb_prepare(mode&2,(mode&2) ? 60 : -1,0);const bool bomb=video_bomb_inverted();
            auto pal=palette;pal[18]=pal[19]=s.pulse_r;pal[20]=s.pulse_b;
            std::vector<bool> touched(320*192),ink(320*192),pellets(256*192);
            for(const auto &p:s.horizontal) if(p.alive && p.visible) {
                int left=int(p.x);if((left&7)==7) left-=7;
                air_particle_reference(touched,source,left,p.y);
            }
            for(const auto &l:s.leaves) if(l.visible) {
                const int size=l.cel<3 ? 4 : 16,offset=l.cel<3 ? 0 : -12;
                const int x=l.x/10+offset,y=l.y/10+offset,left=x/2-int(x<0 && x%2!=0),top=y/2-int(y<0 && y%2!=0)-8;
                for(int dy=0;dy<size;++dy) for(int dx=0;dx<size;++dx) {
                    bool covered=false;
                    for(int sy=0;sy<2;++sy) for(int sx=0;sx<2;++sx) {
                        const int bit=dx*2+sx,row=dy*2+sy;
                        covered|=l.cel<3 ? bool(raw[l.cel*8+row]&(128>>bit)) : bool(splash[64+(l.cel-3)*128+row*4+bit/8]&(128>>(bit%8)));
                    }
                    if(covered && left+dx>=0 && left+dx<320 && top+dy>=24 && top+dy<192) ink[(top+dy)*320+left+dx]=true;
                }
            }
            const bool mask[16]={0,1,1,0,1,1,1,1,1,1,1,1,0,1,1,0};
            for(const auto &p:Pellets.p) if(p.moving) {
                assert(!p.decay_frame && !p.cloud_frame && !p.cloud_released);
                const int x=p.cur_left.v>>4,y=p.cur_top.v>>4,left=x/2-int(x<0 && x%2!=0)-cam,top=y/2-int(y<0 && y%2!=0)-8;
                for(int dy=0;dy<4;++dy) for(int dx=0;dx<4;++dx) if(mask[dy*4+dx])
                    if(left+dx>=0 && left+dx<256 && top+dy>=24 && top+dy<192) pellets[(top+dy)*256+left+dx]=true;
            }
            const auto random=irand_state();const auto dma=test_dma_copy_bytes;
            canvas_begin_frame();assert(view.compose(s));pellet_render_frame();canvas_buffer_prepare();REG_VCOUNT=192;assert(view.present());const auto after=irand_state();
            assert(!std::memcmp(&random,&after,sizeof(after)));
            if(resident.empty()) resident.assign(BG_BMP_RAM(4),BG_BMP_RAM(4)+65536);
            else {assert(std::equal(resident.begin(),resident.end(),BG_BMP_RAM(4)));peak=std::max(peak,test_dma_copy_bytes-dma);}
            assert(!view.work().form2_pixels && view.work().form2_upload_bytes==320*212 && REG_WININ==0x1919);
            const auto white=solid_sariel(pal.data(),7,s.flash,bomb);
            for(int y=0;y<192;++y) for(int x=0;x<256;++x) {
                const u16 expected=pellets[y*256+x] ? 0xffff : ink[y*320+x+cam] ? white : touched[y*320+x+cam] ? solid_sariel(pal.data(),4,s.flash,bomb) : 0;
                overlap|=pellets[y*256+x] && ink[y*320+x+cam];
                assert(g_canvas_target[y*256+x]==expected && BG_BMP_RAM(CANVAS_BMP_BLOCK)[y*256+x]==expected);
            }
            assert(test_heap_attempts==heaps && test_obj_attempts==objs);++checks;
        }
    }
    assert(state.phase==101 && state.checkpoint && state.form2_loops==3 && checks==120 && peak<=60000 && overlap);
    view.end();video_bomb_reset();camera.snap_center();pellet_speed=old_speed;Pellets.init();orb_set_position(10000,10000);
    assert(test_heap_count==blocks && test_heap_bytes==bytes && test_obj_count==objects && test_obj_used==used);
    std::fprintf(stderr,"Sariel repeated form2 pixels: %d live1st/2nd/3rd return+dense continuation+HP0 fixtures, original masks/Air/white-pellet layers+overlap/flash+pulse+bomb/3 cameras/HUD cleanup, static indexed background/0 combat RGB scans+uploads/no heap or OBJ leases; peak effects DMA=%zu passed\n",checks,peak);
}
