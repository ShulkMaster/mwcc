#define CERROR_FILE "InterferenceGraph.c"
#include "version.h"
#include "compiler/common.h"
#include "compiler/InterferenceGraph.h"
#include "compiler/enode.h"
#include "compiler/objects.h"
#include "compiler/scopes.h"
#include "compiler/types.h"
#include "compiler/BitVectors.h"
#include "compiler/CExpr2.h"
#include "compiler/CMachine.h"
#include "compiler/CParser.h"
#include "compiler/CRTTI.h"
#include "compiler/CodeGen.h"
#include "compiler/CodeMotion.h"
#include "compiler/Coloring.h"
#include "compiler/CompilerTools.h"
#include "compiler/ConstantPropagation.h"
#include "compiler/InstrSelection.h"
#include "compiler/LiveVariables.h"
#include "compiler/PCode.h"
#include "compiler/PCodeListing.h"
#include "compiler/PCodeUtilities.h"
#include "compiler/Peephole.h"
#include "compiler/RegisterInfo.h"
#include "compiler/Registers.h"
#include "compiler/SpillCode.h"
#include "compiler/StackFrameEABI.h"

struct PCodeBlock *gPCodeBlocks;
short gGPRCoalesceFirst;
short gFPRCoalesceFirst;
short gVRCoalesceFirst;

static UInt32 *gInterferenceBits;
static short *gCoalescedRegisters;

static void SC_Interfere(UInt32 a, UInt32 b);

static const char *SpillCode_RegisterFormat(int reg_class)
{
    if (reg_class == 0) {
        return " r%ld";
    }
    if (reg_class == 1) {
        return " f%ld";
    }
    return " vr%ld";
}

static void SpillCode_ClearLive(UInt32 *live, short reg)
{
    live[reg >> 5] &= ~(1U << (reg & 31));
}

static int SpillCode_IsLive(UInt32 *live, short reg)
{
    return (live[reg >> 5] & (1U << (reg & 31))) != 0;
}

static void SpillCode_SetLive(UInt32 *live, short reg)
{
    live[reg >> 5] |= 1U << (reg & 31);
}

static int SpillCode_WordCount(int register_count)
{
    return (register_count + 31) >> 5;
}

static void SpillCode_CopyBits(UInt32 *destination, const UInt32 *source, int bit_count)
{
    int word;

    for (word = 0; word < SpillCode_WordCount(bit_count); word++) {
        destination[word] = source[word];
    }
}

static void SpillCode_OrBits(UInt32 *destination, const UInt32 *source, int bit_count)
{
    int word;

    for (word = 0; word < SpillCode_WordCount(bit_count); word++) {
        destination[word] |= source[word];
    }
}

static unsigned int *SpillCode_AllocateEmptyBits(int register_count)
{
    unsigned int *bits;
    int word;

    bits = (void *)oalloc(SpillCode_WordCount(register_count) * sizeof(*bits));
    for (word = 0; word < SpillCode_WordCount(register_count); word++) {
        bits[word] = 0;
    }
    return bits;
}

static void SpillCode_AddBlockUse(PCodeBlock *block, short reg)
{
    if (block != NULL) {
        SpillCode_SetLive(gPCodeBlockLiveness[block->index].use, reg);
    }
}

static int SpillCode_IsDirectGPRScalar(const Type *type)
{
    return type->type == TYPEINT || type->type == TYPEENUM || type->type == TYPEPOINTER ||
           (type->type == TYPEMEMBERPOINTER && type->size == 4);
}

static void SpillCode_SeedGPRReturn(Type *type)
{
    if (SpillCode_IsDirectGPRScalar(type)) {
        SpillCode_AddBlockUse(gReturnBlock, 3);
        if ((type->type == TYPEINT || type->type == TYPEENUM) && type->size == 8) {
            SpillCode_AddBlockUse(gCurrentBlock, 4);
        }
    } else if ((type->type == TYPESTRUCT || type->type == TYPECLASS) && !Type_RequiresMemoryReturn(type)) {
        SpillCode_AddBlockUse(gReturnBlock, 3);
        if (type->size > 4) {
            SpillCode_AddBlockUse(gCurrentBlock, 4);
        }
    } else if (copts.operandsDebug && type->type == TYPEFLOAT) {
        SpillCode_AddBlockUse(gReturnBlock, 3);
        if (type->size == 8) {
            SpillCode_AddBlockUse(gCurrentBlock, 4);
        }
    }
}

static void SpillCode_SeedReturnRegisters(Type *type, int reg_class)
{
    if (reg_class == 0) {
        SpillCode_SeedGPRReturn(type);
    } else if (reg_class == 1 && type->type == TYPEFLOAT) {
        SpillCode_AddBlockUse(gReturnBlock, 1);
    } else if (reg_class == 9 && type->type == TYPESTRUCT && TYPE_STRUCT(type)->stype >= 4 &&
               TYPE_STRUCT(type)->stype <= 14) {
        SpillCode_AddBlockUse(gReturnBlock, 2);
    }
}

