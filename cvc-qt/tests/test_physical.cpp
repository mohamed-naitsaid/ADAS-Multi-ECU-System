#include "../backend/PhysicalController.h"
#include "../backend/can/SocketCan.h"
#include <cassert>
#include <iostream>
using namespace Physical;
static bool stopped(const Output&o){return CanProtocol::readU16(o.targetFrame)==0 && o.targetFrame.data[4]==0;}
int main(){
 CanFrame st;st.id=0x081;st.data={0xb1,1,0,2,0,0,1,0};auto s=decodeStatus(st);assert(s&&s->commands&&s->motorEnabled&&!s->speedValid);st.data[0]=0xd2;assert(!decodeStatus(st));
 CanFrame v;v.id=0x080;v.data={0xdf,0,0xdf,0,0xdf,0,0,0};assert(std::abs(*Physical::decodeSpeed(v)-22.3)<1e-6);v.data[2]=0;assert(!Physical::decodeSpeed(v));
 Inputs i;i.healthy=i.ack=i.pwmZero=i.modelReady=true;i.aebNormal=true;i.distance=120;i.driver=i.modelTarget=15;i.modelAeb=0;
 Gate dry; auto d=dry.step(i,0);assert(CanProtocol::readU16(d.targetFrame)==150&&d.targetFrame.data[4]==0);assert(!dry.start(i,0));
 Gate g(true);assert(stopped(g.step(i,0)));assert(g.start(i,0));assert(stopped(g.step(i,399)));auto r=g.step(i,400);assert(CanProtocol::readU16(r.targetFrame)==150&&r.targetFrame.data[4]==0xa5);assert(stopped(g.step(i,1050)));assert(g.phase()==Gate::Idle);
 assert(g.start(i,1100));g.step(i,1500);i.speedValid=true;i.speed=15;i.pwmZero=false;assert(!stopped(g.step(i,1600)));i.modelTarget=13;assert(CanProtocol::readU16(g.step(i,1610).targetFrame)==130);i.modelTarget=11;assert(stopped(g.step(i,1620)));assert(g.phase()==Gate::Idle);i.modelTarget=15;assert(stopped(g.step(i,1630)));
 i.pwmZero=true;i.speedValid=false;assert(g.start(i,2000));g.step(i,2400);i.distance=20;auto b=g.step(i,2410);assert(stopped(b)&&b.aebFrame.data[0]==2);i.distance=120;assert(stopped(g.step(i,2420)));
 assert(g.start(i,3000));g.step(i,3400);i.speedValid=true;i.speed=15;g.step(i,3500);i.speedValid=false;assert(stopped(g.step(i,3510)));i.healthy=false;assert(stopped(g.step(i,3520)));
 i.healthy=true;i.modelAeb=1;assert(dry.step(i,4000).aebFrame.data[0]==1);i.modelAeb=0;i.speedValid=false;assert(g.start(i,4100));g.step(i,4500);i.speedValid=true;i.speed=15;assert(!stopped(g.step(i,4600)));assert(stopped(g.step(i,6000)));
 #ifdef __linux__
 can_frame n{};n.can_id=0x081;n.len=8;assert(SocketCan::decodeNative(n));n.can_id=0x082;assert(SocketCan::decodeNative(n));n.can_id|=CAN_RTR_FLAG;assert(!SocketCan::decodeNative(n));
 #endif
 std::cout<<"PASS status B1, speed format, DRY, explicit arm, 400ms prepare, prime, ACC reduction, AEB, encoder loss, timeout, no auto-restart, SocketCAN decode\n";
}
