// Independent source line grouping, shared by several attack families.
template<class Dot> void arena3_source_ray(int tx,int ty,Dot dot,int center_y=120)
{
    int x0=320,y0=center_y,x1=tx,y1=ty;
    if(x0==x1) {for(int y=std::min(y0,y1);y<=std::max(y0,y1);++y) dot(x0,y);return;}
    if(y0==y1) {for(int x=std::min(x0,x1);x<=std::max(x0,x1);++x) dot(x,y0);return;}
    if(x0>x1) {std::swap(x0,x1);std::swap(y0,y1);}
    const int dx=x1-x0,dy=std::abs(y1-y0),major=std::max(dx,dy),minor=std::min(dx,dy),sign=y1>y0 ? 1 : -1;
    int pending_x[321]{},pending_y[321]{},count=0,previous=-1;
    for(int i=0;i<=major;++i) {
        const int small=(i*minor+(major-1)/2)/major;
        const int x=x0+(dx>dy ? i : small),y=y0+sign*(dx>dy ? small : i),group=y*80+x/8;
        if(group!=previous) {for(int n=0;n<count;++n) dot(pending_x[n],pending_y[n]);count=0;previous=group;}
        pending_x[count]=x;pending_y[count++]=y;
    }
}
template<class Group> void arena3_source_laser_groups(const ShootoutLaser &l,Group group)
{
    if(!l.alive) return;
    int x=l.start_x,y=l.start_y,previous_x=x>>8,previous_y=y>>8;unsigned mask=0;
    for(int i=0;i<l.length;++i) {
        if((previous_x>>3)!=(x>>11) || previous_y!=(y>>8)) {
            group(previous_x,previous_y,mask);mask=0;previous_x=x>>8;previous_y=y>>8;
            if(previous_x<0 || previous_x>638 || previous_y<64 || previous_y>399) break;
        }
        mask|=(((1u<<l.width)-1)<<(16-l.width))>>((x>>8)&7);x+=l.step_x;y+=l.step_y;
    }
}
