// Independently diffused source fixtures, plus a separate indexed VRAM reader.
struct IndexedOracle {
    std::vector<u8> source=read_sariel("sariel-indexed-reference.bin"),fourth=read_sariel("sariel-arena4-indexed-reference.bin"),returning=read_sariel("sariel-return-reference.bin"),page=std::vector<u8>(320*192);
    int arena=-1,puts[2]{},last[2]{};
    u16 colors[4][208]{};
    const std::vector<u8> &dataset() const {return arena==3 ? fourth : source;}
    unsigned base() const {return arena==3 ? 832 : 2496+arena*98176;}
    int word(int at) const {return dataset()[at]|(dataset()[at+1]<<8);}
    void compose(const SarielOpeningState &s) {
        const bool reset=arena!=s.arena;
        if(reset) {
            arena=s.arena;puts[0]=puts[1]=0;last[0]=s.shield_puts;last[1]=s.dress_puts;
            // Expected RGB depends only on this source palette and mode, not
            // on the pixel position. Derive it once, still compare every pixel.
            for(int flash=0;flash<2;++flash) for(int i=0;i<208;++i) {
                const u16 value=word(((arena==3 ? 0 : arena)*416+flash*208+i)*2);
                colors[flash][i]=0x8000|value;
                colors[flash+2][i]=0x8000|video_bomb_indigo(value);
            }
        }
        else {if(last[0]!=s.shield_puts) ++puts[0];if(last[1]!=s.dress_puts) ++puts[1];last[0]=s.shield_puts;last[1]=s.dress_puts;}
        const unsigned base=this->base();const auto &source=dataset();
        std::copy(source.begin()+base,source.begin()+base+61440,page.begin());
        const bool returned=s.returned && !s.arena;
        const int poses[]={s.arena || returned ? (puts[0]<4 ? puts[0] : 4+s.shield) : (s.shield_puts<4 ? s.shield_puts : 4+s.shield),
            s.arena || returned ? (puts[1]<4 ? puts[1] : 4+s.dress) : (s.dress_puts<4 ? s.dress_puts : 4+s.dress),s.wand};
        const int rects[][4]={{152,64,24,24},{136,88,56,48},{144,16,56,48}};
        const unsigned starts[]={base+61440,base+61440+4608,base+61440+4608+21504};
        for(int part=0;part<3;++part) {
            if(!s.arena && !returned && part<2) continue; // original opening uses front OBJ
            const auto &r=rects[part];const int pose=returned && part==1 && poses[part]==3 ? 7 : poses[part];
            if(returned && part==1 && pose<3) {for(int y=0;y<48;++y) std::copy_n(returning.data()+pose*2688+y*56,56,page.data()+(88+y)*320+136);continue;}
            const unsigned at=starts[part]+pose*r[2]*r[3];
            for(int y=0;y<r[3];++y) std::copy_n(source.data()+at+y*r[2],r[2],page.data()+(r[1]+y)*320+r[0]);
        }
    }
    int index(int x,int y) const {return page[y*320+camera.left+x];}
    u16 color(int x,int y,bool flash,bool bomb) const {
        return colors[int(flash)+2*int(bomb)][index(x,y)];
    }
    void check() const {
        const auto *vram=reinterpret_cast<const u8*>(BG_BMP_RAM(4));
        for(int y=0;y<192;++y) assert(!std::memcmp(vram+y*512,page.data()+y*320,320));
    }
    void check_padding() const {
        const auto *vram=reinterpret_cast<const u8*>(BG_BMP_RAM(4));
        // Project through the actual256-row DS wrap against the independent
        // source200-row image, including both camera extremes and all signed
        // offsets that combined attack/bomb shake can expose.
        const unsigned base=this->base();const auto &source=dataset();
        for(int shake=-10;shake<=10;++shake) for(int y=0;y<192;++y) {
            const int native=(y-shake+200)%200,hardware=(y-shake+256)%256;
            const auto *expected=native<192 ? page.data()+native*320 : source.data()+base+95616+(native-192)*320;
            assert(!std::memcmp(vram+hardware*512,expected,320));
        }
        for(int y=192;y<256;++y) for(int x=0;x<256;++x) assert(!BG_BMP_RAM(CANVAS_BMP_BLOCK)[y*256+x]);
    }
};

