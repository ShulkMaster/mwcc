#define CERROR_FILE "SpillCode.c"
#include "compiler/common.h"
#include "compiler/SpillCode.h"
#include "compiler/enode.h"
#include "compiler/objects.h"
#include "compiler/scopes.h"
#include "compiler/types.h"
#include "compiler/CError.h"
#include "compiler/CExpr2.h"
#include "compiler/CParser.h"
#include "compiler/CodeGen.h"
#include "compiler/Coloring.h"
#include "compiler/CompilerTools.h"
#include "compiler/InstrSelection.h"
#include "compiler/InterferenceGraph.h"
#include "compiler/Intrinsics.h"
#include "compiler/Operands.h"
#include "compiler/PCode.h"
#include "compiler/PCodeUtilities.h"
#include "version.h"
#if VERSION >= VERSION_GC_1_3
#include "compiler/PPCError.h"
#include "compiler/RegisterInfo.h"
#include "compiler/Registers.h"
#include "compiler/StackFrameEABI.h"

#if VERSION >= VERSION_GC_2_7
#define ASSERT_LINE(v13, current) (current)
#else
#define ASSERT_LINE(v13, current) (v13)
#endif

#define IS_PAIRED_SINGLE(ty) ((ty)->type == TYPEFLOAT && TYPE_INTEGRAL(ty)->integral == IT_19)

short spill_fpr_address_register;
short spill_address_register;
int last_unused_vreg_before_spilling;

void estimatespillcosts(void)
{
    PCodeBlock *block;
    PCodeInstruction *instr;
    InterferenceNode *node;
    PCodeArg *op;
    int i;
    int weight;

    for (block = gPCodeBlocks; block; block = block->next) {
        if (copts.optimizesize)
            weight = 1;
        else
            weight = block->execution_weight;

        for (instr = block->instructions; instr; instr = instr->next) {
            op = instr->operandData.args;
            i = instr->operand_count;
            while (i--) {
                if (PC_OP_IS_READ_ANY_REGISTER(op, coloring_class)) {
                    node = gInterferenceGraph[op->data.reg.reg];
                    if (node->definition || copts.optimizesize)
                        node->spill_cost += weight;
                    else
                        node->spill_cost += weight * 2;
                }
                op++;
            }

            op = instr->operandData.args;
            i = instr->operand_count;
            while (i--) {
                if (PC_OP_IS_WRITE_ANY_REGISTER(op, coloring_class)) {
                    node = gInterferenceGraph[op->data.reg.reg];
                    if (node->definition || (instr->flags & fIsArgInit))
                        node->spill_cost -= weight;
                    else
                        node->spill_cost += weight;
                }
                op++;
            }
        }
    }
}

static inline Object *makespilltemporary(Type *type)
{
    Object *obj = lalloc(sizeof(Object));
    memclrw(obj, sizeof(Object));

    obj->otype = OT_OBJECT;
    obj->access = ACCESSPUBLIC;
    obj->datatype = DLOCAL;
    obj->type = type;
    obj->name = CParser_GetUniqueName();
    obj->u.var.info = CPrep_AllocateVarInfo();
    obj->u.var.uid = 0;

    return obj;
}

static inline PCodeInstruction *rematerialize_spilled_register(short reg, InterferenceNode *node)
{
    PCodeInstruction *instr = PCode_CloneInstruction(node->definition);

    CError_ASSERT(ASSERT_LINE(128, 130), instr->operandData.args[0].kind == PCOp_REGISTER);

    instr->operandData.args[0].data.reg.reg = reg;
    return instr;
}

