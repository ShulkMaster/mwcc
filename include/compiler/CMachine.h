#ifndef COMPILER_CMACHINE_H
#define COMPILER_CMACHINE_H

#include "compiler/common.h"
#include "version.h"

#ifdef __cplusplus
extern "C" {
#endif

struct ExplicitRegisterBinding {
    UInt8 bank;
    UInt8 number;
};

struct FloatFormatBuffer {
    double value;
};
#if VERSION >= VERSION_GC_1_3
#pragma options align = mac68k
struct CodeGenOptions {
    SInt16 processor;
    SInt8 processorModel;
    UInt8 instructionSchedulingMode;
    unsigned char debug_listing;
    UInt8 profile;
    char emitExtraAssemblyData;
    Boolean disable_registers;
    char fp_contract;
    UInt8 no_register_save_helpers;
    Boolean unroll_speculative;
    UInt8 field_0x0d;
    SInt16 unroll_instr_limit;
    SInt16 unroll_factor_limit;
    UInt8 altivec_model;
    UInt8 altivec_vrsave;
    UInt8 codeAlignment;
    char catssupport;
    char forcecatssupport;
    UInt8 field_0x17;
    SInt32 nonconstsmalldatathreshold;
    int constsmalldatathreshold;
    UInt8 usedatapool;
    UInt8 commonblocks;
    char debugEnabled;
    Boolean operandsDebug;
    UInt8 f25;
    UInt8 f26;
    char f27;
    SInt8 rel109_offset;
    struct ObjGenSection *textSection;
    struct ObjGenSection *dataSection;
    struct ObjGenSection *bssSection;
    struct ObjGenSection *smallDataSection;
    struct ObjGenSection *smallBSSSection;
    SInt32 sectionHeaderTableSize;
    struct SectionSymbolAttributes **sectionHeaderTable;
    struct InterruptList *interruptList;
    struct InterruptGenerationRecord *interruptOptions;
    UInt8 incompatible_return_small_structs;
    Boolean create_file_object;
    UInt8 incompatible_sfpe_double_params;
    UInt8 ibm_stackframe;
    UInt8 field_0x50;
    UInt8 field_0x51;
    UInt8 gecko_float_typecons;
#if VERSION >= VERSION_GC_2_7
    UInt8 disable_vector_frame;
#endif
    UInt8 ppc_opt_bclr_bcctr;
    UInt8 use_lmw_stmw;
    UInt8 field_0x56;
    UInt8 misaligned_mem_access;
    UInt8 switch_tables;
    UInt8 prepare_compress;
    UInt8 field_0x5a;
    UInt8 unsafe_global_reg_vars;
    UInt8 ignore_global_reg_vars;
    UInt32 field_0x5e;
#if VERSION >= VERSION_GC_2_7
    UInt8 gprfloatcopy;
    UInt8 old_style_bitfields;
#endif
    SInt8 deleteDeadInstructions;
    UInt8 optimizesize;
    UInt8 fc3;
    UInt8 commonsubs;
    UInt8 loopinvariants;
    UInt8 propagation;
    UInt8 deadstore;
    UInt8 strengthreduction;
    UInt8 strengthreductionstrict;
    UInt8 deadcode;
    UInt8 lifetimes;
    UInt8 unrolling;
    Boolean vectorizeloops;
    UInt8 irSecondOptimizationPass;
    UInt8 opt_pointer_analysis;
    UInt8 field_0xf9;
    signed char unrollOption;
    SInt8 fd1;
};
#pragma options align = reset
#endif
extern long CMach_StructLayoutBitfield(TypeBitfield *field, int alignmentKind);
extern long CMach_StructLayoutGetOffset(Type *type, int flags);
extern void CMach_StructLayoutInitOffset(unsigned int offset);
extern void CMachine_ResetMaximumAlignment(void);
extern SInt16 CMachine_GetTypeAlignment(Type *type);
extern UInt16 CMach_GetStructAlign(TypeStruct *str);
extern SInt16 CMach_MemberAlignValue(Type *type, SInt32 offset);
#if VERSION >= VERSION_GC_1_3
extern SInt16 CMach_GetMemberAlignment(Type *type, SInt32 minimumAlignment, Boolean flag);
#endif
extern int CMach_StructLayoutGetCurSize(void);
extern SInt16 CMach_GetTypeAlign(Type *type);
extern short CMach_GetClassAlign(TypeClass *list);
extern void CMach_PragmaParams(void);
extern UInt8 CMach_FloatIsNegOne(double value);
extern unsigned char CMach_FloatIsOne(double value);
extern unsigned char CMach_FloatIsZero(double value);
extern void CMach_InitFloatMem(Type *type, Float value, unsigned char *dest);
extern Float CMach_CalcFloatConvertFromInt(Type *type, CInt64 value);
extern void *CMach_FloatScan(char *arg1, Float *out, char *flag);
extern unsigned char CMach_CalcVectorDiadicBool(unsigned int context, const union MWVector128 *left,
                                                unsigned int operation, const union MWVector128 *right);
extern Boolean CMach_CalcFloatDiadicBool(Type *self, volatile double a, SInt16 op, volatile double b);
extern Float CMach_CalcFloatMonadic(Type *type, short op, double value);
extern Float CMach_CalcFloatDiadic(Type *type, Float left, short op, Float right);
#if VERSION >= VERSION_GC_1_3
extern void CMach_InitVectorMem(Type *type, MWVector128 val, void *mem, Boolean convertEndian);
#else
extern void CMach_InitVectorMem(Type *type, MWVector128 val, void *mem);
#endif
extern void CMach_InitIntMem(Type *type, CInt64 val, void *mem);
extern CInt64 CMach_CalcIntConvertFromFloat(Type *type, double value);
extern CInt64 CMach_CalcIntMonadic(Type *type, SInt16 op, CInt64 val);
extern CInt64 CMach_CalcIntDiadic(Type *type, CInt64 a, SInt16 op, CInt64 b);
#if VERSION >= VERSION_GC_1_3
extern TypeIntegral *fn_004bfed0(SInt16 token, SInt16 lengthModifier, SInt16 signModifier);
extern Boolean fn_004bff30(Type *type);
#endif
extern int CMach_GetQUALalign(int qualifiers);
extern void CMach_PrintFloat(char *output, Float value);
extern Float CMachine_RoundFloatToType(Type *type, Float value);
#if VERSION >= VERSION_GC_2_7
extern void fn_004bf290(DeclInfo *declinfo);
#endif
extern void CMach_ReInitRuntimeObjects(void);
#if VERSION >= VERSION_GC_1_3
extern void CMach_SaveCodeGenOptions(CodeGenOptions *options);
extern void CMach_RestoreCodeGenOptions(const CodeGenOptions *options);
#endif
extern Float CMach_FloatReciprocal(Float value);
#if VERSION >= VERSION_GC_1_3
extern CInt64 CMach_CalcVec2x32Convert(Type *type, Type *otherType, CInt64 value);
#endif
extern Boolean CMach_FloatIsPowerOf2(Float f);
extern double data_0055fd18;
extern double double_four;
extern double data_0055fd28;
extern double data_0055fd30;
extern double data_0055fd38;
extern double data_0055fd40;
extern double data_0055fd48;
extern double data_0055fd50;
extern double data_0055fd58;
extern double data_0055fd60;
extern Boolean Type_RequiresMemoryReturn(Type *type);
extern const char *CMach_GetCPU(void);
extern Boolean CMach_PassResultInHiddenArg(Type *type);
extern Boolean CMach_GetFunctionResultClass(TypeFunc *functype);

#ifdef __cplusplus
}
#endif

#endif
