#pragma once
#include "MotionChordAutomation.h"
#include <array>
#include <atomic>
// Routes are unique; learning and observing must be owned by one MIDI thread.
// UI requests learning through the atomic target. Export routes after stopping.
class MotionChordLearn {
 std::array<int,7> routes{{-1,-1,-1,-1,-1,-1,-1}};
 std::atomic<int> target{-1};
public:
 void arm(int p) noexcept {target.store(p>=0&&p<7?p:-1);}
 void cancel() noexcept {target.store(-1);}
 int armed()const noexcept{return target.load();}
 static int key(int ch,int cc) noexcept{return ch>=1&&ch<=16&&cc>=0&&cc<120?(ch-1)*128+cc:-1;}
 std::array<int,7> snapshot()const noexcept{return routes;}
 void restore(std::array<int,7> v) noexcept{
  cancel();routes.fill(-1);
  for(int p=0;p<7;++p){int k=v[p];if(k<0||k>=2048||k%128>=120)continue;for(int j=0;j<p;++j)if(routes[j]==k)routes[j]=-1;routes[p]=k;}
 }
 bool observe(int ch,int cc,int value,std::atomic<unsigned>& word) noexcept{
  int k=key(ch,cc);if(k<0||value<0||value>127)return false;
  int p=target.exchange(-1);if(p>=0&&p<7){for(auto& r:routes)if(r==k)r=-1;routes[p]=k;}
  for(int i=0;i<7;++i)if(routes[i]==k)return motionTryChordCC(word,static_cast<MotionChordParameter>(i),value);
  return false;
 }
};
