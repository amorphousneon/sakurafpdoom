#ifndef __TIME
#define __TIME

#ifdef __cplusplus
extern "C" {
#endif

#if !defined(_TIME_T_DECLARED) && !defined(__time_t_defined)
#define _TIME_T_DECLARED
#define __time_t_defined
typedef long time_t;
#endif

time_t time (time_t*);

#ifdef __cplusplus
}
#endif

#endif
