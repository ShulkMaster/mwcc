#ifndef COMPILER_INTERFERENCEGRAPH_H
#define COMPILER_INTERFERENCEGRAPH_H

#include <stddef.h>
#include "compiler/common.h"
#include "version.h"

#ifdef __cplusplus
extern "C" {
#endif

#if VERSION >= VERSION_GC_1_3
extern void InterferenceGraph_SpillRegisters(void);
extern void SpillCode_BuildInterference(Object *function);
extern void SpillCode_MarkLastUses(void);
extern void SpillCode_MaterializeGraph(void);
extern void SpillCode_CoalesceCopies(void);
extern void SpillCode_ConstructInterference(void);
extern void SpillCode_FindRematerializations(void);
#else
extern void InterferenceGraph_SpillRegisters(int reg_class, int register_count);
extern void SpillCode_BuildInterference(Object *function, int reg_class, int register_count);
extern void SpillCode_MarkLastUses(SInt32 coloring_class, UInt32 count);
extern void SpillCode_MaterializeGraph(UInt32 registerCount);
extern void SpillCode_CoalesceCopies(SInt32 regclass, UInt32 numRegs);
extern void SpillCode_ConstructInterference(SInt32 registerClass, UInt32 registerCount);
#endif
extern short gFPRCoalesceFirst;
extern short gGPRCoalesceFirst;
extern struct PCodeBlock *gPCodeBlocks;
extern short gVRCoalesceFirst;

#ifdef __cplusplus
}
#endif

#endif
