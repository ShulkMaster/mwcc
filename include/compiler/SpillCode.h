#ifndef COMPILER_SPILLCODE_H
#define COMPILER_SPILLCODE_H

#include "compiler/common.h"
#include "version.h"

#ifdef __cplusplus
extern "C" {
#endif

extern short spill_address_register;
#if VERSION >= VERSION_GC_1_3
extern short spill_fpr_address_register;
extern int last_unused_vreg_before_spilling;
extern void estimatespillcosts(void);
extern void assign_spill_locations(void);
extern void spillcall(PCodeBlock *block, PCodeInstruction *instr);
extern void spillcopy(PCodeBlock *block, PCodeInstruction *instr);
extern void spillinstruction(PCodeBlock *block, PCodeInstruction *instr);
#else
extern void SpillCode_RewriteSpilledRegisterMove(void *unused, PCodeInstruction *pc);
extern void SpillCode_EmitOperandSpills(PCodeBlock *unused, PCodeInstruction *op);
extern void SpillCode_ReplaceInstructionWithFPRSpillCode(PCodeBlock *block, PCodeInstruction *instruction);
extern void SpillCode_RewriteSpilledVR(PCodeBlock *block, PCodeInstruction *instruction);
extern void SpillCode_RewriteSpilledFPRs(PCodeBlock *unused, PCodeInstruction *instruction);
extern void SpillCode_InsertGPRSpillCode(PCodeBlock *block, PCodeInstruction *instruction);
extern void SpillCode_ComputeSpillCosts(int reg_class);
#endif

#ifdef __cplusplus
}
#endif

#endif
