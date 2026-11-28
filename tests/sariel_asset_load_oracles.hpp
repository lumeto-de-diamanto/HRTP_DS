void sariel_asset_load_oracle()
{
    const char *path="nitro:/sariel_form2.bin",*backup="nitro:/sariel_form2.bin.load-test";
    const auto original=read_sariel(path),art=read_sariel("nitro:/sariel_art.bin");
    const auto blocks=test_heap_count,bytes=test_heap_bytes,objects=test_obj_count,used=test_obj_used;
    auto write=[&](const std::vector<u8> &data) {
        std::ofstream out(path,std::ios::binary|std::ios::trunc);assert(out.good());
        out.write(reinterpret_cast<const char*>(data.data()),data.size());out.close();assert(out.good());
    };
    {
        SarielView view;assert(!view.enable_form2());
        assert(view.asset_diagnostics().failure==SarielAssetFailure::State);
        camera.snap_center();video_bomb_reset();assert(view.begin() && view.begin_form2());
        const auto heaps=test_heap_attempts,objs=test_obj_attempts;
        assert(!std::ifstream(backup).good());assert(std::rename(path,backup)==0);
        const bool missing=view.enable_form2();const auto open=view.asset_diagnostics();
        assert(std::rename(backup,path)==0);
        assert(!missing && open.failure==SarielAssetFailure::Open && open.error_number!=0);
        assert(open.capacity==art.size()-400000 && open.allocation_bytes==art.size() && !open.read_bytes);
        assert(std::strstr(view.error(),"file open"));
        for(int fault=0;fault<4;++fault) {
            auto data=original;
            if(fault==0) data.resize(10);
            else if(fault==1) data.resize(574811);
            else if(fault==2) data[0]^=255;
            else data.resize(data.size()-13);
            write(data);const bool okay=view.enable_form2();const auto d=view.asset_diagnostics();write(original);
            assert(!okay && d.file_bytes==long(data.size()) && !std::strcmp(d.path,path));
            assert(d.capacity==art.size()-400000 && d.allocation_bytes==art.size());
            if(fault<2) assert(d.failure==SarielAssetFailure::Size && !d.read_bytes);
            else {
                assert(d.failure==SarielAssetFailure::Validation && d.read_bytes==data.size() && d.stream_eof && !d.stream_error);
                assert(d.declared_bytes==original.size());
            }
        }
        // Partial reads without an EOF/error flag must report READ, not a
        // generic validation error. The hook affects just this host-side read.
        test_file_read_limit=4096;assert(!view.enable_form2());const auto short_read=view.asset_diagnostics();
        assert(test_file_read_limit==size_t(-1) && short_read.failure==SarielAssetFailure::Read);
        assert(short_read.read_bytes==4096 && short_read.file_bytes==long(original.size()));
        assert(!short_read.stream_error && !short_read.stream_eof && short_read.declared_bytes==original.size());
        assert(!std::memcmp(short_read.magic,"SF22",4) && std::strstr(view.error(),"asset read"));
        assert(view.enable_form2());const auto &good=view.asset_diagnostics();
        assert(good.failure==SarielAssetFailure::None && good.file_bytes==long(original.size()) && good.read_bytes==original.size());
        assert(!view.error()[0] && !std::memcmp(good.magic,"SF22",4));
        assert(test_heap_attempts==heaps && test_obj_attempts==objs);view.end();
    }
    {
        // Natural entry failure occurs with the transition HUD hidden. Error
        // cleanup must preserve diagnostics while restoring window/heap/OBJ.
        const auto window=REG_WININ;REG_WININ=0x3939;SarielView view;assert(view.begin());
        SarielOpeningState s;s.phase=99;s.checkpoint=true;s.health.reset(0);
        assert(view.form_change(s) && REG_WININ==0x2c2c);
        assert(std::rename(path,backup)==0);const bool okay=view.enable_form2();
        const auto d=view.asset_diagnostics();assert(std::rename(backup,path)==0);
        assert(!okay && d.failure==SarielAssetFailure::Open);view.end();
        assert(REG_WININ==0x3939 && view.asset_diagnostics().failure==d.failure);
        assert(view.asset_diagnostics().capacity==d.capacity && std::strstr(view.error(),"file open"));REG_WININ=window;
    }
    assert(read_sariel(path)==original && test_heap_count==blocks && test_heap_bytes==bytes && test_obj_count==objects && test_obj_used==used);
    std::puts("Sariel asset diagnostics: invalid state/missing file/undersize/oversize/corrupt/truncated/injected short read, exact stage+errno+byte counts+header/capacity, clean subsequent load, natural-entry HUD restoration and stable heap/OBJ passed");
}
