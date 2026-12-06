#define CERROR_FILE "unknown.c"
#include "compiler/common.h"
#include "compiler/MachineSimulation604.h"
#include "compiler/enode.h"
#include "compiler/objects.h"
#include "compiler/types.h"
#include "compiler/PCode.h"
#include "compiler/Scheduler.h"

struct MachineInfo machine604 = {
    4,
    1,
#if VERSION >= VERSION_GC_1_3
    0,
#endif
    (SInt32 (*)(void *))get_size_rec_latency,
    fn_0052eb60,
    (SInt32 (*)(void *))can_issue_instruction,
    (void (*)(void *))assign_instruction_to_execution_unit,
    advance_instruction_stages_and_retire,
    (SInt32 (*)(void *))get_opcode_table_value,
#if VERSION >= VERSION_GC_1_3
    default_uses_vpermute_unit,
#endif
};

static MachineOpcodeInfo machineOpcodeInfo604[466] = {
    {8, 0, {0, 0, 0, 1}},   {8, 0, {0, 0, 0, 1}}, {8, 0, {0, 0, 0, 1}}, {8, 0, {0, 0, 0, 1}},   {8, 0, {0, 0, 0, 1}},
    {8, 0, {0, 0, 0, 1}},   {8, 0, {0, 0, 0, 1}}, {8, 0, {0, 0, 0, 1}}, {8, 0, {0, 0, 0, 1}},   {8, 0, {0, 0, 0, 1}},
    {8, 0, {0, 0, 0, 1}},   {8, 0, {0, 0, 0, 1}}, {8, 0, {0, 0, 0, 1}}, {8, 0, {0, 0, 0, 1}},   {8, 0, {0, 0, 0, 1}},
    {8, 0, {0, 0, 0, 1}},   {8, 0, {0, 0, 0, 1}}, {8, 0, {0, 0, 0, 1}}, {8, 0, {0, 0, 0, 1}},   {8, 0, {0, 0, 0, 1}},
    {8, 0, {0, 0, 0, 1}},   {6, 2, {1, 1, 0, 0}}, {6, 2, {1, 1, 0, 0}}, {6, 2, {1, 1, 0, 0}},   {6, 2, {1, 1, 0, 0}},
    {6, 2, {1, 1, 0, 0}},   {6, 2, {1, 1, 0, 0}}, {6, 2, {1, 1, 0, 0}}, {6, 2, {1, 1, 0, 0}},   {6, 2, {1, 1, 0, 0}},
    {6, 2, {1, 1, 0, 0}},   {6, 2, {1, 1, 0, 0}}, {6, 2, {1, 1, 0, 0}}, {6, 2, {1, 1, 0, 0}},   {6, 2, {1, 1, 0, 0}},
    {6, 2, {1, 1, 0, 0}},   {6, 2, {1, 1, 0, 0}}, {6, 2, {1, 1, 0, 0}}, {6, 2, {1, 1, 0, 0}},   {6, 2, {1, 1, 0, 0}},
    {6, 3, {1, 1, 0, 0}},   {6, 3, {1, 1, 0, 0}}, {6, 3, {1, 1, 0, 0}}, {6, 3, {1, 1, 0, 0}},   {6, 3, {1, 1, 0, 0}},
    {6, 3, {1, 1, 0, 0}},   {6, 3, {1, 1, 0, 0}}, {6, 3, {1, 1, 0, 0}}, {6, 3, {1, 1, 0, 0}},   {6, 3, {1, 1, 0, 0}},
    {6, 3, {1, 1, 0, 0}},   {6, 3, {1, 1, 0, 0}}, {6, 3, {1, 1, 0, 0}}, {6, 3, {1, 1, 0, 0}},   {6, 2, {1, 1, 0, 0}},
    {6, 2, {1, 1, 0, 0}},   {6, 2, {1, 1, 0, 0}}, {6, 2, {1, 1, 0, 0}}, {6, 2, {1, 1, 0, 0}},   {6, 2, {1, 1, 0, 0}},
    {0, 1, {1, 0, 0, 0}},   {0, 1, {1, 0, 0, 0}}, {0, 1, {1, 0, 0, 0}}, {0, 1, {1, 0, 0, 0}},   {0, 1, {1, 0, 0, 0}},
    {0, 1, {1, 0, 0, 0}},   {0, 1, {1, 0, 0, 0}}, {0, 1, {1, 0, 0, 0}}, {0, 1, {1, 0, 0, 0}},   {2, 20, {20, 0, 0, 0}},
    {2, 20, {20, 0, 0, 0}}, {2, 4, {4, 0, 0, 0}}, {2, 4, {4, 0, 0, 0}}, {2, 3, {3, 0, 0, 0}},   {2, 4, {4, 0, 0, 0}},
    {0, 1, {1, 0, 0, 0}},   {0, 1, {1, 0, 0, 0}}, {0, 1, {1, 0, 0, 0}}, {0, 1, {1, 0, 0, 0}},   {0, 1, {1, 0, 0, 0}},
    {0, 1, {1, 0, 0, 0}},   {0, 1, {1, 0, 0, 0}}, {0, 3, {1, 0, 0, 0}}, {0, 3, {1, 0, 0, 0}},   {0, 3, {1, 0, 0, 0}},
    {0, 3, {1, 0, 0, 0}},   {0, 1, {1, 0, 0, 0}}, {0, 1, {1, 0, 0, 0}}, {0, 1, {1, 0, 0, 0}},   {0, 1, {1, 0, 0, 0}},
    {0, 1, {1, 0, 0, 0}},   {0, 1, {1, 0, 0, 0}}, {0, 1, {1, 0, 0, 0}}, {0, 1, {1, 0, 0, 0}},   {0, 1, {1, 0, 0, 0}},
    {0, 1, {1, 0, 0, 0}},   {0, 1, {1, 0, 0, 0}}, {0, 1, {1, 0, 0, 0}}, {0, 1, {1, 0, 0, 0}},   {0, 1, {1, 0, 0, 0}},
    {0, 1, {1, 0, 0, 0}},   {0, 1, {1, 0, 0, 0}}, {0, 1, {1, 0, 0, 0}}, {0, 1, {1, 0, 0, 0}},   {0, 1, {1, 0, 0, 0}},
    {0, 1, {1, 0, 0, 0}},   {0, 1, {1, 0, 0, 0}}, {0, 1, {1, 0, 0, 0}}, {0, 1, {1, 0, 0, 0}},   {0, 1, {1, 0, 0, 0}},
    {8, 1, {1, 0, 0, 0}},   {8, 1, {1, 0, 0, 0}}, {8, 1, {1, 0, 0, 0}}, {8, 1, {1, 0, 0, 0}},   {8, 1, {1, 0, 0, 0}},
    {8, 1, {1, 0, 0, 0}},   {8, 1, {1, 0, 0, 0}}, {8, 1, {1, 0, 0, 0}}, {8, 1, {1, 0, 0, 0}},   {2, 1, {1, 0, 0, 0}},
    {2, 1, {1, 0, 0, 0}},   {2, 1, {1, 0, 0, 0}}, {2, 1, {1, 0, 0, 0}}, {2, 1, {1, 0, 0, 0}},   {2, 1, {1, 0, 0, 0}},
    {2, 1, {1, 0, 0, 0}},   {2, 1, {1, 0, 0, 0}}, {2, 3, {3, 0, 0, 0}}, {2, 3, {3, 0, 0, 0}},   {2, 3, {3, 0, 0, 0}},
    {2, 3, {3, 0, 0, 0}},   {3, 3, {1, 1, 1, 0}}, {3, 3, {1, 1, 1, 0}}, {6, 1, {0, 0, 0, 1}},   {6, 1, {0, 0, 0, 1}},
    {6, 1, {0, 0, 0, 1}},   {6, 1, {1, 0, 0, 1}}, {0, 1, {1, 0, 0, 0}}, {0, 1, {1, 0, 0, 0}},   {0, 1, {1, 0, 0, 0}},
    {0, 1, {1, 0, 0, 0}},   {0, 1, {1, 0, 0, 0}}, {6, 3, {1, 1, 0, 0}}, {6, 3, {1, 1, 0, 0}},   {6, 3, {1, 1, 0, 0}},
    {6, 3, {1, 1, 0, 0}},   {6, 3, {1, 1, 0, 0}}, {6, 3, {1, 1, 0, 0}}, {6, 3, {1, 1, 0, 0}},   {6, 3, {1, 1, 0, 0}},
    {6, 3, {1, 1, 0, 0}},   {6, 3, {1, 1, 0, 0}}, {6, 3, {1, 1, 0, 0}}, {6, 3, {1, 1, 0, 0}},   {6, 3, {1, 1, 0, 0}},
    {6, 3, {1, 1, 0, 0}},   {6, 3, {1, 1, 0, 0}}, {6, 3, {1, 1, 0, 0}}, {3, 3, {1, 1, 1, 0}},   {3, 3, {1, 1, 1, 0}},
    {3, 3, {1, 1, 1, 0}},   {3, 3, {1, 1, 1, 0}}, {3, 3, {1, 1, 1, 0}}, {3, 3, {1, 1, 1, 0}},   {3, 3, {1, 1, 1, 0}},
    {3, 3, {1, 1, 1, 0}},   {3, 3, {1, 1, 1, 0}}, {3, 3, {1, 1, 1, 0}}, {3, 32, {32, 0, 0, 0}}, {3, 18, {18, 0, 0, 0}},
    {3, 3, {1, 1, 1, 0}},   {3, 3, {1, 1, 1, 0}}, {3, 3, {1, 1, 1, 0}}, {3, 3, {1, 1, 1, 0}},   {3, 3, {1, 1, 1, 0}},
    {3, 3, {1, 1, 1, 0}},   {3, 3, {1, 1, 1, 0}}, {3, 3, {1, 1, 1, 0}}, {3, 18, {18, 0, 0, 0}}, {3, 3, {1, 1, 1, 0}},
    {3, 3, {1, 1, 1, 0}},   {3, 3, {1, 1, 1, 0}}, {3, 3, {1, 1, 1, 0}}, {3, 3, {1, 1, 1, 0}},   {3, 5, {1, 1, 1, 0}},
    {3, 5, {1, 1, 1, 0}},   {6, 1, {1, 0, 0, 0}}, {6, 1, {1, 0, 0, 0}}, {6, 1, {1, 0, 0, 0}},   {6, 1, {1, 0, 0, 0}},
    {6, 1, {1, 0, 0, 0}},   {6, 1, {1, 0, 0, 0}}, {6, 1, {1, 0, 0, 0}}, {2, 1, {1, 0, 0, 1}},   {2, 1, {1, 0, 0, 1}},
    {2, 1, {1, 0, 0, 0}},   {2, 1, {1, 0, 0, 0}}, {2, 1, {1, 0, 0, 0}}, {2, 1, {1, 0, 0, 0}},   {2, 1, {1, 0, 0, 0}},
    {2, 1, {1, 0, 0, 0}},   {2, 1, {1, 0, 0, 0}}, {2, 1, {1, 0, 0, 0}}, {2, 1, {1, 0, 0, 0}},   {2, 1, {1, 0, 0, 0}},
    {2, 1, {1, 0, 0, 0}},   {2, 1, {1, 0, 0, 0}}, {2, 1, {1, 0, 0, 1}}, {3, 1, {1, 0, 0, 0}},   {3, 1, {1, 0, 0, 0}},
    {2, 1, {1, 0, 0, 0}},   {2, 1, {1, 0, 0, 0}}, {2, 1, {1, 0, 0, 0}}, {2, 1, {1, 0, 0, 0}},   {2, 1, {1, 0, 0, 0}},
    {2, 1, {1, 0, 0, 1}},   {2, 1, {1, 0, 0, 1}}, {2, 1, {1, 0, 0, 1}}, {2, 1, {1, 0, 0, 1}},   {2, 1, {1, 0, 0, 0}},
    {2, 1, {1, 0, 0, 1}},   {2, 1, {1, 0, 0, 1}}, {2, 0, {0, 0, 0, 0}}, {2, 0, {0, 0, 0, 0}},   {2, 0, {0, 0, 0, 0}},
    {2, 0, {0, 0, 0, 0}},   {2, 0, {0, 0, 0, 0}}, {2, 0, {0, 0, 0, 0}}, {2, 0, {0, 0, 0, 0}},   {2, 0, {0, 0, 0, 0}},
    {2, 0, {0, 0, 0, 0}},   {2, 0, {0, 0, 0, 0}}, {2, 0, {0, 0, 0, 0}}, {2, 0, {0, 0, 0, 0}},   {2, 0, {0, 0, 0, 0}},
    {2, 0, {0, 0, 0, 0}},   {0, 0, {0, 0, 0, 0}}, {0, 0, {0, 0, 0, 0}}, {0, 0, {0, 0, 0, 0}},   {0, 0, {0, 0, 0, 0}},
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
    {0, 0, {0, 0, 0, 0}},   {0, 0, {0, 0, 0, 0}}, {0, 0, {0, 0, 0, 0}}, {0, 0, {0, 0, 0, 0}},   {0, 0, {0, 0, 0, 0}},
    {0, 0, {0, 0, 0, 0}},   {0, 0, {0, 0, 0, 0}}, {0, 0, {0, 0, 0, 0}}, {0, 0, {0, 0, 0, 0}},   {0, 0, {0, 0, 0, 0}},
    {0, 0, {0, 0, 0, 0}},   {0, 0, {0, 0, 0, 0}}, {0, 0, {0, 0, 0, 0}}, {0, 0, {0, 0, 0, 0}},   {0, 0, {0, 0, 0, 0}},
    {0, 0, {0, 0, 0, 0}},   {0, 0, {0, 0, 0, 0}}, {0, 0, {0, 0, 0, 0}}, {0, 0, {0, 0, 0, 0}},   {0, 0, {0, 0, 0, 0}},
    {0, 0, {0, 0, 0, 0}},   {0, 0, {0, 0, 0, 0}}, {0, 0, {0, 0, 0, 0}}, {0, 0, {0, 0, 0, 0}},   {0, 0, {0, 0, 0, 0}},
    {0, 0, {0, 0, 0, 0}},   {0, 0, {0, 0, 0, 0}}, {0, 0, {0, 0, 0, 0}}, {0, 0, {0, 0, 0, 0}},   {0, 0, {0, 0, 0, 0}},
    {0, 0, {0, 0, 0, 0}},   {0, 0, {0, 0, 0, 0}}, {0, 0, {0, 0, 0, 0}}, {0, 0, {0, 0, 0, 0}},   {0, 0, {0, 0, 0, 0}},
    {0, 0, {0, 0, 0, 0}},   {0, 0, {0, 0, 0, 0}}, {0, 0, {0, 0, 0, 0}}, {0, 0, {0, 0, 0, 0}},   {0, 0, {0, 0, 0, 0}},
    {0, 0, {0, 0, 0, 0}},   {0, 0, {0, 0, 0, 0}}, {0, 0, {0, 0, 0, 0}}, {0, 0, {0, 0, 0, 0}},   {0, 0, {0, 0, 0, 0}},
    {0, 0, {0, 0, 0, 0}},
};

