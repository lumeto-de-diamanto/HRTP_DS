// Included inside test_sariel.cpp's anonymous namespace.
void transition_oracle()
{
    player_initialize();shots_initialize();invincible=true;orb_set_position(10000,10000);
    for(int difficulty=0;difficulty<4;++difficulty) for(int quota=1;quota<=6;++quota) {
        rank=rank_t(difficulty);initialize_irand(8000+difficulty*10+quota);
        SarielOpening boss;boss.reset(true,true,true);auto &s=const_cast<SarielOpeningState&>(boss.state());s.patterns_until_next=quota;
        const int ends[]={201,521,921,1122,1442,1842};
        for(int f=1;f<=ends[quota-1];++f) {Pellets.init();boss.update();boss.update_lasers();assert(!s.checkpoint);}
        assert(s.phase==2 && !s.frame && !s.arena && !s.patterns_done);
        const auto health=s.health;const int hp_display=s.hp_displayed,shield=s.shield,puts=s.shield_puts,score=stage_score;
        SarielBird birds[30];std::copy(std::begin(s.birds),std::end(s.birds),birds);
        ShootoutLaser lasers[SHOOTOUT_LASER_COUNT];std::copy(std::begin(s.lasers),std::end(s.lasers),lasers);
        int dress=s.dress,dress_puts=s.dress_puts;
        const auto sounds=test_effects.size(),stops=test_effect_stops.size();int next_count=0;
        // Contact/bomb damage must NOT enter the ordinary hit path here.
        orb_set_position(314,104);
        for(int tick=1;tick<=109;++tick) {
            int frame=tick<50 ? tick : 50+(tick-50)%20;
            if(tick==69 || tick==89) frame=49;
            if(tick==109) frame=0;
            const auto before=irand_state();unsigned char offsets[100]{};
            if(tick>=50) for(auto &offset:offsets) offset=irand()%8;
            if(tick==109) next_count=irand()%5+1;
            const auto expected=irand_state();irand_restore(before);
            boss.update(true);const auto actual=irand_state();
            assert(!std::memcmp(&expected,&actual,sizeof(actual)));
            assert(s.frame==frame && s.transition_updates==tick && s.phase==(tick==109 ? 3 : 2) && s.arena==(tick==109));
            assert(s.checkpoint==(tick==109) && !std::memcmp(&health,&s.health,sizeof(health)) && s.hp_displayed==hp_display && stage_score==score);
            assert(s.shield==shield && s.shield_puts==puts && !std::memcmp(birds,s.birds,sizeof(birds)));
            if(frame%15==0) {dress=frame%60/15;++dress_puts;}
            assert(s.dress==dress && s.dress_puts==dress_puts);
            if(tick>=50) {
                assert(s.gust_serial==tick-49 && s.gust_column==(tick-50)%20 && s.gust_index==(tick-50)/20);
                assert(!std::memcmp(offsets,s.gust_offsets,sizeof(offsets)));
            } else assert(!s.gust_serial && s.gust_column==-1);
            const unsigned cues=(tick>=50)+(tick>=70)+(tick>=90);
            assert(test_effects.size()==sounds+cues);
            assert(test_effect_stops.size()==stops+(tick==109));
            if(tick==109) assert(test_effect_stops.back()==SFX_ATTACK_10);
            boss.update_lasers();if(tick<109) for(auto &laser:lasers) shootout_laser_update(laser);
            assert(!std::memcmp(lasers,s.lasers,sizeof(lasers)));
        }
        assert(s.patterns_until_next==next_count && next_count>=1 && next_count<=5 && !s.wand && !s.flash);
        const auto frozen=boss;const auto random=irand_state();boss.update(true);boss.update_lasers();const auto after=irand_state();
        assert(!std::memcmp(&frozen,&boss,sizeof(boss)) && !std::memcmp(&random,&after,sizeof(random)));
        assert(test_effect_stops.size()==stops+1); // no repeated stop on checkpoint redraw
        orb_set_position(10000,10000);
    }
    Pellets.init();
    std::puts("Sariel arena timeline: all ranks/quotas/repeated attack rings,49 quiet+60 gust updates,6000 row RNG draws+next quota,three cue10 events,source49/0 clock rewinds/dress puts, frozen shield/birds/health/damage and phase3 non-victory limit passed");
}

