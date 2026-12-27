#ifndef T9_PROF_H
#define T9_PROF_H
#include "tprof.h"
#define T9_PROF_ID_PRESENT ((const void *)3)
int t9_prof_reset(void);                  /* Returns -1 if out of memory. */
void t9_prof_frame_begin(void);           /* Call before tc_advance. */
void t9_prof_frame_end(int ran);          /* Call after tc_advance. ran is the number of updates from tc_advance. A frame with 0 updates is not counted. */
void t9_prof_report(void);
#endif
