#define CERROR_FILE "unknown.c"
#include "compiler/common.h"
#include "compiler/MachineSimulation750.h"
#include "compiler/enode.h"
#include "compiler/objects.h"
#include "compiler/types.h"
#include "compiler/ConstantPropagation.h"
#include "compiler/PCode.h"
#include "compiler/Scheduler.h"

struct MachineInfo machine750 = {
    2,
    1,
    (SInt32 (*)(void *))fn_0052f330,
    reset_simulation_pipeline,
    (SInt32 (*)(void *))fn_0052f120,
    (void (*)(void *))record_instruction_kind,
    advance_simulation_pipeline,
    (SInt32 (*)(void *))get_opcode_table_first_entry,
};

static MachineOpcodeInfo data_00576f28[302] = {
    {0, 0, {0, 0, 0, 1}},   {0, 0, {0, 0, 0, 1}}, {0, 0, {0, 0, 0, 1}}, {0, 0, {0, 0, 0, 1}},   {0, 0, {0, 0, 0, 1}},
    {0, 0, {0, 0, 0, 1}},   {0, 0, {0, 0, 0, 1}}, {0, 0, {0, 0, 0, 1}}, {0, 0, {0, 0, 0, 1}},   {0, 0, {0, 0, 0, 1}},
    {0, 0, {0, 0, 0, 1}},   {0, 0, {0, 0, 0, 1}}, {0, 0, {0, 0, 0, 1}}, {0, 0, {0, 0, 0, 1}},   {0, 0, {0, 0, 0, 1}},
    {0, 0, {0, 0, 0, 1}},   {0, 0, {0, 0, 0, 1}}, {0, 0, {0, 0, 0, 1}}, {0, 0, {0, 0, 0, 1}},   {0, 0, {0, 0, 0, 1}},
    {0, 0, {0, 0, 0, 1}},   {3, 2, {1, 1, 0, 0}}, {3, 2, {1, 1, 0, 0}}, {3, 2, {1, 1, 0, 0}},   {3, 2, {1, 1, 0, 0}},
    {3, 2, {1, 1, 0, 0}},   {3, 2, {1, 1, 0, 0}}, {3, 2, {1, 1, 0, 0}}, {3, 2, {1, 1, 0, 0}},   {3, 2, {1, 1, 0, 0}},
    {3, 2, {1, 1, 0, 0}},   {3, 2, {1, 1, 0, 0}}, {3, 2, {1, 1, 0, 0}}, {3, 2, {1, 1, 0, 0}},   {3, 2, {1, 1, 0, 0}},
    {3, 2, {1, 1, 0, 0}},   {3, 2, {1, 1, 0, 0}}, {3, 2, {1, 1, 0, 0}}, {3, 2, {1, 1, 0, 0}},   {3, 2, {1, 1, 0, 0}},
    {3, 2, {1, 1, 0, 0}},   {3, 2, {1, 1, 0, 0}}, {3, 2, {1, 1, 0, 0}}, {3, 2, {1, 1, 0, 0}},   {3, 2, {1, 1, 0, 0}},
    {3, 2, {1, 1, 0, 0}},   {3, 2, {1, 1, 0, 0}}, {3, 2, {1, 1, 0, 0}}, {3, 2, {1, 1, 0, 0}},   {3, 2, {1, 1, 0, 0}},
    {3, 2, {1, 1, 0, 0}},   {3, 2, {1, 1, 0, 0}}, {3, 2, {1, 1, 0, 0}}, {3, 2, {1, 1, 0, 0}},   {3, 2, {1, 1, 0, 0}},
    {3, 3, {1, 2, 0, 0}},   {3, 3, {1, 2, 0, 0}}, {3, 2, {1, 1, 0, 0}}, {3, 2, {1, 1, 0, 0}},   {3, 3, {1, 2, 0, 0}},
    {2, 1, {1, 0, 0, 0}},   {2, 1, {1, 0, 0, 0}}, {2, 1, {1, 0, 0, 0}}, {2, 1, {1, 0, 0, 0}},   {2, 1, {1, 0, 0, 0}},
    {2, 1, {1, 0, 0, 0}},   {2, 1, {1, 0, 0, 0}}, {2, 1, {1, 0, 0, 0}}, {2, 1, {1, 0, 0, 0}},   {1, 19, {19, 0, 0, 0}},
    {1, 19, {19, 0, 0, 0}}, {1, 5, {5, 0, 0, 0}}, {1, 6, {5, 0, 0, 0}}, {1, 3, {3, 0, 0, 0}},   {1, 5, {5, 0, 0, 0}},
    {2, 1, {1, 0, 0, 0}},   {2, 1, {1, 0, 0, 0}}, {2, 1, {1, 0, 0, 0}}, {2, 1, {1, 0, 0, 0}},   {2, 1, {1, 0, 0, 0}},
    {2, 1, {1, 0, 0, 0}},   {2, 1, {1, 0, 0, 0}}, {2, 3, {1, 0, 0, 0}}, {2, 3, {1, 0, 0, 0}},   {2, 3, {1, 0, 0, 0}},
    {2, 3, {1, 0, 0, 0}},   {2, 1, {1, 0, 0, 0}}, {2, 1, {1, 0, 0, 0}}, {2, 1, {1, 0, 0, 0}},   {2, 1, {1, 0, 0, 0}},
    {2, 1, {1, 0, 0, 0}},   {2, 1, {1, 0, 0, 0}}, {2, 1, {1, 0, 0, 0}}, {2, 1, {1, 0, 0, 0}},   {2, 1, {1, 0, 0, 0}},
    {2, 1, {1, 0, 0, 0}},   {2, 1, {1, 0, 0, 0}}, {2, 1, {1, 0, 0, 0}}, {2, 1, {1, 0, 0, 0}},   {2, 1, {1, 0, 0, 0}},
    {2, 1, {1, 0, 0, 0}},   {2, 1, {1, 0, 0, 0}}, {2, 1, {1, 0, 0, 0}}, {2, 1, {1, 0, 0, 0}},   {2, 1, {1, 0, 0, 0}},
    {2, 1, {1, 0, 0, 0}},   {2, 1, {1, 0, 0, 0}}, {2, 1, {1, 0, 0, 0}}, {2, 1, {1, 0, 0, 0}},   {2, 1, {1, 0, 0, 0}},
    {8, 1, {1, 0, 0, 1}},   {8, 1, {1, 0, 0, 1}}, {8, 1, {1, 0, 0, 1}}, {8, 1, {1, 0, 0, 1}},   {8, 1, {1, 0, 0, 1}},
    {8, 1, {1, 0, 0, 1}},   {8, 1, {1, 0, 0, 1}}, {8, 1, {1, 0, 0, 1}}, {8, 1, {1, 0, 0, 1}},   {8, 2, {2, 0, 0, 1}},
    {8, 2, {2, 0, 0, 1}},   {8, 2, {2, 0, 0, 1}}, {8, 1, {1, 0, 0, 1}}, {8, 1, {1, 0, 0, 0}},   {8, 1, {1, 0, 0, 1}},
    {8, 1, {1, 0, 0, 1}},   {8, 1, {1, 0, 0, 1}}, {8, 1, {1, 0, 0, 1}}, {8, 1, {1, 0, 0, 1}},   {8, 1, {1, 0, 0, 1}},
    {8, 1, {1, 0, 0, 1}},   {5, 3, {1, 1, 1, 0}}, {5, 3, {1, 1, 1, 0}}, {8, 1, {1, 0, 0, 1}},   {8, 2, {2, 0, 0, 1}},
    {8, 3, {3, 0, 0, 1}},   {8, 1, {1, 0, 0, 1}}, {2, 1, {1, 0, 0, 0}}, {2, 1, {1, 0, 0, 0}},   {2, 1, {1, 0, 0, 0}},
    {2, 1, {1, 0, 0, 0}},   {2, 1, {1, 0, 0, 0}}, {3, 2, {1, 1, 0, 0}}, {3, 2, {1, 1, 0, 0}},   {3, 2, {1, 1, 0, 0}},
    {3, 2, {1, 1, 0, 0}},   {3, 2, {1, 1, 0, 0}}, {3, 2, {1, 1, 0, 0}}, {3, 2, {1, 1, 0, 0}},   {3, 2, {1, 1, 0, 0}},
    {3, 2, {1, 1, 0, 0}},   {3, 2, {1, 1, 0, 0}}, {3, 2, {1, 1, 0, 0}}, {3, 2, {1, 1, 0, 0}},   {3, 2, {1, 1, 0, 0}},
    {3, 2, {1, 1, 0, 0}},   {3, 2, {1, 1, 0, 0}}, {3, 2, {1, 1, 0, 0}}, {5, 3, {1, 1, 1, 0}},   {5, 3, {1, 1, 1, 0}},
    {5, 3, {1, 1, 1, 0}},   {5, 3, {1, 1, 1, 0}}, {5, 3, {1, 1, 1, 0}}, {5, 3, {1, 1, 1, 0}},   {5, 3, {1, 1, 1, 0}},
    {5, 3, {1, 1, 1, 0}},   {5, 4, {2, 1, 1, 0}}, {5, 3, {1, 1, 1, 0}}, {5, 31, {31, 0, 0, 0}}, {5, 17, {17, 0, 0, 0}},
    {5, 4, {2, 1, 1, 0}},   {5, 3, {1, 1, 1, 0}}, {5, 4, {2, 1, 1, 0}}, {5, 3, {1, 1, 1, 0}},   {5, 4, {2, 1, 1, 0}},
    {5, 3, {1, 1, 1, 0}},   {5, 4, {2, 1, 1, 0}}, {5, 3, {1, 1, 1, 0}}, {5, 10, {10, 0, 0, 0}}, {5, 3, {1, 1, 1, 0}},
    {5, 3, {1, 1, 1, 0}},   {5, 3, {1, 1, 1, 0}}, {5, 3, {1, 1, 1, 0}}, {5, 3, {1, 1, 1, 0}},   {5, 3, {1, 1, 1, 0}},
    {5, 3, {1, 1, 1, 0}},   {3, 1, {1, 0, 0, 0}}, {3, 1, {1, 0, 0, 0}}, {3, 1, {1, 0, 0, 0}},   {3, 1, {1, 0, 0, 0}},
    {3, 1, {1, 0, 0, 0}},   {3, 1, {1, 0, 0, 0}}, {3, 1, {1, 0, 0, 0}}, {1, 1, {1, 0, 0, 1}},   {1, 1, {1, 0, 0, 1}},
    {1, 1, {1, 0, 0, 0}},   {1, 1, {1, 0, 0, 0}}, {1, 1, {1, 0, 0, 0}}, {1, 1, {1, 0, 0, 0}},   {1, 1, {1, 0, 0, 0}},
    {1, 1, {1, 0, 0, 0}},   {1, 1, {1, 0, 0, 0}}, {1, 1, {1, 0, 0, 0}}, {1, 1, {1, 0, 0, 0}},   {1, 1, {1, 0, 0, 0}},
    {1, 1, {1, 0, 0, 0}},   {1, 1, {1, 0, 0, 0}}, {1, 1, {1, 0, 0, 1}}, {5, 1, {1, 0, 0, 0}},   {5, 1, {1, 0, 0, 0}},
    {1, 1, {1, 0, 0, 0}},   {1, 1, {1, 0, 0, 0}}, {1, 1, {1, 0, 0, 0}}, {1, 1, {1, 0, 0, 0}},   {1, 1, {1, 0, 0, 0}},
    {1, 1, {1, 0, 0, 1}},   {1, 1, {1, 0, 0, 1}}, {1, 1, {1, 0, 0, 1}}, {1, 1, {1, 0, 0, 1}},   {1, 1, {1, 0, 0, 0}},
    {1, 1, {1, 0, 0, 1}},   {1, 1, {1, 0, 0, 1}}, {1, 0, {0, 0, 0, 0}}, {1, 0, {0, 0, 0, 0}},   {1, 0, {0, 0, 0, 0}},
    {1, 0, {0, 0, 0, 0}},   {1, 0, {0, 0, 0, 0}}, {1, 0, {0, 0, 0, 0}}, {1, 0, {0, 0, 0, 0}},   {1, 0, {0, 0, 0, 0}},
    {1, 0, {0, 0, 0, 0}},   {1, 0, {0, 0, 0, 0}}, {1, 0, {0, 0, 0, 0}}, {1, 0, {0, 0, 0, 0}},   {1, 0, {0, 0, 0, 0}},
    {1, 0, {0, 0, 0, 0}},   {0, 0, {0, 0, 0, 0}}, {0, 0, {0, 0, 0, 0}}, {0, 0, {0, 0, 0, 0}},   {0, 0, {0, 0, 0, 0}},
    {0, 0, {0, 0, 0, 0}},   {0, 0, {0, 0, 0, 0}}, {0, 0, {0, 0, 0, 0}}, {0, 0, {0, 0, 0, 0}},   {0, 0, {0, 0, 0, 0}},
    {0, 0, {0, 0, 0, 0}},   {0, 0, {0, 0, 0, 0}}, {0, 0, {0, 0, 0, 0}}, {0, 0, {0, 0, 0, 0}},   {0, 0, {0, 0, 0, 0}},
    {0, 0, {0, 0, 0, 0}},   {0, 0, {0, 0, 0, 0}}, {0, 0, {0, 0, 0, 0}}, {0, 0, {0, 0, 0, 0}},   {0, 0, {0, 0, 0, 0}},
    {0, 0, {0, 0, 0, 0}},   {0, 0, {0, 0, 0, 0}}, {0, 0, {0, 0, 0, 0}}, {0, 0, {0, 0, 0, 0}},   {0, 0, {0, 0, 0, 0}},
    {0, 0, {0, 0, 0, 0}},   {0, 0, {0, 0, 0, 0}}, {0, 0, {0, 0, 0, 0}}, {0, 0, {0, 0, 0, 0}},   {0, 0, {0, 0, 0, 0}},
    {0, 0, {0, 0, 0, 0}},   {0, 0, {0, 0, 0, 0}}, {0, 0, {0, 0, 0, 0}}, {0, 0, {0, 0, 0, 0}},   {0, 0, {0, 0, 0, 0}},
    {0, 0, {0, 0, 0, 0}},   {0, 0, {0, 0, 0, 0}}, {0, 0, {0, 0, 0, 0}}, {0, 0, {0, 0, 0, 0}},   {0, 0, {0, 0, 0, 0}},
    {0, 0, {0, 0, 0, 0}},   {0, 0, {0, 0, 0, 0}}, {0, 0, {0, 0, 0, 0}}, {0, 0, {0, 0, 0, 0}},   {0, 0, {0, 0, 0, 0}},
    {0, 0, {0, 0, 0, 0}},   {0, 0, {0, 0, 0, 0}}, {0, 0, {0, 0, 0, 0}}, {0, 0, {0, 0, 0, 0}},   {0, 0, {0, 0, 0, 0}},
    {0, 0, {0, 0, 0, 0}},   {0, 0, {0, 0, 0, 0}}, {0, 0, {0, 0, 0, 0}}, {0, 0, {0, 0, 0, 0}},   {0, 0, {0, 0, 0, 0}},
    {0, 0, {0, 0, 0, 0}},   {0, 0, {0, 0, 0, 0}}, {0, 0, {0, 0, 0, 0}}, {0, 0, {0, 0, 0, 0}},   {0, 0, {0, 0, 0, 0}},
    {0, 0, {0, 0, 0, 0}},   {0, 0, {0, 0, 0, 0}}, {0, 0, {0, 0, 0, 0}}, {0, 0, {0, 0, 0, 0}},   {0, 0, {0, 0, 0, 0}},
    {0, 0, {0, 0, 0, 0}},   {0, 0, {0, 0, 0, 0}},
};

