#ifndef MWCC_HOST_PROBE_ERRNO_H
#define MWCC_HOST_PROBE_ERRNO_H

#include "version.h"

typedef struct {
#if VERSION >= VERSION_GC_2_7
    int field_0x0;
#endif
    int errno;
} _ThreadLocalData;

_ThreadLocalData *_GetThreadLocalData(void);

#define errno (_GetThreadLocalData()->errno)

#endif