static void insert_load_spilled_register(PCodeInstruction *instr, short reg, InterferenceNode *node)
{
    Type *type;
    UInt16 opcode;
    Object *object;
    PCodeInstruction *newInstr;
    PCodeInstruction *newInstr2;
    SInt32 offset;
    Operand operand;

    type = node->object->type;
    switch (coloring_class) {
        case RegClass_CRFIELD:
        case RegClass_GPR:
            switch (type->size) {
                case 1:
                    opcode = PC_LBZ;
                    break;
                case 2:
                    opcode = is_unsigned(type) ? PC_LHZ : PC_LHA;
                    break;
                case 4:
                    opcode = PC_LWZ;
                    break;
                case 8:
                    opcode = PC_LWZ;
                    break;
                default:
                    CError_FATAL(ASSERT_LINE(185, 187));
            }

            memclrw(&operand, sizeof(Operand));
            operand.kind = OpndType_Symbol;
            operand.object = node->object;
            CError_ASSERT(ASSERT_LINE(225, 227), node->object->datatype == DLOCAL);

            Operands_Normalize(&operand);

            CError_ASSERT(ASSERT_LINE(236, 238), operand.kind == OpndType_GPR_ImmOffset);

            if (node->flags & Interference_FirstOfPair)
                offset = low_offset;
            else if (node->flags & Interference_SecondOfPair)
                offset = high_offset;
            else
                offset = 0;
            PCode_InsertInstructionBefore(instr,
                                          PCodeUtilities_CreateInstruction(opcode, reg, operand.reg, operand.object,
                                                                           operand.displacement + offset));
            break;

        case RegClass_FPR:
            CError_ASSERT(ASSERT_LINE(255, 257), node->object->datatype == DLOCAL);

            if ((node->flags & 0x800) && IS_PAIRED_SINGLE(node->object->type)) {
                opcode = fn_004ea530(node->object, 0, 1);
                if (opcode == PC_PSQ_L) {
                    PCode_InsertInstructionBefore(
                        instr, PCodeUtilities_CreateInstruction(opcode, reg, local_base_register(node->object),
                                                                node->object, 0, 0, 0x390));
                } else {
                    newInstr = PCodeUtilities_CreateInstruction(PC_ADDI, spill_fpr_address_register,
                                                                local_base_register(node->object), node->object, 0);
                    newInstr2 = PCodeUtilities_CreateInstruction(opcode, reg, 0, spill_fpr_address_register, 0, 0x390);
                    PCode_InsertInstructionBefore(instr, newInstr);
                    PCode_InsertInstructionAfter(newInstr, newInstr2);
                }
            } else {
                if (node->flags & Interference_FirstOfPair)
                    offset = low_offset;
                else if (node->flags & Interference_SecondOfPair)
                    offset = high_offset;
                else
                    offset = 0;

                object = node->object;
                PCode_InsertInstructionBefore(
                    instr, PCodeUtilities_CreateInstruction((type->size == 8) ? PC_LFD : PC_LFS, reg,
                                                            local_base_register(object), object, offset));
            }
            break;

        case RegClass_VR:
            CError_ASSERT(ASSERT_LINE(302, 304), node->object->datatype == DLOCAL);

            object = node->object;
            newInstr = PCodeUtilities_CreateInstruction(PC_ADDI, spill_address_register, local_base_register(object),
                                                        object, 0);
            newInstr2 = PCodeUtilities_CreateInstruction(PC_LVX, reg, 0, spill_address_register);
            PCode_InsertInstructionBefore(instr, newInstr);
            PCode_InsertInstructionAfter(newInstr, newInstr2);
            break;

        default:
            CError_FATAL(ASSERT_LINE(315, 317));
    }
}

