#ifndef COMPILER_CPREPROCESS_H
#define COMPILER_CPREPROCESS_H

#include "version.h"
#include "compiler/common.h"
#include "compiler/CompilerTools.h"

#ifdef __cplusplus
extern "C" {
#endif

struct NameBuf {
    UInt8 len;
    char name[256];
};
extern void CPreprocess_OutputPreprocessedText(void);
extern void append_escaped_text(const UInt8 *text, UInt16 n);
extern void output_escaped_wide_chars(UInt16 *data, SInt16 count);
#if VERSION >= VERSION_GC_1_3
extern void CPreprocess_EmitLineDirective(char emitNewline);
#else
extern void CPreprocess_EmitLineDirective(void);
#endif
extern void fn_004d6ed0(void);
#if VERSION >= VERSION_GC_2_7
extern void CPreprocess_EchoPragmaStart(const char *directive, const char *name);
extern void CPreprocess_EchoPragmaText(void);
#endif
extern union PreprocessedText {
    GList list;
    struct StorageHandle *handle;
} data_00586da8;

#ifdef __cplusplus
}
#endif

#endif