static PipelineStage execution_unit_instructions;
static PipelineStage data_00582d98;
static PipelineStage data_00582da0;
static PipelineStage data_00582da8;
static PipelineStage data_00582db0;
static PipelineStage data_00582db8;
static PipelineStage data_00582dc0;
static PipelineStage data_00582dc8;
static PipelineStage data_00582dd0;
static PCodeInstruction *data_00582dd8;
static PCodeInstruction *data_00582ddc;
static int data_00582de0;
static SInt32 data_00582de4;
static SInt32 instruction_retire_index;
static unsigned int next_instruction_slot;
static CompletionEntry instruction_ring[16];

static void ZeroStages(PipelineStage *stages, SInt32 n)
{
    SInt32 i;
    for (i = 0; i < n; i++)
        stages[i].instr = NULL;
}

static void ZeroEntries(CompletionEntry *entries, SInt32 n)
{
    SInt32 i;
    for (i = 0; i < n; i++)
        entries[i].instr = NULL;
}

SInt32 get_size_rec_latency(PCodeInstruction *p)
{
    SInt32 n = machineOpcodeInfo604[p->opcode].latency;
    if (PCODE_FLAG_SET_F(p) & fRecordBit) {
        n += 2;
    }
    if (p->opcode == 0x27 || p->opcode == 0x36) {
        n += p->operand_count - 2;
    }
    return n;
}

