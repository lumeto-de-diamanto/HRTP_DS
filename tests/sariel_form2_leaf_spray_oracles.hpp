void form2_leaf_spray_controller_oracle()
{
    const int ends[]={140,153,171,180},twice[]={161,187,223,241},steps[]={32,24,18,16};
    const int old_speed=pellet_speed;
    player_initialize();invincible=true;player_is_hit=false;shots_initialize();orb_set_position(10000,10000);
    bool retained=false,moved_leaf=false;
    for(int difficulty=0;difficulty<4;++difficulty) for(int knob:{-15,0,20}) for(bool cloud:{false,true}) {
        rank=rank_t(difficulty);pellet_speed=knob;initialize_irand(621803+difficulty*113+knob+cloud);
        SarielOpening boss;boss.start_form2(true,false,false,false,false,true);Pellets.init();Pellets.spawn_with_cloud=cloud;
        const int lead=101+ends[difficulty]+104+twice[difficulty];
        for(int tick=1;tick<=lead;++tick) {boss.update();assert(!boss.state().checkpoint);Pellets.update(true);}
        const auto begin=boss.state();assert(begin.pattern==4 && !begin.frame);
        SarielHorizontalParticle particles[30];std::copy(std::begin(begin.horizontal),std::end(begin.horizontal),particles);
        Form2LeafReference ref;int r=begin.pulse_r,b=begin.pulse_b,direction=begin.patterns_done,shots=0;
        const auto sounds=test_effects.size(),stops=test_effect_stops.size();
        const int limit=502+ends[difficulty];
        for(int tick=1;tick<=limit;++tick) {
            const int pattern=tick<=301 ? 4 : tick<=502 ? 5 : 6;
            const int f=pattern==4 ? tick : pattern==5 ? tick-301 : tick-502;
            const bool boundary=tick==301 || tick==502 || tick==limit;
            const auto previous=boss.state();const auto random=irand_state();const auto pool=Pellets;
            if(f%7==0) for(auto &p:particles) if(!p.alive) {
                p={double(irand()%640),0.0,irand()%400,true,false};p.vx=(irand()%2)*12-6;break;
            }
            if(f%2==0) for(auto &p:particles) if(p.alive) {
                p.x+=p.vx;p.vx+=p.vx<0 ? 0.1 : -0.1;
                p.alive=p.x>=0 && p.x<640 && std::abs(p.vx)>=0.5;p.visible=p.alive;
            }
            assert(!ref.tick(f,pattern==4 ? steps[difficulty] : 500)); // BEFORE spray
            if(pattern==6 && f>=100) {
                const int index=f-100,forward=(640+steps[difficulty]-1)/steps[difficulty];
                const bool returning=index>=forward;const int k=returning ? index-forward : index;
                const int target=returning ? 640-k*steps[difficulty] : k*steps[difficulty];
                Pellets.add_single(320,185,iatan2(215,target-320),112-4*k);++shots;
            }
            const int out=boundary ? 0 : f;
            if(boundary) ++direction;
            if(out%10==0) {
                if(!direction) {if(r<10) ++r;else direction=1;if(b<6) ++b;}
                else {if(r>0) --r;else direction=0;if(b>0) --b;}
            }
            const auto attack_rng=irand_state();const auto spawned=Pellets;
            if(tick<limit) Pellets.update(true);
            const auto moved=Pellets;const auto end_rng=irand_state();
            irand_restore(random);Pellets=pool;boss.update();const auto actual=irand_state();const auto &s=boss.state();ref.check(s);
            assert(!std::memcmp(&attack_rng,&actual,sizeof(actual)) && !std::memcmp(&spawned,&Pellets,sizeof(Pellets)));
            assert(s.phase==100 && s.pattern==pattern+int(boundary) && s.frame==out && s.checkpoint==(tick==limit));
            assert(s.health.hp==9 && s.pulse_r==r && s.pulse_b==b && s.patterns_done==direction && !s.flash && !player_is_hit);
            if(pattern!=4) assert(ref.spawned==300/steps[difficulty]); // no new leaves at500
            int warning=begin.warning_radius;
            if(pattern==6 && f>=50) {
                const int last=(f-49)/4*4;warning=last>=4 && last<92 ? last/4*16+32 : -1;
            }
            assert(s.warning_radius==warning && !s.ray_visible);
            if(pattern==6) {
                if(f<100) assert(s.spray_target==begin.spray_target && s.spray_speed==begin.spray_speed && s.spray_returning==begin.spray_returning);
                else {
                    const int index=f-100,forward=(640+steps[difficulty]-1)/steps[difficulty];
                    const bool turn=index==forward-1,returning=index>=forward;
                    const int k=returning ? index-forward : index;
                    const int target=returning ? 640-(k+1)*steps[difficulty] : (index+1)*steps[difficulty];
                    assert(s.spray_target==(turn ? 640 : target) && s.spray_speed==(turn ? 112 : 108-4*k));
                    assert(s.spray_step==steps[difficulty] && s.spray_returning==(turn || returning));
                }
                for(int i=0;i<30;++i) {
                    retained|=s.leaves[i].flag!=0;
                    moved_leaf|=s.leaves[i].x!=previous.leaves[i].x || s.leaves[i].y!=previous.leaves[i].y || s.leaves[i].flag!=previous.leaves[i].flag;
                }
                if(f==1) assert(!std::memcmp(s.leaves,previous.leaves,sizeof(s.leaves)));
            }
            for(int i=0;i<30;++i) {
                const auto &a=s.horizontal[i],&p=particles[i];
                assert(a.x==p.x && a.vx==p.vx && a.y==p.y && a.alive==p.alive && a.visible==p.visible);
            }
            assert(test_effects.size()==sounds && test_effect_stops.size()==stops);
            if(tick<limit) Pellets.update(true);
            const auto after=irand_state();assert(!std::memcmp(&end_rng,&after,sizeof(after)) && !std::memcmp(&moved,&Pellets,sizeof(Pellets)));
        }
        assert(shots==ends[difficulty]-99 && boss.state().spray_target<0 && boss.state().spray_returning);
        const auto frozen=boss;const auto random=irand_state();boss.update(true);boss.update_lasers();const auto after=irand_state();
        assert(!std::memcmp(&frozen,&boss,sizeof(boss)) && !std::memcmp(&random,&after,sizeof(after)));
    }
    assert(retained && moved_leaf);
    // Isolate all30 simultaneous leaf transition/bounce draws before initial,
    // turn, return and final shots, independently inspecting accepted pellets.
    for(int difficulty=0;difficulty<4;++difficulty) for(int knob:{-15,0,20}) for(bool cloud:{false,true})
    for(int occupied=0;occupied<4;++occupied) for(int leaf_mode=0;leaf_mode<2;++leaf_mode)
    for(int f:{100,99+(640+steps[difficulty]-1)/steps[difficulty],100+(640+steps[difficulty]-1)/steps[difficulty],ends[difficulty]}) {
        rank=rank_t(difficulty);pellet_speed=knob;Pellets.init();Pellets.spawn_with_cloud=cloud;
        for(int slot=0;slot<100;++slot) {
            auto &p=Pellets.p[slot];p.moving=occupied==1 || (occupied==2 && slot!=71);p.cloud_frame=occupied==3 ? 3 : 0;p.sling_direction=slot%3;
        }
        SarielOpening boss;boss.start_form2(true,true,true,true,true,true);auto &s=const_cast<SarielOpeningState&>(boss.state());
        const int index=f-100,forward=(640+steps[difficulty]-1)/steps[difficulty],k=index>=forward ? index-forward : index;
        const int target=index>=forward ? 640-k*steps[difficulty] : k*steps[difficulty],raw_speed=112-4*k;
        s.pattern=6;s.frame=f-1;s.spray_step=steps[difficulty];s.spray_target=target;s.spray_speed=raw_speed;s.spray_returning=index>=forward;
        if(f==100) {s.spray_target=99;s.spray_speed=-999;s.spray_step=1;s.spray_returning=true;}
        for(auto &p:s.horizontal) p={320.0,6.0,120,true,true};
        Form2LeafReference ref;
        for(int i=0;i<30;++i) {
            auto &a=s.leaves[i];auto &b=ref.p[i];a.flag=b.flag=leaf_mode ? 6 : 5;
            a.x=b.x=800+i*140;a.y=b.y=1200;a.vx=b.vx=i%2 ? -20 : 20;a.vy=b.vy=-1;
        }
        const auto pool=Pellets;const auto random=irand_state();ref.tick(f,500);const auto expected=irand_state();irand_restore(random);
        const auto sounds=test_effects.size();boss.update();const auto actual=irand_state();ref.check(s);
        assert(!std::memcmp(&expected,&actual,sizeof(actual)) && !ref.spawned && test_effects.size()==sounds);
        const int chosen=occupied==0 ? 0 : occupied==2 ? 71 : -1;
        for(int slot=0;slot<100;++slot) {
            const auto &p=Pellets.p[slot],&old=pool.p[slot];
            if(slot!=chosen) {assert(!std::memcmp(&p,&old,sizeof(p)));continue;}
            const int base=raw_speed+6*difficulty,speed=std::max(16,base+(knob*base)/40),angle=iatan2(215,target-320);
            assert(p.moving==!cloud && p.cloud_frame==(cloud ? 1 : 0) && !p.cloud_released);
            assert(p.cur_left.v==320*16 && p.cur_top.v==185*16 && p.prev_left.v==p.cur_left.v && p.prev_top.v==p.cur_top.v);
            assert(p.angle==angle && p.velocity.x.v==((speed*Cos8(angle))>>8) && p.velocity.y.v==((speed*Sin8(angle))>>8));
            assert(p.motion_type==PM_REGULAR && !p.speed.v && !p.decay_frame && p.from_group==PG_NONE && p.sling_direction==old.sling_direction);
        }
        assert(s.pattern==(f==ends[difficulty] ? 7 : 6) && s.checkpoint==(f==ends[difficulty]));
    }
    for(bool grace:{false,true}) {
        player_initialize();invincible=grace;player_is_hit=false;rank=RANK_NORMAL;Pellets.init();Pellets.spawn_with_cloud=false;
        SarielOpening boss;boss.start_form2(true,true,true,true,true,true);auto &s=const_cast<SarielOpeningState&>(boss.state());
        s.pattern=6;s.frame=99;auto &l=s.leaves[0];l.flag=6;l.x=(player_get_state().x_position+1)*10;l.y=3700;
        boss.update();assert(player_is_hit==!grace && s.health.hp==9 && s.frame==100 && !s.checkpoint && l.flag==6 && l.vy==-1);
        assert(Pellets.alive_count()==1 && Pellets.p[0].cur_left.v==320*16 && Pellets.p[0].cur_top.v==185*16);
    }
    invincible=true;player_is_hit=false;
    for(int difficulty=0;difficulty<4;++difficulty) for(int f:{100,ends[difficulty]}) for(bool lethal:{false,true}) {
        rank=rank_t(difficulty);Pellets.init();Pellets.spawn_with_cloud=false;
        SarielOpening boss;boss.start_form2(true,true,true,true,true,true);auto &s=const_cast<SarielOpeningState&>(boss.state());
        const int index=f-100,forward=(640+steps[difficulty]-1)/steps[difficulty],k=index>=forward ? index-forward : index;
        s.pattern=6;s.frame=f-1;s.spray_target=index>=forward ? 640-k*steps[difficulty] : k*steps[difficulty];
        s.spray_speed=112-k*4;s.spray_step=steps[difficulty];s.spray_returning=index>=forward;
        s.health.hp=lethal ? 1 : 9;s.pulse_r=5;s.pulse_b=3;
        boss.update(true);assert(s.health.hp==(lethal ? 0 : 8) && !s.flash && s.phase==(lethal ? 101 : 100) && s.checkpoint==(lethal || f==ends[difficulty]));
        assert(Pellets.alive_count()==1); // attack is committed BEFORE lethal hit
        if(f==ends[difficulty]) assert(!s.frame && s.pattern==7 && s.pulse_r==4 && s.pulse_b==2);
    }
    pellet_speed=old_speed;Pellets.init();player_initialize();invincible=true;player_is_hit=false;shots_initialize();orb_set_position(10000,10000);
    std::puts("Sariel leaf+spray:4 ranks/3 speed knobs/clouds, live dense+sparse+140/153/171/180-update combined continuation,41/54/72/81 shots/held warning rings/source zero+negative speeds,0 new leaves, leaf-before-spray RNG/collision/full+empty+one-slot+pending pools, lethal shot commitment/pulse order and frozen non-victory leaf+rain limit passed");
}

