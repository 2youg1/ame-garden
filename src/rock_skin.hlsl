// Shale material from schist.h, shorewet.h and sorption.h.
// Keep the original separation between water in pores and the surface film.
float3 supply(float datum,float up,float sky,float well,float moss,float history){
    up=ramp(-.23,.86,up);sky=saturate(sky);
    float h=max(0.,datum);
    float inlet=exp(-h/(.026+.071*well+.035*moss));
    float splash=ramp(.048+.077*well,.004,h),edge=ramp(.019+.014*well,.002,h);
    float gain=(.124+.279*well+.196*(1-sky)+.16*moss)*saturate(history);
    float flux=(winter?0.:16.*max(0.,rain))*(.091+.909*up)*(.119+.881*sky);
    float old=1-(1-gain)*exp(-.091*flux*(1+.51*well));
    float pore=saturate(1-(1-old)*(1-inlet)*(1-.41*splash));
    float tau=(.76+8.64*up*up)*(1+2.39*well);
    float wick=(.314+.686*pore)*(1-.927*moss);
    float pond=.122*edge+.094*splash*(.28+.72*well);
    float mm=flux*tau/3600.*wick+pond*(1-.66*moss);
    return float3(pore,mm*(winter?.06+.94*edge:1.),saturate(well+.078*pore));
}
float luminance(float3 c){return dot(c,float3(.23,.67,.1));}
void storeSkin(uint id,Surface a,Layers s,float3 bent,float lichen){
    float3 p=a.p,n=a.n,col=a.scan.color.rgb;
    float px=a.px,detail=ramp(.024,.0049,px),close=ramp(.0081,.0013,px);
    float cloud=fb3(p*4.28),grain=volume(p*113.9),bits=volume(p*49.13);
    float dark=ramp(.083,.309,luminance(col));
    float moist=ramp(.123,.006,p.y+.037*(cloud-.5)+.012*(bits-.5));
    float moss=ramp(.46,.768,lichen+.29*(bits-.49)+.151*s.ledge+.181*s.cut)*(1-.972*moist);
    float cavity=saturate(.137+.38*(1-a.scan.color.w)+.296*s.ledge+.443*s.cut+.154*s.band+.271*(bits-.47)+.308*(1-dark));
    float3 deposit=supply(p.y+.017*(grain-.49)+.011*(bits-.48),n.y,a.ao,cavity,moss,.519+.439*cloud);
    Sample8 pad=fetchMap(7,p.xz*float2(.861,.883)+p.y*float2(.247,.49),px*.851);
    float bright=ramp(.316,.681,luminance(col)+.137*(grain-.49));
    float bands=ramp(.12,.534,s.band*.44+s.shelf*.39+.11*a.scan.normal.w);
    float3 mineral=float3(.318,.349,.417)*(.376+1.371*luminance(col));
    mineral=lerp(mineral,col*float3(.849,.981,1.123),.411);
    mineral*=lerp(float3(.731,.843,.994),float3(1.173,1.061,.947),ramp(.227,.834,cloud+.18*bands));
    float quartz=ramp(.719,.918,grain+.149*s.iron+.063*bright);
    mineral+=float3(.121,.103,.076)*s.iron+float3(.197,.196,.171)*quartz*detail;
    mineral*=.868+.163*bands+.221*(bits-.49);
    float crust=ramp(.683,.786,bits*.31+volume(p*15.34)*.69+.253*(grain-.41));
    crust*=ramp(.184,.39,p.y)*(1-.79*deposit.x)*ramp(-.54,.39,n.y);
    mineral=lerp(mineral,float3(.549,.587,.563)*(.831+.41*grain),crust*.761);
    float3 leaf=lerp(float3(.753,.844,.724)*pad.color.xyz,float3(.278,.384,.139),.467);
    leaf*=.712+.447*grain+.147*pad.color.w;
    float3 albedo=lerp(mineral,leaf,moss);
    float fringe=ramp(.149,.041,p.y)*ramp(-.003,.021,p.y);
    albedo*=albedo*a.color*((.93+.232*dark)*(1-.243*fringe-.122*moist));
    float occ=clamp(.977-.56*s.cut-.126*s.ledge-.156*(1-dark),.147,1.);
    float3 layer=normalize(n+a.slope*(a.chip?.428+.26*close:(.734+.19*close)*(.967-.396*moss)));
    float3 b=normalize(layer+(bent-n)*(.164+.234*detail));
    float rough=clamp(.389+.43*a.scan.normal.w+.227*moss+.132*cavity-.176*quartz*detail-.063*s.iron,.311,.949);
    float h=deposit.y/(.114*(1+.437*cavity+.766*moss-.17*quartz));
    float threshold=.047+pow(1-deposit.z,1.74)*.923,foot=saturate(px/.0073);
    float width=.058+.421*foot;
    float film=lerp(ramp(max(.00003,threshold-width),threshold+width,h),1-exp(-2.29*h),foot*.574);
    float sheet=ramp(.57,2.21,h)*(.4+.6*saturate(n.y));
    float contrast=(1.54-1.3338)/(1.54+1.3338)*(2.54/.54);
    float ratio=max(.119,1-.33*ramp(.006,.976,deposit.x)*(1-contrast*contrast));
    float3 dry=clamp(albedo,.00001,1.);
    float3 absorb=(1-dry)*(1-dry)/(dry*(2*ratio));
    float3 pigment=ratio>=.99999?dry:1/(1+absorb+sqrt(absorb*(absorb+2)));
    float k=atlas[1]*.69;
    pigment=lerp(pigment,pigment*(1-k)/(1-pigment*k),film);
    float dryR=clamp(rough*(1-.111*deposit.x),.095,.987);
    float gloss=clamp(lerp(.089+.312*dryR,.038+.027*dryR,ramp(.101,1.41,h))+.021*(1-saturate(n.y)),.024,.46);
    float waterR=clamp(gloss+.21*saturate(px/.019)+.22*moss,.087,.71);
    b=normalize(lerp(b,n,.429*sheet));
    uint j=id*12;
    result[j]=pigment.x;result[j+1]=pigment.y;result[j+2]=pigment.z;
    result[j+3]=b.x;result[j+4]=b.y;result[j+5]=b.z;
    result[j+6]=occ;result[j+7]=film;result[j+8]=moss;result[j+9]=fringe;
    result[j+10]=dryR;result[j+11]=waterR;
}