void fn_0052eb60(void)
{
    ZeroStages(&execution_unit_instructions, 9);
    data_00582de0 = 0x10;
    data_00582de4 = 0;
    instruction_retire_index = 0;
    next_instruction_slot = 0;
    ZeroEntries(instruction_ring, 16);
    data_00582dd8 = NULL;
    data_00582ddc = NULL;
}

int can_issue_instruction(struct PCodeInstruction *instruction)
{
    unsigned int category;
    PCodeInstruction *candidate;
    PCodeInstruction *ref;
    int firstMissing;
    int secondMissing;
    int noFirst;
    int enabled;
    category = machineOpcodeInfo604[(int)instruction->opcode].executionUnit;
    enabled = data_00582de0;
    if (enabled == 0)
        return 0;
    if (category == 0) {
        firstMissing = noFirst = !execution_unit_instructions.instr;
        secondMissing = 0;
        if ((candidate = data_00582d98.instr) == NULL)
            secondMissing = 1;
        if (noFirst == 0 && secondMissing == 0)
            return 0;
        if (firstMissing != 0 && secondMissing != 0)
            return 1;
        if (firstMissing == 0)
            candidate = execution_unit_instructions.instr;
        if (Scheduler_ReturnZero(instruction, candidate, 0) != 0)
            return 0;
        ref = data_00582dd8;
        if (Scheduler_ReturnZero(instruction, ref, 0) != 0)
            return 0;
        ref = data_00582ddc;
        if (Scheduler_ReturnZero(instruction, ref, 0) != 0)
            return 0;
    } else if ((&execution_unit_instructions)[category].instr != NULL) {
        return 0;
    }
    return 1;
}

