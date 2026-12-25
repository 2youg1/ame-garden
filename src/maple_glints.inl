// Shared by the CPU reference and MapleGlints. No foreground or water-depth dependencies.
 // Overlapping sky strips at several heights have distinct colour.
 float sunLeft=cut(-.231f,.204f,.026f,.00496f,.018f)+1.791f*cut(-.218f,.243f,.039f,.0073f,-.016f);
 float sunRight=.536f*cut(.212f,.212f,.024f,.0053f,-.043f)+.491f*cut(.202f,.234f,.032f,.0036f,-.015f);
 float lowerRight=cut(.168f,.244f,.016f,.00312f,.043f)+1.21f*cut(.204f,.234f,.029f,.00211f,-.057f);
 float fringe=cut(.213f,.201f,.029f,.00112f,.027f)+.228f*cut(.221f,.19f,.029f,.0021f,-.076f);
 float archGap=.681f*cut(.077f,.28f,.051f,.009f,-.092f)+.316f*cut(.121f,.27f,.049f,.007f,.033f);
 float highArc=cut(.092f,.278f,.047f,.00541f,-.104f);
 float lowerArc=cut(.061f,.288f,.039f,.0031f,.04f);
 float farGap=cut(.112f,.253f,.036f,.013f,-.028f);
 float arcTip=.751f*cut(-.113f,.291f,.026f,.00397f,-.064f);
 float glitterWest=cut(-.231f,.204f,.024f,.00148f,.014f)+2.121f*cut(-.216f,.243f,.035f,.00245f,-.031f);
 float glitterEast=cut(.204f,.213f,.024f,.00191f,.037f)+.301f*cut(.199f,.199f,.039f,.00216f,-.037f)+1.033f*cut(.193f,.23f,.032f,.00143f,-.014f);
 float folds=cut(.071f,.282f,.057f,.00186f,-.064f)+.721f*cut(.137f,.267f,.039f,.00241f,-.11f);
 float sieve=ss(.246f,.811f,.44f*tissue+.31f*clusters+.36f*crinkle);
 float shaft=.157f+.582f*sieve+.431f*crinkle;
 float dash=ss(.41f,.781f,.431f*grain+.38f*texture+.372f*crinkle);
 V pale=V(.611f,1.213f,1.047f),silver=V(1.417f,1.667f,1.136f);
 float facet=.097f+.51f*breeze+2.074f*sq(shimmer);
 float westLane=cut(-.214f,.244f,.044f,.0024f,-.021f);
 float eastLane=cut(.195f,.214f,.019f,.0098f,.026f)+cut(.182f,.227f,.028f,.0074f,-.063f);
 float innerLane=cut(.067f,.281f,.063f,.0067f,.017f);
 float middleLane=cut(.112f,.282f,.036f,.00243f,.036f);
 float basePower=.817f;
 float glintPower=2.86f;
 float glare=(.239f+1.024f*sq(dash))*(.41f+.881f*tissue)*(.631f+.731f*facet);
 V openings=pale*(sunLeft*.711f+sunRight*.631f+archGap*.892f+farGap*.251f+arcTip*.821f)*shaft*basePower;
 openings+=V(.247f,1.044f,.918f)*(archGap+.312f*farGap)*(.248f+.648f*split);
 openings+=silver*glintPower*glare*(.378f*glitterWest+.391f*glitterEast+.411f*folds+.74f*arcTip);
 openings+=V(.633f,2.17f,1.804f)*(.133f+.94f*tissue)*sq(dash)*(.218f*sunLeft+.341f*archGap+.471f*sunRight);
 openings+=V(.461f,1.21f,1.163f)*(highArc+lowerArc+lowerRight+fringe)*basePower*(.181f+.634f*piercing+1.053f*split);
 openings+=V(.931f,1.371f,1.624f)*(.269f+.917f*split)*(.372f+1.262f*piercing)*fringe;
 openings+=V(1.313f,2.137f,1.621f)*(.17f+.944f*split)*(.281f+.947f*grain)*(lowerRight+.383f*arcTip);
 openings*=.742f+.279f*split+.179f*tissue;
 openings+=V(1.96f,2.48f,2.06f)*(.14f+1.739f*strength)*sq(shimmer)*(.117f+.861f*split)*(.314f*westLane+.363f*eastLane+.613f*innerLane+.537f*middleLane);
 openings+=V(.398f,.947f,1.531f)*(.476f+.612f*shimmer)*westLane*(.34f+.836f*crinkle);
 openings+=V(.331f,1.218f,1.468f)*middleLane*(.181f+.538f*crinkle+.461f*grain);
 openings*=1.f-.619f*fogBank*(1.f-.766f*glaze)-.13f*farGap;
 openings*=1.f-fac*(.744f*bankRim+.416f*acrossArm+.29f*clearPond);
 float jagged=ss(.33f,.827f,nn(133.156f*u+1.314f*branches,733.947f*y+4.17f*u)+.69f*breeze+.17f*grain-.513f);
 float flicker=ss(.33f,.841f,nn(x*39.371f-tissue*.37f-mapleTime*.33f,z*115.341f+grain*.516f+mapleTime*1.03f)+.29f*breeze-.14f);
 float loft=aperture(.219f,.203f,.023f,.00064f,.052f)+aperture(.193f,.216f,.041f,.00085f,-.043f)
           +aperture(.201f,.221f,.016f,.00085f,-.041f)+aperture(.221f,.214f,.021f,.00056f,.003f);
 float tail=aperture(.208f,.233f,.034f,.00128f,-.008f)+aperture(.189f,.212f,.028f,.00161f,.045f)
           +aperture(.208f,.198f,.026f,.0017f,-.074f);
 float top=aperture(.223f,.189f,.037f,.0021f,-.073f);
 float bankGlow=aperture(.207f,.221f,.031f,.016f,-.019f)+.31f*aperture(.201f,.2f,.036f,.007f,.013f);
 float silverBend=aperture(.052f,.283f,.054f,.0039f,-.016f)+.714f*aperture(.092f,.276f,.057f,.00411f,-.063f);
 float west=aperture(-.235f,.204f,.026f,.00316f,.013f)+.816f*aperture(-.214f,.242f,.038f,.00417f,-.016f);
 float pinholes=ss(.571f,.83f,.381f*fineAngle+.27f*jagged+.51f*flicker+.27f*shimmer-.163f);
 float filament=ss(.387f,.729f,.647f*jagged+.377f*texture+.313f*breeze-.191f);
 float needles=ss(.619f,.907f,.431f*filament+.513f*pinholes+.47f*shimmer-.081f);
 V reflectedSun=V(2.346f,2.917f,1.74f)*(loft+.481f*tail+.567f*top)*(.07f+.737f*filament)*(.146f+.814f*beams);
 reflectedSun+=V(3.517f,4.741f,3.39f)*sq(pinholes)*(.19f+.96f*fineAngle)*(1.321f*bankGlow+.629f*silverBend+.573f*west);
 reflectedSun+=V(9.413f,10.862f,9.498f)*needles*(.741f+jagged)*(.817f*bankGlow+1.07f*silverBend+.51f*west);
 V broadGap=V(.421f,1.387f,1.381f)*(.641f+.539f*split)*(
     aperture(.147f,.27f,.042f,.00261f,.009f)
    +aperture(.105f,.275f,.034f,.00394f,-.014f)
    +.416f*aperture(.178f,.248f,.016f,.00326f,.011f));
 broadGap+=V(.217f,1.642f,1.491f)*(.156f+.804f*piercing)*(
     aperture(.172f,.224f,.022f,.00166f,.018f)
    +aperture(.208f,.202f,.019f,.00191f,.082f)
    +aperture(.223f,.234f,.018f,.00116f,.014f)
    +.911f*aperture(.169f,.245f,.018f,.00171f,.009f));
 V gapsLight=.814f*broadGap+openings;
 gapsLight*=1.f-clearing*(.671f*eastBreak*(1-.86f*lightWell)+.381f*acrossArm*(1.f-.681f*salt));
