
#ifndef ADAS_CONFIG_H
#define ADAS_CONFIG_H

#ifndef MOTOR_ENABLE
#define MOTOR_ENABLE 1
#endif

#ifndef BENCH_BUILD
#define BENCH_BUILD 1
#endif

#ifndef MCP_MHZ
#define MCP_MHZ 8
#endif

#if MOTOR_ENABLE != 0 && MOTOR_ENABLE != 1
#error Invalid MOTOR_ENABLE
#endif

#if MOTOR_ENABLE == 1 && BENCH_BUILD != 1
#error Motor operation requires BENCH_BUILD
#endif

#endif