void form2_leaf_spray_render_oracle()
{
    const auto raw=read_sariel("sariel-leaf-native.bin"),splash=read_sariel("BOSS6GR4.GRC");
    const auto source=read_sariel("sariel-form2-source.bin"),palette=read_sariel("sariel-form2-palette.bin");
    const auto blocks=test_heap_count,bytes=test_heap_bytes,objects=test_obj_count,used=test_obj_used;
    const int old_speed=pellet_speed;rank=RANK_HARD;pellet_speed=0;player_initialize();invincible=true;shots_initialize();orb_set_position(10000,10000);
    camera.snap_center();video_bomb_reset();SarielView view;assert(view.begin() && view.begin_form2() && view.enable_form2());
    const auto heaps=test_heap_attempts,objs=test_obj_attempts;initialize_irand(617119);
    SarielOpening boss;boss.start_form2(true,true,true,true,true,true);auto &state=const_cast<SarielOpeningState&>(boss.state());state.pattern=4;state.spray_step=18;
    Pellets.init();Pellets.spawn_with_cloud=false;
    std::vector<u16> resident;size_t peak=0;int checks=0;bool overlap=false;
    for(int tick=1;tick<=673;++tick) {
        boss.update();if(tick<673) Pellets.update(true);
        const int f=tick-502;if(f!=1 && f!=50 && f!=53 && f!=99 && f!=100 && f!=135 && f!=136 && f!=141 && f!=171) continue;
        for(int cam:{0,32,64}) for(int mode=0;mode<4;++mode) {
            camera.left=cam;auto s=boss.state();s.pulse_r=f%11;s.pulse_b=f%7;s.flash=mode&1;
            // Unused slot29 deliberately overlaps a live pellet, verifying
            // white pellet priority over bomb-tinted leaf ink as well as the
            // naturally concurrent effects. Never mutate the live controller.
            if(f>=100) for(const auto &p:Pellets.p) if(p.moving) {
                const int x=p.cur_left.v>>4,y=p.cur_top.v>>4;
                if(x<0 || x>=632 || y<64 || y>=392) continue;
                auto &l=s.leaves[29];l.flag=SarielLeaf::Leaf;l.x=x*10;l.y=y*10;l.cel=1;l.visible=true;break;
            }
            video_bomb_prepare(mode&2,(mode&2) ? 60 : -1,0);const bool bomb=video_bomb_inverted();
            auto pal=palette;pal[18]=pal[19]=s.pulse_r;pal[20]=s.pulse_b;
            std::vector<bool> touched(320*192),ink(320*192),pellets(256*192);
            for(const auto &p:s.horizontal) if(p.alive && p.visible) {
                int left=int(p.x);if((left&7)==7) left-=7;
                air_particle_reference(touched,source,left,p.y);
            }
            const int last=(f-49)/4*4,radius=f>=53 && last<92 ? last/4*16+32 : -1;
            if(radius>=0) for(int angle=0;angle<256;++angle) {
                const int x=half_floor(polar_x_fast(320,radius,angle)),y=half_floor(polar_y_fast(185,radius,angle))-8;
                if(x>=0 && x<320 && y>=24 && y<192) ink[y*320+x]=true;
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
                for(int dy=0;dy<4;++dy) for(int dx=0;dx<4;++dx) if(mask[dy*4+dx]) {
                    if(left+dx>=0 && left+dx<256 && top+dy>=24 && top+dy<192) pellets[(top+dy)*256+left+dx]=true;
                }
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
    assert(peak<=60000 && overlap);view.end();video_bomb_reset();camera.snap_center();pellet_speed=old_speed;Pellets.init();
    assert(test_heap_count==blocks && test_heap_bytes==bytes && test_obj_count==objects && test_obj_used==used);
    std::fprintf(stderr,"Sariel leaf+spray pixels: %d live handoff/warning/launch/turn/final fixtures, independent original leaf masks+Air+warning+white pellet layering/flash+pulse+bomb/3 cameras/HUD+erase cleanup,0 combat background RGB scans/uploads/no heap or OBJ leases; peak effects DMA=%zu passed\n",checks,peak);
}