static void insert_store_spilled_register(PCodeInstruction *instr, Boolean flag, short reg, InterferenceNode *node)
{
    Object *object;
    UInt16 opcode;
    SInt32 offset;
    PCodeInstruction *newInstr2;
    PCodeInstruction *newInstr;
    Type *type;

    object = node->object;
    type = object->type;

    switch (coloring_class) {
        case RegClass_CRFIELD:
        case RegClass_GPR:
            switch (type->size) {
                case 1:
                    opcode = PC_STB;
                    break;
                case 2:
                    opcode = PC_STH;
                    break;
                case 4:
                    opcode = PC_STW;
                    break;
                case 8:
                    opcode = PC_STW;
                    break;
                default:
                    CError_FATAL(ASSERT_LINE(370, 372));
            }

            if (node->flags & Interference_FirstOfPair)
                offset = low_offset;
            else if (node->flags & Interference_SecondOfPair)
                offset = high_offset;
            else
                offset = 0;

            newInstr = PCodeUtilities_CreateInstruction(opcode, reg, local_base_register(object), object, offset);
            if (flag)
                PCode_InsertInstructionBefore(instr, newInstr);
            else
                PCode_InsertInstructionAfter(instr, newInstr);
            break;

        case RegClass_FPR:
            if ((node->flags & 0x800) && IS_PAIRED_SINGLE(object->type)) {
                opcode = fn_004ea530(object, 0, 0);
                if (opcode == PC_PSQ_ST) {
                    newInstr = PCodeUtilities_CreateInstruction(opcode, reg, local_base_register(node->object),
                                                                node->object, 0, 0, 0x390);
                    if (flag)
                        PCode_InsertInstructionBefore(instr, newInstr);
                    else
                        PCode_InsertInstructionAfter(instr, newInstr);
                } else {
                    newInstr = PCodeUtilities_CreateInstruction(PC_ADDI, spill_fpr_address_register,
                                                                local_base_register(node->object), node->object, 0);
                    newInstr2 = PCodeUtilities_CreateInstruction(opcode, reg, 0, spill_fpr_address_register, 0, 0x390);
                    if (flag)
                        PCode_InsertInstructionBefore(instr, newInstr);
                    else
                        PCode_InsertInstructionAfter(instr, newInstr);
                    PCode_InsertInstructionBefore(instr, newInstr);
                    PCode_InsertInstructionAfter(newInstr, newInstr2);
                }
            } else {
                newInstr = PCodeUtilities_CreateInstruction((type->size == 8) ? PC_STFD : PC_STFS, reg,
                                                            local_base_register(object), object, 0);
                if (flag)
                    PCode_InsertInstructionBefore(instr, newInstr);
                else
                    PCode_InsertInstructionAfter(instr, newInstr);
            }
            break;

        case RegClass_VR:
            newInstr = PCodeUtilities_CreateInstruction(PC_ADDI, spill_address_register, local_base_register(object),
                                                        object, 0);
            newInstr2 = PCodeUtilities_CreateInstruction(PC_STVX, reg, 0, spill_address_register);
            if (flag)
                PCode_InsertInstructionBefore(instr, newInstr);
            else
                PCode_InsertInstructionAfter(instr, newInstr);
            PCode_InsertInstructionAfter(newInstr, newInstr2);
            break;

        default:
            CError_FATAL(ASSERT_LINE(489, 491));
    }
}

void spillinstruction(PCodeBlock *block, PCodeInstruction *instr)
{
    int reg;
    int reg2;
    int regs;
    InterferenceNode *node;
    PCodeArg *op;
    int i;
    PCodeArg *op2;
    int j;
    int readCounter;
    int writeCounter;
    Boolean flag;

    regs = used_virtual_registers[coloring_class];
    flag = 0;
    for (i = 0, op = instr->operandData.args; i < instr->operand_count; i++, op++) {
        CError_ASSERT(ASSERT_LINE(525, 528), instr->block != NULL);

        if (PC_OP_IS_ANY_REGISTER(op, coloring_class) && (reg = op->data.reg.reg) < regs &&
            ((node = gInterferenceGraph[reg])->flags & Interference_Spilled)) {
            reg2 = used_virtual_registers[coloring_class]++;
#if VERSION >= VERSION_GC_2_7
            if (reg2 > 0x7fff)
                PPCError_FatalError(219);
#endif
            readCounter = 0;
            writeCounter = 0;

            for (j = i, op2 = op; j < instr->operand_count; j++, op2++) {
                if (PC_OP_IS_ANY_REGISTER(op2, coloring_class) && op2->data.reg.reg == reg) {
                    if (op2->data.reg.effect & PCodeOperand_Use)
                        readCounter++;
                    if (op2->data.reg.effect & PCodeOperand_Definition)
                        writeCounter++;
                    op2->data.reg.reg = reg2;
                    op2->data.reg.effect |= 0x40;
                }
            }

            if (readCounter) {
                if (node->definition)
                    PCode_InsertInstructionBefore(instr, rematerialize_spilled_register(reg2, node));
                else
                    insert_load_spilled_register(instr, reg2, node);
            }

            if (writeCounter) {
                if (node->definition || (instr->flags & fIsArgInit))
                    flag = 1;
                else
                    insert_store_spilled_register(instr, 0, reg2, node);
            }
        }
    }

    if (flag)
        PCode_UnlinkInstruction(instr);
}

