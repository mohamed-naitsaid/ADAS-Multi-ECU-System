/* NUCLEO-L4R5ZI-P, HSI16. PI speed bench, forward only. */
#include "hw.h"
#include "adas_config.h"
#include "control.h"
#include "POWERTRAIN_ECU_NODE.h"
#ifndef MOTOR_ENABLE
#define MOTOR_ENABLE 0
#endif
#if MOTOR_ENABLE != 0 && MOTOR_ENABLE != 1
#error MOTOR_ENABLE must be 0 or 1
#endif
#ifndef BENCH_BUILD
#define BENCH_BUILD 0
#endif
#if MOTOR_ENABLE == 1 && BENCH_BUILD != 1
#error Motor operation requires explicit BENCH_BUILD
#endif
#ifndef MCP_MHZ
#define MCP_MHZ 8
#endif
#if MCP_MHZ != 8 && MCP_MHZ != 16
#error Invalid MCP clock
#endif
#define A 0x48000000u
#define D 0x48000c00u
#define SPI1_BASE_ADAS 0x40013000u
#define SPI1_CR1_ADAS R(SPI1_BASE_ADAS+0x00u)
#define SPI1_CR2_ADAS R(SPI1_BASE_ADAS+0x04u)
#define SPI1_SR_ADAS R(SPI1_BASE_ADAS+0x08u)
#define SPI1_DR8_ADAS (*(volatile uint8_t *)(uintptr_t)(SPI1_BASE_ADAS+0x0cu))
#define PWM_PERIOD 1600u
#define WHEEL_DIAMETER_MM 65u
#define ENCODER_PPR 20u
volatile uint32_t encoder_edge_count,encoder_reject_count,encoder_period_us,encoder_speed_raw;
volatile uint8_t encoder_valid,powertrain_duty,powertrain_can_valid,powertrain_fault;
volatile uint32_t rx_target_count,rx_aeb_count,powertrain_tx_errors,diag_stage;
volatile uint32_t pwm_ccr3,pwm_ccr4;
volatile uint8_t pin_flags,bench_state,bench_reason;
static uint8_t have_edge;static uint32_t prev_edge,edge_ms;
static uint8_t first_fault;static uint16_t detail;
static void pwm(uint8_t duty){if(duty>100)duty=0;powertrain_duty=duty;TIM(T4,0x3c)=PWM_PERIOD*duty/100;TIM(T4,0x40)=PWM_PERIOD*duty/100;if(!duty)TIM(T4,0x14)=1;}
static void fault(uint8_t code,uint16_t d){if(!powertrain_fault){first_fault=code;detail=d;}powertrain_fault=1;pwm(0);}
static void fail(uint32_t stage){diag_stage=stage;for(;;){}}
static void init_hw(void){
 R(RCC+0x4c)|=BIT(0)|BIT(3);(void)R(RCC+0x4c);
 R(D+0x18)=BIT(30)|BIT(31);R(D+0x0c)=(R(D+0x0c)&~(15u<<28))|(10u<<28);R(D)=(R(D)&~(15u<<28))|(5u<<28);
 R(RCC)|=BIT(8);if(!wait_mask(RCC,BIT(10),BIT(10)))fail(1);
 R(RCC+8)=(R(RCC+8)&~0x3ff3u)|1u;if(!wait_mask(RCC+8,12,4))fail(2);
 tick_init(16000000);R(RCC+0x58)|=BIT(0)|BIT(2);(void)R(RCC+0x58);
 R(A+0x18)=BIT(4)|BIT(21)|BIT(23);
 /* PA4: GPIO CS. PA5/6/7: SPI1 AF5. PA0: TIM2_CH1 AF1. */
 R(A+0x04)&=~0xf0u; /* push-pull */
 R(A+0x08)=(R(A+0x08)&~0xfc00u)|0x5400u; /* medium speed */
 R(A+0x20)=(R(A+0x20)&~0xfff0000fu)|0x55500001u;
 R(A+0x0c)&=~0xff03u;
 R(A)=(R(A)&~0xff03u)|0xa902u;
 /* SPI1 clock: APB2 = HSI16/1. Master, mode 0, MSB first,
    software NSS, 8-bit frames, RXNE threshold 8 bits, /8 = 2 MHz. */
 R(RCC+0x60)|=BIT(12); (void)R(RCC+0x60);
 SPI1_CR1_ADAS=0;
 SPI1_CR2_ADAS=(7u<<8)|BIT(12);
 SPI1_CR1_ADAS=BIT(2)|(2u<<3)|BIT(8)|BIT(9);
 SPI1_CR1_ADAS|=BIT(6);
 TIM(T2,0x28)=15;TIM(T2,0x2c)=0xffffffff;TIM(T2,0x18)=1|(8u<<4);TIM(T2,0x14)=1;TIM(T2,0x10)=0;TIM(T2,0x20)=1;TIM(T2,0)=1;
 TIM(T4,0x28)=0;TIM(T4,0x2c)=PWM_PERIOD-1;TIM(T4,0x1c)=0x6868;TIM(T4,0x20)=BIT(8)|BIT(12);pwm(0);TIM(T4,0)=1;
 R(D+0x24)=(R(D+0x24)&~0xff000000u)|0x22000000u;R(D)=(R(D)&~(15u<<28))|(10u<<28);
 watchdog_init();
}
static void encoder(void){uint32_t s=TIM(T2,0x10);if(s&BIT(9)){(void)TIM(T2,0x34);TIM(T2,0x10)=~BIT(9);encoder_reject_count++;have_edge=0;encoder_valid=0;encoder_speed_raw=0;encoder_period_us=0;}
 else if(s&BIT(1)){uint32_t cap=TIM(T2,0x34);if(TIM(T2,0x10)&BIT(9)){TIM(T2,0x10)=~BIT(9);have_edge=0;encoder_valid=0;encoder_speed_raw=0;encoder_period_us=0;encoder_reject_count++;return;}encoder_edge_count++;
  if(have_edge){uint32_t dt=cap-prev_edge;if(dt>=1000&&dt<500000){uint32_t raw=(3141593u*WHEEL_DIAMETER_MM)/(ENCODER_PPR*dt);if(raw<=2000){encoder_period_us=dt;encoder_speed_raw=raw;encoder_valid=1;}else{encoder_valid=0;encoder_speed_raw=0;encoder_period_us=0;encoder_reject_count++;}}else{encoder_valid=0;encoder_speed_raw=0;encoder_period_us=0;encoder_reject_count++;}}
  prev_edge=cap;edge_ms=ms;have_edge=1;
 }
 if(have_edge&&age(ms,edge_ms)>=500){have_edge=0;encoder_valid=0;encoder_speed_raw=0;encoder_period_us=0;}
}
static void pin(uint32_t n,uint8_t high){R(A+0x18)=BIT(n+(high?0:16));}
static void delay_us(uint32_t us){uint32_t t=TIM(T2,0x24);while(TIM(T2,0x24)-t<us){}}
/* SPI failure: force both PWM outputs off, release CS and stay locked
   until a manual reset. The watchdog remains operational. */
