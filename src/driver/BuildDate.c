#include "version.h"

#if VERSION >= VERSION_GC_1_3
#define BUILD_TIME "17:24:36"
#define BUILD_DATE "Jan 10 2002"
#elif VERSION >= VERSION_GC_1_2_5
#define BUILD_TIME "10:58:30"
#define BUILD_DATE "Apr 23 2001"
#elif VERSION >= VERSION_GC_1_1
#define BUILD_TIME "12:08:38"
#define BUILD_DATE "Feb  7 2001"
#else
#define BUILD_TIME "14:30:41"
#define BUILD_DATE "Apr 13 2000"
#endif

char *build_time = BUILD_TIME;
char *build_date = BUILD_DATE;