void spillcopy(PCodeBlock *block, PCodeInstruction *instr)
{
    InterferenceNode *node1;
    InterferenceNode *node2;
    int reg;

    node1 = gInterferenceGraph[instr->operandData.args[1].data.reg.reg];
    node2 = gInterferenceGraph[instr->operandData.args[0].data.reg.reg];

    if (node1->flags & Interference_Spilled) {
        if (node2->flags & Interference_Spilled) {
            reg = used_virtual_registers[coloring_class]++;
#if VERSION >= VERSION_GC_2_7
            if (reg > 0x7fff)
                PPCError_FatalError(219);
#endif
            if (node1->definition)
                PCode_InsertInstructionBefore(instr, rematerialize_spilled_register(reg, node1));
            else
                insert_load_spilled_register(instr, reg, node1);
            insert_store_spilled_register(instr, 1, reg, node2);
        } else {
            if (node1->definition)
                PCode_InsertInstructionBefore(
                    instr, rematerialize_spilled_register(instr->operandData.args[0].data.reg.reg, node1));
            else
                insert_load_spilled_register(instr, instr->operandData.args[0].data.reg.reg, node1);
        }
    } else {
        insert_store_spilled_register(instr, 1, instr->operandData.args[1].data.reg.reg, node2);
    }

    PCode_UnlinkInstruction(instr);
}

void spillcall(PCodeBlock *block, PCodeInstruction *instr)
{
    PCodeArg *opSrc;
    PCodeArg *opDst;
    int opCount;
    int volatileCount;
    int i;

    opCount = instr->operand_count;
    volatileCount = branch_count_volatiles();

    opDst = instr->operandData.args + volatileCount;
    opSrc = instr->operandData.args + volatileCount;
    for (i = volatileCount; i < opCount; i++) {
        if (PC_OP_IS_ANY_REGISTER(opSrc, coloring_class) && opSrc->data.reg.reg >= n_real_registers[coloring_class] &&
            (gInterferenceGraph[opSrc->data.reg.reg]->flags & Interference_Spilled)) {
            instr->operand_count--;
        } else {
            *opDst = *opSrc;
            opDst++;
        }
        opSrc++;
    }

    spillinstruction(block, instr);
}

void assign_spill_locations(void)
{
    UInt32 i;
    InterferenceNode *node;
    Type *type;

    last_unused_vreg_before_spilling = used_virtual_registers[coloring_class];
    for (i = n_real_registers[coloring_class]; i < last_unused_vreg_before_spilling; i++) {
        node = gInterferenceGraph[i];
        if (node->flags & Interference_Coalesced)
            continue;
        if (!(node->flags & Interference_Spilled))
            continue;

        if (!node->object) {
            switch (coloring_class) {
                case RegClass_GPR:
                    type = TYPE(&stunsignedlong);
                    break;
                case RegClass_CRFIELD:
                    type = TYPE(&stunsignedlong);
                    break;
                case RegClass_FPR:
                    if (node->flags & 0x800)
                        type = TYPE(&stvec2x32float);
                    else
                        type = TYPE(&stdouble);
                    break;
                case RegClass_VR:
                    type = TYPE(&stvectorunsignedchar);
                    break;
                default:
                    CError_FATAL(ASSERT_LINE(733, 743));
            }

            node->object = makespilltemporary(type);
        }

        if (node->object->datatype == DLOCAL && !(((VarInfoGC27 *)node->object->u.var.info)->flags & 1))
            assign_local_memory(node->object);

        if (node->flags & Interference_SecondOfPair)
            Registers_GetInfoGC27(node->object)->regHi = 0;
        else
            Registers_GetInfoGC27(node->object)->reg = 0;
    }
}

