#define CERROR_FILE "Scheduler.c"
#include "compiler/common.h"
#include "compiler/Scheduler.h"
#include "compiler/enode.h"
#include "compiler/objects.h"
#include "compiler/scopes.h"
#include "compiler/types.h"
#include "compiler/BE_symbol.h"
#include "compiler/CException.h"
#include "compiler/CExpr2.h"
#include "compiler/CFunc.h"
#include "compiler/CInline.h"
#include "compiler/CPrec.h"
#include "compiler/CPrep.h"
#include "compiler/CTemplateFunc.h"
#include "compiler/CTemplateNew.h"
#include "compiler/CTemplateTools.h"
#include "compiler/CodeGen.h"
#include "compiler/CompilerTools.h"
#include "compiler/DWARF.h"
#include "compiler/IROUseDef.h"
#include "compiler/InlineAsmPPC.h"
#include "compiler/InstrSelection.h"
#include "compiler/InterferenceGraph.h"
#include "compiler/Intrinsics.h"
#include "compiler/IroBitVect.h"
#include "compiler/IroCSE.h"
#include "compiler/IroJump.h"
#include "compiler/IroLoop.h"
#include "compiler/IroVars.h"
#include "compiler/LoopOptimization.h"
#include "compiler/ObjGen_PPC_EABI.h"
#include "compiler/PCode.h"
#include "compiler/PCodeAssembly.h"
#include "compiler/Registers.h"
#include "compiler/Switch.h"
#include "version.h"
#if VERSION >= VERSION_GC_1_3
#include "compiler/Alias.h"
#include "compiler/Coloring.h"
#include "compiler/Registers.h"
#endif

SInt32 gVirtualRegistersActive;

#if VERSION >= VERSION_GC_1_3
static DGNodeList **register_uses[RegClassMax];
static DGNodeList **register_defs[RegClassMax];
static DGNodeList *memory_uses;
static DGNodeList *memory_defs;
static DGNodeList *side_effects;
static DGNodeList *volatile_refs;
static CColoringNode *defaultsuccessor;
static UInt16 criticalpath;
static MachineInfo *MI;

static void initresources(void)
{
    char rclass;
    int i;

    for (rclass = 0; rclass < RegClassMax; rclass++) {
        register_uses[rclass] = oalloc(sizeof(DGNodeList *) * used_virtual_registers[rclass]);
        register_defs[rclass] = oalloc(sizeof(DGNodeList *) * used_virtual_registers[rclass]);
        for (i = 0; i < used_virtual_registers[rclass]; i++)
            register_uses[rclass][i] = register_defs[rclass][i] = NULL;
    }

    memory_uses = memory_defs = NULL;
    side_effects = NULL;
    volatile_refs = NULL;
    criticalpath = 0;
}

static CColoringNode *makedgnode(PCodeInstruction *instr)
{
    CColoringNode *node;

    node = oalloc(sizeof(CColoringNode));
    node->prev = NULL;
    node->next = NULL;
    node->conflicts = NULL;
    node->obj = instr;
    node->latency = node->height = MI->getLatency(instr);
    node->earliestCycle = 0;
    node->latestCycle = 0;
    node->flag = 0;
    return node;
}

static CColoringNode *adddgnode(CColoringNode *head, CColoringNode *node)
{
    if (head)
        head->next = node;
    node->prev = head;
    return node;
}

static CColoringNode *removedgnode(CColoringNode *head, CColoringNode *node)
{
    if (node->next)
        node->next->prev = node->prev;
    else
        head = node->prev;

    if (node->prev)
        node->prev->next = node->next;

    return head;
}

static void addtolist(DGNodeList **list, CColoringNode *node)
{
    DGNodeList *entry = oalloc(sizeof(DGNodeList));
    entry->node = node;
    entry->next = *list;
    *list = entry;
}

static DGNodeList *makedglistnode(CColoringNode *node)
{
    DGNodeList *list = oalloc(sizeof(DGNodeList));
    list->next = NULL;
    list->node = node;
    return list;
}

static void addsuccessor(CColoringNode *a, CColoringNode *b, Boolean flag)
{
    int latency;
    CColoringList *succ;

    if (a == b)
        return;

    if (flag)
        latency = a->latency;
    else
        latency = 0;

    for (succ = a->conflicts; succ; succ = succ->next) {
        if (succ->owner == b) {
            if (succ->value < latency) {
                succ->value = latency;
                if (b->height + succ->value > a->height)
                    a->height = b->height + succ->value;
            }
            return;
        }
    }

    succ = oalloc(sizeof(CColoringList));
    succ->owner = b;
    succ->next = a->conflicts;
    a->conflicts = succ;
    succ->value = latency;

    if (flag && (succ->owner->obj->flags & fIsBranch))
        succ->value += MI->branchLatency;

    b->flag++;

    if (b->height + succ->value > a->height)
        a->height = b->height + succ->value;
}

