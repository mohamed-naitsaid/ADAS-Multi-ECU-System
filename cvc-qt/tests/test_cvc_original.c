#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "CVC_NODE.h"
static void input(unsigned d,unsigned v){CVC_NODE_U.RX_FRONT_Frame_0x100[0]=d;CVC_NODE_U.RX_FRONT_Frame_0x100[1]=d>>8;CVC_NODE_U.RX_SPEED_Frame_0x080[0]=v;CVC_NODE_U.RX_SPEED_Frame_0x080[1]=v>>8;CVC_NODE_U.DriverTargetSpeed_cmps=15;CVC_NODE_U.ACC_Enable=1;}
int main(void){CVC_NODE_initialize();input(1000,150);CVC_NODE_step();CVC_NODE_step();assert(CVC_NODE_Y.TargetSpeedCmd_cmps==15);assert(!CVC_NODE_Y.AEB_Active);assert(CVC_NODE_Y.TX_TARGET_Frame_0x070[0]==150);input(600,150);CVC_NODE_step();assert(CVC_NODE_Y.FCW_Active);input(400,150);CVC_NODE_step();assert(CVC_NODE_Y.ACC_Active);assert(CVC_NODE_Y.TargetSpeedCmd_cmps<15);input(250,150);CVC_NODE_step();assert(CVC_NODE_Y.AEB_Active);assert(CVC_NODE_Y.TX_AEB_Frame_0x050[0]==1);assert(CVC_NODE_Y.TX_TARGET_Frame_0x070[0]==0);input(250,0);CVC_NODE_step();assert(CVC_NODE_Y.TX_AEB_Frame_0x050[0]==2);input(1000,0);CVC_NODE_U.AEB_Reset=1;CVC_NODE_step();assert(!CVC_NODE_Y.AEB_Active);CVC_NODE_U.RX_FRONT_Frame_0x100[2]=1;CVC_NODE_step();assert(CVC_NODE_Y.TargetSpeedCmd_cmps==0);puts("PASS CVC: target, FCW, ACC, AEB braking/hold/reset, sensor fault");}
