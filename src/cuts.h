#pragma once
constexpr int cuts[]={0,182,342,538,687,902,1074,1203,1364,1544,1724,1910,2115,2258,2394,2535,2712,2864,3043,3223,3358,3571,3810,3990,4350};
inline int countFrames(int s){return cuts[s+1]-cuts[s];}
// First complete exposure of each lens change within the flower take.
constexpr int irisCuts[]={66,106};