static void serializeall(CColoringNode *nodes, CColoringNode *node)
{
    CColoringNode *scan;

    for (scan = nodes; scan; scan = scan->prev)
        addsuccessor(node, scan, 0);
}

static void serializelist(CColoringNode *node, DGNodeList *list)
{
    while (list) {
        if (list->node != node)
            addsuccessor(node, list->node, 0);
        list = list->next;
    }
}

static void serializeregister(char rclass, CColoringNode *node, DGNodeList **defs, DGNodeList **uses, int isWrite)
{
    DGNodeList *list;

    if (isWrite) {
        for (list = *uses; list; list = list->next) {
            if (list->node != node)
                addsuccessor(node, list->node, 1);
        }
        for (list = *defs; list; list = list->next) {
            if (list->node != node)
                addsuccessor(node, list->node, (rclass == RegClass_SPR) || !MI->omitRegisterAntiDependencyLatency);
        }

        list = makedglistnode(node);
        list->next = *defs;
        *defs = list;
    } else {
        for (list = *defs; list; list = list->next) {
            if (list->node != node)
                addsuccessor(node, list->node, (rclass == RegClass_SPR) || !MI->omitRegisterAntiDependencyLatency);
        }

        list = makedglistnode(node);
        list->next = *uses;
        *uses = list;
    }
}

static void serialize_load(CColoringNode *node)
{
    DGNodeList *list;

    for (list = memory_defs; list; list = list->next) {
        if (may_alias(node->obj, list->node->obj))
            addsuccessor(node, list->node, 1);
    }

    addtolist(&memory_uses, node);
}

static void serialize_store(CColoringNode *node)
{
    DGNodeList *list;

    for (list = memory_uses; list; list = list->next) {
        if (may_alias(node->obj, list->node->obj))
            addsuccessor(node, list->node, 1);
    }
    for (list = memory_defs; list; list = list->next) {
        if (may_alias(node->obj, list->node->obj))
            addsuccessor(node, list->node, 1);
    }

    addtolist(&memory_defs, node);
    if (node->obj->flags & fPCodeFlag40000)
        addtolist(&memory_uses, node);
}

static void findsuccessors(CColoringNode *nodes, CColoringNode *node)
{
    PCodeInstruction *instr;
    PCodeArg *op;
    int i;

    instr = node->obj;
    for (i = 0, op = instr->operandData.args; i < instr->operand_count; i++, op++) {
        switch (op->kind) {
            case PCOp_IMMEDIATEOPERAND:
            case PCOp_MEMORYOPERAND:
                break;
            case PCOp_REGISTER:
                if (op->data.reg.reg < 0 || op->data.reg.reg > used_virtual_registers[(char)op->arg])
                    CError_FATAL(470);

                if (op->kind == PCOp_REGISTER && op->arg == RegClass_GPR) {
                    if (op->data.reg.reg == Register2)
                        break;
                    if (op->data.reg.reg == Register13)
                        break;
                    if (op->data.reg.reg == Register0 &&
                        !(op->data.reg.effect & (PCodeOperand_Use | PCodeOperand_Definition)))
                        break;
                }

                serializeregister(op->arg, node, &register_defs[(char)op->arg][op->data.reg.reg],
                                  &register_uses[(char)op->arg][op->data.reg.reg],
                                  op->data.reg.effect & PCodeOperand_Definition);
                break;
        }
    }

    if (instr->flags & (fIsRead | fPCodeFlag20000))
        serialize_load(node);
    else if (instr->flags & (fIsWrite | fPCodeFlag40000))
        serialize_store(node);

    if (instr->flags & fIsVolatile) {
        serializelist(node, volatile_refs);
        addtolist(&volatile_refs, node);
    }

    if (((instr->flags & fIsCall | fIsBranch) && (instr->flags & fLink)) || (instr->flags & fSideEffects) ||
        MI->checkLate(instr)) {
        serializeall(nodes, node);
        addtolist(&side_effects, node);
    }

    if (side_effects)
        serializelist(node, side_effects);

    if (!node->conflicts && defaultsuccessor)
        addsuccessor(node, defaultsuccessor, 0);

    if (node->height > criticalpath)
        criticalpath = node->height;
}

static void computedeadlines(CColoringNode *nodes)
{
    while (nodes) {
        nodes->latestCycle = criticalpath - nodes->height;
        nodes = nodes->prev;
    }
}

static int uncovering(CColoringNode *node)
{
    int counter;
    CColoringList *succ;

    counter = 0;
    for (succ = node->conflicts; succ; succ = succ->next) {
        if (succ->owner->flag == 1)
            counter++;
    }

    return counter;
}

