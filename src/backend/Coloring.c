#define CERROR_FILE "Coloring.c"
#include "compiler/common.h"
#include "version.h"
#include "compiler/Coloring.h"
#include "compiler/enode.h"
#include "compiler/objects.h"
#include "compiler/scopes.h"
#include "compiler/types.h"
#include "compiler/CError.h"
#include "compiler/CFunc.h"
#include "compiler/CMangler.h"
#include "compiler/CodeGen.h"
#include "compiler/CompilerTools.h"
#include "compiler/InstrSelection.h"
#include "compiler/InterferenceGraph.h"
#include "compiler/Intrinsics.h"
#include "compiler/PCode.h"
#include "compiler/PCodeListing.h"
#include "compiler/PPCError.h"
#include "compiler/RegisterInfo.h"
#include "compiler/Registers.h"
#include "compiler/Scheduler.h"
#include "compiler/SpillCode.h"
#include "compiler/StackFrameEABI.h"

struct InterferenceNode **gInterferenceGraph;

static short gColoringRegisterCount;

#if VERSION >= VERSION_GC_1_3
void Coloring_MarkSpecialRegisters(enum RegisterClass reg_class)
{
    unsigned int reg;
    ObjectList *list;
    GlobalRegisterVariable *variable;

    if (copts.operandsDebug && reg_class == RegClass_FPR) {
        CError_FATAL(58);
    }
    for (reg = 0; reg < n_real_registers[reg_class]; reg++) {
        gInterferenceGraph[reg]->physical_register = reg;
    }
    for (list = arguments; list != NULL; list = list->next) {
        Object *object = list->object;
        VarInfoGC27 *info = Registers_GetInfoGC27(object);

        if ((info->flags & VarInfoFlag_HasRegister) && info->rclass == reg_class) {
            gInterferenceGraph[info->reg]->object = object;
            if (info->flags & VarInfoFlag_RegisterPair) {
                gInterferenceGraph[info->reg]->flags |= Interference_FirstOfPair;
                gInterferenceGraph[info->regHi]->flags |= Interference_SecondOfPair;
                gInterferenceGraph[info->regHi]->object = object;
            }
        }
    }
    for (list = locals; list != NULL; list = list->next) {
        Object *object = list->object;
        VarInfoGC27 *info = Registers_GetInfoGC27(object);

        if ((info->flags & VarInfoFlag_HasRegister) && info->rclass == reg_class) {
            gInterferenceGraph[info->reg]->object = object;
            if (info->flags & VarInfoFlag_RegisterPair) {
                gInterferenceGraph[info->reg]->flags |= Interference_FirstOfPair;
                gInterferenceGraph[info->regHi]->flags |= Interference_SecondOfPair;
                gInterferenceGraph[info->regHi]->object = object;
            }
        }
    }
    for (variable = gGlobalRegisterVariables; variable != NULL; variable = variable->next) {
        if (reg_class == variable->rclass) {
            VarInfoGC27 *info = Registers_GetInfoGC27(variable->object);

            if (info->flags & VarInfoFlag_HasRegister) {
                gInterferenceGraph[info->reg]->object = variable->object;
            }
        }
    }
}
#else
void Coloring_SetupGPRs(void)
{
    UInt32 reg;
    ObjectList *entry;
    Object *object;
    VarInfo *info;

    for (reg = 0; reg < 32; ++reg)
        gInterferenceGraph[reg]->physical_register = reg;

    for (entry = arguments; entry != NULL; entry = entry->next) {
        object = entry->object;
        info = Registers_GetInfo(object);
        if (info->reg != 0 && (info->is_fpr == 0 || copts.operandsDebug != 0)) {
            gInterferenceGraph[info->reg]->object = object;
            if (((object->type->type == TYPEINT || object->type->type == TYPEENUM) && object->type->size == 8) ||
                (copts.operandsDebug != 0 && object->type->type == TYPEFLOAT && object->type->size != 4)) {
                gInterferenceGraph[info->reg]->flags |= 0x20;
                gInterferenceGraph[info->regHi]->flags |= 0x10;
                gInterferenceGraph[info->regHi]->object = object;
            }
        }
    }

    for (entry = locals; entry != NULL; entry = entry->next) {
        object = entry->object;
        info = Registers_GetInfo(object);
        if (info->reg != 0 && (info->is_fpr == 0 || copts.operandsDebug != 0)) {
            gInterferenceGraph[info->reg]->object = object;
            if (((object->type->type == TYPEINT || object->type->type == TYPEENUM) && object->type->size == 8) ||
                (copts.operandsDebug != 0 && object->type->type == TYPEFLOAT && object->type->size != 4)) {
                gInterferenceGraph[info->reg]->flags |= 0x20;
                gInterferenceGraph[info->regHi]->flags |= 0x10;
                gInterferenceGraph[info->regHi]->object = object;
            }
        }
    }
}

