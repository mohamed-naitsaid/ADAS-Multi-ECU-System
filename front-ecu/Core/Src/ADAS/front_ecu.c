/* Blue Pill STM32F103C8T6, HSE 8 MHz, bxCAN 500 kb/s. */
#include "hw.h"
#include "FRONT_ECU_NODE.h"
#define A 0x40010800u
#define C 0x40006400u
volatile uint32_t front_tx_count,front_tx_errors,front_distance_raw,front_sensor_fault=1,front_init_fault;
static void fail(uint32_t code){front_init_fault=code;for(;;){}}
static void init(void){
 R(RCC)|=BIT(16); if(!wait_mask(RCC,BIT(17),BIT(17)))fail(1);
 R(RCC+4)=(R(RCC+4)&~0x3u)|1u; if(!wait_mask(RCC+4,12,4))fail(2);
 tick_init(8000000);
 R(RCC+0x18)|=BIT(0)|BIT(2); R(RCC+0x1c)|=BIT(0)|BIT(25);
 R(A+0x10)=BIT(17); /* TRIG initially low */
 R(A)=(R(A)&~0xffu)|0x24u; /* PA0 floating input, PA1 2 MHz output */
 R(A+4)=(R(A+4)&~((15u<<12)|(15u<<16)))|(4u<<12)|(11u<<16); /* PA11 RX PA12 AF PP */
 TIM(T2,0x28)=7;TIM(T2,0x2c)=65535;TIM(T2,0x14)=1;TIM(T2,0)=1;
 R(0x40010004)&=~(3u<<13); R(C)=BIT(0)|BIT(4)|BIT(6);if(!wait_mask(C+4,1,1))fail(3);
 R(C+0x1c)=(1u<<20)|(12u<<16); /* 8 MHz / (1 * 16) */
 R(C+0x200)=1;R(C+0x20c)|=1;R(C+0x204)&=~1u;R(C+0x214)&=~1u;
 R(C+0x240)=0;R(C+0x244)=0;R(C+0x21c)|=1;R(C+0x200)=0;
 R(C)&=~1u;if(!wait_mask(C+4,1,0))fail(4);
 watchdog_init();
}
static uint16_t us(void){return (uint16_t)TIM(T2,0x24);}
static uint16_t elapsed(uint16_t t){return (uint16_t)(us()-t);}
static uint8_t echo(void){return (R(A+8)&1u)!=0;}
static void transmit(const uint8_t b[8]){
 uint32_t tsr=R(C+8); if(!(tsr&BIT(26))){front_tx_errors++;return;}
 if(tsr&1u){if(tsr&2u)front_tx_count++;else front_tx_errors++;R(C+8)=1;}
 R(C+0x184)=8;R(C+0x188)=(uint32_t)b[0]|((uint32_t)b[1]<<8)|((uint32_t)b[2]<<16)|((uint32_t)b[3]<<24);R(C+0x18c)=(uint32_t)b[4]|((uint32_t)b[5]<<8)|((uint32_t)b[6]<<16)|((uint32_t)b[7]<<24);R(C+0x180)=(0x100u<<21)|1;
}
__attribute__((noreturn)) void ADAS_Run(void){init(); FRONT_ECU_NODE_initialize(); R(RCC+0x18)|=BIT(4); (void)R(RCC+0x18); R(0x40011010)=BIT(13); R(0x40011004)=(R(0x40011004)&~(15u<<20))|(2u<<20); uint32_t led=ms;uint32_t last_measure=ms-70,last_tx=ms-20;uint16_t started=0,rise=0;uint8_t state=0;
 for(;;){uint32_t now=ms;
  if(!state&&age(now,last_measure)>=70){last_measure=now;if(echo()){front_sensor_fault=1;front_distance_raw=0;}else{R(A+0x10)=BIT(1);started=us();state=1;}}
  if(state==1&&elapsed(started)>=12){R(A+0x10)=BIT(17);started=us();state=2;}
  if(state==2){if(echo()){rise=us();state=3;}else if(elapsed(started)>=30000){front_sensor_fault=1;front_distance_raw=0;state=0;}}
  if(state==3){uint16_t width=elapsed(rise);if(!echo()){uint32_t raw=((uint32_t)width*343u+1000u)/2000u;front_sensor_fault=(raw<20||raw>4000);front_distance_raw=front_sensor_fault?0:raw;state=0;}else if(width>=30000){front_sensor_fault=1;front_distance_raw=0;state=0;}}
  if(age(now,last_tx)>=20){last_tx=now;FRONT_ECU_NODE_U.RawFrontDistance_cm=front_sensor_fault?-1.0:(double)front_distance_raw/10.0; FRONT_ECU_NODE_step(); transmit(FRONT_ECU_NODE_Y.TX_FRONT_Frame_0x100);}
  if(age(now,led)>=500){led=now; R(0x4001100c)^=BIT(13);}
  watchdog_feed();
 }
}