static PipelineStage data_00582e70;
static PipelineStage data_00582e78;
static PipelineStage data_00582e80;
static PipelineStage data_00582e88;
static PipelineStage data_00582e90;
static PipelineStage data_00582e98;
static PipelineStage data_00582ea0;
static PipelineStage data_00582ea8;
static PipelineStage data_00582eb0;
static struct PCodeInstruction *data_00582eb8;
static struct PCodeInstruction *data_00582ebc;
static int data_00582ec0;
static SInt32 pending_opt_args;
static UInt32 simulation_pipeline_index;
static UInt32 opt_arg_index;
static CompletionEntry data_00582ed0[6];

static inline void record_opt_arg(PCodeInstruction *p)
{
    pending_opt_args++;
    data_00582ec0--;
    data_00582ed0[opt_arg_index].instr = p;
    data_00582ed0[opt_arg_index].completed = 0;
    opt_arg_index = (opt_arg_index + 1) % 6;
}

int fn_0052f330(PCodeInstruction *instruction)
{
    int count;
    unsigned int flags;

    flags = instruction->flags;
    count = data_00576f28[instruction->opcode].latency;
    if ((flags & PCodeInstruction_CloneExtraOperandExcluded) != 0) {
        count += 2;
    }
    if ((instruction->opcode == PC_LMW) || (instruction->opcode == PC_STMW)) {
        count += instruction->operand_count - 2;
    }
    return count;
}

