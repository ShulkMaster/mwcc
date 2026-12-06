#define CERROR_FILE "SpillCode.c"
#include "version.h"
#include "compiler/common.h"
#include "compiler/LiveVariables.h"
#include "compiler/enode.h"
#include "compiler/objects.h"
#include "compiler/scopes.h"
#include "compiler/types.h"
#include "compiler/BE_elf.h"
#include "compiler/BitVectors.h"
#include "compiler/CExpr2.h"
#include "compiler/CMachine.h"
#include "compiler/CRTTI.h"
#include "compiler/CodeGen.h"
#include "compiler/Coloring.h"
#include "compiler/InterferenceGraph.h"
#include "compiler/LoopDetection.h"
#include "compiler/PCode.h"
#include "compiler/PCodeUtilities.h"
#include "compiler/Peephole.h"
#include "compiler/Registers.h"

#if VERSION >= VERSION_GC_2_7
#define IS_SCALAR_FLOAT(ty)                                                                                            \
    ((ty)->type == TYPEFLOAT && !((ty)->type == TYPEFLOAT && TYPE_INTEGRAL(ty)->integral == IT_19))
#define BUILD_LOCAL_LIVENESS(regClass) SpillCode_BuildLocalLiveness()
#define SOLVE_LIVENESS(nbits) SpillCode_SolveLiveness()
#else
#define IS_SCALAR_FLOAT(ty) ((ty)->type == TYPEFLOAT)
#define BUILD_LOCAL_LIVENESS(regClass) SpillCode_BuildLocalLiveness(regClass)
#define SOLVE_LIVENESS(nbits) SpillCode_SolveLiveness(nbits)
#endif

struct PCodeLiveness *gPCodeBlockLiveness;

#if VERSION < VERSION_GC_2_7
void SpillCode_BuildLocalLiveness(int reg_class)
{
    PCodeBlock *block;

    for (block = gPCodeBlocks; block != NULL; block = block->next) {
        PCodeLiveness *liveness;
        PCodeInstruction *instruction;
        UInt32 *use;
        UInt32 *def;

        liveness = &gPCodeBlockLiveness[block->index];
        use = liveness->use;
        def = liveness->def;
        for (instruction = block->instructions; instruction != NULL; instruction = instruction->next) {
            PCodeOperand *operand;
            int count;

            operand = instruction->operandData.operands;
            count = instruction->operand_count;
            while (count--) {
                if (operand->kind == reg_class && ((signed char)operand->flags & PCodeOperand_Use) != 0) {
                    int reg = operand->value.reg;
                    if ((def[reg >> 5] & (1U << reg)) == 0) {
                        use[reg >> 5] |= 1U << reg;
                    }
                }
                operand++;
            }
            operand = instruction->operandData.operands;
            count = instruction->operand_count;
            while (count--) {
                if (operand->kind == reg_class && ((signed char)operand->flags & PCodeOperand_Definition) != 0) {
                    int reg = operand->value.reg;
                    if ((use[reg >> 5] & (1U << reg)) == 0) {
                        def[reg >> 5] |= 1U << reg;
                    }
                }
                operand++;
            }
        }
    }
}
#endif

#if VERSION >= VERSION_GC_2_7
void SpillCode_SolveLiveness(void)
#else
void SpillCode_SolveLiveness(UInt32 nbits)
#endif
{
    PCodeBlockLink *successor;
    PCodeLiveness *live;
    UInt32 *def;
    UInt32 *live_out;
    UInt32 *use;
    UInt32 *live_in;
    UInt32 value;
    int word;
    SInt32 changed;
    SInt32 nwords;
    SInt32 count;
    PCodeBlock *block;
#if VERSION >= VERSION_GC_2_7
    UInt32 nbits = used_virtual_registers[coloring_class];
#endif

    nwords = (nbits + 31) >> 5;
    do {
        changed = 0;
        count = gPCodeBlockCount;
        while (count) {
            count--;
            if ((block = gPCodeBlockOrder[count]) == NULL)
                continue;
            live = &gPCodeBlockLiveness[block->index];
            if ((successor = block->successors) != NULL) {
                live_out = live->liveout;
                bitvectorcopy(live_out, gPCodeBlockLiveness[successor->payload.block->index].livein, nbits);
                for (successor = successor->next; successor != NULL; successor = successor->next)
                    bitvectorunion(live_out, gPCodeBlockLiveness[successor->payload.block->index].livein, nbits);
            }
            live_out = live->liveout;
            live_in = live->livein;
            use = live->use;
            def = live->def;
            for (word = 0; word < nwords; word++) {
                value = (~*def & *live_out) | *use;
                if (value != *live_in) {
                    *live_in = value;
                    changed = 1;
                }
                live_in++;
                live_out++;
                use++;
                def++;
            }
        }
    } while (changed);
}