// The executable case lives separately from this shared VRAM-reader type.
#if defined(SARIEL_INDEXED_FLASH_CASE)
void indexed_flash_oracle()
{
    const auto asset=read_sariel("nitro:/sariel_indexed.bin");assert(sariel_indexed_asset_valid(asset.data(),asset.size()));
    assert(!sariel_indexed_asset_valid(nullptr,asset.size()) && !sariel_indexed_asset_valid(asset.data(),asset.size()-1));
    for(unsigned field:{0u,4u,8u,12u,16u,20u,24u,28u}) {auto bad=asset;bad[field]^=255;assert(!sariel_indexed_asset_valid(bad.data(),bad.size()));}
    {auto bad=asset;bad[3909]=208;assert(!sariel_indexed_asset_valid(bad.data(),bad.size()));}
    for(unsigned entry:{20u,41u,62u}) for(unsigned field:{0u,4u,8u}) {
        auto bad=asset;bad[3152+entry*12+field]^=255;assert(!sariel_indexed_asset_valid(bad.data(),bad.size()));
    }
    for(int arena=0;arena<4;++arena) {
        video_bomb_reset();camera.snap_center();
        std::fill_n(BG_BMP_RAM(CANVAS_BMP_BLOCK)+256*192,256*64,u16(0xFFFF));
        SarielView view;assert(view.begin());
        SarielOpeningState s;s.arena=arena;s.phase=arena*2+1;s.checkpoint=arena==3;
        s.shield=s.dress=0;s.shield_puts=s.dress_puts=8;s.wand=2;
        canvas_begin_frame();assert(view.compose(s));canvas_buffer_prepare();REG_VCOUNT=192;assert(view.present(0));
        const std::vector<u16> bitmap(BG_BMP_RAM(4),BG_BMP_RAM(4)+65536),reserved(BG_PALETTE+208,BG_PALETTE+256);
        const auto before=view.work();const auto heaps=test_heap_attempts,objects=test_obj_attempts;
        IndexedOracle oracle;oracle.compose(s);oracle.check();oracle.check_padding();
        for(int tick=0;tick<32;++tick) {
            s.flash=tick%2;const bool bomb=tick%3==0;video_bomb_prepare(bomb,bomb ? 60 : -1,tick*40);
            const int cameras[]={0,1,32,63,64};camera.left=cameras[tick%5];
            const auto random=irand_state();canvas_begin_frame();assert(view.compose(s));canvas_buffer_prepare();REG_VCOUNT=192;assert(view.present(0));
            const auto after=irand_state();assert(!std::memcmp(&random,&after,sizeof(random)));
            assert(std::equal(bitmap.begin(),bitmap.end(),BG_BMP_RAM(4)));
            assert(std::equal(reserved.begin(),reserved.end(),BG_PALETTE+208));
            assert(view.work().background_bytes==before.background_bytes && view.work().background_index_pixels==before.background_index_pixels && !view.work().background_stage_pixels);
            assert(view.work().sprite_bytes==before.sprite_bytes); // OBJ hit flash is palette-only too
            for(int y=0;y<192;++y) for(int x=0;x<256;++x) assert(sariel_scenery_pixel(x,y)==oracle.color(x,y,s.flash,bomb));
            assert(test_heap_attempts==heaps && test_obj_attempts==objects);video_bomb_reset();
        }
        view.end();
    }
    camera.snap_center();
    std::puts("Sariel indexed flash: all4 arenas, source-derived200-row wrap projected through signed10px shake/256-row DS borders, cleared canvas tail, normal/flash/bomb/combined scrolling, byte-identical128KiB bitmap/no RGB resolution/no index uploads, reserved HUD/wind palettes, invalid-cache guards and zero per-frame allocation passed");
}
#endif
