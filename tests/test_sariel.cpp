#define SARIEL_INDEXED_FLASH_CASE
#include "sariel_test.hpp"
namespace sariel_test {
std::vector<u8> read_sariel(const char *name) {
    std::ifstream f(name,std::ios::binary);assert(f.good());return {std::istreambuf_iterator<char>(f),{}};
}
void opening_oracle()
{
    player_initialize();invincible=true;shots_initialize();orb_set_position(10000,10000);
    for(int difficulty=0;difficulty<4;++difficulty) {
        rank=rank_t(difficulty);initialize_irand(570+difficulty);
        const int until=irand()%6+1;int x[10],y[10],target[10];
        for(int i=0;i<10;++i) {x[i]=120+irand()%400;y[i]=100+irand()%100;}
        for(auto &v:target) v=irand()%640;
        const auto random=irand_state();initialize_irand(570+difficulty);
        SarielOpening boss;boss.reset();ShootoutLaser expected[10]{};
        const auto sounds=test_effects.size();const int score=stage_score;
        for(int f=1;f<=201;++f) {
            boss.update();const auto &s=boss.state();
            assert(s.health.hp==18 && s.hp_displayed==std::min(f,18) && !s.flash);
            assert(s.shield==(f<10 ? -1 : f%40/10) && s.dress==(f<15 ? -1 : f%60/15));
            assert(s.shield_puts==f/10 && s.dress_puts==f/15);
            assert(s.circle==(f>=50 && f<150 && f%10<8 ? (f-50)/10 : -1));
            if(s.circle>=0) assert(s.radius==64-(f%10)*8);
            if(f>=50) for(int i=0;i<10;++i) assert(s.spawner_x[i]==x[i] && s.spawner_y[i]==y[i]);
            if(f>=59 && f<150 && f%10==9) {
                const int speeds[]={68,72,76,80},i=(f-59)/10;
                assert(shootout_laser_spawn(expected[i],x[i],y[i],target[i],400,speeds[difficulty],25,5));
            }
            for(int i=0;i<10;++i) assert(!std::memcmp(&s.lasers[i],&expected[i],sizeof(expected[i])));
            assert(s.patterns_until_next==until && s.patterns_done==(f==201 && until!=1) && s.checkpoint==(f==201));
            if(f==201) assert(s.phase==(until==1 ? 2 : 1) && !s.frame && s.pattern==(until==1 ? 0 : 1));
            boss.update_lasers();if(f<201) for(auto &l:expected) shootout_laser_update(l);
            assert(!player_is_hit && stage_score==score);
        }
        assert(test_effects.size()==sounds+10);
        const auto after=irand_state();assert(!std::memcmp(&random,&after,sizeof(random)));
        const auto frozen=boss;boss.update(true);boss.update_lasers();assert(!std::memcmp(&frozen,&boss,sizeof(boss)));
    }
    for(int x:{279,280,281,295,296,313,314,344,345,346,347}) for(int y:{103,104,119,120,135,136,137,183,184,185}) {
        orb_set_position(x,y);SarielOpening boss;boss.reset();const int score=stage_score;boss.update();
        const bool hit=(x>=280 && x<=344 && y>=120 && y<=184) || (x>=314 && x<=346 && y>=104 && y<=136);
        assert(boss.state().health.hp==18-int(hit) && stage_score==score+10000*int(hit));
    }
    orb_set_position(10000,10000);SarielOpening boss;boss.reset();
    for(int i=0;i<18;++i) boss.update(true);
    assert(boss.state().checkpoint && boss.state().phase==99 && !boss.state().health.hp);
    std::puts("Sariel opening gameplay: four ranks/count draw+30 laser RNG requests,10 shrinking rings/lasers/source speeds/ages, shield/dress clocks/18HP fill, face+shield inclusive bounds/10000 damage, HP0 form-change vs next-pattern non-victory freezes passed");
}
void vortex_initialize(int seed) {initialize_irand(seed);irand();} // emulate an already-running stage RNG
int vortex_seed(int first,int second,int quota)
{
    for(unsigned trial=1;trial<10000;++trial) {
        const int seed=int((trial*2654435761u)&0x7fffffffu);
        vortex_initialize(seed);const int count=irand()%6+1;
        for(int i=0;i<30;++i) irand();
        const int a=irand()%2,b=irand()%2;
        if((quota==3 ? count>2 : count==quota) && a==first && b==second) return seed;
    }
    assert(false);return 0;
}
void vortex_oracle()
{
    player_initialize();invincible=true;shots_initialize();orb_set_position(10000,10000);
    const int old_speed=pellet_speed;pellet_speed=0;
    for(int difficulty=0;difficulty<4;++difficulty) for(int first=0;first<2;++first) for(int second=0;second<2;++second) {
        rank=rank_t(difficulty);const int seed=vortex_seed(first,second);
        vortex_initialize(seed);irand();for(int i=0;i<30;++i) irand();
        const auto before_directions=irand_state();irand();const auto after_first=irand_state();irand();const auto after_second=irand_state();
        vortex_initialize(seed);SarielOpening boss;boss.reset(true);
        for(int f=1;f<=201;++f) {boss.update();boss.update_lasers();}
        assert(!boss.state().checkpoint && boss.state().pattern==1 && !boss.state().frame);
        int xs[2]={0,608},ys[2]={200,200};const auto sounds=test_effects.size();
        for(int f=1;f<=320;++f) {
            Pellets.init();boss.update();const auto &s=boss.state();
            const auto random=irand_state();const auto &expected_random=f<200 ? before_directions : f<240 ? after_first : after_second;
            assert(!std::memcmp(&random,&expected_random,sizeof(random)));
            int wand=f<2 ? 0 : f<16 ? 1 : 2;
            if(first==1 && f>=200) wand=0;
            if(f>=240 && first==second && second==0) wand=0;
            if(first==1 && second==1 && f>=242) wand=f<256 ? 1 : 2;
            if(f==320) wand=0;
            assert(s.wand==wand && s.dir_first==(f<200 ? -1 : first) && s.dir_second==(f<240 ? -1 : second));
            assert(s.vortex_cel==(f<50 || f==320 ? -1 : f%3));
            const int stop=140+difficulty*5;
            struct Shot {int x,y,a;bool group;};std::vector<Shot> shots;
            if(f>=50 && f<320) for(int i=0;i<2;++i) {
                if(f>=100 && f<stop) {xs[i]+=i ? -5 : 5;ys[i]-=2;}
                if(f>=200 && f<240) xs[i]+=first ? -2 : 2;
                if(f>=240) xs[i]-=first!=second ? (second ? -2 : 2) : (second ? -4 : 4);
                assert(s.vortex_x[i]==xs[i] && s.vortex_y[i]==ys[i]);
                if(f%4) continue;
                auto emit=[&](int a,bool group=false) {shots.push_back({xs[i]+12,ys[i]+12,a&255,group});};
                emit(64,f<stop);
                if(f>=100 && f<stop) emit(iatan2(400-ys[i]+12,(i ? 80 : -80)+12));
                if(f>=stop) {const int a=iatan2(400-12-ys[i],xs[1-i]-xs[i]);emit(a);emit(128-a);}
            }
            assert(Pellets.alive_count()==int(shots.size()));
            for(unsigned i=0;i<shots.size();++i) {
                const auto &p=Pellets.p[i];const auto &q=shots[i];const int speed=112+difficulty*6;
                assert(p.cur_left.v==q.x*16 && p.cur_top.v==q.y*16 && p.speed.v==(q.group ? speed : 0));
                assert(p.from_group==(q.group ? PG_1 : PG_NONE));
                assert(p.velocity.x.v==(q.group ? 0 : (speed*Cos8(q.a))>>8));
                assert(p.velocity.y.v==(q.group ? speed : (speed*Sin8(q.a))>>8));
            }
            assert(s.checkpoint==(f==320));boss.update_lasers();
        }
        assert(test_effects.size()==sounds && boss.state().pattern==2 && !boss.state().frame && boss.state().patterns_done==2);
        const auto frozen=boss;boss.update(true);assert(!std::memcmp(&frozen,&boss,sizeof(boss)));
    }
    // Do not force vortices when the source quota asks for the arena transition.
    for(int quota=1;quota<=2;++quota) {
        vortex_initialize(vortex_seed(0,0,quota));SarielOpening boss;boss.reset(true);
        const int end=quota==1 ? 201 : 521;
        for(int f=1;f<=end;++f) {boss.update();assert(boss.state().checkpoint==(f==end));}
        assert(boss.state().phase==2 && !boss.state().frame && !boss.state().patterns_done);
    }
    vortex_initialize(vortex_seed(1,1,1));SarielOpening grace;grace.reset(true);
    for(int f=1;f<=200;++f) grace.update(f==200);
    for(int f=201;f<=240;++f) {grace.update();assert(!grace.state().checkpoint);}
    grace.update();assert(grace.state().phase==2 && grace.state().checkpoint);
    vortex_initialize(vortex_seed(0,1));SarielOpening defeated;defeated.reset(true);
    for(int f=0;f<301;++f) defeated.update();
    for(int hit=0;hit<18;++hit) defeated.update(true);
    assert(defeated.state().phase==99 && defeated.state().checkpoint && !defeated.state().health.hp);
    const auto frozen=defeated;defeated.update();defeated.update_lasers();assert(!std::memcmp(&frozen,&defeated,sizeof(defeated)));
    pellet_speed=old_speed;Pellets.init();
    std::puts("Sariel vortices: all ranks/four direction branches, sequential launch/angle/speed oracles, exact2 RNG draws, wand2/16/200/240/re-raise timing,320-frame bird/arena checkpoints and hit-grace quota ordering passed");
}
void bos_source(std::vector<u8> &page,const std::vector<u8> &bos,int cel,int left,int top)
{
    const int bw=bos[4],h=bos[6],plane=bw*h,start=64+cel*plane*5;
    for(int y=0;y<h;++y) for(int x=0;x<bw*8;++x) {
        const int p=y*bw+x/8,bit=0x80>>(x%8);if(bos[start+p]&bit) continue;
        int index=0;for(int n=1;n<=4;++n) if(bos[start+p+n*plane]&bit) index|=1<<(n-1);
        page[(top+y)*640+left+x]=index; // includes opaque source color15
    }
}
u16 average_sariel(const u8 *palette,const int (&samples)[4],bool flash,bool bomb,int inversion)
{
    int rgb[3]{};
    for(int p:samples) for(int c=0;c<3;++c) {
        const int normal=flash && p>=3 && p<=5 ? 15 : palette[p*3+c];
        rgb[c]+=((normal*(16-inversion)+palette[(p^2)*3+c]*inversion)*17/16)/4;
    }
    const u16 normal=RGB15(rgb[0]/8,rgb[1]/8,rgb[2]/8);
    return 0x8000|(bomb ? video_bomb_indigo(normal) : normal);
}
u16 sariel_scenery_pixel(int x,int y)
{
    const int index=reinterpret_cast<const u8*>(BG_BMP_RAM(4))[y*512+camera.left+x];
    return 0x8000|BG_PALETTE[index];
}
void art_oracle()
{
    const auto source=read_sariel("sariel-pages.bin"),palettes=read_sariel("sariel-palettes.bin"),masks=read_sariel("sariel-masks.bin");
    const auto shield=read_sariel("BOSS6_1.BOS"),dress=read_sariel("BOSS6_3.BOS");
    const auto blocks=test_heap_count,bytes=test_heap_bytes,object_count=test_obj_count,object_bytes=test_obj_used;
    const std::vector<u16> background(BG_BMP_RAM(4),BG_BMP_RAM(4)+65536),palette(BG_PALETTE,BG_PALETTE+256),actors(SPRITE_PALETTE,SPRITE_PALETTE+256);
    camera.snap_center();
    for(int fail=0;fail<3;++fail) {
        SarielView denied;test_heap_fail_after=fail;assert(!denied.begin());test_heap_fail_after=-1;
        if(!std::strstr(denied.error(),"RAM allocation failed")) std::fprintf(stderr,"Sariel denied allocation%d: %s\n",fail,denied.error());
        assert(std::strstr(denied.error(),"RAM allocation failed"));
        assert(!g_canvas_target && test_heap_count==blocks && test_heap_bytes==bytes);
    }
    {
        SarielView denied;test_obj_fail_after=0;assert(!denied.begin());test_obj_fail_after=-1;
        assert(std::strstr(denied.error(),"Shield OBJ allocation failed"));
        assert(!g_canvas_target && test_heap_count==blocks && test_heap_bytes==bytes && test_obj_count==object_count);
    }
    const auto old_limit=test_heap_limit;test_heap_limit=bytes+1400000;
    SarielView view;assert(view.begin() && test_bgs[3].wrap && !g_canvas_target);
    assert(test_obj_count==object_count+1 && test_obj_used==object_bytes+1024);
    const auto heap=test_heap_attempts,objects=test_obj_attempts;
    auto commit=[&]() {canvas_buffer_prepare();REG_VCOUNT=191;assert(!view.present());REG_VCOUNT=192;assert(view.present());};
    SarielIntro intro;SarielIntroFrame f;int scroll=0,diagonal=0,flashes=0;int last=400,step=-1,holds[130]{};
    int previous_phase=-1,previous_step=-1,previous_inversion=-1;camera.snap_center();
    while(intro.next(f)) {
        if(f.phase==SarielIntroFrame::Scroll) {assert(f.line==--last);++scroll;}
        else if(f.phase==SarielIntroFrame::Diagonal) {++diagonal;assert(f.diagonal>=step);step=f.diagonal;++holds[step];}
        else {
            const int frame=flashes++;
            assert(f.inversion==(frame<16 ? 16 : frame<48 ? 15-(frame-16)/2 : 0));
            assert(f.brightness==(frame<8 ? 16-frame*2 : 0));
            assert((f.phase==SarielIntroFrame::Complete)==(frame==48));
        }
        const auto work=view.work();const auto dma=test_dma_copy_bytes;
        assert(view.compose(f));
        assert(view.work().background_stage_pixels==work.background_stage_pixels);
        const unsigned written=view.work().intro_pixels-work.intro_pixels;
        if(f.phase==SarielIntroFrame::Scroll) assert(written==256*192);
        if(f.phase==SarielIntroFrame::Diagonal && previous_phase==f.phase) {
            if(f.diagonal==previous_step) assert(!written);
            else assert(written<=1600);
        }
        if(f.phase>=SarielIntroFrame::Flash && previous_phase>=SarielIntroFrame::Flash && f.inversion==previous_inversion) assert(!written);
        const bool check=(f.phase==SarielIntroFrame::Scroll ? f.line%37==0 || f.line==399 :
            f.phase==SarielIntroFrame::Diagonal ? f.diagonal%13==0 || f.diagonal==129 : written!=0 || f.phase==SarielIntroFrame::Complete);
        if(check)
        for(int y=0;y<192;++y) for(int x=0;x<256;++x) {
            int samples[4],at=0;
            for(int dy=0;dy<2;++dy) for(int dx=0;dx<2;++dx) {
                const int wx=(camera.left+x)*2+dx,wy=(16+y*2+dy+(f.phase==SarielIntroFrame::Scroll ? f.line : 0))%400;
                int page=2;
                if(f.phase==SarielIntroFrame::Scroll) page=wy>=f.line ? 1 : 0;
                else if(f.phase==SarielIntroFrame::Diagonal) {
                    const int px=x+camera.left,py=y+8,tile=px/4+py/4;
                    page=((tile<=f.diagonal && !masks[(py%8)*24+8+px%8]) ||
                          (tile>=128-f.diagonal && !masks[(py%8)*24+16+px%8])) ? 2 : 1;
                }
                samples[at++]=source[page*256000+wy*640+wx];
            }
            assert(*canvas_at(x,y)==average_sariel(palettes.data()+(f.phase==SarielIntroFrame::Scroll ? 48 : 96),samples,false,false,f.inversion));
        }
        commit();assert(test_dma_copy_bytes==dma && !g_canvas_target); // Konngara direct intro path, no full RAM clear/stream
        assert(REG_MASTER_BRIGHT==(f.brightness ? (1<<14)|f.brightness : 0));
        previous_phase=f.phase;previous_step=f.diagonal;previous_inversion=f.inversion;
    }
    assert(scroll==400 && diagonal==312 && flashes==49);
    for(int i=0;i<130;++i) assert(holds[i]==(i+1)*12/5-i*12/5);
    rank=RANK_NORMAL;SarielOpening boss;boss.reset();orb_set_position(10000,10000);invincible=true;
    IndexedOracle indexed;
    std::vector<u8> page(source.begin()+512000,source.end());std::vector<u16> effects(256*192);
    int last_shield=0,last_dress=0,last_flash=0,source_shield_puts=0,source_dress_puts=0;
    for(int tick=0;tick<=201;++tick) {
        if(tick) boss.update();
        auto state=boss.state();
        state.flash=tick%7==0;const bool bomb=tick%17==0;
        video_bomb_prepare(bomb,bomb ? 60 : -1,tick*40); // no lingering recovery in this independent palette test
        // Independent source page, advanced chronologically once per put.
        // Reconstructing the entire history on every tick adds no coverage.
        while(source_shield_puts<state.shield_puts) bos_source(page,shield,++source_shield_puts%4,304,144);
        while(source_dress_puts<state.dress_puts) bos_source(page,dress,++source_dress_puts%4,280,192);
        const int cameras[]={0,1,31,32,33,63,64,32,0};camera.left=cameras[tick%9];
        const auto frozen=state;const auto random=irand_state();
        const std::vector<u16> old_palette(BG_PALETTE,BG_PALETTE+256);
        std::fill(effects.begin(),effects.end(),0);
        const u16 ink=0xffff;
        u16 drawn_ink=ink;
        auto dot=[&](int x,int y) {
            const int dx=half_floor(x)-camera.left,dy=y/2-8;
            if(x>=0 && x<640 && y>=64 && y<400 && dx>=0 && dx<256 && dy>=24 && dy<192) effects[dy*256+dx]=drawn_ink;
        };
        if(state.circle>=0) {
            // Group the independent angle samples into native byte/row writes;
            // the final group is never flushed by shape_ellipse_arc_put.
            int xs[256],ys[256];
            for(int a=0;a<256;++a) {xs[a]=state.spawner_x[state.circle]+((state.radius*Cos8(a))>>8);ys[a]=state.spawner_y[state.circle]+((state.radius*Sin8(a))>>8);}
            int first=0;
            for(int a=1;a<256;++a) if((xs[a]>>3)!=(xs[first]>>3) || ys[a]!=ys[first]) {
                if(xs[a]>=0 && xs[a]<640 && ys[first]>=0 && ys[first]<400) for(int n=first;n<a;++n) dot(xs[n],ys[n]);
                first=a;
            }
        }
        drawn_ink=0xffff;
        for(const auto &l:state.lasers) if(l.alive) {
            int x=l.start_x,y=l.start_y,previous_x=x>>8,previous_y=y>>8;unsigned dots=0;
            for(int n=0;n<l.length;++n) {
                if((previous_x>>3)!=(x>>11) || previous_y!=(y>>8)) {
                    for(int bit=0;bit<16;++bit) if(dots&(0x8000>>bit)) dot((previous_x&~7)+bit,previous_y);
                    previous_x=x>>8;previous_y=y>>8;dots=0;
                    if(previous_x<0 || previous_x>638 || previous_y<64 || previous_y>399) break;
                }
                dots|=0xf800u>>((x>>8)&7);x+=l.step_x;y+=l.step_y;
            }
        }
        const auto work=view.work();
        canvas_begin_frame();canvas_playfield_clip(true);assert(view.compose(state));canvas_playfield_clip(false);
        assert(std::equal(effects.begin(),effects.end(),g_canvas_target));
        assert(std::equal(old_palette.begin(),old_palette.end(),BG_PALETTE));commit();
        indexed.compose(state);indexed.check();
        auto sprite_pose=[](int puts) {return puts<4 ? puts : 4+puts%4;};
        const int ps=sprite_pose(state.shield_puts),pd=sprite_pose(state.dress_puts);
        if(tick) assert(view.work().background_bytes==work.background_bytes); // flash/camera never rewrite indices
        assert(view.work().background_stage_pixels==work.background_stage_pixels);
        assert(view.work().sprite_bytes-work.sprite_bytes==unsigned((ps!=last_shield ? 1024 : 0)+(pd!=last_dress ? 4096 : 0)));
        assert(view.work().palette_writes-work.palette_writes==unsigned(!tick || int(state.flash)!=last_flash ? 352 : 0));
        last_shield=ps;last_dress=pd;last_flash=state.flash;
        for(int y=0;y<192;++y) for(int x=0;x<256;++x) {
            const int wx=(camera.left+x)*2,wy=16+y*2;
            const int samples[]={page[wy*640+wx],page[wy*640+wx+1],page[(wy+1)*640+wx],page[(wy+1)*640+wx+1]};
            u16 actual=sariel_scenery_pixel(x,y);bool foreground=false;
            for(int slot:{BOSS_OAM_SLOT,BOSS_OAM_SLOT+1}) {
                const auto &obj=test_objs[slot];const int px=x-obj.x,py=y-obj.y,side=slot==BOSS_OAM_SLOT ? 64 : 32;
                assert(!obj.hidden && obj.format==SpriteColorFormat_256Color && obj.priority==OAM_PRIORITY_GAMEPLAY+1);
                if(px<0 || py<0 || px>=side || py>=side) continue;
                const auto *tex=reinterpret_cast<const u8*>(obj.gfx);
                const int index=tex[((py/8)*(side/8)+px/8)*64+(py%8)*8+px%8];
                if(index) {actual=0x8000|SPRITE_PALETTE[index];foreground=true;}
            }
            assert(actual==(foreground ? average_sariel(palettes.data()+96,samples,state.flash,bomb) : indexed.color(x,y,state.flash,bomb)));
        }
        assert(!std::memcmp(&frozen,&state,sizeof(state)));const auto after=irand_state();assert(!std::memcmp(&random,&after,sizeof(random)));
        assert(test_heap_attempts==heap && test_obj_attempts==objects && std::equal(actors.begin(),actors.begin()+112,SPRITE_PALETTE));
        boss.update_lasers();video_bomb_reset();
    }
    auto bad=boss.state();bad.circle=10;assert(!view.compose(bad));
    // At a fixed camera, animation and replay touch no background pixels. This
    // is the performance contract missing from the previous pixel-only tests.
    auto state=boss.state();state.flash=false;state.circle=-1;for(auto &laser:state.lasers) laser={};camera.left=32;
    for(int i=0;i<17;++i) {
        state.shield_puts=state.dress_puts=i;state.shield=state.dress=i%4;const auto before=view.work();
        canvas_begin_frame();assert(view.compose(state));commit();
        assert(view.work().background_bytes==before.background_bytes);
        const auto frozen=view.work();canvas_begin_frame();assert(view.compose(state));commit();
        assert(view.work().background_bytes==frozen.background_bytes && view.work().sprite_bytes==frozen.sprite_bytes && view.work().palette_writes==frozen.palette_writes && view.work().background_stage_pixels==frozen.background_stage_pixels);
    }
    const auto wand=read_sariel("BOSS6_2.BOS"),grc=read_sariel("BOSS6GR1.GRC");
    // Renderer has no rank branch. The all-rank controller oracle above covers
    // all four trajectories; one complete Lunatic replay covers the artwork.
    for(int graphical_rank:{3}) {
    vortex_initialize(vortex_seed(1,1));rank=rank_t(graphical_rank);SarielOpening continuation;continuation.reset(true);
    for(int f=0;f<201;++f) continuation.update();
    std::vector<u8> body(source.begin()+512000,source.end());
    for(int i=10;i<=201;i+=10) bos_source(body,shield,i%40/10,304,144);
    for(int i=15;i<=201;i+=15) bos_source(body,dress,i%60/15,280,192);
    std::vector<bool> covered(320*192);
    int old_wand=-1,old_bg=-1,old_camera=-1;
    for(int f=1;f<=322;++f) {
        if(f<=320) continuation.update();
        auto s=continuation.state();s.flash=f%7==0;for(auto &laser:s.lasers) laser={};
        // Exercise odd source Y and a partially clipped vortex too.
        if(f>320) {s.vortex_cel=f%3;s.vortex_x[0]=-3;s.vortex_y[0]=101;s.vortex_x[1]=315;s.vortex_y[1]=117;s.wand=322-f;}
        const bool bomb=f%17==0;video_bomb_prepare(bomb,bomb ? 60 : -1,f*40);
        camera.left=f%23==0 ? 64 : f%19==0 ? 0 : 32;
        if(f<=320 && f%10==0) bos_source(body,shield,f%40/10,304,144);
        if(f<=320 && f%15==0) bos_source(body,dress,f%60/15,280,192);
        page=body;
        for(int i=0;i<s.wand;++i) bos_source(page,wand,i,296,48);
        bool wand_air[48*48]{};
        for(int y=0;y<48;++y) for(int x=0;x<48;++x) {
            const int at=(48+y*2)*640+296+x*2;
            wand_air[y*48+x]=page[at]==12 && page[at+1]==12 && page[at+640]==12 && page[at+641]==12;
        }
        std::fill(covered.begin(),covered.end(),false);
        if(s.vortex_cel>=0) for(int i=0;i<2;++i) for(int y=0;y<32;++y) for(int x=0;x<32;++x) {
            if(!(grc[64+s.vortex_cel*128+y*4+x/8]&(128>>(x%8)))) continue;
            const int wx=s.vortex_x[i]+x,wy=s.vortex_y[i]+y;
            if(wx<0 || wx>=640 || wy<64 || wy>=400) continue;
            page[wy*640+wx]=7;covered[(wy/2-8)*320+wx/2]=true;
        }
        const auto work=view.work();canvas_begin_frame();canvas_playfield_clip(true);assert(view.compose(s));canvas_playfield_clip(false);commit();
        indexed.compose(s);indexed.check();
        for(int y=0;y<48;++y) for(int x=0;x<48;++x)
            assert(bool(reinterpret_cast<const u8*>(BG_BMP_RAM(4))[(16+y)*512+148+x])==!wand_air[y*48+x]);
        const int bg=int(s.flash)+(bomb ? 2 : 0);
        if(bg==old_bg && camera.left==old_camera)
            assert(view.work().background_bytes-work.background_bytes==unsigned(s.wand==old_wand ? 0 : 56*48));
        assert(view.work().vortex_pixels-work.vortex_pixels<=2*17*17);
        for(int y=0;y<192;++y) for(int x=0;x<256;++x) {
            const int wx=(camera.left+x)*2,wy=16+y*2;
            const int samples[]={page[wy*640+wx],page[wy*640+wx+1],page[(wy+1)*640+wx],page[(wy+1)*640+wx+1]};
            u16 actual=sariel_scenery_pixel(x,y);bool foreground=false;
            for(int slot:{BOSS_OAM_SLOT,BOSS_OAM_SLOT+1}) {
                const auto &obj=test_objs[slot];const int px=x-obj.x,py=y-obj.y,side=slot==BOSS_OAM_SLOT ? 64 : 32;
                if(px<0 || py<0 || px>=side || py>=side) continue;
                const auto *tex=reinterpret_cast<const u8*>(obj.gfx);
                const int index=tex[((py/8)*(side/8)+px/8)*64+py%8*8+px%8];
                if(index) {actual=32768|SPRITE_PALETTE[index];foreground=true;}
            }
            const bool effect=covered[y*320+camera.left+x];
            const u16 expected=foreground || effect ? average_sariel(palettes.data()+96,samples,s.flash,bomb) : 0;
            if(effect) {
                if(g_canvas_target[y*256+x]!=expected) std::fprintf(stderr,"vortex pixel f=%d xy=%d,%d actual=%04x expected=%04x flash=%d bomb=%d\n",f,x,y,g_canvas_target[y*256+x],expected,s.flash,bomb);
                assert(g_canvas_target[y*256+x]==expected);actual=g_canvas_target[y*256+x];foreground=true;
            }
            else assert(!g_canvas_target[y*256+x]);
            assert(actual==(foreground ? expected : indexed.color(x,y,s.flash,bomb)));
        }
        const auto frozen=view.work();canvas_begin_frame();assert(view.compose(s));commit();
        assert(view.work().background_bytes==frozen.background_bytes && view.work().sprite_bytes==frozen.sprite_bytes && view.work().palette_writes==frozen.palette_writes);
        assert(test_heap_attempts==heap && test_obj_attempts==objects);
        old_wand=s.wand;old_bg=bg;old_camera=camera.left;video_bomb_reset();
    }
    }
    const auto cache=read_sariel("nitro:/sariel_art.bin");assert(sariel_art_asset_valid(cache.data(),cache.size()));
    for(int offset:{4,16,80,84,88,92}) {auto damaged=cache;damaged[offset]^=255;assert(!sariel_art_asset_valid(damaged.data(),damaged.size()));}
    assert(!sariel_art_asset_valid(cache.data(),cache.size()-1));
    view.end();view.end();
    assert(!g_canvas_target && test_heap_count==blocks && test_heap_bytes==bytes && test_obj_attempts==objects && test_obj_count==object_count && test_obj_used==object_bytes);
    assert(test_bgs[3].type==BgType_Bmp8 && test_bgs[3].size==BgSize_B8_512x256);
    assert(std::equal(background.begin(),background.end(),BG_BMP_RAM(4)) && std::equal(palette.begin(),palette.end(),BG_PALETTE));
    assert(std::equal(actors.begin(),actors.end(),SPRITE_PALETTE));camera.snap_center();test_heap_limit=old_limit;
    std::puts("Sariel vortex art: full Lunatic native GRC-before2x2 composition (all-rank motion checked separately), logical launch alignment/odd+clipped coordinates, animated shield+wand crossings, flash/bomb caches,4608-byte wand transitions/zero-work holds and no additional OBJ leases passed");
    std::puts("Sariel GPU: Konngara lookup scrolling/no full-frame intro DMA, sparse whole-DS-pixel checkerboard/zero-work holds, Kikuri49-frame palette flash/native brightness, exact chronological256-colour OBJ dress/shield, zero background animation writes, bounded pose uploads/frozen replays, camera/flash/bomb/actor palettes,1KiB lease/failure unwind/BG8 restoration passed");
}
#include "sariel_scaled_oracles.hpp"

void intro_pacing_oracle()
{
    const auto hook=test_vblank_hook;const auto before=test_vblank_count;
    camera.snap_center();const auto window=REG_WININ;SarielView view;assert(view.begin());
    const auto allocations=test_heap_attempts,objects=test_obj_attempts;
    static int holds;holds=0;
    test_vblank_hook=[]() {
        ++holds;
        // Interrupt return late in VBlank must not add a second source hold.
        // Only the first opaque-image reveal needs the early commit window.
        const int lines[]={205,240,260};REG_VCOUNT=holds==1 ? 192 : lines[holds%3];
    };
    assert(sariel_entrance_play(view));test_vblank_hook=hook;
    assert(holds==761 && test_vblank_count-before==761);
    assert(view.work().intro_pixels>0 && g_canvas_target && (REG_WININ&0x0404)==0x0404);
    assert(test_heap_attempts==allocations && test_obj_attempts==objects);
    const std::vector<u16> intro(BG_BMP_RAM(CANVAS_BMP_BLOCK),BG_BMP_RAM(CANVAS_BMP_BLOCK)+256*192);
    REG_VCOUNT=80;canvas_begin_frame();
    assert(std::equal(intro.begin(),intro.end(),BG_BMP_RAM(CANVAS_BMP_BLOCK)));
    view.end();REG_VCOUNT=192;
    assert(!g_canvas_target && REG_WININ==window && bgGetPriority(0)==0);
    std::puts("Sariel intro pacing:761 source holds with deliberately late VBlank returns, one early opaque reveal, unchanged timeline, retained intro/window lease through preparation, no extra allocations and aborted-handoff cleanup passed");
}
}
void test_sariel()
{
    using namespace sariel_test;
    const auto difficulty=rank;const bool inv=invincible;const int score=stage_score;
#define ORACLE(call) {TestTiming timing("Sariel " #call);call;}
    ORACLE(opening_oracle());ORACLE(vortex_oracle());ORACLE(bird_oracle());ORACLE(transition_oracle());
    ORACLE(art_oracle());ORACLE(intro_pacing_oracle());ORACLE(indexed_flash_oracle());ORACLE(bird_art_oracle());
    ORACLE(transition_art_oracle());ORACLE(transition_performance_oracle());ORACLE(arena2_controller_oracle());
    ORACLE(arena2_art_oracle());ORACLE(arena2_performance_oracle());ORACLE(sling_continuation_oracle());
    ORACLE(arena3_transition_controller_oracle());ORACLE(arena3_transition_art_oracle());ORACLE(arena3_transition_work_oracle());
    ORACLE(arena3_laser_controller_oracle());ORACLE(arena3_rain_controller_oracle());
    ORACLE(arena3_shake_render_oracle());ORACLE(arena3_radial_controller_oracle());
    // Complete A3 replay includes laser, rain, radial and grace/final handoff;
    // don't replay its three shorter historical prefixes as separate art cases.
    ORACLE(arena3_complete_controller_oracle());ORACLE(arena3_complete_art_oracle());
    ORACLE(arena4_transition_controller_oracle());ORACLE(arena4_transition_art_oracle());ORACLE(arena4_bird_controller_oracle());
    // Fresh A4 is covered by complete_art; inherited birds+spreads below also
    // retains the maximum-pool/cel/clipping/frozen-draw fixtures once, not3x.
    ORACLE(arena4_spread_controller_oracle());
    ORACLE(arena4_inherited_art_oracle());ORACLE(arena4_complete_controller_oracle());ORACLE(arena4_complete_art_oracle());
    ORACLE(arena2_solid_detonation_oracle());ORACLE(arena1_return_controller_oracle());ORACLE(arena1_return_art_oracle());
    ORACLE(form1_loop_controller_oracle());ORACLE(form1_loop_render_oracle());ORACLE(form_change_oracle());
    ORACLE(form2_controller_oracle());ORACLE(form2_render_oracle());ORACLE(form2_rain_controller_oracle());ORACLE(form2_rain_render_oracle());
    ORACLE(form2_double_controller_oracle());ORACLE(form2_double_render_oracle());ORACLE(form2_leaf_controller_oracle());ORACLE(form2_leaf_render_oracle());
    ORACLE(form2_sparse_controller_oracle());ORACLE(form2_sparse_render_oracle());ORACLE(form2_leaf_spray_controller_oracle());ORACLE(form2_leaf_spray_render_oracle());
    ORACLE(form2_leaf_rain_controller_oracle());ORACLE(form2_leaf_rain_render_oracle());ORACLE(form2_leaf_double_controller_oracle());ORACLE(form2_leaf_double_render_oracle());
    ORACLE(form2_loop_controller_oracle());ORACLE(form2_loop_render_oracle());ORACLE(defeat_oracle());
    ORACLE(opening_laser_audit_oracle());ORACLE(opening_laser_visibility_oracle());ORACLE(solid_particle_oracle());ORACLE(sariel_asset_load_oracle());
#undef ORACLE
    rank=difficulty;stage_score=score;player_initialize();invincible=inv;orb_initialize();shots_initialize();player_is_hit=false;
}
