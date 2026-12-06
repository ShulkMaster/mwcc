#define CERROR_FILE "unknown.c"
#include "compiler/common.h"
#include "compiler/MachineSimulation7400.h"
#include "compiler/enode.h"
#include "compiler/objects.h"
#include "compiler/types.h"
#include "compiler/PCode.h"
#include "compiler/Scheduler.h"

struct MachineInfo machine7400 = {
    2,
    1,
#if VERSION >= VERSION_GC_1_3
    0,
#endif
    (SInt32 (*)(void *))get_adjusted_opcode_table_value,
    reset_pipeline_state,
    (SInt32 (*)(void *))can_issue_instruction_in_pipeline_slots,
    (void (*)(void *))queue_instruction,
    advance_pipeline,
    (SInt32 (*)(void *))lookup_instruction_opcode_entry,
#if VERSION >= VERSION_GC_1_3
    fn_0052f370,
#endif
};

static struct OpcodeScheduleInfo data_00577660[466] = {
    {0, 0, 0, 0, 0, 0, 0},   {0, 0, 0, 0, 0, 0, 0},   {0, 0, 0, 0, 0, 0, 0},   {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},   {0, 0, 0, 0, 0, 0, 0},   {0, 0, 0, 0, 0, 0, 0},   {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},   {0, 0, 0, 0, 0, 0, 0},   {0, 0, 0, 0, 0, 0, 0},   {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},   {0, 0, 0, 0, 0, 0, 0},   {0, 0, 0, 0, 0, 0, 0},   {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},   {0, 0, 0, 0, 0, 0, 0},   {0, 0, 0, 0, 0, 0, 0},   {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},   {3, 2, 1, 1, 0, 0, 0},   {3, 2, 1, 1, 0, 0, 0},   {3, 2, 1, 1, 0, 0, 0},
    {3, 2, 1, 1, 0, 0, 0},   {3, 2, 1, 1, 0, 0, 0},   {3, 2, 1, 1, 0, 0, 0},   {3, 2, 1, 1, 0, 0, 0},
    {3, 2, 1, 1, 0, 0, 0},   {3, 2, 1, 1, 0, 0, 0},   {3, 2, 1, 1, 0, 0, 0},   {3, 2, 1, 1, 0, 0, 0},
    {3, 2, 1, 1, 0, 0, 0},   {3, 2, 1, 1, 0, 0, 0},   {3, 2, 1, 1, 0, 0, 0},   {3, 2, 1, 1, 0, 0, 0},
    {3, 2, 1, 1, 0, 0, 0},   {3, 2, 1, 1, 0, 0, 0},   {3, 2, 1, 1, 0, 0, 0},   {3, 2, 1, 1, 0, 0, 0},
    {3, 2, 1, 1, 0, 0, 0},   {3, 2, 1, 1, 0, 0, 0},   {3, 2, 1, 1, 0, 0, 0},   {3, 2, 1, 1, 0, 0, 0},
    {3, 2, 1, 1, 0, 0, 0},   {3, 2, 1, 1, 0, 0, 0},   {3, 2, 1, 1, 0, 0, 0},   {3, 2, 1, 1, 0, 0, 0},
    {3, 2, 1, 1, 0, 0, 0},   {3, 2, 1, 1, 0, 0, 0},   {3, 2, 1, 1, 0, 0, 0},   {3, 2, 1, 1, 0, 0, 0},
    {3, 2, 1, 1, 0, 0, 0},   {3, 2, 1, 1, 0, 0, 0},   {3, 2, 1, 1, 0, 0, 0},   {3, 3, 1, 2, 0, 0, 0},
    {3, 3, 1, 2, 0, 0, 0},   {3, 2, 1, 1, 0, 0, 0},   {3, 2, 1, 1, 0, 0, 0},   {3, 3, 1, 2, 0, 0, 0},
    {2, 1, 1, 0, 0, 0, 0},   {2, 1, 1, 0, 0, 0, 0},   {2, 1, 1, 0, 0, 0, 0},   {2, 1, 1, 0, 0, 0, 0},
    {2, 1, 1, 0, 0, 0, 0},   {2, 1, 1, 0, 0, 0, 0},   {2, 1, 1, 0, 0, 0, 0},   {2, 1, 1, 0, 0, 0, 0},
    {2, 1, 1, 0, 0, 0, 0},   {1, 19, 19, 0, 0, 0, 0}, {1, 19, 19, 0, 0, 0, 0}, {1, 5, 5, 0, 0, 0, 0},
    {1, 6, 5, 0, 0, 0, 0},   {1, 3, 3, 0, 0, 0, 0},   {1, 5, 5, 0, 0, 0, 0},   {2, 1, 1, 0, 0, 0, 0},
    {2, 1, 1, 0, 0, 0, 0},   {2, 1, 1, 0, 0, 0, 0},   {2, 1, 1, 0, 0, 0, 0},   {2, 1, 1, 0, 0, 0, 0},
    {2, 1, 1, 0, 0, 0, 0},   {2, 1, 1, 0, 0, 0, 0},   {2, 3, 1, 0, 0, 0, 0},   {2, 3, 1, 0, 0, 0, 0},
    {2, 3, 1, 0, 0, 0, 0},   {2, 3, 1, 0, 0, 0, 0},   {2, 1, 1, 0, 0, 0, 0},   {2, 1, 1, 0, 0, 0, 0},
    {2, 1, 1, 0, 0, 0, 0},   {2, 1, 1, 0, 0, 0, 0},   {2, 1, 1, 0, 0, 0, 0},   {2, 1, 1, 0, 0, 0, 0},
    {2, 1, 1, 0, 0, 0, 0},   {2, 1, 1, 0, 0, 0, 0},   {2, 1, 1, 0, 0, 0, 0},   {2, 1, 1, 0, 0, 0, 0},
    {2, 1, 1, 0, 0, 0, 0},   {2, 1, 1, 0, 0, 0, 0},   {2, 1, 1, 0, 0, 0, 0},   {2, 1, 1, 0, 0, 0, 0},
    {2, 1, 1, 0, 0, 0, 0},   {2, 1, 1, 0, 0, 0, 0},   {2, 1, 1, 0, 0, 0, 0},   {2, 1, 1, 0, 0, 0, 0},
    {2, 1, 1, 0, 0, 0, 0},   {2, 1, 1, 0, 0, 0, 0},   {2, 1, 1, 0, 0, 0, 0},   {2, 1, 1, 0, 0, 0, 0},
    {2, 1, 1, 0, 0, 0, 0},   {2, 1, 1, 0, 0, 0, 0},   {8, 1, 1, 0, 0, 0, 1},   {8, 1, 1, 0, 0, 0, 1},
    {8, 1, 1, 0, 0, 0, 1},   {8, 1, 1, 0, 0, 0, 1},   {8, 1, 1, 0, 0, 0, 1},   {8, 1, 1, 0, 0, 0, 1},
    {8, 1, 1, 0, 0, 0, 1},   {8, 1, 1, 0, 0, 0, 1},   {8, 1, 1, 0, 0, 0, 1},   {8, 2, 2, 0, 0, 0, 1},
    {8, 2, 2, 0, 0, 0, 1},   {8, 2, 2, 0, 0, 0, 1},   {8, 1, 1, 0, 0, 0, 1},   {8, 1, 1, 0, 0, 0, 1},
    {8, 2, 2, 0, 0, 0, 1},   {8, 1, 1, 0, 0, 0, 0},   {8, 3, 3, 0, 0, 0, 1},   {8, 1, 1, 0, 0, 0, 1},
    {8, 1, 1, 0, 0, 0, 1},   {8, 1, 1, 0, 0, 0, 1},   {8, 1, 1, 0, 0, 0, 1},   {5, 3, 1, 1, 1, 0, 0},
    {5, 3, 1, 1, 1, 0, 0},   {8, 1, 1, 0, 0, 0, 1},   {8, 2, 2, 0, 0, 0, 1},   {8, 3, 3, 0, 0, 0, 1},
    {8, 2, 2, 0, 0, 0, 1},   {2, 1, 1, 0, 0, 0, 0},   {2, 1, 1, 0, 0, 0, 0},   {2, 1, 1, 0, 0, 0, 0},
    {2, 1, 1, 0, 0, 0, 0},   {2, 1, 1, 0, 0, 0, 0},   {3, 2, 1, 1, 0, 0, 0},   {3, 2, 1, 1, 0, 0, 0},
    {3, 2, 1, 1, 0, 0, 0},   {3, 2, 1, 1, 0, 0, 0},   {3, 2, 1, 1, 0, 0, 0},   {3, 2, 1, 1, 0, 0, 0},
    {3, 2, 1, 1, 0, 0, 0},   {3, 2, 1, 1, 0, 0, 0},   {3, 2, 1, 1, 0, 0, 0},   {3, 2, 1, 1, 0, 0, 0},
    {3, 2, 1, 1, 0, 0, 0},   {3, 2, 1, 1, 0, 0, 0},   {3, 2, 1, 1, 0, 0, 0},   {3, 2, 1, 1, 0, 0, 0},
    {3, 2, 1, 1, 0, 0, 0},   {3, 2, 1, 1, 0, 0, 0},   {5, 3, 1, 1, 1, 0, 0},   {5, 3, 1, 1, 1, 0, 0},
    {5, 3, 1, 1, 1, 0, 0},   {5, 3, 1, 1, 1, 0, 0},   {5, 3, 1, 1, 1, 0, 0},   {5, 3, 1, 1, 1, 0, 0},
    {5, 3, 1, 1, 1, 0, 0},   {5, 3, 1, 1, 1, 0, 0},   {5, 4, 2, 1, 1, 0, 0},   {5, 3, 1, 1, 1, 0, 0},
    {5, 31, 31, 0, 0, 0, 0}, {5, 17, 17, 0, 0, 0, 0}, {5, 4, 2, 1, 1, 0, 0},   {5, 3, 1, 1, 1, 0, 0},
    {5, 4, 2, 1, 1, 0, 0},   {5, 3, 1, 1, 1, 0, 0},   {5, 4, 2, 1, 1, 0, 0},   {5, 3, 1, 1, 1, 0, 0},
    {5, 4, 2, 1, 1, 0, 0},   {5, 3, 1, 1, 1, 0, 0},   {5, 10, 10, 0, 0, 0, 0}, {5, 3, 1, 1, 1, 0, 0},
    {5, 3, 1, 1, 1, 0, 0},   {5, 3, 1, 1, 1, 0, 0},   {5, 3, 1, 1, 1, 0, 0},   {5, 3, 1, 1, 1, 0, 0},
    {5, 3, 1, 1, 1, 0, 0},   {5, 3, 1, 1, 1, 0, 0},   {3, 2, 1, 1, 0, 0, 1},   {3, 2, 1, 1, 0, 0, 0},
    {3, 2, 1, 1, 0, 0, 0},   {3, 2, 1, 1, 0, 0, 0},   {3, 2, 1, 1, 0, 0, 0},   {3, 2, 1, 1, 0, 0, 0},
    {3, 2, 1, 1, 0, 0, 1},   {2, 1, 1, 0, 0, 0, 0},   {2, 1, 1, 0, 0, 0, 0},   {2, 1, 1, 0, 0, 0, 0},
    {2, 1, 1, 0, 0, 0, 0},   {8, 1, 1, 0, 0, 0, 1},   {8, 1, 1, 0, 0, 0, 1},   {8, 1, 1, 0, 0, 0, 0},
    {8, 3, 3, 0, 0, 0, 0},   {8, 2, 2, 0, 0, 0, 1},   {8, 3, 3, 0, 0, 0, 0},   {8, 2, 2, 0, 0, 0, 1},
    {5, 1, 1, 0, 0, 0, 0},   {5, 1, 1, 0, 0, 0, 0},   {5, 1, 1, 0, 0, 0, 0},   {8, 2, 2, 0, 0, 0, 1},
    {5, 1, 1, 0, 0, 0, 0},   {5, 1, 1, 0, 0, 0, 0},   {3, 1, 1, 0, 0, 0, 0},   {3, 1, 1, 0, 0, 0, 0},
    {3, 1, 1, 0, 0, 0, 0},   {3, 1, 1, 0, 0, 0, 0},   {3, 1, 1, 0, 0, 0, 1},   {2, 1, 1, 0, 0, 0, 0},
    {2, 1, 1, 0, 0, 0, 0},   {2, 1, 1, 0, 0, 0, 0},   {2, 1, 1, 0, 0, 0, 1},   {2, 1, 1, 0, 0, 0, 0},
    {2, 1, 1, 0, 0, 0, 0},   {2, 1, 1, 0, 0, 0, 0},   {2, 1, 0, 0, 0, 0, 0},   {2, 1, 0, 0, 0, 0, 0},
    {2, 1, 0, 0, 0, 0, 0},   {2, 1, 0, 0, 0, 0, 0},   {2, 1, 0, 0, 0, 0, 0},   {2, 1, 0, 0, 0, 0, 0},
    {2, 1, 0, 0, 0, 0, 0},   {2, 1, 0, 0, 0, 0, 0},   {2, 1, 0, 0, 0, 0, 0},   {2, 1, 0, 0, 0, 0, 0},
    {2, 1, 0, 0, 0, 0, 0},   {2, 1, 0, 0, 0, 0, 0},   {2, 1, 0, 0, 0, 0, 0},   {3, 3, 1, 2, 0, 0, 0},
    {3, 2, 1, 1, 0, 0, 0},   {3, 2, 1, 1, 0, 0, 0},   {3, 2, 1, 1, 0, 0, 0},   {3, 2, 1, 1, 0, 0, 0},
    {3, 2, 1, 1, 0, 0, 0},   {3, 2, 1, 1, 0, 0, 0},   {3, 2, 1, 1, 0, 0, 0},   {3, 2, 1, 1, 0, 0, 0},
    {3, 2, 1, 1, 0, 0, 0},   {3, 2, 1, 1, 0, 0, 0},   {3, 2, 1, 1, 0, 0, 0},   {3, 2, 1, 1, 0, 0, 0},
    {3, 2, 1, 1, 0, 0, 0},   {3, 2, 1, 1, 0, 0, 0},   {3, 2, 1, 1, 0, 0, 0},   {3, 2, 1, 1, 0, 0, 0},
    {3, 2, 1, 1, 0, 0, 0},   {3, 2, 1, 1, 0, 0, 0},   {9, 1, 1, 0, 0, 0, 1},   {9, 1, 1, 0, 0, 0, 1},
    {9, 1, 1, 0, 0, 0, 0},   {14, 4, 1, 1, 1, 1, 0},  {9, 1, 1, 0, 0, 0, 0},   {9, 1, 1, 0, 0, 0, 0},
    {9, 1, 1, 0, 0, 0, 0},   {9, 1, 1, 0, 0, 0, 0},   {9, 1, 1, 0, 0, 0, 0},   {9, 1, 1, 0, 0, 0, 0},
    {9, 1, 1, 0, 0, 0, 0},   {9, 1, 1, 0, 0, 0, 0},   {9, 1, 1, 0, 0, 0, 0},   {9, 1, 1, 0, 0, 0, 0},
    {9, 1, 1, 0, 0, 0, 0},   {9, 1, 1, 0, 0, 0, 0},   {9, 1, 1, 0, 0, 0, 0},   {9, 1, 1, 0, 0, 0, 0},
    {9, 1, 1, 0, 0, 0, 0},   {9, 1, 1, 0, 0, 0, 0},   {9, 1, 1, 0, 0, 0, 0},   {14, 4, 1, 1, 1, 1, 0},
    {14, 4, 1, 1, 1, 1, 0},  {14, 4, 1, 1, 1, 1, 0},  {14, 4, 1, 1, 1, 1, 0},  {9, 1, 1, 0, 0, 0, 0},
    {9, 1, 1, 0, 0, 0, 0},   {9, 1, 1, 0, 0, 0, 0},   {14, 4, 1, 1, 1, 1, 0},  {14, 4, 1, 1, 1, 1, 0},
    {9, 1, 1, 0, 0, 0, 0},   {9, 1, 1, 0, 0, 0, 0},   {9, 1, 1, 0, 0, 0, 0},   {9, 1, 1, 0, 0, 0, 0},
    {9, 1, 1, 0, 0, 0, 0},   {9, 1, 1, 0, 0, 0, 0},   {14, 4, 1, 1, 1, 1, 0},  {14, 4, 1, 1, 1, 1, 0},
    {14, 4, 1, 1, 1, 1, 0},  {14, 4, 1, 1, 1, 1, 0},  {14, 4, 1, 1, 1, 1, 0},  {9, 1, 1, 0, 0, 0, 0},
    {9, 1, 1, 0, 0, 0, 0},   {9, 1, 1, 0, 0, 0, 0},   {9, 1, 1, 0, 0, 0, 0},   {9, 1, 1, 0, 0, 0, 0},
    {9, 1, 1, 0, 0, 0, 0},   {14, 4, 1, 1, 1, 1, 0},  {9, 1, 1, 0, 0, 0, 0},   {9, 1, 1, 0, 0, 0, 0},
    {9, 1, 1, 0, 0, 0, 0},   {9, 1, 1, 0, 0, 0, 0},   {9, 1, 1, 0, 0, 0, 0},   {9, 1, 1, 0, 0, 0, 0},
    {10, 1, 1, 0, 0, 0, 0},  {10, 1, 1, 0, 0, 0, 0},  {10, 1, 1, 0, 0, 0, 0},  {10, 1, 1, 0, 0, 0, 0},
    {10, 1, 1, 0, 0, 0, 0},  {10, 1, 1, 0, 0, 0, 0},  {11, 3, 1, 1, 1, 0, 0},  {11, 3, 1, 1, 1, 0, 0},
    {11, 3, 1, 1, 1, 0, 0},  {11, 3, 1, 1, 1, 0, 0},  {11, 3, 1, 1, 1, 0, 0},  {11, 3, 1, 1, 1, 0, 0},
    {11, 3, 1, 1, 1, 0, 0},  {11, 3, 1, 1, 1, 0, 0},  {9, 1, 1, 0, 0, 0, 0},   {9, 1, 1, 0, 0, 0, 0},
    {10, 1, 1, 0, 0, 0, 0},  {10, 1, 1, 0, 0, 0, 0},  {10, 1, 1, 0, 0, 0, 0},  {10, 1, 1, 0, 0, 0, 0},
    {10, 1, 1, 0, 0, 0, 0},  {10, 1, 1, 0, 0, 0, 0},  {10, 1, 1, 0, 0, 0, 0},  {10, 1, 1, 0, 0, 0, 0},
    {10, 1, 1, 0, 0, 0, 0},  {14, 4, 1, 1, 1, 1, 0},  {14, 4, 1, 1, 1, 1, 0},  {14, 4, 1, 1, 1, 1, 0},
    {14, 4, 1, 1, 1, 1, 0},  {14, 4, 1, 1, 1, 1, 0},  {9, 1, 1, 0, 0, 0, 0},   {9, 1, 1, 0, 0, 0, 0},
    {9, 1, 1, 0, 0, 0, 0},   {14, 4, 1, 1, 1, 1, 0},  {9, 1, 1, 0, 0, 0, 0},   {9, 1, 1, 0, 0, 0, 0},
    {9, 1, 1, 0, 0, 0, 0},   {10, 1, 1, 0, 0, 0, 0},  {9, 1, 1, 0, 0, 0, 0},   {10, 1, 1, 0, 0, 0, 0},
    {10, 1, 1, 0, 0, 0, 0},  {10, 1, 1, 0, 0, 0, 0},  {10, 1, 1, 0, 0, 0, 0},  {10, 1, 1, 0, 0, 0, 0},
    {10, 1, 1, 0, 0, 0, 0},  {9, 1, 1, 0, 0, 0, 0},   {9, 1, 1, 0, 0, 0, 0},   {9, 1, 1, 0, 0, 0, 0},
    {9, 1, 1, 0, 0, 0, 0},   {9, 1, 1, 0, 0, 0, 0},   {9, 1, 1, 0, 0, 0, 0},   {10, 1, 1, 0, 0, 0, 0},
    {9, 1, 1, 0, 0, 0, 0},   {9, 1, 1, 0, 0, 0, 0},   {14, 4, 1, 1, 1, 1, 0},  {9, 1, 1, 0, 0, 0, 0},
    {9, 1, 1, 0, 0, 0, 0},   {9, 1, 1, 0, 0, 0, 0},   {9, 1, 1, 0, 0, 0, 0},   {9, 1, 1, 0, 0, 0, 0},
    {9, 1, 1, 0, 0, 0, 0},   {9, 1, 1, 0, 0, 0, 0},   {9, 1, 1, 0, 0, 0, 0},   {9, 1, 1, 0, 0, 0, 0},
    {11, 3, 1, 1, 1, 0, 0},  {11, 3, 1, 1, 1, 0, 0},  {11, 3, 1, 1, 1, 0, 0},  {11, 3, 1, 1, 1, 0, 0},
    {11, 3, 1, 1, 1, 0, 0},  {10, 1, 1, 0, 0, 0, 0},  {10, 1, 1, 0, 0, 0, 0},  {10, 1, 1, 0, 0, 0, 0},
    {10, 1, 1, 0, 0, 0, 0},  {10, 1, 1, 0, 0, 0, 0},  {10, 1, 1, 0, 0, 0, 0},  {9, 1, 1, 0, 0, 0, 0},
    {14, 4, 1, 1, 1, 1, 0},  {11, 3, 1, 1, 1, 0, 0},  {11, 3, 1, 1, 1, 0, 0},  {11, 3, 1, 1, 1, 0, 0},
    {11, 3, 1, 1, 1, 0, 0},  {11, 3, 1, 1, 1, 0, 0},  {11, 3, 1, 1, 1, 0, 0},  {11, 3, 1, 1, 1, 0, 0},
    {11, 3, 1, 1, 1, 0, 0},  {11, 3, 1, 1, 1, 0, 0},  {14, 4, 1, 1, 1, 1, 0},  {10, 1, 1, 0, 0, 0, 0},
    {9, 1, 1, 0, 0, 0, 0},   {10, 1, 1, 0, 0, 0, 0},  {9, 1, 1, 0, 0, 0, 0},   {10, 1, 1, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},   {0, 0, 0, 0, 0, 0, 0},   {0, 0, 0, 0, 0, 0, 0},   {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},   {0, 0, 0, 0, 0, 0, 0},   {0, 0, 0, 0, 0, 0, 0},   {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},   {0, 0, 0, 0, 0, 0, 0},   {0, 0, 0, 0, 0, 0, 0},   {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},   {0, 0, 0, 0, 0, 0, 0},   {0, 0, 0, 0, 0, 0, 0},   {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},   {0, 0, 0, 0, 0, 0, 0},   {0, 0, 0, 0, 0, 0, 0},   {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},   {0, 0, 0, 0, 0, 0, 0},   {0, 0, 0, 0, 0, 0, 0},   {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},   {0, 0, 0, 0, 0, 0, 0},   {0, 0, 0, 0, 0, 0, 0},   {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},   {0, 0, 0, 0, 0, 0, 0},   {0, 0, 0, 0, 0, 0, 0},   {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},   {0, 0, 0, 0, 0, 0, 0},   {0, 0, 0, 0, 0, 0, 0},   {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},   {0, 0, 0, 0, 0, 0, 0},   {0, 0, 0, 0, 0, 0, 0},   {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},   {0, 0, 0, 0, 0, 0, 0},   {0, 0, 0, 0, 0, 0, 0},   {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},   {0, 0, 0, 0, 0, 0, 0},   {0, 0, 0, 0, 0, 0, 0},   {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},   {0, 0, 0, 0, 0, 0, 0},   {0, 0, 0, 0, 0, 0, 0},   {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},   {0, 0, 0, 0, 0, 0, 0},   {0, 0, 0, 0, 0, 0, 0},   {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},   {0, 0, 0, 0, 0, 0, 0},   {0, 0, 0, 0, 0, 0, 0},   {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},   {0, 0, 0, 0, 0, 0, 0},   {0, 0, 0, 0, 0, 0, 0},   {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},   {0, 0, 0, 0, 0, 0, 0},
};

