void form2_leaf_rain_controller_oracle()
{
    const int once[]={140,153,171,180},twice[]={161,187,223,241};
    const int old_speed=pellet_speed;
    player_initialize();invincible=true;player_is_hit=false;shots_initialize();orb_set_position(10000,10000);
    bool concurrent=false;
    for(int difficulty=0;difficulty<4;++difficulty) for(int knob:{-15,0,20}) for(bool cloud:{false,true}) {
        rank=rank_t(difficulty);pellet_speed=knob;initialize_irand(881319+difficulty*53+knob+cloud);
        SarielOpening boss;boss.start_form2(true,false,false,false,false,false,true);Pellets.init();Pellets.spawn_with_cloud=cloud;
        const int lead=101+once[difficulty]+104+twice[difficulty]+502+once[difficulty];
        for(int tick=1;tick<=lead;++tick) {boss.update();assert(!boss.state().checkpoint);Pellets.update(true);}
        const auto begin=boss.state();assert(begin.phase==100 && begin.pattern==7 && !begin.frame && boss.form2_review_limit()==8);
        assert(begin.rain_target_y==183 && begin.rain_count==30+5*difficulty && !begin.ray_visible);
        Form2LeafReference ref;
        for(int i=0;i<30;++i) {
            const auto &a=begin.leaves[i];ref.p[i]={a.flag,a.x,a.y,a.vx,a.vy,a.cel,a.visible};
        }
        SarielHorizontalParticle particles[30];std::copy(std::begin(begin.horizontal),std::end(begin.horizontal),particles);
        int r=begin.pulse_r,b=begin.pulse_b,direction=begin.patterns_done;
        const auto sounds=test_effects.size(),stops=test_effect_stops.size();
        for(int f=1;f<=104;++f) {
            const auto previous=boss.state();const auto random=irand_state();const auto pool=Pellets;
            if(f%7==0) for(auto &p:particles) if(!p.alive) {
                p={double(irand()%640),0.0,irand()%400,true,false};p.vx=(irand()%2)*12-6;break;
            }
            if(f%2==0) for(auto &p:particles) if(p.alive) {
                p.x+=p.vx;p.vx+=p.vx<0 ? 0.1 : -0.1;
                p.alive=p.x>=0 && p.x<640 && std::abs(p.vx)>=0.5;p.visible=p.alive;
            }
            assert(!ref.tick(f,500) && !ref.spawned); // leaf draws precede rain angle draws
            if(f==104) for(int i=0;i<30+5*difficulty;++i)
                Pellets.add_single((640/(30+5*difficulty))*i,185,irand()%256,16,PM_GRAVITY,1);
            const int frame=f==104 ? 0 : f;
            if(!frame) ++direction;
            if(frame%10==0) {
                if(!direction) {if(r<10) ++r;else direction=1;if(b<6) ++b;}
                else {if(r>0) --r;else direction=0;if(b>0) --b;}
            }
            const auto attack_rng=irand_state();const auto spawned=Pellets;
            if(frame) Pellets.update(true);
            const auto moved=Pellets;const auto end_rng=irand_state();
            irand_restore(random);Pellets=pool;boss.update();const auto actual=irand_state();const auto &s=boss.state();ref.check(s);
            assert(!std::memcmp(&attack_rng,&actual,sizeof(actual)) && !std::memcmp(&spawned,&Pellets,sizeof(Pellets)));
            assert(s.phase==100 && s.pattern==(frame ? 7 : 8) && s.frame==frame && s.checkpoint==!frame && s.health.hp==9);
            assert(s.pulse_r==r && s.pulse_b==b && s.patterns_done==direction && !s.flash && !player_is_hit);
            assert(s.warning_radius==begin.warning_radius && s.spray_target==begin.spray_target && s.spray_speed==begin.spray_speed);
            assert(s.rain_count==30+5*difficulty && s.rain_target_y==(f<50 ? 183 : f==104 ? 183 : 399-((f-49)/2)*8));
            assert(s.ray_visible==(f>=50 && f<104));
            if(s.ray_visible) {
                assert(s.ray_center_y==185 && s.ray_x==(f%2 ? 639 : 0) && s.ray_y==399-((f-50)/2)*8);
                assert(s.rain_cel==3+((f-49)/2)%3);
                for(int side=0;side<2;++side) {
                    const int last=f-int(f%2!=side);const auto &d=s.rain_debris[side];
                    assert(d.visible==(last>=50));
                    if(d.visible) assert(d.x==(side ? 608 : 0) && d.y==383-((last-50)/2)*8 && d.cel==3+((last-50)/2)%3);
                }
            } else for(const auto &d:s.rain_debris) assert(!d.visible);
            if(f==1) assert(!std::memcmp(s.leaves,begin.leaves,sizeof(s.leaves)));
            for(int i=0;i<30;++i) {
                const auto &a=s.horizontal[i],&p=particles[i];
                assert(a.x==p.x && a.vx==p.vx && a.y==p.y && a.alive==p.alive && a.visible==p.visible);
                assert(s.leaves[i].flag!=SarielLeaf::Spark || previous.leaves[i].flag==SarielLeaf::Spark);
                concurrent|=f>=50 && s.leaves[i].flag!=SarielLeaf::Free;
            }
            const int cues=f<50 ? 0 : f>=100 ? 6 : (f-50)/10+1;
            assert(test_effects.size()==sounds+cues+int(f==104) && test_effect_stops.size()==stops);
            for(int i=0;i<cues;++i) assert(test_effects[sounds+i]==SFX_ATTACK_6);
            if(f==104) assert(test_effects.back()==SFX_BOSS_DAMAGE);
            if(frame) Pellets.update(true);
            const auto after=irand_state();assert(!std::memcmp(&end_rng,&after,sizeof(after)) && !std::memcmp(&moved,&Pellets,sizeof(Pellets)));
        }
        const auto frozen=boss;const auto pool=Pellets;const auto random=irand_state();boss.update(true);boss.update_lasers();const auto after=irand_state();
        assert(!std::memcmp(&frozen,&boss,sizeof(boss)) && !std::memcmp(&pool,&Pellets,sizeof(pool)) && !std::memcmp(&random,&after,sizeof(after)));
    }
    assert(concurrent);
    // Literal discharge checks: leaf transition/bounce RNG FIRST, followed by
    // every attempted angle, including full/pending pools and refused pellets.
    for(int difficulty=0;difficulty<4;++difficulty) for(int knob:{-15,0,20}) for(bool cloud:{false,true})
    for(int occupied=0;occupied<5;++occupied) for(int leaf_mode=0;leaf_mode<3;++leaf_mode) {
        rank=rank_t(difficulty);pellet_speed=knob;Pellets.init();Pellets.spawn_with_cloud=cloud;
        for(int slot=0;slot<100;++slot) {
            auto &p=Pellets.p[slot];p.moving=occupied==1 || (occupied==2 && slot!=71) || (occupied==4 && slot%17!=0);
            p.cloud_frame=occupied==3 ? 3 : 0;p.sling_direction=slot%3;
        }
        SarielOpening boss;boss.start_form2(true,true,true,true,true,true,true);auto &s=const_cast<SarielOpeningState&>(boss.state());
        s.pattern=7;s.frame=103;s.rain_target_y=183;s.rain_count=30+5*difficulty;s.spray_step=1;
        for(auto &p:s.horizontal) p={320.0,6.0,120,true,true};
        Form2LeafReference ref;
        for(int i=0;i<30;++i) {
            auto &a=s.leaves[i];auto &b=ref.p[i];a.flag=b.flag=leaf_mode==2 ? 0 : leaf_mode ? 6 : 5;
            a.x=b.x=800+i*140;a.y=b.y=1200;a.vx=b.vx=i%2 ? -20 : 20;a.vy=b.vy=-1;
        }
        const auto pool=Pellets;const auto random=irand_state();ref.tick(104,500);
        int angles[45];for(int i=0;i<s.rain_count;++i) angles[i]=irand()%256;
        const auto expected=irand_state();irand_restore(random);const auto sounds=test_effects.size();boss.update();const auto actual=irand_state();ref.check(s);
        assert(!std::memcmp(&expected,&actual,sizeof(actual)) && !ref.spawned && test_effects.size()==sounds+1 && test_effects.back()==SFX_BOSS_DAMAGE);
        int accepted=0;
        for(int slot=0;slot<100;++slot) {
            const auto &p=Pellets.p[slot],&old=pool.p[slot];
            if(old.moving || old.cloud_frame || accepted==s.rain_count) {assert(!std::memcmp(&p,&old,sizeof(p)));continue;}
            const int base=16+6*difficulty,speed=std::max(16,base+knob*base/40),angle=angles[accepted];
            assert(p.moving==!cloud && p.cloud_frame==(cloud ? 1 : 0) && !p.cloud_released);
            assert(p.cur_left.v==(640/s.rain_count)*accepted*16 && p.cur_top.v==185*16 && p.prev_left.v==p.cur_left.v && p.prev_top.v==p.cur_top.v);
            assert(p.angle==angle && p.velocity.x.v==((speed*Cos8(angle))>>8) && p.velocity.y.v==((speed*Sin8(angle))>>8));
            assert(p.motion_type==PM_GRAVITY && p.speed.v==1 && !p.decay_frame && p.from_group==PG_NONE && p.sling_direction==old.sling_direction);
            ++accepted;
        }
        assert(accepted==(occupied==0 ? s.rain_count : occupied==2 ? 1 : occupied==4 ? 6 : 0));
        assert(s.phase==100 && s.pattern==8 && !s.frame && s.checkpoint);
    }
    for(bool grace:{false,true}) {
        player_initialize();invincible=grace;player_is_hit=false;rank=RANK_NORMAL;Pellets.init();Pellets.spawn_with_cloud=false;
        SarielOpening boss;boss.start_form2(true,true,true,true,true,true,true);auto &s=const_cast<SarielOpeningState&>(boss.state());
        s.pattern=7;s.frame=103;s.rain_target_y=183;s.rain_count=35;
        auto &l=s.leaves[0];l.flag=6;l.x=(player_get_state().x_position+1)*10;l.y=3700;
        boss.update();assert(player_is_hit==!grace && s.health.hp==9 && l.flag==6 && l.vy==-1);
        assert(Pellets.alive_count()==35 && s.pattern==8 && s.checkpoint); // leaf contact never cancels rain
    }
    invincible=true;player_is_hit=false;
    for(int difficulty=0;difficulty<4;++difficulty) for(int f:{50,100,104}) for(bool lethal:{false,true}) {
        rank=rank_t(difficulty);Pellets.init();Pellets.spawn_with_cloud=false;
        SarielOpening boss;boss.start_form2(true,true,true,true,true,true,true);auto &s=const_cast<SarielOpeningState&>(boss.state());
        s.pattern=7;s.frame=f-1;s.rain_count=30+5*difficulty;s.rain_target_y=f==104 ? 183 : 199;
        s.health.hp=lethal ? 1 : 9;s.pulse_r=5;s.pulse_b=3;const auto sounds=test_effects.size();
        boss.update(true);assert(s.health.hp==(lethal ? 0 : 8) && !s.flash && s.phase==(lethal ? 101 : 100) && s.checkpoint==(lethal || f==104));
        assert(test_effects.size()==sounds+2 && test_effects[sounds]==(f==104 ? SFX_BOSS_DAMAGE : SFX_ATTACK_6) && test_effects.back()==SFX_BOSS_DAMAGE);
        if(f==104) assert(!s.frame && s.pattern==8 && Pellets.alive_count()==s.rain_count && s.pulse_r==4 && s.pulse_b==2);
    }
    pellet_speed=old_speed;Pellets.init();player_initialize();invincible=true;player_is_hit=false;shots_initialize();orb_set_position(10000,10000);
    std::puts("Sariel leaf+rain:4 ranks/3 speed knobs/clouds, real leaf+spray->104-update rain/retained leaves+particles+projectiles,27 ray pairs/6 cues+release,30/35/40/45 ordered gravity attempts AFTER leaf draws/full+empty+one-slot+sparse+pending pools, collisions/lethal release/pulse and frozen numeric8/8 non-victory limit passed");
}

