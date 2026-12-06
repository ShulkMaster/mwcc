#define CERROR_FILE "Operands.c"
#include "compiler/common.h"
#include "compiler/Operands.h"
#include "compiler/enode.h"
#include "compiler/objects.h"
#include "compiler/scopes.h"
#include "compiler/types.h"
#include "compiler/CABI.h"
#include "compiler/CError.h"
#include "compiler/CExpr2.h"
#include "compiler/CParser.h"
#include "compiler/CodeGen.h"
#include "compiler/InstrSelection.h"
#include "compiler/Intrinsics.h"
#include "compiler/ObjGen_PPC_EABI.h"
#include "compiler/PCode.h"
#include "compiler/PCodeUtilities.h"
#include "compiler/PPCError.h"
#include "compiler/RegisterInfo.h"
#include "compiler/StackFrameEABI.h"
#include "compiler/TOC.h"

short low_word_offset;
short high_word_offset;

#if VERSION >= VERSION_GC_1_3
#define USED_GPR_COUNT used_virtual_registers[UsedVirtualRegistersGPR]
#define USED_FPR_COUNT used_virtual_registers[UsedVirtualRegistersFPR]
#define USED_VR_COUNT used_virtual_registers[UsedVirtualRegistersVR]
#define LOW_WORD_OFFSET low_offset
#define HIGH_WORD_OFFSET high_offset
#define IS_SCALAR_FLOAT(ty)                                                                                            \
    ((ty)->type == TYPEFLOAT && !((ty)->type == TYPEFLOAT && TYPE_INTEGRAL(ty)->integral == IT_19))
#define IS_PAIRED_SINGLE(ty) ((ty)->type == TYPEFLOAT && TYPE_INTEGRAL(ty)->integral == IT_19)
#define IS_FRAME_REGISTER(reg) ((reg) == _FP_ || (reg) == _CALLER_SP_)
#define IS_POINTER_TYPE(ty) IS_TYPE_POINTER(ty)
#else
#define USED_GPR_COUNT gUsedVirtualRegistersGPR
#define USED_FPR_COUNT gUsedVirtualRegistersFPR
#define USED_VR_COUNT gUsedVirtualRegistersVR
#define LOW_WORD_OFFSET low_word_offset
#define HIGH_WORD_OFFSET high_word_offset
#define IS_SCALAR_FLOAT(ty) ((ty)->type == TYPEFLOAT)
#define IS_FRAME_REGISTER(reg) ((reg) == stack_base_reg)
#define IS_POINTER_TYPE(ty) ((ty)->type == TYPEPOINTER)
#endif
#define IS_GPR_PAIR_TYPE(ty)                                                                                           \
    ((((ty)->type == TYPEINT || (ty)->type == TYPEENUM) && (ty)->size == 8) ||                                         \
     (copts.operandsDebug && IS_SCALAR_FLOAT(ty) && (ty)->size != 4))

Float float_one = {{0x3ff00000, 0}};
static Float lbl_0055e9e0 = {{0x3f800000, 0}};
Float data_0055e9e8 = {{0x43300000, 0x80000000}};
Float data_0055e9f0 = {{0x43300000, 0}};

enum { kRegOne = 1 };

#define Operands_NewReg(reg, avoid) (((reg) != 0 && (reg) != (avoid)) ? (reg) : USED_GPR_COUNT++)
#define Operands_NewReg0(reg) ((reg) != 0 ? (reg) : USED_GPR_COUNT++)

#if VERSION < VERSION_GC_1_3
static inline int fpr(Object *x)
{
    int v;
    emit_opcode_with_base_offset(PC_LFD, v = USED_FPR_COUNT++, stack_base_reg, x, 0);
    return v;
}

static inline SInt16 gpr(void)
{
    return USED_GPR_COUNT++;
}

static inline Object *start(Float *blk)
{
    Type *type = (Type *)&stdouble;
    Object *x = CodeGen_AllocateTemporaryObject(type);
    blk->data.words[0] = data_0055e9f0.data.words[0];
    blk->data.words[1] = data_0055e9f0.data.words[1];
    return x;
}

static inline Object *prelude(Float *p)
{
    Type *type = (Type *)&stdouble;
    Object *r = CodeGen_AllocateTemporaryObject(type);
    p->data.words[0] = data_0055e9e8.data.words[0];
    p->data.words[1] = data_0055e9e8.data.words[1];
    return r;
}
#endif

static __inline SInt32 Operands_GetOpcode(Type *type, SInt32 base, SInt32 line)
{
    SInt32 op = base;

    if (type->type == TYPEINT || type->type == TYPEENUM) {
        switch (type->size) {
            case 1:
                op = base - 0xd;
                break;
            case 2:
                if (is_unsigned(type))
                    op = base - 9;
                else
                    op = base - 5;
                break;
        }
    } else if (!IS_POINTER_TYPE(type) && (type->type != TYPEMEMBERPOINTER || type->size != 4) &&
               !(copts.operandsDebug && IS_SCALAR_FLOAT(type) && type->size == 4)) {
        CError_Internal(CERROR_FILE, line);
    }
    return op;
}

#if VERSION >= VERSION_GC_2_7
#define ASSERT_LINE(old, v13, current) (current)
#elif VERSION >= VERSION_GC_1_3
#define ASSERT_LINE(old, v13, current) (v13)
#else
#define ASSERT_LINE(old, v13, current) (old)
#endif

static void Operands_SetKind(Operand *op, UInt8 kind)
{
    op->kind = kind;
#if VERSION < VERSION_GC_1_3
    CError_ASSERT(92, op != NULL);
#endif
}

#if VERSION < VERSION_GC_1_3
static
#endif
    void Operands_SetQual(Operand *op, ENode *e)
{
#if VERSION >= VERSION_GC_1_3
    CError_ASSERT(118, op != NULL);
#endif
    if (e != NULL) {
        if (e->type == EINTCONST) {
            op->flags = 0;
            if (e->flags & ENODE_FLAG_VOLATILE)
                op->flags |= fIsVolatile;
            if (e->flags & ENODE_FLAG_CONST)
                op->flags |= fIsConst;
        } else {
            op->flags = CParserIsVolatileExpr(e) ? fIsVolatile : 0;
            op->flags |= CParserIsConstExpr(e) ? fIsConst : 0;
        }
    } else {
        op->flags = 0;
    }
}

#if VERSION >= VERSION_GC_1_3
void symbol_operand(Operand *op, Object *obj)
{
    memclrw(op, sizeof(Operand));
    op->kind = OpndType_Symbol;
    op->object = obj;
}
#endif

void Operands_MakeIndirect(Operand *op, ENode *e)
{
    switch (op->kind) {
        case OpndType_GPRPair:
            CError_FATAL(ASSERT_LINE(125, 163, 163));
        case OpndType_CRField:
        case OpndType_IndirectGPR_ImmOffset:
        case OpndType_IndirectGPR_Indexed:
        case OpndType_IndirectSymbol:
#if VERSION == VERSION_GC_1_3
            Operands_SetQual(op, e);
#endif
            if (op->kind != OpndType_GPR)
                Operands_ForceGPR(op, TYPE(&void_ptr), 0);
        case OpndType_GPR:
#if VERSION == VERSION_GC_1_3
            Operands_SetQual(op, e);
#endif
            op->displacement = 0;
            op->object = NULL;
        case OpndType_GPR_ImmOffset:
            Operands_SetKind(op, OpndType_IndirectGPR_ImmOffset);
            Operands_SetQual(op, e);
            break;
        case OpndType_GPR_Indexed:
            Operands_SetKind(op, OpndType_IndirectGPR_Indexed);
            Operands_SetQual(op, e);
            break;
        case OpndType_Immediate:
            if (op->immediate == (SInt16)op->immediate) {
                op->reg = 0;
                op->displacement = op->immediate;
            } else {
                PCodeUtilities_EmitInstruction(PC_LIS, op->reg = USED_GPR_COUNT++, 0,
                                               (SInt16)((op->immediate >> 16) + ((op->immediate >> 15) & 1)));
                op->displacement = (SInt16)op->immediate;
            }
            op->object = NULL;
            Operands_SetKind(op, OpndType_IndirectGPR_ImmOffset);
            Operands_SetQual(op, e);
            break;
        case OpndType_Symbol:
            Operands_SetKind(op, OpndType_IndirectSymbol);
            Operands_SetQual(op, e);
            break;
        default:
            CError_FATAL(ASSERT_LINE(162, 217, 215));
    }
}