static CColoringNode *selectinstruction(CColoringNode *nodes, UInt16 counter)
{
    CColoringNode *node;
    CColoringNode *node2;
    int a;
    int b;

    node = nodes;
    while (node) {
        if (node->flag == 0 && node->earliestCycle <= counter && MI->check(node->obj))
            break;
        node = node->prev;
    }

    if (!node)
        return NULL;

    for (node2 = node->prev; node2; node2 = node2->prev) {
        if (node2->flag == 0 && node2->earliestCycle <= counter && MI->check(node2->obj) &&
            (node->latestCycle > counter || node2->latestCycle <= counter)) {
            if (node->latestCycle > counter && node2->latestCycle <= counter) {
                node = node2;
                continue;
            }

            b = uncovering(node2);
            a = uncovering(node);
            if (a > b)
                continue;

            if (a < b) {
                node = node2;
                continue;
            }

            if (node->height > node2->height)
                continue;

            if (node->height < node2->height) {
                node = node2;
                continue;
            }

            if (coloring) {
                if (gPCodeOpcodeDescriptors[node->obj->opcode].rank < gPCodeOpcodeDescriptors[node2->obj->opcode].rank)
                    continue;

                if (gPCodeOpcodeDescriptors[node->obj->opcode].rank > gPCodeOpcodeDescriptors[node2->obj->opcode].rank)
                    node = node2;
            }
        }
    }

    return node;
}

static void holdoffsuccessors(CColoringNode *node, UInt16 counter)
{
    CColoringList *succ;
    CColoringNode *n;

    for (succ = node->conflicts; succ; succ = succ->next) {
        n = succ->owner;
        n->flag--;
        if (n->earliestCycle < counter + succ->value)
            n->earliestCycle = counter + succ->value;
    }
}

static void scheduleblock(PCodeBlock *block)
{
    CColoringNode *node;
    UInt16 counter;
    PCodeInstruction *instr;
    UInt16 i;
    CColoringNode *head;

    initresources();
    defaultsuccessor = NULL;
    head = NULL;

    for (instr = block->reverse_instructions; instr; instr = instr->previous) {
        CColoringNode *n = makedgnode(instr);
        findsuccessors(head, n);
        if (instr->flags & fIsBranch)
            defaultsuccessor = n;
        head = adddgnode(head, n);
    }

    computedeadlines(head);
    block->instructions = block->reverse_instructions = NULL;
    block->instruction_count = 0;

    MI->beginScheduling();
    counter = 0;
    while (head != NULL) {
        for (i = 0; i < MI->count; i++) {
            if (head == NULL)
                break;

            node = selectinstruction(head, counter);
            if (!node)
                break;

            instr = node->obj;
            if (node->conflicts)
                holdoffsuccessors(node, counter);

            PCode_AppendInstruction(block, instr);
            MI->issueInstruction(instr);
            head = removedgnode(head, node);
        }

        MI->advanceCycle();
        counter++;
    }

    freeoheap();
}

void Scheduler_Schedule(char force)
{
    PCodeBlock *block;
    int cpu;

    cpu = copts.processorModel;
    if (cpu == 10) {
        MI = &machine7450;
    } else if (copts.altivec_model != 0 || cpu == 7) {
        MI = &machine7400;
    } else if (cpu == 2) {
        MI = &machine603;
    } else if (cpu == 5) {
        MI = &machine603e;
    } else if (cpu == 3) {
        MI = &machine604;
    } else if (cpu == 6) {
        MI = &machine604;
    } else if (cpu == 4) {
        MI = &machine750;
    } else if (cpu == 1) {
        MI = &machine601;
    } else if (cpu == 9) {
        MI = &machine821;
    } else {
        MI = &machine603;
    }

    gather_alias_info();

    for (block = gPCodeBlocks; block; block = block->next) {
        if (block->instruction_count > 2 && (force || !(block->flags & (fIsProlog | fIsEpilogue))) &&
            !(block->flags & fScheduled)) {
            scheduleblock(block);
            block->flags |= fScheduled;
        }
    }
}

int is_dependent(PCodeInstruction *a, PCodeInstruction *b, char rclass)
{
    int i;
    int reg;
    PCodeArg *op;

    if (b && b->operand_count >= 1 && b->operandData.args[0].kind == PCOp_REGISTER &&
        b->operandData.args[0].arg == rclass && (b->operandData.args[0].data.reg.effect & PCodeOperand_Definition)) {
        reg = b->operandData.args[0].data.reg.reg;
        for (i = 0; i < a->operand_count; i++) {
            op = &a->operandData.args[i];
            if (op->kind == PCOp_REGISTER && op->arg == rclass &&
                (op->data.reg.effect & (PCodeOperand_Use | PCodeOperand_Definition)) && op->data.reg.reg == reg)
                return 1;
        }
    }

    return 0;
}