int transition_wind_texel(int x,int y)
{
    const u16 entry=BG_MAP_RAM(8)[(x/256)*1024+(y/8)*32+(x%256)/8];
    const auto *gfx=reinterpret_cast<const u8*>(BG_TILE_RAM(0));
    return (gfx[(entry&1023)*32+(y%8)*4+(x%8)/2]>>((x&1)*4))&15;
}
unsigned transition_wind_colour(unsigned shape,unsigned variant,unsigned row)
{
    // Independent wide-integer reference for the cosmetic colour hash. Shape
    // placement is tested statistically below, not against a second RNG copy.
    uint64_t value=shape*12+variant*4+row+0x243F6A88u;
    value=((value^(value>>16))*0x7FEB352Du)&0xFFFFFFFFu;
    value=((value^(value>>15))*0x846CA68Bu)&0xFFFFFFFFu;
    value^=value>>16;const unsigned source[]={2,3,4,3,2};
    return source[value%5]-1;
}

void transition_art_oracle()
{
    const auto source=read_sariel("sariel-pages.bin"),pal=read_sariel("sariel-palettes.bin"),shield=read_sariel("BOSS6_1.BOS"),dress=read_sariel("BOSS6_3.BOS"),arena2=read_sariel("sariel-arena2.bin"),bird_art=read_sariel("BOSS6GR2.GRC");
    const auto count=test_obj_count,used=test_obj_used,blocks=test_heap_count,bytes=test_heap_bytes,old_limit=test_heap_limit;
    test_heap_limit=bytes+1400000;camera.snap_center();SarielView view;assert(view.begin());
    const auto heaps=test_heap_attempts,objects=test_obj_attempts;
    IndexedOracle indexed;
    std::vector<u8> page1(source.begin()+512000,source.end());
    for(int i=1;i<=8;++i) {bos_source(page1,shield,i%4,304,144);bos_source(page1,dress,i%4,280,192);}
    auto page0=page1;std::vector<u8> coverage(320*192);
    SarielOpening boss;boss.reset(true,true,true);auto &s=const_cast<SarielOpeningState&>(boss.state());
    s.phase=2;s.shield_puts=s.dress_puts=8;s.shield=s.dress=0;
    s.birds[0]={320,125,1,-3,0,6,true};s.birds[1]={306,203,-3,0,0,7,true};s.birds[2]={112,310,-2,-2,0,6,true};
    s.star_visible=true;s.star_x=317*16;s.star_y=115*16;
    const auto star=read_sariel("BOSS6GR3.GRC");
    int last_puts=8;
    unsigned revealed=0,occluded=0,non_air_black=0;
    auto commit=[&]() {canvas_buffer_prepare();REG_VCOUNT=191;assert(!view.present());REG_VCOUNT=192;assert(view.present());};
    for(int tick=0;tick<=114;++tick) {
        if(tick>0 && tick<=109) boss.update();
        if(tick==109) {page1=arena2;bos_source(page1,dress,0,280,192);page0=page1;}
        else if(s.dress_puts!=last_puts) bos_source(page1,dress,s.dress,280,192);
        page0=page1;
        std::fill(coverage.begin(),coverage.end(),0);
        if(!s.arena) {
            for(const auto &b:s.birds) if(b.alive) scaled_mask_reference(coverage,bird_art,b.x,b.y,b.cel,15,true);
            scaled_mask_reference(coverage,star,317,115,0,2);
        }
        last_puts=s.dress_puts;
        auto state=s;state.flash=tick%11==0;const bool bomb=tick%17==0;video_bomb_prepare(bomb,bomb ? 60 : -1,tick*40);
        const int cameras[]={0,1,32,63,64,32};camera.left=cameras[tick%6];
        const auto before=view.work();const auto rng=irand_state();canvas_begin_frame();canvas_playfield_clip(true);assert(view.compose(state));canvas_playfield_clip(false);commit();
        indexed.compose(state);indexed.check();
        const auto after=irand_state();assert(!std::memcmp(&rng,&after,sizeof(rng)));
        for(int y=0;y<192;++y) for(int x=0;x<256;++x) {
            const int wx=(camera.left+x)*2,wy=16+y*2;
            const int samples[]={page0[wy*640+wx],page0[wy*640+wx+1],page0[(wy+1)*640+wx],page0[(wy+1)*640+wx+1]};
            const int raw=reinterpret_cast<const u8*>(BG_BMP_RAM(4))[y*512+camera.left+x];
            const bool air=indexed.index(x,y)==0;
            assert(bool(raw)==!air); // source-keyed alpha, including bomb/flash
            if(!state.arena && !air && !BG_PALETTE[raw]) ++non_air_black;
            u16 actual=sariel_scenery_pixel(x,y);bool foreground=false;
            const int wind_x=(x+test_bgs[g_bg_id_tiles].x+1024)%512;
            const int wind=(tick>=50 && tick<109 && y>=24) ? transition_wind_texel(wind_x,y) : 0;
            if(wind) {
                if(air) {actual=0x8000|BG_PALETTE[240+wind];++revealed;}
                else ++occluded;
            }
            for(int slot:{BOSS_OAM_SLOT,BOSS_OAM_SLOT+1}) {
                const auto &obj=test_objs[slot];assert(obj.hidden==bool(state.arena));
                const int px=x-obj.x,py=y-obj.y,side=slot==BOSS_OAM_SLOT ? 64 : 32;
                if(obj.hidden || px<0 || py<0 || px>=side || py>=side) continue;
                const auto *tex=reinterpret_cast<const u8*>(obj.gfx);const int index=tex[((py/8)*(side/8)+px/8)*64+py%8*8+px%8];
                if(index) {actual=32768|SPRITE_PALETTE[index];foreground=true;}
            }
            if(g_canvas_target[y*256+x]) {actual=g_canvas_target[y*256+x];foreground=true;}
            u16 expected=foreground ? average_sariel(pal.data()+96,samples,state.flash,bomb) : indexed.color(x,y,state.flash,bomb);
            const int ink=coverage[y*320+camera.left+x];
            if(ink) expected=solid_sariel(pal.data()+96,ink,state.flash,bomb);
            if(wind && air && !foreground) {
                const int color=wind+1,wind_samples[]={color,color,12,12};
                expected=average_sariel(pal.data()+96,wind_samples,state.flash,bomb);
            }
            if(actual!=expected) std::fprintf(stderr,"gust pixel tick=%d xy=%d,%d actual=%04x expected=%04x\n",tick,x,y,actual,expected);
            assert(actual==expected);
        }
        assert(view.work().gust_writes==before.gust_writes);
        if(tick<109) {
            const auto &bg=test_bgs[g_bg_id_tiles];assert(bg.visible==(tick>=50));
            if(tick>=50) {
                assert(bg.priority==3 && bgGetPriority(g_bg_id_background)==2 && bg.x==-(s.gust_serial-1)*8 && bg.x%4==0);
                for(int y=0;y<192;++y) for(int x=0;x<256;++x) {
                    // Decode real two-screenblock4bpp VRAM, independently of
                    // the renderer's tile-generation and RGB lookup paths.
                    const int mx=(x+bg.x+1024)%512,my=y;
                    const u16 entry=BG_MAP_RAM(8)[(mx/256)*1024+(my/8)*32+(mx%256)/8];
                    const int actual=transition_wind_texel(mx,my);
                    int expected=0;
                    if(y>=24 && !(y&1)) {
                        const unsigned tile=entry&1023;assert(tile>=1 && tile<244);
                        const unsigned shape=(tile-1)/3,variant=(tile-1)%3,row=(y%8)/2;
                        const unsigned powers[]={1,3,9,27},position=(shape/powers[row])%3;
                        if(position && mx%8/4==int(position-1)) expected=transition_wind_colour(shape,variant,row);
                    }
                    assert(actual==expected);
                    if(actual) {
                        const int color=actual+1,samples[]={color,color,12,12};
                        assert((0x8000|BG_PALETTE[(entry>>12)*16+actual])==average_sariel(pal.data()+96,samples,state.flash,bomb));
                    }
                }
                if(tick==50) {
                    // Exact4-wide,1-high bars on a4px X grid, every other
                    // scanline. Blank variants vary gaps without speckling.
                    unsigned dots=0;
                    for(int y=24;y<192;++y) for(int x=0;x<512;++x) {
                        const int ink=transition_wind_texel(x,y);
                        if(y&1) assert(!ink);
                        if(!ink) continue;
                        ++dots;const int first=x&~3;
                        for(int dx=0;dx<4;++dx) assert(transition_wind_texel(first+dx,y)==ink);
                        assert(!transition_wind_texel((first+511)%512,y) && !transition_wind_texel((first+4)%512,y));
                    }
                    assert(dots>168*512*13/100 && dots<168*512*18/100); // expected15.625%, natural random variation
                    for(int y=24;y<192;y+=2) for(int left=0;left<512;left+=256) {
                        int visible=0;for(int x=left;x<left+256;++x) visible+=bool(transition_wind_texel(x,y));
                        assert(visible>0); // full-screen from first frame
                    }
                    // Not just differently coloured copies of short stripes:
                    // both coverage AND ink on every visible ink row have a
                    // fundamental512px period, beyond the entire viewport.
                    for(int y=24;y<192;y+=2) for(int period=1;period<512;++period) {
                        bool ink_repeat=true,mask_repeat=true;
                        for(int x=0;x<512 && (ink_repeat || mask_repeat);++x) {
                            const int a=transition_wind_texel(x,y),b=transition_wind_texel((x+period)%512,y);
                            ink_repeat&=a==b;mask_repeat&=bool(a)==bool(b);
                        }
                        assert(!ink_repeat && !mask_repeat);
                    }
                }
            }
        }
        const auto frozen=view.work();canvas_begin_frame();assert(view.compose(state));commit();
        assert(view.work().gust_writes==frozen.gust_writes && view.work().background_bytes==frozen.background_bytes && view.work().sprite_bytes==frozen.sprite_bytes && view.work().background_stage_pixels==frozen.background_stage_pixels);
        assert(view.work().gust_rgb_pixels==frozen.gust_rgb_pixels && view.work().gust_seed_pixels==frozen.gust_seed_pixels && view.work().gust_upload_bytes==frozen.gust_upload_bytes && view.work().gust_full_refreshes==frozen.gust_full_refreshes);
        assert(view.work().wind_tile_bytes==frozen.wind_tile_bytes && view.work().wind_map_bytes==frozen.wind_map_bytes && view.work().wind_palette_writes==frozen.wind_palette_writes);
        assert(test_heap_attempts==heaps && test_obj_attempts==objects);video_bomb_reset();
    }
    auto cache=read_sariel("nitro:/sariel_art.bin");const unsigned footer=cache.size()-130992;
    assert(revealed>100 && occluded>100 && non_air_black>0);
    for(unsigned field:{0u,4u,8u,12u,16u,20u,24u,28u}) {auto bad=cache;bad[footer+field]^=255;assert(!sariel_art_asset_valid(bad.data(),bad.size()));}
    view.end();test_heap_limit=old_limit;assert(test_obj_count==count && test_obj_used==used && test_heap_count==blocks && test_heap_bytes==bytes);camera.snap_center();
    std::puts("Sariel hardware gust pixels: random independent rows/exact4x1 bars/every2 scanlines/8px motion, natural density variation/512px periods/full-screen first frame, source COL_AIR-only underlay and opaque mixed+black edges, native colour/boss/canvas/A2/camera/effect/frozen oracles,zero allocations and1.4MB renderer budget passed");
}