static int SpillCode_DefinitionBlocksRemoval(PCodeOperand *operand, int reg_class, UInt32 *live)
{
    if ((operand->flags & PCodeOperand_Definition) == 0) {
        return 0;
    }
    if (operand->kind == PCOp_GPR) {
        return reg_class != 0 || SpillCode_IsLive(live, operand->value.reg);
    }
    if (operand->kind == PCOp_FPR) {
        return reg_class != 1 || SpillCode_IsLive(live, operand->value.reg);
    }
    if (operand->kind == PCOp_VR) {
        return reg_class != 9 || SpillCode_IsLive(live, operand->value.reg);
    }
    return operand->kind == PCOp_SPR || operand->kind == PCOp_CRFIELD;
}

static unsigned int SpillCode_MatrixIndex(int first, int second)
{
    unsigned int index;
    int larger;
    int smaller;

    if (first == second) {
        return (unsigned int)((first * first) / 2);
    }
    if (first > second) {
        larger = first;
        smaller = second;
    } else {
        larger = second;
        smaller = first;
    }
    index = (unsigned int)((larger * larger) / 2 + smaller);
    return index;
}

static int SpillCode_Interferes(int first, int second)
{
    unsigned int index;

    if (first == second) {
        return 0;
    }
    index = SpillCode_MatrixIndex(first, second);
    return (gInterferenceBits[index >> 5] & (1U << (index & 31))) != 0;
}

static void SpillCode_SetMatrixBit(int first, int second)
{
    unsigned int index;

    index = SpillCode_MatrixIndex(first, second);
    gInterferenceBits[index >> 5] |= 1U << (index & 31);
}

static void SpillCode_SetInterference(int first, int second)
{
    if (first != second) {
        SpillCode_SetMatrixBit(first, second);
    }
}

static void SpillCode_ClearWords(unsigned int *bits, int bit_count)
{
    int word;
    int word_count;

    word_count = SpillCode_WordCount(bit_count);
    for (word = 0; word < word_count; word++) {
        bits[word] = 0;
    }
}

static void SpillCode_PrecolorPhysicalRegisters(void)
{
    int first;
    int second;

    for (first = 0; first < 32; first++) {
        for (second = 0; second < 32; second++) {
            SpillCode_SetInterference(first, second);
        }
    }
}

static int SpillCode_CopySourceExcluded(PCodeInstruction *instruction, int reg)
{
    return (instruction->flags & fIsMove) != 0 &&
           instruction->operandData.operands[1].value.reg == reg;
}

static void SpillCode_AddDefinitionEdges(PCodeInstruction *instruction, int reg_class, UInt32 *live, int register_count)
{
    int index;

    for (index = 0; index < instruction->operand_count; index++) {
        PCodeOperand *operand;
        int other;

        operand = &instruction->operandData.operands[index];
        if (operand->kind != reg_class || (operand->flags & PCodeOperand_Definition) == 0) {
            continue;
        }

        SpillCode_ClearLive(live, operand->value.reg);
        for (other = 0; other < register_count; other++) {
            if (SpillCode_IsLive(live, (short)other) && !SpillCode_CopySourceExcluded(instruction, other)) {
                SpillCode_SetInterference(operand->value.reg, other);
            }
        }
    }
}

static void SpillCode_AddUses(PCodeInstruction *instruction, int reg_class, UInt32 *live)
{
    int index;

    for (index = 0; index < instruction->operand_count; index++) {
        PCodeOperand *operand;

        operand = &instruction->operandData.operands[index];
        if (operand->kind == reg_class && (operand->flags & PCodeOperand_Use) != 0) {
            if (!SpillCode_IsLive(live, operand->value.reg)) {
                operand->flags |= PCodeOperand_LastUse;
            }
            SpillCode_SetLive(live, operand->value.reg);
        }
    }
}

static void SpillCode_MarkConstrainedRegister(short reg)
{
    if (reg >= 32) {
        SpillCode_SetMatrixBit(reg, reg);
    }
}

static void SpillCode_AddGPRConstraints(PCodeInstruction *instruction)
{
    if ((instruction->flags & (fIsRead | fIsWrite)) != 0) {
        SpillCode_MarkConstrainedRegister(instruction->operandData.operands[1].value.reg);
        if ((instruction->flags & fUpdatesPtr) != 0) {
            SpillCode_SetInterference(instruction->operandData.operands[0].value.reg,
                                      instruction->operandData.operands[1].value.reg);
        }
    } else if (instruction->opcode == PC_ADDI || instruction->opcode == PC_ADDIS) {
        SpillCode_MarkConstrainedRegister(instruction->operandData.operands[1].value.reg);
    } else if (instruction->opcode >= 0x37 && instruction->opcode <= 0x3b) {
        SpillCode_MarkConstrainedRegister(instruction->operandData.operands[0].value.reg);
    }

    if ((instruction->flags & fIsCall) != 0) {
        int index;

        for (index = 50; index < instruction->operand_count; index++) {
            int physical;
            short reg;

            reg = instruction->operandData.operands[index].value.reg;
            SpillCode_MarkConstrainedRegister(reg);
            for (physical = 3; physical <= 12; physical++) {
                SpillCode_SetInterference(reg, physical);
            }
        }
    }
}

