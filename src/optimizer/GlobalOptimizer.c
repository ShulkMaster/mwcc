#include "compiler/common.h"
#include "version.h"
#include "compiler/GlobalOptimizer.h"
#include "compiler/objects.h"
#include "compiler/scopes.h"
#include "compiler/AddPropagation.h"
#include "compiler/CExpr2.h"
#include "compiler/CMangler.h"
#include "compiler/CodeGen.h"
#include "compiler/CodeMotion.h"
#include "compiler/ConstantPropagation.h"
#include "compiler/CopyPropagation.h"
#include "compiler/LoopDetection.h"
#include "compiler/LoopOptimization.h"
#include "compiler/PCodeListing.h"
#include "compiler/Peephole.h"
#include "compiler/StrengthReduction.h"
#include "compiler/ValueNumbering.h"
#include "compiler/VectorArraysToRegs.h"

#define LIST_STAGE(function, stage)                                                                                    \
    if (copts.debug_listing) {                                                                                         \
        fn_004c4bd0(COptimizer_GetFunctionObject(function)->name, stage);                                              \
    }

#if VERSION >= VERSION_GC_2_7
#define VALUE_NUMBERING(function, mode) ValueNumbering_PerformValueNumbering(function, mode)
#define COPY_PROPAGATION(function, mode) COpt_CopyPropagation(function, mode)
#define ADD_PROPAGATION(function) COpt_AddPropagation(function)
#define LOAD_DELETION(function) COpt_LoadDeletion(function)
#define LIST_STAGE_EARLY(function, stage) LIST_STAGE(function, stage)
#define LIST_STAGE_LATE(function, stage)
#define LIST_CHANGES_EARLY(function, changed, stage) COptimizer_DumpIfChanged(function, changed, stage)
#define LIST_CHANGES_LATE(function, changed, stage)
#else
#define VALUE_NUMBERING(function, mode) ValueNumbering_PerformValueNumbering(mode)
#define COPY_PROPAGATION(function, mode) COpt_CopyPropagation(mode)
#define ADD_PROPAGATION(function) COpt_AddPropagation()
#define LOAD_DELETION(function) COpt_LoadDeletion()
#define LIST_STAGE_EARLY(function, stage)
#define LIST_STAGE_LATE(function, stage) LIST_STAGE(function, stage)
#define LIST_CHANGES_EARLY(function, changed, stage)
#define LIST_CHANGES_LATE(function, changed, stage) COptimizer_DumpIfChanged(function, changed, stage)
#endif

int gCodeMotionChanged;
SInt32 gValueNumberingChanged;
int gCopyPropagationChanged;
struct Loop *data_0058763c;
SInt32 gStrengthReductionChanged;

static inline void COptimizer_DumpIfChanged(Object *function, int changed, const char *stage)
{
    if (changed && copts.debug_listing) {
        fn_004c4bd0(COptimizer_GetFunctionObject(function)->name, stage);
    }
}

static inline void COptimizer_RunCopyPropagation(Object *function, int mode)
{
    COPY_PROPAGATION(function, mode);
    LIST_CHANGES_LATE(function, gCopyPropagationChanged, "AFTER COPY PROPAGATION");
}

static inline void COptimizer_RunAddPropagation(Object *function)
{
    ADD_PROPAGATION(function);
    LIST_CHANGES_LATE(function, gAddPropagationChanged, "AFTER ADD PROPAGATION");
}

#if VERSION >= VERSION_GC_2_7
static inline void COptimizer_RunPeepholeForward(Object *function, const char *stage)
{
    if (copts.peephole) {
        if (copts.instructionSchedulingMode == 0 && copts.deleteDeadInstructions > 1) {
            Peephole_MergeAdjacentBlocks(function, 0);
        }
        Peephole_VisitBlocksWithMultipleInstructions(function);
        LIST_STAGE(function, stage);
    }
}
#endif