void Coloring_SetupFPRs(void)
{
    ObjectList *item;
    unsigned int reg;

    if (copts.operandsDebug) {
        CError_FATAL(132);
    }
    for (reg = 0; reg < 32; reg++) {
        gInterferenceGraph[reg]->physical_register = (short)reg;
    }
    for (item = arguments; item != NULL; item = item->next) {
        Object *object;
        VarInfo *info;

        object = item->object;
        info = Registers_GetInfo(object);
        if (info->reg != 0 && info->is_fpr) {
            gInterferenceGraph[info->reg]->object = object;
        }
    }
    for (item = locals; item != NULL; item = item->next) {
        Object *object;
        VarInfo *info;

        object = item->object;
        info = Registers_GetInfo(object);
        if (info->reg != 0 && info->is_fpr) {
            gInterferenceGraph[info->reg]->object = object;
        }
    }
}

void Coloring_SetupVRs(void)
{
    UInt32 i;
    ObjectList *list;

    for (i = 0; i < 0x20; i++)
        gInterferenceGraph[i]->physical_register = (SInt16)i;

    for (list = arguments; list != NULL; list = list->next) {
        Object *obj = list->object;
        VarInfo *info = Registers_GetInfo(obj);
        if (info->reg != 0 && info->is_vector != 0)
            gInterferenceGraph[info->reg]->object = obj;
    }

    for (list = locals; list != NULL; list = list->next) {
        Object *obj = list->object;
        VarInfo *info = Registers_GetInfo(obj);
        if (info->reg != 0 && info->is_vector != 0)
            gInterferenceGraph[info->reg]->object = obj;
    }
}
#endif

