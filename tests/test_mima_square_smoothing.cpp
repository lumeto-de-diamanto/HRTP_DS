// Included by the graphics harness. The oracle uses double-precision rational
// interpolation of the existing trig table, not the production fixed-point code.
void check_smooth_square_render()
{
    const auto saved_rank=rank;const auto saved_invincible=invincible;const int saved_score=stage_score;
    rank=RANK_NORMAL;player_is_hit=false;
    player_initialize();invincible=true;shots_initialize();orb_set_position(10000,10000);Pellets.init();
    MimaCombatView view;assert(view.begin());MissilePool empty;
    const auto heap=test_heap_attempts,objects=test_obj_attempts;
    static u16 expected[256*192];
    int pellet_origins=0,missile_origins=0,laser_origins=0;
    for(int block:{1,3}) for(int pattern=block==1 ? 0 : 1;pattern<= (block==1 ? 2 : 3);++pattern) {
        MimaPhase1 boss;boss.reset(true);auto &s=const_cast<MimaPhase1State&>(boss.state());
        s.phase=block;s.pattern=pattern;
        s.entity.left=pattern==0 ? 0 : pattern==1 ? 512 : 256;s.entity.top=pattern==1 ? 96 : 120;
        const int end=block==1 ? (pattern==0 ? 361 : 321) : pattern==1 ? 341 : pattern==2 ? 371 : 301;
        const bool lasers=block==3 && pattern==3;
        int angle=0,radius=32,anchor_angle=0,anchor_radius=32,turn=0,growth=0,changed=0;
        MimaPoint previous[2][4]{};
        for(int tick=1;tick<=end;++tick) {
            Pellets.init();const_cast<MissilePool&>(boss.missiles()).reset();
            bool alive[10];for(int i=0;i<10;++i) alive[i]=s.lasers[i].alive;
            boss.update();bool laser_born=false;
            for(int i=0;i<10;++i) laser_born|=!alive[i] && s.lasers[i].alive;
            if(tick>=104 && tick%8==0) {
                turn=block==1 ? (pattern==0 ? (tick<260 ? 12 : -12) : pattern==1 ? -12 : -6) : pattern==3 ? 3 : pattern==2 && tick>270 ? 12 : -12;
                const int limit=block==1 && pattern!=1 ? 112 : 80;
                anchor_angle=angle;anchor_radius=radius;
                angle=(angle+turn)&255;radius=std::min(limit,radius+8);growth=radius-anchor_radius;
                if(lasers) {anchor_angle=angle;anchor_radius=radius;growth=radius<80 ? 8 : 0;}
            }
            std::fill(std::begin(expected),std::end(expected),0);
            MimaPoint corners[2][4]{};
            const int cam=(tick%3)*32;camera.left=cam;
            auto display=s;for(auto &p:display.particles) p={};for(auto &p:display.pillars) p={};for(auto &l:display.lasers) l={};
            display.darkness=(tick/32%2)*4;display.flash=false;
            const u16 ink=0x8000|Mima_palette_fx[display.darkness/4][0][7];
            auto pixel=[&](int x,int y) {if(x>=0 && x<256 && y>=24 && y<192) expected[y*256+x]=ink;};
            auto edge=[&](MimaPoint a,MimaPoint b) {
                const int x=half_floor(a.x)-cam,y=Camera::y(a.y),tx=half_floor(b.x)-cam,ty=Camera::y(b.y);
                const int dx=std::abs(tx-x),dy=std::abs(ty-y),steps=std::max(dx,dy),minor=std::min(dx,dy);
                const int sx=tx<x ? -1 : 1,sy=ty<y ? -1 : 1;
                if(!steps) {pixel(x,y);return;}
                for(int i=0;i<=steps;++i) {
                    const int n=(i*minor+(steps-1)/2)/steps;
                    pixel(x+sx*(dx>=dy ? i : n),y+sy*(dx>=dy ? n : i));
                }
            };
            if(s.squares_visible) {
                const int frame=laser_born ? 0 : tick%8;
                const auto &visual=s.square_visual;
                assert(visual.active && visual.angle==anchor_angle && visual.radius==anchor_radius);
                assert(visual.turn==turn && visual.growth==growth && visual.frame==frame);
                const double phase=frame/8.0,r=anchor_radius+growth*phase;
                for(int square=0;square<s.square_count;++square) for(int i=0;i<4;++i) {
                    const double a=(square ? -1 : 1)*(anchor_angle+turn*phase)+i*64;
                    const int lo=int(std::floor(a));const double t=a-lo;
                    corners[square][i]={s.entity.left+64+int(std::floor(r*((1-t)*Cos8(lo)+t*Cos8(lo+1))/256)),
                        s.entity.top+80+int(std::floor(r*((1-t)*Sin8(lo)+t*Sin8(lo+1))/256))};
                }
                if(tick>104 && std::memcmp(previous,corners,sizeof(corners))) ++changed;
                std::copy(&corners[0][0],&corners[0][0]+4,previous[0]);std::copy(&corners[1][0],&corners[1][0]+4,previous[1]);
                for(int square=0;square<s.square_count;++square) for(int i=0;i<4;++i) edge(corners[square][i],corners[square][(i+1)%4]);
                auto at_corner=[&](int x,int y) {
                    for(int square=0;square<s.square_count;++square) for(const auto &p:corners[square])
                        if(x==p.x && y==p.y) return true;
                    return false;
                };
                for(int i=0;i<PELLET_COUNT;++i) {
                    const auto &p=Pellets.at(i);if(!p.moving && !p.cloud_frame) continue;
                    assert(at_corner(p.cur_left.v/16,p.cur_top.v/16));++pellet_origins;
                }
                for(int i=0;i<MISSILE_COUNT;++i) {
                    const auto &m=boss.missiles().at(i);if(!m.flag) continue;
                    assert(m.previous_x==-1 && at_corner(m.x/16,m.y/16));++missile_origins;
                }
                for(int i=0;i<10;++i) if(!alive[i] && s.lasers[i].alive) {
                    assert(at_corner(s.lasers[i].start_x/256,s.lasers[i].start_y/256));++laser_origins;
                }
            } else assert(!s.square_visual.active);
            const auto frozen=s;const auto random=irand_state();
            canvas_begin_frame();canvas_playfield_clip(true);assert(view.compose(display,empty));
            assert(std::equal(std::begin(expected),std::end(expected),g_canvas_target));
            assert(view.compose(display,empty));canvas_playfield_clip(false);canvas_buffer_prepare();REG_VCOUNT=192;assert(view.present());
            assert(std::equal(std::begin(expected),std::end(expected),BG_BMP_RAM(CANVAS_BMP_BLOCK)));
            assert(!std::memcmp(&frozen,&s,sizeof(s)));const auto after_random=irand_state();assert(!std::memcmp(&random,&after_random,sizeof(random)));
            assert(test_heap_attempts==heap && test_obj_attempts==objects);
            boss.update_lasers();assert(!player_is_hit);
        }
        assert(changed>(end-104)*3/8); // substantially more poses than the old8-frame steps
    }
    assert(pellet_origins && missile_origins && laser_origins);
    MimaPhase1State bad;bad.square_visual.active=true;bad.square_visual.frame=8;assert(!view.compose(bad,empty));
    bad.square_visual.frame=0;bad.square_visual.turn=13;assert(!view.compose(bad,empty));
    view.end();camera.snap_center();rank=saved_rank;stage_score=saved_score;
    player_initialize();invincible=saved_invincible;orb_initialize();shots_initialize();Pellets.init();player_is_hit=false;
    std::puts("Mima squares: all six square patterns, per-update fractional polar rotation/growth without chord shrink, opposite double-square rotation/reversals/wrap, exact visible pellet/cloud/missile/accepted-laser origins, camera/HUD clipping, original timing/physics/RNG, frozen repeated renders and no new allocations passed");
}
