// Independent build-mask and DS-pixel presentation references. Original source
// bytes, not the generated masks or runtime compositor, supply expected ink.
void scaled_mask_reference(std::vector<u8> &plane,const std::vector<u8> &raw,int left,int top,int cel,int ink,bool hatch)
{
    const int x0=left>=0 ? left/2 : -((-left+1)/2),y0=(top>=0 ? top/2 : -((-top+1)/2))-8;
    for(int y=0;y<16;++y) for(int x=0;x<16;++x) {
        bool covered=false;
        for(int k=hatch && cel>0 && cel<6 ? 0 : cel;k<=cel;++k)
            for(int dy=0;dy<2;++dy) for(int dx=0;dx<2;++dx)
                covered|=bool(raw[64+k*128+(y*2+dy)*4+(x*2+dx)/8]&(128>>((x*2+dx)%8)));
        if(covered && x0+x>=0 && x0+x<320 && y0+y>=24 && y0+y<192) plane[(y0+y)*320+x0+x]=ink;
    }
}
void scaled_ray_reference(std::vector<u8> &plane,const SarielOpeningState &s)
{
    if(!s.ray_visible) return;
    const int x0=160,y0=s.ray_center_y/2,dx=s.ray_x/2-x0,dy=s.ray_y/2-y0,n=std::max(std::abs(dx),std::abs(dy));
    for(int i=0;i<=n;++i) {
        const int x=x0+(dx<0 ? -1 : 1)*(n ? (i*std::abs(dx)+n/2)/n : 0);
        const int y=y0+(dy<0 ? -1 : 1)*(n ? (i*std::abs(dy)+n/2)/n : 0)-8;
        if(x>=0 && x<320 && y>=24 && y<192) plane[y*320+x]=7;
    }
}
void scaled_flame_reference(std::vector<u8> &plane,const std::vector<u8> &page,const SarielOpeningState &s)
{
    for(const auto &p:s.wavy_particles) if(p.alive && p.visible) {
        const int native_x=p.x+((16*Sin8(p.age))>>8);
        if(native_x<0 || native_x>=640 || p.y<64 || p.y>=400) continue;
        const int x=native_x/2,y=p.y/2-8,at=(y*2+16)*640+x*2;
        if(page[at]==12 || page[at+1]==12 || page[at+640]==12 || page[at+641]==12) plane[y*320+x]=4;
    }
}
u16 solid_sariel(const u8 *pal,int ink,bool flash,bool bomb)
{
    const int samples[]={ink,ink,ink,ink};return average_sariel(pal,samples,flash,bomb);
}