#if VERSION >= VERSION_GC_2_7
void SpillCode_InitializeLiveness(Object *func)
#else
void SpillCode_InitializeLiveness(Object *func, SInt32 coloring_class, UInt32 nbits)
#endif
{
    Type *returnType;
    int blockIndex;
    PCodeLiveness *liveness;
#if VERSION >= VERSION_GC_2_7
    UInt32 nbits;
    PCodeBlock *block;
    GlobalRegisterVariable *variable;
#endif

    returnType = TYPE_FUNC(func->type)->functype;

    SpillCode_BuildBlockOrder();
#if VERSION >= VERSION_GC_2_7
    nbits = used_virtual_registers[coloring_class];
#endif
    gPCodeBlockLiveness = oalloc(gPCodeBlockCount * sizeof(PCodeLiveness));
    liveness = gPCodeBlockLiveness;

    for (blockIndex = 0; blockIndex < gPCodeBlockCount; blockIndex++) {
        bitvectorinitialize(liveness->use = oalloc(((nbits + 31) >> 5) << 2), nbits, 0);
        bitvectorinitialize(liveness->def = oalloc(((nbits + 31) >> 5) << 2), nbits, 0);
        bitvectorinitialize(liveness->livein = oalloc(((nbits + 31) >> 5) << 2), nbits, 0);
        bitvectorinitialize(liveness->liveout = oalloc(((nbits + 31) >> 5) << 2), nbits, 0);
        liveness++;
    }

    BUILD_LOCAL_LIVENESS(coloring_class);
#if VERSION >= VERSION_GC_2_7
    blockIndex = gPCodeBlockCount;
    do {
        block = gPCodeBlockOrder[--blockIndex];
    } while (block == NULL);
    for (variable = gGlobalRegisterVariables; variable != NULL; variable = variable->next) {
        if (coloring_class == variable->rclass && variable->object != NULL)
            gPCodeBlockLiveness[block->index].use[variable->reg >> 5] |= 1U << (variable->reg & 31);
    }
#endif

    if (coloring_class == RegClass_GPR &&
        (returnType->type == TYPEINT || returnType->type == TYPEENUM || returnType->type == TYPEPOINTER ||
         (returnType->type == TYPEMEMBERPOINTER && returnType->size == 4))) {
        gPCodeBlockLiveness[gReturnBlock->index].use[0] |= 8;
        if ((returnType->type == TYPEINT || returnType->type == TYPEENUM) && returnType->size == 8) {
            gPCodeBlockLiveness[gCurrentBlock->index].use[0] |= 0x10;
        }
    } else if (coloring_class == RegClass_GPR && (returnType->type == TYPESTRUCT || returnType->type == TYPECLASS) &&
               !Type_RequiresMemoryReturn(returnType)) {
        gPCodeBlockLiveness[gReturnBlock->index].use[0] |= 8;
        if (returnType->size > 4) {
            gPCodeBlockLiveness[gCurrentBlock->index].use[0] |= 0x10;
        }
    } else if (coloring_class == RegClass_GPR && copts.operandsDebug && IS_SCALAR_FLOAT(returnType)) {
        gPCodeBlockLiveness[gReturnBlock->index].use[0] |= 8;
        if (returnType->size == 8) {
            gPCodeBlockLiveness[gCurrentBlock->index].use[0] |= 0x10;
        }
    } else if (coloring_class == RegClass_FPR && IS_SCALAR_FLOAT(returnType)) {
        gPCodeBlockLiveness[gReturnBlock->index].use[0] |= 2;
#if VERSION >= VERSION_GC_2_7
    } else if (coloring_class == RegClass_FPR && returnType->type == TYPEFLOAT &&
               TYPE_INTEGRAL(returnType)->integral == IT_19) {
        gPCodeBlockLiveness[gReturnBlock->index].use[0] |= 2;
#endif
    } else if (coloring_class == RegClass_VR && returnType->type == TYPESTRUCT) {
        SInt32 structKind = TYPE_STRUCT(returnType)->stype;
        if (structKind >= 4 && structKind <= 0xe) {
            gPCodeBlockLiveness[gReturnBlock->index].use[0] |= 4;
        }
    }

    SOLVE_LIVENESS(nbits);
}

SInt32 SpillCode_IsDeadInstruction(PCodeInstruction *instruction, SInt16 regClass, UInt32 *live)
{
    PCodeOperand *operand;
    SInt32 remaining;

    if (instruction->flags & 0x20434)
        return 0;
    if (instruction->block->flags & 3)
        return 0;

    remaining = instruction->operand_count;
    operand = instruction->operandData.operands;
    if (remaining--) {
        SInt32 operandClass = regClass;
        do {
            if (operand->kind == PCOp_GPR && (operand->flags & 2)) {
                if (operandClass != 0 || (live[operand->value.reg >> 5] & (1 << operand->value.reg)) != 0)
                    return 0;
            } else if (operand->kind == PCOp_FPR && (operand->flags & 2)) {
                if (operandClass != 1 || (live[operand->value.reg >> 5] & (1 << operand->value.reg)) != 0)
                    return 0;
            } else if (operand->kind == PCOp_VR && (operand->flags & 2)) {
                if (operandClass != 9 || (live[operand->value.reg >> 5] & (1 << operand->value.reg)) != 0)
                    return 0;
            } else if (operand->kind == PCOp_SPR && (operand->flags & 2)) {
                return 0;
            } else if (operand->kind == PCOp_CRFIELD && (operand->flags & 2)) {
                return 0;
            }
            operand++;
        } while (remaining--);
    }

    if (copts.deleteDeadInstructions <= 0)
        return 0;
    return 1;
}
