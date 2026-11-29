#pragma once
#include <nds.h>
#include <cstddef>
#include <cstdint>
#include "main/boss/sariel_opening.hpp"

bool sariel_art_asset_valid(const void *data,size_t size);
bool sariel_arena3_asset_valid(const void *data,size_t size);
bool sariel_arena4_asset_valid(const void *data,size_t size);
bool sariel_effects_asset_valid(const void *data,size_t size);
bool sariel_return_asset_valid(const void *data,size_t size);
bool sariel_arena2_native_asset_valid(const void *data,size_t size);
bool sariel_form_change_asset_valid(const void *data,size_t size);
bool sariel_form2_asset_valid(const void *data,size_t size);
bool sariel_indexed_asset_valid(const void *data,size_t size);
enum class SarielAssetFailure {
    None,State,Open,SeekEnd,Tell,Size,Capacity,Allocation,SeekStart,Read,TrailingData,EndRead,Close,Validation
};
const char *sariel_asset_failure_name(SarielAssetFailure failure);
struct SarielAssetDiagnostics {
    const char *path=nullptr;
    SarielAssetFailure failure=SarielAssetFailure::None;
    int error_number=0;
    long file_bytes=-1;
    size_t read_bytes=0,capacity=0,allocation_bytes=0;
    unsigned declared_bytes=0;
    unsigned char magic[4]{};
    bool stream_error=false,stream_eof=false,heap_available=false;
    uintptr_t heap_start=0,heap_end=0,heap_limit=0;
    size_t heap_used=0,heap_free=0;
};
struct SarielRenderWork {
    unsigned intro_pixels=0,background_bytes=0,sprite_bytes=0,palette_writes=0,vortex_pixels=0,bird_pixels=0,bird_tiles=0,background_stage_pixels=0,gust_writes=0;
    unsigned gust_rgb_pixels=0,gust_seed_pixels=0,gust_upload_bytes=0,gust_full_refreshes=0,gust_scan_words=0;
    unsigned wind_tile_bytes=0,wind_map_bytes=0,wind_backup_bytes=0,wind_palette_writes=0,wind_scroll_updates=0;
    unsigned arena2_pixels=0,arena2_tiles=0,arena2_solid_pixels=0;
    unsigned arena2_native_checks=0,arena2_effect_scan_pixels=0;
    unsigned arena3_preload_bytes=0,arena3_decode_quads=0;
    unsigned arena2_preload_bytes=0,arena2_decode_quads=0,arena1_decode_quads=0;
    unsigned arena4_preload_bytes=0;
    unsigned return_preload_bytes=0;
    unsigned effects_preload_bytes=0,effect_mask_checks=0,arena4_pixels=0,source_quad_reads=0;
    unsigned form_change_bytes=0,form_change_frames=0,form_change_steps=0,form_change_pixels=0,form_change_upload_bytes=0,form_change_peak_upload=0;
    unsigned form2_bytes=0,form2_pixels=0,form2_upload_bytes=0,form2_effect_pixels=0;
    unsigned form2_leaf_checks=0;
    unsigned particle_mask_checks=0,particle_pixels=0;
    unsigned defeat_frames=0,defeat_vblanks=0,defeat_palette_steps=0,defeat_brightness_steps=0;
    unsigned background_index_pixels=0;
    unsigned arena3_pixels=0,arena3_ray_samples=0;
};
// First-form backgrounds use paired-palette/error-diffused Bmp8; A6 fits exactly
// in Bmp8. Moving birds/rays/flames use opaque DS pixels, not background mixtures.
class SarielView {
    u8 *data_=nullptr,*indexed_=nullptr;
    size_t data_size_=0; // current allocation bound, never inferred from mutable cache bytes
    u16 *memory_=nullptr,*shield_gfx_=nullptr;
    u16 saved_palette_[256]{},saved_obj_[144]{},colors_[16]{};
    bool indexed_ready_=false,indexed_full_=false;
    int indexed_arena_=-1,indexed_pose_[3]{},indexed_pending_pose_[3]{},indexed_puts_[2]{},indexed_last_puts_[2]{};
    unsigned indexed_parts_=0;
    unsigned offsets_[9]{},scroll_colors_=0,signatures_=0;
    unsigned wand_offset_=0,vortex_offset_=0,rgb_colors_=0;
    unsigned bird_native_=0,bird_rgb_=0;
    unsigned arena_native_=0;
    bool arena3_loaded_=false;
    unsigned arena4_offset_=0;
    u8 effects_[16+16*256]{};
    u8 return_[16+3*56*48+12]{};
    u8 *native2_spans_[3]{};
    unsigned native2_sizes_[3]{},native2_bytes_=0;
    bool returned_=false;
    int native_arena_=1;
    int arena_=0,pending_arena_=0;
    bool gust_mode_=false,wind_owned_=false,wind_installed_=false,wind_map_dirty_=false,wind_tiles_dirty_=false;
    bool wind_visible_=false,wind_was_visible_=false;
    bool wind_pattern_ready_=false;
    int wind_x_=0,wind_palette_state_=-1,wind_old_priority_=2,wind_old_bg_priority_=3;
    int wind_star_cel_=8,wind_star_ink_=2;
    int wand_=0;
    int shake_=0;
    bool a2_ready_=false;
    int a2_shield_puts_=0,a2_dress_puts_=0,a2_wand_=0;
    int shield_=0,dress_=0,last_shield_=0,last_dress_=0,camera_=-1,bg_state_=0,pending_bg_=0,last_flash_=0,pending_flash_=0;
    int intro_camera_=-1,phase_=-1,line_=-1,diagonal_=-1,inversion_=-1,brightness_=0;
    bool active_=false,pending_=false,intro_=true,buffered_=false,intro_revealed_=false,intro_handoff_=false;
    bool form2_=false;
    bool form2_loaded_=false,form2_install_=false;
    int form2_state_=-1,form2_pending_state_=0;
    bool form_change_hud_=false;
    u16 form_change_window_=0;
    bool defeated_=false,defeat_owned_=false;
    u16 defeat_window_=0,defeat_layers_=0;
    SarielRenderWork work_{};
    SarielAssetDiagnostics asset_diagnostics_{};
    char error_[128]{};
    void diagonal_pixel(int x,int y,int step);
    void intro_full(const SarielIntroFrame &frame);
    void upload_sprite(int part,int pose);
    void publish_background();
    void prepare_background();
    u16 source_quad(int x,int y);
    bool preload_arena3();
    const u8 *arena4_cache() const;
    const u8 *indexed_scene() const;
    u16 effect_color(int ink) const;
    void effect_mask(int left,int top,int cel,int ink);
    void draw_spawn_ray(const SarielOpeningState &state);
    void draw_arena4(const SarielOpeningState &state);
    void unpack_arena3();
    bool unpack_arena2();
    void unpack_arena1();
    u8 native2_byte(unsigned at) const;
    void put_native_pose(int part,const u8 *alpha,unsigned source);
    u16 *quad_scratch() const;
    u8 *wind_lease() const;
    void prepare_gust(const SarielOpeningState &state);
    void publish_gust();
    void end_gust();
    void vortex(int left,int top,int cel);
    void draw_birds(const SarielOpeningState &state);
    void prepare_arena2(const SarielOpeningState &state);
    void draw_arena_effects(const SarielOpeningState &state);
    bool draw_air_particle(int x,int y,const u8 *native=nullptr);
    bool load_form_change();
    bool publish_form2();
    bool compose_form2(const SarielOpeningState &state);
    void restore_form_change_hud();
    bool asset_failure(SarielAssetFailure failure,int error=0);
    bool read_cached_asset(const char *path,unsigned offset,unsigned maximum,bool (*valid)(const void *,size_t));
public:
    SarielView()=default;
    SarielView(const SarielView &)=delete;
    SarielView &operator=(const SarielView &)=delete;
    ~SarielView() {end();}
    bool begin();
    bool compose(const SarielIntroFrame &frame);
    // Keep the opaque intro/window lease through preparation of the first
    // buffered combat frame; present() releases it after installing scenery.
    bool prepare_combat();
    bool compose(const SarielOpeningState &state);
    bool present(int death_shake=-1);
    bool form_change(const SarielOpeningState &state);
#ifdef HRTP_HOST_TEST
    bool begin_form2(); // isolated host setup, not a gameplay entry point
#endif
    bool enable_form2();
    bool defeat(const SarielOpeningState &state);
    const SarielRenderWork &work() const {return work_;}
    const char *error() const {return error_;}
    const SarielAssetDiagnostics &asset_diagnostics() const {return asset_diagnostics_;}
    void end();
};
bool sariel_entrance_play(SarielView &view);
