#define CERROR_FILE "CPrep.c"
#include "compiler/common.h"
#include "compiler/CPrep.h"
#include "compiler/enode.h"
#include "compiler/objects.h"
#include "compiler/scopes.h"
#include "compiler/types.h"
#include "compiler/CBrowse.h"
#include "compiler/CDecl.h"
#include "compiler/CError.h"
#include "compiler/CException.h"
#include "compiler/CExpr2.h"
#include "compiler/CFunc.h"
#include "compiler/CInt64.h"
#include "compiler/CMachine.h"
#include "compiler/CObjC.h"
#include "compiler/CPrepTokenizer.h"
#include "compiler/CPreprocess.h"
#include "compiler/CodeGen.h"
#include "compiler/DWARF.h"
#include "compiler/FuncLevelAsmPPC.h"
#include "compiler/IrOptimizer.h"
#include "compiler/ObjGen_PPC_EABI.h"
#include "compiler/Registers.h"
#include "compiler/StackFrameEABI.h"
#include "driver/CLDropinCallbacks_V10.h"
#include "driver/CLPluginRequests.h"
#include "driver/COSToolsCLT.h"
#include "driver/CWPluginsPrivate.h"
#include "driver/Memory.h"

#if VERSION >= VERSION_GC_1_3
#include "driver/cc-eabi-ppc.h"
#endif
#include <time.h>

#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <stdio.h>
#include <stddef.h>

#if VERSION >= VERSION_GC_2_7
#define EMIT_FILE_LINE_DIRECTIVE() CPreprocess_EmitLineDirective(1)
#else
#define EMIT_FILE_LINE_DIRECTIVE() CPreprocess_EmitLineDirective()
#endif

#if VERSION >= VERSION_GC_2_7
#define VAR_INFO_SIZE sizeof(VarInfoGC27)
#else
#define VAR_INFO_SIZE sizeof(VarInfo)
#endif

#if VERSION >= VERSION_GC_1_3
#define SKIP_TO_CHAR(c) CPrep_MatchChar(c, 0)
#define SKIP_TO_DELIMITER(c) CPrep_MatchChar(c, 1)
#else
#define SKIP_TO_CHAR(c) CPrepTokenizer_SkipToChar(c)
#define SKIP_TO_DELIMITER(c) CPrepTokenizer_SkipToDelimiter(c)
#endif

#if VERSION >= VERSION_GC_1_3
#define CACHED_NAME_NODE(entry) ((entry)->name->nameNode)
#define CACHED_MOD_DATE(entry) ((entry)->name->fileModDate)
#else
#define CACHED_NAME_NODE(entry) ((entry)->value)
#define CACHED_MOD_DATE(entry) ((entry)->auxiliaryValue)
#endif

#if VERSION >= VERSION_GC_2_7
#define ASSERT_LINE(old, v13, current) (current)
#elif VERSION >= VERSION_GC_1_3
#define ASSERT_LINE(old, v13, current) (v13)
#else
#define ASSERT_LINE(old, v13, current) (old)
#endif

#if VERSION >= VERSION_GC_2_7
#define MWERKS_VERSION_STRING "0x2407"
#elif VERSION >= VERSION_GC_1_3
#define MWERKS_VERSION_STRING "0x2406"
#else
#define MWERKS_VERSION_STRING "0x2301"
#endif

MacroStack macro_stack[128];
UInt32 intconst_lo;
UInt8 data_00586fd0[256];
UInt8 f87_enabled;
UInt8 data_0058702f;
struct Macro **macro_buckets;
CPrepFileInfo *data_005875f8;
SInt32 line_count;
struct TStreamElement *buffered_token_buffer_end;
struct TStreamElement *bufferedTokenPosition;
int data_00587ef0;
UInt8 *token_start;
struct CPrepFileInfo *currentPFile;
UInt8 *cprep_cu;
char *macro_text_start;
int remainingBufferedTokenCount;
SInt16 macro_expansion_depth;
short current_file_index;
SInt16 data_00588470;
Boolean data_005884fd;
UInt8 data_0058850d;
UInt8 data_0058850f;
UInt8 data_00588516;
UInt8 data_00588523;
UInt8 data_0058852a;

#pragma sym off

#if VERSION >= VERSION_GC_1_3
#define PREDEFINED_MACRO(kind)
#else
#define PREDEFINED_MACRO(kind) = {NULL, NULL, NULL, 0, kind, 0, {NULL}}
#endif

static Macro data_0054fd08 PREDEFINED_MACRO(1);
static Macro data_0054fd1c PREDEFINED_MACRO(2);
static Macro data_0054fd30 PREDEFINED_MACRO(3);
static Macro data_0054fd44 PREDEFINED_MACRO(4);
static Macro data_0054fd58 PREDEFINED_MACRO(5);
static Macro data_0054fd6c PREDEFINED_MACRO(6);
static Macro data_0054fd80 PREDEFINED_MACRO(7);
static Macro data_0054fd94 PREDEFINED_MACRO(8);
static Macro data_0054fda8 PREDEFINED_MACRO(9);
static Macro cplusplus_predefined_macro PREDEFINED_MACRO(10);
static Macro data_0054fdd0 PREDEFINED_MACRO(11);
static Macro data_0054fde4 PREDEFINED_MACRO(12);
static Macro data_0054fdf8 PREDEFINED_MACRO(13);
static Macro data_0054fe0c PREDEFINED_MACRO(14);
static Macro data_0054fe20 PREDEFINED_MACRO(15);
static Macro optionalNameMacro PREDEFINED_MACRO(19);
static Macro data_0054fe48 PREDEFINED_MACRO(16);
static Macro data_0054fe5c PREDEFINED_MACRO(17);
static Macro data_0054fe70 PREDEFINED_MACRO(18);
static Macro data_0054fe84 PREDEFINED_MACRO(20);
static Macro data_0054fe98 PREDEFINED_MACRO(21);
static Macro data_0054feac PREDEFINED_MACRO(34);
static Macro data_0054fec0 PREDEFINED_MACRO(33);
static Macro data_0054fed4 PREDEFINED_MACRO(32);
#if VERSION >= VERSION_GC_1_3
static Macro stdc_version_macro;
static Macro stdc_hosted_macro;
static Macro ide_target_macro;
static Macro env_var_macro;
#endif

#define OPT_OFFSET(name) offsetof(struct CompilerLinkerOptions, name)
#define OPT_OFFSET_MASK 0x1fff
#define OPT_FLAG_LIST 0x2000
#define OPT_FLAG_CODEGEN 0x4000
#define OPT_FLAG_UPDATE_LIBFUNCS 0x8000

static OptionEntry pragma_options[] = {
#if VERSION >= VERSION_GC_1_3
    {"little_endian", OPT_FLAG_CODEGEN | OPT_OFFSET(littleendian)},
    {"longlong", OPT_OFFSET(longlong)},
    {"disable_registers", OPT_OFFSET(disable_registers)},
    {"fp_contract", OPT_OFFSET(fp_contract)},
    {"pool_data", OPT_OFFSET(usedatapool)},
    {"incompatible_return_small_structs", OPT_OFFSET(incompatible_return_small_structs)},
    {"create_file_object", OPT_OFFSET(create_file_object)},
    {"incompatible_sfpe_double_params", OPT_OFFSET(incompatible_sfpe_double_params)},
    {"ibm_stackframe", OPT_OFFSET(ibm_stackframe)},
    {"debug_listing", OPT_OFFSET(debug_listing)},
    {"profile", OPT_OFFSET(profile)},
    {"optimizewithasm", OPT_OFFSET(fc3)},
    {"use_lmw_stmw", OPT_OFFSET(use_lmw_stmw)},
    {"no_register_save_helpers", OPT_OFFSET(no_register_save_helpers)},
    {"cats", OPT_OFFSET(catssupport)},
    {"force_cats", OPT_OFFSET(forcecatssupport)},
    {"gecko_float_typecons", OPT_OFFSET(gecko_float_typecons)},
#if VERSION >= VERSION_GC_2_7
    {"disable_vector_frame", OPT_OFFSET(disable_vector_frame)},
#endif
    {"ppc_opt_bclr_bcctr", OPT_OFFSET(ppc_opt_bclr_bcctr)},
    {"misaligned_mem_access", OPT_OFFSET(misaligned_mem_access)},
    {"switch_tables", OPT_OFFSET(switch_tables)},
    {"prepare_compress", OPT_OFFSET(prepare_compress)},
    {"unsafe_global_reg_vars", OPT_OFFSET(unsafe_global_reg_vars)},
    {"ignore_global_reg_vars", OPT_OFFSET(ignore_global_reg_vars)},
#if VERSION >= VERSION_GC_2_7
    {"gprfloatcopy", OPT_OFFSET(gprfloatcopy)},
    {"old_style_bitfields", OPT_OFFSET(old_style_bitfields)},
#endif
    {"asmsemicolcomment", OPT_OFFSET(asmsemicolcomment)},
    {"asmpoundcomment", OPT_OFFSET(asmpoundcomment)},
    {"cplusplus", OPT_OFFSET(cplusplus)},
    {"ecplusplus", OPT_OFFSET(ecplusplus)},
    {"objective_c", OPT_OFFSET(objective_c)},
    {"objc_strict", OPT_OFFSET(objc_strict)},
    {"ARM_conform", OPT_OFFSET(ARM_conform)},
    {"ARM_scoping", OPT_OFFSET(ARMscoping)},
    {"require_prototypes", OPT_OFFSET(checkprotos)},
    {"trigraphs", OPT_OFFSET(trigraphs)},
    {"only_std_keywords", OPT_OFFSET(onlystdkeywords)},
    {"enumsalwaysint", OPT_OFFSET(enumsalwaysint)},
    {"ANSI_strict", OPT_OFFSET(ANSIstrict)},
    {"mpwc_relax", OPT_OFFSET(mpwc_relax)},
    {"mpwc_newline", OPT_OFFSET(mpwc_newline)},
    {"ignore_oldstyle", OPT_OFFSET(ignore_oldstyle)},
    {"cpp_extensions", OPT_OFFSET(cpp_extensions)},
    {"pointercast_lvalue", OPT_OFFSET(pointercast_lvalue)},
    {"RTTI", OPT_OFFSET(RTTI)},
    {"delete_exception", OPT_OFFSET(delete_exception)},
    {"oldalignment", OPT_OFFSET(oldalignment)},
    {"multibyteaware", OPT_OFFSET(multibyteaware)},
    {"unsigned_char", OPT_OFFSET(unsigned_char)},
    {"auto_inline", OPT_OFFSET(auto_inline)},
    {"inline_bottom_up", OPT_OFFSET(inline_bottom_up)},
    {"defer_codegen", OPT_OFFSET(defer_codegen)},
    {"direct_to_som", OPT_OFFSET(direct_to_som)},
    {"SOMCheckEnvironment", OPT_OFFSET(SOMCheckEnvironment)},
    {"SOMCallOptimization", OPT_OFFSET(SOMCallOptimization)},
    {"bool", OPT_OFFSET(booltruefalse)},
    {"old_enum_mangler", OPT_OFFSET(old_enum_mangler)},
    {"longlong_enums", OPT_OFFSET(longlong_enums)},
    {"no_tfuncinline", OPT_OFFSET(no_tfuncinline)},
    {"flat_include", OPT_OFFSET(flat_include)},
    {"syspath_once", OPT_OFFSET(syspath_once)},
    {"always_import", OPT_OFFSET(always_import)},
    {"simple_class_byval", OPT_OFFSET(simple_class_byval)},
    {"wchar_type", OPT_OFFSET(wchar_type)},
    {"vbase_ctor_offset", OPT_OFFSET(vbase_ctor_offset)},
    {"vbase_abi_v2", OPT_OFFSET(vbase_abi_v2)},
    {"def_inherited", OPT_OFFSET(def_inherited)},
    {"template_patch", OPT_OFFSET(template_patch)},
    {"template_friends", OPT_OFFSET(template_friends)},
    {"faster_pch_gen", OPT_OFFSET(faster_pch_gen)},
    {"array_new_delete", OPT_OFFSET(array_new_delete)},
    {"dollar_identifiers", OPT_OFFSET(dollar_identifiers)},
    {"def_inline_tfuncs", OPT_OFFSET(def_inline_tfuncs)},
    {"arg_dep_lookup", OPT_OFFSET(arg_dep_lookup)},
    {"simple_prepdump", OPT_OFFSET(simple_prepdump)},
    {"line_prepdump", OPT_OFFSET(line_prepdump)},
    {"fullpath_prepdump", OPT_OFFSET(fullpath_prepdump)},
    {"old_mtemplparser", OPT_OFFSET(old_mtemplparser)},
    {"suppress_init_code", OPT_OFFSET(suppress_init_code)},
    {"reverse_bitfields", OPT_OFFSET(reverse_bitfields)},
    {"c9x", OPT_OFFSET(c9x)},
    {"float_constants", OPT_OFFSET(float_constants)},
    {"no_static_dtors", OPT_OFFSET(no_static_dtors)},
    {"longlong_prepeval", OPT_OFFSET(longlong_prepeval)},
    {"const_strings", OPT_OFFSET(const_strings)},
    {"dumpir", OPT_OFFSET(dumpir)},
    {"experimental", OPT_OFFSET(experimental)},
    {"gcc_extensions", OPT_OFFSET(gcc_extensions)},
    {"stdc_fp_contract", OPT_OFFSET(stdc_fp_contract)},
    {"stdc_fenv_access", OPT_OFFSET(stdc_fenv_access)},
    {"stdc_cx_limitedr", OPT_OFFSET(stdc_cx_limitedr)},
    {"old_argmatch", OPT_OFFSET(old_argmatch)},
    {"optEH", OPT_OFFSET(optEH)},
    {"optEH2", OPT_OFFSET(optEH2)},
    {"new_mangler", OPT_OFFSET(new_mangler)},
#if VERSION >= VERSION_GC_2_7
    {"fullpath_file", OPT_OFFSET(fullpath_file)},
#endif
    {"microsoft_exceptions", OPT_OFFSET(microsoft_exceptions)},
    {"microsoft_RTTI", OPT_OFFSET(microsoft_exceptions)},
#if VERSION >= VERSION_GC_2_7
    {"stdc_libfuncname_redefined", OPT_FLAG_UPDATE_LIBFUNCS | OPT_OFFSET(stdc_libfuncname_redefined)},
    {"no-ansi-lib-builtin", OPT_OFFSET(stdc_libfuncname_redefined)},
#endif
    {"warning_errors", OPT_OFFSET(warningerrors)},
    {"extended_errorcheck", OPT_OFFSET(extended_errorcheck)},
    {"check_header_flags", OPT_OFFSET(check_header_flags)},
    {"supress_warnings", OPT_OFFSET(supress_warnings)},
    {"warn_illpragma", OPT_OFFSET(warn_illpragma)},
    {"warn_emptydecl", OPT_OFFSET(warn_emptydecl)},
    {"warn_possunwant", OPT_OFFSET(warn_possunwant)},
    {"warn_unusedvar", OPT_OFFSET(warn_unusedvar)},
    {"warn_unusedarg", OPT_OFFSET(warn_unusedarg)},
    {"warn_extracomma", OPT_OFFSET(warn_extracomma)},
    {"warn_hidevirtual", OPT_OFFSET(warn_hidevirtual)},
    {"warn_largeargs", OPT_OFFSET(warn_largeargs)},
    {"warn_implicitconv", OPT_OFFSET(warn_implicitconv)},
    {"warn_notinlined", OPT_OFFSET(warn_notinlined)},
    {"warn_structclass", OPT_OFFSET(warn_structclass)},
    {"warn_padding", OPT_OFFSET(warn_padding)},
    {"warn_no_side_effect", OPT_OFFSET(warn_no_side_effect)},
    {"warn_resultnotused", OPT_OFFSET(warn_resultnotused)},
    {"warn_ptr_int_conv", OPT_OFFSET(warn_ptr_int_conv)},
#if VERSION >= VERSION_GC_2_7
    {"warn_uninitializedvar", OPT_OFFSET(warn_uninitializedvar)},
#endif
    {"align_array_members", OPT_OFFSET(alignarraymembers)},
    {"dont_reuse_strings", OPT_OFFSET(dont_reuse_strings)},
    {"pool_strings", OPT_OFFSET(poolstrings)},
    {"explicit_zero_data", OPT_OFFSET(explicit_zero_data)},
    {"readonly_strings", OPT_OFFSET(readonly_strings)},
    {"opt_common_subs", OPT_OFFSET(commonsubs)},
    {"opt_loop_invariants", OPT_OFFSET(loopinvariants)},
    {"opt_propagation", OPT_OFFSET(propagation)},
    {"opt_unroll_loops", OPT_OFFSET(unrolling)},
    {"opt_lifetimes", OPT_OFFSET(lifetimes)},
    {"opt_strength_reduction", OPT_OFFSET(strengthreduction)},
    {"opt_strength_reduction_strict", OPT_OFFSET(strengthreductionstrict)},
    {"opt_dead_code", OPT_OFFSET(deadcode)},
    {"opt_dead_assignments", OPT_OFFSET(deadstore)},
    {"opt_vectorize_loops", OPT_OFFSET(vectorizeloops)},
    {"opt_pointer_analysis", OPT_OFFSET(opt_pointer_analysis)},
    {"exceptions", OPT_OFFSET(exceptions)},
    {"dont_inline", OPT_OFFSET(dontinline)},
    {"always_inline", OPT_OFFSET(alwaysinline)},
    {"optimize_for_size", OPT_OFFSET(optimizesize)},
    {"peephole", OPT_OFFSET(peephole)},
    {"global_optimizer", OPT_OFFSET(globaloptimizer)},
    {"side_effects", OPT_OFFSET(sideeffects)},
    {"internal", OPT_FLAG_LIST | OPT_OFFSET(cfm_internal)},
    {"import", OPT_FLAG_LIST | OPT_OFFSET(cfm_import)},
    {"export", OPT_FLAG_LIST | OPT_OFFSET(cfm_export)},
    {"lib_export", OPT_FLAG_LIST | OPT_OFFSET(cfm_lib_export)},
    {"nosyminline", OPT_OFFSET(nosyminline)},
    {"force_active", OPT_OFFSET(force_active)},
    {"block_assign", OPT_OFFSET(block_assign)},
    {"has8bytebitfields", OPT_OFFSET(has8bytebitfields)},
    {"sym", OPT_OFFSET(filesyminfo)},
#else
    {"little_endian", OPT_FLAG_CODEGEN | OPT_OFFSET(littleendian)},
    {"longlong", OPT_OFFSET(longlong)},
    {"disable_registers", OPT_OFFSET(disable_registers)},
    {"fp_contract", OPT_OFFSET(fp_contract)},
    {"cats", OPT_OFFSET(catssupport)},
    {"force_cats", OPT_OFFSET(forcecatssupport)},
    {"pool_data", OPT_OFFSET(usedatapool)},
    {"use_lmw_stmw", OPT_OFFSET(use_lmw_stmw)},
    {"incompatible_return_small_structs", OPT_OFFSET(incompatible_return_small_structs)},
    {"create_file_object", OPT_OFFSET(create_file_object)},
    {"incompatible_sfpe_double_params", OPT_OFFSET(incompatible_sfpe_double_params)},
    {"debug_listing", OPT_OFFSET(debug_listing)},
    {"rsqrt", OPT_OFFSET(rsqrt)},
    {"k63d", OPT_OFFSET(k63d)},
    {"3dnow", OPT_OFFSET(k63d)},
    {"cplusplus", OPT_OFFSET(cplusplus)},
    {"ecplusplus", OPT_OFFSET(ecplusplus)},
    {"objective_c", OPT_OFFSET(objective_c)},
    {"objc_strict", OPT_OFFSET(objc_strict)},
    {"ARM_conform", OPT_OFFSET(ARM_conform)},
    {"ARM_scoping", OPT_OFFSET(ARMscoping)},
    {"require_prototypes", OPT_OFFSET(checkprotos)},
    {"trigraphs", OPT_OFFSET(trigraphs)},
    {"only_std_keywords", OPT_OFFSET(onlystdkeywords)},
    {"enumsalwaysint", OPT_OFFSET(enumsalwaysint)},
    {"ANSI_strict", OPT_OFFSET(ANSIstrict)},
    {"mpwc_relax", OPT_OFFSET(mpwc_relax)},
    {"mpwc_newline", OPT_OFFSET(mpwc_newline)},
    {"ignore_oldstyle", OPT_OFFSET(ignore_oldstyle)},
    {"cpp_extensions", OPT_OFFSET(cpp_extensions)},
    {"pointercast_lvalue", OPT_OFFSET(pointercast_lvalue)},
    {"RTTI", OPT_OFFSET(RTTI)},
    {"delete_exception", OPT_OFFSET(delete_exception)},
    {"oldalignment", OPT_OFFSET(oldalignment)},
    {"multibyteaware", OPT_OFFSET(multibyteaware)},
    {"unsigned_char", OPT_OFFSET(unsigned_char)},
    {"auto_inline", OPT_OFFSET(auto_inline)},
    {"defer_codegen", OPT_OFFSET(defer_codegen)},
    {"direct_to_som", OPT_OFFSET(direct_to_som)},
    {"SOMCheckEnvironment", OPT_OFFSET(SOMCheckEnvironment)},
    {"SOMCallOptimization", OPT_OFFSET(SOMCallOptimization)},
    {"bool", OPT_OFFSET(booltruefalse)},
    {"old_enum_mangler", OPT_OFFSET(old_enum_mangler)},
    {"longlong_enums", OPT_OFFSET(longlong_enums)},
    {"no_tfuncinline", OPT_OFFSET(no_tfuncinline)},
    {"flat_include", OPT_OFFSET(flat_include)},
    {"syspath_once", OPT_OFFSET(syspath_once)},
    {"always_import", OPT_OFFSET(always_import)},
    {"simple_class_byval", OPT_OFFSET(simple_class_byval)},
    {"wchar_type", OPT_OFFSET(wchar_type)},
    {"vbase_ctor_offset", OPT_OFFSET(vbase_ctor_offset)},
    {"vbase_abi_v2", OPT_OFFSET(vbase_abi_v2)},
    {"def_inherited", OPT_OFFSET(def_inherited)},
    {"template_patch", OPT_OFFSET(template_patch)},
    {"template_friends", OPT_OFFSET(template_friends)},
    {"faster_pch_gen", OPT_OFFSET(faster_pch_gen)},
    {"array_new_delete", OPT_OFFSET(array_new_delete)},
    {"dollar_identifiers", OPT_OFFSET(dollar_identifiers)},
    {"def_inline_tfuncs", OPT_OFFSET(def_inline_tfuncs)},
    {"arg_dep_lookup", OPT_OFFSET(arg_dep_lookup)},
    {"simple_prepdump", OPT_OFFSET(simple_prepdump)},
    {"line_prepdump", OPT_OFFSET(line_prepdump)},
    {"fullpath_prepdump", OPT_OFFSET(fullpath_prepdump)},
    {"old_mtemplparser", OPT_OFFSET(old_mtemplparser)},
    {"suppress_init_code", OPT_OFFSET(suppress_init_code)},
    {"reverse_bitfields", OPT_OFFSET(reverse_bitfields)},
    {"c9x", OPT_OFFSET(c9x)},
    {"float_constants", OPT_OFFSET(float_constants)},
    {"no_static_dtors", OPT_OFFSET(no_static_dtors)},
    {"longlong_prepeval", OPT_OFFSET(longlong_prepeval)},
    {"const_strings", OPT_OFFSET(const_strings)},
    {"dumpir", OPT_OFFSET(dumpir)},
    {"experimental", OPT_OFFSET(experimental)},
    {"gcc_extensions", OPT_OFFSET(gcc_extensions)},
    {"stdc_fp_contract", OPT_OFFSET(stdc_fp_contract)},
    {"stdc_fenv_access", OPT_OFFSET(stdc_fenv_access)},
    {"stdc_cx_limitedr", OPT_OFFSET(stdc_cx_limitedr)},
    {"microsoft_exceptions", OPT_OFFSET(microsoft_EH)},
    {"microsoft_RTTI", OPT_OFFSET(microsoft_EH)},
    {"warning_errors", OPT_OFFSET(warningerrors)},
    {"extended_errorcheck", OPT_OFFSET(extended_errorcheck)},
    {"check_header_flags", OPT_OFFSET(check_header_flags)},
    {"warn_illpragma", OPT_OFFSET(warn_illpragma)},
    {"warn_emptydecl", OPT_OFFSET(warn_emptydecl)},
    {"warn_possunwant", OPT_OFFSET(warn_possunwant)},
    {"warn_unusedvar", OPT_OFFSET(warn_unusedvar)},
    {"warn_unusedarg", OPT_OFFSET(warn_unusedarg)},
    {"warn_extracomma", OPT_OFFSET(warn_extracomma)},
    {"warn_hidevirtual", OPT_OFFSET(warn_hidevirtual)},
    {"warn_largeargs", OPT_OFFSET(warn_largeargs)},
    {"warn_implicitconv", OPT_OFFSET(warn_implicitconv)},
    {"warn_notinlined", OPT_OFFSET(warn_notinlined)},
    {"warn_structclass", OPT_OFFSET(warn_structclass)},
    {"warn_padding", OPT_OFFSET(warn_padding)},
    {"warn_no_side_effect", OPT_OFFSET(warn_no_side_effect)},
    {"warn_resultnotused", OPT_OFFSET(warn_resultnotused)},
    {"align_array_members", OPT_OFFSET(alignarraymembers)},
    {"dont_reuse_strings", OPT_OFFSET(dont_reuse_strings)},
    {"pool_strings", OPT_OFFSET(poolstrings)},
    {"explicit_zero_data", OPT_OFFSET(explicit_zero_data)},
    {"readonly_strings", OPT_OFFSET(readonly_strings)},
    {"opt_common_subs", OPT_OFFSET(commonsubs)},
    {"opt_loop_invariants", OPT_OFFSET(loopinvariants)},
    {"opt_propagation", OPT_OFFSET(propagation)},
    {"opt_unroll_loops", OPT_OFFSET(unrolling)},
    {"opt_lifetimes", OPT_OFFSET(lifetimes)},
    {"opt_strength_reduction", OPT_OFFSET(strengthreduction)},
    {"opt_strength_reduction_strict", OPT_OFFSET(strengthreductionstrict)},
    {"opt_dead_code", OPT_OFFSET(deadcode)},
    {"opt_dead_assignments", OPT_OFFSET(deadstore)},
    {"opt_vectorize_loops", OPT_OFFSET(vectorizeloops)},
    {"exceptions", OPT_OFFSET(exceptions)},
    {"dont_inline", OPT_OFFSET(dontinline)},
    {"always_inline", OPT_OFFSET(alwaysinline)},
    {"optimize_for_size", OPT_OFFSET(optimizesize)},
    {"peephole", OPT_OFFSET(peephole)},
    {"global_optimizer", OPT_OFFSET(globaloptimizer)},
    {"side_effects", OPT_OFFSET(sideeffects)},
    {"profile", OPT_OFFSET(profile)},
    {"internal", OPT_FLAG_LIST | OPT_OFFSET(cfm_internal)},
    {"import", OPT_FLAG_LIST | OPT_OFFSET(cfm_import)},
    {"export", OPT_FLAG_LIST | OPT_OFFSET(cfm_export)},
    {"lib_export", OPT_FLAG_LIST | OPT_OFFSET(cfm_lib_export)},
    {"nosyminline", OPT_OFFSET(nosyminline)},
    {"force_active", OPT_OFFSET(force_active)},
    {"sym", OPT_OFFSET(filesyminfo)},
#endif
    {NULL, 0x0},
};

