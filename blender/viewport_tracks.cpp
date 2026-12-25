#define main original_export_main
#include "export.cpp"
#undef main
int main(int argc,char**argv){
 if(argc!=3)return 1;
 int id=atoi(argv[2]);
 if(id<0||id>=24)return 2;
 omp_set_num_threads(4); rt.init();cfg.quality=0;setupShot(id);buildShot();
 bridge::Writer w(argv[1]);w.put("AMEDCC04",8);
 w.number(id);w.number(0);w.number(0);w.number(TRICHOME+1);w.number(1);
 w.track(id);
 for(auto &l:layers)if(l.last>l.first && ((cfg.acer && l.name.starts_with("Acer/")) || l.name.starts_with("Trees/10")))
   w.mesh(l.name,*l.mesh,l.first,l.last);
 if(cfg.acer&&!arbour.face.empty())w.separated(arbour,"Acer/Lower fans");
 w.close();rt.close();
}