int uses_vpermute_unit(PCodeInstruction *instr)
{
    int cpu;

    cpu = copts.processorModel;
    if (cpu == 10)
        return machine7450.usesVPermuteUnit(instr);
    if (copts.altivec_model != 0 || cpu == 7)
        return machine7400.usesVPermuteUnit(instr);
    return 0;
}

int default_uses_vpermute_unit(PCodeInstruction *instr)
{
    return 0;
}
#else
static struct DependencyEntry **data_00581b00;
static struct DependencyEntry **gpr_owner_lists;
static struct DependencyEntry **data_00581b08;
static struct DependencyEntry **fpr_owner_lists;
static struct DependencyEntry **virtual_register_owner_lists;
static struct DependencyEntry **register_owner_lists;
static struct DependencyEntry *data_00581b18[3];
static struct DependencyEntry *data_00581b24[3];
static struct DependencyEntry *data_00581b30[8];
static struct DependencyEntry *data_00581b50[8];
static struct DependencyEntry *memory_dependency_list;
static struct DependencyEntry *dependency_entry_list;
static struct SchedEntry *sched_entry_list;
static void *data_00581b7c;
static struct MachineInfo *data_00581b80;
static UInt16 max_height;

static inline SInt32 CountScheduled(CColoringList *list)
{
    SInt32 count = 0;
    CColoringList *entry;
    for (entry = list; entry; entry = entry->next)
        if (entry->owner->flag == 1)
            count++;
    return count;
}

static inline void CheckSpillNode(CColoringNode *a1, Object *a2, DependencyEntry *p)
{
    if (p->object == a2 || (p->object == NULL && (a2->datatype == DDATA || PCodeUtilities_Require(a2) != 0 ||
                                                  (a2->datatype == DLOCAL &&
                                                   (a2->u.var.info->noregister != 0 || a2->type->type == TYPEARRAY ||
                                                    (UInt8)(a2->type->type - TYPESTRUCT) <= (TYPECLASS - TYPESTRUCT) ||
                                                    (a2->type->type == TYPEMEMBERPOINTER && a2->type->size == 12)))))) {
        add_dependency(a1, p->owner, 1);
    }
}

static inline DependencyEntry *NewSpillNode(CColoringNode *obj)
{
    DependencyEntry *node = (DependencyEntry *)oalloc(sizeof(DependencyEntry));
    node->next = NULL;
    node->owner = obj;
    node->object = NULL;
    return node;
}

static inline void UpdateDependencyHeight(CColoringNode *owner, CColoringNode *dependency, CColoringList *node)
{
    if (dependency->height + node->value > owner->height)
        owner->height = dependency->height + node->value;
}

static inline SInt32 DependencyLatency(CColoringNode *owner)
{
    return owner->latency;
}

static inline void CountDependency(CColoringNode *dependency)
{
    dependency->flag++;
}

void init_register_owner_lists(void)
{
    int gprCount, fprCount, vrCount;
    int i;

    gprCount = gVirtualRegistersActive ? gUsedVirtualRegistersGPR : 32;
    fprCount = gVirtualRegistersActive ? gUsedVirtualRegistersFPR : 32;
    vrCount = gVirtualRegistersActive ? gUsedVirtualRegistersVR : 32;

    data_00581b00 = (DependencyEntry **)oalloc(gprCount * sizeof(*data_00581b00));
    gpr_owner_lists = (DependencyEntry **)oalloc(gprCount * sizeof(*gpr_owner_lists));
    for (i = 0; i < gprCount; i++)
        data_00581b00[i] = gpr_owner_lists[i] = NULL;

    data_00581b08 = (DependencyEntry **)oalloc(fprCount * sizeof(*data_00581b08));
    fpr_owner_lists = (DependencyEntry **)oalloc(fprCount * sizeof(*fpr_owner_lists));
    for (i = 0; i < fprCount; i++)
        data_00581b08[i] = fpr_owner_lists[i] = NULL;

    virtual_register_owner_lists = (DependencyEntry **)oalloc(vrCount * sizeof(*virtual_register_owner_lists));
    register_owner_lists = (DependencyEntry **)oalloc(vrCount * sizeof(*register_owner_lists));
    for (i = 0; i < vrCount; i++)
        virtual_register_owner_lists[i] = register_owner_lists[i] = NULL;

    data_00581b30[0] = data_00581b50[0] = NULL;
    data_00581b30[1] = data_00581b50[1] = NULL;
    data_00581b30[2] = data_00581b50[2] = NULL;
    data_00581b30[3] = data_00581b50[3] = NULL;
    data_00581b30[4] = data_00581b50[4] = NULL;
    data_00581b30[5] = data_00581b50[5] = NULL;
    data_00581b30[6] = data_00581b50[6] = NULL;
    data_00581b30[7] = data_00581b50[7] = NULL;
    data_00581b18[0] = data_00581b24[0] = NULL;
    data_00581b18[1] = data_00581b24[1] = NULL;
    data_00581b18[2] = data_00581b24[2] = NULL;
    memory_dependency_list = dependency_entry_list = NULL;
    sched_entry_list = NULL;
    max_height = 0;
}