#pragma options align = mac68k
static struct CPrepRec data_0057f6c8[64];
static SInt16 if_depth;
static struct CPrepFileInfo *data_0057f94a[32];
static struct PrepNameCacheEntry *data_0057f9ca;
static UInt32 next_scaled_ticks;
static UInt8 data_0057f9d2;
static UInt8 data_0057f9d3;
static SInt32 data_0057f9d4;
static SInt32 text_offset;
static UInt8 data_0057f9dc;
static UInt8 data_0057f9dd;
static UInt8 data_0057f9de;
static struct CPrep_0043afc0_Entry saved_structalignments[128];
static SInt16 data_0057fce0;
static struct PragmaNode *pragma_list;
static struct IROOptNode *saved_options;
static struct CompilerLinkerOptions *data_0057fcea;
static UInt8 data_0057fcee;
static GList macro_text;
static struct StorageHandle *buffered_token_storage;
static struct TStreamElement *buffered_tokens;
static SInt32 buffered_token_capacity;
static SInt32 data_0057fd0c;
static unsigned char file_cannot_opened_name[64];
static unsigned int total_heap_size;
static struct TStreamElement lastBufferedToken;
static short data_0057fd6c;
#pragma options align = reset

typedef void (*Callback)(TStreamElement *);

typedef enum { CPrep_DidPush, CPrep_DidPop } CPrep_DidFlag;

#define NAMEBUF ((char *)data_00587fa0->name)
#define SETLINE()                                                                                                      \
    do {                                                                                                               \
        data_00588470 = 1;                                                                                             \
        data_00588524 = 1;                                                                                             \
        data_00588523 = 1;                                                                                             \
    } while (0)
#define KEYWORD()                                                                                                      \
    if (memcmp("if", NAMEBUF, 3) == 0)                                                                                 \
        parse_if_directive();                                                                                          \
    else if (memcmp("ifdef", NAMEBUF, 6) == 0)                                                                         \
        parse_ifdef_directive();                                                                                       \
    else if (memcmp("ifndef", NAMEBUF, 7) == 0)                                                                        \
        parse_ifndef();                                                                                                \
    else if (memcmp("elif", NAMEBUF, 5) == 0)                                                                          \
        parse_elif_directive();                                                                                        \
    else if (memcmp("else", NAMEBUF, 5) == 0)                                                                          \
        parse_else_directive();                                                                                        \
    else if (memcmp("endif", NAMEBUF, 6) == 0)                                                                         \
        parse_endif_directive();                                                                                       \
    else {                                                                                                             \
        CPrepTokenizer_SkipToEndOfLine();                                                                              \
        continue;                                                                                                      \
    }

#define REGN(name_, macro_)                                                                                            \
    do {                                                                                                               \
        HashNameNode *name = GetHashNameNode((name_));                                                                 \
        (macro_).name = name;                                                                                          \
        (macro_).next = macro_buckets[name->hashval];                                                                  \
        macro_buckets[(macro_).name->hashval] = &(macro_);                                                             \
        (macro_).isExpanding = 0;                                                                                      \
    } while (0)

#define CPrep_ERROR(line)                                                                                              \
    do {                                                                                                               \
        UInt8 saved_ = data_005884fd;                                                                                  \
        data_005884fd = 0;                                                                                             \
        data_0057f9dc = 1;                                                                                             \
        CError_ReportError(line);                                                                                      \
        data_005884fd = saved_;                                                                                        \
    } while (0)
#define PN ((char *)data_00587fa0->name)
#define EMIT(fn, line)                                                                                                 \
    do {                                                                                                               \
        UInt8 saved = data_005884fd;                                                                                   \
        data_005884fd = 0;                                                                                             \
        data_0057f9dc = 1;                                                                                             \
        fn(line);                                                                                                      \
        data_005884fd = saved;                                                                                         \
    } while (0)
#define PREP_ERR(line)                                                                                                 \
    do {                                                                                                               \
        UInt8 saved = data_005884fd;                                                                                   \
        data_005884fd = 0;                                                                                             \
        data_0057f9dc = 1;                                                                                             \
        CError_Warning(line);                                                                                          \
        data_005884fd = saved;                                                                                         \
    } while (0)

static void LogName(const unsigned char *name);
static void pop_macro_expansion_state(void);
static void CPrep_PushState(void *obj);
static void CPrep_Fatal(void);
static void CPrep_PopState(void);
static void CPrep_0043afc0_error(SInt32 code);
static void CPrep_ErrorBA(void);
static void CPrep_Error_439930(int line);
static Boolean CNameRef_IsNull(CNameRef *p);
static void CPrep_Push(SInt16 type);
static void CPrep_AddLine(SInt16 kind);
static SInt32 calc_line(CPrepFileInfo *p);
static void report_error(SInt16 code);
static SInt32 check_time(void);
static void CPrep_Error(SInt16 code);

static inline void process_newline(void)
{
    if (macro_expansion_depth == 0) {
        if (data_0058850f != 0)
            fn_004d6ed0();
        data_00587ef0++;
        line_count++;
        if (current_file_index <= 0)
            text_offset = calc_line(data_0057f94a[0]);
    }
    SETLINE();
    if (COS_GetTicks() > next_scaled_ticks) {
        if (check_time() != 0)
            CError_Longjmp();
        next_scaled_ticks = COS_GetTicks() + 5;
    }
}

static inline Type *CPrep_IntegerExpressionType(const CPrepValue *value)
{
    if (copts.longlong_prepeval != 0 || copts.c9x != 0)
        return value->isUnsigned ? (Type *)&stunsignedlonglong : (Type *)&stsignedlonglong;
    return value->isUnsigned ? (Type *)&stunsignedlong : (Type *)&stsignedlong;
}

static inline Type *CPrep_IntegerType(const CPrepValue *value)
{
    if (copts.longlong_prepeval || copts.c9x)
        return value->isUnsigned ? (Type *)&stunsignedlonglong : (Type *)&stsignedlonglong;
    else
        return value->isUnsigned ? (Type *)&stunsignedlong : (Type *)&stsignedlong;
}

#pragma sym reset

static inline void CPrep_ParseListingOption(void)
{
    UInt8 saved;
    if (CPrepTokenizer_ScanToken() == -3) {
        if (memcmp(PN, "on", 3) == 0) {
            data_0057f9d3 = 1;
            return;
        }
        if (memcmp(PN, "off", 4) == 0) {
            data_0057f9d3 = 0;
            return;
        }
    }
    if (copts.warn_illpragma) {
        saved = data_005884fd;
        data_005884fd = 0;
        data_0057f9dc = 1;
        CError_Warning(ERR_ILLEGAL_PRAGMA);
        data_005884fd = saved;
    }
}

#pragma sym off

static inline void warn_structalignment(void)
{
    if (copts.warn_illpragma) {
        CPrep_0043afc0_error(0xba);
    }
}

static inline void restorePrepSetting(void)
{
    struct IROOptNode *node = saved_options;
    while (node != NULL) {
        if (node->flag != 0 && node->code == OPT_OFFSET(fd1)) {
            copts.fd1 = node->value;
            node->flag = 0;
            return;
        }
        node = node->next;
    }
    copts.fd1 = data_0057fcea->fd1;
}

static inline void ApplyUnrollOption(void)
{
    IROOptNode *option = saved_options;
    while (option != NULL) {
        if (option->flag != 0 && option->code == OPT_OFFSET(unrollOption)) {
            copts.unrollOption = option->value;
            option->flag = 0;
            return;
        }
        option = option->next;
    }
    copts.unrollOption = data_0057fcea->unrollOption;
}

static inline void CPrep_RestoreOptimizationLevel(void)
{
    IROOptNode *p = saved_options;
    while (p != NULL) {
        if (p->flag != 0 && p->code == OPT_OFFSET(deleteDeadInstructions)) {
            copts.deleteDeadInstructions = p->value;
            p->flag = 0;
            return;
        }
        p = p->next;
    }
    copts.deleteDeadInstructions = data_0057fcea->deleteDeadInstructions;
}

static inline void CPrep_0043bf00_inline1(unsigned int v1)
{
    IROOptNode *v14;
    v14 = saved_options;
    while ((int)v14 != 0) {
        if (v14->flag != 0 && v14->code == (int)v1) {
            ((UInt8 *)&copts)[(int)v1] = v14->value;
            v14->flag = 0;
            return;
        }
        v14 = v14->next;
    }
    ((UInt8 *)&copts)[(int)v1] = ((UInt8 *)data_0057fcea)[v1];
    return;
}

static inline Macro **macro_bucket_link(HashNameNode *name)
{
    return &macro_buckets[name->hashval];
}

static inline void remap_and_report_error(SInt16 code)
{
    Boolean save = data_005884fd;
    data_005884fd = 0;
    if (code == 0x66 && (macro_expansion_depth > 0 || currentTextPosition < textend))
        code = 0x69;
    data_0057f9dc = 1;
    CError_ReportError(code);
    data_005884fd = save;
}

static inline void CPrep_ErrorName(SInt16 code, char *name)
{
    Boolean save = data_005884fd;
    data_005884fd = 0;
    data_0057f9dc = 1;
    CError_ReportError(code, name);
    data_005884fd = save;
}

static inline void CPrep_Warning(SInt16 code)
{
    Boolean save = data_005884fd;
    data_005884fd = 0;
    data_0057f9dc = 1;
    CError_Warning(code);
    data_005884fd = save;
}

static inline void CPrep_WarningName(SInt16 code, char *name)
{
    Boolean save = data_005884fd;
    data_005884fd = 0;
    data_0057f9dc = 1;
    CError_Warning(code, name);
    data_005884fd = save;
}

static inline void CPrep_MacroRedefError(char *name, Boolean *flag)
{
    if (!*flag) {
        if (!copts.gcc_extensions) {
            if (copts.cpp_extensions) {
                if (copts.extended_errorcheck)
                    CPrep_WarningName(0x6c, name);
            } else {
                CPrep_ErrorName(0x6c, name);
            }
        }
        *flag = 1;
    }
}

static inline CPrepCU *CPrep_CurrentCompilationUnit(void)
{
    return (CPrepCU *)cprep_cu;
}

#pragma sym reset

#pragma auto_inline off
HashNameNode *fn_00441850(CWFileSpec *file, SInt32 *fileModDate)
{
    char fileName[256];
    COS_FileGetPathName(fileName, file, fileModDate);
    return GetHashNameNode(fileName);
}
#pragma auto_inline reset

#pragma sym off

int CPrep_AppendStringBounded(char *dst, char *src, int size)
{
    int len = strlen(dst);

    dst += len;
    size -= len;
    if (size < 0)
        return 1;
    while (size) {
        if ((*dst++ = *src++) == '\0')
            break;
        size--;
    }
    if (size == 0 && dst[-1] != '\0') {
        dst[-1] = '\0';
        return 1;
    }
    return 0;
}

unsigned int __stdcall CPrep_InvokeCompilerCallback(CWPluginPrivateContext *instance_id,
                                                    struct FileProcessingInfo *argument, const char *value)
{
    CWPluginPrivateContext *instance;

    if (argument == NULL) {
        return 3;
    }
    instance = (CWPluginPrivateContext *)validate_context_signature(instance_id);
    if (instance == NULL) {
        return 4;
    }
    return instance->compilerCallbacks->invoke(instance, argument, value);
}

#pragma auto_inline off
unsigned int __stdcall call_compiler_callback(CWPluginPrivateContext *object_id, void *argument, unsigned int result)
{
    CWPluginPrivateContext *object;
    if (argument == NULL) {
        return 3;
    }
    if (result == 0) {
        return 3;
    }
    object = validate_context_signature(object_id);
    if (object == NULL) {
        return 4;
    }
    return (*(unsigned int(__stdcall **)(CWPluginPrivateContext *, void *, unsigned int))object->compilerCallbacks)(
        object, argument, result);
}
#pragma auto_inline reset

#pragma sym reset

#pragma auto_inline off
SInt32 __stdcall CPrep_CallCompilerCallback(void *objectId, SInt32 argument)
{
    CWPluginPrivateContext *object;

    object = validate_context_signature(objectId);
    if (object == NULL) {
        return 4;
    }
    return object->compilerCallbacks->callback(object, argument);
}
#pragma auto_inline reset

#pragma sym off

unsigned int __stdcall CPrep_CallCompilerCallbackWithValue(CWPluginPrivateContext *object_id, unsigned int argument,
                                                           long *value)
{
    CWPluginPrivateContext *object;

    if (value == NULL) {
        return 3;
    }
    object = validate_context_signature(object_id);
    if (object == NULL) {
        return 4;
    }
    return ((int(__stdcall **)(CWPluginPrivateContext *, unsigned int, long *))object->compilerCallbacks)[2](
        object, argument, value);
}

unsigned int __stdcall CPrep_GetResultValues(CWPluginPrivateContext *handle, UInt32 *first_value, UInt32 *second_value)
{
    struct Value {
        unsigned short words[2];
    };
    struct ResultValues {
        unsigned char reserved[338];
        struct Value first;
        struct Value second;
    };
    CWPluginPrivateContext *record;
    struct ResultValues *values;

    if (first_value == NULL) {
        return 3;
    }
    if (second_value == NULL) {
        return 3;
    }
    record = validate_context_signature(handle);
    if (record == NULL) {
        return 4;
    }
    values = (struct ResultValues *)record;
    *(struct Value *)first_value = values->first;
    *(struct Value *)second_value = values->second;
    return 0;
}

int __stdcall CPrep_GetContextPayload(CWPluginPrivateContext *handle, CWFileSpec *destination)
{
    CWPluginPrivateContext *storage;
    if (destination == NULL)
        return 3;
    storage = (CWPluginPrivateContext *)validate_context_signature(handle);
    if (storage == NULL)
        return 4;
    *destination = storage->contextData.payload;
    return 0;
}

unsigned int __stdcall CPrep_GetDependencyOption(CWPluginPrivateContext *context, unsigned short *value)
{
    CWPluginPrivateContext *record;

    if (value == NULL) {
        return 3;
    }
    record = validate_context_signature(context);
    if (record == NULL) {
        return 4;
    }
    *value = record->dependencyOption;
    return 0;
}

unsigned int __stdcall CPrep_GetFileIndex(CWPluginPrivateContext *key, unsigned int *value)
{
    CWPluginPrivateContext *record;

    if (value == NULL) {
        return 3;
    }
    record = validate_context_signature(key);
    if (record == NULL) {
        return 4;
    }
    *value = record->requestData.fileIndex;
    return 0;
}

#pragma sym reset

SInt32 __stdcall CPrep_GetTargetSettings(CWPluginPrivateContext *context, TgtRec *target)
{
    CWPluginPrivateContext *plugin;

    if (target == NULL) {
        return 3;
    }
    plugin = validate_context_signature(context);
    if (plugin == NULL) {
        return 4;
    }
    if (plugin->apiVersion >= 10) {
        *target = *plugin->targetSettings;
    } else if (plugin->apiVersion >= 8) {
        target->head = plugin->targetSettings->head;
    } else {
        memset(target, 0, sizeof(*target));
        if (plugin->firstFile.name[0] != 0) {
            target->head.tag = 1;
        } else {
            target->head.tag = 0;
        }
        target->head.firstFile = plugin->firstFile;
        target->head.secondFile = plugin->secondFile;
        target->head.thirdFile = plugin->firstFile;
        target->head.linkage = plugin->linkage;
        target->head.firstByte = plugin->firstByte;
        target->head.secondByte = plugin->secondByte;
        target->head.thirdCode = plugin->thirdCode;
        target->head.fourthCode = plugin->fourthCode;
    }
    return 0;
}

#pragma sym off

unsigned int __stdcall CPrep_GetDependencyState(CWPluginPrivateContext *context, BrowseOptions *state)
{
    CWPluginPrivateContext *validatedContext;
    if (state == NULL) {
        return 3;
    }
    validatedContext = validate_context_signature(context);
    if (validatedContext == NULL) {
        return 4;
    }
    *state = validatedContext->dependencyState;
    return 0;
}

unsigned int __stdcall CPrep_GetReserved15d(CWPluginPrivateContext *context, unsigned char *value)
{
    CWPluginPrivateContext *record;

    if (value == NULL) {
        return 3;
    }
    record = validate_context_signature(context);
    if (record == NULL) {
        return 4;
    }
    *value = record->reserved15d;
    return 0;
}

unsigned int __stdcall CPrep_GetSetting(CWPluginPrivateContext *key, unsigned char *value)
{
    CWPluginPrivateContext *record;

    if (value == NULL) {
        return 3;
    }
    record = validate_context_signature(key);
    if (record == NULL) {
        return 4;
    }
    *value = record->setting;
    return 0;
}

unsigned int __stdcall CPrep_GetOperation(CWPluginPrivateContext *context, unsigned char *value)
{
    CWPluginPrivateContext *result;

    if (value == NULL) {
        return 3;
    }
    result = validate_context_signature(context);
    if (result == NULL) {
        return 4;
    }
    *value = result->operation;
    return 0;
}

unsigned int __stdcall CPrep_GetActive(CWPluginPrivateContext *context, unsigned char *value)
{
    CWPluginPrivateContext *state;

    if (value == NULL) {
        return 3;
    }
    state = validate_context_signature(context);
    if (state == NULL) {
        return 4;
    }
    *value = state->active;
    return 0;
}

int __stdcall CPrep_GetEnabled(CWPluginPrivateContext *context, unsigned char *value)
{
    CWPluginPrivateContext *record;

    if (value == NULL) {
        return 3;
    }
    record = validate_context_signature(context);
    if (record == NULL) {
        return 4;
    }
    *value = record->enabled;
    return 0;
}

#pragma auto_inline off

CWPluginPrivateContext *validate_context_signature(CWPluginPrivateContext *record)
{
    if (record && ((long)record->contextSignature == 'Comp' || (long)record->contextSignature == 'Link')) {
        return record;
    }
    return NULL;
}

#pragma auto_inline reset

#pragma sym reset

#if VERSION >= VERSION_GC_1_3
void CPrep_InsertSpecialMacro(Macro *macro, char *name)
{
    macro->name = GetHashNameNode(name);
    macro->flag = 1;
    macro->next = macro_buckets[macro->name->hashval];
    macro_buckets[macro->name->hashval] = macro;
    macro->isExpanding = 0;
}
#endif

#pragma sym off

void __stdcall CPrep_RegisterPredefinedMacros(void)
{
#if VERSION >= VERSION_GC_1_3
    CPrep_InsertSpecialMacro(&data_0054fd08, "__LINE__");
    CPrep_InsertSpecialMacro(&data_0054fd1c, "__FILE__");
    CPrep_InsertSpecialMacro(&data_0054fd30, "__DATE__");
    CPrep_InsertSpecialMacro(&data_0054fd44, "__TIME__");
    CPrep_InsertSpecialMacro(&data_0054fd58, "__STDC__");
    CPrep_InsertSpecialMacro(&stdc_version_macro, "__STDC_VERSION__");
    CPrep_InsertSpecialMacro(&stdc_hosted_macro, "__STDC_HOSTED__");
    CPrep_InsertSpecialMacro(&data_0054fd6c, "__CASM__");
    CPrep_InsertSpecialMacro(&cplusplus_predefined_macro, "__cplusplus");
    CPrep_InsertSpecialMacro(&data_0054fdf8, "__MWERKS__");
    CPrep_InsertSpecialMacro(&data_0054fe84, "__SOM_ENABLED__");
    CPrep_InsertSpecialMacro(&data_0054feac, "__embedded_cplusplus");
    CPrep_InsertSpecialMacro(&data_0054fe5c, "__option");
    CPrep_InsertSpecialMacro(&ide_target_macro, "__ide_target");
    CPrep_InsertSpecialMacro(&env_var_macro, "__env_var");
    CodeGen_InsertSpecialMacros();
#else
    const char *optionalName;

    REGN("__FILE__", data_0054fd1c);
    REGN("__LINE__", data_0054fd08);
    REGN("__DATE__", data_0054fd30);
    REGN("__TIME__", data_0054fd44);
    REGN("__STDC__", data_0054fd58);
    REGN("__CASM__", data_0054fd6c);
    REGN("__MC68020__", data_0054fd80);
    REGN("__MC68881__", data_0054fd94);
    REGN("__A5__", data_0054fda8);
    REGN("__cplusplus", cplusplus_predefined_macro);
    REGN("__IEEEdoubles__", data_0054fdd0);
    REGN("__fourbyteints__", data_0054fde4);
    REGN("__MWERKS__", data_0054fdf8);
    REGN("__profile__", data_0054fe48);
    REGN("__option", data_0054fe5c);
    REGN("__SOM_ENABLED__", data_0054fe84);
    REGN("__embedded_cplusplus", data_0054feac);
    REGN("__VEC__", data_0054fec0);
    REGN("__ALTIVEC__", data_0054fed4);
    REGN("powerc", data_0054fe0c);
    REGN("__powerc", data_0054fe20);
    REGN("__POWERPC__", data_0054fe70);

    optionalName = CMach_GetCPU();
    if (optionalName != NULL) {
        REGN((char *)optionalName, optionalNameMacro);
    }
    REGN("__PPC_EABI__", data_0054fe98);
#endif
}

unsigned int *CPrep_RemoveFlaggedMacros(void)
{
    Macro **p;
    int i;
    Macro *n;

    for (i = 0; i < 0x800; i++) {
        p = &macro_buckets[i];
        while ((n = *p) != NULL) {
            if (n->flag != 0) {
                *p = n->next;
            } else {
                p = &n->next;
            }
        }
    }
    return (unsigned int *)n;
}

#pragma sym reset