static void SpillCode_CollectSuccessorLiveIn(PCodeBlock *block, UInt32 *live_out, int register_count)
{
    PCodeBlockLink *successor;

    successor = block->successors;
    if (successor == NULL) {
        return;
    }
    SpillCode_CopyBits(live_out, gPCodeBlockLiveness[successor->payload.block->index].livein, register_count);
    for (successor = successor->next; successor != NULL; successor = successor->next) {
        SpillCode_OrBits(live_out, gPCodeBlockLiveness[successor->payload.block->index].livein, register_count);
    }
}

static int SpillCode_UpdateLiveIn(PCodeBlockLiveness *liveness, int register_count)
{
    int changed;
    int word;

    changed = 0;
    for (word = 0; word < SpillCode_WordCount(register_count); word++) {
        unsigned int live_in;

        live_in = (~liveness->def[word] & liveness->live_out[word]) | liveness->use[word];
        if (live_in != liveness->live_in[word]) {
            liveness->live_in[word] = live_in;
            changed = 1;
        }
    }
    return changed;
}

static short SpillCode_CoalesceRoot(short reg)
{
    short parent;

    do {
        parent = gCoalescedRegisters[reg];
        if (parent == reg) {
            return reg;
        }
        reg = parent;
    } while (1);
}

static short SpillCode_CopyOpcode(int reg_class)
{
    if (reg_class == 0) {
        return 0x8b;
    }
    if (reg_class == 1) {
        return 0x9e;
    }
    return 0x18e;
}

static int SpillCode_CoalesceEligible(int reg_class, short reg)
{
    if (reg_class == 0) {
        return reg >= gGPRCoalesceFirst && reg <= gGPRCoalesceLast;
    }
    if (reg_class == 1) {
        return reg >= gFPRCoalesceFirst && reg <= gFPRCoalesceLast;
    }
    return reg >= gVRCoalesceFirst && reg <= gVRCoalesceLast;
}

static int SpillCode_CanCoalesce(int reg_class, short first, short second)
{
    if (SpillCode_Interferes(first, second)) {
        return 0;
    }
    if (first < 32 || second < 32) {
        return 1;
    }
    return SpillCode_CoalesceEligible(reg_class, first) && SpillCode_CoalesceEligible(reg_class, second);
}

static void SpillCode_MergeCoalesceRoots(short first, short second, int register_count)
{
    short root;
    short child;
    int reg;

    root = first < second ? first : second;
    child = first < second ? second : first;
    gCoalescedRegisters[child] = root;
    for (reg = 0; reg < register_count; reg++) {
        if (SpillCode_Interferes(child, reg)) {
            SpillCode_SetInterference(root, reg);
        }
    }
}

static void SpillCode_AddOperandCosts(PCodeInstruction *instruction, int reg_class, int block_weight,
                                      unsigned char flag, int multiplier)
{
    int index;

    for (index = 0; index < instruction->operand_count; index++) {
        PCodeOperand *operand;

        operand = &instruction->operandData.operands[index];
        if (operand->kind == reg_class && (operand->flags & flag) != 0) {
            gInterferenceGraph[operand->value.reg]->spill_cost += block_weight * multiplier;
        }
    }
}

static int test_interference(UInt32 a, UInt32 b)
{
    if (a < b) {
        UInt32 idx = (b * b >> 1) + a;
        return (gInterferenceBits[idx >> 5] & (1 << idx)) != 0;
    } else if (a > b) {
        UInt32 idx = (a * a >> 1) + b;
        return (gInterferenceBits[idx >> 5] & (1 << idx)) != 0;
    }
    return 0;
}

static int Coalesce_Interferes(UInt32 r1, UInt32 r2)
{
    UInt32 bit;

    if (r1 < r2) {
        bit = (r2 * r2 >> 1) + r1;
        return (gInterferenceBits[bit >> 5] & (1 << bit)) != 0;
    }
    if (r1 > r2) {
        bit = (r1 * r1 >> 1) + r2;
        return (gInterferenceBits[bit >> 5] & (1 << bit)) != 0;
    }
    return 0;
}

static void Coalesce_AddInterference(UInt32 r1, UInt32 r2)
{
    UInt32 bit;

    if (r1 < r2) {
        bit = (r2 * r2 >> 1) + r1;
        gInterferenceBits[bit >> 5] |= 1 << bit;
    } else if (r1 > r2) {
        bit = (r1 * r1 >> 1) + r2;
        gInterferenceBits[bit >> 5] |= 1 << bit;
    }
}

static SInt16 Coalesce_Find(SInt16 r)
{
    while (gCoalescedRegisters[r] != r)
        r = gCoalescedRegisters[r];
    return r;
}