static void spi_abort(void){
 uint16_t sr=(uint16_t)SPI1_SR_ADAS;
 fault(10,sr);
 pin(4,1);
 SPI1_CR1_ADAS&=~BIT(6);
 diag_stage=10;
 for(;;){watchdog_feed();}
}
static void spi_wait(uint32_t mask,uint32_t expected){
 uint32_t t=TIM(T2,0x24);
 for(;;){
  uint32_t sr=SPI1_SR_ADAS;
  if(sr&(BIT(5)|BIT(6)|BIT(8)))spi_abort();
  if((sr&mask)==expected)return;
  if(TIM(T2,0x24)-t>=100u)spi_abort();
 }
}
static void begin(void){pin(4,0);delay_us(1);}
static void end(void){
 spi_wait(BIT(7),0);
 delay_us(1);pin(4,1);delay_us(1);
}
static uint8_t spi(uint8_t v){
 spi_wait(BIT(1),BIT(1));
 SPI1_DR8_ADAS=v;
 spi_wait(BIT(0),BIT(0));
 uint8_t r=SPI1_DR8_ADAS;
 encoder();
 return r;
}
static uint8_t rd(uint8_t a){begin();spi(3);spi(a);uint8_t v=spi(0);end();return v;}
static void wr(uint8_t a,uint8_t v){begin();spi(2);spi(a);spi(v);end();}
static void mod(uint8_t a,uint8_t m,uint8_t v){begin();spi(5);spi(a);spi(m);spi(v);end();}
/* Diagnostic SPI: expected and actual values are masked before comparison. */
volatile uint32_t mcp_diag_step, mcp_diag_reg, mcp_diag_expected, mcp_diag_read;
static uint8_t mcp_check(uint8_t a,uint8_t mask,uint8_t expected){
 mcp_diag_reg=a;mcp_diag_expected=expected;mcp_diag_read=rd(a)&mask;
 return mcp_diag_read==expected;
}
static uint8_t mcp_init(void){mcp_diag_step=10;begin();spi(0xc0);end();delay_us(10000);if(!mcp_check(0x0e,0xe0,0x80))return 0;
 mcp_diag_step=20;wr(0x2a,MCP_MHZ==8?0:1);wr(0x29,0x91);wr(0x28,1);if(!mcp_check(0x2a,0xff,MCP_MHZ==8?0:1)||!mcp_check(0x29,0xff,0x91)||!mcp_check(0x28,0xff,1))return 0;
 const uint8_t fa[6]={0,4,8,0x10,0x14,0x18};
 for(unsigned i=0;i<6;i++){mcp_diag_step=30+i;uint8_t a=fa[i],sid=(i<2)?0x0a:0x0e;wr(a,sid);wr(a+1,0);wr(a+2,0);wr(a+3,0);if(!mcp_check(a,0xff,sid)||!mcp_check(a+1,0xff,0)||!mcp_check(a+2,0xff,0)||!mcp_check(a+3,0xff,0))return 0;}
 for (unsigned i = 0; i < 2; i++) {
     mcp_diag_step = 40 + i;
     uint8_t a = 0x20 + 4 * i;
     wr(a,     0xff);
     wr(a + 1, 0xe0);
     wr(a + 2, 0x00);
     wr(a + 3, 0x00);
     if (!mcp_check(a,     0xff, 0xff) ||
         !mcp_check(a + 1, 0xff, 0xe0) ||
         !mcp_check(a + 2, 0xff, 0x00) ||
         !mcp_check(a + 3, 0xff, 0x00))
     {
         return 0;
     }
 }
 wr(0x60,0x04);wr(0x70,0x00);wr(0x2b,0);wr(0x2c,0);/* Normal mode: arbitration loss may retry; bounded by service_tx timeout. */
 mcp_diag_step=50;wr(0x0f,0);uint32_t t=ms;while(age(ms,t)<50){if(mcp_check(0x0e,0xe0,0)){mcp_diag_step=99;return 1;}}return 0;}
