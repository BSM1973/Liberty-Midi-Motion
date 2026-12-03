#include "MidiFoundation.h"
#include "PerformanceState.h"
#include "MotionSnapshot.h"
int main()
{
    MidiFoundation m;
    if (m.inputEvents.load() != 0 || m.lastNote.load() != -1) return 1;
    m.observe(60, 100); m.forwarded();
    m.observe(-1, 0); m.forwarded();
    if (m.inputEvents.load() != 2 || m.outputEvents.load() != 2) return 2;
    if (m.lastNote.load() != 60 || m.lastVelocity.load() != 100) return 3;
    m.observe(127, 1); m.forwarded();
    if (m.lastNote.load() != 127 || m.lastVelocity.load() != 1) return 4;
    PerformanceState p;
    if(p.snapshot()!=PerformanceState::defaults||p.takeDirty()!=0) return 5;
    p.set(0,200); if(p.values[0].load()!=127||p.takeDirty()!=1) return 6;
    p.learnTarget.store(1);p.observe(3,74,90,1);
    if(p.routes[1].load()!=330||p.values[1].load()!=90||p.takeDirty()!=2) return 7;
    p.observe(2,74,22,1); if(p.values[1].load()!=90) return 8;
    p.learnTarget.store(2);p.observe(3,74,44,1);
    if(p.routes[1].load()!=-1||p.routes[2].load()!=330||p.takeDirty()!=4) return 9;
    p.setBypass(true);p.observe(3,74,10,1);p.set(2,60);
    if(p.takeDirty()!=0||p.values[2].load()!=60) return 10;
    p.setBypass(false);if(p.takeDirty()!=15) return 11;
    p.learnTarget.store(0);p.observe(1,20,50,1);
    if(p.values[0].load()!=50||p.takeDirty()!=0) return 12;
    p.learnTarget.store(3);p.observe(1,123,0,1);
    if(p.learnTarget.load()!=3||p.routes[3].load()!=-1) return 13;
    p.apply({1,2,3,4}); if(p.snapshot()!=PerformanceState::Values{1,2,3,4}||p.takeDirty()!=15) return 14;
    MotionSnapshot a,b;
    if(a!=b) return 15;
    a.values={-1,128,64,100};a.routes={330,330,2048,123};a.channel=17;
    a.sanitize();
    if(a.values!=PerformanceState::Values{0,127,64,100}||a.routes!=PerformanceState::Values{330,-1,-1,-1}||a.channel!=16) return 16;
    b=a;if(a!=b)return 17;
    b.bypass=true;if(a==b)return 18;
    const auto serial=p.learnSerial.load();
    p.learnTarget.store(0);p.observe(1,120,0,1);
    if(p.learnSerial.load()!=serial||p.learnTarget.load()!=0)return 19;
    p.observe(1,7,90,1);
    if(p.learnSerial.load()!=serial+1||p.learnTarget.load()!=-1||p.routes[0].load()!=7)return 20;
    p.learnTarget.store(4);p.observe(2,71,127,1);
    if(p.globalValues[0].load()!=24||p.globalRoutes[0].load()!=199)return 21;
    p.learnTarget.store(5);p.observe(2,71,0,1);
    if(p.globalRoutes[0].load()!=-1||p.globalValues[1].load()!=1)return 22;
    a.globals={99,0,200,99};a.globalRoutes={330,199,199,-1};a.sanitize();
    if(a.globals!=PerformanceState::Values{24,1,100,50}||a.globalRoutes!=PerformanceState::Values{-1,199,-1,-1})return 23;
    MotionTap tap;
    if(tap.tap(1000)!=0||tap.tap(1500)!=12000||tap.tap(2000)!=12000||tap.tap(6000)!=0)return 24;
    MotionClock clock;double q=0;
    if(clock.update(false,true,true,0,120,48000,480,q)||q!=0)return 25;
    if(clock.update(false,true,true,.02,120,48000,480,q))return 26;
    if(!clock.update(false,true,true,8,120,48000,480,q))return 27;
    if(!clock.update(false,true,false,8,120,48000,480,q))return 28;
    if(!clock.update(true,true,false,8,90,48000,480,q))return 29;
    PerformanceState m2;
    m2.setMap(0,PerformanceState::makeMap(1,0,127));m2.set(0,127);
    if(m2.effectiveGlobals()[0]!=24)return 30;
    m2.setMap(1,PerformanceState::makeMap(1,127,0));m2.set(1,127);
    if(m2.effectiveGlobals()[0]!=-24||m2.owner(0)!=1||m2.maps[0].load()!=PerformanceState::defaultMap)return 31;
    m2.setMap(1,PerformanceState::defaultMap);if(m2.effectiveGlobals()[0]!=0)return 32;
    m2.setMap(2,PerformanceState::makeMap(4,32,96));m2.set(2,127);
    if(m2.effectiveGlobals()[3]!=38)return 33;
    return 0;
}