static void Coalesce_FindNext(PCodeOperand *sig)
{
    SInt16 r;

    r = sig->value.reg;
    if (gCoalescedRegisters[r] != r) {
        while (gCoalescedRegisters[r] != r)
            r = gCoalescedRegisters[r];
        sig->value.reg = r;
    }
}

static int Coalesce_InRange(SInt16 r, SInt32 regclass)
{
    if (regclass == 0)
        return r >= gGPRCoalesceFirst && r <= gGPRCoalesceLast;
    if (regclass == 1)
        return r >= gFPRCoalesceFirst && r <= gFPRCoalesceLast;
    return r >= gVRCoalesceFirst && r <= gVRCoalesceLast;
}

#define SC_Clear(n, bits) ((bits)[(SInt16)(n) >> 5] &= ~(1 << ((UInt32)(SInt16)(n) & 31)))
#define SC_Test(n, bits) ((bits)[(SInt16)(n) >> 5] & (1 << ((UInt32)(SInt16)(n) & 31)))
static void SC_Add(SInt16 n, UInt32 *bits)
{
    int v = n;
    bits[v >> 5] |= 1 << ((UInt32)v & 31);
}

static void SC_Interfere(UInt32 a, UInt32 b)
{
    if (a < b)
        bitvectorsetbit(((b * b) / 2) + a, gInterferenceBits);
    else if (a > b)
        bitvectorsetbit(((a * a) / 2) + b, gInterferenceBits);
}

void InterferenceGraph_SpillRegisters(int reg_class, int register_count)
{
    PCodeOperand *destination;
    InterferenceNode *node;
    PCodeInstruction *instruction;
    const PCodeOperand *source_operand;
    PCodeOperand *operand;
    int needs_spill;
    Type *type;
    int operand_count;
    Object *object;
    int operand_index;
    int original_count;
    unsigned int register_index;
    PCodeBlock *block;
    PCodeInstruction *next_instruction;

    spill_address_register = 0;
    for (register_index = 32; register_index < register_count; register_index++) {
        node = gInterferenceGraph[register_index];
        if ((node->flags & 4) == 0 && (node->flags & 1) != 0) {
            if (node->object == NULL) {
                if (reg_class == 0) {
                    type = (Type *)&stunsignedlong;
                } else if (reg_class == 1) {
                    type = (Type *)&stdouble;
                } else {
                    type = TYPE(&stvectorunsignedchar);
                }
                object = (Object *)lalloc(sizeof(Object));
                memclrw(object, sizeof(Object));
                object->otype = OT_OBJECT;
                object->access = ACCESSPUBLIC;
                object->datatype = DLOCAL;
                object->type = type;
                object->name = CParser_GetUniqueName();
                object->u.var.info = CPrep_AllocateVarInfo();
                object->u.var.uid = 0;
                node->object = object;
            }
            if (node->object->datatype == DLOCAL && Registers_GetInfo(node->object)->in_param_area == 0) {
                StackFrameEABI_AllocateObjectSlot(node->object);
            }
            Registers_GetInfo(node->object)->reg = 0;
        }
    }
    block = gPCodeBlocks;
    while (block != NULL) {
        instruction = block->instructions;
        while (instruction != NULL) {
            needs_spill = 0;
            next_instruction = instruction->next;
            operand = instruction->operandData.operands;
            operand_count = instruction->operand_count;
            while (operand_count--) {
                if (operand->kind == reg_class) {
                    node = gInterferenceGraph[operand->value.reg];
                    if ((node->flags & 1) != 0)
                        needs_spill = 1;
                }
                operand++;
            }
            if (needs_spill != 0) {
                if (reg_class == 9 && spill_address_register == 0) {
                    spill_address_register = gUsedVirtualRegistersGPR;
                    gUsedVirtualRegistersGPR += 1;
                }
                if (instruction->opcode == PC_MR) {
                    SpillCode_RewriteSpilledRegisterMove(block, instruction);
                } else if (instruction->opcode == PC_FMR) {
                    SpillCode_ReplaceInstructionWithFPRSpillCode(block, instruction);
                } else if (instruction->opcode == PC_VMR) {
                    SpillCode_EmitOperandSpills(block, instruction);
                } else if ((instruction->flags & fIsCall) != 0) {
                    original_count = instruction->operand_count;
                    operand_index = 50;
                    destination = &instruction->operandData.operands[operand_index];
                    source_operand = destination;
                    while (operand_index < original_count) {
                        if (source_operand->kind == PCOp_GPR &&
                            (gInterferenceGraph[source_operand->value.reg]->flags & 1) != 0) {
                            instruction->operand_count -= 1;
                        } else {
                            *destination = *source_operand;
                            destination++;
                        }
                        operand_index++;
                        source_operand = source_operand + 1;
                    }
                } else if (reg_class == 0) {
                    SpillCode_InsertGPRSpillCode(block, instruction);
                } else if (reg_class == 1) {
                    SpillCode_RewriteSpilledFPRs(block, instruction);
                } else if (reg_class == 9) {
                    SpillCode_RewriteSpilledVR(block, instruction);
                }
            }
            instruction = next_instruction;
        }
        block = block->next;
    }
}

