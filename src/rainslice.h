#pragma once
#include "math.h"

// Integrate a segment of a flight analytically in shutter time. The
// nodes store projected area AND premultiplied light. Losing sight of
// a drop between two leaves must turn off both at the same instant.
namespace rainslice {
struct Sample {
    V glow;
    float area=0;
    Sample operator+(Sample b)const{return {glow+b.glow,area+b.area};}
    Sample operator*(float a)const{return {glow*a,area*a};}
};
struct Exposure {
    static constexpr int capacity=12;
    int n;
    float extent,sigma,width;
    Sample values[capacity]{};
    Exposure(int k,float length,float blur):n(clamp(k,1,capacity)),extent(length),sigma(blur),width(length/n){}
    // The area of one sample is in squared pixels, integrated over the
    // shutter. A symmetric continuous CDF also handles subpixel travel.
    static float cdf(float x){return ss(-2.163f,2.163f,x);}
    Sample at(float x,float y)const{
        Sample s;
        if(abs(y)>3.87f*sigma)return s;
        if(width<.00037f*sigma){
            for(int k=0;k<n;k++)s=s+values[k];
            return s*(expf(-.5f*(sq((x-.5f*extent)/sigma)+sq(y/sigma)))/(tau*sq(sigma)*n));
        }
        if(x< -2.163f*sigma||x>extent+2.163f*sigma)return s;
        int first=max(0,int((x-2.163f*sigma)/width)),last=min(n-1,int((x+2.163f*sigma)/width));
        float tail=cdf((x-first*width)/sigma);
        for(int k=first;k<=last;k++){
            float head=cdf((x-(k+1)*width)/sigma);
            s=s+values[k]*(tail-head);tail=head;
        }
        return s*(expf(-.5f*sq(y/sigma))/(sqrtf(tau)*sigma*extent));
    }
};
} // namespace rainslice
