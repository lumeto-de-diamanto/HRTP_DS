// Independent literal rain schedule: 27 paired puts at Y399,391,...,191;
// release on104. Formulae below never advance the production controller.
void form2_rain_controller_oracle()
{
    const int ends[]={140,153,171,180},steps[]={32,24,18,16};
    const int old_speed=pellet_speed;
    player_initialize();shots_initialize();invincible=true;orb_set_position(10000,10000);
    for(int difficulty=0;difficulty<4;++difficulty) for(bool cloud:{false,true}) {
        rank=rank_t(difficulty);pellet_speed=cloud ? 20 : -15;initialize_irand(92001+difficulty*19+cloud);
        SarielOpening boss;boss.start_form2(true,true);Pellets.init();Pellets.spawn_with_cloud=cloud;
        SarielHorizontalParticle particles[30]{};int r=0,b=0,direction=0;
        const auto sounds=test_effects.size(),stops=test_effect_stops.size();
        const int release=101+ends[difficulty]+104;
        for(int tick=1;tick<=release;++tick) {
            const int pattern=tick<=101 ? 0 : tick<=101+ends[difficulty] ? 1 : 2;
            const int f=pattern==0 ? tick : pattern==1 ? tick-101 : tick-101-ends[difficulty];
            const bool boundary=tick==101 || tick==101+ends[difficulty] || tick==release;
            const auto random=irand_state();const auto pool=Pellets;
            if(f%7==0) for(auto &p:particles) if(!p.alive) {
                p={double(irand()%640),0.0,irand()%400,true,false};p.vx=(irand()%2)*12-6;break;
            }
            if(f%2==0) for(auto &p:particles) if(p.alive) {
                p.x+=p.vx;p.vx+=p.vx<0 ? 0.1 : -0.1;
                p.alive=p.x>=0 && p.x<640 && std::abs(p.vx)>=0.5;p.visible=p.alive;
            }
            if(pattern==1 && f>=100) {
                const int index=f-100,forward=(640+steps[difficulty]-1)/steps[difficulty];
                const int k=index>=forward ? index-forward : index;
                Pellets.add_single(320,185,iatan2(215,(index>=forward ? 640-k*steps[difficulty] : k*steps[difficulty])-320),112-4*k);
            }
            if(tick==release) for(int i=0;i<30+difficulty*5;++i)
                Pellets.add_single((640/(30+difficulty*5))*i,185,irand()%256,16,PM_GRAVITY,1);
            if(boundary) ++direction;
            const int out_frame=boundary ? 0 : f;
            if(out_frame%10==0) {
                if(!direction) {if(r<10) ++r;else direction=1;if(b<6) ++b;}
                else {if(r>0) --r;else direction=0;if(b>0) --b;}
            }
            const auto spawn_rng=irand_state();const auto spawned=Pellets;
            if(tick<release) Pellets.update(true);
            const auto moved=Pellets;const auto end_rng=irand_state();
            irand_restore(random);Pellets=pool;boss.update();const auto actual_rng=irand_state();
            assert(!std::memcmp(&spawn_rng,&actual_rng,sizeof(actual_rng)) && !std::memcmp(&spawned,&Pellets,sizeof(Pellets)));
            const auto &s=boss.state();
            assert(s.frame==out_frame && s.pattern==pattern+int(boundary) && s.checkpoint==(tick==release));
            assert(s.phase==100 && s.health.hp==9 && s.pulse_r==r && s.pulse_b==b && s.patterns_done==direction);
            for(int i=0;i<30;++i) {
                const auto &a=s.horizontal[i],&p=particles[i];
                assert(a.x==p.x && a.vx==p.vx && a.y==p.y && a.alive==p.alive && a.visible==p.visible);
            }
            if(pattern==2) {
                assert(s.rain_count==(f<50 ? 0 : 30+5*difficulty));
                assert(s.rain_target_y==(f<50 ? 399 : f>=104 ? 183 : 399-((f-49)/2)*8));
                assert(s.ray_visible==(f>=50 && f<=103));
                if(s.ray_visible) {
                    assert(s.ray_x==(f%2 ? 639 : 0) && s.ray_y==399-((f-50)/2)*8 && s.ray_center_y==185);
                    for(int side=0;side<2;++side) {
                        const int last=f-((f%2)!=side);
                        const auto &d=s.rain_debris[side];assert(d.visible==(last>=50));
                        if(d.visible) assert(d.x==(side ? 608 : 0) && d.y==383-((last-50)/2)*8 && d.cel==3+((last-50)/2)%3);
                    }
                }
                const int cues=f<50 ? 0 : f>=100 ? 6 : (f-50)/10+1;
                assert(test_effects.size()==sounds+cues+int(f==104));
                for(int i=0;i<cues;++i) assert(test_effects[sounds+i]==SFX_ATTACK_6);
                if(f==104) assert(test_effects.back()==SFX_BOSS_DAMAGE && !s.rain_debris[0].visible && !s.rain_debris[1].visible);
            } else assert(test_effects.size()==sounds);
            assert(test_effect_stops.size()==stops);
            if(tick<release) Pellets.update(true);
            const auto after=irand_state();assert(!std::memcmp(&end_rng,&after,sizeof(after)) && !std::memcmp(&moved,&Pellets,sizeof(Pellets)));
        }
        const auto frozen=boss;const auto random=irand_state();boss.update(true);boss.update_lasers();const auto after=irand_state();
        assert(!std::memcmp(&frozen,&boss,sizeof(boss)) && !std::memcmp(&random,&after,sizeof(after)));
    }
    // Discharge independently checks every accepted slot, integer-truncated
    // X spacing, byte angles, speed tuning, fixed gravity and retained fields.
    for(int difficulty=0;difficulty<4;++difficulty) for(int knob:{-15,0,20})
    for(bool cloud:{false,true}) for(int occupied=0;occupied<4;++occupied) {
        rank=rank_t(difficulty);pellet_speed=knob;Pellets.init();Pellets.spawn_with_cloud=cloud;
        for(int i=0;i<100;++i) {auto &p=Pellets.p[i];p.moving=occupied==1 || (occupied==2 && i!=71);p.cloud_frame=occupied==3 ? 4 : 0;p.sling_direction=i%3;}
        SarielOpening boss;boss.start_form2(true,true);auto &s=const_cast<SarielOpeningState&>(boss.state());
        s.pattern=2;s.frame=103;s.rain_target_y=183;s.rain_count=30+5*difficulty;
        const auto pool=Pellets;const auto random=irand_state();int angles[45];for(int i=0;i<s.rain_count;++i) angles[i]=irand()%256;
        const auto expected=irand_state();irand_restore(random);boss.update();const auto actual=irand_state();
        assert(!std::memcmp(&expected,&actual,sizeof(actual)));
        int accepted=0;
        for(int slot=0;slot<100;++slot) {
            const auto &p=Pellets.p[slot],&old=pool.p[slot];
            if(old.moving || old.cloud_frame || accepted==s.rain_count) {assert(!std::memcmp(&p,&old,sizeof(p)));continue;}
            const int base=16+6*difficulty,speed=std::max(16,base+knob*base/40),angle=angles[accepted];
            assert(p.moving==!cloud && p.cloud_frame==(cloud ? 1 : 0) && !p.cloud_released);
            assert(p.cur_left.v==(640/s.rain_count)*accepted*16 && p.prev_left.v==p.cur_left.v && p.cur_top.v==185*16 && p.prev_top.v==185*16);
            assert(p.angle==angle && p.velocity.x.v==((speed*Cos8(angle))>>8) && p.velocity.y.v==((speed*Sin8(angle))>>8));
            assert(p.motion_type==PM_GRAVITY && p.speed.v==1 && p.from_group==PG_NONE && !p.decay_frame && p.sling_direction==old.sling_direction);
            ++accepted;
        }
        assert(accepted==(occupied==0 ? s.rain_count : occupied==2 ? 1 : 0));
        assert(s.phase==100 && s.pattern==3 && !s.frame && s.checkpoint);
        if(occupied==0) {
            const int slot=s.rain_count/2;const auto launch=Pellets.p[slot];
            for(int tick=1;tick<=24;++tick) {
                Pellets.update(true);const auto &p=Pellets.p[slot];
                const int n=cloud ? std::max(0,tick-8) : tick;
                assert(p.cur_left.v==launch.cur_left.v+n*launch.velocity.x.v);
                assert(p.cur_top.v==launch.cur_top.v+n*launch.velocity.y.v+n*(n+1)/2);
                assert(p.velocity.x.v==launch.velocity.x.v && p.velocity.y.v==launch.velocity.y.v+n && p.speed.v==1);
                assert(p.cloud_frame==(cloud && tick<8 ? tick+1 : 0) && p.cloud_released==(cloud && tick==8));
            }
        }
    }
    // Rain runs before damage; reset-frame palette restoration still wins over
    // a simultaneous hit, including a lethal release. Never award victory.
    for(int f:{49,59,103}) for(bool lethal:{false,true}) {
        SarielOpening boss;boss.start_form2(true,true);auto &s=const_cast<SarielOpeningState&>(boss.state());
        s.pattern=2;s.frame=f;s.rain_target_y=f==103 ? 183 : 399;s.rain_count=35;s.health.hp=lethal ? 1 : 9;
        s.pulse_r=5;s.pulse_b=3;s.patterns_done=0;Pellets.init();boss.update(true);
        assert(s.health.hp==(lethal ? 0 : 8) && !s.flash);
        assert(s.phase==(lethal ? 101 : 100) && s.checkpoint==(lethal || f==103));
        if(f==103) assert(s.pattern==3 && s.pulse_r==4 && s.pulse_b==2);
    }
    pellet_speed=old_speed;Pellets.init();shots_initialize();orb_set_position(10000,10000);
    std::puts("Sariel form2 rain: all ranks/clouds, full lead-in+spray+104-update rain, live projectile/RNG/horizontal/pulse clocks,27 alternating pairs/6 cues+release,30/35/40/45 gravity pellets, speed extrema/empty/full/one-slot/pending pools/byte angles, damage+non-victory double-spray limit passed");
}