void wind_randomness_oracle()
{
    const auto saved_random=irand_state();u32 fingerprints[8]{};
    camera.snap_center();orb_set_position(10000,10000);
    for(unsigned trial=0;trial<9;++trial) {
        initialize_irand(0x7120+(trial%8)*97);
        SarielOpening boss;boss.reset(true,true,true);
        auto &s=const_cast<SarielOpeningState&>(boss.state());s.phase=2;
        for(int i=0;i<50;++i) boss.update();
        assert(s.gust_serial==1 && !s.checkpoint);
        SarielView view;assert(view.begin());
        const auto random=irand_state();const auto heaps=test_heap_attempts,objects=test_obj_attempts;
        canvas_begin_frame();assert(view.compose(s));canvas_buffer_prepare();REG_VCOUNT=192;assert(view.present());
        bool cells[84][128]{};unsigned columns[128]{},occupied=0,halves[2]{};u32 fingerprint=2166136261u;
        for(int row=0;row<84;++row) for(int x=0;x<128;++x) {
            const int ink=transition_wind_texel(x*4,24+row*2);
            cells[row][x]=bool(ink);columns[x]+=bool(ink);occupied+=bool(ink);halves[x&1]+=bool(ink);
            fingerprint=(fingerprint^ink)*16777619u;
        }
        for(int row=0;row<84;++row) for(int x=0;x<128;++x)
            assert(!(cells[row][x] && cells[row][(x+1)%128]));
        assert(occupied>84*128*26/100 && occupied<84*128*36/100);
        assert(std::abs(int(halves[0])-int(halves[1]))<int(occupied/10));
        for(auto n:columns) assert(n>4 && n<51); // no dead/full repeating column rails
        auto uncorrelated=[](unsigned joint,unsigned a,unsigned b,unsigned n) {
            const double p=double(a+b)/(2*n),cov=double(joint)/n-double(a)*b/(double(n)*n);
            assert(cov>-.12*p*(1-p) && cov<.12*p*(1-p));
        };
        // Minimum spacing intentionally anticorrelates immediate neighbours.
        // Beyond it there must be no recurring horizontal stripes or shared
        // patterns across adjacent scanlines/the four rows of a text tile.
        for(int lag:{4,8,16,32,64}) {
            unsigned joint=0;for(int row=0;row<84;++row) for(int x=0;x<128;++x)
                joint+=cells[row][x] && cells[row][(x+lag)%128];
            uncorrelated(joint,occupied,occupied,84*128);
        }
        for(int lag:{1,2,3,4,8}) {
            unsigned joint=0,a=0,b=0;
            for(int row=0;row<84-lag;++row) for(int x=0;x<128;++x) {
                joint+=cells[row][x] && cells[row+lag][x];a+=cells[row][x];b+=cells[row+lag][x];
            }
            uncorrelated(joint,a,b,(84-lag)*128);
        }
        if(trial<8) {
            for(unsigned i=0;i<trial;++i) assert(fingerprint!=fingerprints[i]);
            fingerprints[trial]=fingerprint;
        } else assert(fingerprint==fingerprints[0]);
        const auto work=view.work();const auto dma=test_dma_copy_bytes;
        canvas_begin_frame();assert(view.compose(s));canvas_buffer_prepare();REG_VCOUNT=192;assert(view.present());
        assert(view.work().wind_tile_bytes==work.wind_tile_bytes && view.work().wind_map_bytes==work.wind_map_bytes && test_dma_copy_bytes==dma);
        const auto after=irand_state();assert(!std::memcmp(&random,&after,sizeof(random)));
        assert(test_heap_attempts==heaps && test_obj_attempts==objects);view.end();
    }
    irand_restore(saved_random);
    std::puts("Sariel wind randomness:8 independent seeds+deterministic replay, natural density/left-right balance, no column rails or horizontal/vertical coverage correlations, separated4x1 bars, frozen zero-DMA replays and unchanged gameplay RNG/heap/OBJ passed");
}