static PipelineStage pipeline_slots;
static PipelineStage data_00582f08;
static PipelineStage data_00582f10;
static PipelineStage data_00582f18;
static PipelineStage data_00582f20;
static PipelineStage data_00582f28;
static PipelineStage data_00582f30;
static PipelineStage data_00582f38;
static PipelineStage data_00582f40;
static PipelineStage data_00582f48;
static PipelineStage data_00582f50;
static PipelineStage data_00582f58;
static PipelineStage data_00582f60;
static PipelineStage data_00582f68;
static PipelineStage data_00582f70;
static PipelineStage data_00582f78;
static PipelineStage data_00582f80;
static PipelineStage data_00582f88;
static PCodeInstruction *pipelineCompletedInstruction;
static PCodeInstruction *pipeline_completed_instruction;
static int data_00582f98;
static int queued_instruction_count;
static unsigned int pipeline_index;
static SInt32 simulationWriteIndex;
static CompletionEntry instruction_queue[8];

static void Advance(PCodeInstruction *o, PipelineStage *next, const unsigned char *tab)
{
    int v;
    PCodeInstruction *saved = o;
    v = (int)(char)tab[o->opcode * 7];
    next->instr = saved;
    next->remaining = v;
}

int get_adjusted_opcode_table_value(PCodeInstruction *record)
{
    int result;

    result = (SInt8)data_00577660[record->opcode].baseLatency;
    if ((PCODE_FLAG_SET_F(record) & fRecordBit) != 0) {
        result = result + 2;
    }
    if ((record->opcode == PC_LMW) || (record->opcode == PC_STMW)) {
        result = result + (record->operand_count - 2);
    }
    return result;
}