#else
short spill_address_register = 0;

static void EmitSpill(PCodeInstruction *op, InterferenceNode *node, short reg, int opcode);

static inline void SC_InsertLoad(PCodeInstruction *instruction, InterferenceNode *node, short replacement_register)
{
    PCodeInstruction *load;
    PCodeInstruction *load_address;
    CError_ASSERT(184, node->object->datatype == DLOCAL);
    load_address = PCodeUtilities_CreateInstruction(63, spill_address_register, stack_base_reg, node->object, 0);
    load = PCodeUtilities_CreateInstruction(247, replacement_register, 0, spill_address_register);
    PCode_InsertInstructionBefore(instruction, load_address);
    PCode_InsertInstructionAfter(load_address, load);
}

static inline PCodeInstruction *spill_load(short reg, InterferenceNode *node)
{
    Operand operand;
    short opcode;
    Type *type;
    type = node->object->type;
    opcode = type->size == 1 ? 21 : type->size == 2 ? (is_unsigned(type) ? 25 : 29) : 34;
    memclrw(&operand, 22);
    operand.kind = OpndType_Symbol;
    operand.object = node->object;
    if (node->object->datatype != DLOCAL)
        CError_FATAL(130);
    Operands_Normalize(&operand);
    if (operand.kind != OpndType_GPR_ImmOffset)
        CError_FATAL(140);
    return PCodeUtilities_CreateInstruction(opcode, reg, operand.reg, node->object,
                                            (node->flags & 32) ? low_word_offset
                                                               : ((node->flags & 16) ? high_word_offset : 0));
}

static inline PCodeInstruction *spill_store(short reg, InterferenceNode *node)
{
    int flags;
    Type *type;
    short opcode;
    type = node->object->type;
    flags = (node->flags & 32) ? low_word_offset : ((node->flags & 16) ? high_word_offset : 0);
    if (type->size == 1)
        opcode = 40;
    else if (type->size == 2)
        opcode = 44;
    else
        opcode = 49;
    return PCodeUtilities_CreateInstruction(opcode, reg, stack_base_reg, node->object, flags);
}

static inline void SpillCode_SetAddress(Operand *address, InterferenceNode *node)
{
    address->kind = OpndType_Symbol;
    address->object = node->object;
    if (node->object->datatype != DLOCAL)
        CError_FATAL(130);
}

void SpillCode_ComputeSpillCosts(int reg_class)
{
    PCodeBlock *block;

    for (block = gPCodeBlocks; block != NULL; block = block->next) {
        PCodeInstruction *instruction;
        int block_weight;

        block_weight = copts.optimizesize ? 1 : block->execution_weight;
        for (instruction = block->instructions; instruction != NULL; instruction = instruction->next) {
            {
                PCodeOperand *operand;
                unsigned int count;

                count = instruction->operand_count;
                for (operand = instruction->operandData.operands; count--; operand++) {
                    if (operand->kind == reg_class && ((signed char)operand->flags & PCodeOperand_Use) != 0) {
                        gInterferenceGraph[operand->value.reg]->spill_cost += block_weight * 2;
                    }
                }
            }
            {
                unsigned int count;
                PCodeOperand *operand;

                count = instruction->operand_count;
                for (operand = instruction->operandData.operands; count--; operand++) {
                    if (operand->kind == reg_class && ((signed char)operand->flags & PCodeOperand_Definition) != 0) {
                        gInterferenceGraph[operand->value.reg]->spill_cost += block_weight;
                    }
                }
            }
        }
    }
}