static int rx(uint16_t *id,uint8_t b[8]){
 uint8_t f=rd(0x2c);
 if(!(f&3u))return 0;
 uint8_t bank=(f&1u)?0u:1u;
 uint8_t ctrl=rd(bank?0x70u:0x60u),h[5];
 /* READ RX BUFFER: clears only this buffer's RXnIF on CS rising.
    Do not clear it again: a newer frame could already be pending. */
 begin();
 spi(bank?0x94u:0x90u);
 for(unsigned i=0;i<5;i++)h[i]=spi(0);
 for(unsigned i=0;i<8;i++)b[i]=spi(0);
 end();
 *id=(uint16_t)(((uint16_t)h[0]<<3)|(h[1]>>5));
 if(h[1]&8u){*id=0xffffu;return 1;}
 if((h[4]&0x4fu)!=8u||(ctrl&8u)){
  if(*id==0x050u||*id==CMD_ID)return -1;
  *id=0xffffu;
 }
 return 1;
}
static uint8_t pending[2];static uint32_t queued[2];
static Control gate;
static void tx_error(void){powertrain_tx_errors++; if(gate.state==RUNNING||gate.state==READY){fault(1,0);stop_lock(&gate,CAN_FAULT);pwm(0);}}
static uint8_t tx(unsigned bank,uint16_t id,const uint8_t b[8]){uint8_t a=0x30+16*bank;if(pending[bank]||(rd(a)&8))return 0;mod(a,0x70,0);mod(0x2c,4u<<bank,0);begin();spi(2);spi(a+1);spi(id>>3);spi(id<<5);spi(0);spi(0);spi(8);for(unsigned i=0;i<8;i++)spi(b[i]);end();begin();spi(0x80|(1u<<bank));end();pending[bank]=1;queued[bank]=ms;return 1;}
static void service_tx(void){for(unsigned i=0;i<2;i++)if(pending[i]){uint8_t a=0x30+16*i,c=rd(a);if(!(c&8)){uint8_t f=rd(0x2c);pending[i]=0;if(!(f&(4u<<i))||(c&0x40)){tx_error();}}else if(age(ms,queued[i])>=30){mod(a,8,0);pending[i]=0;tx_error();}}}
/* Pin readback: bit 0 PD14 IDR, bit 1 PD15 IDR, bit 2 PA0 IDR,
   bit 3 both PD pins configured AF2. At intermediate duty IDR is instantaneous. */