void reset_pipeline_state(void)
{
    int slot;

    for (slot = 0; slot < 18; ++slot) {
        (&pipeline_slots)[slot].instr = NULL;
    }
    data_00582f98 = 8;
    queued_instruction_count = 0;
    pipeline_index = 0;
    simulationWriteIndex = 0;
    instruction_queue[0].instr = NULL;
    instruction_queue[1].instr = NULL;
    instruction_queue[2].instr = NULL;
    instruction_queue[3].instr = NULL;
    instruction_queue[4].instr = NULL;
    instruction_queue[5].instr = NULL;
    instruction_queue[6].instr = NULL;
    instruction_queue[7].instr = NULL;
    pipelineCompletedInstruction = NULL;
    pipeline_completed_instruction = NULL;
}

int can_issue_instruction_in_pipeline_slots(PCodeInstruction *node)
{
    int primaryMissing;
    PCodeInstruction *fourth;
    PCodeInstruction *first;
    unsigned firstAbsent;
    int alternateMissing;
    PCodeInstruction *second;
    int secondMissing, thirdMissing;
    PCodeInstruction *primary;
    PCodeInstruction *third;
    PCodeInstruction *other;
    int fourthMissing;
    int kind, firstMissing;

    if (data_00582f98 == 0)
        return 0;
    kind = data_00577660[node->opcode].kind;
    if (kind == 2) {
        PCodeInstruction *alternate;
        firstAbsent = firstMissing = !(first = data_00582f08.instr);
        alternateMissing = !(alternate = data_00582f10.instr);
        if (!firstMissing) {
            if (!alternateMissing)
                return 0;
        }
        if (firstAbsent && alternateMissing)
            return 1;
        if (firstAbsent)
            first = alternate;
        if (Scheduler_ReturnZero(node, first, 0) != 0)
            return 0;
        if (Scheduler_ReturnZero(node, pipelineCompletedInstruction, 0) != 0)
            return 0;
        if (Scheduler_ReturnZero(node, pipeline_completed_instruction, 0) != 0)
            return 0;
    } else if (kind == 14 || kind == 9 || kind == 10 || kind == 11) {
        primaryMissing = !(primary = data_00582f50.instr);
        secondMissing = !(second = data_00582f70.instr);
        thirdMissing = !(third = data_00582f58.instr);
        fourthMissing = !(fourth = data_00582f48.instr);
        if (kind == 10) {
            if (!primaryMissing)
                return 0;
            if (secondMissing) {
                if (!thirdMissing)
                    second = third;
                else if (!fourthMissing)
                    second = fourth;
                else
                    second = NULL;
            }
            if (Scheduler_ReturnZero(node, second, 9) != 0)
                return 0;
        } else {
            if (!secondMissing || !thirdMissing || !fourthMissing)
                return 0;
            if (!primaryMissing && Scheduler_ReturnZero(node, primary, 9) != 0)
                return 0;
        }
    } else if ((&pipeline_slots)[kind].instr != NULL)
        return 0;
    if ((node->flags & fIsWrite) != 0) {
        other = data_00582f20.instr;
        if (other != NULL && (other->flags & fIsWrite) != 0)
            return 0;
    }
    return 1;
}