void add_dependency(CColoringNode *owner, CColoringNode *dependency, Boolean hasLatency)
{
    CColoringList *node;
    SInt32 dependencyDelay;

    if (owner == dependency)
        return;

    node = owner->conflicts;
    while (node != NULL) {
        if (node->owner == dependency) {
            if (node->value < hasLatency)
                dependencyDelay = DependencyLatency(owner);
            else
                dependencyDelay = 0;
            if (dependencyDelay != 0) {
                node->value = hasLatency ? DependencyLatency(owner) : 0;
                UpdateDependencyHeight(owner, dependency, node);
            }
            return;
        }
        node = node->next;
    }

    node = (CColoringList *)oalloc(sizeof(*node));
    node->owner = dependency;
    node->next = owner->conflicts;
    owner->conflicts = node;
    node->value = hasLatency ? DependencyLatency(owner) : 0;
    CountDependency(dependency);
    UpdateDependencyHeight(owner, dependency, node);
}

void fn_004cd7c0(int kind, CColoringNode *value, DependencyEntry **firstList, DependencyEntry **secondList,
                 int useSecondList)
{
    DependencyEntry *first;
    DependencyEntry *other;
    Boolean flag;
    DependencyEntry *second;
    DependencyEntry *entry;
    Boolean otherFlag;
    if (useSecondList != 0) {
        second = (DependencyEntry *)*secondList;
        if (second != NULL) {
            do {
                if (second->owner != value) {
                    add_dependency(value, second->owner, 1);
                }
                second = second->next;
            } while (second != NULL);
        }
        first = (DependencyEntry *)*firstList;
        if (first != NULL) {
            do {
                if (first->owner != value) {
                    flag = (kind != 0 && kind != 1 && kind != 9) || !data_00581b80->omitRegisterAntiDependencyLatency;
                    add_dependency(value, first->owner, flag);
                }
                first = first->next;
            } while (first != NULL);
        }
        entry = (DependencyEntry *)oalloc(sizeof(DependencyEntry));
        entry->next = NULL;
        entry->owner = value;
        entry->object = NULL;
        entry->next = (DependencyEntry *)*firstList;
        *firstList = (DependencyEntry *)entry;
    } else {
        other = (DependencyEntry *)*firstList;
        if (other != NULL) {
            do {
                if (other->owner != value) {
                    otherFlag =
                        (kind != 0 && kind != 1 && kind != 9) || !data_00581b80->omitRegisterAntiDependencyLatency;
                    add_dependency(value, other->owner, otherFlag);
                }
                other = other->next;
            } while (other != NULL);
        }
        entry = (DependencyEntry *)oalloc(sizeof(DependencyEntry));
        entry->next = NULL;
        entry->owner = value;
        entry->object = NULL;
        entry->next = (DependencyEntry *)*secondList;
        *secondList = (DependencyEntry *)entry;
    }
}

void fn_004cd650(void *object, Object *key, SInt16 useList74)
{
    typedef struct ReferenceRecord {
        UInt8 reserved[0xc];
        ReferenceFlags *inner;
    } ReferenceRecord;
    DependencyEntry *node;
    for (node = memory_dependency_list; node != NULL; node = node->next) {
        UInt8 type;
        ReferenceRecord *reference = (ReferenceRecord *)node->owner;
        if ((reference->inner->flags & 0x20000) ||
            (useList74 != 0 &&
             (node->object == key ||
              (node->object == NULL &&
               (key->datatype == DDATA || PCodeUtilities_Require(key) ||
                (key->datatype == DLOCAL &&
                 (key->u.var.info->noregister != 0 || (type = key->type->type) == TYPEARRAY || type == TYPESTRUCT ||
                  type == TYPECLASS || (type == TYPEMEMBERPOINTER && key->type->size == 0xc))))))))
            add_dependency(object, node->owner, 1);
    }
    for (node = dependency_entry_list; node != NULL; node = node->next) {
        UInt8 type;
        ReferenceRecord *reference = (ReferenceRecord *)node->owner;
        if ((reference->inner->flags & 0x20000) ||
            (node->object == key ||
             (node->object == NULL &&
              (key->datatype == DDATA || PCodeUtilities_Require(key) ||
               (key->datatype == DLOCAL &&
                (key->u.var.info->noregister != 0 || (type = key->type->type) == TYPEARRAY || type == TYPESTRUCT ||
                 type == TYPECLASS || (type == TYPEMEMBERPOINTER && key->type->size == 0xc)))))))
            add_dependency(object, node->owner, 1);
    }
    if (useList74 != 0) {
        node = (DependencyEntry *)oalloc(sizeof(DependencyEntry));
        node->next = NULL;
        node->owner = object;
        node->object = NULL;
        node->object = key;
        node->next = dependency_entry_list;
        dependency_entry_list = node;
    } else {
        node = (DependencyEntry *)oalloc(sizeof(DependencyEntry));
        node->next = NULL;
        node->owner = object;
        node->object = NULL;
        node->object = key;
        node->next = memory_dependency_list;
        memory_dependency_list = node;
    }
}