#if VERSION >= VERSION_GC_1_3
InterferenceNode *Coloring_SimplifyGraph(void)
{
    int availableRegs;
    InterferenceNode *spilledNodes;
    InterferenceNode *pushedNodes;
    InterferenceNode *best;
    InterferenceNode *node;
    UInt32 j;
    UInt32 i;
    int flag;
    float bestScore;
    float score;

    availableRegs = available_registers(coloring_class);
    pushedNodes = NULL;

    do {
        spilledNodes = NULL;
        flag = 0;
        for (i = n_real_registers[coloring_class]; i < used_virtual_registers[coloring_class]; i++) {
            node = gInterferenceGraph[i];
            if (!(node->flags & (Interference_Simplified | Interference_Coalesced))) {
                if (node->degree < availableRegs) {
                    for (j = 0; j < node->neighbor_count; j++)
                        gInterferenceGraph[node->neighbors[j]]->degree--;
                    node->flags |= Interference_Simplified;
                    node->next = pushedNodes;
                    pushedNodes = node;
                    flag = 1;
                } else {
                    node->next = spilledNodes;
                    spilledNodes = node;
                }
            }
        }
    } while (flag);

    if (spilledNodes)
        estimatespillcosts();

    while (spilledNodes) {
        best = spilledNodes;
        bestScore = (spilledNodes->virtual_register >= gColoringRegisterCount)
                        ? 3.40282347e+38f
                        : ((float)spilledNodes->spill_cost / (float)spilledNodes->degree);

        for (node = spilledNodes->next; node; node = node->next) {
            score = (node->virtual_register >= gColoringRegisterCount)
                        ? 3.40282347e+38f
                        : ((float)node->spill_cost / (float)node->degree);
            if (score < bestScore) {
                best = node;
                bestScore = score;
            }
        }

        for (i = 0; i < best->neighbor_count; i++)
            gInterferenceGraph[best->neighbors[i]]->degree--;

        best->flags |= Interference_Simplified;
        best->next = pushedNodes;
        pushedNodes = best;

        do {
            spilledNodes = NULL;
            flag = 0;
            for (i = n_real_registers[coloring_class]; i < used_virtual_registers[coloring_class]; i++) {
                node = gInterferenceGraph[i];
                if (!(node->flags & (Interference_Simplified | Interference_Coalesced))) {
                    if (node->degree < availableRegs) {
                        for (j = 0; j < node->neighbor_count; j++)
                            gInterferenceGraph[node->neighbors[j]]->degree--;
                        node->flags |= Interference_Simplified;
                        node->next = pushedNodes;
                        pushedNodes = node;
                        flag = 1;
                    } else {
                        node->next = spilledNodes;
                        spilledNodes = node;
                    }
                }
            }
        } while (flag);
    }

    return pushedNodes;
}

int Coloring_SelectColors(InterferenceNode *node)
{
    UInt32 volatileRegs;
    int result;
    InterferenceNode *otherNode;
    int reg;
    UInt32 workingMask;
    int i;
    short *array;

    result = 1;

    reset_nonvolatile_registers(coloring_class);
    volatileRegs = volatile_registers(coloring_class);

    while (node) {
        workingMask = volatileRegs;
        for (array = node->neighbors, i = 0; i < node->neighbor_count; i++) {
            otherNode = gInterferenceGraph[*(array++)];
            if (otherNode->physical_register != -1 && otherNode->physical_register < n_real_registers[coloring_class])
                workingMask &= ~(1 << otherNode->physical_register);
        }

        if (workingMask) {
            for (i = 0; i < n_real_registers[coloring_class]; i++) {
                if (workingMask & (1 << i)) {
                    node->physical_register = i;
                    break;
                }
            }
        } else {
            reg = obtain_nonvolatile_register(coloring_class);
            if (reg != -1) {
                volatileRegs |= 1 << (node->physical_register = reg);
            } else {
                if (fn_004d0c40(node->object))
                    CError_FATAL(278);
                node->flags |= Interference_Spilled;
                result = 0;
            }
        }

        node = node->next;
    }

    return result;
}

void Coloring_CommitAssignments(void)
{
    PCodeBlock *block;
    PCodeInstruction *instr;
    PCodeArg *op;
    UInt32 i;
    InterferenceNode *node;
    int reg;

    for (block = gPCodeBlocks; block; block = block->next) {
        for (instr = block->instructions; instr; instr = instr->next) {
            op = instr->operandData.args;
            i = instr->operand_count;
            while (i--) {
                if (PC_OP_IS_ANY_REGISTER(op, coloring_class))
                    op->data.reg.reg = gInterferenceGraph[op->data.reg.reg]->physical_register;
                op++;
            }

            if ((instr->flags & fIsMove) && instr->operandData.args[1].arg == coloring_class &&
                instr->operandData.args[1].data.reg.reg == instr->operandData.args[0].data.reg.reg)
                PCode_UnlinkInstruction(instr);
        }
    }

    for (i = n_real_registers[coloring_class]; i < used_virtual_registers[coloring_class]; i++) {
        node = gInterferenceGraph[i];
        if (node->object && !(node->flags & Interference_Spilled)) {
            if (node->flags & Interference_Coalesced) {
                reg = node->physical_register;
                while (reg >= n_real_registers[coloring_class]) {
                    reg = gInterferenceGraph[reg]->physical_register;
                    if (reg < 0)
                        break;
                }
                node->physical_register = reg;
            }

            if (node->flags & Interference_SecondOfPair)
                Registers_GetInfoGC27(node->object)->regHi = node->physical_register;
            else
                Registers_GetInfoGC27(node->object)->reg = node->physical_register;
        }
    }
}

