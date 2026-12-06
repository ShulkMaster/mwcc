#define CERROR_FILE "unknown.c"
#include "compiler/common.h"
#include "compiler/MachineSimulation603e.h"
#include "compiler/enode.h"
#include "compiler/objects.h"
#include "compiler/types.h"
#include "compiler/PCode.h"
#include "compiler/Scheduler.h"

struct MachineInfo machine603e = {
    2,
    1,
#if VERSION >= VERSION_GC_1_3
    0,
#endif
    (SInt32 (*)(void *))fn_0052e640,
    fn_0052e590,
    (SInt32 (*)(void *))is_instruction_issuable,
    (void (*)(void *))fn_0052e450,
    fn_0052e110,
    (SInt32 (*)(void *))get_instruction_opcode_table_value,
#if VERSION >= VERSION_GC_1_3
    default_uses_vpermute_unit,
#endif
};

static MachineOpcodeInfo machineOpcodeInfo[466] = {
    {0, 0, {0, 0, 0, 1}},   {0, 0, {0, 0, 0, 1}}, {0, 0, {0, 0, 0, 1}}, {0, 0, {0, 0, 0, 1}},   {0, 0, {0, 0, 0, 1}},
    {0, 0, {0, 0, 0, 1}},   {0, 0, {0, 0, 0, 1}}, {0, 0, {0, 0, 0, 1}}, {0, 0, {0, 0, 0, 1}},   {0, 0, {0, 0, 0, 1}},
    {0, 0, {0, 0, 0, 1}},   {0, 0, {0, 0, 0, 1}}, {0, 0, {0, 0, 0, 1}}, {0, 0, {0, 0, 0, 1}},   {0, 0, {0, 0, 0, 1}},
    {0, 0, {0, 0, 0, 1}},   {0, 0, {0, 0, 0, 1}}, {0, 0, {0, 0, 0, 1}}, {0, 0, {0, 0, 0, 1}},   {0, 0, {0, 0, 0, 1}},
    {0, 0, {0, 0, 0, 1}},   {2, 2, {1, 1, 0, 0}}, {2, 2, {1, 1, 0, 0}}, {2, 2, {1, 1, 0, 0}},   {2, 2, {1, 1, 0, 0}},
    {2, 2, {1, 1, 0, 0}},   {2, 2, {1, 1, 0, 0}}, {2, 2, {1, 1, 0, 0}}, {2, 2, {1, 1, 0, 0}},   {2, 2, {1, 1, 0, 0}},
    {2, 2, {1, 1, 0, 0}},   {2, 2, {1, 1, 0, 0}}, {2, 2, {1, 1, 0, 0}}, {2, 2, {1, 1, 0, 0}},   {2, 2, {1, 1, 0, 0}},
    {2, 2, {1, 1, 0, 0}},   {2, 2, {1, 1, 0, 0}}, {2, 2, {1, 1, 0, 0}}, {2, 2, {1, 1, 0, 0}},   {2, 2, {1, 1, 0, 0}},
    {2, 2, {1, 1, 0, 0}},   {2, 2, {1, 1, 0, 0}}, {2, 2, {1, 1, 0, 0}}, {2, 2, {1, 1, 0, 0}},   {2, 2, {1, 1, 0, 0}},
    {2, 2, {1, 1, 0, 0}},   {2, 2, {1, 1, 0, 0}}, {2, 2, {1, 1, 0, 0}}, {2, 2, {1, 1, 0, 0}},   {2, 2, {1, 1, 0, 0}},
    {2, 2, {1, 1, 0, 0}},   {2, 2, {1, 1, 0, 0}}, {2, 2, {1, 1, 0, 0}}, {2, 2, {1, 1, 0, 0}},   {2, 2, {1, 1, 0, 0}},
    {2, 2, {1, 1, 0, 0}},   {2, 2, {1, 1, 0, 0}}, {2, 2, {1, 1, 0, 0}}, {2, 2, {1, 1, 0, 0}},   {2, 2, {1, 1, 0, 0}},
    {1, 1, {1, 0, 0, 0}},   {1, 1, {1, 0, 0, 0}}, {1, 1, {1, 0, 0, 0}}, {1, 1, {1, 0, 0, 0}},   {1, 1, {1, 0, 0, 0}},
    {1, 1, {1, 0, 0, 0}},   {1, 1, {1, 0, 0, 0}}, {1, 1, {1, 0, 0, 0}}, {1, 1, {1, 0, 0, 0}},   {1, 37, {37, 0, 0, 0}},
    {1, 37, {37, 0, 0, 0}}, {1, 5, {5, 0, 0, 0}}, {1, 5, {5, 0, 0, 0}}, {1, 3, {3, 0, 0, 0}},   {1, 5, {5, 0, 0, 0}},
    {1, 1, {1, 0, 0, 0}},   {1, 1, {1, 0, 0, 0}}, {1, 1, {1, 0, 0, 0}}, {1, 1, {1, 0, 0, 0}},   {1, 1, {1, 0, 0, 0}},
    {1, 1, {1, 0, 0, 0}},   {1, 1, {1, 0, 0, 0}}, {1, 3, {1, 0, 0, 0}}, {1, 3, {1, 0, 0, 0}},   {1, 3, {1, 0, 0, 0}},
    {1, 3, {1, 0, 0, 0}},   {1, 1, {1, 0, 0, 0}}, {1, 1, {1, 0, 0, 0}}, {1, 1, {1, 0, 0, 0}},   {1, 1, {1, 0, 0, 0}},
    {1, 1, {1, 0, 0, 0}},   {1, 1, {1, 0, 0, 0}}, {1, 1, {1, 0, 0, 0}}, {1, 1, {1, 0, 0, 0}},   {1, 1, {1, 0, 0, 0}},
    {1, 1, {1, 0, 0, 0}},   {1, 1, {1, 0, 0, 0}}, {1, 1, {1, 0, 0, 0}}, {1, 1, {1, 0, 0, 0}},   {1, 1, {1, 0, 0, 0}},
    {1, 1, {1, 0, 0, 0}},   {1, 1, {1, 0, 0, 0}}, {1, 1, {1, 0, 0, 0}}, {1, 1, {1, 0, 0, 0}},   {1, 1, {1, 0, 0, 0}},
    {1, 1, {1, 0, 0, 0}},   {1, 1, {1, 0, 0, 0}}, {1, 1, {1, 0, 0, 0}}, {1, 1, {1, 0, 0, 0}},   {1, 1, {1, 0, 0, 0}},
    {7, 1, {1, 0, 0, 0}},   {7, 1, {1, 0, 0, 0}}, {7, 1, {1, 0, 0, 0}}, {7, 1, {1, 0, 0, 0}},   {7, 1, {1, 0, 0, 0}},
    {7, 1, {1, 0, 0, 0}},   {7, 1, {1, 0, 0, 0}}, {7, 1, {1, 0, 0, 0}}, {7, 1, {1, 0, 0, 0}},   {7, 2, {2, 0, 0, 0}},
    {7, 2, {2, 0, 0, 0}},   {7, 2, {2, 0, 0, 0}}, {7, 1, {1, 0, 0, 0}}, {7, 1, {1, 0, 0, 1}},   {7, 1, {1, 0, 0, 1}},
    {7, 1, {1, 0, 0, 1}},   {7, 1, {1, 0, 0, 1}}, {7, 1, {1, 0, 0, 0}}, {7, 1, {1, 0, 0, 0}},   {7, 1, {1, 0, 0, 0}},
    {7, 1, {1, 0, 0, 0}},   {4, 3, {1, 1, 1, 0}}, {4, 3, {1, 1, 1, 0}}, {7, 1, {1, 0, 0, 1}},   {7, 1, {1, 0, 0, 1}},
    {7, 1, {1, 0, 0, 1}},   {7, 1, {1, 0, 0, 1}}, {1, 1, {1, 0, 0, 0}}, {1, 1, {1, 0, 0, 0}},   {1, 1, {1, 0, 0, 0}},
    {1, 1, {1, 0, 0, 0}},   {1, 1, {1, 0, 0, 0}}, {2, 2, {1, 1, 0, 0}}, {2, 2, {1, 1, 0, 0}},   {2, 2, {1, 1, 0, 0}},
    {2, 2, {1, 1, 0, 0}},   {2, 2, {1, 1, 0, 0}}, {2, 2, {1, 1, 0, 0}}, {2, 2, {1, 1, 0, 0}},   {2, 2, {1, 1, 0, 0}},
    {2, 2, {1, 1, 0, 0}},   {2, 2, {1, 1, 0, 0}}, {2, 2, {1, 1, 0, 0}}, {2, 2, {1, 1, 0, 0}},   {2, 2, {1, 1, 0, 0}},
    {2, 2, {1, 1, 0, 0}},   {2, 2, {1, 1, 0, 0}}, {2, 2, {1, 1, 0, 0}}, {4, 3, {1, 1, 1, 0}},   {4, 3, {1, 1, 1, 0}},
    {4, 3, {1, 1, 1, 0}},   {4, 3, {1, 1, 1, 0}}, {4, 3, {1, 1, 1, 0}}, {4, 3, {1, 1, 1, 0}},   {4, 3, {1, 1, 1, 0}},
    {4, 3, {1, 1, 1, 0}},   {4, 4, {2, 1, 1, 0}}, {4, 3, {1, 1, 1, 0}}, {4, 33, {33, 0, 0, 0}}, {4, 18, {18, 0, 0, 0}},
    {4, 4, {2, 1, 1, 0}},   {4, 3, {1, 1, 1, 0}}, {4, 4, {2, 1, 1, 0}}, {4, 3, {1, 1, 1, 0}},   {4, 4, {2, 1, 1, 0}},
    {4, 3, {1, 1, 1, 0}},   {4, 4, {2, 1, 1, 0}}, {4, 3, {1, 1, 1, 0}}, {4, 18, {18, 0, 0, 0}}, {4, 3, {1, 1, 1, 0}},
    {4, 3, {1, 1, 1, 0}},   {4, 3, {1, 1, 1, 0}}, {4, 3, {1, 1, 1, 0}}, {4, 3, {1, 1, 1, 0}},   {4, 5, {1, 1, 1, 0}},
    {4, 5, {1, 1, 1, 0}},   {2, 1, {1, 0, 0, 0}}, {2, 1, {1, 0, 0, 0}}, {2, 1, {1, 0, 0, 0}},   {2, 1, {1, 0, 0, 0}},
    {2, 1, {1, 0, 0, 0}},   {2, 1, {1, 0, 0, 0}}, {2, 1, {1, 0, 0, 0}}, {1, 1, {1, 0, 0, 1}},   {1, 1, {1, 0, 0, 1}},
    {1, 1, {1, 0, 0, 0}},   {1, 1, {1, 0, 0, 0}}, {1, 1, {1, 0, 0, 0}}, {1, 1, {1, 0, 0, 0}},   {1, 1, {1, 0, 0, 0}},
    {1, 1, {1, 0, 0, 0}},   {1, 1, {1, 0, 0, 0}}, {1, 1, {1, 0, 0, 0}}, {1, 1, {1, 0, 0, 0}},   {1, 1, {1, 0, 0, 0}},
    {1, 1, {1, 0, 0, 0}},   {1, 1, {1, 0, 0, 0}}, {1, 1, {1, 0, 0, 1}}, {4, 1, {1, 0, 0, 0}},   {4, 1, {1, 0, 0, 0}},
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

static PipelineStage instruction_timing_slots;
static PipelineStage data_00582d20;
static PipelineStage data_00582d28;
static PipelineStage data_00582d30;
static PipelineStage data_00582d38;
static PipelineStage queuedInstruction;
static PipelineStage data_00582d48;
static PipelineStage data_00582d50;
static int data_00582d58;
static int data_00582d5c;
static unsigned int data_00582d60;
static unsigned int data_00582d64;
static CompletionEntry instruction_completion_entries[5];

SInt32 fn_0052e640(PCodeInstruction *p)
{
    SInt32 n = machineOpcodeInfo[p->opcode].latency;
    if (PCODE_FLAG_SET_F(p) & fRecordBit) {
        n += 2;
    }
    if (p->opcode == 0x27 || p->opcode == 0x36) {
        n += p->operand_count - 2;
    }
    return n;
}

void fn_0052e590(void)
{
    instruction_timing_slots.instr = NULL;
    data_00582d20.instr = NULL;
    data_00582d28.instr = NULL;
    data_00582d30.instr = NULL;
    data_00582d38.instr = NULL;
    queuedInstruction.instr = NULL;
    data_00582d48.instr = NULL;
    data_00582d50.instr = NULL;
    data_00582d58 = 5;
    data_00582d5c = 0;
    data_00582d60 = 0;
    data_00582d64 = 0;
    instruction_completion_entries[0].instr = NULL;
    instruction_completion_entries[1].instr = NULL;
    instruction_completion_entries[2].instr = NULL;
    instruction_completion_entries[3].instr = NULL;
    instruction_completion_entries[4].instr = NULL;
}

int is_instruction_issuable(PCodeInstruction *instr)
{
    UInt32 unit;
    PCodeInstruction *list;
    PCodeInstruction *ref;

    if (!data_00582d58)
        return 0;
    unit = machineOpcodeInfo[instr->opcode].executionUnit;
    if ((&instruction_timing_slots)[unit].instr) {
        if (unit == 1) {
            switch (instr->opcode) {
                case PC_ADD:
                case PC_ADDC:
                case PC_ADDI:
                case PC_ADDIS:
                case PC_CMPI:
                case PC_CMP:
                case PC_CMPLI:
                case PC_CMPL:
                    list = instr;
                    ref = data_00582d20.instr;
                    if (Scheduler_ReturnZero(list, ref, 0))
                        return 0;
                    if (!data_00582d50.instr)
                        return 1;
                    break;
            }
        }
        return 0;
    }
    if ((instr->flags & fIsWrite) && (&instruction_timing_slots)[3].instr &&
        ((&instruction_timing_slots)[3].instr->flags & fIsWrite))
        return 0;
    return 1;
}

void fn_0052e450(struct PCodeInstruction *instruction)
{
    unsigned int kind;
    int opcodeIndex;
    int opcodeValue;

    opcodeIndex = instruction->opcode;
    kind = machineOpcodeInfo[opcodeIndex].executionUnit;
    opcodeValue = machineOpcodeInfo[opcodeIndex].stageCycles[0];
    if ((kind == 1) && (data_00582d20.instr != NULL)) {
        kind = 7;
    }
    data_00582d5c++;
    data_00582d58--;
    instruction_completion_entries[data_00582d64].instr = instruction,
    instruction_completion_entries[data_00582d64].completed = 0;
    data_00582d64 = (data_00582d64 + 1) % 5;
    (&instruction_timing_slots)[kind].instr = instruction;
    (&instruction_timing_slots)[kind].remaining = opcodeValue;
}

void fn_0052e110(void)
{
    int slot;
    int index20;
    int index30;
    int index48;
    int index50;
    int index18;
    struct PCodeInstruction *instruction;
    int index38;
    short opcode;
    struct PCodeInstruction *pending38;
    int cycles28;
    struct PCodeInstruction *pending48;
    struct PCodeInstruction *pending20;
    struct PCodeInstruction *pending50;
    struct PCodeInstruction *pending30;
    int cycles40;
    int cycles38;
    struct PCodeInstruction *queued;
    struct PCodeInstruction *queued28;
    slot = 0;
    do {
        if ((&instruction_timing_slots)[slot].instr != NULL && (&instruction_timing_slots)[slot].remaining != 0)
            (&instruction_timing_slots)[slot].remaining -= 1;
        slot++;
    } while (slot < 8);
    if (data_00582d5c != 0 && instruction_completion_entries[data_00582d60].completed != 0) {
        instruction_completion_entries[data_00582d60].instr = NULL;
        data_00582d5c -= 1;
        data_00582d58 += 1;
        data_00582d60 = (data_00582d60 + 1) % 5;
        if (data_00582d5c != 0 && instruction_completion_entries[data_00582d60].completed != 0) {
            instruction_completion_entries[data_00582d60].instr = NULL;
            data_00582d5c -= 1;
            data_00582d58 += 1;
            data_00582d60 = (data_00582d60 + 1) % 5;
        }
    }
    if (data_00582d20.instr != NULL && data_00582d20.remaining == 0) {
        pending20 = data_00582d20.instr;
        index20 = 0;
        while (index20 < 5 && instruction_completion_entries[index20].instr != pending20) {
            index20 = index20 + 1;
        }
        instruction_completion_entries[index20].completed = 1;
        data_00582d20.instr = NULL;
    }
    if (data_00582d30.instr != NULL && data_00582d30.remaining == 0) {
        pending30 = data_00582d30.instr;
        index30 = 0;
        while (index30 < 5 && instruction_completion_entries[index30].instr != pending30) {
            index30 = index30 + 1;
        }
        instruction_completion_entries[index30].completed = 1;
        data_00582d30.instr = NULL;
    }
    if (data_00582d48.instr != NULL && data_00582d48.remaining == 0) {
        pending48 = data_00582d48.instr;
        index48 = 0;
        while (index48 < 5 && instruction_completion_entries[index48].instr != pending48) {
            index48 = index48 + 1;
        }
        instruction_completion_entries[index48].completed = 1;
        data_00582d48.instr = NULL;
    }
    if (data_00582d50.instr != NULL && data_00582d50.remaining == 0) {
        pending50 = data_00582d50.instr;
        index50 = 0;
        while (index50 < 5 && instruction_completion_entries[index50].instr != pending50) {
            index50 = index50 + 1;
        }
        instruction_completion_entries[index50].completed = 1;
        data_00582d50.instr = NULL;
    }
    if (instruction_timing_slots.instr != NULL && instruction_timing_slots.remaining == 0) {
        struct PCodeInstruction *pending18 = instruction_timing_slots.instr;
        index18 = 0;
        while (index18 < 5 && instruction_completion_entries[index18].instr != pending18)
            index18++;
        instruction_completion_entries[index18].completed = 1;
        instruction_timing_slots.instr = NULL;
    }
    instruction = data_00582d38.instr;
    if (instruction != NULL && data_00582d38.remaining == 0 &&
        ((opcode = instruction->opcode) == 168 || opcode == 169)) {
        pending38 = data_00582d38.instr;
        index38 = 0;
        while (index38 < 5 && instruction_completion_entries[index38].instr != pending38) {
            index38 = index38 + 1;
        }
        instruction_completion_entries[index38].completed = 1;
        data_00582d38.instr = NULL;
    }
    if (queuedInstruction.instr != NULL && queuedInstruction.remaining == 0 && data_00582d48.instr == NULL) {
        cycles40 = machineOpcodeInfo[(queued = queuedInstruction.instr)->opcode].stageCycles[2];
        data_00582d48.instr = queued;
        data_00582d48.remaining = cycles40;
        queuedInstruction.instr = NULL;
    }
    if (data_00582d38.instr != NULL && data_00582d38.remaining == 0 && queuedInstruction.instr == NULL) {
        cycles38 = machineOpcodeInfo[(queued = data_00582d38.instr)->opcode].stageCycles[1];
        queuedInstruction.instr = queued;
        queuedInstruction.remaining = cycles38;
        data_00582d38.instr = NULL;
    }
    if (data_00582d28.instr != NULL && data_00582d28.remaining == 0 && data_00582d30.instr == NULL) {
        cycles28 = machineOpcodeInfo[(queued28 = data_00582d28.instr)->opcode].stageCycles[1];
        data_00582d30.instr = queued28;
        data_00582d30.remaining = cycles28;
        data_00582d28.instr = NULL;
    }
}

int get_instruction_opcode_table_value(PCodeInstruction *instruction)
{
    return machineOpcodeInfo[instruction->opcode].stageCycles[3];
}