void check_and_add_spill_node(CColoringNode *ownerObject, Object *object, SInt16 checkAllSpills)
{
    DependencyEntry *spill;
    DependencyEntry *newSpill;

    if (checkAllSpills != 0) {
        for (spill = memory_dependency_list; spill != NULL; spill = spill->next) {
            CheckSpillNode(ownerObject, object, spill);
        }
        for (spill = dependency_entry_list; spill != NULL; spill = spill->next) {
            CheckSpillNode(ownerObject, object, spill);
        }
        newSpill = NewSpillNode(ownerObject);
        newSpill->object = object;
        newSpill->next = dependency_entry_list;
        dependency_entry_list = newSpill;
    } else {
        for (spill = dependency_entry_list; spill != NULL; spill = spill->next) {
            CheckSpillNode(ownerObject, object, spill);
        }
        newSpill = NewSpillNode(ownerObject);
        newSpill->object = object;
        newSpill->next = memory_dependency_list;
        memory_dependency_list = newSpill;
    }
}

void add_memory_dependencies(CColoringNode *owner, int mode, int flags)
{
    DependencyEntry *node;
    if (mode != 0) {
        for (node = memory_dependency_list; node != NULL; node = node->next) {
            if (!node->object || node->object->datatype == DDATA || PCodeUtilities_Require(node->object) ||
                (node->object->datatype == DLOCAL &&
                 (node->object->u.var.info->noregister || node->object->type->type == TYPEARRAY ||
                  node->object->type->type == TYPESTRUCT || node->object->type->type == TYPECLASS ||
                  (node->object->type->type == TYPEMEMBERPOINTER && node->object->type->size == 12))))
                add_dependency(owner, node->owner, 1);
        }
        for (node = dependency_entry_list; node != NULL; node = node->next) {
            if (!node->object || node->object->datatype == DDATA || PCodeUtilities_Require(node->object) ||
                (node->object->datatype == DLOCAL &&
                 (node->object->u.var.info->noregister || node->object->type->type == TYPEARRAY ||
                  node->object->type->type == TYPESTRUCT || node->object->type->type == TYPECLASS ||
                  (node->object->type->type == TYPEMEMBERPOINTER && node->object->type->size == 12))))
                add_dependency(owner, node->owner, 1);
        }
        node = (DependencyEntry *)oalloc(sizeof(DependencyEntry));
        node->next = NULL;
        node->owner = owner;
        node->object = NULL;
        node->object = NULL;
        node->next = dependency_entry_list;
        dependency_entry_list = node;
    } else {
        for (node = dependency_entry_list; node != NULL; node = node->next) {
            if (!node->object || node->object->datatype == DDATA || PCodeUtilities_Require(node->object) ||
                (node->object->datatype == DLOCAL &&
                 (node->object->u.var.info->noregister || node->object->type->type == TYPEARRAY ||
                  node->object->type->type == TYPESTRUCT || node->object->type->type == TYPECLASS ||
                  (node->object->type->type == TYPEMEMBERPOINTER && node->object->type->size == 12))))
                add_dependency(owner, node->owner, 1);
        }
        node = (DependencyEntry *)oalloc(sizeof(DependencyEntry));
        node->next = NULL;
        node->owner = owner;
        node->object = NULL;
        node->object = NULL;
        node->next = memory_dependency_list;
        memory_dependency_list = node;
    }
}