void Operands_Add(Operand *left, Operand *right, SInt16 hint, Operand *dest)
{
    Operand *swap;
    SInt32 addressReg;
    UInt8 resultKind;
    SInt16 highImmediate;

    if (left->kind == OpndType_Symbol || left->kind == OpndType_IndirectSymbol)
        Operands_Normalize(left);
    if (right->kind == OpndType_Symbol || right->kind == OpndType_IndirectSymbol)
        Operands_Normalize(right);

    switch (left->kind * 11 + right->kind) {
        case 0:
            dest->kind = OpndType_GPR_Indexed;
            dest->reg = left->reg;
            dest->secondary_reg = right->reg;
            break;

        case 12:
            if (left->displacement + right->displacement == (SInt16)(left->displacement + right->displacement) &&
                (left->object == NULL || right->object == NULL)) {
                right->displacement += left->displacement;
                if (right->object == NULL)
                    right->object = left->object;
            } else {
                addressReg = Operands_NewReg(hint, right->reg);
                PCodeUtilities_EmitAddress(addressReg, left->reg, left->object, left->displacement);
                left->reg = addressReg;
            }
        case 1:
            swap = left;
            left = right;
            right = swap;
        case 11:
            if (IS_FRAME_REGISTER(left->reg)) {
                dest->kind = OpndType_GPR_Indexed;
                dest->reg = Operands_NewReg(hint, right->reg);
                dest->secondary_reg = right->reg;
                PCodeUtilities_EmitAddress(dest->reg, left->reg, left->object, left->displacement);
            } else if (IS_FRAME_REGISTER(right->reg)) {
                dest->kind = OpndType_GPR_Indexed;
                dest->reg = Operands_NewReg(hint, left->reg);
                dest->secondary_reg = left->reg;
                PCodeUtilities_EmitAddress(dest->reg, right->reg, left->object, left->displacement);
            } else if (left->object != NULL) {
                dest->kind = OpndType_GPR_Indexed;
                dest->reg = Operands_NewReg(hint, right->reg);
                dest->secondary_reg = right->reg;
                PCodeUtilities_EmitAddress(dest->reg, left->reg, left->object, left->displacement);
            } else {
                dest->kind = OpndType_GPR_ImmOffset;
                dest->reg = Operands_NewReg0(hint);
                dest->displacement = left->displacement;
                dest->object = left->object;
                PCodeUtilities_EmitInstruction(PC_ADD, dest->reg, left->reg, right->reg);
            }
            break;

        case 2:
            swap = left;
            left = right;
            right = swap;
        case 22:
            dest->kind = OpndType_GPR_Indexed;
            dest->reg = left->reg;
            dest->secondary_reg = Operands_NewReg(hint, left->reg);
            PCodeUtilities_EmitInstruction(PC_ADD, dest->secondary_reg, left->secondary_reg, right->reg);
            break;

        case 13:
            swap = left;
            left = right;
            right = swap;
        case 23:
            if (right->object != NULL) {
                dest->kind = OpndType_GPR_Indexed;
                dest->reg = Operands_NewReg(hint, right->reg);
                dest->secondary_reg = USED_GPR_COUNT++;
                PCodeUtilities_EmitInstruction(PC_ADD, dest->reg, left->reg, left->secondary_reg);
                PCodeUtilities_EmitAddress(dest->secondary_reg, right->reg, right->object, right->displacement);
            } else {
                dest->kind = OpndType_GPR_ImmOffset;
                dest->displacement = right->displacement;
                dest->object = right->object;
                dest->reg = Operands_NewReg(hint, right->reg);
                PCodeUtilities_EmitInstruction(PC_ADD, dest->reg, left->reg, left->secondary_reg);
                PCodeUtilities_EmitInstruction(PC_ADD, dest->reg, dest->reg, right->reg);
            }
            break;

        case 24:
            dest->kind = OpndType_GPR_Indexed;
            dest->reg = left->reg;
            dest->secondary_reg = Operands_NewReg(hint, left->secondary_reg);
            PCodeUtilities_EmitInstruction(PC_ADD, dest->secondary_reg, right->reg, right->secondary_reg);
            PCodeUtilities_EmitInstruction(PC_ADD, dest->secondary_reg, dest->secondary_reg, left->secondary_reg);
            break;

        case 15:
            swap = left;
            left = right;
            right = swap;
        case 45:
            if (right->object == NULL) {
                dest->kind = OpndType_GPR_ImmOffset;
                dest->reg = right->reg;
                dest->displacement = right->displacement;
                dest->object = right->object;
                if (dest->displacement + left->immediate == (SInt16)(dest->displacement + left->immediate)) {
                    dest->displacement += left->immediate;
                } else {
                    dest->reg = Operands_NewReg0(hint);
                    if ((SInt16)((left->immediate >> 16) + ((left->immediate >> 15) & 1)) == 0) {
                        PCodeUtilities_EmitInstruction(PC_ADDI, dest->reg, right->reg, 0, (SInt16)left->immediate);
                    } else {
                        highImmediate = (left->immediate >> 16) + ((left->immediate >> 15) & 1);
                        PCodeUtilities_EmitInstruction(PC_ADDIS, dest->reg, right->reg, 0, highImmediate);
                        if (dest->displacement + (SInt16)left->immediate ==
                            (SInt16)(dest->displacement + (SInt16)left->immediate))
                            dest->displacement += (SInt16)left->immediate;
                        else
                            PCodeUtilities_EmitInstruction(PC_ADDI, dest->reg, dest->reg, 0, (SInt16)left->immediate);
                    }
                }
                break;
            }
#if VERSION >= VERSION_GC_1_3
            if (right->object->datatype == DLOCAL &&
                can_add_displ_to_local(right->object, right->displacement + left->immediate)) {
#else
            if (right->object->datatype == DLOCAL) {
#endif
                dest->kind = OpndType_GPR_ImmOffset;
                dest->object = right->object;
                dest->reg = right->reg;
                dest->displacement = (SInt16)(right->displacement + left->immediate);
                break;
            }
            dest->reg = Operands_NewReg0(hint);
            PCodeUtilities_EmitAddress(dest->reg, right->reg, right->object, right->displacement);
            right->kind = OpndType_GPR;
            right->reg = dest->reg;
            swap = left;
            left = right;
            right = swap;
        case 4:
            swap = left;
            left = right;
            right = swap;
        case 44:
            if ((SInt16)left->immediate != 0)
                resultKind = OpndType_GPR_ImmOffset;
            else
                resultKind = OpndType_GPR;
            dest->kind = resultKind;
            dest->displacement = (SInt16)left->immediate;
            dest->object = NULL;
            if (left->immediate == (SInt16)left->immediate) {
                dest->reg = right->reg;
            } else {
                dest->reg = Operands_NewReg0(hint);
                highImmediate = (left->immediate >> 16) + ((left->immediate >> 15) & 1);
                PCodeUtilities_EmitInstruction(PC_ADDIS, dest->reg, right->reg, 0, highImmediate);
            }
            break;

        case 26:
            swap = left;
            left = right;
            right = swap;
        case 46:
            dest->kind = OpndType_GPR_Indexed;
            dest->reg = right->reg;
            dest->secondary_reg = Operands_NewReg(hint, right->reg);
            if ((SInt16)((left->immediate >> 16) + ((left->immediate >> 15) & 1)) == 0) {
                PCodeUtilities_EmitInstruction(PC_ADDI, dest->secondary_reg, right->secondary_reg, 0,
                                               (SInt16)left->immediate);
            } else {
                highImmediate = (left->immediate >> 16) + ((left->immediate >> 15) & 1);
                PCodeUtilities_EmitInstruction(PC_ADDIS, dest->secondary_reg, right->secondary_reg, 0, highImmediate);
                if ((SInt16)left->immediate != 0)
                    PCodeUtilities_EmitInstruction(PC_ADDI, dest->secondary_reg, dest->secondary_reg, 0,
                                                   (SInt16)left->immediate);
            }
            break;

        case 48:
            dest->kind = OpndType_Immediate;
            dest->immediate = left->immediate + right->immediate;
            break;

        default:
            CError_FATAL(ASSERT_LINE(362, 417, 415));
            break;
    }
}

void Operands_Normalize(Operand *op)
{
    SInt16 indirect = 0;
    SInt16 frame;
    Object *object = op->object;
#if VERSION == VERSION_GC_1_3
    Operand base;
    Operand displacement;
#endif

    switch (op->kind) {
        case OpndType_IndirectSymbol:
            indirect = 1;
        case OpndType_Symbol:
            if (object->datatype == DLOCAL) {
#if VERSION >= VERSION_GC_1_3
                if (!local_is_16bit_offset(object)) {
                    frame = USED_GPR_COUNT++;
                    PCodeUtilities_MakeInstructionWithObject(frame, local_base_register(object), object, 0, 1);
                    op->kind = OpndType_GPR_ImmOffset;
                    op->reg = frame;
                    op->object = object;
                } else {
                    op->kind = OpndType_GPR_ImmOffset;
                    op->reg = local_base_register(object);
                    op->object = object;
                }
#else
                op->kind = OpndType_GPR_ImmOffset;
                op->reg = stack_base_reg;
                op->object = object;
#endif
            } else if (object->datatype == DABSOLUTE) {
                UInt32 address = object->u.data.u.intconst.hi;
                if (address == (SInt16)address) {
                    op->reg = 0;
#if VERSION >= VERSION_GC_1_3
                    op->displacement = object->u.data.u.intconst.hi;
#endif
                } else {
                    PCodeUtilities_EmitInstruction(PC_LIS, op->reg = USED_GPR_COUNT++, 0,
                                                   (SInt16)((address >> 16) + ((address >> 15) & 1)));
#if VERSION >= VERSION_GC_1_3
                    op->displacement = (SInt16)object->u.data.u.intconst.hi;
#endif
                }
#if VERSION < VERSION_GC_1_3
                op->displacement = object->u.data.u.intconst.hi;
#endif
                op->object = object;
                op->kind = OpndType_GPR_ImmOffset;
            } else {
#if VERSION >= VERSION_GC_1_3
                if (fn_004e0740(object)) {
#if VERSION >= VERSION_GC_2_7
                    frame = fn_004d1140(object);
#else
                    memclrw(&displacement, sizeof(Operand));
                    memclrw(&base, sizeof(Operand));
                    base.reg = Registers_GetInfoGC27(object->dwarfLinks.toc)->reg;
                    base.kind = OpndType_GPR_ImmOffset;
                    base.displacement = 0;
                    displacement.kind = OpndType_Immediate;
                    displacement.immediate = fn_004d0190(object);
                    Operands_Add(&base, &displacement, 0, op);
                    frame = op->reg;
#endif
                } else {
#endif
                    frame = ObjGen_PPC_EABI_MapObjectSectionCode(object);
                    if (!PCodeUtilities_Require(object)) {
                        SInt16 addressReg = USED_GPR_COUNT++;
                        SInt16 resultReg = USED_GPR_COUNT++;
                        PCodeUtilities_MakeInstructionWithObject(addressReg, 0, object, 0, 1);
                        PCodeUtilities_CreateInstructionWithObject(resultReg, addressReg, object, 0, 1);
                        frame = resultReg;
                        op->object = NULL;
                    } else if (frame == 0) {
                        frame = USED_GPR_COUNT++;
                        PCodeUtilities_EmitAddress(frame, 0, object, 0);
                        op->object = NULL;
                    }
#if VERSION >= VERSION_GC_1_3
                }
#endif
                op->kind = OpndType_GPR_ImmOffset;
                op->reg = frame;
            }
            if (indirect) {
                if (op->kind == OpndType_GPR_ImmOffset)
                    op->kind = OpndType_IndirectGPR_ImmOffset;
                else
                    CError_FATAL(ASSERT_LINE(456, 564, 518));
            }
            break;
        case OpndType_GPR:
        case OpndType_GPR_ImmOffset:
        case OpndType_GPR_Indexed:
        case OpndType_GPRPair:
        case OpndType_Immediate:
        case OpndType_VR:
        case OpndType_CRField:
        case OpndType_IndirectGPR_ImmOffset:
        case OpndType_IndirectGPR_Indexed:
            break;
        default:
            CError_FATAL(ASSERT_LINE(474, 582, 536));
    }
}

void Operands_ForceGPR(Operand *node, Type *type, SInt16 reg)
{
    SInt16 targetReg;
    SInt16 highReg;
    int value;

    if (IS_GPR_PAIR_TYPE(type)) {
        Operands_ForceGPRPair(node, type, reg, 0);
        return;
    }

    Operands_Normalize(node);

    switch (node->kind) {
        case OpndType_GPRPair:
            return;
        case OpndType_GPR:
            return;
        case OpndType_GPR_ImmOffset:
            targetReg = reg ? reg : USED_GPR_COUNT++;
            PCodeUtilities_EmitAddress(targetReg, node->reg, node->object, node->displacement);
            break;
        case OpndType_GPR_Indexed:
            targetReg = reg ? reg : USED_GPR_COUNT++;
            PCodeUtilities_EmitInstruction(PC_ADD, targetReg, node->reg, node->secondary_reg);
            break;
        case OpndType_Immediate:
            targetReg = reg ? reg : USED_GPR_COUNT++;
            value = node->immediate;
            if (value == (SInt16)value) {
                PCodeUtilities_EmitInstruction(PC_LI, targetReg, value);
            } else {
                highReg = targetReg;
                if (copts.deleteDeadInstructions > 1 && (SInt16)value != 0)
                    highReg = USED_GPR_COUNT++;
                PCodeUtilities_EmitInstruction(PC_LIS, highReg, 0, (SInt16)((value >> 16) + ((value >> 15) & 1)));
                if ((SInt16)value != 0)
                    PCodeUtilities_EmitInstruction(PC_ADDI, targetReg, highReg, 0, (SInt16)value);
            }
            break;
        case OpndType_IndirectGPR_ImmOffset:
            targetReg = reg ? reg : USED_GPR_COUNT++;
            emit_opcode_with_base_offset(Operands_GetOpcode(type, PC_LWZ, ASSERT_LINE(548, 681, 635)), targetReg,
                                         node->reg, node->object, node->displacement);
            Operands_AllocateGPR(node->flags);
            break;
        case OpndType_IndirectGPR_Indexed:
            targetReg = reg ? reg : USED_GPR_COUNT++;
            PCodeUtilities_EmitInstruction(Operands_GetOpcode(type, PC_LWZX, ASSERT_LINE(570, 725, 679)), targetReg,
                                           node->reg, node->secondary_reg);
            Operands_AllocateGPR(node->flags);
            break;
        case OpndType_CRField: {
            SInt16 invert = 0;
            SInt32 bitOffset = 0;
            SInt16 bitIndex;

            targetReg = reg ? reg : USED_GPR_COUNT++;
            PCodeUtilities_EmitInstruction(PC_MFCR, targetReg);
            switch (node->secondary_reg) {
                case 0x18:
                    invert = 1;
                case 0x17:
                    bitOffset = 2;
                    break;
                case 0x16:
                    invert = 1;
                case 0x13:
                    bitOffset = 0;
                    break;
                case 0x15:
                    invert = 1;
                case 0x14:
                    bitOffset = 1;
                    break;
                default:
                    CError_FATAL(ASSERT_LINE(601, 759, 713));
            }
            bitIndex = node->reg;
            bitIndex <<= 2;
            bitIndex += bitOffset;
#if VERSION >= VERSION_GC_1_3
            PCodeUtilities_EmitInstruction(PC_RLWINM, targetReg, targetReg, (bitIndex + 1) & 31, 0x1f, 0x1f);
#else
            PCodeUtilities_EmitInstruction(PC_RLWINM, targetReg, targetReg, bitIndex + 1, 0x1f, 0x1f);
#endif
            if (invert)
                PCodeUtilities_EmitInstruction(PC_XORI, targetReg, targetReg, 1);
            break;
        }
        default:
            CError_FATAL(ASSERT_LINE(612, 770, 724));
    }

    node->kind = OpndType_GPR;
    node->reg = targetReg;
}

void Operands_ForceGPRPair(Operand *op, Type *type, SInt16 first, SInt16 second)
{
    SInt32 value;
    SInt16 firstRegister;
    SInt16 secondRegister;
    SInt16 targetFirst;
    SInt16 targetSecond;

    secondRegister = -1;

#if VERSION >= VERSION_GC_1_3
    CError_ASSERT(ASSERT_LINE(633, 795, 749), IS_GPR_PAIR_TYPE(type) || (type->type == TYPESTRUCT && type->size == 8));
#else
    CError_ASSERT(633, IS_GPR_PAIR_TYPE(type));
#endif

    Operands_Normalize(op);
    switch (op->kind) {
        case OpndType_GPRPair:
            if (first && !second)
                second = USED_GPR_COUNT++;
            if (second && !first)
                first = USED_GPR_COUNT++;
            if (op->reg != first || op->regHi != second) {
                targetFirst = first ? first : op->reg;
                targetSecond = second ? second : op->regHi;
                if (targetFirst != op->reg) {
                    if (targetFirst == op->regHi) {
                        CError_ASSERT(ASSERT_LINE(657, 819, 773), targetFirst != targetSecond);
                        PCodeUtilities_EmitInstruction(PC_MR, targetSecond, op->regHi);
                        PCodeUtilities_EmitInstruction(PC_MR, targetFirst, op->reg);
                    } else {
                        PCodeUtilities_EmitInstruction(PC_MR, targetFirst, op->reg);
                        if (op->regHi != targetSecond)
                            PCodeUtilities_EmitInstruction(PC_MR, targetSecond, op->regHi);
                    }
                } else if (targetSecond != op->regHi) {
                    if (targetSecond == op->reg) {
                        CError_ASSERT(ASSERT_LINE(671, 833, 787), targetFirst != targetSecond);
                        PCodeUtilities_EmitInstruction(PC_MR, targetFirst, op->reg);
                        PCodeUtilities_EmitInstruction(PC_MR, targetSecond, op->regHi);
                    } else {
                        PCodeUtilities_EmitInstruction(PC_MR, targetSecond, op->regHi);
                        if (op->reg != targetFirst)
                            PCodeUtilities_EmitInstruction(PC_MR, targetFirst, op->reg);
                    }
                }
            }
            firstRegister = op->reg;
            secondRegister = op->regHi;
            break;
        case OpndType_GPR:
            CError_FATAL(ASSERT_LINE(688, 850, 804));
            break;
        case OpndType_GPR_ImmOffset:
            CError_FATAL(ASSERT_LINE(691, 853, 807));
            break;
        case OpndType_GPR_Indexed:
            CError_FATAL(ASSERT_LINE(694, 856, 810));
            break;
        case OpndType_Immediate:
            firstRegister = first ? first : USED_GPR_COUNT++;
            value = op->immediate;
            if (value == (SInt16)value) {
                PCodeUtilities_EmitInstruction(PC_LI, firstRegister, value);
            } else {
                targetFirst = firstRegister;
                if (copts.deleteDeadInstructions > 1 && (SInt16)value != 0)
                    targetFirst = USED_GPR_COUNT++;
                PCodeUtilities_EmitInstruction(PC_LIS, targetFirst, 0, (SInt16)((value >> 16) + ((value >> 15) & 1)));
                if ((SInt16)value != 0)
                    PCodeUtilities_EmitInstruction(PC_ADDI, firstRegister, targetFirst, 0, (SInt16)value);
            }
            secondRegister = second ? second : USED_GPR_COUNT++;
            if (is_unsigned(type) || value >= 0)
                PCodeUtilities_EmitInstruction(PC_LI, secondRegister, 0);
            else
                PCodeUtilities_EmitInstruction(PC_LI, secondRegister, -1);
            break;
        case OpndType_IndirectGPR_ImmOffset:
            firstRegister = first ? first : USED_GPR_COUNT++;
            secondRegister = second ? second : USED_GPR_COUNT++;
            if (op->reg == secondRegister) {
                if (op->reg == firstRegister) {
                    CError_FATAL(ASSERT_LINE(726, 888, 842));
                } else {
                    emit_opcode_with_base_offset(PC_LWZ, firstRegister, op->reg, op->object,
                                                 op->displacement + LOW_WORD_OFFSET);
                    Operands_AllocateGPR(op->flags);
                    emit_opcode_with_base_offset(PC_LWZ, secondRegister, op->reg, op->object,
                                                 op->displacement + HIGH_WORD_OFFSET);
                    Operands_AllocateGPR(op->flags);
                }
            } else {
                emit_opcode_with_base_offset(PC_LWZ, secondRegister, op->reg, op->object,
                                             op->displacement + HIGH_WORD_OFFSET);
                Operands_AllocateGPR(op->flags);
                emit_opcode_with_base_offset(PC_LWZ, firstRegister, op->reg, op->object,
                                             op->displacement + LOW_WORD_OFFSET);
                Operands_AllocateGPR(op->flags);
            }
            break;
        case OpndType_IndirectGPR_Indexed:
            firstRegister = first ? first : USED_GPR_COUNT++;
            secondRegister = second ? second : USED_GPR_COUNT++;
            PCodeUtilities_EmitInstruction(PC_ADD, firstRegister, op->reg, op->secondary_reg);
            emit_opcode_with_base_offset(PC_LWZ, secondRegister, firstRegister, NULL, HIGH_WORD_OFFSET);
            Operands_AllocateGPR(op->flags);
            emit_opcode_with_base_offset(PC_LWZ, firstRegister, firstRegister, NULL, LOW_WORD_OFFSET);
            Operands_AllocateGPR(op->flags);
            break;
        default:
            CError_FATAL(ASSERT_LINE(751, 913, 867));
    }

    if (secondRegister == -1) {
        CError_FATAL(ASSERT_LINE(755, 917, 871));
    } else {
        op->kind = OpndType_GPRPair;
        op->reg = firstRegister;
        op->regHi = secondRegister;
    }
}

void Operands_ForceFPR(Operand *operand, Type *type, short requestedReg)
{
    short resultReg;

    if (copts.operandsDebug && IS_SCALAR_FLOAT(type))
        PPCError_FatalError(132);

    Operands_Normalize(operand);
    switch (operand->kind) {
        case OpndType_FPR:
            resultReg = operand->reg;
            break;
        case OpndType_IndirectGPR_ImmOffset:
            resultReg = requestedReg ? requestedReg : USED_FPR_COUNT++;
#if VERSION >= VERSION_GC_1_3
            if (IS_PAIRED_SINGLE(type))
                fn_004ea390(resultReg, operand->reg, operand->object, operand->displacement, 0, 0x390, 1);
            else
#endif
                emit_opcode_with_base_offset(type->size == 4 ? PC_LFS : PC_LFD, resultReg, operand->reg,
                                             operand->object, operand->displacement);
            Operands_AllocateGPR(operand->flags);
            break;
        case OpndType_IndirectGPR_Indexed:
            resultReg = requestedReg ? requestedReg : USED_FPR_COUNT++;
#if VERSION >= VERSION_GC_1_3
            if (IS_PAIRED_SINGLE(type))
                PCodeUtilities_EmitInstruction(PC_PSQ_LX, resultReg, operand->reg, operand->secondary_reg, 0, 0x390);
            else
#endif
                PCodeUtilities_EmitInstruction(type->size == 4 ? PC_LFSX : PC_LFDX, resultReg, operand->reg,
                                               operand->secondary_reg);
            Operands_AllocateGPR(operand->flags);
            break;
        default:
            CError_FATAL(ASSERT_LINE(800, 985, 939));
    }
    operand->kind = OpndType_FPR;
    operand->reg = resultReg;
}

void Operands_ForceVR(Operand *operand, Type *type, short targetReg)
{
    short resultReg;
    TypeStruct *vectorType;

    Operands_Normalize(operand);
    switch (operand->kind) {
        case OpndType_VR:
            resultReg = operand->reg;
            break;
        case OpndType_IndirectGPR_ImmOffset:
            resultReg = targetReg ? targetReg : USED_VR_COUNT++;
            emit_opcode_with_base_offset(PC_LVX, resultReg, operand->reg, operand->object, operand->displacement);
            Operands_AllocateGPR(operand->flags);
            break;
        case OpndType_IndirectGPR_Indexed:
            resultReg = targetReg ? targetReg : USED_VR_COUNT++;
            PCodeUtilities_EmitInstruction(PC_LVX, resultReg, operand->reg, operand->secondary_reg);
            Operands_AllocateGPR(operand->flags);
            break;
        case OpndType_Immediate:
            vectorType = TYPE_STRUCT(type);
            resultReg = targetReg ? targetReg : USED_VR_COUNT++;
            switch (vectorType->stype) {
                case IT_WCHAR_T:
                case IT_SHORT:
                case IT_USHORT:
                    PCodeUtilities_EmitInstruction(PC_VSPLTISB, resultReg, operand->immediate);
                    break;
                case IT_INT:
                case IT_UINT:
                case IT_LONG:
                case IT_SHORTDOUBLE:
                    PCodeUtilities_EmitInstruction(PC_VSPLTISH, resultReg, operand->immediate);
                    break;
                case IT_ULONG:
                case IT_LONGLONG:
                case IT_ULONGLONG:
                case IT_FLOAT:
                    PCodeUtilities_EmitInstruction(PC_VSPLTISW, resultReg, operand->immediate);
                    break;
                default:
                    CError_FATAL(ASSERT_LINE(863, 1048, 1002));
            }
            operand->kind = OpndType_VR;
            operand->reg = resultReg;
            Operands_AllocateGPR(operand->flags);
            break;
        default:
            CError_FATAL(ASSERT_LINE(873, 1058, 1012));
    }
    operand->kind = OpndType_VR;
    operand->reg = resultReg;
}

#if VERSION >= VERSION_GC_1_3
void Operands_StorePairedSingle(short reg, Operand *op, Type *type)
{
    Operands_Normalize(op);
    if (IS_PAIRED_SINGLE(type)) {
        switch (op->kind) {
            case OpndType_IndirectGPR_ImmOffset:
                fn_004ea390(reg, op->reg, op->object, op->displacement, 0, 0x390, 0);
                Operands_AllocateGPR(op->flags);
                break;
            case OpndType_IndirectGPR_Indexed:
                PCodeUtilities_EmitInstruction(PC_PSQ_STX, reg, op->reg, op->secondary_reg, 0, 0x390);
                Operands_AllocateGPR(op->flags);
                break;
            default:
                CError_FATAL(ASSERT_LINE(0, 1130, 1084));
        }
    } else {
        CError_FATAL(ASSERT_LINE(0, 1135, 1089));
    }
}

#endif
void Operands_EmitTypedGPRMemoryInstruction(short reg, Operand *opnd, Type *type)
{
    short op;

    Operands_Normalize(opnd);
    switch (opnd->kind) {
        case OpndType_IndirectGPR_ImmOffset:
            op = 0x31;
            if (type->type == TYPEINT || type->type == TYPEENUM) {
                switch (type->size) {
                    case 1:
                        op = 0x28;
                        break;
                    case 2:
                        op = 0x2c;
                        break;
                }
            } else if (IS_POINTER_TYPE(type)) {
            } else if (type->type == TYPEMEMBERPOINTER && type->size == 4) {
            } else if (copts.operandsDebug && IS_SCALAR_FLOAT(type) && type->size == 4) {
            } else {
                CError_FATAL(ASSERT_LINE(906, 1165, 1119));
            }
            emit_opcode_with_base_offset(op, reg, opnd->reg, opnd->object, opnd->displacement);
            Operands_AllocateGPR(opnd->flags);
            break;

        case OpndType_IndirectGPR_Indexed:
            op = 0x33;
            if (type->type == TYPEINT || type->type == TYPEENUM) {
                switch (type->size) {
                    case 1:
                        op = 0x2a;
                        break;
                    case 2:
                        op = 0x2e;
                        break;
                }
            } else if (IS_POINTER_TYPE(type)) {
            } else if (type->type == TYPEMEMBERPOINTER && type->size == 4) {
            } else if (copts.operandsDebug && IS_SCALAR_FLOAT(type) && type->size == 4) {
            } else {
                CError_FATAL(ASSERT_LINE(923, 1182, 1136));
            }
            PCodeUtilities_EmitInstruction(op, reg, opnd->reg, opnd->secondary_reg);
            Operands_AllocateGPR(opnd->flags);
            break;

        default:
            CError_FATAL(ASSERT_LINE(928, 1187, 1141));
    }
}

void Operands_StoreGPRPair(SInt16 reg, SInt16 regHi, Operand *op, Type *type)
{
    SInt16 tmp;

    if (!IS_GPR_PAIR_TYPE(type))
        CError_FATAL(ASSERT_LINE(943, 1202, 1156));

    Operands_Normalize(op);

    switch (op->kind) {
        case OpndType_IndirectGPR_ImmOffset:
            emit_opcode_with_base_offset(PC_STW, reg, op->reg, op->object, op->displacement + LOW_WORD_OFFSET);
            Operands_AllocateGPR(op->flags);
            emit_opcode_with_base_offset(PC_STW, regHi, op->reg, op->object, op->displacement + HIGH_WORD_OFFSET);
            Operands_AllocateGPR(op->flags);
            break;
        case OpndType_IndirectGPR_Indexed:
            tmp = USED_GPR_COUNT++;
            PCodeUtilities_EmitInstruction(PC_ADD, tmp, op->reg, op->secondary_reg);
            emit_opcode_with_base_offset(PC_STW, reg, tmp, NULL, LOW_WORD_OFFSET);
            Operands_AllocateGPR(op->flags);
            emit_opcode_with_base_offset(PC_STW, regHi, tmp, NULL, HIGH_WORD_OFFSET);
            Operands_AllocateGPR(op->flags);
            break;
        default:
            CError_FATAL(ASSERT_LINE(963, 1222, 1176));
            break;
    }
}

void Operands_EmitGPRMemoryInstruction(SInt16 reg, Operand *node, Type *type)
{
    SInt16 opcode;

    if (copts.operandsDebug && IS_SCALAR_FLOAT(type))
        PPCError_FatalError(0x84);

    Operands_Normalize(node);

    switch (node->kind) {
        case OpndType_IndirectGPR_ImmOffset:
            if (type->size == 4)
                opcode = 0x96;
            else
                opcode = 0x9a;
            emit_opcode_with_base_offset(opcode, reg, node->reg, node->object, node->displacement);
            Operands_AllocateGPR(node->flags);
            break;
        case OpndType_IndirectGPR_Indexed:
            if (type->size == 4)
                opcode = 0x98;
            else
                opcode = 0x9c;
            PCodeUtilities_EmitInstruction(opcode, reg, node->reg, node->secondary_reg);
            Operands_AllocateGPR(node->flags);
            break;
        default:
            CError_FATAL(ASSERT_LINE(994, 1253, 1207));
            break;
    }
}

void Operands_EmitSTVX(SInt16 reg, Operand *operand, Type *type)
{
    Operands_Normalize(operand);
    switch (operand->kind) {
        case OpndType_IndirectGPR_ImmOffset:
            emit_opcode_with_base_offset(PC_STVX, reg, operand->reg, operand->object, operand->displacement);
            Operands_AllocateGPR(operand->flags);
            break;
        case OpndType_IndirectGPR_Indexed:
            PCodeUtilities_EmitInstruction(PC_STVX, reg, operand->reg, operand->secondary_reg);
            Operands_AllocateGPR(operand->flags);
            break;
        default:
            CError_FATAL(ASSERT_LINE(1018, 1277, 1231));
            break;
    }
}

#if VERSION >= VERSION_GC_1_3
static Boolean last_matches_rlwinm_or_exts(Operand *op, short opcode, short b, short c)
{
    PCodeInstruction *pc;

    if (gCurrentBlock->instruction_count <= 0)
        return 0;

    pc = gCurrentBlock->reverse_instructions;
    if (pc->operandData.args[0].kind != 0 || pc->operandData.args[0].arg != 4 ||
        pc->operandData.args[0].data.reg.reg != op->reg)
        return 0;

    if (pc->opcode != opcode && (opcode != PC_EXTSH || pc->opcode != PC_EXTSB))
        return 0;

    if (opcode == PC_RLWINM) {
        if (pc->operandData.args[2].data.imm.value != 0 || pc->operandData.args[3].data.imm.value != b ||
            pc->operandData.args[4].data.imm.value != c)
            return 0;
    }

    return 1;
}

#endif
void Operands_ExtendGPR(Operand *operand, Type *type, short requestedReg)
{
    int alreadyExtended;
    int resultReg;

    alreadyExtended = operand->kind >= OpndType_IndirectGPR_ImmOffset;
    if (operand->kind != OpndType_GPR)
        Operands_ForceGPR(operand, type, requestedReg);

    switch (type->size) {
        case 1:
            if (is_unsigned(type)) {
                if (alreadyExtended)
                    return;
#if VERSION >= VERSION_GC_1_3
                if (last_matches_rlwinm_or_exts(operand, PC_RLWINM, 24, 31))
                    return;
#endif
                resultReg = requestedReg ? requestedReg : USED_GPR_COUNT++;
                PCodeUtilities_EmitInstruction(PC_RLWINM, resultReg, operand->reg, 0, 24, 31);
            } else {
                resultReg = requestedReg ? requestedReg : USED_GPR_COUNT++;
#if VERSION >= VERSION_GC_1_3
                if (last_matches_rlwinm_or_exts(operand, PC_EXTSB, 0, 0))
                    return;
#endif
                PCodeUtilities_EmitInstruction(PC_EXTSB, resultReg, operand->reg);
            }
            break;
        case 2:
            if (alreadyExtended)
                return;
#if VERSION >= VERSION_GC_1_3
            if (is_unsigned(type)) {
                if (last_matches_rlwinm_or_exts(operand, PC_RLWINM, 16, 31))
                    return;
                resultReg = requestedReg ? requestedReg : USED_GPR_COUNT++;
                PCodeUtilities_EmitInstruction(PC_RLWINM, resultReg, operand->reg, 0, 16, 31);
            } else {
                if (last_matches_rlwinm_or_exts(operand, PC_EXTSH, 0, 0))
                    return;
                resultReg = requestedReg ? requestedReg : USED_GPR_COUNT++;
                PCodeUtilities_EmitInstruction(PC_EXTSH, resultReg, operand->reg);
            }
#else
            resultReg = requestedReg ? requestedReg : USED_GPR_COUNT++;
            if (is_unsigned(type))
                PCodeUtilities_EmitInstruction(PC_RLWINM, resultReg, operand->reg, 0, 16, 31);
            else
                PCodeUtilities_EmitInstruction(PC_EXTSH, resultReg, operand->reg);
#endif
            break;
        default:
            CError_FATAL(ASSERT_LINE(1063, 1383, 1337));
    }

    operand->kind = OpndType_GPR;
    operand->reg = resultReg;
}

#if VERSION >= VERSION_GC_1_3
void extend64(Operand *op, Type *type, short output_reg, short output_regHi)
{
    short regHi;
    short tmp;

    if (op->kind != OpndType_GPR)
        Operands_ForceGPR(op, type, output_reg);

    regHi = output_regHi ? output_regHi : USED_GPR_COUNT++;
    if (regHi == op->reg) {
        tmp = output_reg ? output_reg : USED_GPR_COUNT++;
        PCodeUtilities_EmitInstruction(PC_MR, tmp, op->reg);
        op->reg = tmp;
    }

    if (is_unsigned(type))
        PCodeUtilities_EmitInstruction(PC_LI, regHi, 0);
    else
        PCodeUtilities_EmitInstruction(PC_SRAWI, regHi, op->reg, 31);

    op->kind = OpndType_GPRPair;
    op->regHi = regHi;
}

#endif
#if VERSION >= VERSION_GC_1_3
void Operands_EmitOpcodeWithObjectBaseOffset(short dest, Type *type, Float *data)
{
    Object *object;
    Operand op;
    Operand base;
    Operand displacement;
    SInt32 offset = 0;

    memclrw(&op, sizeof(Operand));
    object = TOC_GetFloatObject(type, data);
    symbol_operand(&op, object);

    if (offset) {
        base = op;
        memclrw(&displacement, sizeof(Operand));
        displacement.kind = OpndType_Immediate;
        displacement.immediate = offset;
        if (base.kind != OpndType_GPR)
            Operands_ForceGPR(&base, TYPE(&void_ptr), 0);
        Operands_Add(&base, &displacement, 0, &op);
    }

    Operands_MakeIndirect(&op, NULL);
    if (op.kind != OpndType_FPR)
        Operands_ForceFPR(&op, type, dest);
}

void Operands_ConvertSignedIntegerToFloat(Operand *operand, char subtract, short resultReg)
{
    Float constant;
    Operand temp;
    int constantReg;
    int tmpReg;
    int workReg;
    int outputReg;
    int opcode;

    symbol_operand(&temp, CodeGen_AllocateTemporaryObject(TYPE(&stdouble)));
    Operands_Normalize(&temp);
    constant = data_0055e9e8;

    Operands_EmitOpcodeWithObjectBaseOffset(constantReg = USED_FPR_COUNT++, TYPE(&stdouble), &constant);

    tmpReg = USED_GPR_COUNT++;
    PCodeUtilities_EmitInstruction(PC_XORIS, tmpReg, operand->reg, 0x8000);
    emit_opcode_with_base_offset(PC_STW, tmpReg, temp.reg, temp.object, low_offset);

    PCodeUtilities_EmitInstruction(PC_LIS, tmpReg = USED_GPR_COUNT++, 0, 0x4330);
    emit_opcode_with_base_offset(PC_STW, tmpReg, temp.reg, temp.object, high_offset);

    emit_opcode_with_base_offset(PC_LFD, workReg = USED_FPR_COUNT++, temp.reg, temp.object, 0);

    outputReg = resultReg ? resultReg : USED_FPR_COUNT++;
    if (subtract != 0)
        opcode = PC_FSUBS;
    else
        opcode = PC_FSUB;
    PCodeUtilities_EmitInstruction(opcode, outputReg, workReg, constantReg);

    operand->kind = OpndType_FPR;
    operand->reg = outputReg;
}

void Operands_ConvertIntegerToFloat(Operand *result, Boolean useOpcodeA5, SInt16 requestedRegister)
{
    Float constant;
    Operand temp;
    int constantReg;
    int tmpReg;
    int workReg;
    int outputReg;
    int opcode;

    symbol_operand(&temp, CodeGen_AllocateTemporaryObject(TYPE(&stdouble)));
    Operands_Normalize(&temp);
    constant = data_0055e9f0;

    Operands_EmitOpcodeWithObjectBaseOffset(constantReg = USED_FPR_COUNT++, TYPE(&stdouble), &constant);

    emit_opcode_with_base_offset(PC_STW, result->reg, temp.reg, temp.object, low_offset);

    PCodeUtilities_EmitInstruction(PC_LIS, tmpReg = USED_GPR_COUNT++, 0, 0x4330);
    emit_opcode_with_base_offset(PC_STW, tmpReg, temp.reg, temp.object, high_offset);

    emit_opcode_with_base_offset(PC_LFD, workReg = USED_FPR_COUNT++, temp.reg, temp.object, 0);

    outputReg = requestedRegister ? requestedRegister : USED_FPR_COUNT++;
    if (useOpcodeA5 != 0)
        opcode = PC_FSUBS;
    else
        opcode = PC_FSUB;
    PCodeUtilities_EmitInstruction(opcode, outputReg, workReg, constantReg);

    result->kind = OpndType_FPR;
    result->reg = outputReg;
}

void Operands_ConvertFloatToInteger(Operand *operand, SInt16 reg)
{
    Operand temp;
    int tmpReg;
    int resultReg;

    symbol_operand(&temp, CodeGen_AllocateTemporaryObject(TYPE(&stdouble)));
    Operands_Normalize(&temp);

    tmpReg = USED_FPR_COUNT++;
    PCodeUtilities_EmitInstruction(PC_FCTIWZ, tmpReg, operand->reg);
    emit_opcode_with_base_offset(PC_STFD, tmpReg, temp.reg, temp.object, 0);

    resultReg = reg ? reg : USED_GPR_COUNT++;
    emit_opcode_with_base_offset(PC_LWZ, resultReg, temp.reg, temp.object, low_offset);

    operand->kind = OpndType_GPR;
    operand->reg = resultReg;
}
#else
void Operands_EmitOpcodeWithObjectBaseOffset(short dest, Type *type, Object *obj)
{
    short base;
    PCodeInstruction *highCode;
    PCodeInstruction *lowCode;

    base = 2;
    if (obj->datatype == DDATA && !PCodeUtilities_Require(obj)) {
        base = USED_GPR_COUNT++;
        highCode = PCodeUtilities_MakeInstructionWithObject(base, 0, obj, 0, 1);
        lowCode = PCodeUtilities_CreateInstructionWithObject(base, base, obj, 0, 1);
        if (copts.usedatapool) {
            highCode->operandData.operands[1].flags = 0xb;
            lowCode->operandData.operands[2].flags = 0xa;
        }
        obj = NULL;
    }
    emit_opcode_with_base_offset((type->size == 4) ? 0x8e : 0x92, dest, base, obj, 0);
}

void Operands_ConvertSignedIntegerToFloat(struct Operand *operand, char subtract, short resultReg)
{
    long immediateReg;
    short selectedReg;
    int outputReg;
    int allocatedFPR;
    short constantReg;
    int constantFPR;
    int loadFPR;
    int valueFPR;
    Float conversionConstant;
    short baseReg;
    Object *stackBase;
    PCodeInstruction *firstInfo;
    PCodeInstruction *secondInfo;
    int loadResult;
    Object *object;
    int integerReg;

    stackBase = prelude(&conversionConstant);
    object = TOC_GetFloatObject(TYPE(&stdouble), &conversionConstant);
    allocatedFPR = loadFPR = constantFPR = USED_FPR_COUNT++;
    baseReg = 2;
    if (object->datatype == DDATA && PCodeUtilities_Require(object) == 0) {
        baseReg = USED_GPR_COUNT++;
        firstInfo = PCodeUtilities_MakeInstructionWithObject(baseReg, 0, object, 0, 1);
        secondInfo = PCodeUtilities_CreateInstructionWithObject(baseReg, baseReg, object, 0, 1);
        if (copts.usedatapool != 0) {
            firstInfo->operandData.operands[1].flags = 11;
            secondInfo->operandData.operands[2].flags = 10;
        }
        object = NULL;
    }
    emit_opcode_with_base_offset(stdouble.size == 4 ? 142 : 146, loadFPR, baseReg, object, 0);
    integerReg = USED_GPR_COUNT++;
    PCodeUtilities_EmitInstruction(PC_XORIS, integerReg, operand->reg, 32768);
    emit_opcode_with_base_offset(PC_STW, integerReg, stack_base_reg, stackBase, low_word_offset);
    constantReg = USED_GPR_COUNT++;
    immediateReg = constantReg;
    PCodeUtilities_EmitInstruction(PC_LIS, immediateReg, 0, 17200);
    emit_opcode_with_base_offset(PC_STW, immediateReg, stack_base_reg, stackBase, high_word_offset);
    emit_opcode_with_base_offset(PC_LFD, loadResult = valueFPR = USED_FPR_COUNT++, stack_base_reg, stackBase, 0);
    if (resultReg)
        selectedReg = resultReg;
    else
        selectedReg = USED_FPR_COUNT++;
    outputReg = selectedReg;
    PCodeUtilities_EmitInstruction(subtract != 0 ? 165 : 164, outputReg, valueFPR, constantFPR);
    operand->kind = OpndType_FPR;
    operand->reg = outputReg;
}

void Operands_ConvertIntegerToFloat(struct Operand *result, Boolean useOpcodeA5, SInt16 requestedRegister)
{
    Object *storage;
    Float block;
    SInt16 baseRegister;
    SInt32 integerRegister;
    SInt32 loadedRegister;
    PCodeInstruction *firstInstruction;
    Object *operand;
    PCodeInstruction *secondInstruction;
    SInt32 constantRegister;
    SInt32 memoryRegister;
    SInt32 resultRegister;
    storage = start(&block);
    operand = TOC_GetFloatObject(TYPE(&stdouble), &block);
    memoryRegister = constantRegister = USED_FPR_COUNT++;
    baseRegister = 2;
    if (operand->datatype == DDATA && PCodeUtilities_Require(operand) == 0) {
        baseRegister = USED_GPR_COUNT++;
        firstInstruction = PCodeUtilities_MakeInstructionWithObject(baseRegister, 0, operand, 0, 1);
        secondInstruction = PCodeUtilities_CreateInstructionWithObject(baseRegister, baseRegister, operand, 0, 1);
        if (copts.usedatapool != 0) {
            firstInstruction->operandData.operands[1].flags = 0xb;
            secondInstruction->operandData.operands[2].flags = 0xa;
        }
        operand = NULL;
    }
    emit_opcode_with_base_offset(stdouble.size == 4 ? 0x8e : 0x92, memoryRegister, baseRegister, operand, 0);
    emit_opcode_with_base_offset(PC_STW, result->reg, stack_base_reg, storage, low_word_offset);
    integerRegister = gpr();
    PCodeUtilities_EmitInstruction(PC_LIS, integerRegister, 0, 0x4330);
    emit_opcode_with_base_offset(PC_STW, integerRegister, stack_base_reg, storage, high_word_offset);
    loadedRegister = fpr(storage);
    resultRegister = requestedRegister != 0 ? requestedRegister : USED_FPR_COUNT++;
    PCodeUtilities_EmitInstruction(useOpcodeA5 ? 0xa5 : 0xa4, resultRegister, loadedRegister, constantRegister);
    result->kind = OpndType_FPR;
    result->reg = resultRegister;
}

void Operands_ConvertFloatToInteger(Operand *operand, SInt16 reg)
{
    int resultReg;
    Object *temporary;
    int floatReg;

    Type *type = (Type *)&stdouble;
    temporary = CodeGen_AllocateTemporaryObject(type);
    floatReg = USED_FPR_COUNT++;
    PCodeUtilities_EmitInstruction(PC_FCTIWZ, floatReg, operand->reg);
    emit_opcode_with_base_offset(PC_STFD, floatReg, stack_base_reg, temporary, 0);
    resultReg = reg ? reg : USED_GPR_COUNT++;
    emit_opcode_with_base_offset(PC_LWZ, resultReg, stack_base_reg, temporary, low_word_offset);
    operand->kind = OpndType_GPR;
    operand->reg = resultReg;
}

#endif

void Operands_MoveToNewGPR(Operand *op, short outputReg)
{
#if VERSION >= VERSION_GC_1_3
    static UInt32 used_regs[5] = {0, 0, 0, 2, 0};
#endif

    if (op->reg != kRegOne)
        PCodeUtilities_EmitInstruction(PC_FMR, 1, op->reg);
#if VERSION >= VERSION_GC_1_3
    branch_subroutine(data_0058758c, 0, used_regs);
#else
    PCodeUtilities_EmitObjectInstructionWithPayload(data_0058758c, 0, 0, 2, 0);
#endif
    op->kind = OpndType_GPR;
    op->reg = USED_GPR_COUNT++;
    PCodeUtilities_EmitInstruction(PC_MR, op->reg, 3);
}

void Operands_ExtractBitfield(Operand *operand, TypeBitfield *tbitfield, SInt16 reg, Operand *result)
{
#if VERSION >= VERSION_GC_1_3
    int shift;
    int bitlength;
    int tmpReg;
    int regno;
    TypeBitfield reversedType;

    bitlength = tbitfield->bitlength;
    regno = reg ? reg : USED_GPR_COUNT++;
    if (copts.littleendian) {
        reversedType = *tbitfield;
        tbitfield = &reversedType;
        CABI_ReverseBitField(&reversedType);
    }
    shift = tbitfield->offset + (32 - tbitfield->bitfieldtype->size * 8);
    if (is_unsigned(tbitfield->bitfieldtype)) {
        PCodeUtilities_EmitInstruction(PC_RLWINM, regno, operand->reg, (shift + bitlength) & 31, 32 - bitlength, 31);
    } else if (shift == 0) {
        PCodeUtilities_EmitInstruction(PC_SRAWI, regno, operand->reg, 32 - bitlength);
    } else {
        tmpReg = USED_GPR_COUNT++;
        PCodeUtilities_EmitInstruction(PC_RLWINM, tmpReg, operand->reg, shift & 31, 0, bitlength);
        PCodeUtilities_EmitInstruction(PC_SRAWI, regno, tmpReg, 32 - bitlength);
    }
#else
    SInt32 shift;
    SInt32 bitlength;
    SInt32 regno;
    TypeBitfield reversedType;
    SInt16 resultReg;

    shift = 0x20 - tbitfield->bitfieldtype->size * 8 + tbitfield->offset;
    bitlength = tbitfield->bitlength;
    if (reg != 0) {
        resultReg = reg;
    } else {
        resultReg = USED_GPR_COUNT;
        USED_GPR_COUNT++;
    }
    regno = resultReg;
    if (copts.littleendian != 0) {
        reversedType = *tbitfield;
        tbitfield = &reversedType;
        CABI_ReverseBitField(&reversedType);
        shift = 0x20 - reversedType.bitfieldtype->size * 8 + reversedType.offset;
    }
    if (is_unsigned(tbitfield->bitfieldtype)) {
        PCodeUtilities_EmitInstruction(PC_RLWINM, regno, operand->reg, shift + bitlength, 0x20 - bitlength, 0x1f);
    } else {
        if (shift == 0) {
            PCodeUtilities_EmitInstruction(PC_SRAWI, regno, operand->reg, 0x20 - bitlength);
        } else {
            PCodeUtilities_EmitInstruction(PC_RLWINM, regno, operand->reg, shift, 0, bitlength);
            PCodeUtilities_EmitInstruction(PC_SRAWI, regno, regno, 0x20 - bitlength);
        }
    }
#endif
    result->kind = OpndType_GPR;
    result->reg = regno;
}

unsigned int Operands_InsertBitField(unsigned short reg, Operand *operand, TypeBitfield *record)
{
    TypeBitfield adjusted;
    long shift;
    int end;
    int width;

    shift = 32;
    shift -= record->bitfieldtype->size << 3;
    shift += record->offset;
    width = record->bitlength;
    if (copts.littleendian != 0) {
        adjusted = *record;
        CABI_ReverseBitField(&adjusted);
        shift = 32 - (adjusted.bitfieldtype->size << 3) + adjusted.offset;
    }
    end = shift + width;
    return (unsigned int)PCodeUtilities_EmitInstruction(PC_RLWIMI, operand->reg, (short)reg, 32 - end, shift, end - 1);
}

void Operands_EmitAddress(SInt16 reg, Operand *operand)
{
    Operands_Normalize(operand);
    if (operand->kind == OpndType_IndirectGPR_ImmOffset) {
        if (!operand->displacement && !operand->object) {
            if (operand->reg != reg)
                PCodeUtilities_EmitInstruction(PC_MR, reg, operand->reg);
        } else {
            PCodeUtilities_EmitAddress(reg, operand->reg, operand->object, (SInt16)operand->displacement);
        }
    } else if (operand->kind == OpndType_IndirectGPR_Indexed) {
        PCodeUtilities_EmitInstruction(PC_ADD, reg, operand->reg, operand->secondary_reg);
    } else {
        CError_FATAL(ASSERT_LINE(1369, 1843, 1797));
    }
}

int fn_0049f630(ENode *expr)
{
    while (expr->type == EFORCELOAD || expr->type == ETYPCON || expr->type == ECOMMA) {
        if (!(expr->rtype->type == TYPEINT || expr->rtype->type == TYPEENUM || expr->rtype->type == TYPEPOINTER ||
              (expr->rtype->type == TYPEMEMBERPOINTER && expr->rtype->size == 4)))
            break;
        if (expr->type == ECOMMA)
            expr = expr->data.diadic.right;
        else
            expr = expr->data.monadic;
    }
    if (expr->type >= 0x13 && expr->type <= 0x18)
        return 1;
    return 0;
}

int Operands_IsLogicalExpression(ENode *enode)
{
    UInt8 type;

    while ((type = enode->type) == EFORCELOAD || type == ETYPCON || type == ECOMMA) {
        if (enode->rtype->type == TYPEINT || enode->rtype->type == TYPEENUM || enode->rtype->type == TYPEPOINTER ||
            (enode->rtype->type == TYPEMEMBERPOINTER && enode->rtype->size == 4)) {
            if (type == ECOMMA)
                enode = enode->data.diadic.right;
            else
                enode = enode->data.monadic;
        } else
            break;
    }
    if (type == ELOGNOT || type == ELAND || type == ELOR)
        return 1;
    return 0;
}