void COptimizer_Level3(Object *function)
{
#if VERSION >= VERSION_GC_2_7
    COptimizer_RunPeepholeForward(function, "AFTER PEEPHOLE FORWARD");
#endif
    VALUE_NUMBERING(function, 0);
    COptimizer_DumpIfChanged(function, gValueNumberingChanged, "AFTER VALUE NUMBERING");
    COptimizer_RunCopyPropagation(function, 0);

    gCopyPropagationChanged = 0;
    COptimizer_RunAddPropagation(function);

    LoopDetection_DetectLoops();
    if (data_0058763c != NULL) {
        COpt_SetLoopCodeMotionMode(1);
        LoopDetection_ComputeLoopPropertiesRecursive();
        CodeMotion_VisitLoops();
        LIST_CHANGES_EARLY(function, gCodeMotionChanged, "AFTER CODE MOTION");
        COpt_SetLoopCodeMotionMode(0);
        LoopDetection_TraverseLoopsPostorder(data_0058763c);
        LIST_CHANGES_LATE(function, gCodeMotionChanged, "AFTER CODE MOTION");

        StrengthReduction_RunLoopPasses();
        if (gStrengthReductionChanged) {
            LIST_STAGE_EARLY(function, "AFTER STRENGTH REDUCTION");
            COPY_PROPAGATION(function, 1);
            LIST_STAGE_LATE(function, "AFTER STRENGTH REDUCTION");
        }

        fn_005289b0();
        if (gLoopTransformChanged) {
            LIST_STAGE_EARLY(function, "AFTER LOOP TRANSFORMATIONS");
            COPY_PROPAGATION(function, 1);
            ADD_PROPAGATION(function);
            LIST_STAGE_LATE(function, "AFTER LOOP TRANSFORMATIONS");
        }
    }

    if (!gCopyPropagationChanged) {
        COPY_PROPAGATION(function, 1);
        COptimizer_DumpIfChanged(function, gCopyPropagationChanged, "AFTER COPY PROPAGATION");
    }

    COpt_ConstantPropagation();
    if (gConstantPropagationChanged) {
        LIST_STAGE(function, "AFTER CONSTANT PROPAGATION");
        LOAD_DELETION(function);
        LIST_CHANGES_LATE(function, gLoadDeletionChanged, "AFTER LOAD DELETION");
        COptimizer_RunAddPropagation(function);
    }

#if VERSION >= VERSION_GC_2_7
    COptimizer_RunPeepholeForward(function, "AFTER PEEPHOLE FORWARD 2");
#endif
    VALUE_NUMBERING(function, 1);
    if (gValueNumberingChanged) {
        LIST_STAGE_EARLY(function, "AFTER VALUE NUMBERING 2");
        COPY_PROPAGATION(function, 1);
        LIST_STAGE_LATE(function, "AFTER VALUE NUMBERING 2");
    }
}