void build_sched_dependencies(CColoringNode *list, CColoringNode *blk)
{
    PCodeInstruction *body;
    PCodeOperand *item;
    SchedEntry *n;
    CColoringNode *p;
    SInt32 i;
    SInt32 reg;

    body = blk->obj;
    item = body->operandData.operands;
    for (i = 0; i < body->operand_count; i++, item++) {
        switch (item->kind) {
            case PCOp_GPR:
                CError_ASSERT(600,
                              item->value.reg == stack_base_reg ||
                                  (item->value.reg >= 0 &&
                                   item->value.reg <= (gVirtualRegistersActive ? gUsedVirtualRegistersGPR : 0x1f)));
                if ((SInt32)item->value.reg != 2 && (SInt32)item->value.reg != 13 &&
                    !((SInt32)item->value.reg == 0 && (item->flags & 3) == 0)) {
                    fn_004cd7c0(0, blk, &gpr_owner_lists[item->value.reg], &data_00581b00[item->value.reg],
                                item->flags & 2);
                }
                break;
            case PCOp_FPR:
                CError_ASSERT(628, item->value.reg >= 0 &&
                                       item->value.reg <= (gVirtualRegistersActive ? gUsedVirtualRegistersFPR : 0x1f));
                fn_004cd7c0(1, blk, &fpr_owner_lists[item->value.reg], &data_00581b08[item->value.reg],
                            item->flags & 2);
                break;
            case PCOp_VR:
                CError_ASSERT(634, item->value.reg >= 0 &&
                                       item->value.reg <= (gVirtualRegistersActive ? gUsedVirtualRegistersVR : 0x1f));
                fn_004cd7c0(9, blk, &register_owner_lists[item->value.reg],
                            &virtual_register_owner_lists[item->value.reg], item->flags & 2);
                break;
            case PCOp_SPR:
                CError_ASSERT(640, item->value.reg >= 0 && item->value.reg <= 3);
                fn_004cd7c0(2, blk, &data_00581b24[item->value.reg], &data_00581b18[item->value.reg], item->flags & 2);
                break;
            case PCOp_CRFIELD:
                CError_ASSERT(645, item->value.reg >= 0 && item->value.reg <= 7);
                fn_004cd7c0(3, blk, &data_00581b50[item->value.reg], &data_00581b30[item->value.reg], item->flags & 2);
                break;
            case PCOp_MEMORY:
                if ((body->flags & (fIsRead | fIsWrite)) != 0) {
                    if ((body->flags & fIsVolatile) != 0)
                        fn_004cd650(blk, item->object, body->flags & fIsWrite);
                    else
                        check_and_add_spill_node(blk, item->object, body->flags & fIsWrite);
                }
                break;
            case PCOp_IMMEDIATE:
                if ((body->flags & (fIsRead | fIsWrite)) != 0 && item->object != NULL) {
                    if ((body->flags & fIsVolatile) != 0)
                        fn_004cd650(blk, item->object, body->flags & fIsWrite);
                    else
                        check_and_add_spill_node(blk, item->object, body->flags & fIsWrite);
                }
                break;
        }
    }

    if ((body->flags & fIsPtrOp) != 0)
        add_memory_dependencies(blk, body->flags & fIsWrite, body->flags & fIsVolatile);

    if ((body->flags & 0x420) != 0 || data_00581b80->checkLate(body) != 0) {
        for (p = list; p != NULL; p = p->prev)
            add_dependency(blk, p, 0);
        n = (struct SchedEntry *)oalloc(sizeof(*n));
        n->blk = blk;
        n->zero = 0;
        n->next = sched_entry_list;
        sched_entry_list = n;
    }

    if (sched_entry_list != NULL) {
        for (n = sched_entry_list; n != NULL; n = n->next) {
            if (n->blk != blk)
                add_dependency(blk, n->blk, 0);
        }
    }
    if (blk->conflicts == NULL && data_00581b7c != NULL)
        add_dependency(blk, data_00581b7c, 0);
    if (blk->height > max_height)
        max_height = blk->height;
}

struct CColoringNode *select_ready_coloring_node(struct CColoringNode *list, UInt16 id)
{
    CColoringNode *best;
    CColoringNode *candidate;
    SInt32 candidateCount;
    SInt32 bestCount;

    best = list;
    while (best) {
        if (best->flag == 0 && best->earliestCycle <= id && data_00581b80->check(best->obj))
            break;
        best = best->prev;
    }
    if (best == NULL)
        return NULL;
    for (candidate = best->prev; candidate; candidate = candidate->prev) {
        if (candidate->flag != 0)
            continue;
        if (candidate->earliestCycle > id)
            continue;
        if (!data_00581b80->check(candidate->obj))
            continue;
        if (best->latestCycle > id || candidate->latestCycle <= id) {
            if (!(best->latestCycle > id && candidate->latestCycle <= id)) {
                candidateCount = CountScheduled(candidate->conflicts);
                bestCount = CountScheduled(best->conflicts);
                if (bestCount > candidateCount)
                    ;
                else if (bestCount < candidateCount)
                    best = candidate;
                else if (best->height > candidate->height)
                    ;
                else if (best->height < candidate->height)
                    best = candidate;
                else if (gVirtualRegistersActive != 0) {
                    if (gPCodeOpcodeDescriptors[best->obj->opcode].rank <
                        gPCodeOpcodeDescriptors[candidate->obj->opcode].rank)
                        ;
                    else if (gPCodeOpcodeDescriptors[best->obj->opcode].rank <=
                             gPCodeOpcodeDescriptors[candidate->obj->opcode].rank)
                        ;
                    else
                        best = candidate;
                }
            } else {
                best = candidate;
            }
        }
    }
    return best;
}