void SpillCode_InsertGPRSpillCode(PCodeBlock *block, PCodeInstruction *instruction)
{
    int register_limit;
    int operand_index;
    PCodeOperand *operand;
    int definitions;
    InterferenceNode *node;
    int uses;
    PCodeOperand *other;
    int other_index;
    int original_register;
    Type *type;
    int opcode;
    int spill_register;
    int base_register;
    Operand address;

    operand_index = 0;
    register_limit = gUsedVirtualRegistersGPR;
    operand = instruction->operandData.operands;
    while (operand_index < instruction->operand_count) {
        if (operand->kind == PCOp_GPR && operand->value.reg < register_limit &&
            ((node = gInterferenceGraph[(original_register = operand->value.reg)])->flags & 1) != 0) {
            spill_register = gUsedVirtualRegistersGPR;
            gUsedVirtualRegistersGPR += 1;
            uses = 0;
            definitions = 0;
            other_index = operand_index;
            other = operand;
            while (other_index < instruction->operand_count) {
                if (other->kind == PCOp_GPR && other->value.reg == original_register) {
                    if ((other->flags & PCodeOperand_Use) != 0)
                        uses++;
                    if ((other->flags & PCodeOperand_Definition) != 0)
                        definitions++;
                    other->value.reg = spill_register;
                }
                other_index++;
                other++;
            }
            if (uses != 0) {
                type = node->object->type;
                if (type->size == 1)
                    opcode = 21;
                else if (type->size == 2) {
                    if (is_unsigned(type) != 0)
                        opcode = 25;
                    else
                        opcode = 29;
                } else
                    opcode = 34;
                memclrw(&address, sizeof(address));
                SpillCode_SetAddress(&address, node);
                Operands_Normalize(&address);
                if (address.kind != OpndType_GPR_ImmOffset)
                    CError_FATAL(140);
                if (node->flags & 32)
                    base_register = low_word_offset;
                else if (node->flags & 16)
                    base_register = high_word_offset;
                else
                    base_register = 0;
                PCode_InsertInstructionBefore(
                    instruction, PCodeUtilities_CreateInstruction(opcode, (short)spill_register, address.reg,
                                                                  node->object, base_register));
            }
            if (definitions != 0) {
                type = node->object->type;
                if (node->flags & 32)
                    base_register = low_word_offset;
                else if (node->flags & 16)
                    base_register = high_word_offset;
                else
                    base_register = 0;
                if (type->size == 1)
                    opcode = 40;
                else if (type->size == 2)
                    opcode = 44;
                else
                    opcode = 49;
                PCode_InsertInstructionAfter(
                    instruction, PCodeUtilities_CreateInstruction(opcode, (short)spill_register, stack_base_reg,
                                                                  node->object, base_register));
            }
        }
        operand_index++;
        operand++;
    }
}

void SpillCode_RewriteSpilledFPRs(PCodeBlock *unused, PCodeInstruction *instruction)
{
    int register_limit;
    PCodeOperand *matching_operand;
    int scan_index;
    long original_register;
    int matching_register;
    Type *type;
    int base_register;
    int use_count;
    int definition_count;
    PCodeOperand *operand;
    int operand_index;
    int spill_register;

    operand_index = 0;
    register_limit = gUsedVirtualRegistersFPR;
    operand = instruction->operandData.operands;
    for (; operand_index < instruction->operand_count; operand_index++, operand++) {
        if (operand->kind == PCOp_FPR) {
            original_register = operand->value.reg;
            if (original_register < register_limit) {
                InterferenceNode *node;
                if ((node = gInterferenceGraph[original_register])->flags & 1) {
                    spill_register = gUsedVirtualRegistersFPR;
                    gUsedVirtualRegistersFPR++;
                    use_count = 0;
                    definition_count = 0;
                    scan_index = operand_index;
                    matching_operand = operand;
                    matching_register = original_register;
                    for (; scan_index < instruction->operand_count; scan_index++, matching_operand++) {
                        if (matching_operand->kind == PCOp_FPR && matching_operand->value.reg == matching_register) {
                            if (matching_operand->flags & PCodeOperand_Use)
                                use_count++;
                            if (matching_operand->flags & PCodeOperand_Definition)
                                definition_count++;
                            matching_operand->value.reg = spill_register;
                        }
                    }
                    if (use_count) {
                        type = node->object->type;
                        CError_ASSERT(165, node->object->datatype == DLOCAL);
                        if (node->flags & 32)
                            base_register = low_word_offset;
                        else if (node->flags & 16)
                            base_register = high_word_offset;
                        else
                            base_register = 0;
                        PCode_InsertInstructionBefore(
                            instruction,
                            PCodeUtilities_CreateInstruction(type->size == 8 ? 146 : 142, (short)spill_register,
                                                             stack_base_reg, node->object, base_register));
                    }
                    if (definition_count) {
                        PCode_InsertInstructionAfter(
                            instruction,
                            PCodeUtilities_CreateInstruction(node->object->type->size == 8 ? 154 : 150,
                                                             (short)spill_register, stack_base_reg, node->object, 0));
                    }
                }
            }
        }
    }
}