int initialize_preprocessor(void)
{
    SInt32 character;

    data_0057f9d4 = time(NULL);
    text_offset = 0;
    data_0057f9d3 = 0;
    data_0058850d = 0;
    data_0058852a = 0;
    data_0057f9de = 0;
    current_file_index = -1;
    line_count = next_scaled_ticks = 0;
    macrocheck = data_0057fcee = 1;
    string_literal_buffer_size = 0x100;
    macro_expansion_depth = if_depth = 0;
    data_005875f8 = NULL;
    data_0057f9ca = NULL;
    data_0057f9dc = func_errors = anyerrors = 0;
    concatenating_string_tokens = 0;
    data_00587708 = CError_LongJump;
    macro_text.data = NULL;
    data_00586da8.handle = NULL;
    if (InitGList(&macro_text, 10000) != 0) {
        CError_LongJump();
    }
    if ((string_literal_storage = COS_NewHandle(0x100)) == NULL) {
        CError_LongJump();
    }
    if ((buffered_token_storage = COS_NewHandle(1024 * sizeof(*buffered_tokens))) == NULL) {
        CError_LongJump();
    }
    COS_LockHandleHi(buffered_token_storage);
    buffered_tokens = buffered_token_storage->tokens;
    buffered_token_buffer_end = buffered_tokens + 1023;
    bufferedTokenPosition = buffered_tokens;
    buffered_token_capacity = 0x400;
    remainingBufferedTokenCount = 0;
    macro_buckets = (struct Macro **)galloc(2048 * sizeof(*macro_buckets));
    memclrw(macro_buckets, 2048 * sizeof(*macro_buckets));
    CPrep_RegisterPredefinedMacros();
    for (character = 0; 256 > character; character++) {
        data_00586fd0[character] = 0;
    }
    for (character = 'a';; character++) {
        data_00586fd0[character] = 1;
        if (character == 'z')
            break;
    }
    for (character = 'A';; character++) {
        data_00586fd0[character] = 1;
        if (character == 'Z')
            break;
    }
    for (character = '0';; character++) {
        data_00586fd0[character] = 2;
        if (character == '9')
            break;
    }
    data_0058702f = 1;
    f87_enabled = (copts.dollar_identifiers > 0);
    if (copts.filesyminfo) {
        DWARF_Init();
    }
    fn_0048b500();
    return 0;
}

#pragma sym off

void pop_files_and_release_heaps_and_lists(void)
{
    while (current_file_index >= 0) {
        CPrep_PopFile();
    }
    total_heap_size = CTool_TotalHeapSize();
    releaseheaps();
    data_00587708 = NULL;
    FreeGList(&macro_text);
    FreeGList(&data_00586da8.list);
    if (string_literal_storage != NULL) {
        COS_FreeHandle(string_literal_storage);
        string_literal_storage = NULL;
    }
    if (buffered_token_storage != NULL) {
        COS_FreeHandle(buffered_token_storage);
        buffered_token_storage = NULL;
    }
    buffered_tokens = buffered_token_buffer_end = bufferedTokenPosition = NULL;
}

#pragma sym reset

unsigned char fn_004401b0(unsigned char *name, unsigned char mode, unsigned char skip)
{
    CPrepFileInfo node;
    UInt32 type;
    SInt32 offset;
    short id;
    unsigned char resolvedName[258];
    unsigned short volume;
    SInt32 directory;
    DropinFileCallback input;
    char nameBuf[256];
    UInt8 *handle;
    unsigned int mapping;
    int isDefault;

    if (current_file_index >= 31) {
        data_0057f9dc = 1;
        CError_FatalError(ERR_INCLUDE_NESTING_OVERFLOW);
        return 0;
    }
    memclrw(&node, sizeof(node));
    isDefault = 0;
    if (mode == 0)
        isDefault = 1;
    node.isDefault = isDefault;
    if (name != NULL) {
        memclrw(&input, sizeof(input));
        input.enableDependencyLookup = mode;
        input.searchOption = 1;
        input.fileKey = 0xffffffff;
        memcpy(nameBuf, name + 1, name[0]);
        nameBuf[name[0]] = 0;
        if (CWPluginsPrivate_CallSignatureCallback(CPrep_CurrentCompilationUnit()->context, nameBuf, &input) != 0) {
            LogName(name);
            return 0;
        }
        if ((skip != 0 || data_0057f9d3 != 0) && input.callbackState != 0)
            return 1;
        node.textfile = input.output;
#if VERSION >= VERSION_GC_2_7
        node.nameNode = fn_00441850(&input.output, &node.fileModDate);
#endif
        if (input.fileReference != NULL) {
            if ((int)input.referenceKind == 1) {
                node.textbuffer = (char *)input.fileReference;
                node.textlength = input.referenceValue;
                node.fileID = input.lookupResult;
                node.recordbrowseinfo = input.lookupFailed;
            } else if ((int)input.referenceKind == 2) {
                CPrec_LoadPrecompiledHeader(0, (unsigned char *)input.fileReference);
                return 1;
            } else {
                LogName(name);
                return 0;
            }
        } else {
            COS_FileGetFSSpecInfo(&node.textfile, &volume, &directory, resolvedName);
            if (COS_FileOpen(&node.textfile, &id) != 0) {
                LogName(name);
                return 0;
            }
            if (COS_FileGetType(&node.textfile, &type) != 0 || COS_FileGetSize(id, &offset) != 0) {
                COS_FileClose(id);
                LogName(name);
                return 0;
            }
            if (type == copts.precompiledHeaderFileTypes[0]) {
                if (CPrep_CurrentCompilationUnit()->useMappedPrecompiledHeaders != 0) {
                    if (fn_0041bab0(CPrep_CurrentCompilationUnit()->context, offset, 1, &mapping) != 0 &&
                        fn_0041bab0(CPrep_CurrentCompilationUnit()->context, offset, 0, &mapping) != 0) {
                        COS_FileClose(id);
                        CError_LongJump();
                    }
                    fn_0041bb50(CPrep_CurrentCompilationUnit()->context, mapping, 0, &handle);
                    if (COS_FileRead(id, handle, offset) != 0) {
                        COS_FileClose(id);
                        CWPluginsPrivate_CallContextArgumentCallback(CPrep_CurrentCompilationUnit()->context, mapping);
                        LogName(name);
                        return 0;
                    }
                    COS_FileClose(id);
                    call_compiler_callback(CPrep_CurrentCompilationUnit()->context, &node, mapping);
                    CPrec_LoadPrecompiledHeader(0, handle);
                    fn_0041bbb0(CPrep_CurrentCompilationUnit()->context, mapping);
                    return 1;
                }
                CPrec_LoadPrecompiledHeader(id, NULL);
                COS_FileClose(id);
                return 1;
            }
            COS_FileClose(id);
            LogName(name);
            return 0;
        }
    } else {
        if (CPrep_CurrentCompilationUnit()->mainFileOffset == 0) {
            COS_FileGetFSSpecInfo(&CPrep_CurrentCompilationUnit()->mainFile, &volume, &directory, resolvedName);
            LogName(resolvedName);
            CError_DispatchAndLongJump();
            return 0;
        }
        node.textfile = CPrep_CurrentCompilationUnit()->mainFile;
        node.textbuffer = (char *)CPrep_CurrentCompilationUnit()->mainFileOffset;
        node.textlength = CPrep_CurrentCompilationUnit()->mainFileLength;
        node.fileID = CPrep_CurrentCompilationUnit()->mainFileAttributes;
        node.recordbrowseinfo = CPrep_CurrentCompilationUnit()->compiling;
    }
    if (current_file_index >= 0) {
        data_0057f94a[current_file_index]->linenumber = data_00587ef0;
        data_0057f94a[current_file_index]->hasprepline = data_0057f9dd;
        data_0057f94a[current_file_index]->pos =
            currentTextPosition - (UInt8 *)data_0057f94a[current_file_index]->textbuffer;
    }
    currentTextPosition = (UInt8 *)node.textbuffer;
    data_00587ef0 = 1;
    data_00588524 = 1;
    data_0057f94a[++current_file_index] = galloc(sizeof(node));
    *data_0057f94a[current_file_index] = node;
    currentPFile = data_0057f94a[current_file_index];
    data_00587fb0 = currentPFile->textbuffer;
    textend = (UInt8 *)currentPFile->textbuffer + currentPFile->textlength;
    if (data_0058850f != 0 && copts.simple_prepdump == 0)
        EMIT_FILE_LINE_DIRECTIVE();
#if VERSION >= VERSION_GC_1_3
    data_005df25c = NULL;
#endif
    return 1;
}

void CPrep_GrowBufferedTokenBuffer(SInt32 n)
{
    SInt32 count = bufferedTokenPosition - buffered_tokens;
    char *tokenData;

    COS_UnlockHandle(buffered_token_storage);
    if (!COS_ResizeHandle(buffered_token_storage, (buffered_token_capacity + n) * 24))
        CError_LongJump();
    COS_LockHandleHi(buffered_token_storage);
    buffered_token_capacity += n;
    tokenData = buffered_token_storage->data;
    buffered_tokens = (struct TStreamElement *)tokenData;
    buffered_token_buffer_end = &buffered_tokens[buffered_token_capacity - 1];
    bufferedTokenPosition = buffered_tokens + count;
}

#pragma sym off

void CPrep_GetBufferedTokenPosition(SInt32 *count)
{
    *count = bufferedTokenPosition - buffered_tokens;
}

void CPrep_SetBufferedTokenPosition(SInt32 *count)
{
    SInt32 value = *count;
    struct TStreamElement *top = bufferedTokenPosition;
    struct TStreamElement *next;
    remainingBufferedTokenCount += (top - buffered_tokens) - value;
    value = *count;
    next = buffered_tokens + value;
    bufferedTokenPosition = next;
}

#pragma sym reset

static void LogName(const unsigned char *name)
{
    short n;
    n = (short)name[0];
    if (n > 63)
        n = 63;
    memcpy(file_cannot_opened_name, (const void *)(name + 1), n);
    file_cannot_opened_name[n] = 0;
    if (currentPFile != NULL) {
        data_0057f9dc = 1;
        CError_ReportError(ERR_FILE_CANNOT_OPENED, file_cannot_opened_name);
    } else {
        CError_DispatchAndLongJump();
    }
}

#pragma sym off

void CPrep_UngetToken(void)
{
    remainingBufferedTokenCount++;
    bufferedTokenPosition--;
    if (bufferedTokenPosition < buffered_tokens)
        CError_FATAL(ASSERT_LINE(1237, 901, 909));
}

void CPrep_SetPosition(SInt32 *position)
{
    remainingBufferedTokenCount += (bufferedTokenPosition - buffered_tokens) - (*position - 1);
    bufferedTokenPosition = buffered_tokens + (*position - 1);
    tk = CPrepTokenizer_GetNextToken();
}

int scan_braced_tokens(void (*callback)(TStreamElement *), int count)
{
    TStreamElement record;
    int braceDepth;
#if VERSION >= VERSION_GC_1_3
    char savedPoundComment;
    char savedCPlusPlus;
    char startToken;
    char endToken;
    int level;
#endif
    short token;

#if VERSION >= VERSION_GC_1_3
    savedPoundComment = copts.asmpoundcomment;
    savedCPlusPlus = copts.cplusplus;
    level = 0;
#endif
    braceDepth = 1;
    count++;

    for (;;) {
        count++;
        switch ((token = CPrepTokenizer_GetNextToken())) {
            case 0:
                return 0;
#if VERSION >= VERSION_GC_1_3
            case TK_ASM:
                data_0058852a = 1;
                count++;
                token = CPrepTokenizer_GetNextToken();
                if (token == TK_VOLATILE || (token == TK_IDENTIFIER && !strcmp(data_00587fa0->name, "__volatile__"))) {
                    count++;
                    token = CPrepTokenizer_GetNextToken();
                }
                if (!token)
                    return 0;
                if (token == TK_EOL) {
                    token = CPrepTokenizer_GetNextToken();
                    count++;
                }
                if (token == '(') {
                    startToken = '(';
                    endToken = ')';
                } else if (token == '{') {
                    startToken = '{';
                    endToken = '}';
                    braceDepth++;
                }
                level = 1;
                data_005884fd = 1;
                count++;
                token = CPrepTokenizer_GetNextToken();
                if (token == '"') {
                    copts.cplusplus = 0;
                    copts.asmpoundcomment = 1;
                    break;
                }
                if (token)
                    break;
                return 0;
            case '(':
                if (startToken == token)
                    level++;
                break;
            case ')':
                if (level && endToken == token && !--level) {
                    data_0058852a = 0;
                    data_005884fd = 0;
                    copts.cplusplus = savedCPlusPlus;
                    copts.asmpoundcomment = savedPoundComment;
                }
                break;
#endif
            case TK_IDENTIFIER:
                if (callback != NULL) {
                    record = bufferedTokenPosition[-1];
                    callback(&record);
                    bufferedTokenPosition[-1] = record;
                    tk = (UInt16)record.tokentype;
                }
                break;
            case '{':
                braceDepth++;
#if VERSION >= VERSION_GC_1_3
                if (startToken == token)
                    level++;
#endif
                break;
            case '}':
#if VERSION >= VERSION_GC_1_3
                if (level && endToken == token && !--level) {
                    data_0058852a = 0;
                    data_005884fd = 0;
                    copts.cplusplus = savedCPlusPlus;
                    copts.asmpoundcomment = savedPoundComment;
                }
#endif
                if (--braceDepth <= 0)
                    return count;
                break;
        }
    }
}

void CPrep_SaveFunctionBodyTokens(TokenStream *result, void (*tokenCallback)(TStreamElement *), int option)
{
    TStreamElement firstToken;
    TStreamElement handlerToken;
    UInt8 savedMode;
    int tokenCount;
    int bodyStart;
    int firstTokenIndex;
    TStreamElement *tokenBuffer;
    UInt16 nextToken;
    Boolean hasHandlers;

    firstTokenIndex = bufferedTokenPosition - buffered_tokens - 1;
    hasHandlers = FALSE;
    result->tokens = 0;
    result->firsttoken = NULL;
    tokenCount = 0;
    bodyStart = 0;
    savedMode = data_0058850d;
    data_0058850d = 1;
    switch (tk) {
        case TK_TRY:
            hasHandlers = TRUE;
        case ':':
            tokenCount = 0;
            tokenCount++;
            for (;;) {
                switch (CPrepTokenizer_GetNextToken()) {
                    case 0x7b:
                        bodyStart = tokenCount;
                        break;
                    case 0:
                    case 0x3b:
                        bodyStart = 0;
                        break;
                    case -3:
                        if (tokenCallback) {
                            firstToken = bufferedTokenPosition[-1];
                            tokenCallback(&firstToken);
                            bufferedTokenPosition[-1] = firstToken;
                            tk = firstToken.tokentype;
                        }
                    default:
                        ++tokenCount;
                        continue;
                }
                break;
            }
            if (bodyStart == 0) {
                CError_ReportError(ERR_DECLARATION_SYNTAX_ERROR);
                data_0058850d = savedMode;
                return;
            }
            break;
        case '{':
            break;
        default:
            CError_ReportError(ERR_DECLARATION_SYNTAX_ERROR);
            data_0058850d = savedMode;
            return;
    }
    tokenCount = scan_braced_tokens(tokenCallback, bodyStart);
    if (tokenCount == 0) {
        CError_ReportError(ERR_DECLARATION_SYNTAX_ERROR);
        data_0058850d = savedMode;
        return;
    }
    if (hasHandlers) {
        for (;;) {
            switch (CPrepTokenizer_GetNextToken()) {
                case -7:
                    tokenCount++;
                    continue;
                case 0x144:
                    tokenCount++;
                    for (;;) {
                        switch (CPrepTokenizer_GetNextToken()) {
                            case 0x7b:
                                bodyStart = tokenCount;
                                break;
                            case 0:
                            case 0x3b:
                                bodyStart = 0;
                                break;
                            case -3:
                                if (tokenCallback) {
                                    handlerToken = bufferedTokenPosition[-1];
                                    tokenCallback(&handlerToken);
                                    bufferedTokenPosition[-1] = handlerToken;
                                    tk = handlerToken.tokentype;
                                }
                            default:
                                tokenCount++;
                                continue;
                        }
                        break;
                    }
                    if ((bodyStart == 0) ||
                        (tokenCount = scan_braced_tokens(tokenCallback, bodyStart), tokenCount == 0)) {
                        CError_ReportError(ERR_CATCH_EXPECTED);
                        data_0058850d = savedMode;
                        return;
                    }
                    nextToken = CPrepTokenizer_PeekNextToken();
                    if (nextToken == 0x144)
                        continue;
                    break;
                default:
                    CError_ReportError(ERR_CATCH_EXPECTED);
                    data_0058850d = savedMode;
                    return;
            }
            break;
        }
    }
    data_0058850d = savedMode;
    result->tokens = tokenCount;
    tokenBuffer = (TStreamElement *)galloc(tokenCount * sizeof(TStreamElement));
    result->firsttoken = tokenBuffer;
    memcpy(result->firsttoken, buffered_tokens + firstTokenIndex, tokenCount * sizeof(TStreamElement));
    return;
}

void CPrep_BufferTokensThroughSemicolon(TokenStream *buffer, void (*processToken)(struct TStreamElement *))
{
    int savedMode;
    SInt32 tokenCount;
    SInt32 firstToken;

    firstToken = (bufferedTokenPosition - buffered_tokens) - 1;
    savedMode = data_0058850d;
    data_0058850d = 1;
    buffer->tokens = 0;
    buffer->firsttoken = NULL;
    tokenCount = 1;
    while (tk != 0 && tk != ';') {
        tk = CPrepTokenizer_GetNextToken();
        if (tk == TK_IDENTIFIER && processToken != NULL) {
            processToken(bufferedTokenPosition - 1);
            tk = bufferedTokenPosition[-1].tokentype;
        }
        tokenCount++;
    }
    buffer->tokens = tokenCount;
    buffer->firsttoken = galloc(tokenCount * sizeof(*buffer->firsttoken));
    memcpy(buffer->firsttoken, buffered_tokens + firstToken, tokenCount * sizeof(*buffer->firsttoken));
    data_0058850d = savedMode;
}

void CPrep_InsertTokenBuffer(TokenStream *arg, SInt32 *result)
{
    SInt32 index;
    SInt32 count;
    char *tokenData;

    if (remainingBufferedTokenCount + (index = bufferedTokenPosition - buffered_tokens) + (count = arg->tokens) >=
        buffered_token_capacity) {
        COS_UnlockHandle(buffered_token_storage);
        if (!COS_ResizeHandle(buffered_token_storage, (buffered_token_capacity + count) * sizeof(TStreamElement)))
            CError_LongJump();
        COS_LockHandleHi(buffered_token_storage);
        buffered_token_capacity += count;
        tokenData = buffered_token_storage->data;
        buffered_tokens = (TStreamElement *)tokenData;
        buffered_token_buffer_end = buffered_tokens + (buffered_token_capacity - 1);
        bufferedTokenPosition = buffered_tokens + index;
    }
    if (remainingBufferedTokenCount != 0)
        memmove(bufferedTokenPosition + arg->tokens, bufferedTokenPosition,
                remainingBufferedTokenCount * sizeof(TStreamElement));
    memcpy(bufferedTokenPosition, arg->firsttoken, arg->tokens * sizeof(TStreamElement));
    remainingBufferedTokenCount += arg->tokens;
    *result = bufferedTokenPosition - buffered_tokens;
}

#pragma sym reset

void CPrep_RemoveBufferedTokens(TokenStream *stream, SInt32 *firstIndex)
{
    TStreamElement *firstEntry;
    SInt32 remainingCount;

    firstEntry = buffered_tokens + *firstIndex;
    remainingCount =
        remainingBufferedTokenCount + ((bufferedTokenPosition - buffered_tokens) - *firstIndex - stream->tokens);
    if (remainingCount >= 0) {
        if (remainingCount)
            memmove(firstEntry, firstEntry + stream->tokens, remainingCount * sizeof(TStreamElement));
        bufferedTokenPosition = firstEntry;
        remainingBufferedTokenCount = remainingCount;
    }
}

#pragma sym off

void CPrep_ResetBufferedTokenPosition(void)

{
    if (remainingBufferedTokenCount == 0) {
        bufferedTokenPosition = buffered_tokens;
    }
    return;
}

