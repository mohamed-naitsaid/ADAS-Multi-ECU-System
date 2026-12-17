#include "../backend/PhysicalController.h"
#include <cassert>
#include <iostream>
using namespace Physical;
static bool stopped(const Output& o) { return CanProtocol::readU16(o.targetFrame)==0 && o.targetFrame.data[4]==0; }
int main() {
    Inputs i;
    i.healthy=i.ack=i.pwmZero=i.modelReady=i.aebNormal=true;
    i.distance=85; i.driver=i.modelTarget=18; i.modelAeb=0;
    i.labDistanceProfile=true; i.integrationProfile=true;
    Gate g(true);
    assert(!g.start(Inputs{},0));
    i.modelTarget=11; assert(!g.canStart(i)); i.modelTarget=18;
    assert(g.canStart(i)); assert(g.start(i,0));
    assert(stopped(g.step(i,399)));
    assert(CanProtocol::readU16(g.step(i,400).targetFrame)==180);
    i.speedValid=true; i.speed=15; i.pwmZero=false;
    assert(!stopped(g.step(i,500)));
    assert(!stopped(g.step(i,10399)));
    assert(stopped(g.step(i,10400)));
    assert(stopped(g.step(i,10401)));
    i.speedValid=false; i.pwmZero=true;
    assert(g.start(i,11000)); g.step(i,11400);
    assert(stopped(g.step(i,12050)));
    assert(g.start(i,13000)); g.step(i,13400);
    i.speedValid=true; i.speed=15; i.pwmZero=false;
    assert(!stopped(g.step(i,13500)));
    i.distance=20; auto b=g.step(i,13510);
    assert(stopped(b)&&b.aebFrame.data[0]==1);
    i.distance=85; assert(stopped(g.step(i,13520)));
    i.pwmZero=true; i.speedValid=false; assert(g.start(i,14000)); g.step(i,14400);
    i.healthy=false; assert(stopped(g.step(i,14410)));
    i.healthy=true; assert(g.start(i,15000)); g.step(i,15400);
    i.speedValid=true; i.speed=15; i.pwmZero=false; g.step(i,15500);
    i.speedValid=false; assert(stopped(g.step(i,15510)));
    std::cout<<"PASS integration: LAB80, 10s limit, 650ms encoder acquisition, AEB, CAN loss, encoder loss, no auto restart\n";
}