size_t sariel_hit_background_dma;
void damage_scroll_oracle()
{
    player_initialize();shots_initialize();invincible=true;video_bomb_reset();
    unsigned refreshes=0,commits=0;
    for(int left:{0,32,64}) {
        camera.left=left;SarielView view;assert(view.begin());SarielOpening boss;boss.reset(true,true,true);
        orb_set_position(314,104);boss.update();assert(boss.state().health.hp==17);
        orb_set_position(10000,10000);
        for(int tick=0;tick<45;++tick) {
            if(tick) boss.update();
            assert(boss.state().health.hp==17);
            const auto random=irand_state();const auto state=boss;
            canvas_begin_frame();assert(view.compose(boss.state()));canvas_buffer_prepare();
            sariel_hit_background_dma=0;
            // A deliberately slow background copy crosses into visible time.
            // This is an ordering regression, not an emulator/timing estimate:
            // affine references MUST already be committed before that copy.
            test_dma_copy_hook=[](void *out,size_t size) {
                const auto address=reinterpret_cast<uintptr_t>(out),base=reinterpret_cast<uintptr_t>(BG_BMP_RAM(4));
                if(address>=base && address<base+128*1024) {
                    sariel_hit_background_dma+=size;
                    if(sariel_hit_background_dma>=48*1024) REG_VCOUNT=24;
                }
            };
            test_bg_update_hook=[]() {assert(REG_VCOUNT>=192 && sariel_hit_background_dma==0);};
            REG_VCOUNT=192;assert(view.present());++commits;
            test_bg_update_hook=nullptr;test_dma_copy_hook=nullptr;
            if(sariel_hit_background_dma) {assert(!tick && sariel_hit_background_dma==61440+2688+6400 && REG_VCOUNT==24);++refreshes;}
            for(int id:{g_bg_id_tiles,g_bg_id_background,g_bg_id_canvas}) assert(test_bgs[id].y==0);
            assert(test_bgs[g_bg_id_background].x==left && test_bgs[g_bg_id_canvas].x==0);
            assert(test_objs[BOSS_OAM_SLOT].x==camera.x(280) && test_objs[BOSS_OAM_SLOT].y==Camera::y(192));
            assert(test_objs[BOSS_OAM_SLOT+1].x==camera.x(304) && test_objs[BOSS_OAM_SLOT+1].y==Camera::y(144));
            const auto after=irand_state();assert(!std::memcmp(&random,&after,sizeof(random)) && !std::memcmp(&state,&boss,sizeof(boss)));
        }
        REG_VCOUNT=192;view.end();
    }
    assert(refreshes==3 && commits==135);camera.snap_center();
    std::puts("Sariel damage scroll: real orb hit/45-frame recovery/three cameras, palette-only flashes/no index uploads, affine commits BEFORE initial scanout-crossing copy, unchanged controller/RNG passed");
}

