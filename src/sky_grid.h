#pragma once
struct SkyGrid {
    float per;
    int w,h,d,samples;
    explicit SkyGrid(int q):per(q==0?.77f:q==1?1.29f:1.73f),
        w(int(89*per)),h(int(24*per)),d(int(76*per)),samples(q==0?8:q==1?18:26){}
    size_t count()const{return size_t(w)*h*d*samples;}
};