void COptimizer_Level4(Object *function)
{
#if VERSION >= VERSION_GC_2_7
    COptimizer_RunPeepholeForward(function, "AFTER PEEPHOLE FORWARD");
#endif
    VALUE_NUMBERING(function, 0);
    COptimizer_DumpIfChanged(function, gValueNumberingChanged, "AFTER VALUE NUMBERING");
    COptimizer_RunCopyPropagation(function, 0);

    gCopyPropagationChanged = 0;
    COptimizer_RunAddPropagation(function);

    LoopDetection_DetectLoops();
    if (data_0058763c != NULL) {
        COpt_SetLoopCodeMotionMode(1);
        LoopDetection_ComputeLoopPropertiesRecursive();
        CodeMotion_VisitLoops();
        LIST_CHANGES_EARLY(function, gCodeMotionChanged, "AFTER CODE MOTION");
        COpt_SetLoopCodeMotionMode(0);
        LoopDetection_TraverseLoopsPostorder(data_0058763c);
        LIST_CHANGES_LATE(function, gCodeMotionChanged, "AFTER CODE MOTION");

        StrengthReduction_RunLoopPasses();
        if (gStrengthReductionChanged) {
            LIST_STAGE_EARLY(function, "AFTER STRENGTH REDUCTION");
            COPY_PROPAGATION(function, 1);
#if VERSION >= VERSION_GC_2_7
            gCopyPropagationChanged = 0;
#endif
            LIST_STAGE_LATE(function, "AFTER STRENGTH REDUCTION");
        }

        fn_005289b0();
        if (gLoopTransformChanged) {
            LIST_STAGE_EARLY(function, "AFTER LOOP TRANSFORMATIONS");
            COPY_PROPAGATION(function, 1);
            ADD_PROPAGATION(function);
            LIST_STAGE_LATE(function, "AFTER LOOP TRANSFORMATIONS");
        }
    }

    if (!gCopyPropagationChanged) {
        COptimizer_RunCopyPropagation(function, 1);
    }

    COpt_ConstantPropagation();
    if (gConstantPropagationChanged) {
        LIST_STAGE(function, "AFTER CONSTANT PROPAGATION");
        LOAD_DELETION(function);
        LIST_CHANGES_LATE(function, gLoadDeletionChanged, "AFTER LOAD DELETATION");

        if (gConstantPropagationChanged) {
            COPY_PROPAGATION(function, 1);
        }
        COptimizer_RunAddPropagation(function);

        if (gArrayToRegisterEnabled) {
            COpt_ArrayToRegister();
            if (gArrayToRegisterChanged && copts.debug_listing) {
                fn_004c4bd0(COptimizer_GetFunctionObject(function)->name, "AFTER ARRAY => REGISTER TRANSFORM");
                COpt_ConstantPropagation();
                LIST_STAGE_EARLY(function, "AFTER CONSTANT PROPAGATION 2");
                if (gConstantPropagationChanged) {
                    COPY_PROPAGATION(function, 1);
                }
                LIST_STAGE_LATE(function, "AFTER CONSTANT PROPAGATION 2");
            }
        }
    }

#if VERSION >= VERSION_GC_2_7
    COptimizer_RunPeepholeForward(function, "AFTER PEEPHOLE FORWARD 2");
#endif
    VALUE_NUMBERING(function, 1);
    if (gValueNumberingChanged) {
        LIST_STAGE_EARLY(function, "AFTER VALUE NUMBERING 2");
        COPY_PROPAGATION(function, 1);
        LIST_STAGE_LATE(function, "AFTER VALUE NUMBERING 2");
    }

    if (gVectorArrayConversion && fn_0052ce10()) {
        LIST_STAGE_EARLY(function, "AFTER VECTOR ARRAY CONVERSION");
        COPY_PROPAGATION(function, 0);
        COPY_PROPAGATION(function, 1);
        LIST_STAGE_LATE(function, "AFTER VECTOR ARRAY CONVERSION");
    }

    LoopDetection_DetectLoops();
    if (data_0058763c == NULL) {
        return;
    }

    COpt_SetLoopCodeMotionMode(1);
    LoopDetection_ComputeLoopPropertiesRecursive();
    CodeMotion_VisitLoops();
    COptimizer_DumpIfChanged(function, gCodeMotionChanged, "AFTER CODE MOTION 2");

    VALUE_NUMBERING(function, 1);
    if (gValueNumberingChanged) {
        LIST_STAGE_EARLY(function, "AFTER VALUE NUMBERING 3");
        COPY_PROPAGATION(function, 1);
        LIST_STAGE_LATE(function, "AFTER VALUE NUMBERING 3");
    }
}

void COptimizer_Optimize(Object *function)
{
    char level;

    LIST_STAGE(function, "BEFORE GLOBAL OPTIMIZATION");

    if ((level = copts.deleteDeadInstructions) == 2 || (gRunLevel2Pipeline && level > 2)) {
        VALUE_NUMBERING(function, 1);
        COptimizer_DumpIfChanged(function, gValueNumberingChanged, "AFTER CSE");
        COptimizer_RunCopyPropagation(function, 1);
        COptimizer_RunAddPropagation(function);
    } else if (level == 3) {
        COptimizer_Level3(function);
    } else if (level == 4) {
        COptimizer_Level4(function);
    }
}