void schedule_block(PCodeBlock *function)
{
    CColoringNode *cursor;
    CColoringNode *neighbor;
    PCodeInstruction *selectedObject;
    UInt16 slot;
    UInt16 iteration;
    PCodeInstruction *object;
    CColoringNode *selected;
    CColoringNode *node;
    CColoringNode *tail;

    init_register_owner_lists();
    data_00581b7c = NULL;
    tail = NULL;
    for (object = function->reverse_instructions; object != NULL; object = object->previous) {
        node = (CColoringNode *)oalloc(sizeof(CColoringNode));
        node->prev = NULL;
        node->next = NULL;
        node->conflicts = NULL;
        node->obj = object;
        node->height = data_00581b80->getLatency(object);
        node->latency = node->height;
        node->earliestCycle = 0;
        node->latestCycle = 0;
        node->flag = 0;
        build_sched_dependencies(tail, node);
        if (object->flags & fIsBranch)
            data_00581b7c = node;
        if (tail != NULL)
            tail->next = node;
        node->prev = tail;
        tail = node;
    }
    for (cursor = tail; cursor != NULL; cursor = cursor->prev)
        cursor->latestCycle = max_height - cursor->height;
    function->reverse_instructions = NULL;
    function->instructions = function->reverse_instructions;
    function->instruction_count = 0;
    data_00581b80->beginScheduling();
    iteration = 0;
    while (tail != NULL) {
        slot = 0;
        while (slot < data_00581b80->count) {
            CColoringList *conflict;
            if (tail == NULL)
                break;
            selected = select_ready_coloring_node(tail, iteration);
            if (selected == NULL)
                break;
            selectedObject = selected->obj;
            if (selected->conflicts != NULL) {
                for (conflict = selected->conflicts; conflict != NULL; conflict = conflict->next) {
                    neighbor = conflict->owner;
                    neighbor->flag--;
                    if (neighbor->earliestCycle < conflict->value + iteration)
                        neighbor->earliestCycle = conflict->value + iteration;
                }
            }
            PCode_AppendInstruction(function, selectedObject);
            data_00581b80->issueInstruction(selectedObject);
            if (selected->next != NULL)
                selected->next->prev = selected->prev;
            else
                tail = selected->prev;
            if (selected->prev != NULL)
                selected->prev->next = selected->next;
            slot++;
        }
        data_00581b80->advanceCycle();
        iteration++;
    }
    freeoheap();
}

void Scheduler_Schedule(char force)
{
    PCodeBlock *blk;
    SInt32 tgt;

    if (copts.altivec_model || (tgt = copts.processorModel) == 7)
        data_00581b80 = &machine7400;
    else if (tgt == 2)
        data_00581b80 = &machine603;
    else if (tgt == 5)
        data_00581b80 = &machine603e;
    else if (tgt == 3)
        data_00581b80 = &machine604;
    else if (tgt == 6)
        data_00581b80 = &machine604;
    else if (tgt == 4)
        data_00581b80 = &machine750;
    else if (tgt == 1)
        data_00581b80 = &machine601;
    else if (tgt == 9)
        data_00581b80 = &machine821;
    else
        data_00581b80 = &machine603;

    for (blk = gPCodeBlocks; blk != NULL; blk = blk->next) {
        if (blk->instruction_count > 2 && (force || (blk->flags & 3) == 0) && (blk->flags & 8) == 0) {
            schedule_block(blk);
            blk->flags |= 8;
        }
    }
}

int Scheduler_ReturnZero(PCodeInstruction *list, PCodeInstruction *ref, char c)
{
    SInt32 refid;
    PCodeOperand *r;
    SInt32 i;

    if (ref != NULL) {
        r = &ref->operandData.operands[0];
        if (ref->operand_count >= 1 && (SInt8)r->kind == c && (r->flags & 2) != 0) {
            refid = r->value.reg;
            for (i = 0; i < list->operand_count; i++) {
                PCodeOperand *e = &list->operandData.operands[i];

                if ((SInt8)list->operandData.operands[i].kind == c && (e->flags & 3) != 0 && e->value.reg == refid)
                    return 0;
            }
        }
    }
    return 0;
}
#endif
