#ifndef COMPILER_CONSTANTPROPAGATION_H
#define COMPILER_CONSTANTPROPAGATION_H

#include <stddef.h>
#include "compiler/common.h"
#include "version.h"

#ifdef __cplusplus
extern "C" {
#endif

#pragma options align = mac68k
struct CBlockData {
    UInt32 *generatedLoads;
    UInt32 *killedLoads;
    UInt32 unusedStorage[2];
};
#pragma options align = reset
extern void ConstantPropagation_PropagateConstantsInBlock(struct PCodeBlock *block);
extern struct PCodeInstruction *find_dlocal_addi(PCodeOperand *operand, SInt16 *size_out, SInt16 displacement);
extern void ConstantPropagation_FindUniqueDefinitions(struct PCodeBlock *state);
extern int gConstantPropagationChanged;
#if VERSION >= VERSION_GC_1_3
extern struct PCodeInstruction **float_register_definitions;
extern void COpt_LoadDeletion(Object *function);
#else
extern void COpt_LoadDeletion(void);
#endif
extern int gLoadDeletionChanged;
extern struct CBlockData *data_00587c98;
extern void COpt_ConstantPropagation(void);

#ifdef __cplusplus
}
#endif

#endif