int fn_0043f860(char *p)
{
    int len;
    short c;

    if ((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') || *p == '_') {
        len = 1;
        p++;
        for (;;) {
            c = *p++;
            if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_')
                len++;
            else
                return len;
        }
    }

    switch (*p) {
        case '*':
            if (p[1] == '=')
                return 2;
            break;
        case '/':
            if (p[1] == '=' || p[1] == '*' || p[1] == '/')
                return 2;
            break;
        case '%':
            if (p[1] == '=')
                return 2;
            break;
        case '+':
            if (p[1] == '=' || p[1] == '+')
                return 2;
            break;
        case '-':
            if (p[1] == '>') {
                if (p[2] == '*')
                    return 3;
                return 2;
            }
            if (p[1] == '=' || p[1] == '-')
                return 2;
            break;
        case '<':
            if (p[1] == '=')
                return 2;
            if (p[1] == '<') {
                if (p[2] == '=')
                    return 3;
                return 2;
            }
            break;
        case '>':
            if (p[1] == '=')
                return 2;
            if (p[1] == '>') {
                if (p[2] == '=')
                    return 3;
                return 2;
            }
            break;
        case '&':
            if (p[1] == '=' || p[1] == '&')
                return 2;
            break;
        case '^':
            if (p[1] == '=')
                return 2;
            break;
        case '|':
            if (p[1] == '=' || p[1] == '|')
                return 2;
            break;
        case '=':
            if (p[1] == '=')
                return 2;
            break;
        case '!':
            if (p[1] == '=')
                return 2;
            break;
        case '.':
            if (p[1] == '.' && p[2] == '.')
                return 3;
            if (p[1] == '*')
                return 2;
            break;
        case ':':
            if (p[1] == ':')
                return 2;
            break;
    }
    return 1;
}

#pragma sym reset

#pragma auto_inline off
TStreamElement *CPrep_GetLastBufferedToken(void)
{
    if (buffered_tokens < bufferedTokenPosition)
        return bufferedTokenPosition - 1;
    return &lastBufferedToken;
}
#pragma auto_inline reset

#pragma sym off

void CPrep_GetTokenLocation(TStreamElement *token, CPrepFileInfo **file, SInt32 *position, short *column, SInt32 *line,
                            char *text, short *textpos, short *textcol, char *context, short *contextpos)
{
    SInt32 lineno;
    SInt32 j;
    SInt32 n;
    TStreamElement *tok;
    char *base, *cursor, *start;
    SInt32 offset;
    SInt32 i;
    short c;
    Boolean release;
    short auxshort;
    SInt32 auxlong;
    char *loaded;
    unsigned char name[256];
    CPrepFileInfo *pf;
    char *end;

    if (token && !token->tokenfile)
        token = NULL;
    tok = token;
    if (!tok && buffered_tokens < bufferedTokenPosition)
        tok = bufferedTokenPosition - 1;
    if (tok && !tok->tokenfile)
        CError_FATAL(1714);
    if (data_0057f9dc || !tok) {
        if (!currentPFile)
            CError_DispatchAndLongJump();
        *file = currentPFile;
        if (!macro_expansion_depth) {
            offset = (char *)currentTextPosition - data_00587fb0;
            if (data_0057f9dc && offset > 0)
                --offset;
        } else
            offset = macro_stack[0].pos - data_00587fb0;
        *position = offset;
    } else {
        *file = tok->tokenfile;
        *position = offset = tok->tokenoffset;
    }
    if (!(base = (pf = *file)->textbuffer)) {
        if (CWPluginsPrivate_ValidateAndCallCallback(*(CWPluginPrivateContext **)cprep_cu, (int)pf, (int)&loaded,
                                                     (int)&auxlong, (int)&auxshort)) {
            COS_FileGetFSSpecInfo(&pf->textfile, NULL, NULL, name);
            c = name[0];
            if (c > 63)
                c = 63;
            memcpy(file_cannot_opened_name, name + 1, c);
            file_cannot_opened_name[c] = 0;
            if (currentPFile) {
                data_0057f9dc = 1;
                CError_ReportError(ERR_FILE_CANNOT_OPENED, file_cannot_opened_name);
            } else
                CError_DispatchAndLongJump();
            CError_DispatchAndLongJump();
            base = NULL;
        } else
            base = loaded;
        release = 1;
    } else
        release = 0;
    if (!data_0057f9dd) {
        for (n = 1, j = 0; j < offset; j++)
            if (base[j] == 13)
                n++;
        *line = n;
    } else
        *line = lineno = data_00587ef0;
    c = fn_0043f860(end = base + offset);
    *column = c;
    if (!token && macro_expansion_depth == 1) {
        cursor = (char *)token_start;
        start = macro_text_start;
    } else {
        start = base;
        cursor = end;
    }
    *textpos = 0;
    for (i = 1; i < 80 && cursor - i >= start && cursor[-i] != 13; i++) {
    }
    --i;
    while ((c = cursor[-i]) && (c == 32 || c == 9 || c == 4))
        --i;
    j = 0;
    while ((c = cursor[-i]) != 13 && c && j < 126) {
        if (!i)
            *textpos = j;
        if ((int)c != 4) {
            text[j] = c == 9 ? 32 : c;
            j++;
        }
        --i;
    }
    if (!i) {
        text[j] = 32;
        *textpos = j;
        text[j + 1] = 0;
        *textcol = 1;
    } else {
        text[j] = 0;
        *textcol = fn_0043f860(text + *textpos);
    }
    if (offset > 16) {
        cursor = end - 16;
        *contextpos = 16;
    } else {
        cursor = base;
        *contextpos = offset;
    }
    for (n = 0; n < 31 && *cursor; n++)
        context[n] = *cursor++;
    context[n] = 0;
    if (release)
        fn_0041b7f0(*(CWPluginPrivateContext **)cprep_cu, base);
    data_0057f9dc = 0;
}

#pragma auto_inline off
NameSpaceList *CPrep_ReportError(short token)
{
    Boolean savedState = data_005884fd;
    NameSpaceList *result;

    data_005884fd = 0;
    if (token == 0x66 && (macro_expansion_depth > 0 || currentTextPosition < textend))
        token = 0x69;
    data_0057f9dc = 1;
    result = CError_ReportError(token);
    data_005884fd = savedState;
    return result;
}
#pragma auto_inline reset

void fn_0043f3e0(unsigned int token, char *name)
{
    unsigned char saved;

    saved = data_005884fd;
    data_005884fd = 0;
    data_0057f9dc = 1;
    if ((unsigned short)token == 102 && (macro_expansion_depth > 0 || currentTextPosition < textend)) {
        CError_ReportError(105U);
    } else {
        CError_ReportError((short)token, name);
    }
    data_005884fd = saved;
}

void fn_0043f3b0(short warningCode)
{
    Boolean savedFlag = data_005884fd;
    data_005884fd = 0;
    data_0057f9dc = 1;
    CError_Warning(warningCode);
    data_005884fd = savedFlag;
}

#pragma sym reset

void CPrep_PopFile(void)
{
    CPrepFileInfo *input;

    if (current_file_index < 0)
        return;
    fn_0041b7f0(((CPrepCU *)cprep_cu)->context, currentPFile->textbuffer);
    currentPFile->textbuffer = NULL;
#if VERSION >= VERSION_GC_1_3
    if (data_005df25c != NULL && data_005df25c->textbuffer != NULL) {
        fn_0041b7f0(compiler_plugin_cu.context, data_005df25c->textbuffer);
        data_005df25c->textbuffer = NULL;
        data_005df25c = NULL;
    }
#endif
    --current_file_index;
    if (current_file_index >= 0) {
        input = data_0057f94a[current_file_index];
        data_00587fb0 = (currentPFile = input)->textbuffer;
        textend = (UInt8 *)((*(CPrepFileInfo *volatile *)&currentPFile)->textbuffer +
                            (*(CPrepFileInfo *volatile *)&currentPFile)->textlength);
        currentTextPosition = (UInt8 *)(data_00587fb0 + input->pos);
        data_00587ef0 = (*(CPrepFileInfo *volatile *)&currentPFile)->linenumber;
        data_0057f9dd = (*(CPrepFileInfo *volatile *)&currentPFile)->hasprepline;
        data_00588524 = 1;
    }
    if (data_0058850f != 0 && copts.simple_prepdump == 0)
        EMIT_FILE_LINE_DIRECTIVE();
}

#pragma sym off

void fn_0043f1f0(FileOffsetInfo *name)
{
    PrepNameCacheEntry *entry;
    PrepNameCacheEntry *newEntry;
    CPrepFileInfo *currentName;

    if ((currentName = name->file) == NULL)
        return;
    if (currentName == data_0057f94a[0]) {
        if (data_005875f8 == NULL)
            return;
        if (((CPrepCU *)cprep_cu)->precompiling != 1)
            fn_0048b160(NULL, 0, 0);
        data_005875f8 = NULL;
        return;
    }
    if (data_005875f8 == currentName)
        return;
    for (entry = data_0057f9ca; entry != NULL; entry = entry->next) {
        if (currentName == entry->name) {
            if (((CPrepCU *)cprep_cu)->precompiling != 1)
                fn_0048b160(CACHED_NAME_NODE(entry), CACHED_MOD_DATE(entry), 0);
            data_005875f8 = name->file;
            return;
        }
    }
#if VERSION >= VERSION_GC_1_3
    if (currentName == data_005df25c) {
        if (((CPrepCU *)cprep_cu)->precompiling != 1)
            fn_0048b160(data_005df25c->nameNode, data_005df25c->fileModDate, 0);
        data_005875f8 = name->file;
        return;
    }
#endif
    newEntry = galloc(sizeof(PrepNameCacheEntry));
    newEntry->next = data_0057f9ca;
    data_0057f9ca = newEntry;
    newEntry->name = name->file;
#if VERSION < VERSION_GC_1_3
    newEntry->value = fn_00441850(&newEntry->name->textfile, &newEntry->auxiliaryValue);
#endif
    if (((CPrepCU *)cprep_cu)->precompiling != 1)
        fn_0048b160(CACHED_NAME_NODE(newEntry), CACHED_MOD_DATE(newEntry), 1);
    data_005875f8 = name->file;
}

void CPrep_GetFOI(FileOffsetInfo *location, TStreamElement *record)
{
    if ((record == NULL) || (record->tokenfile == NULL)) {
        if (buffered_tokens < bufferedTokenPosition) {
            location->file = bufferedTokenPosition[-1].tokenfile;
            location->tokenline = bufferedTokenPosition[-1].tokenline;
#if VERSION >= VERSION_GC_1_3
            location->tokenoffset = bufferedTokenPosition[-1].tokenoffset;
#endif
        } else {
            location->file = data_0057f94a[current_file_index];
            location->tokenline = data_00587ef0;
#if VERSION >= VERSION_GC_1_3
            if (macro_expansion_depth)
                location->tokenoffset = macro_stack[0].pos - data_0057f94a[current_file_index]->textbuffer;
            else
                location->tokenoffset = (char *)currentTextPosition - data_0057f94a[current_file_index]->textbuffer;
#endif
        }
    } else {
        location->file = record->tokenfile;
        location->tokenline = record->tokenline;
#if VERSION >= VERSION_GC_1_3
        location->tokenoffset = record->tokenoffset;
#endif
    }
    location->is_inline = 0;
}

SInt32 CPrep_UpdateTokenLine(FileOffsetInfo *foi)
{
    int i;
    SInt32 line;

    if (buffered_tokens < bufferedTokenPosition &&
        bufferedTokenPosition[-1].tokenfile == (struct CPrepFileInfo *)foi->file) {
        line = bufferedTokenPosition[-1].tokenline;
        if (line > foi->tokenline)
            foi->tokenline = line;
    } else if (foi->file == data_0057f94a[current_file_index]) {
        if (data_00587ef0 > foi->tokenline)
            foi->tokenline = data_00587ef0;
    } else {
        for (i = current_file_index - 1; i >= 0; i--) {
            if (foi->file == data_0057f94a[i]) {
                if (data_0057f94a[i]->linenumber > foi->tokenline)
                    foi->tokenline = data_0057f94a[i]->linenumber;
                break;
            }
        }
    }
    return foi->tokenline;
}

void CPrep_GetPosition(CPrepFileInfo **position, SInt32 *offset)
{
    *position = currentPFile;
    if (macro_expansion_depth > 0)
        *offset = macro_stack[0].pos - data_00587fb0;
    else
        *offset = (char *)currentTextPosition - data_00587fb0;
}

#pragma sym reset

UInt8 CPrep_Compile(CPrepCU *cu)
{
    TStreamElement optionData;
    UInt8 result;
    CompilerLinkerOptions *optionSnapshot;
    CPrepCU *currentCU;

    data_0057fce0 = 0x80;
    data_00588515 = 0;
    data_00588516 = 0;
    cprep_cu = (UInt8 *)cu;
    currentPFile = NULL;
    data_00587ef0 = line_count = 0;
    data_0057f9dd = 0;

    if (CPrep_CallCompilerCallback(cu->context, 0) != 0)
        return 0;

    next_scaled_ticks = COS_GetTicks() + 5;
    result = 0;

    copts.delete_exception = 1;
    copts.SOMCallOptimization = 1;
    copts.template_patch = 1;
    copts.template_friends = 1;
    copts.simple_class_byval = 1;
    copts.array_new_delete = 1;
    copts.syspath_once = 1;
    copts.arg_dep_lookup = 1;
    copts.longlong_prepeval = copts.longlong = 1;
    copts.vbase_ctor_offset = 1;
    copts.vbase_abi_v2 = 1;

    if (CompilerTools_InitHeaps(CError_LongJump) != 0) {
        releaseheaps();
        data_00588516 = 1;
        result = 0xff;
    } else {
        if (_Setjmp(error_jmp_buf) == 0) {
            InitNameHash();
            initialize_preprocessor();
            CParser_Setup();
            currentCU = (CPrepCU *)cprep_cu;
            CException_ResetPrecompiledState(currentCU->precompiling);
            CSOM_NoOp();
            fn_0048b3f0();
            CBrowse_InitBrowseData(cu);
            fn_004401b0(NULL, 1, 0);
            if (*copts.f54 != 0)
                fn_004401b0((unsigned char *)copts.f54, 1, 0);

            optionSnapshot = galloc(sizeof(*optionSnapshot));
            data_0057fcea = optionSnapshot;
            *optionSnapshot = copts;

            pragma_list = NULL;
            saved_options = NULL;
            data_0058850f = cu->preprocessOnly;
            if (cu->preprocessOnly != 0)
                CPreprocess_OutputPreprocessedText();
            else
                cparser();

            if (CPrep_CallCompilerCallback(cu->context, line_count) != 0)
                anyerrors = 1;

            if (macro_expansion_depth != 0) {
                data_0057f9dc = 1;
                CError_FatalError(ERR_UNTERMINATED_IF_MACRO);
            } else if (if_depth != 0) {
                data_0057f9dc = 0;
                optionData.tokenfile = data_0057f6c8[if_depth - 1].file;
                optionData.tokenoffset = data_0057f6c8[if_depth - 1].pos;
                if (if_depth != 0)
                    CError_SetBufferedToken(&optionData);
                CError_FatalError(ERR_UNTERMINATED_IF_MACRO);
            }

            if (anyerrors == 0) {
                if (cu->precompiling == 1) {
                    CBrowse_StoreBrowseData(cu);
                    CPrec_WritePrecompiledFile();
                } else if (cu->preprocessOnly == 0) {
                    ObjGen_PPC_EABI_FinalizeOutputBuffers();
                    CBrowse_StoreBrowseData(cu);
                }
                result = 1;
            }

            if (cu->preprocessOnly != 0) {
                currentCU = (CPrepCU *)cprep_cu;
                currentCU->objectBuffer = (SInt32)data_00586da8.handle;
                data_00586da8.handle = NULL;
                currentCU = (CPrepCU *)cprep_cu;
                currentCU->browseBuffer = 0;
            }
        } else {
            CPrep_CallCompilerCallback(cu->context, line_count);
        }

        CParser_Cleanup();
        fn_004e0970();
        fn_004e67a0();
        fn_0048b2e0();
        fn_0048b2d0();
        pop_files_and_release_heaps_and_lists();
        CBrowse_FreeLists(cu);
    }

    cu->lineCount = line_count;
    if (data_00588516 != 0) {
        CompilerGetCString(7, error_message_buffer);
        currentCU = (CPrepCU *)cprep_cu;
        CWPluginsPrivate_InvokeMessageCallback(currentCU->context, NULL, error_message_buffer, NULL, 2, 0);
    }
    return result;
}

void CPrep_PopMacro(void)
{
    macro_expansion_depth--;
    if (macro_expansion_depth == 0 && data_0057fcee != 0)
        freeaheap();
    currentTextPosition = (UInt8 *)macro_stack[macro_expansion_depth].pos;
    macro_text_start = (char *)macro_stack[macro_expansion_depth].macname;
    if (macro_stack[macro_expansion_depth].macro != NULL)
        macro_stack[macro_expansion_depth].macro->isExpanding = 0;
    macrocheck = macro_stack[macro_expansion_depth].macrocheck;
    data_00588523 = 1;
}

#pragma sym off

Boolean fn_0043ecb0(short ch)
{
    char *p;
    short level;
    short c;

    p = (char *)currentTextPosition;
    level = macro_expansion_depth;
    for (;;) {
        switch (c = *p) {
            case 0:
                if (level <= 0)
                    return 0;
                p = macro_stack[--level].pos;
                continue;
            case 13:
                p++;
                continue;
        }
        if (c == ch)
            return 1;
        if (c == ' ' || (c >= 9 && c <= 12)) {
            p++;
            continue;
        }
        return 0;
    }
}

Macro *lookup_expandable_macro(void)
{
    unsigned char *token;
    unsigned int hash;
    HashNameNode *lookupName;
    Macro *entry;
    HashNameNode *name;
    unsigned int savedFlag;
    Macro **table;
    lookupName = name = data_00587fa0;
    table = macro_buckets;
    hash = lookupName->hashval;
    entry = table[hash];
    while (entry) {
        if (entry->name == name) {
            if (entry->flag) {
                if (entry == &data_0054fec0 && !copts.altivec_model)
                    return NULL;
                if (entry == &data_0054fd58 && copts.cplusplus)
                    return NULL;
                if (entry == &cplusplus_predefined_macro && !copts.cplusplus)
                    return NULL;
                if (entry == &data_0054feac && (!copts.cplusplus || !copts.ecplusplus))
                    return NULL;
            }
            if (entry->isExpanding) {
                data_0057f9d2 = 1;
                return NULL;
            }
            if (entry->nargs) {
                savedFlag = macrocheck;
                macrocheck = 0;
                skip_line_breaks_and_expand_macros();
                macrocheck = savedFlag;
                token = currentTextPosition;
                if (*token != '(')
                    return NULL;
            }
            return entry;
        }
        entry = entry->next;
    }
    return NULL;
}

Macro *find_expandable_macro(UInt8 *text)
{
    char character;
    HashNameNode *name = data_00587fa0;
    Macro *entry = macro_buckets[name->hashval];

    while (entry != NULL) {
        if (entry->name == name) {
            if (entry->isExpanding) {
                data_0057f9d2 = 1;
                return NULL;
            }
            if (entry->nargs != 0) {
                while ((character = *text) == ' ' || (character >= 9 && character <= 12))
                    text++;
                if (character != '(' && !fn_0043ecb0('('))
                    return NULL;
            }
            return entry;
        }
        entry = entry->next;
    }
    return NULL;
}

Macro *find_macro_for_expansion(UInt8 *p)
{
    char character;
    HashNameNode *key = data_00587fa0;
    Macro *node = macro_buckets[key->hashval];

    while (node != NULL) {
        if (node->name == key) {
            if (node->isExpanding != 0) {
                data_0057f9d2 = 1;
                return NULL;
            }
            if (node->nargs != 0) {
                while ((character = *p) == ' ' || (character >= '\t' && character <= '\f'))
                    p++;
                if (character != '(')
                    return NULL;
            }
            return node;
        }
        node = node->next;
    }
    return NULL;
}

Macro *find_macro(void)
{
    HashNameNode *key = (HashNameNode *)data_00587fa0;
    Macro *entry;
    for (entry = macro_buckets[key->hashval]; entry; entry = entry->next) {
        if (entry->name == key) {
            if (entry->flag) {
                if (entry == &data_0054fec0 && !copts.altivec_model)
                    return NULL;
                if (entry == &data_0054fd58 && copts.cplusplus)
                    return NULL;
                if (entry == &cplusplus_predefined_macro && !copts.cplusplus)
                    return NULL;
            }
            break;
        }
    }
    return entry;
}

#pragma sym reset

unsigned int lookup_available_macro(HashNameNode *name)
{
    Macro *node;
    node = macro_buckets[name->hashval];
    for (; node != NULL; node = node->next) {
        if (node->name == name) {
            if (node->flag == 0)
                break;
            if (node == &data_0054fec0) {
                if (copts.altivec_model == 0)
                    return 0;
            }
            if (node == &data_0054fd58) {
                if (copts.cplusplus != 0)
                    return 0;
            }
            if (node == &cplusplus_predefined_macro) {
                if (copts.cplusplus == 0)
                    return 0;
            }
            break;
        }
    }
    return (unsigned int)node;
}

#pragma sym off

void CPrep_IncrementCountersAndUpdateTextOffset(void)
{
    if (macro_expansion_depth == 0) {
        if (data_0058850f)
            fn_004d6ed0();
        data_00587ef0++;
        line_count++;
        if (current_file_index <= 0)
            text_offset = (char *)currentTextPosition - data_0057f94a[0]->textbuffer;
    }
}

void fn_0043e8f0(void)
{
    UInt32 ticks;

    if (macro_expansion_depth == 0) {
        if (data_0058850f != 0)
            fn_004d6ed0();
        data_00587ef0 += 1U;
        line_count += 1U;
        if (current_file_index <= 0)
            text_offset = (char *)currentTextPosition - data_0057f94a[0]->textbuffer;
    }
    data_00588470 = 1;
    data_00588524 = 1;
    data_00588523 = 1;
    ticks = COS_GetTicks();
    if (ticks > next_scaled_ticks) {
        struct CPrepCU *compilationUnit = (struct CPrepCU *)cprep_cu;
        if (CPrep_CallCompilerCallback(compilationUnit->context, line_count) != 0)
            CError_Longjmp();
        ticks = COS_GetTicks();
        ticks += 5;
        next_scaled_ticks = ticks;
    }
}

void skip_line_breaks_and_expand_macros(void)
{
    SInt8 ch;
    SInt8 savedMacroState;
    UInt8 *identifierStart;
    Macro *macro;
    UInt8 *expandedText;

    for (;;) {
        ch = CPrepTokenizer_ScanChar();
        switch (ch) {
            case 0:
                if (macro_expansion_depth != 0) {
                    pop_macro_expansion_state();
                    data_00588523 = 1;
                } else {
                    if (macro_expansion_depth > 0 || currentTextPosition >= textend) {
                        if (current_file_index > 0)
                            CPrep_PopFile();
                        else
                            return;
                    } else {
                        currentTextPosition = (UInt8 *)lookahead_position;
                    }
                }
                break;
            case 13:
                if (macro_expansion_depth == 0) {
                    if (data_0058850f != 0)
                        fn_004d6ed0();
                    data_00587ef0++;
                    line_count++;
                    if (current_file_index <= 0)
                        text_offset = (char *)currentTextPosition - data_0057f94a[0]->textbuffer;
                }
                data_00588470 = 1;
                data_00588524 = 1;
                data_00588523 = 1;
                if (COS_GetTicks() > next_scaled_ticks) {
                    struct CPrepCU *compilerUnit = (struct CPrepCU *)cprep_cu;
                    if (CPrep_CallCompilerCallback(compilerUnit->context, line_count))
                        CError_Longjmp();
                    next_scaled_ticks = COS_GetTicks() + 5;
                }
                currentTextPosition = (UInt8 *)lookahead_position;
                break;
            default:
                if (macrocheck != 0 && ((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || ch == '_')) {
                    currentTextPosition = CPrepTokenizer_ScanIdentifier(identifierStart = currentTextPosition);
                    macro = lookup_expandable_macro();
                    if (macro != NULL) {
                        data_0057fcee = macrocheck = 0;
                        savedMacroState = data_00588523;
                        expandedText = expand_macro(macro);
                        macrocheck = 1;
                        if (macro_expansion_depth >= 0x80) {
                            data_0057f9dc = 1;
                            CError_FatalError(ERR_MACROS_TOO_COMPLEX);
                        } else {
                            macro_stack[macro_expansion_depth].pos = (char *)currentTextPosition;
                            macro_stack[macro_expansion_depth].macname = macro_text_start;
                            macro_stack[macro_expansion_depth].macro = NULL;
                            macro_stack[macro_expansion_depth].macrocheck = 1;
                            macro_expansion_depth++;
                        }
                        macro_text_start = (char *)(currentTextPosition = token_start = expandedText);
                        data_0057fcee = 1;
                        macrocheck = 0;
                        data_00588523 = savedMacroState;
                        break;
                    }
                    currentTextPosition = identifierStart;
                }
                return;
        }
    }
}

static void pop_macro_expansion_state(void)
{
    macro_expansion_depth--;
    if (macro_expansion_depth == 0 && data_0057fcee != 0)
        freeaheap();
    currentTextPosition = (UInt8 *)macro_stack[macro_expansion_depth].pos;
    macro_text_start = macro_stack[macro_expansion_depth].macname;
    if (macro_stack[macro_expansion_depth].macro != NULL)
        macro_stack[macro_expansion_depth].macro->isExpanding = 0;
    macrocheck = macro_stack[macro_expansion_depth].macrocheck;
}

SInt16 CPrep_ScanMacroExpandedChar(void)
{
    char c;
    UInt8 *savedptr;
    Macro *e;
    UInt8 savedbyte;
    UInt8 *newptr;
    for (;;) {
        c = CPrepTokenizer_ScanChar();
        switch (c) {
            case 0:
                if (macro_expansion_depth != 0) {
                    macro_expansion_depth--;
                    if (macro_expansion_depth == 0 && data_0057fcee != 0)
                        freeaheap();
                    currentTextPosition = (UInt8 *)macro_stack[macro_expansion_depth].pos;
                    macro_text_start = macro_stack[macro_expansion_depth].macname;
                    if (macro_stack[macro_expansion_depth].macro != NULL)
                        macro_stack[macro_expansion_depth].macro->isExpanding = 0;
                    macrocheck = macro_stack[macro_expansion_depth].macrocheck;
                    data_00588523 = 1;
                    break;
                }
            case 13:
                return 0;
            default:
                if (macrocheck != 0 && ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_')) {
                    currentTextPosition = CPrepTokenizer_ScanIdentifier(savedptr = currentTextPosition);
                    e = lookup_expandable_macro();
                    if (e != NULL) {
                        data_0057fcee = macrocheck = 0;
                        savedbyte = data_00588523;
                        newptr = expand_macro(e);
                        macrocheck = 1;
                        if (macro_expansion_depth >= 0x80) {
                            data_0057f9dc = 1;
                            CError_FatalError(ERR_MACROS_TOO_COMPLEX);
                        } else {
                            macro_stack[macro_expansion_depth].pos = (char *)currentTextPosition;
                            macro_stack[macro_expansion_depth].macname = macro_text_start;
                            macro_stack[macro_expansion_depth].macro = NULL;
                            macro_stack[macro_expansion_depth].macrocheck = 1;
                            macro_expansion_depth++;
                        }
                        macro_text_start = (char *)(currentTextPosition = token_start = newptr);
                        data_0057fcee = 1;
                        macrocheck = 0;
                        data_00588523 = savedbyte;
                        break;
                    }
                    currentTextPosition = savedptr;
                }
                return 1;
        }
    }
}

#pragma sym reset

void define_macro(void)
{
    Macro *definition;
    Macro *previous;
    Macro *cursor;
    HashNameNode *name;
    HashNameNode **previousArgs;
    UInt8 *start;
    UInt8 *savedPosition;
    int rangeEnd;
    SInt16 token;
    SInt16 ch;
    SInt16 argumentCount;
    SInt16 i;
    Boolean warned;
    Boolean variadic;
    Boolean paste;
    Boolean lastArgument;
    HashNameNode *arguments[64];

    data_00588470 = macrocheck = 0;
    token = CPrepTokenizer_GetToken();
    if (data_00588470) {
        remap_and_report_error(0x70);
        CPrepTokenizer_SkipToEndOfLine();
    }
    if (token != -3) {
        remap_and_report_error(0x6b);
        CPrepTokenizer_SkipToEndOfLine();
        return;
    }

    previous = find_macro();
    name = data_00587fa0;
    warned = 0;
    variadic = 0;

    if (CPrepTokenizer_PeekChar() == '(') {
        argumentCount = 1;
        currentTextPosition = (UInt8 *)lookahead_position;
        previousArgs = previous ? previous->args : NULL;
        do {
            token = CPrepTokenizer_GetToken();
            if (token != -3)
                break;
            if (data_00588470) {
                remap_and_report_error(0x70);
                return;
            }
            if (!strcmp(data_00587fa0->name, "__VA_ARGS__")) {
                CPrep_ErrorName(0x16d, data_00587fa0->name);
                return;
            }
            for (i = 1; i < argumentCount; i++) {
                if (!strcmp(data_00587fa0->name, arguments[i - 1]->name)) {
                    CPrep_ErrorName(0x16d, data_00587fa0->name);
                    return;
                }
            }
            arguments[argumentCount - 1] = data_00587fa0;
            if (previous) {
                if ((previous->nargs & 0x7fff) < argumentCount)
                    CPrep_MacroRedefError(name->name, &warned);
                if (previousArgs[argumentCount - 1] != data_00587fa0 && !copts.cpp_extensions)
                    CPrep_MacroRedefError(name->name, &warned);
            }
            argumentCount++;
            token = CPrepTokenizer_ScanToken();
            if (data_00588470) {
                remap_and_report_error(0x70);
                return;
            }
        } while (token == ',');

        if (data_00588470) {
            remap_and_report_error(0x70);
            return;
        }
        if (token == 0x171) {
            variadic = 1;
            arguments[argumentCount - 1] = GetHashNameNodeExport("__VA_ARGS__");
            argumentCount++;
            token = CPrepTokenizer_ScanToken();
            if (data_00588470) {
                remap_and_report_error(0x70);
                return;
            }
        }
        if (token != ')') {
            remap_and_report_error(0x6d);
            CPrepTokenizer_SkipToEndOfLine();
            return;
        }
        definition = galloc(sizeof(Macro) + (argumentCount - 2) * sizeof(HashNameNode *));
    } else {
        definition = galloc(sizeof(Macro) - sizeof(HashNameNode *));
        argumentCount = 0;
    }

    if (previous && (previous->nargs & 0x7fff) != argumentCount)
        CPrep_MacroRedefError(name->name, &warned);

    definition->name = name;
    definition->nargs = variadic ? (argumentCount | 0x8000) : argumentCount;
    definition->flag = 0;
    definition->isExpanding = 0;
    for (i = 1; i < argumentCount; i++)
        definition->args[i - 1] = arguments[i - 1];

    macro_text.size = 0;
    if (CPrep_ScanMacroExpandedChar()) {
        for (;;) {
            paste = 0;
        pasted:
            lastArgument = 0;
            start = currentTextPosition;
            data_00588523 = 0;
            switch (ch = CPrepTokenizer_NextChar()) {
                case 0:
                    remap_and_report_error(0x66);
                    break;
                case '"':
                case '\'':
                    SKIP_TO_DELIMITER(ch);
                    AppendGListData(&macro_text, start, currentTextPosition - start);
                    break;
                case '#':
                    savedPosition = currentTextPosition;
                    if (CPrepTokenizer_NextChar() == '#')
                        remap_and_report_error(0x75);
                    currentTextPosition = savedPosition;
                    if (CPrep_ScanMacroExpandedChar()) {
                        ch = CPrepTokenizer_NextChar();
                        if ((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || ch == '_') {
                            currentTextPosition = CPrepTokenizer_ScanIdentifier(currentTextPosition - 1);
                            for (i = 1; i < argumentCount; i++) {
                                if (data_00587fa0 == definition->args[i - 1])
                                    break;
                            }
                            if (i < argumentCount) {
                                AppendGListByte(&macro_text, 3);
                                AppendGListByte(&macro_text, i);
                                break;
                            }
                        }
                    }
                    if (copts.ANSIstrict)
                        remap_and_report_error(0x75);
                    AppendGListByte(&macro_text, '#');
                    currentTextPosition = savedPosition;
                    break;
                default:
                    if ((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || ch == '_') {
                        currentTextPosition = CPrepTokenizer_ScanIdentifier(currentTextPosition - 1);
                        for (i = 1; i < argumentCount; i++) {
                            if (data_00587fa0 == definition->args[i - 1])
                                break;
                        }
                        if (i < argumentCount) {
                            AppendGListByte(&macro_text, paste ? (char)2 : (char)1);
                            AppendGListByte(&macro_text, i);
                            lastArgument = 1;
                        } else {
                            AppendGListName(&macro_text, data_00587fa0->name);
                        }
                    } else {
                        AppendGListByte(&macro_text, ch);
                    }
                    break;
            }

            if (!CPrep_ScanMacroExpandedChar())
                break;
            savedPosition = currentTextPosition;
            if (CPrepTokenizer_NextChar() == '#' && CPrepTokenizer_NextChar() == '#') {
                if (!CPrep_ScanMacroExpandedChar())
                    remap_and_report_error(0x75);
                if (lastArgument)
                    (*macro_text.data)[macro_text.size - 2] = 2;
                paste = 1;
                goto pasted;
            }
            currentTextPosition = savedPosition;
            if (data_00588523)
                AppendGListByte(&macro_text, ' ');
        }
    }

    macrocheck = 1;
    if (macro_text.size > 0) {
        SInt32 length;
        AppendGListByte(&macro_text, 0);
        length = macro_text.size;
        if (length > 0x20000) {
            remap_and_report_error(0x6f);
            return;
        }
        if (previous && (!previous->text || memcmp(*macro_text.data, previous->text, length)))
            CPrep_MacroRedefError(name->name, &warned);
        definition->text = galloc(macro_text.size);
        memcpy(definition->text, *macro_text.data, macro_text.size);
    } else {
        definition->text = NULL;
        if (previous && previous->text)
            CPrep_MacroRedefError(name->name, &warned);
    }

    if (!previous || warned) {
        definition->next = macro_buckets[definition->name->hashval];
        macro_buckets[definition->name->hashval] = definition;
        if (((struct CPrepCU *)cprep_cu)->browseOptions.browseMacros && currentPFile->recordbrowseinfo) {
            rangeEnd = (char *)currentTextPosition - data_00587fb0 + 1;
            write_identifier_range_record(definition, currentPFile, data_0057fd0c, rangeEnd);
        }
        if (warned) {
            cursor = macro_buckets[definition->name->hashval];
            for (;;) {
                if (cursor->next == previous) {
                    cursor->next = cursor->next->next;
                    break;
                }
                CError_ASSERT(2854, cursor = cursor->next);
            }
        }
    }
}

#pragma sym off

void undefine_macro(void)
{
    short token;
    Macro *entry;
    Macro **link;
    HashNameNode *key;

    data_00588470 = 0;
    token = CPrepTokenizer_GetToken();
    if (data_00588470 != 0) {
        CPrep_Error(ERR_UNEXPECTED_END_LINE);
        CPrepTokenizer_SkipToEndOfLine();
        return;
    }
    if (token != -3) {
        CPrep_Error(ERR_IDENTIFIER_EXPECTED);
        CPrepTokenizer_SkipToEndOfLine();
        return;
    }
    key = data_00587fa0;
    for (link = macro_bucket_link(key), entry = *link; entry; link = &entry->next, entry = *link) {
        if (entry->name == key) {
            *link = entry->next;
            macrocheck = 1;
            return;
        }
    }
    if (CPrep_ScanMacroExpandedChar()) {
        CPrep_Error(ERR_END_LINE_EXPECTED);
        CPrepTokenizer_SkipToEndOfLine();
    }
}

#if VERSION >= VERSION_GC_1_3
static Boolean CPrep_CheckTarget(void)
{
    Boolean result;

    if (!CPrep_ScanMacroExpandedChar()) {
        CError_ReportError(ERR_UNEXPECTED_END_LINE);
        return 0;
    }
    if (CPrepTokenizer_ScanToken() != '(') {
        CError_ReportError(ERR_LPAREN_EXPECTED);
        return 0;
    }
    if (!CPrep_ScanMacroExpandedChar()) {
        CError_ReportError(ERR_UNEXPECTED_END_LINE);
        return 0;
    }
    if (CPrepTokenizer_ScanToken() != TK_STRING) {
        CError_ReportError(ERR_UNEXPECTED_TOKEN);
        return 0;
    }

    result = strcmp(compiler_plugin_cu.targetName, string_token_data) == 0;

    if (!CPrep_ScanMacroExpandedChar()) {
        CError_ReportError(ERR_UNEXPECTED_END_LINE);
        return 0;
    }
    if (CPrepTokenizer_ScanToken() != ')') {
        CError_ReportError(ERR_RPAREN_EXPECTED);
        return 0;
    }
    return result;
}

static char *CPrep_ExpandEnvVar(char *buffer)
{
    char *value;
    char c;
    int count;

    count = 0;
    if (!CPrep_ScanMacroExpandedChar()) {
        CError_ReportError(ERR_UNEXPECTED_END_LINE);
        return NULL;
    }
    if (CPrepTokenizer_ScanToken() != '(') {
        CError_ReportError(ERR_LPAREN_EXPECTED);
        return NULL;
    }
    if (!CPrep_ScanMacroExpandedChar()) {
        CError_ReportError(ERR_UNEXPECTED_END_LINE);
        return NULL;
    }
    if (CPrepTokenizer_GetToken() != TK_IDENTIFIER) {
        CError_ReportError(ERR_IDENTIFIER_EXPECTED);
        return NULL;
    }

    value = getenv(data_00587fa0->name);
    *buffer++ = '"';
    if (value) {
        while (count < 512 && (c = *value) != 0) {
            count++;
            *buffer++ = *value++;
            if (c == '\\') {
                *buffer++ = '\\';
                count++;
            }
        }
    }
    *buffer++ = '"';
    *buffer = 0;

    if (!CPrep_ScanMacroExpandedChar()) {
        CError_ReportError(ERR_UNEXPECTED_END_LINE);
        return NULL;
    }
    if (CPrepTokenizer_ScanToken() != ')') {
        CError_ReportError(ERR_RPAREN_EXPECTED);
        return NULL;
    }
    return buffer;
}
#endif

Boolean evaluate_pragma_option(void)
{
    OptionEntry *option;
    SInt32 offset;
    Boolean result;

    if (CPrep_ScanMacroExpandedChar() == 0) {
        CError_ReportError(ERR_UNEXPECTED_END_LINE);
        return 0;
    }
    if (CPrepTokenizer_ScanToken() != 0x28) {
        CError_ReportError(ERR_LPAREN_EXPECTED);
        return 0;
    }
    if (CPrep_ScanMacroExpandedChar() == 0) {
        CError_ReportError(ERR_UNEXPECTED_END_LINE);
        return 0;
    }
    if (CPrepTokenizer_GetToken() != -3) {
        CError_ReportError(ERR_IDENTIFIER_EXPECTED);
        return 0;
    }

    if (memcmp(data_00587fa0->name, "scheduling", 11) == 0) {
        result = copts.instructionSchedulingMode != 0;
    } else if (memcmp(data_00587fa0->name, "floatingpoint", 14) == 0) {
        result = copts.debugEnabled;
    } else if (memcmp(data_00587fa0->name, "sfp_emulation", 14) == 0) {
        result = copts.operandsDebug;
    } else if (memcmp(data_00587fa0->name, "precompile", 11) == 0) {
        result = cprep_cu[0xe0] == 1;
    } else if (memcmp(data_00587fa0->name, "preprocess", 11) == 0) {
        result = cprep_cu[0xe2];
    } else {
        for (option = pragma_options; option->name != NULL; option++) {
            if (strcmp(data_00587fa0->name, option->name) == 0) {
                offset = option->flags & OPT_OFFSET_MASK;
                result = ((UInt8 *)&copts)[offset];
                if (offset == OPT_OFFSET(booltruefalse) && copts.cplusplus == 0)
                    result = 0;
                goto option_found;
            }
        }
        result = 0;
    option_found:;
    }

    if (CPrep_ScanMacroExpandedChar() == 0) {
        CError_ReportError(ERR_UNEXPECTED_END_LINE);
        return 0;
    }
    if (CPrepTokenizer_ScanToken() != 0x29) {
        CError_ReportError(ERR_RPAREN_EXPECTED);
        return 0;
    }
    return result;
}

UInt8 *find_identifier_end_after_optional_paren(UInt8 *text)
{
    char space, parenSpace;

    while ((space = *text) == ' ' || (9 <= space && space <= 12)) {
        ++text;
    }
    if (space == '(') {
        do {
            ++text;
        } while ((parenSpace = *text) == ' ' || (9 <= parenSpace && parenSpace <= 12));
    }
    if (((space = *text) >= 'a' && space <= 'z') || (space >= 'A' && space <= 'Z') || space == '_') {
        return CPrepTokenizer_ScanIdentifier(text);
    }
    return NULL;
}

char *expand_macros_in_text(Macro *state, char *text)
{
    short character;
    short initialDepth;
    UInt8 *token;
    UInt8 *quotedText;
    UInt8 *remainingText;
    Macro *expansion;
    SInt32 length;
    UInt8 *next;
    char *savedText;
    int split;
    SInt32 size;

    if (macro_expansion_depth >= 0x80) {
        data_0057f9dc = 1;
        CError_FatalError(ERR_MACROS_TOO_COMPLEX);
    } else {
        CPrep_PushState(state);
    }
    macro_text_start = (char *)(token_start = (UInt8 *)text);
    initialDepth = macro_expansion_depth;
    currentTextPosition = (UInt8 *)text;
    macro_text.size = 0;

    goto checkDepth;
    for (;;) {
        switch ((char)*currentTextPosition) {
            case 0:
                break;

            case 4:
                AppendGListByte(&macro_text, 4);
                currentTextPosition++;
                currentTextPosition = CPrepTokenizer_ScanIdentifier((token = currentTextPosition));
                if (data_0057f9de != 0) {
                    if (memcmp(data_00587fa0->name, "defined", 8) == 0) {
                        next = find_identifier_end_after_optional_paren(currentTextPosition);
                        if (next != NULL)
                            currentTextPosition = next;
                    }
                }
                AppendGListData(&macro_text, token, currentTextPosition - token);
                continue;

            case '"':
            case '\'':
                quotedText = currentTextPosition++;
                SKIP_TO_CHAR((char)*quotedText);
                AppendGListData(&macro_text, quotedText, currentTextPosition - quotedText);
                continue;

            case 'A':
            case 'B':
            case 'C':
            case 'D':
            case 'E':
            case 'F':
            case 'G':
            case 'H':
            case 'I':
            case 'J':
            case 'K':
            case 'L':
            case 'M':
            case 'N':
            case 'O':
            case 'P':
            case 'Q':
            case 'R':
            case 'S':
            case 'T':
            case 'U':
            case 'V':
            case 'W':
            case 'X':
            case 'Y':
            case 'Z':
            case '_':
            case 'a':
            case 'b':
            case 'c':
            case 'd':
            case 'e':
            case 'f':
            case 'g':
            case 'h':
            case 'i':
            case 'j':
            case 'k':
            case 'l':
            case 'm':
            case 'n':
            case 'o':
            case 'p':
            case 'q':
            case 'r':
            case 's':
            case 't':
            case 'u':
            case 'v':
            case 'w':
            case 'x':
            case 'y':
            case 'z':
                currentTextPosition = CPrepTokenizer_ScanIdentifier((token = currentTextPosition));
                data_0057f9d2 = 0;
                if (data_0057f9de != 0) {
                    if (memcmp(data_00587fa0->name, "defined", 8) == 0) {
                        next = find_identifier_end_after_optional_paren(currentTextPosition);
                        if (next != NULL) {
                            currentTextPosition = next;
                            AppendGListData(&macro_text, token, next - token);
                            continue;
                        }
                    }
                }
                if (state != NULL)
                    expansion = find_expandable_macro(currentTextPosition);
                else
                    expansion = find_macro_for_expansion(currentTextPosition);
                if (expansion != NULL) {
                    AppendGListByte(&macro_text, 5);
                    length = macro_text.size;
                    if (length > 0x20000) {
                        token_start = currentTextPosition;
                        CPrep_Fatal();
                        return "";
                    }
                    savedText = aalloc(length);
                    memcpy(savedText, *macro_text.data, length);
                    token = expand_macro(expansion);
                    if (macro_expansion_depth == initialDepth) {
                        split = (int)strlen((char *)token) - 1;
                        for (; split > 0; split--) {
                            switch ((char)token[split]) {
                                case ' ':
                                case '"':
                                case '\'':
                                case ';':
                                    break;
                                default:
                                    continue;
                            }
                            break;
                        }
                        if (split > 0) {
                            macro_text.size = 0;
                            AppendGListName(&macro_text, (char *)&token[split + 1]);
                            AppendGListID(&macro_text, (char *)currentTextPosition);
                            currentTextPosition = aalloc(macro_text.size);
                            memcpy(currentTextPosition, *macro_text.data, macro_text.size);
                            macro_text.size = 0;
                            AppendGListData(&macro_text, savedText, length);
                            AppendGListData(&macro_text, token, split + 1);
                        } else {
                            macro_text.size = 0;
                            AppendGListName(&macro_text, (char *)token);
                            AppendGListID(&macro_text, (char *)currentTextPosition);
                            remainingText = aalloc(macro_text.size);
                            memcpy(remainingText, *macro_text.data, macro_text.size);
                            macro_text.size = 0;
                            currentTextPosition = remainingText;
                            AppendGListData(&macro_text, savedText, length);
                        }
                        goto checkDepth;
                    } else {
                        macro_text.size = 0;
                        AppendGListData(&macro_text, savedText, length);
                        AppendGListID(&macro_text, (char *)token);
                        if (macro_expansion_depth < initialDepth)
                            goto allocateResult;
                        macro_text.size--;
                        continue;
                    }
                } else {
                    if (data_0057f9d2 != 0)
                        AppendGListByte(&macro_text, 4);
                    AppendGListData(&macro_text, token, currentTextPosition - token);
                }
                continue;

            case '0':
            case '1':
            case '2':
            case '3':
            case '4':
            case '5':
            case '6':
            case '7':
            case '8':
            case '9':
                AppendGListByte(&macro_text, *currentTextPosition++);
                for (;;) {
                    character = (char)*currentTextPosition;
                    if ((character >= 'a' && character <= 'z') || (character >= 'A' && character <= 'Z') ||
                        character == '_' || (character >= '0' && character <= '9')) {
                        AppendGListByte(&macro_text, character);
                        currentTextPosition++;
                    } else {
                        break;
                    }
                }
                continue;

            default:
                AppendGListByte(&macro_text, *currentTextPosition++);
                continue;
        }
        if (macro_expansion_depth >= initialDepth)
            CPrep_PopMacro();
    checkDepth:
        if (macro_expansion_depth >= initialDepth)
            continue;
        break;
    }

    AppendGListByte(&macro_text, 0);
allocateResult:
    size = macro_text.size;
    if (size > 0x20000) {
        CPrep_Fatal();
        return "";
    }
    savedText = aalloc(size);
    memcpy(savedText, *macro_text.data, size);
    return savedText;
}

static void CPrep_PushState(void *obj)
{
    macro_stack[macro_expansion_depth].pos = (char *)currentTextPosition;
    macro_stack[macro_expansion_depth].macname = macro_text_start;
    macro_stack[macro_expansion_depth].macro = obj;
    if (obj != (void *)0)
        *((char *)obj + 0xf) = 1;
    macro_stack[macro_expansion_depth].macrocheck = macrocheck;
    macro_expansion_depth++;
}

static void CPrep_Fatal(void)
{
    UInt8 save = data_005884fd;
    data_005884fd = 0;
    data_0057f9dc = 1;
    CError_ReportError(ERR_MACROS_TOO_COMPLEX);
    data_005884fd = save;
}

char *CPrep_GetFileName(char *buffer, Boolean useMainFile, Boolean quote)
{
    UInt8 name[256];
    int len;
    char *p;
    int i;

    COS_FileGetFSSpecInfo(&data_0057f94a[useMainFile ? 0 : current_file_index]->textfile, NULL, NULL, name);
    len = name[0];
    if (buffer == NULL)
        buffer = galloc(len + 3);
    p = buffer;
    if (quote)
        *p++ = '"';
    i = 0;
    while (i < len)
        *p++ = name[++i];
    if (quote)
        *p++ = '"';
    *p = 0;
    return buffer;
}

#if VERSION >= VERSION_GC_2_7
static void CPrep_GetQuotedFileName(char *buffer)
{
    UInt8 name[256];
    UInt8 *src;
    int length;
    int count;

    if (copts.fullpath_file) {
        COS_FileGetPathName(name, &data_0057f94a[current_file_index]->textfile, NULL);
    } else {
        COS_FileGetFSSpecInfo(&data_0057f94a[current_file_index]->textfile, NULL, NULL, name);
        src = name;
        for (length = *src; length > 0; length--) {
            src[0] = src[1];
            src++;
        }
        *src = 0;
    }

    src = name;
    *buffer++ = '"';
    count = 1;
    while (*src && count < 250) {
        if (*src == '\\' || *src == '"') {
            *buffer++ = '\\';
            count++;
        }
        *buffer++ = *src++;
        count++;
    }
    *buffer++ = '"';
    *buffer = 0;
}
#endif

#pragma sym reset

#if VERSION >= VERSION_GC_1_3
char *expand_builtin_macro(Macro *macro)
{
    char buf[512];
    char smallbuf[32];
    char *strptr;
    struct tm *tm;

    if (macro == &data_0054fe5c) {
        return evaluate_pragma_option() ? "1" : "0";
    } else if (macro == &ide_target_macro) {
        return CPrep_CheckTarget() ? "1" : "0";
    } else if (macro == &data_0054fd08) {
        sprintf(buf, "%ld", data_00587ef0);
    do_string:
        strptr = aalloc(strlen(buf) + 1);
        strcpy(strptr, buf);
        return strptr;
    } else if (macro == &data_0054fd1c) {
#if VERSION >= VERSION_GC_2_7
        CPrep_GetQuotedFileName(buf);
#else
        CPrep_GetFileName(buf, 0, 1);
#endif
        goto do_string;
    } else if (macro == &data_0054fd30) {
        tm = localtime(&data_0057f9d4);
        strftime(buf, 64, "\"%b ", tm);
        strftime(smallbuf, 32, "%d", tm);
        if (smallbuf[0] == '0')
            smallbuf[0] = ' ';
        strcat(buf, smallbuf);
        strftime(smallbuf, 32, " %Y\"", tm);
        strcat(buf, smallbuf);
        goto do_string;
    } else if (macro == &data_0054fd44) {
        strftime(buf, 64, "\"%H:%M:%S\"", localtime(&data_0057f9d4));
        goto do_string;
    } else if (macro == &data_0054fd58) {
        return "1";
    } else if (macro == &data_0054fd6c || macro == &data_0054fdf8) {
        return MWERKS_VERSION_STRING;
    } else if (macro == &cplusplus_predefined_macro) {
        return "199711L";
    } else if (macro == &data_0054fe84) {
        return copts.direct_to_som ? "1" : "0";
    } else if (macro == &data_0054feac) {
        return copts.ecplusplus ? "1" : "0";
    } else if (macro == &stdc_version_macro) {
        return copts.c9x ? "199901L" : "199409L";
    } else if (macro == &stdc_hosted_macro) {
        return "0";
    } else if (macro == &env_var_macro) {
        CPrep_ExpandEnvVar(buf);
        goto do_string;
    } else {
        return CodeGen_ExpandSpecialMacro(macro);
    }
}
#else
char *expand_builtin_macro(Macro *macro)
{
    char buffer[256];
    char datePart[32];
    char *text;
    short enabled;
    Boolean result;

    switch (macro->flag) {
        case 1:
            sprintf(buffer, "%ld", data_00587ef0);
        copy_ret:
            {
                unsigned long textLength;
                textLength = strlen(buffer);
                text = aalloc(textLength + 1);
                strcpy(text, buffer);
                return text;
            }

        case 2:
            CPrep_GetFileName(buffer, 0, 1);
            goto copy_ret;

        case 3: {
            struct tm *time = localtime(&data_0057f9d4);
            strftime(buffer, 64, "\"%b ", time);
            strftime(datePart, sizeof(datePart), "%d", time);
            if (datePart[0] == '0')
                datePart[0] = ' ';
            strcat(buffer, datePart);
            strftime(datePart, sizeof(datePart), " %Y\"", time);
            strcat(buffer, datePart);
        }
            goto copy_ret;

        case 4:
            strftime(buffer, 64, "\"%H:%M:%S\"", localtime(&data_0057f9d4));
            goto copy_ret;

        case 6:
        case 0xd:
            return MWERKS_VERSION_STRING;

        case 5:
        case 0xe:
        case 0xf:
        case 0x12:
        case 0x15:
            return "1";

        case 7:
        case 8:
        case 9:
            return "0";

        case 0xb:
        case 0xc:
            return "1";

        case 0x13:
            return "1";

        case 0x21:
            return "10205";

        case 0x20:
            return "100000000";

        case 0xa:
            return "199711L";

        case 0x10:
            enabled = copts.profile;
        bool_ret:
            if (enabled)
                return "1";
            return "0";

        case 0x11:
            result = evaluate_pragma_option();
            enabled = result;
            goto bool_ret;

        case 0x14:
            enabled = copts.direct_to_som;
            goto bool_ret;

        case 0x22:
            enabled = copts.ecplusplus;
            goto bool_ret;

        default:
            CError_FATAL(3495);
            return "";
    }
}
#endif

#pragma sym off

UInt8 *expand_macro(Macro *macro)
{
    char *text;
    Boolean variadicArgument;
    SInt16 argument;
    char **arguments;
    char **expandedArguments;
    SInt32 argumentCount;
    UInt8 *savedInput;
    SInt32 parameterCount;
    Boolean variadic;
    UInt16 nargs;
    SInt16 argumentIndex;
    char *result;
    char *argumentText;
    SInt16 character;
    SInt32 length;
    UInt8 *tokenStart;
    SInt16 token;
    SInt16 depth;
    SInt16 firstToken;

    if (macro->flag)
        return (UInt8 *)expand_builtin_macro(macro);

    nargs = macro->nargs & 0x7fff;
    variadic = (macro->nargs & 0x8000) != 0;
    if (nargs != 0) {
        skip_line_breaks_and_expand_macros();
        CError_ASSERT(3520, CPrepTokenizer_NextChar() == '(');

        if (nargs > 1) {
            variadicArgument = variadic && nargs == 2;
            parameterCount = (argumentCount = nargs) - 1;
            length = parameterCount * sizeof(char *);
            arguments = aalloc(length);
            expandedArguments = aalloc(length);
            argument = 1;
            for (; argument < argumentCount;) {
                firstToken = 1;
                depth = 0;
                macro_text.size = 0;
                for (;;) {
                    data_00588523 = 0;
                    for (;;) {
                        token = CPrepTokenizer_NextChar();
                        switch (token) {
                            case 13:
                                if (macro_expansion_depth == 0) {
                                    if (data_0058850f != 0)
                                        fn_004d6ed0();
                                    data_00587ef0++;
                                    line_count++;
                                    if (current_file_index <= 0)
                                        text_offset = currentTextPosition - (UInt8 *)data_0057f94a[0]->textbuffer;
                                }
                                data_00588523 = 1;
                                continue;
                            case 9:
                            case 10:
                            case 11:
                            case 12:
                            case 32:
                                data_00588523 = 1;
                                continue;
                            case 0:
                                if (macro_expansion_depth != 0) {
                                    CPrep_PopState();
                                    data_00588523 = 1;
                                    continue;
                                }
                                CPrep_Error(0x66);
                                goto argumentFinished;
                            case 0x22:
                            case 0x27:
                                tokenStart = currentTextPosition - 1;
                                SKIP_TO_CHAR(token);
                                AppendGListData(&macro_text, tokenStart, currentTextPosition - tokenStart);
                                goto tokenFinished;
                            case ')':
                                depth--;
                                if (depth < 0) {
                                    argument++;
                                    if (argument < argumentCount) {
                                        token_start = currentTextPosition;
                                        CPrep_Error(0x74);
                                        return (UInt8 *)"";
                                    }
                                    goto argumentFinished;
                                }
                                break;
                            case ',':
                                if (depth <= 0 && !variadicArgument) {
                                    argument++;
                                    if (variadic && argument == parameterCount) {
                                        variadicArgument = 1;
                                    } else if (argument >= argumentCount) {
                                        token_start = currentTextPosition;
                                        CPrep_Error(0x73);
                                        return (UInt8 *)"";
                                    }
                                    goto argumentFinished;
                                }
                                break;
                            case '(':
                                depth++;
                            default:
                                break;
                        }
                        if (data_00588523 != 0 && !firstToken)
                            AppendGListByte(&macro_text, 0x20);
                        AppendGListByte(&macro_text, token);
                        firstToken = 0;
                    tokenFinished:
                        break;
                    }
                }
            argumentFinished:
                expandedArguments[argument - 2] = arguments[argument - 2] = NULL;
                if (macro_text.size > 0) {
                    AppendGListByte(&macro_text, 0);
                    length = macro_text.size;
                    if (length <= 0x20000) {
                        arguments[argument - 2] = aalloc(length);
                        memcpy(arguments[argument - 2], *macro_text.data, length);
                    } else {
                        CPrep_Error(0x6f);
                    }
                }
            }
        } else {
            skip_line_breaks_and_expand_macros();
            if (CPrepTokenizer_NextChar() != ')') {
                token_start = currentTextPosition;
                CPrep_Error(0x73);
            }
        }
    }

    if ((text = macro->text) == NULL)
        return (UInt8 *)"";
    if (nargs <= 1 && !variadic)
        return (UInt8 *)expand_macros_in_text(macro, text);

    macro_text.size = 0;
    savedInput = currentTextPosition;
    while ((token = *text++) != 0) {
        switch (token) {
            case 0x22:
            case 0x27: {
                currentTextPosition = (UInt8 *)text;
                text--;
                result = text;
                SKIP_TO_CHAR(token);
                text = (char *)currentTextPosition;
                currentTextPosition = savedInput;
                AppendGListData(&macro_text, result, text - result);
                continue;
            }
            case 2:
                if ((argumentText = arguments[*text++ - 1]) != NULL) {
                    for (;;) {
                        switch (*argumentText) {
                            case 0:
                                break;
                            case 4:
                            case 5:
                                argumentText++;
                                continue;
                            default:
                                AppendGListByte(&macro_text, *argumentText++);
                                continue;
                        }
                        break;
                    }
                }
                continue;
            case 3:
                AppendGListByte(&macro_text, 0x22);
                if ((argumentText = arguments[*text++ - 1]) != NULL) {
                    while ((character = *argumentText++) != 0) {
                        switch (character) {
                            case 0x22:
                                AppendGListByte(&macro_text, 0x5c);
                            case 0x27:
                                AppendGListByte(&macro_text, character);
                                while (*argumentText != 0 && *argumentText != character) {
                                    if (*argumentText == 0x22 || *argumentText == 0x5c)
                                        AppendGListByte(&macro_text, 0x5c);
                                    AppendGListByte(&macro_text, *argumentText++);
                                }
                                if (*argumentText == 0x22)
                                    AppendGListByte(&macro_text, 0x5c);
                                if (*argumentText != 0)
                                    AppendGListByte(&macro_text, *argumentText++);
                                break;
                            case 4:
                            case 5:
                                break;
                            default:
                                AppendGListByte(&macro_text, character);
                                break;
                        }
                    }
                }
                AppendGListByte(&macro_text, 0x22);
                continue;
            case 1: {
                char *savedText;
                SInt32 savedLength;
                if ((argumentText = expandedArguments[argumentIndex = *text++ - 1]) == NULL) {
                    if (arguments[argumentIndex] == NULL)
                        continue;
                    savedLength = macro_text.size;
                    savedText = aalloc(savedLength);
                    memcpy(savedText, *macro_text.data, savedLength);
                    expandedArguments[argumentIndex] = expand_macros_in_text(NULL, arguments[argumentIndex]);
                    argumentText = expandedArguments[argumentIndex];
                    macro_text.size = 0;
                    AppendGListData(&macro_text, savedText, savedLength);
                }
                while (*argumentText != 0)
                    AppendGListByte(&macro_text, *argumentText++);
                if (argumentText[-1] == 0x3e && *text == 0x3e)
                    AppendGListByte(&macro_text, 0x20);
                continue;
            }
            default:
                AppendGListByte(&macro_text, token);
        }
    }
    AppendGListByte(&macro_text, 0);
    length = macro_text.size;
    if (length > 0x20000) {
        CPrep_Error(0x6f);
        return (UInt8 *)"";
    }
    result = aalloc(length);
    memcpy(result, *macro_text.data, macro_text.size);
    return (UInt8 *)expand_macros_in_text(macro, result);
}

static void CPrep_PopState(void)
{
    macro_expansion_depth--;
    if (macro_expansion_depth == 0 && data_0057fcee)
        freeaheap();
    currentTextPosition = (void *)macro_stack[macro_expansion_depth].pos;
    macro_text_start = macro_stack[macro_expansion_depth].macname;
    if (macro_stack[macro_expansion_depth].macro)
        macro_stack[macro_expansion_depth].macro->isExpanding = 0;
    macrocheck = macro_stack[macro_expansion_depth].macrocheck;
}

UInt8 CPrep_ExpandMacro(void)
{
    UInt8 *expandedText;
    Macro *macro;
    unsigned char savedExpansionState;

    macro = lookup_expandable_macro();
    if (macro != NULL) {
        data_0057fcee = macrocheck = 0;
        savedExpansionState = data_00588523;
        expandedText = expand_macro(macro);
        macrocheck = 1;
        if (128 <= macro_expansion_depth) {
            data_0057f9dc = 1;
            CError_FatalError(ERR_MACROS_TOO_COMPLEX);
        } else {
            macro_stack[macro_expansion_depth].pos = (char *)currentTextPosition;
            macro_stack[macro_expansion_depth].macname = macro_text_start;
            macro_stack[macro_expansion_depth].macro = NULL;
            macro_stack[macro_expansion_depth].macrocheck = 1;
            ++macro_expansion_depth;
        }
        macro_text_start = (char *)(currentTextPosition = token_start = expandedText);
        data_0057fcee = 1;
        macrocheck = 0;
        data_00588523 = savedExpansionState;
        return 1;
    }
    return 0;
}

SInt16 CPrep_ExpectEndLine(char suppressDiagnostic)
{
    Boolean savedFlag;

    if ((short)CPrep_ScanMacroExpandedChar() != 0) {
        return CPrepTokenizer_ScanToken();
    }
    if (suppressDiagnostic == '\0') {
        savedFlag = data_005884fd;
        data_005884fd = 0;
        data_0057f9dc = 1;
        CError_ReportError(ERR_END_LINE_EXPECTED);
        data_005884fd = savedFlag;
    }
    return 0;
}

void CPrep_SaveAndSetOption(SInt32 index, UInt8 value)
{
    IROOptNode *entry;
    IROOptNode *new_entry;

    entry = saved_options;
    do {
        if (!entry || (entry->flag && entry->code == index)) {
            new_entry = (IROOptNode *)galloc(sizeof(IROOptNode));
            new_entry->next = saved_options;
            saved_options = entry = new_entry;
            break;
        }
        if (!entry->flag)
            break;
        entry = entry->next;
    } while (1);

    entry->value = ((UInt8 *)&copts)[index];
    entry->code = index;
    entry->flag = 1;
    ((UInt8 *)&copts)[index] = value;
}

void CPrep_RestoreOption(int optionOffset)
{
    IROOptNode *entry;

    for (entry = saved_options; entry; entry = entry->next) {
        if (entry->flag && entry->code == optionOffset) {
            unsigned char *options = (unsigned char *)&copts;
            options[optionOffset] = entry->value;
            entry->flag = 0;
            return;
        }
    }
    {
        unsigned char *options = (unsigned char *)&copts;
        options[optionOffset] = *((const unsigned char *)data_0057fcea + optionOffset);
    }
}

void apply_pragma_object_flags(unsigned int flags)
{
    unsigned char saved;
    ObjectList *node;
    for (;;) {
        if (CPrep_ScanMacroExpandedChar() == 0)
            break;
        if (CPrepTokenizer_ScanToken() != -3)
            break;
        node = CScope_GetLocalObject(cscope_root, data_00587fa0);
        if (node == NULL) {
            break;
        } else {
            while (node != NULL) {
                if (node->object->otype == 5) {
                    switch (node->object->datatype) {
                        case DDATA:
                        case DFUNC:
                            node->object->flags |= flags;
                            break;
                        default:
                            saved = data_005884fd;
                            data_005884fd = 0;
                            data_0057f9dc = 1;
                            CError_Warning(ERR_ILLEGAL_PRAGMA);
                            data_005884fd = saved;
                            return;
                    }
                }
                node = node->next;
            }
        }
        if (CPrep_ScanMacroExpandedChar() == 0)
            return;
        if (CPrepTokenizer_ScanToken() != 0x2c)
            break;
        if (CPrep_ScanMacroExpandedChar() == 0)
            break;
    }
    if (copts.warn_illpragma != 0) {
        saved = data_005884fd;
        data_005884fd = 0;
        data_0057f9dc = 1;
        CError_Warning(ERR_ILLEGAL_PRAGMA);
        data_005884fd = saved;
    }
}

void parse_pragma_option(int directive)
{
    unsigned int option;
    int flags;
    char allowSpecial = (directive & OPT_FLAG_LIST) != 0;
    option = directive & OPT_OFFSET_MASK;

    if (CPrep_ScanMacroExpandedChar() != 0 && CPrepTokenizer_ScanToken() == -3) {
        if (memcmp(data_00587fa0->name, "on", 3) == 0) {
            CPrep_SaveAndSetOption(option, 1);
            return;
        }
        if (memcmp(data_00587fa0->name, "off", 4) == 0) {
            CPrep_SaveAndSetOption(option, 0);
            return;
        }
        if (memcmp(data_00587fa0->name, "reset", 6) == 0) {
            CPrep_0043bf00_inline1(option);
            return;
        }
        if (allowSpecial && memcmp(data_00587fa0->name, "list", 5) == 0) {
            struct PragmaSettings *settings = (struct PragmaSettings *)cprep_cu;
            if (settings->mode != 0) {
                CPrepTokenizer_SkipToEndOfLine();
                return;
            }
            macrocheck = 1;
            if (option == OPT_OFFSET(cfm_internal))
                flags = 16;
            else if (option == OPT_OFFSET(cfm_import))
                flags = 32;
            else if (option == OPT_OFFSET(cfm_export))
                flags = 64;
            else if (option == OPT_OFFSET(cfm_lib_export))
                flags = 96;
            else
                CError_FATAL(ASSERT_LINE(3833, 3611, 3677));
            apply_pragma_object_flags(flags);
            return;
        }
    }
    if (copts.warn_illpragma != 0)
        CPrep_Warning(ERR_ILLEGAL_PRAGMA);
}

#pragma sym reset

void fn_0043be10(void)
{
    NameSpace *scope;
    ObjectList *entry;
    Object *record;
    SInt16 token;
    unsigned char saved;

    if (((struct PragmaSettings *)cprep_cu)->mode != 0U) {
        CPrepTokenizer_SkipToEndOfLine();
        return;
    }
    if (cscope_currentfunc != NULL && CPrep_ScanMacroExpandedChar() != 0 && CPrepTokenizer_ScanToken() == 40 &&
        CPrep_ScanMacroExpandedChar() != 0) {
    next_name:
        if (CPrepTokenizer_ScanToken() == -3 && (scope = cscope_current) != NULL) {
            do {
                if (scope->is_global)
                    break;
                entry = CScope_GetLocalObject(scope, data_00587fa0);
                if (entry != NULL) {
                    if ((record = entry->object)->otype == 5U && record->datatype == 1U) {
                        record->flags |= 1U;
                        if (CPrep_ScanMacroExpandedChar() != 0) {
                            token = CPrepTokenizer_ScanToken();
                            if (token == 41)
                                return;
                            if (token == 44 && CPrep_ScanMacroExpandedChar() != 0)
                                goto next_name;
                        }
                        break;
                    }
                }
                scope = scope->parent;
            } while (scope != NULL);
        }
    }
    if (copts.warn_illpragma != 0U) {
        saved = data_005884fd;
        data_005884fd = 0U;
        data_0057f9dc = 1U;
        CError_Warning(186U);
        data_005884fd = saved;
    }
}

#pragma sym off

void parse_inline_limit(void)
{
    SInt32 limit;

    if (CPrep_ScanMacroExpandedChar() && CPrepTokenizer_ScanToken() == '(' && CPrep_ScanMacroExpandedChar()) {
        switch (CPrepTokenizer_ScanToken()) {
            case -3:
                if (memcmp(data_00587fa0->name, "smart", 6) != 0)
                    PREP_ERR(0xba);
                else
                    copts.inlineLimit = 0;
                break;
            case -1:
                limit = intconst_lo;
                if (limit >= 0 && limit <= 1024) {
                    if (limit == 0)
                        limit = -1;
                    copts.inlineLimit = limit;
                } else {
                    PREP_ERR(0xba);
                }
                break;
            default:
                PREP_ERR(0xba);
                CPrepTokenizer_SkipToEndOfLine();
                return;
        }
        if (CPrep_ScanMacroExpandedChar() == 0 || CPrepTokenizer_ScanToken() != ')')
            PREP_ERR(0x73);
        if (CPrep_ScanMacroExpandedChar()) {
            PREP_ERR(0x71);
            CPrepTokenizer_SkipToEndOfLine();
        }
        return;
    }
    if (copts.warn_illpragma)
        PREP_ERR(0xba);
}

void read_pragma_token(void)
{
    short length;
    short ch;
    char buffer[256];
    HashNameNode *token;

    if (CPrep_ScanMacroExpandedChar() != 0) {
        for (length = 0; length < 255; length++) {
            data_00588523 = 0;
            ch = CPrepTokenizer_ScanChar();
            if (data_00588523 != 0)
                break;
            if (ch <= ' ')
                break;
            buffer[length] = ch;
            currentTextPosition = (UInt8 *)lookahead_position;
        }
        buffer[length] = 0;
        if (length == 0 || length >= 255)
            CPrep_Warning(ERR_ILLEGAL_PRAGMA);
        token = GetHashNameNode(buffer);
        copts.fe4 = token;
        fn_0048b1e0(token);
        return;
    }
    if (copts.warn_illpragma != 0)
        CPrep_Warning(ERR_ILLEGAL_PRAGMA);
}

void parse_align_pragma(void)
{
    IROOptNode *option;

    if (CPrep_ScanMacroExpandedChar() && CPrepTokenizer_ScanToken() == -3 &&
        memcmp(data_00587fa0->name, "align", 6) == 0 && CPrep_ScanMacroExpandedChar() &&
        CPrepTokenizer_ScanToken() == 0x3d && CPrep_ScanMacroExpandedChar() && CPrepTokenizer_ScanToken() == -3) {
        if (memcmp(data_00587fa0->name, "reset", 6) == 0) {
            for (option = saved_options; option; option = option->next) {
                if (option->flag && option->code == OPT_OFFSET(structalignment)) {
                    copts.structalignment = option->value;
                    option->flag = 0;
                    goto done;
                }
            }
            copts.structalignment = data_0057fcea->structalignment;
        } else if (memcmp(data_00587fa0->name, "native", 7) == 0) {
            CPrep_SaveAndSetOption(OPT_OFFSET(structalignment), 2);
        } else if (memcmp(data_00587fa0->name, "mac68k", 7) == 0) {
            CPrep_SaveAndSetOption(OPT_OFFSET(structalignment), 0);
        } else if (memcmp(data_00587fa0->name, "mac68k4byte", 12) == 0) {
            CPrep_SaveAndSetOption(OPT_OFFSET(structalignment), 1);
        } else if (memcmp(data_00587fa0->name, "power", 6) == 0) {
            CPrep_SaveAndSetOption(OPT_OFFSET(structalignment), 2);
        } else if (memcmp(data_00587fa0->name, "packed", 7) == 0) {
            CPrep_SaveAndSetOption(OPT_OFFSET(structalignment), 8);
        } else {
            goto invalid;
        }
    } else {
    invalid:
        if (copts.warn_illpragma) {
            UInt8 savedSetting = data_005884fd;
            data_005884fd = 0;
            data_0057f9dc = 1;
            CError_Warning(ERR_ILLEGAL_PRAGMA);
            data_005884fd = savedSetting;
        }
        CPrepTokenizer_SkipToEndOfLine();
        return;
    }

done:
    if (CPrep_ScanMacroExpandedChar()) {
        UInt8 savedSetting = data_005884fd;
        data_005884fd = 0;
        data_0057f9dc = 1;
        CError_ReportError(ERR_END_LINE_EXPECTED);
        data_005884fd = savedSetting;
        CPrepTokenizer_SkipToEndOfLine();
    }
}

#pragma sym reset

void fn_0043b790(void)
{
    Object *obj;
    UInt8 saved;

    if (cprep_cu[0xe2] != 0) {
        CPrepTokenizer_SkipToEndOfLine();
        return;
    }
    data_00588470 = 0;
    tk = CPrepTokenizer_GetNextToken();
    obj = CParser_ParseObject();
    if (obj != NULL) {
        if (obj->sclass != TK_EOF && obj->sclass != TK_EXTERN) {
            saved = data_005884fd;
            data_005884fd = 0;
            data_0057f9dc = 1;
            CError_ReportError(ERR_ILLEGAL_STORAGE_CLASS);
            data_005884fd = saved;
        }
        obj->qual |= Q_WEAK;
    } else {
        saved = data_005884fd;
        data_005884fd = 0;
        data_0057f9dc = 1;
        CError_ReportError(ERR_ILLEGAL_PRAGMA);
        data_005884fd = saved;
    }
    if (data_00588470 != 0) {
        saved = data_005884fd;
        data_005884fd = 0;
        data_0057f9dc = 1;
        CError_ReportError(ERR_UNEXPECTED_END_LINE);
        data_005884fd = saved;
    }
    if (tk != ';') {
        saved = data_005884fd;
        data_005884fd = 0;
        data_0057f9dc = 1;
        CError_ReportError(ERR_SEMICOLON_EXPECTED);
        data_005884fd = saved;
    }
}

#pragma sym off

void parse_optimization_level_pragma(void)
{
    Boolean saved;
    short n;

    if ((SInt16)CPrep_ScanMacroExpandedChar() != 0) {
        n = CPrepTokenizer_ScanToken();
        if (n == -1) {
            SInt32 v = intconst_lo;
            if (v >= 0 && v <= 4) {
                CPrep_SaveAndSetOption(OPT_OFFSET(deleteDeadInstructions), v);
                IrOptimizer_SetDeleteDeadInstructionsFlags();
                CodeGen_SetIROptimizationEnabled();
                return;
            }
            saved = data_005884fd;
            data_005884fd = 0;
            data_0057f9dc = 1;
            CError_ReportError(ERR_NUMBER_OUT_RANGE);
            data_005884fd = saved;
            CPrepTokenizer_SkipToEndOfLine();
            return;
        }
        if (n == -3 && memcmp(data_00587fa0->name, "reset", 6) == 0) {
            CPrep_RestoreOptimizationLevel();
            IrOptimizer_SetDeleteDeadInstructionsFlags();
            CodeGen_SetIROptimizationEnabled();
            return;
        }
        saved = data_005884fd;
        data_005884fd = 0;
        data_0057f9dc = 1;
        CError_ReportError(ERR_ILLEGAL_TOKEN);
        data_005884fd = saved;
        CPrepTokenizer_SkipToEndOfLine();
        return;
    }
    if (copts.warn_illpragma != 0) {
        saved = data_005884fd;
        data_005884fd = 0;
        data_0057f9dc = 1;
        CError_Warning(ERR_ILLEGAL_PRAGMA);
        data_005884fd = saved;
    }
    CPrepTokenizer_SkipToEndOfLine();
}

void parse_unroll_pragma(void)
{
    Boolean saved;
    short token;

    if ((SInt16)CPrep_ScanMacroExpandedChar() != 0) {
        token = CPrepTokenizer_ScanToken();
        if (token == -1) {
            SInt32 value = intconst_lo;
            if (value >= 0 && value <= 0x7f) {
                CPrep_SaveAndSetOption(OPT_OFFSET(unrollOption), value);
                IrOptimizer_SetDeleteDeadInstructionsFlags();
                CodeGen_SetIROptimizationEnabled();
                return;
            }
            saved = data_005884fd;
            data_005884fd = 0;
            data_0057f9dc = 1;
            CError_ReportError(ERR_NUMBER_OUT_RANGE);
            data_005884fd = saved;
            CPrepTokenizer_SkipToEndOfLine();
            return;
        }
        if (token == -3 && memcmp(data_00587fa0->name, "reset", 6) == 0) {
            ApplyUnrollOption();
            IrOptimizer_SetDeleteDeadInstructionsFlags();
            CodeGen_SetIROptimizationEnabled();
            return;
        }
        saved = data_005884fd;
        data_005884fd = 0;
        data_0057f9dc = 1;
        CError_ReportError(ERR_ILLEGAL_TOKEN);
        data_005884fd = saved;
        CPrepTokenizer_SkipToEndOfLine();
        return;
    }
    if (copts.warn_illpragma != 0) {
        saved = data_005884fd;
        data_005884fd = 0;
        data_0057f9dc = 1;
        CError_Warning(ERR_ILLEGAL_PRAGMA);
        data_005884fd = saved;
    }
    CPrepTokenizer_SkipToEndOfLine();
}

void parse_prep_setting(void)
{
    SInt16 token;

    token = CPrep_ScanMacroExpandedChar();
    if (token != 0) {
        token = CPrepTokenizer_ScanToken();
        if (token == -1) {
            SInt32 value = intconst_lo;
            if (value >= 0 && value <= 0x7f) {
                CPrep_SaveAndSetOption(OPT_OFFSET(fd1), value);
                IrOptimizer_SetDeleteDeadInstructionsFlags();
                CodeGen_SetIROptimizationEnabled();
                return;
            }
            EMIT(CError_ReportError, 0x9a);
            CPrepTokenizer_SkipToEndOfLine();
            return;
        }
        if (token == -3) {
            if (memcmp(data_00587fa0->name, "reset", 6) == 0) {
                restorePrepSetting();
                IrOptimizer_SetDeleteDeadInstructionsFlags();
                CodeGen_SetIROptimizationEnabled();
                return;
            }
        }
        EMIT(CError_ReportError, 0x69);
        CPrepTokenizer_SkipToEndOfLine();
        return;
    }
    if (copts.warn_illpragma != 0) {
        EMIT(CError_Warning, 0xba);
    }
    CPrepTokenizer_SkipToEndOfLine();
}

void parse_structalignment(void)
{
    SInt32 token;
    SInt32 index;
    Boolean didPop;
    Boolean didPush;

    if (CPrep_ScanMacroExpandedChar() != 0 && CPrepTokenizer_ScanToken() == '(') {
        macrocheck = 1;
        if (CPrep_ScanMacroExpandedChar() != 0 && (token = CPrepTokenizer_ScanToken()) == ')') {
            copts.structalignment = data_0057fcea->structalignment;
        } else {
            didPush = didPop = 0;
            for (;;) {
                if (token == -3) {
                    if (memcmp(data_00587fa0->name, "push", 5) == 0) {
                        if (data_0057fce0 != 0) {
                            data_0057fce0--;
                            saved_structalignments[data_0057fce0].obj = NULL;
                            saved_structalignments[data_0057fce0].align = copts.structalignment;
                            didPush = 1;
                        } else {
                            CPrep_0043afc0_error(0xba);
                        }
                    } else if (memcmp(data_00587fa0->name, "pop", 4) == 0) {
                        if (data_0057fce0 < 0x80) {
                            copts.structalignment = saved_structalignments[data_0057fce0].align;
                            data_0057fce0++;
                            didPop = 1;
                        } else {
                            CPrep_0043afc0_error(0xba);
                        }
                    } else {
                        if (didPush) {
                            saved_structalignments[data_0057fce0].obj = data_00587fa0;
                        } else if (didPop) {
                            index = data_0057fce0 - 1;
                            for (; 0x80 > index; index++) {
                                if (saved_structalignments[index].obj == data_00587fa0) {
                                    break;
                                }
                            }
                            if (index < 0x80) {
                                copts.structalignment = saved_structalignments[index].align;
                                data_0057fce0 = index + 1;
                            } else {
                                CPrep_0043afc0_error(0xba);
                            }
                        } else {
                            CPrep_0043afc0_error(0xba);
                        }
                        didPush = didPop = 0;
                    }
                } else {
                    if (token == -1) {
                        switch (intconst_lo) {
                            case 0:
                                copts.structalignment = data_0057fcea->structalignment;
                                break;
                            case 1:
                                copts.structalignment = 3;
                                break;
                            case 2:
                                copts.structalignment = 4;
                                break;
                            case 4:
                                copts.structalignment = 5;
                                break;
                            case 8:
                                copts.structalignment = 6;
                                break;
                            case 16:
                                copts.structalignment = 7;
                                break;
                            default:
                                warn_structalignment();
                                break;
                        }
                    }
                    didPush = didPop = 0;
                }
                if (CPrep_ScanMacroExpandedChar() != 0) {
                    token = CPrepTokenizer_ScanToken();
                }
                if (token != ',') {
                    break;
                }
                token = CPrepTokenizer_ScanToken();
            }
        }
        if (token != ')') {
            warn_structalignment();
        }
        macrocheck = 0;
    } else {
        warn_structalignment();
    }
}

static void CPrep_0043afc0_error(SInt32 code)
{
    Boolean saved = data_005884fd;
    data_005884fd = 0;
    data_0057f9dc = 1;
    CError_Warning(code);
    data_005884fd = saved;
}

static void CPrep_CommentKindLiterals(const char **literals)
{
    literals[0] = "compiler";
    literals[1] = "exestr";
    literals[2] = "linker";
    literals[3] = "user";
    literals[4] = "lib";
}

void concatenate_and_dispatch_string_tokens(void)
{
    char buffer[128];
    char *end;
    int saved_depth;
    int token;
    struct CPrepCU *unit;

    if (CPrep_ScanMacroExpandedChar() != 0 && CPrepTokenizer_ScanToken() == '(') {
        if (CPrep_ScanMacroExpandedChar() != 0) {
            saved_depth = macro_expansion_depth;
            end = buffer;
            buffer[0] = 0;
            macrocheck = 1;
            token = CPrepTokenizer_ScanToken();
            macrocheck = 0;
            if (token == -4) {
                while (token == -4) {
                    strncpy(end, string_token_data, sizeof(buffer) - (end - buffer));
                    buffer[sizeof(buffer) - 1] = 0;
                    end = buffer + strlen(buffer);
                    macrocheck = 1;
                    if (macro_expansion_depth == saved_depth && CPrep_ScanMacroExpandedChar() == 0)
                        break;
                    macrocheck = 1;
                    token = CPrepTokenizer_ScanToken();
                    macrocheck = 0;
                }
                unit = (struct CPrepCU *)cprep_cu;
                CWPluginsPrivate_InvokeMessageCallback(unit->context, NULL, buffer, NULL, 0, 0x151);
                CPrepTokenizer_SkipToEndOfLine();
                return;
            } else {
                CPrep_ErrorBA();
                return;
            }
        } else {
            if (CPrepTokenizer_ScanToken() != ')') {
                CPrep_ErrorBA();
                return;
            }
        }
    } else {
        CPrep_ErrorBA();
        return;
    }
}

static void CPrep_ErrorBA(void)
{
    if (copts.warn_illpragma) {
        Boolean save = data_005884fd;
        data_005884fd = 0;
        data_0057f9dc = 1;
        CError_Warning(ERR_ILLEGAL_PRAGMA);
        data_005884fd = save;
    }
    CPrepTokenizer_SkipToEndOfLine();
}

void parse_pragma(void)
{
    char filename[256];
    char macroName[256];
    PragmaNode *pragma;
    char *src;
    SInt16 remaining;
    UInt8 savedWarning;
    UInt8 savedErrors;
    Macro *macro;
    OptionEntry *option;
    HashNameNode *name;
    HashNameNode *lookupName;
    UInt8 isDefault;
    char *dest;
    int enabled;
    SInt16 length;

    if (!CPrep_ScanMacroExpandedChar())
        return;
    macrocheck = 0;
    if (CPrepTokenizer_GetToken() == -3) {
        if (memcmp(PN, "pack", 5) == 0) {
            parse_structalignment();
        } else if (memcmp(PN, "optimization_level", 19) == 0) {
            parse_optimization_level_pragma();
        } else if (memcmp(PN, "once", 5) == 0) {
            if (CPrep_ScanMacroExpandedChar() != 0) {
                CPrep_ParseListingOption();
            } else {
                COS_FileGetFSSpecInfo(&currentPFile->textfile, NULL, NULL, filename);
                isDefault = currentPFile->isDefault;
                length = (UInt8)filename[0];
                remaining = length;
                if (length > 0xfa)
                    remaining = 0xfa;
                dest = macroName;
                enabled = copts.syspath_once != 0 && isDefault != 0;
                *dest++ = enabled ? 0x24 : (char)0xa4;
                src = filename + 1;
                while (remaining-- > 0)
                    *dest++ = tolower(*src++);
                *dest = 0;
                name = lookupName = GetHashNameNode(macroName);
                if (lookup_available_macro(lookupName) == 0) {
                    macro = galloc(sizeof(Macro));
                    memclrw(macro, sizeof(Macro));
                    macro->name = name;
                    macro->next = macro_buckets[name->hashval];
                    macro_buckets[name->hashval] = macro;
                }
            }
        } else if (memcmp(PN, "unused", 7) == 0) {
            fn_0043be10();
        } else if (memcmp(PN, "inline_depth", 13) == 0) {
            parse_inline_limit();
        } else if (memcmp(PN, "options", 8) == 0) {
            parse_align_pragma();
            macrocheck = 1;
            return;
        } else if (memcmp(PN, "segment", 8) == 0) {
            read_pragma_token();
        } else if (memcmp(PN, "push", 5) == 0) {
            ObjGen_PPC_EABI_BuildSectionHeaderTable();
            pragma = galloc(sizeof(PragmaNode));
            pragma->next = pragma_list;
            pragma_list = pragma;
            pragma->rec = copts;
        } else if (memcmp(PN, "pop", 4) == 0) {
            if (pragma_list != NULL) {
                copts = pragma_list->rec;
                pragma_list = pragma_list->next;
                ObjGen_PPC_EABI_UpdateSectionHeaders();
                fn_004a9c70();
            } else {
                savedErrors = data_005884fd;
                data_005884fd = 0;
                data_0057f9dc = 1;
                CError_ReportError(ERR_PRECEDING_PRAGMA_PUSH_MISSING);
                data_005884fd = savedErrors;
            }
        } else if (memcmp(PN, "parameter", 10) == 0) {
            macrocheck = 1;
            CMach_PragmaParams();
        } else if (memcmp(PN, "overload", 9) == 0) {
            macrocheck = 1;
            fn_0043b790();
        } else if (memcmp(PN, "mark", 5) == 0) {
            CPrepTokenizer_SkipToEndOfLine();
            macrocheck = 1;
            return;
        } else if (memcmp(PN, "precompile_target", 18) == 0) {
            if (CPrep_ScanMacroExpandedChar() == 0) {
                savedErrors = data_005884fd;
                data_005884fd = 0;
                data_0057f9dc = 1;
                CError_ReportError(ERR_UNEXPECTED_END_LINE);
                data_005884fd = savedErrors;
            } else if (CPrepTokenizer_ScanToken() != -4) {
                savedErrors = data_005884fd;
                data_005884fd = 0;
                data_0057f9dc = 1;
                CError_ReportError(ERR_PREPROCESSOR_SYNTAX_ERROR);
                data_005884fd = savedErrors;
                CPrepTokenizer_SkipToEndOfLine();
            } else if (data_005882de != 0) {
                savedErrors = data_005884fd;
                data_005884fd = 0;
                data_0057f9dc = 1;
                CError_ReportError(ERR_ILLEGAL_STRING_CONSTANT);
                data_005884fd = savedErrors;
                CPrepTokenizer_SkipToEndOfLine();
            } else {
                data_00587e84 = string_token_data;
                if (CPrep_ScanMacroExpandedChar() != 0) {
                    savedErrors = data_005884fd;
                    data_005884fd = 0;
                    data_0057f9dc = 1;
                    CError_ReportError(ERR_END_LINE_EXPECTED);
                    data_005884fd = savedErrors;
                    CPrepTokenizer_SkipToEndOfLine();
                }
            }
        } else if (memcmp(PN, "message", 8) == 0) {
            concatenate_and_dispatch_string_tokens();
        } else if (memcmp(PN, "opt_unroll_count", 17) == 0) {
            parse_unroll_pragma();
        } else if (memcmp(PN, "opt_unroll_instr_count", 23) == 0) {
            parse_prep_setting();
        } else if (memcmp(PN, "exception_terminate", 20) == 0) {
            if (!data_0058850f)
                CExcept_Terminate();
        } else if (memcmp(PN, "exception_arrayinit", 20) == 0) {
            if (!data_0058850f)
                CExcept_ArrayInit();
        } else if (memcmp(PN, "exception_magic", 16) == 0) {
            if (!data_0058850f)
                CExcept_Magic();
        } else if (memcmp(PN, "SOMReleaseOrder", 16) == 0) {
            macrocheck = 1;
            CSOM_ParseMethodNameList();
        } else if (memcmp(PN, "SOMClassVersion", 16) == 0) {
            macrocheck = 1;
            CSOM_ParseDescriptorValues();
        } else if (memcmp(PN, "SOMMetaClass", 13) == 0) {
            macrocheck = 1;
            CSOM_ParseBaseClass();
        } else if (memcmp(PN, "SOMCallStyle", 13) == 0) {
            set_owner_target_flag();
        } else {
            for (option = pragma_options; option->name != NULL; option++) {
                if (strcmp(PN, option->name) != 0)
                    continue;
                if ((option->flags & OPT_FLAG_CODEGEN) != 0)
                    continue;
                parse_pragma_option(option->flags);
                if (option->flags & OPT_FLAG_UPDATE_LIBFUNCS)
                    fn_004a9c70();
                goto done;
            }
            {
                savedWarning = data_0058850d;
                data_0058850d = 1;
                CodeGen_ParsePragma(data_00587fa0);
                data_0058850d = savedWarning;
                macrocheck = 1;
                return;
            }
        }
    } else {
        if (copts.warn_illpragma) {
            savedErrors = data_005884fd;
            data_005884fd = 0;
            data_0057f9dc = 1;
            CError_Warning(ERR_ILLEGAL_PRAGMA);
            data_005884fd = savedErrors;
        }
        CPrepTokenizer_SkipToEndOfLine();
        macrocheck = 1;
        return;
    }
done:
    if (CPrep_ScanMacroExpandedChar() != 0) {
        savedErrors = data_005884fd;
        data_005884fd = 0;
        data_0057f9dc = 1;
        CError_ReportError(ERR_END_LINE_EXPECTED);
        data_005884fd = savedErrors;
        CPrepTokenizer_SkipToEndOfLine();
    }
    f87_enabled = copts.dollar_identifiers != 0;
    macrocheck = 1;
}

#pragma sym reset

void fn_0043a0a0(char allowInclude)
{
    short length;
    short ch;
    short remaining;
    short alternateLength;
    int prefix;
    int alternatePrefix;
    int usePrefix;
    int useAlternatePrefix;
    union {
        int length;
        char lowByte;
    } count;
    long countValue;
    Macro *entry;
    char *nameStart;
    HashNameNode *name;
    HashNameNode *alternateName;
    char *output;
    char savedDiagnostic1;
    char savedDiagnostic2;
    char savedDiagnostic3;
    char savedDiagnostic4;
    IncludeFilenamePointer pointer;
    char *input;
    IncludeSearchPolicy policy;
    short terminator;
    char filename[256];
    char key[256];
    char alternateKey[256];

    if (CPrep_ScanMacroExpandedChar() == 0) {
        savedDiagnostic1 = data_005884fd;
        data_005884fd = 0;
        data_0057f9dc = 1;
        CError_ReportError(ERR_UNEXPECTED_END_LINE);
        data_005884fd = savedDiagnostic1;
        return;
    }
    terminator = CPrepTokenizer_NextChar();
    if (terminator != '"' && terminator != '<') {
        savedDiagnostic2 = data_005884fd;
        data_005884fd = 0;
        data_0057f9dc = 1;
        CError_ReportError(ERR_PREPROCESSOR_SYNTAX_ERROR);
        data_005884fd = savedDiagnostic2;
        CPrepTokenizer_SkipToEndOfLine();
        return;
    }
    policy.searchLocal = 1;
    if (terminator == '<') {
        terminator = '>';
        if (copts.flat_include == 0)
            policy.searchLocal = 0;
    }
    count.length = 0;
    ch = CPrepTokenizer_NextChar();
    while (terminator != ch) {
        if ((short)count.length > 254) {
            savedDiagnostic3 = data_005884fd;
            data_005884fd = 0;
            data_0057f9dc = 1;
            CError_ReportError(ERR_STRING_TOO_LONG);
            data_005884fd = savedDiagnostic3;
            CPrepTokenizer_SkipToEndOfLine();
            return;
        }
        count.length++;
        filename[(short)count.length] = (char)ch;
        ch = CPrepTokenizer_NextChar();
    }
    countValue = count.length;
    (void)countValue;
    filename[0] = countValue;
    pointer.filename = filename;
    if (CPrep_ScanMacroExpandedChar() != 0) {
        savedDiagnostic4 = data_005884fd;
        data_005884fd = 0;
        data_0057f9dc = 1;
        CError_ReportError(ERR_END_LINE_EXPECTED);
        data_005884fd = savedDiagnostic4;
        CPrepTokenizer_SkipToEndOfLine();
    }
    length = *(unsigned char *)filename;
    if (length > 250)
        length = 250;
    output = key;
    usePrefix = copts.syspath_once != 0 && (char)!policy.searchLocal;
    if (usePrefix)
        prefix = '$';
    else
        prefix = -92;
    *output = prefix;
    nameStart = filename;
    nameStart = nameStart + 1;
    output++;
    input = nameStart;
    while (length-- > 0) {
        *output = (char)tolower(*input++);
        output++;
    }
    *output = 0;
    if (lookup_available_macro(GetHashNameNode(key)) == 0) {
        if (allowInclude != 0 || copts.always_import != 0) {
            alternateLength = *(unsigned char *)filename;
            if (alternateLength > 250)
                alternateLength = 250;
            output = alternateKey;
            useAlternatePrefix = copts.syspath_once != 0 && (char)!policy.searchLocal;
            if (useAlternatePrefix)
                alternatePrefix = '$';
            else
                alternatePrefix = -92;
            *output = (char)alternatePrefix;
            output++;
            remaining = alternateLength;
            while (remaining-- > 0) {
                *output = (char)tolower(*nameStart++);
                output++;
            }
            *output = 0;
            name = alternateName = GetHashNameNode(alternateKey);
            if (lookup_available_macro(alternateName) == 0) {
                entry = (Macro *)galloc(sizeof(Macro));
                memclrw(entry, sizeof(Macro));
                entry->name = name;
                entry->next = macro_buckets[name->hashval];
                macro_buckets[name->hashval] = entry;
            }
        }
        if (copts.flat_include != 0) {
            for (length = count.length; length > 0; length--) {
                switch (filename[length]) {
                    case '/':
                    case ':':
                    case '\\':
                        pointer.filename = filename;
                        pointer.filename = pointer.filename + length;
                        count.lowByte -= length;
                        countValue = count.length;
                        (void)countValue;
                        filename[length] = countValue;
                        break;
                    default:
                        continue;
                }
                break;
            }
        }
        ((unsigned char (*)(IncludeFilenamePointer, IncludeSearchPolicy, unsigned char))fn_004401b0)(pointer, policy,
                                                                                                     allowInclude);
    }
}

void parse_line_directive(void)
{
#if VERSION >= VERSION_GC_2_7
    char filename[256];
#else
    unsigned char filename[256];
#endif
    SInt16 ch;
    SInt16 length;
#if VERSION >= VERSION_GC_2_7
    DropinFileCallback input;
    SInt32 fileModDate;
    SInt32 lineOffset;
    HashNameNode *fileName;
#else
    HashNameNode *oldFile;
    HashNameNode *newFile;

    oldFile = fn_00441850(&data_0057f94a[current_file_index]->textfile, NULL);
#endif
    data_0057f9dd = 1;
    if (CPrep_ScanMacroExpandedChar() == 0) {
        Boolean save = data_005884fd;
        data_005884fd = 0;
        data_0057f9dc = 1;
        CError_ReportError(ERR_UNEXPECTED_END_LINE);
        data_005884fd = save;
        return;
    }
    if (CPrepTokenizer_ScanToken() != -1) {
        Boolean save = data_005884fd;
        data_005884fd = 0;
        data_0057f9dc = 1;
        CError_ReportError(ERR_PREPROCESSOR_SYNTAX_ERROR);
        data_005884fd = save;
        CPrepTokenizer_SkipToEndOfLine();
        return;
    }
    data_00587ef0 = intconst_lo - 1;
    if (CPrep_ScanMacroExpandedChar() == 0) {
#if VERSION >= VERSION_GC_2_7
        fileName = data_0057f94a[current_file_index]->nameNode;
        if (fileName == NULL)
            fileName = fn_00441850(&data_0057f94a[current_file_index]->textfile, NULL);
        strncpy(filename, fileName->name, 255);
        filename[255] = 0;
#else
        return;
#endif
    } else {
        ch = CPrepTokenizer_NextChar();
        if (ch != '"') {
            Boolean save = data_005884fd;
            data_005884fd = 0;
            data_0057f9dc = 1;
            CError_ReportError(ERR_PREPROCESSOR_SYNTAX_ERROR);
            data_005884fd = save;
            CPrepTokenizer_SkipToEndOfLine();
            return;
        }
        length = 0;
        for (ch = CPrepTokenizer_NextChar(); ch != '"'; ch = CPrepTokenizer_NextChar()) {
            if (ch == 0)
                break;
            if (length > 252) {
                Boolean save = data_005884fd;
                data_005884fd = 0;
                data_0057f9dc = 1;
                CError_ReportError(ERR_STRING_TOO_LONG);
                data_005884fd = save;
                CPrepTokenizer_SkipToEndOfLine();
                return;
            }
            filename[length++] = ch;
        }
        filename[length] = 0;
#if VERSION < VERSION_GC_2_7
        CTool_CtoPstr(filename);
        COS_FileSetFSSpec(data_0057f94a[current_file_index], filename);
        if (copts.filesyminfo != 0 && ((CPrepCU *)cprep_cu)->precompiling == 0) {
            newFile = fn_00441850(&data_0057f94a[current_file_index]->textfile, NULL);
            if (oldFile != newFile) {
                oldFile = !current_file_index ? NULL : oldFile;
                fn_0048b090(oldFile, newFile);
            }
        }
#endif
        if (CPrep_ScanMacroExpandedChar() != 0) {
            Boolean save = data_005884fd;
            data_005884fd = 0;
            data_0057f9dc = 1;
            CError_ReportError(ERR_END_LINE_EXPECTED);
            data_005884fd = save;
            CPrepTokenizer_SkipToEndOfLine();
        }
    }
#if VERSION >= VERSION_GC_2_7
    memset(&input, 0, sizeof(input));
    input.enableDependencyLookup = 1;
    input.suppressFileReferenceLookup = 0;
    input.searchOption = 1;
    input.fileKey = 0xffffffff;
    if (CWPluginsPrivate_CallSignatureCallback(compiler_plugin_cu.context, filename, &input) == 0) {
        COS_FileGetPathName(filename, &input.output, &fileModDate);
        lineOffset = data_0057f94a[current_file_index]->linenumber - data_00587ef0;
    } else {
        if (copts.warn_possunwant) {
            Boolean save = data_005884fd;
            data_005884fd = 0;
            data_0057f9dc = 1;
            CError_Warning(ERR_FILE_CANNOT_OPENED, filename);
            data_005884fd = save;
        }
        lineOffset = 0;
    }
    data_0057f94a[current_file_index]->nameNode = GetHashNameNodeExport(filename);
    data_0057f94a[current_file_index]->lineOffset = lineOffset;
    data_0057f94a[current_file_index]->linenumber = data_00587ef0;
    if (copts.filesyminfo && ((CPrepCU *)cprep_cu)->precompiling == 0)
        fn_0048b160(data_0057f94a[current_file_index]->nameNode, fileModDate, 1);
    if (data_0058850f && !copts.simple_prepdump)
        CPreprocess_EmitLineDirective(0);
#endif
}

struct CNameRef evaluate_unary_expression_value(void)
{
    union {
        CPrepValue value;
        CNameRef ref;
    } result;
    if (CPrep_ScanMacroExpandedChar() == 0) {
        CPrep_Error_439930(0x70);
        result.value.value = cint64_zero;
        result.value.isUnsigned = 0;
    } else {
        switch (CPrepTokenizer_ScanToken()) {
            case '-': {
                Type *type;
                result.ref = evaluate_unary_expression_value();
                type = CPrep_IntegerType(&result.value);
                result.value.value = CMach_CalcIntMonadic(type, '-', result.value.value);
                return result.ref;
            }
            case '+':
                result.ref = evaluate_unary_expression_value();
                return result.ref;
            case '!': {
                SInt32 zeroValue;
                result.ref = evaluate_unary_expression_value();
                zeroValue = (Boolean)(result.value.value.hi == 0 && result.value.value.lo == 0);
                result.value.value.lo = zeroValue;
                result.value.value.hi = zeroValue < 0 ? -1 : 0;
                return result.ref;
            }
            case '~': {
                Type *type;
                result.ref = evaluate_unary_expression_value();
                type = CPrep_IntegerType(&result.value);
                result.value.value = CMach_CalcIntMonadic(type, '~', result.value.value);
                return result.ref;
            }
            case '(':
                result.ref = evaluate_conditional_expression_value();
                if (data_0057fd6c != ')') {
                    CPrep_Error_439930(0x73);
                    return result.ref;
                }
                break;
            case 0x158:
                result.value.value = cint64_one;
                result.value.isUnsigned = 1;
                break;
            default:
                CPrep_Error_439930(0x8d);
            case 0x159:
                result.value.value = cint64_zero;
                result.value.isUnsigned = 1;
                break;
            case -1: {
                result.value.value = token_integer;
                result.value.isUnsigned =
                    (token_value_kind_or_string_length == 0xc || token_value_kind_or_string_length == 0xa ||
                     token_value_kind_or_string_length == 8 || token_value_kind_or_string_length == 3);
                break;
            }
            case -3:
                result.value.value = cint64_zero;
                result.value.isUnsigned = 0;
                if (memcmp("defined", data_00587fa0->name, 8) != 0)
                    break;
                macrocheck = 0;
                if (CPrep_ScanMacroExpandedChar() == 0) {
                    CPrep_Error_439930(0x70);
                    break;
                }
                data_0057fd6c = CPrepTokenizer_ScanToken();
                if (data_0057fd6c == '(') {
                    if (CPrep_ScanMacroExpandedChar() == 0) {
                        CPrep_Error_439930(0x70);
                        macrocheck = 1;
                        break;
                    }
                    if (CPrepTokenizer_GetToken() != -3) {
                        CPrep_Error_439930(0x6b);
                        macrocheck = 1;
                        break;
                    }
                    if (find_macro() != NULL)
                        result.value.value = cint64_one;
                    if (CPrep_ScanMacroExpandedChar() == 0) {
                        CPrep_Error_439930(0x70);
                        macrocheck = 1;
                        break;
                    } else if (CPrepTokenizer_ScanToken() != ')') {
                        CPrep_Error_439930(0x73);
                    }
                } else if (data_0057fd6c == -3) {
                    if (find_macro() != NULL)
                        result.value.value = cint64_one;
                } else {
                    CPrep_Error_439930(0x6b);
                }
                macrocheck = 1;
                break;
        }
    }
    if (CPrep_ScanMacroExpandedChar() != 0)
        data_0057fd6c = CPrepTokenizer_ScanToken();
    else
        data_0057fd6c = 0;
    return result.ref;
}

#pragma sym off

static void CPrep_Error_439930(int line)
{
    UInt8 save;
    save = data_005884fd;
    data_005884fd = 0;
    data_0057f9dc = 1;
    CError_ReportError(line);
    data_005884fd = save;
}

#pragma sym reset

struct CNameRef evaluate_binary_expression_value(struct CNameRef *initialOperand, SInt16 precedenceLimit)
{
    union {
        CPrepValue prepValue;
        CNameRef nameRef;
    } leftOperand, rightOperand;
    SInt16 precedence;
    SInt16 operation;
    SInt16 rightPrecedence;
    Boolean savedErrorState;
    Type *type;

    if (initialOperand == NULL) {
        leftOperand.nameRef = evaluate_unary_expression_value();
    } else {
        leftOperand.nameRef = *initialOperand;
    }

    for (;;) {
        precedence = GetPrec(operation = data_0057fd6c);
        if (precedence == 0) {
            return leftOperand.nameRef;
        }
        if (CPrep_ScanMacroExpandedChar() == 0) {
            savedErrorState = data_005884fd;
            data_005884fd = 0;
            data_0057f9dc = 1;
            CError_ReportError(ERR_UNEXPECTED_END_LINE);
            data_005884fd = savedErrorState;
            return leftOperand.nameRef;
        }

        rightOperand.nameRef = evaluate_unary_expression_value();

        for (;;) {
            if (data_0057fd6c == ')' || CPrep_ScanMacroExpandedChar() == 0) {
#if VERSION >= VERSION_GC_1_3
                if (rightOperand.prepValue.isUnsigned) {
                    leftOperand.prepValue.isUnsigned = 1;
                }
                type = CPrep_IntegerExpressionType(&leftOperand.prepValue);
#else
                if (leftOperand.prepValue.isUnsigned) {
                    rightOperand.prepValue.isUnsigned = 1;
                }
                type = CPrep_IntegerExpressionType(&rightOperand.prepValue);
#endif
                leftOperand.prepValue.value =
                    CMach_CalcIntDiadic(type, leftOperand.prepValue.value, operation, rightOperand.prepValue.value);
                return leftOperand.nameRef;
            }

            rightPrecedence = GetPrec(data_0057fd6c);
            if (rightPrecedence == 0) {
                savedErrorState = data_005884fd;
                data_005884fd = 0;
                data_0057f9dc = 1;
                CError_ReportError(ERR_EXPRESSION_SYNTAX_ERROR);
                data_005884fd = savedErrorState;
                return leftOperand.nameRef;
            }

            if (precedence >= rightPrecedence) {
#if VERSION >= VERSION_GC_1_3
                if (rightOperand.prepValue.isUnsigned) {
                    leftOperand.prepValue.isUnsigned = 1;
                }
                type = CPrep_IntegerExpressionType(&leftOperand.prepValue);
#else
                if (leftOperand.prepValue.isUnsigned) {
                    rightOperand.prepValue.isUnsigned = 1;
                }
                type = CPrep_IntegerExpressionType(&rightOperand.prepValue);
#endif
                leftOperand.prepValue.value =
                    CMach_CalcIntDiadic(type, leftOperand.prepValue.value, operation, rightOperand.prepValue.value);
                if (GetPrec(rightPrecedence) > precedenceLimit) {
                    break;
                }
                return leftOperand.nameRef;
            }

            rightOperand.nameRef = evaluate_binary_expression_value(&rightOperand.nameRef, precedence);
        }
    }
}

#pragma sym off

#pragma auto_inline off
Boolean is_zero_name_ref(CNameRef *value)
{
    int isZero;

    isZero = 0;
    if ((value->a == 0) && (value->b == 0)) {
        isZero = 1;
    }
    return isZero;
}
#pragma auto_inline reset

CNameRef evaluate_conditional_expression_value(void)
{
    CNameRef result, trueValue, falseValue;
    CNameRef falseBranch, trueBranch, trueCondition;
    CNameRef nestedFalseValue, nestedTrueValue, falseCondition;
    SInt32 falseConditionTrue, conditionTrue;
    UInt8 savedErrorState;

    result = evaluate_binary_expression_value(NULL, -1);
    if (data_0057fd6c == '?') {
        trueCondition = evaluate_binary_expression_value(NULL, -1);
        if (data_0057fd6c == '?') {
            trueBranch = evaluate_conditional_expression_value();
            if (CPrep_ScanMacroExpandedChar() == 0) {
                CPrep_ReportError(ERR_UNEXPECTED_END_LINE);
                trueValue = trueCondition;
            } else if (data_0057fd6c != ':') {
                CPrep_ReportError(ERR_COLON_EXPECTED);
                trueValue = trueCondition;
            } else if (CPrep_ScanMacroExpandedChar() == 0) {
                CPrep_ReportError(ERR_UNEXPECTED_END_LINE);
                trueValue = trueCondition;
            } else {
                falseBranch = evaluate_conditional_expression_value();
                conditionTrue = !is_zero_name_ref(&trueCondition);
                trueCondition = conditionTrue ? trueBranch : falseBranch;
                trueValue = trueCondition;
            }
        } else {
            trueValue = trueCondition;
        }

        if (CPrep_ScanMacroExpandedChar() == 0) {
            savedErrorState = data_005884fd;
            data_005884fd = 0;
            data_0057f9dc = 1;
            CError_ReportError(ERR_UNEXPECTED_END_LINE);
            data_005884fd = savedErrorState;
            return result;
        }
        if (data_0057fd6c != ':') {
            savedErrorState = data_005884fd;
            data_005884fd = 0;
            data_0057f9dc = 1;
            CError_ReportError(ERR_COLON_EXPECTED);
            data_005884fd = savedErrorState;
            return result;
        }
        if (CPrep_ScanMacroExpandedChar() == 0) {
            savedErrorState = data_005884fd;
            data_005884fd = 0;
            data_0057f9dc = 1;
            CError_ReportError(ERR_UNEXPECTED_END_LINE);
            data_005884fd = savedErrorState;
            return result;
        }

        falseCondition = evaluate_binary_expression_value(NULL, -1);
        if (data_0057fd6c == '?') {
            nestedTrueValue = evaluate_conditional_expression_value();
            if (CPrep_ScanMacroExpandedChar() == 0) {
                CPrep_ReportError(ERR_UNEXPECTED_END_LINE);
                falseValue = falseCondition;
            } else if (data_0057fd6c != ':') {
                CPrep_ReportError(ERR_COLON_EXPECTED);
                falseValue = falseCondition;
            } else if (CPrep_ScanMacroExpandedChar() == 0) {
                CPrep_ReportError(ERR_UNEXPECTED_END_LINE);
                falseValue = falseCondition;
            } else {
                nestedFalseValue = evaluate_conditional_expression_value();
                falseConditionTrue = !is_zero_name_ref(&falseCondition);
                falseCondition = falseConditionTrue ? nestedTrueValue : nestedFalseValue;
                falseValue = falseCondition;
            }
        } else {
            falseValue = falseCondition;
        }

        conditionTrue = !CNameRef_IsNull(&result);
        result = conditionTrue ? trueValue : falseValue;
    }
    return result;
}

static Boolean CNameRef_IsNull(CNameRef *p)
{
    return (p->a == 0 && p->b == 0);
}

void fn_004392e0(void)
{
    union {
        CPrepValue value;
        CNameRef ref;
    } result;
    Boolean savedFlag;

    macrocheck = 1;
    data_00588470 = 0;
    data_0057f9de = 1;
    result.ref = evaluate_conditional_expression_value();
    if (data_0057fd6c != 0) {
        savedFlag = data_005884fd;
        data_005884fd = 0;
        data_0057f9dc = 1;
        CError_ReportError(ERR_EXPRESSION_SYNTAX_ERROR);
        data_005884fd = savedFlag;
    }
    data_0057f9de = 0;
    if (data_00588470 != 0) {
        savedFlag = data_005884fd;
        data_005884fd = 0;
        data_0057f9dc = 1;
        CError_ReportError(ERR_UNEXPECTED_END_LINE);
        data_005884fd = savedFlag;
    } else if ((short)CPrep_ScanMacroExpandedChar() != 0) {
        savedFlag = data_005884fd;
        data_005884fd = 0;
        data_0057f9dc = 1;
        CError_ReportError(ERR_END_LINE_EXPECTED);
        data_005884fd = savedFlag;
        CPrepTokenizer_SkipToEndOfLine();
    }
    token_integer = result.value.value;
}

void parse_if_directive(void)
{
    Boolean empty;
    if (if_depth > 0) {
        switch (data_0057f6c8[if_depth - 1].state) {
            case 1:
            case 3:
            case 4:
                CPrepTokenizer_SkipToEndOfLine();
                CPrep_Push(3);
                return;
        }
    }
    fn_004392e0();
    empty = (token_integer.hi == 0 && intconst_lo == 0);
    if (empty) {
        CPrep_Push(1);
        skip_inactive_if_blocks();
    } else {
        CPrep_Push(0);
    }
}

static void CPrep_Push(SInt16 type)
{
    Boolean save;
    if (if_depth >= 0x40) {
        save = data_005884fd;
        data_005884fd = 0;
        data_0057f9dc = 1;
        CError_ReportError(ERR_IF_NESTING_OVERFLOW);
        data_005884fd = save;
    } else {
        data_0057f6c8[if_depth].state = type;
        data_0057f6c8[if_depth].file = currentPFile;
        data_0057f6c8[if_depth].pos = (char *)currentTextPosition - data_00587fb0;
        if_depth++;
    }
}

void parse_ifdef_directive(void)
{
    if (if_depth > 0) {
        switch (data_0057f6c8[if_depth - 1].state) {
            case 1:
            case 3:
            case 4:
                CPrepTokenizer_SkipToEndOfLine();
                CPrep_AddLine(3);
                return;
        }
    }
    macrocheck = 0;
    if ((SInt16)CPrep_ScanMacroExpandedChar() == 0) {
        CPrep_ERROR(0x70);
        CPrep_AddLine(1);
        skip_inactive_if_blocks();
        return;
    }
    if (CPrepTokenizer_GetToken() != -3) {
        CPrep_ERROR(0x6b);
        CPrep_AddLine(1);
        skip_inactive_if_blocks();
        return;
    }
    macrocheck = 1;
    if ((SInt16)CPrep_ScanMacroExpandedChar() != 0) {
        CPrep_ERROR(0x71);
        CPrepTokenizer_SkipToEndOfLine();
    }
    if (find_macro() != NULL) {
        CPrep_AddLine(0);
    } else {
        CPrep_AddLine(1);
        skip_inactive_if_blocks();
    }
}

void parse_ifndef(void)
{
    if (if_depth > 0) {
        switch (data_0057f6c8[if_depth - 1].state) {
            case 1:
            case 3:
            case 4:
                CPrepTokenizer_SkipToEndOfLine();
                CPrep_AddLine(3);
                return;
        }
    }
    macrocheck = 0;
    if (CPrep_ScanMacroExpandedChar() == 0) {
        CPrep_ERROR(0x70);
        CPrep_AddLine(1);
        skip_inactive_if_blocks();
        return;
    }
    if (CPrepTokenizer_GetToken() != -3) {
        CPrep_ERROR(0x6b);
        CPrep_AddLine(1);
        skip_inactive_if_blocks();
        return;
    }
    macrocheck = 1;
    if (CPrep_ScanMacroExpandedChar() != 0) {
        CPrep_ERROR(0x71);
        CPrepTokenizer_SkipToEndOfLine();
    }
    if (find_macro() == NULL) {
        CPrep_AddLine(0);
    } else {
        CPrep_AddLine(1);
        skip_inactive_if_blocks();
    }
}

static void CPrep_AddLine(SInt16 kind)
{
    if (if_depth >= 0x40) {
        CPrep_ERROR(0xd7);
    } else {
        data_0057f6c8[if_depth].state = kind;
        data_0057f6c8[if_depth].file = currentPFile;
        data_0057f6c8[if_depth].pos = (char *)currentTextPosition - data_00587fb0;
        if_depth++;
    }
}

void parse_elif_directive(void)
{
    SInt32 st;

    if (if_depth <= 0 || (st = data_0057f6c8[if_depth - 1].state) == 2 || st == 4) {
        Boolean saved = data_005884fd;
        data_005884fd = 0;
        data_0057f9dc = 1;
        CError_ReportError(ERR_PRECEDING_IF_MISSING);
        data_005884fd = saved;
        CPrepTokenizer_SkipToEndOfLine();
        return;
    } else {
        Boolean live;

        switch (st) {
            case 1:
                fn_004392e0();
                live = (token_integer.hi == 0 && intconst_lo == 0);
                if (!live) {
                    data_0057f6c8[if_depth - 1].state = 0;
                }
                return;
            case 3:
                CPrepTokenizer_SkipToEndOfLine();
                return;
            case 0:
                data_0057f6c8[if_depth - 1].state = 3;
                CPrepTokenizer_SkipToEndOfLine();
                skip_inactive_if_blocks();
                return;
            default:
                CError_FATAL(ASSERT_LINE(5696, 5701, 5787));
        }
    }
}

void parse_else_directive(void)
{
    Boolean savedFlag;
    SInt32 st;

    if (((if_depth <= 0) || ((st = data_0057f6c8[if_depth - 1].state) == 2)) || (st == 4)) {
        savedFlag = data_005884fd;
        data_005884fd = 0;
        data_0057f9dc = 1;
        CError_ReportError(ERR_PRECEDING_IF_MISSING);
        data_005884fd = savedFlag;
        CPrepTokenizer_SkipToEndOfLine();
        return;
    }
    if (copts.ANSIstrict != '\0') {
        if (CPrep_ScanMacroExpandedChar() != 0) {
            savedFlag = data_005884fd;
            data_005884fd = 0;
            data_0057f9dc = 1;
            CError_ReportError(ERR_END_LINE_EXPECTED);
            data_005884fd = savedFlag;
            CPrepTokenizer_SkipToEndOfLine();
        }
    } else {
        CPrepTokenizer_SkipToEndOfLine();
    }
    switch (data_0057f6c8[if_depth - 1].state) {
        case 1:
            data_0057f6c8[if_depth - 1].state = 2;
            return;
        case 0:
            data_0057f6c8[if_depth - 1].state = 4;
            skip_inactive_if_blocks();
            return;
        case 3:
            data_0057f6c8[if_depth - 1].state = 4;
            return;
        default:
            CError_FATAL(ASSERT_LINE(5734, 5739, 5825));
            return;
    }
}

int parse_endif_directive(void)
{
    unsigned char savedFlag;
    SInt16 result;

    if (if_depth <= 0) {
        savedFlag = data_005884fd;
        data_005884fd = 0;
        data_0057f9dc = 1;
        CError_ReportError(ERR_PRECEDING_IF_MISSING);
        data_005884fd = savedFlag;
        CPrepTokenizer_SkipToEndOfLine();
        return;
    }
    macrocheck = 0;
    if (copts.ANSIstrict != '\0') {
        result = CPrep_ScanMacroExpandedChar();
        if (result != 0) {
            savedFlag = data_005884fd;
            data_005884fd = 0;
            data_0057f9dc = 1;
            CError_ReportError(ERR_END_LINE_EXPECTED);
            data_005884fd = savedFlag;
            CPrepTokenizer_SkipToEndOfLine();
        }
    } else {
        CPrepTokenizer_SkipToEndOfLine();
    }
    macrocheck = 1;
    if (if_depth <= 0) {
        savedFlag = data_005884fd;
        data_005884fd = 0;
        data_0057f9dc = 1;
        CError_ReportError(ERR_PREPROCESSOR_SYNTAX_ERROR);
        data_005884fd = savedFlag;
    } else {
        switch (data_0057f6c8[if_depth - 1].state) {
            case 1:
            case 3:
            case 4:
                if_depth--;
                break;
            default:
                if_depth--;
                if (0 < if_depth) {
                    switch (data_0057f6c8[if_depth - 1].state) {
                        case 1:
                        case 3:
                        case 4:
                            skip_inactive_if_blocks();
                            break;
                    }
                }
                break;
        }
    }
}

#pragma sym reset

void skip_inactive_if_blocks(void)
{
    SInt16 tok;
    SInt16 type;
    TStreamElement tmp;
    SInt32 *handle;
    int offset;

    while (if_depth > 0) {
        type = data_0057f6c8[if_depth - 1].state;
        switch (type) {
            case 1:
            case 3:
            case 4:
                for (;;) {
                    tok = CPrepTokenizer_ScanChar(), currentTextPosition = (UInt8 *)lookahead_position;

                    switch (tok) {
                        case 0:
#define EOF_PREFIX()                                                                                                   \
    if (macro_expansion_depth > 0 || currentTextPosition >= textend) {                                                 \
        if (current_file_index > 0) {                                                                                  \
            CPrep_PopFile();                                                                                           \
            continue;                                                                                                  \
        }
                            EOF_PREFIX()
                            data_0057f9dc = 0;
                            tmp.tokenfile = data_0057f6c8[if_depth - 1].file;
                            tmp.tokenoffset = data_0057f6c8[if_depth - 1].pos;
                            CError_SetBufferedToken(&tmp);
                            CError_FatalError(ERR_UNTERMINATED_IF_MACRO);
                            if_depth = 0;
                            return;
                    }
                    else
                    {
                        report_error(0x69);
                        continue;
                    }
                    case 0xd:
                        process_newline();
                        continue;
                    case 0x22:
                        CPrepTokenizer_SkipQuotedLiteral(currentTextPosition, 0x22);
                        continue;
                    case 0x27:
                        CPrepTokenizer_SkipQuotedLiteral(currentTextPosition, 0x22);
                        continue;
                    case 0x23:
                        tok = CPrepTokenizer_ScanChar();
                        currentTextPosition = (UInt8 *)lookahead_position;
                        switch (tok) {
                            case 0:
                                report_error(0x66);
                                break;
                            case 0xd:
                                continue;
                        }
                        currentTextPosition = CPrepTokenizer_ScanIdentifier(currentTextPosition - 1);
                        KEYWORD()
                        break;
                    default:
                        CPrepTokenizer_SkipToEndOfLine();
                        continue;
                }
                break;
        }
        break;
        default:
            return;
    }
}
}

#pragma sym off

static SInt32 calc_line(CPrepFileInfo *p)
{
    return (char *)currentTextPosition - p->textbuffer;
}

static void report_error(SInt16 code)
{
    CPrep_Error(code);
}

static SInt32 check_time(void)
{
    void **p = (void **)cprep_cu;
    return CPrep_CallCompilerCallback(*p, line_count);
}

static void CPrep_Error(SInt16 code)
{
    UInt8 save = data_005884fd;
    data_005884fd = 0;
    if (code == 0x66 && (macro_expansion_depth > 0 || currentTextPosition < textend))
        code = 0x69;
    data_0057f9dc = 1;
    CError_ReportError(code);
    data_005884fd = save;
}

#pragma sym reset

void CPrep_ParseDirective(void)
{
    SInt16 ch;

    data_0057fd0c = (char *)currentTextPosition - data_00587fb0;
    ch = CPrepTokenizer_ScanChar();
    currentTextPosition = (UInt8 *)lookahead_position;
    switch (ch) {
        case 0:
            CPrep_Error(0x66);
        case 13:
            return;
    }
    currentTextPosition = CPrepTokenizer_ScanIdentifier(currentTextPosition - 1);
    if (!strcmp("define", data_00587fa0->name)) {
        define_macro();
        macrocheck = 1;
        return;
    }
    if (!strcmp("undef", data_00587fa0->name)) {
        undefine_macro();
        macrocheck = 1;
        return;
    }
    if (!strcmp("include", data_00587fa0->name)) {
        fn_0043a0a0(0);
        macrocheck = 1;
        return;
    }
    if (!strcmp("line", data_00587fa0->name)) {
        parse_line_directive();
        macrocheck = 1;
        return;
    }
    if (!strcmp("error", data_00587fa0->name)) {
        CPrep_Error(ERR_PREPROCESSOR_ERROR_DIRECTIVE);
        CError_ResetErrorSkip();
        CPrepTokenizer_SkipToEndOfLine();
        macrocheck = 1;
        return;
    }
    if (!strcmp("pragma", data_00587fa0->name)) {
        parse_pragma();
        macrocheck = 1;
        return;
    }
    if (copts.ANSIstrict == 0) {
        if (!strcmp("warning", data_00587fa0->name)) {
            CPrep_Warning(ERR_PREPROCESSOR_WARNING_DIRECTIVE);
            CPrepTokenizer_SkipToEndOfLine();
            macrocheck = 1;
            return;
        }
        if (!strcmp(data_00587fa0->name, "ident")) {
            CPrepTokenizer_SkipToEndOfLine();
            macrocheck = 1;
            return;
        }
    }
    if (!strcmp("if", data_00587fa0->name)) {
        macrocheck = 1;
        parse_if_directive();
        return;
    }
    if (!strcmp("ifdef", data_00587fa0->name)) {
        macrocheck = 1;
        parse_ifdef_directive();
        return;
    }
    if (!strcmp("ifndef", data_00587fa0->name)) {
        macrocheck = 1;
        parse_ifndef();
        return;
    }
    if (!strcmp("elif", data_00587fa0->name)) {
        macrocheck = 1;
        parse_elif_directive();
        return;
    }
    if (!strcmp("else", data_00587fa0->name)) {
        macrocheck = 1;
        parse_else_directive();
        return;
    }
    if (!strcmp("endif", data_00587fa0->name)) {
        macrocheck = 1;
        parse_endif_directive();
        return;
    }
    if (copts.objective_c != 0 || copts.ANSIstrict == 0) {
        if (!strcmp("import", data_00587fa0->name)) {
            fn_0043a0a0(1);
            macrocheck = 1;
            return;
        }
    }
    CPrep_Error(ERR_UNDEFINED_PREPROCESSOR_DIRECTIVE);
    CPrepTokenizer_SkipToEndOfLine();
    macrocheck = 1;
    return;
}

SInt32 CPrep_GetCurrentTextOffset(void)
{
    if (buffered_tokens < bufferedTokenPosition) {
        return bufferedTokenPosition[-1].tokenoffset + 1;
    }
    if (macro_expansion_depth != 0) {
        return macro_stack[0].pos - data_0057f94a[current_file_index]->textbuffer;
    }
    return currentTextPosition - (unsigned char *)data_0057f94a[current_file_index]->textbuffer;
}

#pragma sym off

void CPrep_GetBrowseFilePosition(CPrepFileInfo **file, SInt32 *ppos)
{
    CPrepFileInfo *f;
    CPrepFileInfo *fi;

    if (buffered_tokens < bufferedTokenPosition) {
        f = bufferedTokenPosition[-1].tokenfile;
        *ppos = bufferedTokenPosition[-1].tokenoffset + 1;
    } else {
        f = fi = data_0057f94a[current_file_index];
        if (macro_expansion_depth)
            *ppos = macro_stack[0].pos - fi->textbuffer;
        else
            *ppos = currentTextPosition - (UInt8 *)fi->textbuffer;
    }
    if (f && f->fileID > 0 && (f->recordbrowseinfo || template_recordbrowseinfo)) {
        *file = f;
    } else {
        *file = NULL;
        *ppos = 0;
    }
}

CPrepFileInfo *CPrep_GetPFile(void)
{
    return currentPFile;
}

VarInfo *CPrep_AllocateVarInfo(void)
{
    VarInfo *info;
    info = (VarInfo *)lalloc(VAR_INFO_SIZE);
    memclrw(info, VAR_INFO_SIZE);
#if VERSION < VERSION_GC_2_7
    info->usage = 0;
#endif
    info->deftoken = *CPrep_GetLastBufferedToken();
    info->varnumber = next_varnumber;
    next_varnumber++;
#if VERSION < VERSION_GC_2_7
    info->noregister = 0;
    info->used = 0;
    info->reg = 0;
    info->regHi = 0;
    info->in_param_area = 0;
#endif
    return info;
}

#pragma sym reset