void form2_rain_render_oracle()
{
    const auto source=read_sariel("sariel-form2-source.bin"),palette=read_sariel("sariel-form2-palette.bin"),debris=read_sariel("BOSS6GR1.GRC");
    const auto blocks=test_heap_count,bytes=test_heap_bytes,objects=test_obj_count,used=test_obj_used;
    camera.snap_center();video_bomb_reset();SarielView view;assert(view.begin() && view.begin_form2() && view.enable_form2());
    const auto heaps=test_heap_attempts,objs=test_obj_attempts;
    SarielOpeningState s;s.phase=100;s.pattern=2;s.health.reset(9);
    std::vector<u16> resident;unsigned checks=0,overlaps=0;size_t peak=0;
    for(int f:{49,50,51,52,53,54,55,60,61,76,77,100,102,103,104})
    for(int cam:{0,32,64}) for(int state=0;state<4;++state) {
        camera.left=cam;s.frame=f;s.pulse_r=(f+cam)%11;s.pulse_b=(f+cam)%7;s.flash=state&1;
        video_bomb_prepare(state&2,(state&2) ? 60 : -1,0);const bool bomb=video_bomb_inverted();
        auto pal=palette;pal[18]=pal[19]=s.pulse_r;pal[20]=s.pulse_b;
        std::vector<u8> ink(320*192);
        s.ray_visible=f>=50 && f<104;s.ray_center_y=185;s.ray_x=f%2 ? 639 : 0;s.ray_y=399-((f-50)/2)*8;
        scaled_ray_reference(ink,s);
        for(int side=0;side<2;++side) {
            const int last=f-int((f%2)!=side);auto &d=s.rain_debris[side];
            d={side ? 608 : 0,383-((last-50)/2)*8,3+((last-50)/2)%3,last>=50 && f<104};
            if(d.visible) scaled_mask_reference(ink,debris,d.x,d.y,d.cel,7);
        }
        // Find Air samples under opaque effects AND away from them, rather
        // than assuming the seal origin is Air. The opaque effect must win.
        std::vector<bool> covered(320*192);
        for(int which=0;which<2;++which) {
            s.horizontal[which]={};bool found=false;
            for(int y=24;y<192 && !found;++y) for(int x=cam;x<cam+256 && !found;++x) {
                if(bool(ink[y*320+x])!=(which==0)) continue;
                const int wx=x*2,wy=16+y*2;
                if(source[wy*640+wx]!=12 && source[wy*640+wx+1]!=12 && source[(wy+1)*640+wx]!=12 && source[(wy+1)*640+wx+1]!=12) continue;
                s.horizontal[which]={double(wx),6.0,wy,true,true};found=true;
                if(which==0) ++overlaps;
                air_particle_reference(covered,source,wx,wy);
            }
        }
        const auto random=irand_state();const auto dma=test_dma_copy_bytes;
        const auto masks=view.work().effect_mask_checks,rays=view.work().arena3_ray_samples;
        canvas_begin_frame();assert(view.compose(s));canvas_buffer_prepare();REG_VCOUNT=192;assert(view.present());
        const auto after=irand_state();assert(!std::memcmp(&random,&after,sizeof(after)));
        if(resident.empty()) resident.assign(BG_BMP_RAM(4),BG_BMP_RAM(4)+65536);
        else {assert(std::equal(resident.begin(),resident.end(),BG_BMP_RAM(4)));peak=std::max(peak,test_dma_copy_bytes-dma);}
        assert(!view.work().form2_pixels && view.work().form2_upload_bytes==320*212);
        assert(view.work().effect_mask_checks-masks<=512 && view.work().arena3_ray_samples-rays<=161);
        for(int y=0;y<192;++y) for(int x=0;x<256;++x) {
            const int at=y*320+x+cam;
            const u16 expected=ink[at] ? solid_sariel(pal.data(),7,s.flash,bomb) : covered[at] ? solid_sariel(pal.data(),4,s.flash,bomb) : 0;
            assert(g_canvas_target[y*256+x]==expected && BG_BMP_RAM(CANVAS_BMP_BLOCK)[y*256+x]==expected);
        }
        assert(test_heap_attempts==heaps && test_obj_attempts==objs && test_bgs[3].type==BgType_Bmp8);
        ++checks;
    }
    assert(peak<=32768 && overlaps>0);view.end();video_bomb_reset();camera.snap_center();
    assert(test_heap_count==blocks && test_heap_bytes==bytes && test_obj_count==objects && test_obj_used==used);
    std::fprintf(stderr,"Sariel form2 rain pixels: %u source-GRC/independent-ray fixtures, both edges/3 opaque debris cels/particle overlap/flash+pulse+bomb/camera/HUD clipping+cleanup,0 background RGB scans/uploads, no heap/OBJ leases, peak effects DMA=%zu passed\n",checks,peak);
}
