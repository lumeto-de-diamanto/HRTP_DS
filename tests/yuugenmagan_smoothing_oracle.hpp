#pragma once
#include <cmath>

// Independent rational/double oracle: no renderer helper or fixed-point math.
static YuugenMaganPoint yuugenmagan_visual_point(const YuugenMaganPhase1State &s,int i)
{
    const auto &m=s.pentagram_motion;if(!m.active) return s.pentagram.ink[i];
    const int j=(m.match+m.direction*i+5)%5;
    const double t=double(m.frame)/m.duration;
    auto mix=[&](int a,int b) {return a+(b-a)*t;};
    if(m.from.regular && m.to.regular) {
        const int path[]={0,2,4,1,3};
        const int a=m.from.angle+51*path[i],b=m.to.angle+51*path[j];
        int d=(b-a)%256;if(d< -128) d+=256;if(d>=128) d-=256;
        const double angle=a+d*t;const int lo=int(std::floor(angle));const double f=angle-lo;
        const double r=mix(m.from.radius,m.to.radius);
        return {int(std::floor(mix(m.from.center_x,m.to.center_x)+r*((1-f)*Cos8(lo)+f*Cos8(lo+1))/256)),
                int(std::floor(mix(m.from.center_y,m.to.center_y)+r*((1-f)*Sin8(lo)+f*Sin8(lo+1))/256))};
    }
    return {int(std::floor(mix(m.from.points[i].x,m.to.points[j].x))),
            int(std::floor(mix(m.from.points[i].y,m.to.points[j].y)))};
}