void SpillCode_RewriteSpilledVR(PCodeBlock *block, PCodeInstruction *instruction)
{
    struct RegisterOperand {
        char kind;
        signed char flags;
        short virtual_register;
        char operand_data[8];
    };
    int original_register_count;
    struct RegisterOperand *scan;
    int scan_index;
    int spilled_register;
    PCodeInstruction *load;
    PCodeInstruction *load_address;
    PCodeInstruction *store;
    PCodeInstruction *store_address;
    InterferenceNode *node;
    struct RegisterOperand *operand;
    int operand_index;
    int new_register;
    short replacement_register;
    int uses;
    int definitions;
    operand = (struct RegisterOperand *)instruction;
    operand_index = 0;
    original_register_count = gUsedVirtualRegistersVR;
    operand = (struct RegisterOperand *)instruction->operandData.operands;
    while (operand_index < instruction->operand_count) {
        if (operand->kind == 9 && operand->virtual_register < original_register_count) {
            node = gInterferenceGraph[spilled_register = operand->virtual_register];
            if ((node->flags & 1) != 0) {
                new_register = gUsedVirtualRegistersVR++;
                replacement_register = new_register;
                uses = 0;
                definitions = 0;
                scan_index = operand_index;
                scan = operand;
                while (scan_index < instruction->operand_count) {
                    if (scan->kind == 9 && scan->virtual_register == spilled_register) {
                        if ((scan->flags & 1) != 0) {
                            uses++;
                        }
                        if ((scan->flags & 2) != 0) {
                            definitions++;
                        }
                        scan->virtual_register = replacement_register;
                    }
                    scan_index++;
                    scan++;
                }
                if (uses != 0) {
                    SC_InsertLoad(instruction, node, replacement_register);
                }
                if (definitions != 0) {
                    store_address =
                        PCodeUtilities_CreateInstruction(63, spill_address_register, stack_base_reg, node->object, 0);
                    store = PCodeUtilities_CreateInstruction(252, replacement_register, 0, spill_address_register);
                    PCode_InsertInstructionAfter(instruction, store_address);
                    PCode_InsertInstructionAfter(store_address, store);
                }
            }
        }
        operand_index++;
        operand++;
    }
}

void SpillCode_RewriteSpilledRegisterMove(void *unused, PCodeInstruction *pc)
{
    int temp;
    InterferenceNode *source;
    InterferenceNode *target;
    PCodeInstruction *insn;
    source = gInterferenceGraph[pc->operandData.operands[1].value.reg];
    target = gInterferenceGraph[pc->operandData.operands[0].value.reg];
    if ((source->flags & 1) != 0) {
        if ((target->flags & 1) != 0) {
            temp = gUsedVirtualRegistersGPR++;
            insn = spill_load(temp, source);
            PCode_InsertInstructionBefore(pc, insn);
            insn = spill_store(temp, target);
            PCode_InsertInstructionBefore(pc, insn);
        } else {
            insn = spill_load(pc->operandData.operands[0].value.reg, source);
            PCode_InsertInstructionBefore(pc, insn);
        }
    } else {
        insn = spill_store(pc->operandData.operands[1].value.reg, target);
        PCode_InsertInstructionBefore(pc, insn);
    }
    PCode_UnlinkInstruction(pc);
}