void Coloring_AllocateRegisters(Object *function)
{
    enum RegisterClass rclass;
    int flag;

    for (rclass = 0; rclass < RegClassMax; rclass++) {
        coloring_class = rclass;

        if (rclass == RegClass_GPR)
            check_dynamic_aligned_frame();
        else if (rclass == RegClass_FPR && copts.operandsDebug && used_virtual_registers[RegClass_FPR] > 32)
            CError_FATAL(375);

        if (used_virtual_registers[rclass] > n_real_registers[rclass]) {
            save_before_coloring_nonvolatile_registers(rclass);
            gColoringRegisterCount = used_virtual_registers[rclass];
            if (!available_registers(rclass)) {
                PPCError_ReportError(102, register_class_name[rclass]);
                return;
            }

            flag = 1;
            while (flag && used_virtual_registers[rclass] > n_real_registers[rclass]) {
                SpillCode_BuildInterference(function);
                Coloring_MarkSpecialRegisters(rclass);
                flag = 0;
                if (!Coloring_SelectColors(Coloring_SimplifyGraph()))
                    flag = 1;

                if (flag)
                    InterferenceGraph_SpillRegisters();
                else
                    Coloring_CommitAssignments();
                freeoheap();
            }
        }

        used_virtual_registers[rclass] = n_real_registers[rclass];
    }

    coloring = 0;
}
#else
InterferenceNode *Coloring_SimplifyGraph(int allocation, int register_count, int node_count)
{
    InterferenceNode *remaining;
    InterferenceNode *stack;
    InterferenceNode *node;
    unsigned int neighbor_index;
    InterferenceNode *candidate;
    unsigned int spill_neighbor_index;
    int changed;
    unsigned int node_index;
    InterferenceNode *next_node;
    unsigned int next_neighbor_index;
    unsigned int scan_index;
    int removed;
    int degree;
    stack = NULL;
    do {
        remaining = NULL;
        removed = 0;
        for (scan_index = 32; scan_index < node_count; ++scan_index) {
            node = gInterferenceGraph[scan_index];
            if ((node->flags & 6) == 0) {
                if (node->degree < register_count) {
                    for (neighbor_index = 0; neighbor_index < node->neighbor_count; ++neighbor_index) {
                        gInterferenceGraph[node->neighbors[neighbor_index]]->degree -= 1;
                    }
                    node->flags |= 2;
                    node->next = stack;
                    stack = node;
                    removed = 1;
                } else {
                    node->next = remaining;
                    remaining = node;
                }
            }
        }
    } while (removed != 0);
    if (remaining != NULL) {
        SpillCode_ComputeSpillCosts(allocation);
    }
    while (remaining != NULL) {
        float maxcost = 3.40282347e+38f;
        double best_cost;
        double candidate_cost;
        double cost;
        node = remaining;
        best_cost = 0.0;
        candidate_cost = 0.0;
        if (remaining->virtual_register >= gColoringRegisterCount) {
            cost = maxcost;
        } else {
            degree = remaining->degree;
            cost = (double)remaining->spill_cost / (double)degree;
        }
        candidate = remaining->next;
        best_cost = cost;
        if (candidate != NULL) {
            do {
                if (candidate->virtual_register >= gColoringRegisterCount) {
                    cost = maxcost;
                } else {
                    degree = candidate->degree;
                    cost = (double)candidate->spill_cost / (double)degree;
                }
                candidate_cost = cost;
                if (candidate_cost < best_cost) {
                    node = candidate;
                    best_cost = candidate_cost;
                }
                candidate = candidate->next;
            } while (candidate != NULL);
        }
        for (spill_neighbor_index = 0; spill_neighbor_index < node->neighbor_count; ++spill_neighbor_index) {
            gInterferenceGraph[node->neighbors[spill_neighbor_index]]->degree -= 1;
        }
        node->flags |= 2;
        node->next = stack;
        stack = node;
        do {
            remaining = NULL;
            changed = 0;
            for (node_index = 32; node_index < node_count; ++node_index) {
                next_node = gInterferenceGraph[node_index];
                if ((next_node->flags & 6) == 0) {
                    if (next_node->degree < register_count) {
                        for (next_neighbor_index = 0; next_neighbor_index < next_node->neighbor_count;
                             ++next_neighbor_index) {
                            gInterferenceGraph[next_node->neighbors[next_neighbor_index]]->degree -= 1;
                        }
                        next_node->flags |= 2;
                        changed = 1;
                        next_node->next = stack;
                        stack = next_node;
                    } else {
                        next_node->next = remaining;
                        remaining = next_node;
                    }
                }
            }
        } while (changed != 0);
    }
    return stack;
}

