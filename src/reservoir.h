#pragma once
#include "sheetflow.h"
#include "slender.h"

// One-way handoff between two resolutions. The selected lip receives
// runoff from a catchment between its two neighbouring low points.
// Strictly a control volume, not a fluid grid through the timber.
namespace dripping {
struct Meter {
 struct Input{double time,volume;};
 struct Interval{int id;float since,period;};
 vector<double> times;
 double initial=198.,direct=0,roof=0,stored=0,growing=0,released=0,terminal=0;
 float anchor=0;
 int sources=0;
 explicit Meter(const vector<runoff::Drain>& drains){
  vector<Input> feed;
  for(auto &d:drains){
   if(d.z<761.f||d.z>941.5f)continue;
   // Horizontal travel around the copper fold and along the board.
   float path=41.f+abs(828.f-d.z);
   float delay=.098f+path/(231.f+.46f*abs(d.vz));
   feed.push_back({d.t+delay,d.v});
  }
  std::sort(feed.begin(),feed.end(),[](auto&a,auto&b){return a.time<b.time;});
  stored=initial;
  // An exposed strip of 0.016 square metres also intercepts rain.
  constexpr double flux=24./3600.*.016*1.e6; // 24 mm/h -> microlitre/s
  constexpr double dt=1./1600;
  size_t j=0;
  int index=0;
  double begin=runoff::first;
  double held=cycle(-1).postVolume;
  for(int i=0;i<6399;i++){
   double t=begin+dt*(i+1);
   while(j<feed.size()&&feed[j].time<=t){
    stored+=feed[j].volume;roof+=feed[j].volume;j++;sources++;
   }
   direct+=flux*dt;
   stored+=flux*dt;
   // Hydraulic resistance at the wood surface limits the outgoing
   // flux. Integrate until enough liquid is present to feed a pinch.
   double discharge=clamp(53.+.93*stored,0.,278.);
   double vol=min(stored,dt*discharge);
   growing+=vol;stored-=vol;
   const auto& jet=cycle(index);
   double water=jet.jetVolume+jet.thread;
   double need=water+jet.postVolume-held;
   if(growing<need)continue;
   times.push_back(t-(growing-need)/max(.01,discharge));
   growing-=need;released+=water;held=jet.postVolume;
   index++;
  }
  terminal=held;
  if(times.size()<5){fprintf(stderr,"Missing wet-feed cycles\n");exit(5);}
  // Set the editorial time origin to the release nearest the music
  // cue. Do not stretch the individual intervals.
  anchor=float(times.front());
  for(double t:times)if(abs(t+.577)<abs(anchor+.577))anchor=float(t);
 }
 double balance()const{
  return initial+cycle(-1).postVolume+direct+roof-(terminal+stored+growing+released);
 }
 Interval bracket(float relative)const{
  double t=double(relative)+anchor;
  int i=int(std::upper_bound(times.begin(),times.end(),t+1.e-6)-times.begin())-1;
  i=clamp(i,0,int(times.size())-2);
  float dt=float(times[i+1]-times[i]);
  return {i,clamp(float(t-times[i]),0.f,dt),dt};
 }
};
inline const Meter &feedMeter(){
 static const Meter meter=[](){
  runoff::sheet.advance(1.48f);
  return Meter(runoff::sheet.drains);
 }();
 return meter;
}
}