void SpillCode_ReplaceInstructionWithFPRSpillCode(PCodeBlock *block, PCodeInstruction *instruction)
{
    int temporaryRegister;
    InterferenceNode *destination;
    InterferenceNode *source;
    Type *destinationType;
    int destinationOffset;
    Type *reloadType;
    int reloadOffset;
    short sourceRegister;

    destination = gInterferenceGraph[instruction->operandData.operands[1].value.reg];
    source = gInterferenceGraph[sourceRegister = instruction->operandData.operands[0].value.reg];
    if ((destination->flags & 1) != 0) {
        if ((source->flags & 1) != 0) {
            temporaryRegister = gUsedVirtualRegistersFPR;
            gUsedVirtualRegistersFPR++;
            destinationType = destination->object->type;
            CError_ASSERT(165, destination->object->datatype == DLOCAL);
            if ((destination->flags & 32) != 0) {
                destinationOffset = low_word_offset;
            } else if ((destination->flags & 16) != 0) {
                destinationOffset = high_word_offset;
            } else {
                destinationOffset = 0;
            }
            PCode_InsertInstructionBefore(instruction,
                                          PCodeUtilities_CreateInstruction(destinationType->size == 8 ? 146 : 142,
                                                                           (short)temporaryRegister, stack_base_reg,
                                                                           destination->object, destinationOffset));
            PCode_InsertInstructionBefore(instruction,
                                          PCodeUtilities_CreateInstruction(source->object->type->size == 8 ? 154 : 150,
                                                                           (short)temporaryRegister, stack_base_reg,
                                                                           source->object, 0));
        } else {
            reloadType = destination->object->type;
            CError_ASSERT(165, destination->object->datatype == DLOCAL);
            if ((destination->flags & 32) != 0) {
                reloadOffset = low_word_offset;
            } else if ((destination->flags & 16) != 0) {
                reloadOffset = high_word_offset;
            } else {
                reloadOffset = 0;
            }
            PCode_InsertInstructionBefore(
                instruction, PCodeUtilities_CreateInstruction(reloadType->size == 8 ? 146 : 142, sourceRegister,
                                                              stack_base_reg, destination->object, reloadOffset));
        }
    } else {
        PCode_InsertInstructionBefore(instruction,
                                      PCodeUtilities_CreateInstruction(source->object->type->size == 8 ? 154 : 150,
                                                                       instruction->operandData.operands[1].value.reg,
                                                                       stack_base_reg, source->object, 0));
    }
    PCode_UnlinkInstruction(instruction);
}

void SpillCode_EmitOperandSpills(PCodeBlock *unused, PCodeInstruction *op)
{
    InterferenceNode *sourceNode;
    short sourceReg;
    short destinationReg;
    InterferenceNode *destinationNode;

    sourceReg = op->operandData.operands[1].value.reg;
    (void)sourceReg;
    sourceNode = gInterferenceGraph[sourceReg];
    destinationReg = op->operandData.operands[0].value.reg;
    (void)destinationReg;
    destinationNode = gInterferenceGraph[destinationReg];

    if (sourceNode->flags & 1) {
        if (destinationNode->flags & 1) {
            int spillReg = gUsedVirtualRegistersVR;
            gUsedVirtualRegistersVR++;
            CError_ASSERT(184, sourceNode->object->datatype == DLOCAL);
            EmitSpill(op, sourceNode, spillReg, 0xf7);
            EmitSpill(op, destinationNode, spillReg, 0xfc);
        } else {
            CError_ASSERT(184, sourceNode->object->datatype == DLOCAL);
            EmitSpill(op, sourceNode, destinationReg, 0xf7);
        }
    } else {
        EmitSpill(op, destinationNode, sourceReg, 0xfc);
    }
    PCode_UnlinkInstruction(op);
}

static void EmitSpill(PCodeInstruction *op, InterferenceNode *node, short reg, int opcode)
{
    PCodeInstruction *t1;
    PCodeInstruction *t2;
    t1 = PCodeUtilities_CreateInstruction(0x3f, spill_address_register, stack_base_reg, node->object, 0);
    t2 = PCodeUtilities_CreateInstruction(opcode, reg, 0, spill_address_register);
    PCode_InsertInstructionBefore(op, t1);
    PCode_InsertInstructionAfter(t1, t2);
}
#endif