void form2_leaf_rain_render_oracle()
{
    const auto raw=read_sariel("sariel-leaf-native.bin"),splash=read_sariel("BOSS6GR4.GRC"),debris=read_sariel("BOSS6GR1.GRC");
    const auto source=read_sariel("sariel-form2-source.bin"),palette=read_sariel("sariel-form2-palette.bin");
    const auto blocks=test_heap_count,bytes=test_heap_bytes,objects=test_obj_count,used=test_obj_used;
    const int old_speed=pellet_speed;rank=RANK_HARD;pellet_speed=0;player_initialize();invincible=true;shots_initialize();orb_set_position(10000,10000);
    camera.snap_center();video_bomb_reset();SarielView view;assert(view.begin() && view.begin_form2() && view.enable_form2());
    const auto heaps=test_heap_attempts,objs=test_obj_attempts;initialize_irand(190431);
    SarielOpening boss;boss.start_form2(true,true,true,true,true,true,true);auto &state=const_cast<SarielOpeningState&>(boss.state());state.pattern=4;state.spray_step=18;
    Pellets.init();Pellets.spawn_with_cloud=false;
    std::vector<u16> resident;size_t peak=0;int checks=0;bool overlap=false;
    for(int tick=1;tick<=777;++tick) {
        boss.update();if(tick<777) Pellets.update(true);
        const int f=tick-673;if(f!=0 && f!=1 && f!=49 && f!=50 && f!=51 && f!=60 && f!=100 && f!=103 && f!=104) continue;
        for(int cam:{0,32,64}) for(int mode=0;mode<4;++mode) {
            camera.left=cam;auto s=boss.state();s.pulse_r=(tick+cam)%11;s.pulse_b=(tick+cam)%7;s.flash=mode&1;
            // Deliberate leaf/pellet overlap supplements the live pool; pure
            // white pellets must cover bomb-tinted effect ink, never blend.
            for(const auto &p:Pellets.p) if(p.moving) {
                const int x=p.cur_left.v>>4,y=p.cur_top.v>>4;
                if(x<0 || x>=632 || y<64 || y>=392) continue;
                auto &l=s.leaves[29];l.flag=6;l.x=x*10;l.y=y*10;l.cel=1;l.visible=true;break;
            }
            video_bomb_prepare(mode&2,(mode&2) ? 60 : -1,0);const bool bomb=video_bomb_inverted();
            auto pal=palette;pal[18]=pal[19]=s.pulse_r;pal[20]=s.pulse_b;
            std::vector<bool> touched(320*192),pellets(256*192);std::vector<u8> ink(320*192);
            for(const auto &p:s.horizontal) if(p.alive && p.visible) {
                int left=int(p.x);if((left&7)==7) left-=7;
                air_particle_reference(touched,source,left,p.y);
            }
            if(f>=50 && f<104) {
                SarielOpeningState ray;ray.ray_visible=true;ray.ray_center_y=185;ray.ray_x=f%2 ? 639 : 0;ray.ray_y=399-((f-50)/2)*8;
                scaled_ray_reference(ink,ray);
                for(int side=0;side<2;++side) {
                    const int last=f-int(f%2!=side);if(last<50) continue;
                    scaled_mask_reference(ink,debris,side ? 608 : 0,383-((last-50)/2)*8,3+((last-50)/2)%3,7);
                }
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
                    if(covered && left+dx>=0 && left+dx<320 && top+dy>=24 && top+dy<192) ink[(top+dy)*320+left+dx]=7;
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
    assert(peak<=60000 && overlap);view.end();video_bomb_reset();camera.snap_center();pellet_speed=old_speed;Pellets.init();
    assert(test_heap_count==blocks && test_heap_bytes==bytes && test_obj_count==objects && test_obj_used==used);
    std::fprintf(stderr,"Sariel leaf+rain pixels: %d live prior-spray/handoff/ray/debris/release fixtures, independent raw leaf+GRC masks/rays/Air/white-pellet layering+overlap/flash+pulse+bomb/3 cameras/HUD cleanup,0 background RGB scans/combat uploads/no heap or OBJ leases; peak effects DMA=%zu passed\n",checks,peak);
}