void transition_layer_ownership_oracle()
{
    const std::vector<u16> original(BG_TILE_RAM(0),BG_TILE_RAM(0)+32768);
    const std::vector<u16> palette(BG_PALETTE+240,BG_PALETTE+256);
    const std::vector<u16> sub(test_sub_vram.pixels,test_sub_vram.pixels+65536),subpal(BG_PALETTE_SUB,BG_PALETTE_SUB+256);
    const std::vector<TestBg> sub_bgs(test_bgs+4,test_bgs+8);
    const int priority=bgGetPriority(g_bg_id_tiles);const bool visible=test_bgs[g_bg_id_tiles].visible;
    for(int mode=0;mode<4;++mode) {
        for(int i=0;i<3904;++i) BG_TILE_RAM(0)[i]=u16(i*37+mode);
        for(int i=0;i<2048;++i) BG_MAP_RAM(8)[i]=u16(i*71+mode);
        for(int i=0;i<16;++i) BG_PALETTE[240+i]=u16(i*83+mode);
        bgSetPriority(g_bg_id_tiles,1);if(mode&1) bgShow(g_bg_id_tiles);else bgHide(g_bg_id_tiles);
        const std::vector<u16> saved(BG_TILE_RAM(0),BG_TILE_RAM(0)+32768),saved_pal(BG_PALETTE+240,BG_PALETTE+256);
        SarielView view;assert(view.begin());SarielOpening boss;boss.reset(true,true,true);
        auto &s=const_cast<SarielOpeningState&>(boss.state());s.phase=2;s.shield_puts=s.dress_puts=8;s.shield=s.dress=0;
        if(mode>=2) for(int i=0;i<55;++i) boss.update();
        canvas_begin_frame();assert(view.compose(s));
        assert(std::equal(saved.begin(),saved.end(),BG_TILE_RAM(0)) && std::equal(saved_pal.begin(),saved_pal.end(),BG_PALETTE+240));
        if(mode!=0) {
            canvas_buffer_prepare();REG_VCOUNT=192;assert(view.present(3));
            if(mode>=2) assert(test_bgs[g_bg_id_tiles].x==-(s.gust_serial-1)*8 && test_bgs[g_bg_id_tiles].y==-3);
            if(mode>=2) assert(bgGetPriority(g_bg_id_tiles)==3 && bgGetPriority(g_bg_id_background)==2);
        }
        if(mode==3) {
            s.phase=3;s.arena=1;s.checkpoint=true;
            canvas_begin_frame();assert(view.compose(s));canvas_buffer_prepare();REG_VCOUNT=192;assert(view.present(0));
            assert(std::equal(saved.begin(),saved.end(),BG_TILE_RAM(0)) && std::equal(saved_pal.begin(),saved_pal.end(),BG_PALETTE+240));
            assert(test_bgs[g_bg_id_tiles].visible && bgGetPriority(g_bg_id_tiles)==1);
            assert(bgGetPriority(g_bg_id_background)==3);
        }
        REG_VCOUNT=100;const auto blanks=test_vblank_count;view.end();assert(test_vblank_count>blanks || mode==3);
        assert(std::equal(saved.begin(),saved.end(),BG_TILE_RAM(0)) && std::equal(saved_pal.begin(),saved_pal.end(),BG_PALETTE+240));
        assert(test_bgs[g_bg_id_tiles].visible==bool(mode&1) && bgGetPriority(g_bg_id_tiles)==1);
        assert(test_bgs[g_bg_id_tiles].x==camera.left && !test_bgs[g_bg_id_tiles].y);
        assert(bgGetPriority(g_bg_id_background)==3);
        assert(std::equal(sub.begin(),sub.end(),test_sub_vram.pixels) && std::equal(subpal.begin(),subpal.end(),BG_PALETTE_SUB));
        assert(!std::memcmp(sub_bgs.data(),test_bgs+4,sub_bgs.size()*sizeof(TestBg)));
    }
    std::copy(original.begin(),original.end(),BG_TILE_RAM(0));std::copy(palette.begin(),palette.end(),BG_PALETTE+240);
    bgSetPriority(g_bg_id_tiles,priority);if(visible) bgShow(g_bg_id_tiles);else bgHide(g_bg_id_tiles);
    std::puts("Sariel wind ownership: compose-only/quiet/active abort/arena handoff, exact tile+map+palette+priority+visibility restoration, signed shake scrolling and untouched sub-engine passed");
}