static short coalesced_path(short id)
{
    while (id != gCoalescedRegisters[id])
        id = gCoalescedRegisters[id];
    return id;
}

#if VERSION >= VERSION_GC_1_3
void SpillCode_ConstructInterference(void)
{
    PCodeBlock *block;
    PCodeInstruction *instruction;
    PCodeArg *operand;
    UInt32 *bits;
    UInt32 i;
    UInt32 j;
    short reg;
    UInt32 registerCount = used_virtual_registers[coloring_class];

    gInterferenceBits = oalloc(4 * ((((registerCount * registerCount) / 2) + 31) >> 5));
    bitvectorinitialize(gInterferenceBits, (registerCount * registerCount) / 2, 0);

    for (i = 0; i < 32; i++)
        for (j = 0; j < 32; j++)
            if (i != j)
                SC_Interfere(i, j);

    bits = oalloc(4 * ((registerCount + 31) >> 5));
    for (block = gPCodeBlocks; block; block = block->next) {
        bitvectorcopy(bits, gPCodeBlockLiveness[block->index].liveout, registerCount);
        for (instruction = block->reverse_instructions; instruction; instruction = instruction->previous) {
            for (operand = instruction->operandData.args, i = instruction->operand_count; i--; operand++) {
                if (PC_OP_IS_WRITE_ANY_REGISTER(operand, coloring_class)) {
                    bitvectorclearbit(reg = operand->data.reg.reg, bits);
                    for (j = 0; j < registerCount; j++) {
                        if (bitvectorgetbit(j, bits)) {
                            if ((instruction->flags & fIsMove) &&
                                PC_OP_IS_ANY_REGISTER(&instruction->operandData.args[0], coloring_class) &&
                                instruction->operandData.args[1].data.reg.reg == j)
                                continue;
                            SC_Interfere(reg, j);
                        }
                    }
                }
            }

            for (operand = instruction->operandData.args, i = instruction->operand_count; i--; operand++) {
                if (PC_OP_IS_READ_ANY_REGISTER(operand, coloring_class)) {
                    if (bitvectorgetbit(reg = operand->data.reg.reg, bits) == 0)
                        PC_OP_ADD_EFFECT(operand, PCodeOperand_LastUse);
                    bitvectorsetbit(reg, bits);
                }
            }

            if (coloring_class == RegClass_GPR) {
                if (PCODE_FLAG_SET_F(instruction) & (fIsRead | fIsWrite | fCallerSPRelative)) {
                    if (instruction->operandData.args[1].data.reg.reg >= n_real_registers[coloring_class])
                        SC_Interfere(0, instruction->operandData.args[1].data.reg.reg);
                    if (PCODE_FLAG_SET_F(instruction) & fUpdatesPtr)
                        SC_Interfere(instruction->operandData.args[0].data.reg.reg,
                                     instruction->operandData.args[1].data.reg.reg);
                } else {
                    switch (instruction->opcode) {
                        case PC_DCBF:
                        case PC_DCBST:
                        case PC_DCBT:
                        case PC_DCBTST:
                        case PC_DCBZ:
                        case PC_DCBI:
                        case PC_ICBI:
                        case PC_DCCCI:
                        case PC_ICBT:
                        case PC_ICCCI:
                        case PC_ICREAD:
                        case PC_DCBA:
                        case PC_DST:
                        case PC_DSTT:
                        case PC_DSTST:
                        case PC_DSTSTT:
                        case PC_DCBZ_L:
                            if (instruction->operandData.args[0].data.reg.reg >= n_real_registers[coloring_class])
                                SC_Interfere(0, instruction->operandData.args[0].data.reg.reg);
                            break;
                    }
                }
            }

            if (coloring_class == RegClass_GPR && (instruction->flags & fIsCall)) {
                i = branch_count_volatiles();
                operand = instruction->operandData.args;
                CError_ASSERT(219, instruction->operand_count != 0);

                while (operand->kind != PCOp_REGISTER || !(operand->data.reg.effect & PCodeOperand_Definition)) {
                    i++;
                    operand++;
                    CError_ASSERT(226, i <= instruction->operand_count);
                }

                for (operand = instruction->operandData.args + i; i < instruction->operand_count; i++, operand++) {
                    if (operand->kind == PCOp_REGISTER && operand->arg == RegClass_GPR) {
                        for (j = 0; j < n_scratch_registers[coloring_class]; j++)
                            SC_Interfere(operand->data.reg.reg, scratch_registers[coloring_class][j]);
                    }
                }
            }
        }
    }
}
#else
void SpillCode_ConstructInterference(SInt32 registerClass, UInt32 registerCount)
{
    UInt32 *bits;
    PCodeBlock *block;
    PCodeInstruction *instruction;
    PCodeOperand *operand;
    SInt16 reg;
    UInt32 i, j, k;
    gInterferenceBits = (UInt32 *)oalloc(((registerCount * registerCount / 2 + 0x1f) >> 5) << 2);
    bitvectorinitialize(gInterferenceBits, registerCount * registerCount / 2, 0);
    for (i = 0; i < 0x20; i++) {
        for (j = 0; j < 0x20; j++) {
            if (i != j)
                SC_Interfere(i, j);
        }
    }
    bits = (UInt32 *)oalloc(((registerCount + 0x1f) >> 5) << 2);
    for (block = gPCodeBlocks; block != NULL; block = block->next) {
        bitvectorcopy(bits, gPCodeBlockLiveness[block->index].liveout, registerCount);
        for (instruction = block->reverse_instructions; instruction != NULL; instruction = instruction->previous) {
            for (i = instruction->operand_count, operand = instruction->operandData.operands; i--; operand++) {
                if (operand->kind == registerClass && (operand->flags & 2)) {
                    SC_Clear(reg = operand->value.reg, bits);
                    for (j = 0; j < registerCount; j++) {
                        if (bits[j >> 5] & (1 << (j & 0x1f))) {
                            if (!(instruction->flags & fIsMove) ||
                                instruction->operandData.operands[1].value.reg != j) {
                                SC_Interfere(reg, j);
                            }
                        }
                    }
                }
            }
            for (j = instruction->operand_count, operand = instruction->operandData.operands; j--; operand++) {
                if (operand->kind == registerClass && (operand->flags & 1)) {
                    if (!SC_Test(reg = operand->value.reg, bits))
                        operand->flags |= 4;
                    SC_Add(reg, bits);
                }
            }
            if (registerClass == 0) {
                if (instruction->flags & (fIsRead | fIsWrite)) {
                    if (instruction->operandData.operands[1].value.reg >= 0x20)
                        SC_Interfere(0, instruction->operandData.operands[1].value.reg);
                    if (instruction->flags & 0x8000)
                        SC_Interfere(instruction->operandData.operands[0].value.reg,
                                     instruction->operandData.operands[1].value.reg);
                } else if (instruction->opcode == PC_ADDI || instruction->opcode == PC_ADDIS) {
                    if (instruction->operandData.operands[1].value.reg >= 0x20)
                        SC_Interfere(0, instruction->operandData.operands[1].value.reg);
                } else if (instruction->opcode >= 0x37 && instruction->opcode <= 0x3b) {
                    if (instruction->operandData.operands[0].value.reg >= 0x20)
                        SC_Interfere(0, instruction->operandData.operands[0].value.reg);
                }
            }
            if (registerClass == 0 && (instruction->flags & 0x20)) {
                PCodeOperand *extraOperand;
                for (k = 0x32, extraOperand = &instruction->operandData.operands[k]; k < instruction->operand_count;
                     k++, extraOperand++) {
                    SInt16 tailReg;
                    SC_Interfere(tailReg = extraOperand->value.reg, 0);
                    for (i = 3; i <= 0xc; i++)
                        SC_Interfere(tailReg, i);
                }
            }
        }
    }
}