int Coloring_SelectColors(int register_class, InterferenceNode *node)
{
    unsigned int initial_colors;
    int colors;
    int available_colors;
    int neighbor_index;
    short *neighbors;
    InterferenceNode *neighbor;
    int color;
    int additional_color;
    int success = 1;
    if (register_class == 0) {
        Coloring_ResetGPRColors();
    } else if (register_class == 1) {
        Coloring_ResetFPRColors();
    } else {
        Coloring_ResetVRColors();
    }
    if (register_class == 0) {
        initial_colors = Coloring_GPRColorMask();
    } else if (register_class == 1) {
        initial_colors = Coloring_FPRColorMask();
    } else {
        initial_colors = Coloring_VRColorMask();
    }
    colors = initial_colors;
    while (node != NULL) {
        available_colors = colors;
        neighbors = node->neighbors;
        neighbor_index = 0;
        while (neighbor_index < node->neighbor_count) {
            neighbor = gInterferenceGraph[*neighbors++];
            if (neighbor->physical_register != -1 && neighbor->physical_register < 32) {
                available_colors &= ~(1 << neighbor->physical_register);
            }
            neighbor_index++;
        }
        if (available_colors != 0) {
            color = 0;
            do {
                if ((1 << color & available_colors) != 0) {
                    node->physical_register = color;
                    break;
                }
                color++;
            } while (color < 32);
        } else {
            if (register_class == 0) {
                additional_color = Coloring_ClaimGPRColor();
            } else if (register_class == 1) {
                additional_color = Coloring_ClaimFPRColor();
            } else {
                additional_color = Coloring_ClaimVRColor();
            }
            if (additional_color != -1) {
                node->physical_register = additional_color;
                colors |= 1U << node->physical_register;
            } else {
                node->flags |= 1;
                success = 0;
            }
        }
        node = node->next;
    }
    return success;
}

void Coloring_CommitAssignments(int reg_class, int register_count)
{
    PCodeBlock *block;
    PCodeInstruction *instruction;
    InterferenceNode *node;
    VarInfo *info;
    unsigned int reg;
    int color;

    for (block = gPCodeBlocks; block != NULL; block = block->next) {
        for (instruction = block->instructions; instruction != NULL; instruction = instruction->next) {
            PCodeOperand *operand;
            int index;

            operand = instruction->operandData.operands;
            for (index = instruction->operand_count; index--;) {
                if (operand->kind == reg_class) {
                    operand->value.reg = gInterferenceGraph[operand->value.reg]->physical_register;
                }
                operand++;
            }

            if ((instruction->flags & fIsMove) != 0 &&
                instruction->operandData.operands[0].value.reg == instruction->operandData.operands[1].value.reg) {
                PCode_UnlinkInstruction(instruction);
            }
        }
    }

    for (reg = 32; reg < register_count; reg++) {
        node = gInterferenceGraph[reg];
        if (node->object != NULL && (node->flags & Interference_Spilled) == 0) {
            if ((node->flags & Interference_Coalesced) != 0) {
                color = node->physical_register;
                while (color >= 32) {
                    color = gInterferenceGraph[color]->physical_register;
                    if (color < 0) {
                        break;
                    }
                }
                node->physical_register = color;
            }

            if ((node->flags & Interference_SecondOfPair) != 0) {
                info = Registers_GetInfo(node->object);
                info->regHi = node->physical_register;
            } else {
                info = Registers_GetInfo(node->object);
                info->reg = node->physical_register;
            }
        }
    }
}