void reset_simulation_pipeline(void)
{
    int stage;

    for (stage = 0; stage < 9; ++stage) {
        (&data_00582e70)[stage].instr = NULL;
    }
    data_00582ec0 = 6;
    pending_opt_args = 0;
    simulation_pipeline_index = 0;
    opt_arg_index = 0;
    data_00582ed0[0].instr = NULL;
    data_00582ed0[1].instr = NULL;
    data_00582ed0[2].instr = NULL;
    data_00582ed0[3].instr = NULL;
    data_00582ed0[4].instr = NULL;
    data_00582ed0[5].instr = NULL;
    data_00582eb8 = NULL;
    data_00582ebc = NULL;
}

int fn_0052f120(struct PCodeInstruction *instruction)
{
    int kind;
    PCodeInstruction *register1;
    unsigned int register1Absent;
    int register2Absent;
    int firstAbsent;
    PCodeInstruction *register2;
    struct PCodeInstruction *other;
    if (data_00582ec0 == 0)
        return 0;
    kind = data_00576f28[instruction->opcode].executionUnit;
    if (kind == 2) {
        firstAbsent = 0;
        if ((register1 = data_00582e78.instr) == NULL)
            firstAbsent = 1;
        register1Absent = firstAbsent;
        register2Absent = 0;
        if ((register2 = data_00582e80.instr) == NULL)
            register2Absent = 1;
        if (firstAbsent == 0 && register2Absent == 0)
            return 0;
        if (register1Absent != 0 && register2Absent != 0)
            return 1;
        if (register1Absent != 0)
            register1 = register2;
        if (Scheduler_ReturnZero(instruction, register1, 0) != 0)
            return 0;
        if (Scheduler_ReturnZero(instruction, data_00582eb8, 0) != 0)
            return 0;
        if (Scheduler_ReturnZero(instruction, data_00582ebc, 0) != 0)
            return 0;
    } else if ((&data_00582e70)[kind].instr != NULL)
        return 0;
    if ((instruction->flags & PCodeInstruction_ImplicitDefinition) != 0 && (other = data_00582e90.instr) != NULL &&
        (other->flags & PCodeInstruction_ImplicitDefinition) != 0)
        return 0;
    return 1;
}

