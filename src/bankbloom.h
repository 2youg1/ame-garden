#pragma once
#include "math.h"

// Five lobes of ONE corolla. The lower wall is continuous all the way
// around. A shortened meridian between adjacent lobes defines the sinus.
// All distances are in metres. This is the pond camera's geometry level.
namespace bankbloom {
constexpr int lobes=5, around=20, steps=5;
constexpr float rows[steps+1]={0.f,.282f,.492f,.696f,.866f,1.f};
struct Bud {
    V axis,top,side;
    float scale,opening,age,phase,pin,hold;
    Bud(V bearing,float length,float maturity,uint seed){
        RNG random(seed);
        age=sat(maturity);
        phase=random.a();
        // The largest beads roll away from an open flower. The load
        // supported in the sinuses and on the lower lip remains.
        hold=sq(random.f())*(.52f+.48f*ss(.1f,.56f,age))*(1-.39f*ss(.76f,1.f,age));
        opening=ss(.091f,.83f,age);
        scale=length*(.677f+.323f*ss(.018f,.717f,age));
        pin=mix(.007f,.081f,age)+.065f*hold;
        float sag=pin+.179f*ss(.818f,1.f,age);
        V tilt=Y-bearing*dot(Y,bearing);
        axis=(bearing-tilt*sag).unit();
        top=Y-axis*axis.y;
        if(top.len2()<1.e-6f)top=ortho(axis);
        top=rotate(top.unit(),axis,.31f*sinf(phase));
        side=cross(axis,top);
    }
    // θ=0 is the dorsal lobe. The finer vascular pattern is averaged
    // in the pigment at this distance, not drawn as bright ink.
    V point(float angle,float meridian) const{
        float sinus=sq(.5f-.5f*cosf(lobes*angle));
        float fine=sinf(3*angle+phase)*.54f+.46f*cosf(7*angle-.71f*phase);
        float t=meridian*(1-sinus*(.075f+.151f*opening)*ss(.337f,1.f,meridian));
        float terminal=ss(.382f,1.f,t), lip=ss(.63f,1.f,t);
        float wave=.059f*fine+.022f*sinf(2*angle+.29f*phase);
        float angle2=angle+(.113f*sin(phase)+.036f*fine)*terminal;
        V radial=top*cosf(angle2)+side*sinf(angle2);
        float spread=.087f+.195f*t+.113f*sinf(t*pi);
        spread+=opening*(.654f*powf(t,2.36f)+.074f*terminal);
        spread+=terminal*(wave+.034f*cosf(angle));
        spread-=.16f*(1.f-opening)*lip;
        float reach=t*(1.176f-.117f*opening)-(.016f+.243f*opening)*lip;
        reach+=terminal*(.133f*wave+.028f*cosf(angle))+.017f*fine*lip;
        float bend=pin*sq(t)*(.84f-.57f*radial.y);
        return (axis*reach+radial*spread-Y*bend)*scale;
    }
    V normal(float theta,float t)const{
        V meridian=point(theta,sat(t+.014f))-point(theta,sat(t-.014f));
        V lat=point(theta+.041f,t)-point(theta-.041f,t);
        return cross(meridian.unit(),lat.unit()).unit();
    }
    // A curved filament carries a dark anther at the end. All bend up
    // from the throat towards a shared side, with small individual yaw.
    V stamen(int i,float t)const{
        float theta=phase+tau*i/lobes;
        V lateral=side*sinf(theta)+top*cosf(theta);
        float length=(.936f+.418f*opening)*(.926f+.067f*cosf(theta*2.f));
        V curl=top*(.162f+.046f*sin(phase))-.078f*Y+lateral*.221f;
        V offset=lateral*.079f+t*(lateral*.021f-top*.076f)+curl*sq(t);
        return (axis*(.209f+t*(length-.209f))+offset*(.23f+.77f*opening))*scale;
    }
};
} // namespace bankbloom