void queue_instruction(PCodeInstruction *obj)
{
    SInt32 t;
    SInt32 c;

    t = data_00577660[obj->opcode].kind;
    c = data_00577660[obj->opcode].cost;

    queued_instruction_count++;
    data_00582f98--;
    instruction_queue[simulationWriteIndex].instr = obj;
    instruction_queue[simulationWriteIndex].completed = 0;
    simulationWriteIndex = (simulationWriteIndex + 1) & 7;
    if (t == 2 && data_00582f08.instr == NULL) {
        t = 1;
    }
    (&pipeline_slots)[t].instr = obj;
    (&pipeline_slots)[t].remaining = c;
}

void advance_pipeline(void)
{
    int stageIndex;

    pipelineCompletedInstruction = NULL;
    pipeline_completed_instruction = NULL;
    for (stageIndex = 0; stageIndex < 18; stageIndex++) {
        if (((&pipeline_slots)[stageIndex].instr != NULL) && ((&pipeline_slots)[stageIndex].remaining != 0)) {
            --(&pipeline_slots)[stageIndex].remaining;
        }
    }
    if ((queued_instruction_count != 0) && (instruction_queue[pipeline_index].completed != 0)) {
        instruction_queue[pipeline_index].instr = NULL;
        --queued_instruction_count;
        ++data_00582f98;
        pipeline_index = (pipeline_index + 1) & 7;
        if ((queued_instruction_count != 0) && (instruction_queue[pipeline_index].completed != 0)) {
            instruction_queue[pipeline_index].instr = NULL;
            --queued_instruction_count;
            ++data_00582f98;
            pipeline_index = (pipeline_index + 1) & 7;
        }
    }
    if ((data_00582f08.instr != NULL) && (data_00582f08.remaining == 0)) {
        int slotIndex;
        PCodeInstruction *completedInstruction;
        completedInstruction = data_00582f08.instr;
        for (slotIndex = 0; (slotIndex < 8) && (instruction_queue[slotIndex].instr != completedInstruction);
             slotIndex++) {
        }
        instruction_queue[slotIndex].completed = 1;
        data_00582f08.instr = NULL;
        pipelineCompletedInstruction = completedInstruction;
    }
    if ((data_00582f50.instr != NULL) && (data_00582f50.remaining == 0)) {
        int slotIndex;
        PCodeInstruction *completedInstruction;
        completedInstruction = data_00582f50.instr;
        for (slotIndex = 0; (slotIndex < 8) && (instruction_queue[slotIndex].instr != completedInstruction);
             slotIndex++) {
        }
        instruction_queue[slotIndex].completed = 1;
        data_00582f50.instr = NULL;
    }
    if ((data_00582f20.instr != NULL) && (data_00582f20.remaining == 0)) {
        int slotIndex;
        PCodeInstruction *completedInstruction;
        completedInstruction = data_00582f20.instr;
        for (slotIndex = 0; (slotIndex < 8) && (instruction_queue[slotIndex].instr != completedInstruction);
             slotIndex++) {
        }
        instruction_queue[slotIndex].completed = 1;
        data_00582f20.instr = NULL;
    }
    if ((data_00582f38.instr != NULL) && (data_00582f38.remaining == 0)) {
        int slotIndex;
        PCodeInstruction *completedInstruction;
        completedInstruction = data_00582f38.instr;
        for (slotIndex = 0; (slotIndex < 8) && (instruction_queue[slotIndex].instr != completedInstruction);
             slotIndex++) {
        }
        instruction_queue[slotIndex].completed = 1;
        data_00582f38.instr = NULL;
    }
    if ((data_00582f40.instr != NULL) && (data_00582f40.remaining == 0)) {
        int slotIndex;
        PCodeInstruction *completedInstruction;
        completedInstruction = data_00582f40.instr;
        for (slotIndex = 0; (slotIndex < 8) && (instruction_queue[slotIndex].instr != completedInstruction);
             slotIndex++) {
        }
        instruction_queue[slotIndex].completed = 1;
        data_00582f40.instr = NULL;
    }
    if ((pipeline_slots.instr != NULL) && (pipeline_slots.remaining == 0)) {
        int slotIndex;
        PCodeInstruction *completedInstruction;
        completedInstruction = pipeline_slots.instr;
        for (slotIndex = 0; (slotIndex < 8) && (instruction_queue[slotIndex].instr != completedInstruction);
             slotIndex++) {
        }
        instruction_queue[slotIndex].completed = 1;
        pipeline_slots.instr = NULL;
    }
    if ((data_00582f48.instr != NULL) && (data_00582f48.remaining == 0)) {
        int slotIndex;
        PCodeInstruction *completedInstruction;
        completedInstruction = data_00582f48.instr;
        for (slotIndex = 0; (slotIndex < 8) && (instruction_queue[slotIndex].instr != completedInstruction);
             slotIndex++) {
        }
        instruction_queue[slotIndex].completed = 1;
        data_00582f48.instr = NULL;
    }
    if ((data_00582f68.instr != NULL) && (data_00582f68.remaining == 0)) {
        int slotIndex;
        PCodeInstruction *completedInstruction;
        completedInstruction = data_00582f68.instr;
        for (slotIndex = 0; (slotIndex < 8) && (instruction_queue[slotIndex].instr != completedInstruction);
             slotIndex++) {
        }
        instruction_queue[slotIndex].completed = 1;
        data_00582f68.instr = NULL;
    }
    if ((data_00582f88.instr != NULL) && (data_00582f88.remaining == 0)) {
        int slotIndex;
        PCodeInstruction *completedInstruction;
        completedInstruction = data_00582f88.instr;
        for (slotIndex = 0; (slotIndex < 8) && (instruction_queue[slotIndex].instr != completedInstruction);
             slotIndex++) {
        }
        instruction_queue[slotIndex].completed = 1;
        data_00582f88.instr = NULL;
    }
    if ((data_00582f10.instr != NULL) && (data_00582f10.remaining == 0)) {
        int slotIndex;
        PCodeInstruction *completedInstruction;
        completedInstruction = data_00582f10.instr;
        for (slotIndex = 0; (slotIndex < 8) && (instruction_queue[slotIndex].instr != completedInstruction);
             slotIndex++) {
        }
        instruction_queue[slotIndex].completed = 1;
        data_00582f10.instr = NULL;
        pipeline_completed_instruction = completedInstruction;
    }
    {
        PCodeInstruction *instruction = data_00582f28.instr;
        if ((instruction != NULL) && (data_00582f28.remaining == 0) &&
            ((instruction->opcode == PC_FDIV) || (instruction->opcode == PC_FDIVS))) {
            int slotIndex;
            PCodeInstruction *completedInstruction;
            completedInstruction = data_00582f28.instr;
            for (slotIndex = 0; (slotIndex < 8) && (instruction_queue[slotIndex].instr != completedInstruction);
                 slotIndex++) {
            }
            instruction_queue[slotIndex].completed = 1;
            data_00582f28.instr = NULL;
        }
    }
    if (((data_00582f30.instr != NULL) && (data_00582f30.remaining == 0)) && (data_00582f38.instr == NULL)) {
        PCodeInstruction *instruction;
        Advance(instruction = data_00582f30.instr, &data_00582f38, &data_00577660[0].stage3Latency);
        data_00582f30.instr = NULL;
    }
    if (((data_00582f28.instr != NULL) && (data_00582f28.remaining == 0)) && (data_00582f30.instr == NULL)) {
        PCodeInstruction *instruction;
        Advance(instruction = data_00582f28.instr, &data_00582f30, &data_00577660[0].stage2Latency);
        data_00582f28.instr = NULL;
    }
    if (((data_00582f18.instr != NULL) && (data_00582f18.remaining == 0)) && (data_00582f20.instr == NULL)) {
        PCodeInstruction *instruction;
        Advance(instruction = data_00582f18.instr, &data_00582f20, &data_00577660[0].stage2Latency);
        data_00582f18.instr = NULL;
    }
    if (((data_00582f60.instr != NULL) && (data_00582f60.remaining == 0)) && (data_00582f68.instr == NULL)) {
        PCodeInstruction *instruction;
        Advance(instruction = data_00582f60.instr, &data_00582f68, &data_00577660[0].stage3Latency);
        data_00582f60.instr = NULL;
    }
    if (((data_00582f58.instr != NULL) && (data_00582f58.remaining == 0)) && (data_00582f60.instr == NULL)) {
        PCodeInstruction *instruction;
        Advance(instruction = data_00582f58.instr, &data_00582f60, &data_00577660[0].stage2Latency);
        data_00582f58.instr = NULL;
    }
    if (((data_00582f80.instr != NULL) && (data_00582f80.remaining == 0)) && (data_00582f88.instr == NULL)) {
        PCodeInstruction *instruction;
        Advance(instruction = data_00582f80.instr, &data_00582f88, &data_00577660[0].stage4Latency);
        data_00582f80.instr = NULL;
    }
    if (((data_00582f78.instr != NULL) && (data_00582f78.remaining == 0)) && (data_00582f80.instr == NULL)) {
        PCodeInstruction *instruction;
        Advance(instruction = data_00582f78.instr, &data_00582f80, &data_00577660[0].stage3Latency);
        data_00582f78.instr = NULL;
    }
    if (((data_00582f70.instr != NULL) && (data_00582f70.remaining == 0)) && (data_00582f78.instr == NULL)) {
        PCodeInstruction *instruction;
        Advance(instruction = data_00582f70.instr, &data_00582f78, &data_00577660[0].stage2Latency);
        data_00582f70.instr = NULL;
    }
}

int lookup_instruction_opcode_entry(PCodeInstruction *instruction)
{
    return data_00577660[instruction->opcode].opcodeEntryValue;
}

int fn_0052f370(PCodeInstruction *instruction)
{
    return data_00577660[instruction->opcode].kind == '\n';
}