void transition_performance_oracle()
{
    player_initialize();invincible=true;orb_set_position(10000,10000);
    for(int moving=0;moving<2;++moving) {
    camera.snap_center();int direction=3;
    SarielView view;assert(view.begin());SarielOpening boss;boss.reset(true,true,true);
    auto &s=const_cast<SarielOpeningState&>(boss.state());s.phase=2;s.shield_puts=s.dress_puts=8;s.shield=s.dress=0;
    unsigned dense_pixels=0,dense_tiles=0;size_t transfers=0;
    for(int tick=0;tick<=109;++tick) {
        if(tick) boss.update();
        if(moving && tick>0 && tick<109) {
            if(camera.left+direction<0 || camera.left+direction>64) direction=-direction;
            camera.left+=direction;
        }
        const auto before=view.work();const auto dma=test_dma_copy_bytes;
        canvas_begin_frame();assert(view.compose(s));canvas_buffer_prepare();REG_VCOUNT=192;assert(view.present());
        if(tick>0 && tick<109) {
            assert(view.work().gust_seed_pixels==before.gust_seed_pixels && view.work().gust_full_refreshes==before.gust_full_refreshes);
            assert(!view.work().gust_rgb_pixels && !view.work().gust_scan_words && !view.work().gust_upload_bytes);
            const unsigned tile_bytes=tick==50 ? 7808 : 0;
            const unsigned map_bytes=tick==50 ? 4096 : 0;
            assert(view.work().wind_tile_bytes-before.wind_tile_bytes==tile_bytes);
            assert(view.work().wind_map_bytes-before.wind_map_bytes==map_bytes);
            assert(test_dma_copy_bytes-dma==tile_bytes+map_bytes);
            assert(view.work().palette_writes==before.palette_writes);
            assert(view.work().background_stage_pixels==before.background_stage_pixels);
        }
        if(tick>=50 && tick<109) {
            dense_pixels+=view.work().bird_pixels-before.bird_pixels;
            dense_tiles+=view.work().bird_tiles-before.bird_tiles;
            transfers+=test_dma_copy_bytes-dma;
        }
    }
    std::fprintf(stderr,"Sariel %s-camera Air-keyed underlay gust work: dense pixels=%u tile blits=%u transfer bytes=%zu (one texture + one map; ordinary gust frames zero)\n",moving ? "moving" : "fixed",dense_pixels,dense_tiles,transfers);
    assert(dense_pixels==0 && dense_tiles==0); // persistent gusts must NOT replay the full tile compositor
    assert(!view.work().gust_seed_pixels && !view.work().gust_full_refreshes);
    assert(view.work().wind_tile_bytes==7808 && view.work().wind_map_bytes==4096 && view.work().wind_scroll_updates==59);
    view.end();
    }
    camera.snap_center();
    transition_layer_ownership_oracle();
    wind_randomness_oracle();
    damage_scroll_oracle();
}
