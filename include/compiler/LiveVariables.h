#ifndef COMPILER_LIVEVARIABLES_H
#define COMPILER_LIVEVARIABLES_H

#include "compiler/common.h"
#include "version.h"
#if VERSION >= VERSION_GC_1_3
#include "compiler/Coloring.h"
#endif

#ifdef __cplusplus
extern "C" {
#endif

#pragma options align = mac68k
struct PCodeLiveness {
    UInt32 *use;
    UInt32 *def;
    UInt32 *livein;
    UInt32 *liveout;
};
#pragma options align = reset
extern struct PCodeLiveness *gPCodeBlockLiveness;
#if VERSION >= VERSION_GC_1_3
extern void SpillCode_InitializeLiveness(Object *func);
extern void SpillCode_SolveLiveness(void);
extern void SpillCode_BuildLocalLiveness(void);
extern SInt32 SpillCode_IsDeadInstruction(PCodeInstruction *instruction, enum RegisterClass regClass, UInt32 *live);
#else
extern void SpillCode_InitializeLiveness(Object *func, SInt32 coloring_class, UInt32 nbits);
extern void SpillCode_SolveLiveness(UInt32 nbits);
extern void SpillCode_BuildLocalLiveness(int coloring_class);
extern SInt32 SpillCode_IsDeadInstruction(PCodeInstruction *instruction, SInt16 regClass, UInt32 *live);
#endif

#ifdef __cplusplus
}
#endif

#endif