void record_instruction_kind(PCodeInstruction *p)
{
    SInt32 kind, value;

    kind = data_00576f28[p->opcode].executionUnit;
    value = data_00576f28[p->opcode].stageCycles[0];
    record_opt_arg(p);
    if (kind == 2 && data_00582e78.instr == NULL)
        kind = 1;
    (&data_00582e70)[kind].instr = p;
    (&data_00582e70)[kind].remaining = value;
}

void advance_simulation_pipeline(void)
{
    SInt32 i;
    SInt32 v;

    data_00582eb8 = NULL;
    data_00582ebc = NULL;
    i = 0;
    do {
        if ((&data_00582e70)[i].instr != NULL && (&data_00582e70)[i].remaining != 0)
            (&data_00582e70)[i].remaining--;
        i++;
    } while (i < 9);
    if (pending_opt_args != 0 && data_00582ed0[simulation_pipeline_index].completed != 0) {
        data_00582ed0[simulation_pipeline_index].instr = NULL;
        pending_opt_args--;
        data_00582ec0++;
        simulation_pipeline_index = (simulation_pipeline_index + 1) % 6;
        if (pending_opt_args != 0 && data_00582ed0[simulation_pipeline_index].completed != 0) {
            data_00582ed0[simulation_pipeline_index].instr = NULL;
            pending_opt_args--;
            data_00582ec0++;
            simulation_pipeline_index = (simulation_pipeline_index + 1) % 6;
        }
    }
    if (data_00582e78.instr != NULL && data_00582e78.remaining == 0) {
        SInt32 j;
        PCodeInstruction *q;
        q = data_00582e78.instr;
        for (j = 0; j < 6 && data_00582ed0[j].instr != q; j++)
            ;
        data_00582ed0[j].completed = 1;
        data_00582e78.instr = NULL;
        data_00582eb8 = q;
    }
    if (data_00582e90.instr != NULL && data_00582e90.remaining == 0) {
        SInt32 j;
        PCodeInstruction *q;
        q = data_00582e90.instr;
        for (j = 0; j < 6 && data_00582ed0[j].instr != q; j++)
            ;
        data_00582ed0[j].completed = 1;
        data_00582e90.instr = NULL;
    }
    if (data_00582ea8.instr != NULL && data_00582ea8.remaining == 0) {
        SInt32 j;
        PCodeInstruction *q;
        q = data_00582ea8.instr;
        for (j = 0; j < 6 && data_00582ed0[j].instr != q; j++)
            ;
        data_00582ed0[j].completed = 1;
        data_00582ea8.instr = NULL;
    }
    if (data_00582eb0.instr != NULL && data_00582eb0.remaining == 0) {
        SInt32 j;
        PCodeInstruction *q;
        q = data_00582eb0.instr;
        for (j = 0; j < 6 && data_00582ed0[j].instr != q; j++)
            ;
        data_00582ed0[j].completed = 1;
        data_00582eb0.instr = NULL;
    }
    if (data_00582e70.instr != NULL && data_00582e70.remaining == 0) {
        SInt32 j;
        PCodeInstruction *q;
        q = data_00582e70.instr;
        for (j = 0; j < 6 && data_00582ed0[j].instr != q; j++)
            ;
        data_00582ed0[j].completed = 1;
        data_00582e70.instr = NULL;
    }
    if (data_00582e80.instr != NULL && data_00582e80.remaining == 0) {
        SInt32 j;
        PCodeInstruction *q;
        q = data_00582e80.instr;
        for (j = 0; j < 6 && data_00582ed0[j].instr != q; j++)
            ;
        data_00582ed0[j].completed = 1;
        data_00582e80.instr = NULL;
        data_00582ebc = q;
    }
    {
        PCodeInstruction *p;
        SInt32 j;
        PCodeInstruction *q;
        SInt16 tag;
        if ((p = data_00582e98.instr) != NULL && data_00582e98.remaining == 0 &&
            ((tag = p->opcode) == 0xa8 || tag == 0xa9)) {
            q = data_00582e98.instr;
            for (j = 0; j < 6 && data_00582ed0[j].instr != q; j++)
                ;
            data_00582ed0[j].completed = 1;
            data_00582e98.instr = NULL;
        }
    }
    if (data_00582ea0.instr != NULL && data_00582ea0.remaining == 0 && data_00582ea8.instr == NULL) {
        SInt32 v;
        PCodeInstruction *q;
        v = data_00576f28[(q = data_00582ea0.instr)->opcode].stageCycles[2];
        data_00582ea8.instr = q;
        data_00582ea8.remaining = v;
        data_00582ea0.instr = NULL;
    }
    if (data_00582e98.instr != NULL && data_00582e98.remaining == 0 && data_00582ea0.instr == NULL) {
        SInt32 v;
        PCodeInstruction *q;
        v = data_00576f28[(q = data_00582e98.instr)->opcode].stageCycles[1];
        data_00582ea0.instr = q;
        data_00582ea0.remaining = v;
        data_00582e98.instr = NULL;
    }
    if (data_00582e88.instr != NULL && data_00582e88.remaining == 0 && data_00582e90.instr == NULL) {
        SInt32 v;
        PCodeInstruction *q;
        v = data_00576f28[(q = data_00582e88.instr)->opcode].stageCycles[1];
        data_00582e90.instr = q;
        data_00582e90.remaining = v;
        data_00582e88.instr = NULL;
    }
}

int get_opcode_table_first_entry(PCodeInstruction *instruction)
{
    return data_00576f28[instruction->opcode].stageCycles[3];
}