static uint8_t read_pins(void){
 uint8_t f=((R(D+0x10)>>14)&3u)|(MOTOR_ENABLE?16u:0u);f|=(R(A+0x10)&1u)<<2;
 if((R(D)&0xf0000000u)==0xa0000000u&&(R(D+0x24)&0xff000000u)==0x22000000u)f|=8u;
 return f;
}
__attribute__((noreturn)) void ADAS_Run(void){
 init_hw();POWERTRAIN_ECU_NODE_initialize();diag_stage=3;if(!mcp_init()){fault(3,0);fail(4);}diag_stage=7;gate.aeb=2;
 uint32_t last_tx=ms,last_health=ms,last_step=ms; uint8_t model_speed_valid=0;
 for(;;){
  encoder();service_tx();control_tick(&gate,ms,encoder_valid);
  if(!gate.duty && powertrain_duty)pwm(0);
  for(unsigned n=0;n<4;n++){
   uint16_t id;uint8_t b[8];int r=rx(&id,b);if(!r)break;
   if(r<0){gate.seen_t=0;gate.seen_a=0;stop_lock(&gate,BAD_FRAME);pwm(0);continue;}
   if(id==CMD_ID){rx_target_count++;target_frame(&gate,ms,b);}
   if(id==0x050){rx_aeb_count++;aeb_frame(&gate,ms,b);}
   if(!gate.duty)pwm(0);
  }
  uint32_t now=ms;
  if(age(now,last_health)>=10){last_health=now;uint8_t ef=rd(0x2d);if((rd(0x0e)&0xe0)||(ef&0xf8)||rd(0x29)!=0x91){fault(4,ef);stop_lock(&gate,CAN_FAULT);}}
  control_tick(&gate,ms,encoder_valid);
  if(age(now,last_step)>=10){if(age(now,last_step)>=20){fault(9,(uint16_t)age(now,last_step));}last_step=now;model_speed_valid=encoder_valid;control_step(&gate,ms,model_speed_valid,encoder_speed_raw,MOTOR_ENABLE&&!powertrain_fault);}
  if(powertrain_fault)stop_lock(&gate,CAN_FAULT);
  uint8_t desired = 0;
  if (MOTOR_ENABLE &&
      !powertrain_fault &&
      gate.state == RUNNING &&
      gate.aeb == 0 &&
      fresh(&gate, ms))
  {
      desired = gate.duty;
  }
  if(desired!=powertrain_duty)pwm(desired);
  powertrain_can_valid=!powertrain_fault&&fresh(&gate,ms);
  bench_state=gate.state;bench_reason=gate.reason;pin_flags=read_pins();pwm_ccr3=TIM(T4,0x3c);pwm_ccr4=TIM(T4,0x40);
  if(age(now,last_tx)>=50){last_tx=now;
   uint8_t s[8]={0xb1,powertrain_can_valid,powertrain_duty,gate.aeb,encoder_valid,powertrain_fault,MOTOR_ENABLE,0};
   if(!pending[0]&&!tx(0,0x081,s))tx_error();
   if(!pending[1]){
    if(powertrain_fault){uint8_t d[8]={first_fault,detail,detail>>8,rd(0x2d),rd(0x1c),rd(0x1d),rd(0x0e),0xd1};(void)tx(1,0x082,d);}
    else if(encoder_valid&&model_speed_valid){if(encoder_speed_raw<=2000u && !tx(1,0x080,POWERTRAIN_ECU_NODE_Y.TX_SPEED_Frame_0x080))tx_error();}
   }
  }
  if(powertrain_fault||gate.state!=RUNNING||!MOTOR_ENABLE){if(powertrain_duty)pwm(0);}
  watchdog_feed();
 }
}
