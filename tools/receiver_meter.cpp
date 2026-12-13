// Separate illumination on receiver surfaces from their material. Emit
// linear samples rather than a colour-graded image so small discontinuities
// have a physical scale. Pixel coordinates refer to the nominal frame.
#include "../src/render.h"

int main(int argc,char** argv){
    if(argc!=9){
        fprintf(stderr,"Usage: receiver-meter shot frame width quality x0 y0 x1 y1 > field.tsv\n");
        return 2;
    }
    int take=atoi(argv[1]), frame=atoi(argv[2]),w=atoi(argv[3]);
    int h=w*9/16,quality=atoi(argv[4]);
    int x0=atoi(argv[5]),y0=atoi(argv[6]),x1=atoi(argv[7]),y1=atoi(argv[8]);
    if((take!=22&&take!=7)||frame<0||frame>=countFrames(take)
       ||w<96||w>8192||quality<0||quality>3||x0<0||x0>=x1||x1>w||y0<0||y0>=y1||y1>h)return 2;
    omp_set_num_threads(3);
    rt.init();
    cfg.N=1;
    cfg.quality=quality;
    setupShot(take);
    buildShot();
    rt.build();
    bake();
    cfg.frame=frame;
    animate(frame/24.f);
    if(climate::garden.enabled){
        climate::garden.advance(cfg.t);
        climate::garden.lighting();
        rainlight::room.relight();
    }
    viewfinder(0);
    cam.setup(w,h);
    hydrate();
    rt.flex(cfg.clock,0);
    rt.rebuild();
    puts("x\ty\tmat\tdistance\tlocalX\tlocalY\tlocalZ\topening\tsun\tbase\tindirect\tbeam\tdiffuse\tgloss\twet\tcontact\tY");
    for(int y=y0;y<y1;y++)for(int x=x0;x<x1;x++){
        V d=cam.ray(x+.5f,y+.5f);
        auto h=rayhit(cam.pos,d,31.f);
        if(!cast(h))continue;
        Surf s(h,cam.pos,d);
        if(!(s.k==QUARTZ||s.k==CAST||s.k==TILE))continue;
        V p=shrineFrame.local(s.p);
        if(max(abs(p.x),abs(p.z))>2.f)continue;
        quarry::Balance b;
        float step=h.ray.tfar/cam.focal*min(4.f,1.f/(.24f+abs(dot(s.n,d))));
        V beauty=quarry::lit(s,d,step,0,&b);
        printf("%d\t%d\t%d",x,y,int(s.k));
        for(float f:{h.ray.tfar,p.x,p.y,p.z,s.ao,s.sun,b.albedo.lum(),b.ambient.lum(),
                  b.beam.lum(),b.scatter.lum(),b.reflection.lum(),b.clear,b.contact,beauty.lum()})
            printf("\t%.7g",f);
        putchar('\n');
    }
    rt.close();
}