void assign_instruction_to_execution_unit(struct PCodeInstruction *instruction)
{
    unsigned int index;
    int value;
    unsigned int opcode = instruction->opcode;
    index = machineOpcodeInfo604[opcode].executionUnit;
    value = machineOpcodeInfo604[opcode].stageCycles[0];
    if ((index == 0) && (execution_unit_instructions.instr != NULL)) {
        index = 1;
    }
    data_00582de4 = 1 + data_00582de4;
    data_00582de0 = data_00582de0 + -1;
    instruction_ring[next_instruction_slot].instr = instruction;
    instruction_ring[next_instruction_slot].completed = 0;
    next_instruction_slot = next_instruction_slot + 1 & 0xf;
    (&execution_unit_instructions)[index].instr = instruction;
    (&execution_unit_instructions)[index].remaining = value;
}

void advance_instruction_stages_and_retire(void)
{
    SInt32 count;
    SInt32 slotIndex;
    SInt32 retiredCount;

    data_00582dd8 = NULL;
    data_00582ddc = NULL;

    slotIndex = 0;
    do {
        if ((&execution_unit_instructions)[slotIndex].instr != NULL &&
            (&execution_unit_instructions)[slotIndex].remaining != 0)
            (&execution_unit_instructions)[slotIndex].remaining--;
        slotIndex++;
    } while (slotIndex < 9);

    retiredCount = 0;
    do {
        if (data_00582de4 == 0)
            break;
        if (instruction_ring[instruction_retire_index].completed == 0)
            break;
        instruction_ring[instruction_retire_index].instr = NULL;
        data_00582de4--;
        data_00582de0++;
        instruction_retire_index = (instruction_retire_index + 1) & 0xF;
        retiredCount++;
    } while (retiredCount < 5);

    if (execution_unit_instructions.instr != NULL && execution_unit_instructions.remaining == 0) {
        SInt32 ringIndex;
        PCodeInstruction *object;
        object = execution_unit_instructions.instr;
        ringIndex = 0;
        while (ringIndex < 16 && instruction_ring[ringIndex].instr != object)
            ringIndex++;
        instruction_ring[ringIndex].completed = 1;
        execution_unit_instructions.instr = NULL;
        data_00582dd8 = object;
    }

    if (data_00582d98.instr != NULL && data_00582d98.remaining == 0) {
        SInt32 ringIndex;
        PCodeInstruction *object;
        object = data_00582d98.instr;
        ringIndex = 0;
        while (ringIndex < 16 && instruction_ring[ringIndex].instr != object)
            ringIndex++;
        instruction_ring[ringIndex].completed = 1;
        data_00582d98.instr = NULL;
        data_00582ddc = object;
    }

    if (data_00582da0.instr != NULL && data_00582da0.remaining == 0) {
        SInt32 ringIndex;
        PCodeInstruction *object;
        object = data_00582da0.instr;
        ringIndex = 0;
        while (ringIndex < 16 && instruction_ring[ringIndex].instr != object)
            ringIndex++;
        instruction_ring[ringIndex].completed = 1;
        data_00582da0.instr = NULL;
    }

    if (data_00582dc8.instr != NULL && data_00582dc8.remaining == 0) {
        SInt32 ringIndex;
        PCodeInstruction *object;
        object = data_00582dc8.instr;
        ringIndex = 0;
        while (ringIndex < 16 && instruction_ring[ringIndex].instr != object)
            ringIndex++;
        instruction_ring[ringIndex].completed = 1;
        data_00582dc8.instr = NULL;
    }

    if (data_00582db8.instr != NULL && data_00582db8.remaining == 0) {
        SInt32 ringIndex;
        PCodeInstruction *object;
        object = data_00582db8.instr;
        ringIndex = 0;
        while (ringIndex < 16 && instruction_ring[ringIndex].instr != object)
            ringIndex++;
        instruction_ring[ringIndex].completed = 1;
        data_00582db8.instr = NULL;
    }

    if (data_00582dd0.instr != NULL && data_00582dd0.remaining == 0) {
        SInt32 ringIndex;
        PCodeInstruction *object;
        object = data_00582dd0.instr;
        ringIndex = 0;
        while (ringIndex < 16 && instruction_ring[ringIndex].instr != object)
            ringIndex++;
        instruction_ring[ringIndex].completed = 1;
        data_00582dd0.instr = NULL;
    }

    {
        SInt32 ringIndex;
        PCodeInstruction *object;
        if ((object = data_00582da8.instr) != NULL && data_00582da8.remaining == 0 &&
            (object->opcode == 0xa8 || object->opcode == 0xa9)) {
            PCodeInstruction *slotObject;
            slotObject = data_00582da8.instr;
            ringIndex = 0;
            while (ringIndex < 16 && instruction_ring[ringIndex].instr != slotObject)
                ringIndex++;
            instruction_ring[ringIndex].completed = 1;
            data_00582da8.instr = NULL;
        }
    }

    if (data_00582db0.instr != NULL && data_00582db0.remaining == 0 && data_00582db8.instr == NULL) {
        SInt32 count;
        PCodeInstruction *object;
        count = machineOpcodeInfo604[(object = data_00582db0.instr)->opcode].stageCycles[2];
        data_00582db8.instr = object;
        data_00582db8.remaining = count;
        data_00582db0.instr = NULL;
    }

    if (data_00582da8.instr != NULL && data_00582da8.remaining == 0 && data_00582db0.instr == NULL) {
        PCodeInstruction *object;
        count = machineOpcodeInfo604[(object = data_00582da8.instr)->opcode].stageCycles[1];
        data_00582db0.instr = object;
        data_00582db0.remaining = count;
        data_00582da8.instr = NULL;
    }

    if (data_00582dc0.instr != NULL && data_00582dc0.remaining == 0 && data_00582dc8.instr == NULL) {
        SInt32 count;
        PCodeInstruction *object;
        count = machineOpcodeInfo604[(object = data_00582dc0.instr)->opcode].stageCycles[1];
        data_00582dc8.instr = object;
        data_00582dc8.remaining = count;
        data_00582dc0.instr = NULL;
    }
}

int get_opcode_table_value(PCodeInstruction *instruction)
{
    return machineOpcodeInfo604[instruction->opcode].stageCycles[3];
}