#endif

#if VERSION >= VERSION_GC_1_3
void SpillCode_CoalesceCopies(void)
{
    PCodeArg *operand;
    UInt32 registerCount;
    PCodeBlock *block;
    PCodeInstruction *instr;
    UInt32 i;
    short path1;
    short path2;
    short node1;
    short node2;

    registerCount = used_virtual_registers[coloring_class];
    gCoalescedRegisters = oalloc(sizeof(SInt16) * registerCount);

    for (i = 0; i < registerCount; i++)
        gCoalescedRegisters[i] = i;

    for (block = gPCodeBlocks; block; block = block->next) {
        for (instr = block->instructions; instr; instr = instr->next) {
            if ((instr->flags & fIsMove) && !(instr->flags & fSideEffects)) {
                if (PCODE_FLAG_SET_F(instr) & fRecordBit) {
                    CError_FATAL(309);
                    continue;
                }

                if (instr->operand_count > 2) {
                    if (instr->operand_count != 3 || instr->operandData.args[2].kind != PCOp_PLACEHOLDEROPERAND) {
                        CError_FATAL(316);
                        continue;
                    }
                }

                if (PC_OP_IS_ANY_REGISTER(&instr->operandData.args[0], coloring_class)) {
                    path1 = coalesced_path(instr->operandData.args[0].data.reg.reg);
                    path2 = coalesced_path(instr->operandData.args[1].data.reg.reg);
                    if (path1 == path2) {
                        PCode_UnlinkInstruction(instr);
                        continue;
                    }

                    if (!Coalesce_Interferes(path1, path2)) {
                        if (path1 >= n_real_registers[coloring_class] && path2 >= n_real_registers[coloring_class]) {
                            if (path1 < first_fe_temporary_register[coloring_class])
                                continue;
                            if (path1 > last_temporary_register[coloring_class])
                                continue;
                            if (path2 < first_fe_temporary_register[coloring_class])
                                continue;
                            if (path2 > last_temporary_register[coloring_class])
                                continue;
                        }

                        node1 = (path2 < path1) ? path2 : path1;
                        node2 = (path2 > path1) ? path2 : path1;

                        if (coloring_class == RegClass_GPR && node2 == _CALLER_SP_)
                            continue;

                        gCoalescedRegisters[node2] = node1;
                        for (i = 0; i < registerCount; i++) {
                            if (Coalesce_Interferes(node2, i))
                                SC_Interfere(node1, i);
                        }

                        PCode_UnlinkInstruction(instr);
                    }
                }
            }
        }
    }

    for (block = gPCodeBlocks; block; block = block->next) {
        for (instr = block->instructions; instr; instr = instr->next) {
            operand = instr->operandData.args;
            i = instr->operand_count;
            while (i--) {
                if (PC_OP_IS_ANY_REGISTER(operand, coloring_class) &&
                    operand->data.reg.reg != gCoalescedRegisters[operand->data.reg.reg])
                    operand->data.reg.reg = coalesced_path(operand->data.reg.reg);
                operand++;
            }
        }
    }
}

