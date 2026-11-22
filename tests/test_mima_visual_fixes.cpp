// Included by the real Mima renderer harness. Pure source-derived pixel and
// palette expectations; no timing/physics service is replaced here.
void check_cumulative_darkness_render()
{
    const auto saved_rank=rank;const bool saved_invincible=invincible;const int saved_score=stage_score;
    rank=RANK_NORMAL;invincible=true;player_initialize();orb_set_position(10000,10000);shots_initialize();Pellets.init();
    for(int damage:{0,84}) {
        MimaCombatView view;assert(view.begin());
        u16 actors[16],overlay[32];
        std::copy(SPRITE_PALETTE,SPRITE_PALETTE+16,actors);
        std::copy(SPRITE_PALETTE+80,SPRITE_PALETTE+112,overlay);
        bool used[256]{};const auto *indices=reinterpret_cast<const u8*>(BG_BMP_RAM(4));
        for(int y=0;y<192;++y) for(int x=0;x<320;++x) used[indices[y*512+x]]=true;
        MimaPhase1 boss;boss.reset();auto &s=const_cast<MimaPhase1State&>(boss.state());s.pattern=3;
        const auto heap=test_heap_attempts,objects=test_obj_attempts;
        for(int tick=1;tick<=176;++tick) {
            Pellets.init();boss.update(tick==damage);
            const int dim=tick<52 ? 0 : tick<83 ? 4 : tick<114 ? 8 : tick<145 ? 12 : tick<176 ? 16 : 0;
            assert(s.darkness==dim);
            canvas_begin_frame();assert(view.compose(s,boss.missiles()));canvas_buffer_prepare();REG_VCOUNT=192;assert(view.present());
            for(int i=0;i<16;++i) {
                if(s.flash && (i==3 || i==9)) continue;
                u16 expected=0;
                for(int c=0;c<3;++c) expected|=((std::max(0,int(Mima_defeat_rgb[i][c])-dim)*17)>>3)<<(c*5);
                assert(BG_PALETTE[i]==expected && SPRITE_PALETTE[48+((i+1)&15)]==expected);
            }
            for(int i=0;i<16;++i) {
                if(s.flash && (i==4 || i==10)) continue;
                u16 expected=0;
                for(int shift=0;shift<=10;shift+=5)
                    expected|=((std::max(0,int((((actors[i]>>shift)&31)*15+15)/31)-dim)*17)>>3)<<shift;
                assert(SPRITE_PALETTE[i]==expected);
            }
            if(dim==16 && !s.flash) for(int i=0;i<256;++i) if(used[i]) assert(!BG_PALETTE[i]);
            assert(std::equal(std::begin(overlay),std::end(overlay),SPRITE_PALETTE+80));
            assert(test_heap_attempts==heap && test_obj_attempts==objects);
        }
        view.end();assert(std::equal(std::begin(actors),std::end(actors),SPRITE_PALETTE));
    }
    rank=saved_rank;invincible=saved_invincible;stage_score=saved_score;
    player_initialize();orb_initialize();shots_initialize();Pellets.init();
    std::puts("Mima darkening render: actual four-hop controller, cumulative arena/body/player/orb/ofuda palette steps through blackout and final restore, damage flash/expiry without base resets, untouched HUD and allocation-free presentation passed");
}

void check_smooth_pillar_render()
{
    unsigned char masks[128];std::ifstream input("mima-pillar.bin",std::ios::binary);
    input.read(reinterpret_cast<char*>(masks),sizeof(masks));assert(input.gcount()==sizeof(masks));
    static u16 expected[256*192];
    MimaCombatView view;assert(view.begin());MissilePool empty;
    const auto heap=test_heap_attempts,objects=test_obj_attempts;
    for(int cam:{0,32,64}) for(int dim:{0,4}) for(int kind=0;kind<4;++kind) for(int age=0;age<8;++age) {
        camera.left=cam;MimaPhase1State s;s.phase=3;s.darkness=dim;
        auto &p=s.pillars[0];p.center_x=300;p.interpolation=age;
        if(kind<2) p.height=kind ? 160 : 32;else p.radius=kind==2 ? 120 : 40;
        std::fill(std::begin(expected),std::end(expected),0);
        const auto *colors=Mima_palette_fx[dim/4][0];
        const auto put=[&](int x,int y,u16 ink) {
            if(x>=0 && x<256 && y>=24 && y<192) expected[y*256+x]=0x8000|ink;
        };
        if(kind<2) {
            const int height=p.height+age*16;
            for(int h:{32,height}) for(int y=0;y<h/2;++y) for(int x=0;x<16;++x) {
                const int cel=y<4 ? 1 : 0;
                if(masks[cel*64+(y%4)*16+x]) put(140-cam+x,192-h/2+y,colors[10]);
            }
        } else {
            const int radius=p.radius-age;
            MimaPoint group[64];int count=0,previous=-1;
            for(int angle=0;angle<256;angle+=4) {
                const int x=300+((radius*Cos8(angle))>>8),y=400+((radius*Sin8(angle))>>8),offset=y*80+(x>>3);
                if(offset!=previous) {
                    if(x>=0 && x<640 && previous>=0 && previous<32000)
                        for(int j=0;j<count;++j) put(half_floor(group[j].x)-cam,Camera::y(group[j].y),colors[7]);
                    count=0;previous=offset;
                }
                group[count++]={x,y};
            }
        }
        const auto before=s;const auto drawing_heap=test_heap_attempts;
        canvas_begin_frame();canvas_playfield_clip(true);assert(view.compose(s,empty));canvas_playfield_clip(false);
        assert(!std::memcmp(&before,&s,sizeof(s)) && std::equal(std::begin(expected),std::end(expected),g_canvas_target));
        assert(view.compose(s,empty)); // repeated presentation cannot advance interpolation
        canvas_buffer_prepare();REG_VCOUNT=192;assert(view.present());
        assert(std::equal(std::begin(expected),std::end(expected),BG_BMP_RAM(CANVAS_BMP_BLOCK)));
        assert(test_heap_attempts==drawing_heap && test_obj_attempts==objects);
    }
    assert(test_heap_attempts==heap);view.end();camera.snap_center();
    std::puts("Mima pillar render: every intermediate circle radius and16px height step (32..272), original source masks/cap trail/byte alignment, all camera edges/two palettes, pure repeated composition and no renderer allocations passed");
}

void check_mima_visual_fixes()
{
    check_cumulative_darkness_render();check_smooth_pillar_render();
}
