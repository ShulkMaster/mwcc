#ifndef COMPILER_ALIAS_H
#define COMPILER_ALIAS_H

#include "compiler/common.h"
#include "version.h"

#ifdef __cplusplus
extern "C" {
#endif

#if VERSION >= VERSION_GC_1_3
extern Boolean may_alias(PCodeInstruction *a, PCodeInstruction *b);
extern void gather_alias_info(void);
#endif
#if VERSION >= VERSION_GC_2_7
extern void initialize_aliases(void);
#endif

#ifdef __cplusplus
}
#endif

#endif