void Coloring_AllocateRegisters(Object *function)
{
    unsigned int spill;

    Registers_SetupVRs();
    gColoringRegisterCount = gUsedVirtualRegistersVR;
    if (gUsedVirtualRegistersVR > 0x20 && Registers_AvailableVRs() == 0) {
        PPCError_ReportError(0x66, "VR");
        return;
    }
    spill = 1;
    while (spill && gUsedVirtualRegistersVR > 0x20) {
        SpillCode_BuildInterference(function, 9, gUsedVirtualRegistersVR);
        Coloring_SetupVRs();
        spill = 0;
        if (Coloring_SelectColors(9, Coloring_SimplifyGraph(9, Registers_AvailableVRs(), gUsedVirtualRegistersVR)) == 0)
            spill = 1;
        if (spill)
            InterferenceGraph_SpillRegisters(9, gUsedVirtualRegistersVR);
        else
            Coloring_CommitAssignments(9, gUsedVirtualRegistersVR);
        freeoheap();
    }
    StackFrame_CheckAltivec();
    if (copts.debug_listing && gHasAltivecFrame) {
        fn_004c4bd0(COptimizer_GetFunctionObject(function)->name, "AFTER CHECKING FOR ALTIVEC FRAME");
    }
    Registers_SetupGPRs();
    gColoringRegisterCount = gUsedVirtualRegistersGPR;
    if (gUsedVirtualRegistersGPR > 0x20 && Registers_AvailableGPRs() <= 0) {
        PPCError_ReportError(0x66, "GPR");
        return;
    }
    spill = 1;
    while (spill && gUsedVirtualRegistersGPR > 0x20) {
        SpillCode_BuildInterference(function, 0, gUsedVirtualRegistersGPR);
        Coloring_SetupGPRs();
        spill = 0;
        if (Coloring_SelectColors(0, Coloring_SimplifyGraph(0, Registers_AvailableGPRs(), gUsedVirtualRegistersGPR)) ==
            0)
            spill = 1;
        if (spill)
            InterferenceGraph_SpillRegisters(0, gUsedVirtualRegistersGPR);
        else
            Coloring_CommitAssignments(0, gUsedVirtualRegistersGPR);
        freeoheap();
    }
    Registers_SetupFPRs();
    gColoringRegisterCount = gUsedVirtualRegistersFPR;
    if (copts.operandsDebug && gUsedVirtualRegistersFPR > 0x20)
        CError_FATAL(492);
    if (gUsedVirtualRegistersFPR > 0x20 && Registers_AvailableFPRs() <= 0) {
        PPCError_ReportError(0x66, "FPR");
        return;
    }
    spill = 1;
    while (spill && gUsedVirtualRegistersFPR > 0x20) {
        SpillCode_BuildInterference(function, 1, gUsedVirtualRegistersFPR);
        Coloring_SetupFPRs();
        spill = 0;
        if (Coloring_SelectColors(1, Coloring_SimplifyGraph(1, Registers_AvailableFPRs(), gUsedVirtualRegistersFPR)) ==
            0)
            spill = 1;
        if (spill)
            InterferenceGraph_SpillRegisters(1, gUsedVirtualRegistersFPR);
        else
            Coloring_CommitAssignments(1, gUsedVirtualRegistersFPR);
        freeoheap();
    }
    gVirtualRegistersActive = 0;
}
#endif