#else
void SpillCode_CoalesceCopies(SInt32 regclass, UInt32 numRegs)
{
    SInt16 opcode;
    UInt32 i;
    PCodeBlock *block;
    PCodeInstruction *instr;
    SInt16 destinationReg, sourceReg;
    SInt16 lowerReg, upperReg;

    if (regclass == 0)
        opcode = 0x8b;
    else if (regclass == 1)
        opcode = 0x9e;
    else
        opcode = 0x18e;

    gCoalescedRegisters = oalloc(numRegs * sizeof(*gCoalescedRegisters));

    for (i = 0; i < numRegs; i++)
        gCoalescedRegisters[i] = (SInt16)i;

    for (block = gPCodeBlocks; block != NULL; block = block->next) {
        for (instr = block->instructions; instr != NULL; instr = instr->next) {
            if (instr->opcode != opcode || (instr->flags & fSideEffects) != 0)
                continue;
            destinationReg = Coalesce_Find(instr->operandData.operands[0].value.reg);
            sourceReg = Coalesce_Find(instr->operandData.operands[1].value.reg);
            if (destinationReg == sourceReg) {
                PCode_UnlinkInstruction(instr);
                continue;
            }
            if (Coalesce_Interferes(destinationReg, sourceReg))
                continue;
            if (destinationReg < 32 || sourceReg < 32 ||
                (Coalesce_InRange(destinationReg, regclass) && Coalesce_InRange(sourceReg, regclass))) {
                lowerReg = (sourceReg < destinationReg) ? sourceReg : destinationReg;
                upperReg = (sourceReg > destinationReg) ? sourceReg : destinationReg;
                gCoalescedRegisters[upperReg] = lowerReg;
                for (i = 0; i < numRegs; i++)
                    if (Coalesce_Interferes(upperReg, i))
                        Coalesce_AddInterference(lowerReg, i);
                PCode_UnlinkInstruction(instr);
            }
        }
    }

    for (block = gPCodeBlocks; block != NULL; block = block->next) {
        PCodeOperand *operand;

        for (instr = block->instructions; instr != NULL; instr = instr->next) {
            operand = instr->operandData.operands;
            i = instr->operand_count;
            while (i--) {
                if (operand->kind == regclass)
                    Coalesce_FindNext(operand);
                operand++;
            }
        }
    }
}

#endif

#if VERSION >= VERSION_GC_1_3
void SpillCode_MaterializeGraph(void)
#else
void SpillCode_MaterializeGraph(UInt32 registerCount)
#endif
{
    InterferenceNode *node;
#if VERSION >= VERSION_GC_1_3
    UInt32 registerCount;
#endif
    UInt32 i;
    UInt32 j;
    UInt32 counter;
    short *array;
    short *dest;
    short *src;

#if VERSION >= VERSION_GC_1_3
    registerCount = used_virtual_registers[coloring_class];
#endif
    gInterferenceGraph = oalloc(sizeof(InterferenceNode *) * registerCount);
    array = oalloc(sizeof(short) * registerCount);

    for (i = 0; i < registerCount; i++) {
        counter = 0;
        for (j = 0; j < registerCount; j++) {
            if (Coalesce_Interferes(i, j))
                array[counter++] = j;
        }

        node = gInterferenceGraph[i] = oalloc(sizeof(InterferenceNode) + sizeof(short) * (counter - 1));
#if VERSION >= VERSION_GC_1_3
        memclrw(node, sizeof(InterferenceNode) + sizeof(short) * (counter - 1));
#else
        node->next = NULL;
        node->object = NULL;
        node->spill_cost = 0;
#endif

        node->virtual_register = i;
        node->physical_register = -1;
#if VERSION < VERSION_GC_1_3
        node->flags = 0;
#endif
        node->degree = node->neighbor_count = counter;

        dest = node->neighbors;
        src = array;
        for (j = 0; j < counter; j++)
            *(dest++) = *(src++);

        if (i != gCoalescedRegisters[i]) {
            node->flags |= Interference_Coalesced;
            j = coalesced_path(i);
            gInterferenceGraph[j]->flags |= Interference_CoalesceTarget;
            node->physical_register = j;
        }
    }
}

