#pragma once
#include <stdint.h>
#define R(a) (*(volatile uint32_t *)(uintptr_t)(a))
#define BIT(n) (1u<<(n))
#define RCC 0x40021000u
#define T2 0x40000000u
#define T4 0x40000800u
#define TIM(t,o) R((t)+(o))
static volatile uint32_t ms;
void ADAS_Tick(void){++ms;}
extern uint32_t SystemCoreClock;
static inline void tick_init(uint32_t hz){SystemCoreClock=hz;R(0xE000ED08)=0x08000000;R(0xE000E014)=hz/1000-1;R(0xE000E018)=0;R(0xE000E010)=7;}
static inline void watchdog_init(void){R(0x40003000)=0xCCCC;R(0x40003000)=0x5555;R(0x40003004)=4;R(0x40003008)=249;while(R(0x4000300C)&3){} R(0x40003000)=0xAAAA;}
static inline void watchdog_feed(void){R(0x40003000)=0xAAAA;}
static inline uint32_t age(uint32_t now,uint32_t then){return now-then;}
static inline uint8_t wait_mask(uint32_t addr,uint32_t mask,uint32_t value){for(uint32_t i=0;i<1000000;i++){if((R(addr)&mask)==value)return 1;}return 0;}
