#ifndef DRIVER_CC_EABI_PPC_H
#define DRIVER_CC_EABI_PPC_H

#include "version.h"
#include "compiler/common.h"

#ifdef __cplusplus
extern "C" {
#endif

extern void cc_eabi_ppc_ReportCompilingFunction(char *name);
extern int __stdcall dispatch_compiler_plugin_request(CWPluginPrivateContext *input);
extern void initialize_copts(CPrepCU *source);
#if VERSION >= VERSION_GC_2_7
extern signed char initialize_compiler_plugin_cu(CWPluginPrivateContext *context);
#else
extern signed char initialize_compiler_plugin_cu(unsigned int input);
#endif
extern Boolean data_0054c3d0;
extern int data_00588258;
extern struct CPrepCU compiler_plugin_cu;
#if VERSION >= VERSION_GC_2_7
extern unsigned char data_005ef387;
extern char compiler_plugin_target_name[128];
#endif

#ifdef __cplusplus
}
#endif

#endif