#if VERSION >= VERSION_GC_1_3
void SpillCode_MarkLastUses(void)
#else
void SpillCode_MarkLastUses(SInt32 coloring_class, UInt32 count)
#endif
{
#if VERSION >= VERSION_GC_1_3
    UInt32 count;
#endif
    PCodeBlock *block;
    PCodeInstruction *instr;
    UInt32 *bits;
    SInt32 remaining;
    PCodeArg *operand;
    SInt16 reg;

#if VERSION >= VERSION_GC_1_3
    count = used_virtual_registers[coloring_class];
#endif
    bits = (UInt32 *)oalloc(((count + 31) >> 5) * sizeof(UInt32));
    for (block = gPCodeBlocks; block != NULL; block = block->next) {
        bitvectorcopy(bits, gPCodeBlockLiveness[block->index].liveout, count);
        for (instr = block->reverse_instructions; instr != NULL; instr = instr->previous) {
            if (SpillCode_IsDeadInstruction(instr, coloring_class, bits) != 0) {
                PCode_UnlinkInstruction(instr);
            } else {
                operand = instr->operandData.args;
                remaining = instr->operand_count;
                while (remaining--) {
                    if (PC_OP_IS_WRITE_ANY_REGISTER(operand, coloring_class)) {
                        bits[(reg = operand->data.reg.reg) >> 5] &= ~(1 << ((reg = operand->data.reg.reg) & 31));
                    }
                    operand++;
                }
                operand = instr->operandData.args;
                remaining = instr->operand_count;
                while (remaining--) {
                    if (PC_OP_IS_READ_ANY_REGISTER(operand, coloring_class)) {
                        if ((bits[(reg = operand->data.reg.reg) >> 5] & (1 << ((reg = operand->data.reg.reg) & 31))) ==
                            0)
                            PC_OP_ADD_EFFECT(operand, PCodeOperand_LastUse);
                        bits[reg >> 5] |= 1 << (reg & 31);
                    }
                    operand++;
                }
            }
        }
    }
}

#if VERSION >= VERSION_GC_1_3
void SpillCode_FindRematerializations(void)
{
    UInt32 register_count;
    UInt32 i;
    PCodeBlock *block;
    PCodeInstruction *instruction;
    PCodeArg *operand;
    InterferenceNode *node;

    register_count = used_virtual_registers[coloring_class];

    for (block = gPCodeBlocks; block != NULL; block = block->next) {
        for (instruction = block->reverse_instructions; instruction != NULL; instruction = instruction->previous) {
            operand = instruction->operandData.args;
            i = instruction->operand_count;
            while (i--) {
                if (PC_OP_IS_WRITE_ANY_REGISTER(operand, coloring_class) &&
                    operand->data.reg.reg >= n_real_registers[coloring_class] &&
                    !(gInterferenceGraph[operand->data.reg.reg]->flags &
                      (Interference_FirstOfPair | Interference_SecondOfPair)) &&
                    !(gInterferenceGraph[operand->data.reg.reg]->flags & Interference_MultipleDefinitions)) {
                    node = gInterferenceGraph[operand->data.reg.reg];
                    if (node->definition == NULL) {
                        node->definition = instruction;
                    } else {
                        node->definition = NULL;
                        node->flags |= Interference_MultipleDefinitions;
                    }
                }
                operand++;
            }
        }
    }

    for (i = 0; i < register_count; i++) {
        node = gInterferenceGraph[i];
        if (node->definition != NULL && !is_location_independent(node->definition))
            node->definition = NULL;
    }
}
#endif

#if VERSION >= VERSION_GC_1_3
void SpillCode_BuildInterference(Object *function)
#else
void SpillCode_BuildInterference(Object *function, int reg_class, int register_count)
#endif
{
#if VERSION >= VERSION_GC_1_3
    int register_count = used_virtual_registers[coloring_class];

    SpillCode_InitializeLiveness(function);
    SpillCode_MarkLastUses();
    SpillCode_ConstructInterference();
    if (copts.debug_listing)
        fn_004c4bc0(register_class_format[coloring_class], register_count);
    SpillCode_CoalesceCopies();
    SpillCode_MaterializeGraph();
    SpillCode_FindRematerializations();
#else
    SpillCode_InitializeLiveness(function, reg_class, register_count);
    SpillCode_MarkLastUses(reg_class, register_count);
    SpillCode_ConstructInterference(reg_class, register_count);
    if (copts.debug_listing)
        fn_004c4bc0(SpillCode_RegisterFormat(reg_class), register_count);
    SpillCode_CoalesceCopies(reg_class, register_count);
    SpillCode_MaterializeGraph(register_count);
#endif
}
