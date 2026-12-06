#ifndef COMPILER_IROPOINTERANALYSIS_H
#define COMPILER_IROPOINTERANALYSIS_H

#include "version.h"
#include "compiler/common.h"

extern void PointerAnalysis_Setup(void);
extern void PointerAnalysis_Cleanup(void);
#if VERSION >= VERSION_GC_1_3
extern void PointerAnalysis_PragmaMode(void);
#endif
extern void PointerAnalysis_ParseEntryPointsToSpecifier(DeclInfo *di);
extern void PointerAnalysis_ParseExitPointsToSpecifier(DeclInfo *di);
extern void PointerAnalysis_ParseFunctionModifiesSpecifier(DeclInfo *di);

#endif
