#define CERROR_FILE "CPreprocess.c"
#include "compiler/common.h"
#include "compiler/CPreprocess.h"
#include "compiler/CError.h"
#include "compiler/CParser.h"
#include "compiler/CPrep.h"
#include "compiler/CPrepTokenizer.h"
#include "compiler/CodeGen.h"
#include "driver/COSToolsCLT.h"
#include <string.h>

#include <stdio.h>

#if VERSION >= VERSION_GC_2_7
#define CPREPROCESS_ASSERT_LINE 606
#elif VERSION >= VERSION_GC_1_3
#define CPREPROCESS_ASSERT_LINE 563
#else
#define CPREPROCESS_ASSERT_LINE 536
#endif

union PreprocessedText data_00586da8;

static void outchar(char ch)
{
    AppendGListByte(&data_00586da8.list, ch);
}

void fn_004d6ed0(void)
{
    if (copts.line_prepdump != '\0' && data_00586da8.handle != NULL && current_file_index >= 0) {
        AppendGListData(&data_00586da8.list, "\r\n", 2);
    }
}

#if VERSION >= VERSION_GC_1_3
void CPreprocess_EmitLineDirective(char emitNewline)
#else
void CPreprocess_EmitLineDirective(void)
#endif
{
    char buffer[512];
    SInt32 fileValue;
    NameBuf fileName;
    UInt16 fileTag;
    int length;

    if (data_00586da8.handle != NULL && current_file_index >= 0) {
#if VERSION >= VERSION_GC_2_7
        if (data_00586da8.list.size > 0 && ((data_00588470 != 0 && emitNewline) ||
                                            (*data_00586da8.list.data)[data_00586da8.list.size - 1] != "\r\n"[1]))
            AppendGListName(&data_00586da8.list, "\r\n");
#elif VERSION >= VERSION_GC_1_3
        if (data_00588470 != 0 && emitNewline && data_00586da8.list.size > 0)
            AppendGListName(&data_00586da8.list, "\r\n");
#else
        if (data_00588470 != 0 && data_00586da8.list.size > 0)
            AppendGListName(&data_00586da8.list, "\r\n");
#endif

        if (copts.line_prepdump)
            length = sprintf(buffer, "#line %ld\t\"", data_00587ef0);
        else
            length = sprintf(buffer, "/* #line %ld\t\"", data_00587ef0);
        AppendGListData(&data_00586da8.list, buffer, length);

        if (copts.fullpath_prepdump != 0) {
#if VERSION >= VERSION_GC_1_3
            if (currentPFile->nameNode != NULL) {
                AppendGListData(&data_00586da8.list, currentPFile->nameNode->name,
                                strlen(currentPFile->nameNode->name));
            } else {
                COS_FileGetPathName(buffer, &currentPFile->textfile, &fileValue);
                AppendGListData(&data_00586da8.list, buffer, strlen(buffer));
            }
#else
            COS_FileGetPathName(buffer, &currentPFile->textfile, &fileValue);
            AppendGListData(&data_00586da8.list, buffer, strlen(buffer));
#endif
        } else {
#if VERSION >= VERSION_GC_1_3
            if (currentPFile->nameNode != NULL) {
                char *name = currentPFile->nameNode->name + strlen(currentPFile->nameNode->name);
                while (name > currentPFile->nameNode->name && !strchr("/\\:", name[-1]))
                    name--;
                AppendGListData(&data_00586da8.list, name, strlen(name));
            } else {
                COS_FileGetFSSpecInfo(&currentPFile->textfile, &fileTag, &fileValue, &fileName.len);
                AppendGListData(&data_00586da8.list, fileName.name, fileName.len);
            }
#else
            COS_FileGetFSSpecInfo(&currentPFile->textfile, &fileTag, &fileValue, &fileName.len);
            AppendGListData(&data_00586da8.list, fileName.name, fileName.len);
#endif
        }

        length = sprintf(buffer, "\"\t/* stack depth %ld */", current_file_index);
        AppendGListData(&data_00586da8.list, buffer, length);

#if VERSION >= VERSION_GC_1_3
        if (copts.line_prepdump && emitNewline)
            fn_004d6ed0();
#else
        if (copts.line_prepdump)
            fn_004d6ed0();
#endif

        data_00588470 = 1;
    }
}

void output_escaped_wide_chars(UInt16 *p, SInt16 count)
{
    SInt32 j, i;

    while (count--) {
        if (*p < 0x20) {
            outchar('\\');
            switch (*p) {
                case 7:
                    outchar('a');
                    break;
                case 8:
                    outchar('b');
                    break;
                case 27:
                    outchar('e');
                    break;
                case 12:
                    outchar('f');
                    break;
                case 10:
                    outchar('n');
                    break;
                case 13:
                    outchar('r');
                    break;
                case 9:
                    outchar('t');
                    break;
                case 11:
                    outchar('v');
                    break;
                default:
                    if (*p >= 8)
                        outchar(*p / 8 + '0');
                    outchar(*p % 8 + '0');
                    break;
            }
        } else if (*p > 0xff) {
            outchar('\\');
            outchar('x');
            j = 0x1000;
            i = 0;
            do {
                outchar("0123456789ABCDEF"[(*p / j) % 16]);
                j /= 16;
                i++;
            } while (i < 4);
        } else {
            switch (*p) {
                case '"':
                case '\\':
                    outchar('\\');
                    break;
            }
            outchar((char)*p);
        }
        p++;
    }
}

void append_escaped_text(const UInt8 *p, UInt16 n)
{
    while (n--) {
        if (*p < 0x20) {
            AppendGListByte(&data_00586da8.list, '\\');
            switch (*p) {
                case '\a':
                    AppendGListByte(&data_00586da8.list, 'a');
                    break;
                case '\b':
                    AppendGListByte(&data_00586da8.list, 'b');
                    break;
                case '\f':
                    AppendGListByte(&data_00586da8.list, 'f');
                    break;
                case '\n':
                    AppendGListByte(&data_00586da8.list, 'n');
                    break;
                case '\r':
                    AppendGListByte(&data_00586da8.list, 'r');
                    break;
                case '\t':
                    AppendGListByte(&data_00586da8.list, 't');
                    break;
                case '\v':
                    AppendGListByte(&data_00586da8.list, 'v');
                    break;
                default:
                    if (*p >= 8)
                        AppendGListByte(&data_00586da8.list, *p / 8 + '0');
                    AppendGListByte(&data_00586da8.list, (*p % 8) + '0');
                    break;
            }
        } else {
            switch (*p) {
                case '"':
                case '\\':
                    AppendGListByte(&data_00586da8.list, '\\');
                    break;
            }
            AppendGListByte(&data_00586da8.list, *p);
        }
        p++;
    }
}

#if VERSION >= VERSION_GC_2_7
static UInt8 *pragmaTextStart;
static int pragmaTextDepth;

void CPreprocess_EchoPragmaStart(const char *directive, const char *name)
{
    if (!copts.line_prepdump && data_00588470 && data_00586da8.list.size > 0)
        AppendGListName(&data_00586da8.list, "\r\n");
    AppendGListData(&data_00586da8.list, directive, strlen(directive));
    if (name)
        AppendGListData(&data_00586da8.list, name, strlen(name));
    pragmaTextStart = currentTextPosition;
    pragmaTextDepth = macro_expansion_depth;
}

void CPreprocess_EchoPragmaText(void)
{
    CError_ASSERT(239, pragmaTextStart);
    if (pragmaTextDepth == macro_expansion_depth)
        AppendGListData(&data_00586da8.list, pragmaTextStart, currentTextPosition - pragmaTextStart);
}
#endif

void CPreprocess_OutputPreprocessedText(void)
{
    UInt8 *tokenStart;
    short token;
#if VERSION >= VERSION_GC_1_3
    int innerToken;
    char startToken;
    char endToken;
    int depth;
    Boolean savedAsmPoundComment;
    Boolean savedCplusplus;

    startToken = 0;
    depth = 0;
#endif

    if (InitGList(&data_00586da8.list, 10000) != 0)
        CError_LongJump();
    data_00588470 = 0;
    data_00588523 = '\0';
    token = CPrepTokenizer_GetNextToken();
    while (token != 0) {
        if (data_00588470 != 0) {
            if (!copts.line_prepdump)
                AppendGListData(&data_00586da8.list, "\r\n", 2);
        } else if (data_00588523 != '\0') {
            AppendGListByte(&data_00586da8.list, ' ');
        }
        for (;;) {
#if VERSION >= VERSION_GC_1_3
            switch (innerToken = token) {
                case '(':
                case ')':
                case '{':
                case '}':
                    AppendGListByte(&data_00586da8.list, token);
                    if (data_0058852a) {
                        if (innerToken == startToken) {
                            depth++;
                        } else if (innerToken == endToken) {
                            if (--depth == 0) {
                                data_0058852a = 0;
                                data_005884fd = 0;
                                copts.cplusplus = savedCplusplus;
                                copts.asmpoundcomment = savedAsmPoundComment;
                            }
                        }
                    }
                    break;
#else
            switch (token) {
                case '{':
                    AppendGListByte(&data_00586da8.list, token);
                    break;
                case '}':
                    AppendGListByte(&data_00586da8.list, token);
                    break;
#endif
                case TK_FLOATCONST:
                case TK_INTCONST:
                    if (macro_expansion_depth > 0)
                        tokenStart = token_start;
                    else
                        tokenStart = (UInt8 *)data_00587fb0 + bufferedTokenPosition[-1].tokenoffset;
                    AppendGListData(&data_00586da8.list, tokenStart, currentTextPosition - tokenStart);
                    break;
                case TK_IDENTIFIER:
                    AppendGListData(&data_00586da8.list, data_00587fa0->name, strlen(data_00587fa0->name));
                    break;
                case TK_AUTO:
                    AppendGListData(&data_00586da8.list, "auto", 4);
                    break;
                case TK_REGISTER:
                    AppendGListData(&data_00586da8.list, "register", 8);
                    break;
                case TK_STATIC:
                    AppendGListData(&data_00586da8.list, "static", 6);
                    break;
                case TK_EXTERN:
                    AppendGListData(&data_00586da8.list, "extern", 6);
                    break;
                case TK_TYPEDEF:
                    AppendGListData(&data_00586da8.list, "typedef", 7);
                    break;
                case TK_INLINE:
                    AppendGListData(&data_00586da8.list, "inline", 6);
                    break;
                case TK_VOID:
                    AppendGListData(&data_00586da8.list, "void", 4);
                    break;
                case TK_CHAR:
                    AppendGListData(&data_00586da8.list, "char", 4);
                    break;
                case TK_SHORT:
                    AppendGListData(&data_00586da8.list, "short", 5);
                    break;
                case TK_INT:
                    AppendGListData(&data_00586da8.list, "int", 3);
                    break;
                case TK_LONG:
                    AppendGListData(&data_00586da8.list, "long", 4);
                    break;
                case TK_FLOAT:
                    AppendGListData(&data_00586da8.list, "float", 5);
                    break;
                case TK_DOUBLE:
                    AppendGListData(&data_00586da8.list, "double", 6);
                    break;
                case TK_SIGNED:
                    AppendGListData(&data_00586da8.list, "signed", 6);
                    break;
                case TK_UNSIGNED:
                    AppendGListData(&data_00586da8.list, "unsigned", 8);
                    break;
                case TK_STRUCT:
                    AppendGListData(&data_00586da8.list, "struct", 6);
                    break;
                case TK_UNION:
                    AppendGListData(&data_00586da8.list, "union", 5);
                    break;
                case TK_ENUM:
                    AppendGListData(&data_00586da8.list, "enum", 4);
                    break;
                case TK_CLASS:
                    AppendGListData(&data_00586da8.list, "class", 5);
                    break;
                case TK_CONST:
                    AppendGListData(&data_00586da8.list, "const", 5);
                    break;
                case TK_VOLATILE:
                    AppendGListData(&data_00586da8.list, "volatile", 8);
                    break;
                case TK_PASCAL:
                    AppendGListData(&data_00586da8.list, "pascal", 6);
                    break;
                case TK_UU_FAR:
                    AppendGListData(&data_00586da8.list, "__far", 5);
                    break;
                case TK_ONEWAY:
                    AppendGListData(&data_00586da8.list, "oneway", 6);
                    break;
                case TK_IN:
                    AppendGListData(&data_00586da8.list, "in", 2);
                    break;
                case TK_OUT:
                    AppendGListData(&data_00586da8.list, "out", 3);
                    break;
                case TK_INOUT:
                    AppendGListData(&data_00586da8.list, "inout", 5);
                    break;
                case TK_BYCOPY:
                    AppendGListData(&data_00586da8.list, "bycopy", 6);
                    break;
                case TK_BYREF:
                    AppendGListData(&data_00586da8.list, "byref", 5);
                    break;
                case TK_ASM:
                    AppendGListData(&data_00586da8.list, "asm", 3);
#if VERSION >= VERSION_GC_1_3
                    startToken = endToken = 0;
                    AppendGListByte(&data_00586da8.list, ' ');
                    token = CPrepTokenizer_GetNextToken();
                    if (token == TK_VOLATILE ||
                        (token == TK_IDENTIFIER && !strcmp(data_00587fa0->name, "__volatile__"))) {
                        AppendGListData(&data_00586da8.list, "volatile", 8);
                        token = CPrepTokenizer_GetNextToken();
                    }
                    if (token) {
                        if (token < ' ' || token > 255)
                            continue;
                        AppendGListByte(&data_00586da8.list, token);
                        if (token == '(') {
                            startToken = '(';
                            endToken = ')';
                        } else if (token == '{') {
                            startToken = '{';
                            endToken = '}';
                        } else {
                            continue;
                        }
                        data_0058852a = 1;
                        data_005884fd = 1;
                        depth = 1;
                        savedAsmPoundComment = copts.asmpoundcomment;
                        savedCplusplus = copts.cplusplus;
                        token = CPrepTokenizer_GetNextToken();
                        if (token == '"') {
                            AppendGListByte(&data_00586da8.list, token);
                            copts.cplusplus = 0;
                            copts.asmpoundcomment = 1;
                            break;
                        }
                        if (token != 0)
                            continue;
                    }
#endif
                    break;
                case TK_CASE:
                    AppendGListData(&data_00586da8.list, "case", 4);
                    break;
                case TK_DEFAULT:
                    AppendGListData(&data_00586da8.list, "default", 7);
                    break;
                case TK_IF:
                    AppendGListData(&data_00586da8.list, "if", 2);
                    break;
                case TK_ELSE:
                    AppendGListData(&data_00586da8.list, "else", 4);
                    break;
                case TK_SWITCH:
                    AppendGListData(&data_00586da8.list, "switch", 6);
                    break;
                case TK_WHILE:
                    AppendGListData(&data_00586da8.list, "while", 5);
                    break;
                case TK_DO:
                    AppendGListData(&data_00586da8.list, "do", 2);
                    break;
                case TK_FOR:
                    AppendGListData(&data_00586da8.list, "for", 3);
                    break;
                case TK_GOTO:
                    AppendGListData(&data_00586da8.list, "goto", 4);
                    break;
                case TK_CONTINUE:
                    AppendGListData(&data_00586da8.list, "continue", 8);
                    break;
                case TK_BREAK:
                    AppendGListData(&data_00586da8.list, "break", 5);
                    break;
                case TK_RETURN:
                    AppendGListData(&data_00586da8.list, "return", 6);
                    break;
                case TK_SIZEOF:
                    AppendGListData(&data_00586da8.list, "sizeof", 6);
                    break;
                case TK_CATCH:
                    AppendGListData(&data_00586da8.list, "catch", 5);
                    break;
                case TK_DELETE:
                    AppendGListData(&data_00586da8.list, "delete", 6);
                    break;
                case TK_FRIEND:
                    AppendGListData(&data_00586da8.list, "friend", 6);
                    break;
                case TK_NEW:
                    AppendGListData(&data_00586da8.list, "new", 3);
                    break;
                case TK_OPERATOR:
                    AppendGListData(&data_00586da8.list, "operator", 8);
                    break;
                case TK_PRIVATE:
                    AppendGListData(&data_00586da8.list, "private", 7);
                    break;
                case TK_PROTECTED:
                    AppendGListData(&data_00586da8.list, "protected", 9);
                    break;
                case TK_PUBLIC:
                    AppendGListData(&data_00586da8.list, "public", 6);
                    break;
                case TK_TEMPLATE:
                    AppendGListData(&data_00586da8.list, "template", 8);
                    break;
                case TK_THIS:
                    AppendGListData(&data_00586da8.list, "this", 4);
                    break;
                case TK_THROW:
                    AppendGListData(&data_00586da8.list, "throw", 5);
                    break;
                case TK_TRY:
                    AppendGListData(&data_00586da8.list, "try", 3);
                    break;
                case TK_VIRTUAL:
                    AppendGListData(&data_00586da8.list, "virtual", 7);
                    break;
                case TK_INHERITED:
                    AppendGListData(&data_00586da8.list, "inherited", 9);
                    break;
                case TK_CONST_CAST:
                    AppendGListData(&data_00586da8.list, "const_cast", 10);
                    break;
                case TK_DYNAMIC_CAST:
                    AppendGListData(&data_00586da8.list, "dynamic_cast", 12);
                    break;
                case TK_EXPLICIT:
                    AppendGListData(&data_00586da8.list, "explicit", 8);
                    break;
                case TK_MUTABLE:
                    AppendGListData(&data_00586da8.list, "mutable", 7);
                    break;
                case TK_NAMESPACE:
                    AppendGListData(&data_00586da8.list, "namespace", 9);
                    break;
                case TK_REINTERPRET_CAST:
                    AppendGListData(&data_00586da8.list, "reinterpret_cast", 16);
                    break;
                case TK_STATIC_CAST:
                    AppendGListData(&data_00586da8.list, "static_cast", 11);
                    break;
                case TK_USING:
                    AppendGListData(&data_00586da8.list, "using", 5);
                    break;
                case TK_WCHAR_T:
                    AppendGListData(&data_00586da8.list, "wchar_t", 7);
                    break;
                case TK_TYPENAME:
                    AppendGListData(&data_00586da8.list, "typename", 8);
                    break;
                case TK_TRUE:
                    AppendGListData(&data_00586da8.list, "true", 4);
                    break;
                case TK_FALSE:
                    AppendGListData(&data_00586da8.list, "false", 5);
                    break;
                case TK_TYPEID:
                    AppendGListData(&data_00586da8.list, "typeid", 6);
                    break;
                case TK_EXPORT:
                    AppendGListData(&data_00586da8.list, "export", 6);
                    break;
                case TK_UU_STDCALL:
                    AppendGListData(&data_00586da8.list, "__stdcall", 9);
                    break;
                case TK_UU_CDECL:
                    AppendGListData(&data_00586da8.list, "__cdecl", 7);
                    break;
                case TK_UU_FASTCALL:
                    AppendGListData(&data_00586da8.list, "__fastcall", 10);
                    break;
#if VERSION < VERSION_GC_1_3
                case TK_UU_FLOATCALL:
                    AppendGListData(&data_00586da8.list, "__floatcall", 11);
                    break;
#endif
                case TK_UU_DECLSPEC:
                    AppendGListData(&data_00586da8.list, "__declspec", 10);
                    break;
                case TK_MULT_ASSIGN:
                    AppendGListData(&data_00586da8.list, "*=", 2);
                    break;
                case TK_DIV_ASSIGN:
                    AppendGListData(&data_00586da8.list, "/=", 2);
                    break;
                case TK_MOD_ASSIGN:
                    AppendGListData(&data_00586da8.list, "%=", 2);
                    break;
                case TK_ADD_ASSIGN:
                    AppendGListData(&data_00586da8.list, "+=", 2);
                    break;
                case TK_SUB_ASSIGN:
                    AppendGListData(&data_00586da8.list, "-=", 2);
                    break;
                case TK_SHL_ASSIGN:
                    AppendGListData(&data_00586da8.list, "<<=", 3);
                    break;
                case TK_SHR_ASSIGN:
                    AppendGListData(&data_00586da8.list, ">>=", 3);
                    break;
                case TK_AND_ASSIGN:
                    AppendGListData(&data_00586da8.list, "&=", 2);
                    break;
                case TK_XOR_ASSIGN:
                    AppendGListData(&data_00586da8.list, "^=", 2);
                    break;
                case TK_OR_ASSIGN:
                    AppendGListData(&data_00586da8.list, "|=", 2);
                    break;
                case TK_LOGICAL_OR:
                    AppendGListData(&data_00586da8.list, "||", 2);
                    break;
                case TK_LOGICAL_AND:
                    AppendGListData(&data_00586da8.list, "&&", 2);
                    break;
                case TK_LOGICAL_EQ:
                    AppendGListData(&data_00586da8.list, "==", 2);
                    break;
                case TK_LOGICAL_NE:
                    AppendGListData(&data_00586da8.list, "!=", 2);
                    break;
                case TK_LESS_EQUAL:
                    AppendGListData(&data_00586da8.list, "<=", 2);
                    break;
                case TK_GREATER_EQUAL:
                    AppendGListData(&data_00586da8.list, ">=", 2);
                    break;
                case TK_SHL:
                    AppendGListData(&data_00586da8.list, "<<", 2);
                    break;
                case TK_SHR:
                    AppendGListData(&data_00586da8.list, ">>", 2);
                    break;
                case TK_INCREMENT:
                    AppendGListData(&data_00586da8.list, "++", 2);
                    break;
                case TK_DECREMENT:
                    AppendGListData(&data_00586da8.list, "--", 2);
                    break;
                case TK_ARROW:
                    AppendGListData(&data_00586da8.list, "->", 2);
                    break;
                case TK_ELLIPSIS:
                    AppendGListData(&data_00586da8.list, "...", 3);
                    break;
                case TK_DOT_STAR:
                    AppendGListData(&data_00586da8.list, ".*", 2);
                    break;
                case TK_ARROW_STAR:
                    AppendGListData(&data_00586da8.list, "->*", 3);
                    break;
                case TK_COLON_COLON:
                    AppendGListData(&data_00586da8.list, "::", 2);
                    break;
                case TK_AT_INTERFACE:
                    AppendGListData(&data_00586da8.list, "@interface", 10);
                    break;
                case TK_AT_IMPLEMENTATION:
                    AppendGListData(&data_00586da8.list, "@implementation", 15);
                    break;
                case TK_AT_PROTOCOL:
                    AppendGListData(&data_00586da8.list, "@protocol", 9);
                    break;
                case TK_AT_END:
                    AppendGListData(&data_00586da8.list, "@end", 4);
                    break;
                case TK_AT_PRIVATE:
                    AppendGListData(&data_00586da8.list, "@private", 8);
                    break;
                case TK_AT_PROTECTED:
                    AppendGListData(&data_00586da8.list, "@protected", 10);
                    break;
                case TK_AT_PUBLIC:
                    AppendGListData(&data_00586da8.list, "@public", 7);
                    break;
                case TK_AT_CLASS:
                    AppendGListData(&data_00586da8.list, "@class", 6);
                    break;
                case TK_AT_SELECTOR:
                    AppendGListData(&data_00586da8.list, "@selector", 9);
                    break;
                case TK_AT_ENCODE:
                    AppendGListData(&data_00586da8.list, "@encode", 7);
                    break;
                case TK_AT_DEFS:
                    AppendGListData(&data_00586da8.list, "@defs", 5);
                    break;
                case TK_SELF:
                    AppendGListData(&data_00586da8.list, "self", 4);
                    break;
                case TK_SUPER:
                    AppendGListData(&data_00586da8.list, "super", 5);
                    break;
                case TK_BOOL:
                    if (copts.cplusplus == '\0' && copts.c9x)
                        AppendGListData(&data_00586da8.list, "_Bool", 5);
                    else
                        AppendGListData(&data_00586da8.list, "bool", 4);
                    break;
                case TK_RESTRICT:
                    if (copts.c9x)
                        AppendGListData(&data_00586da8.list, "restrict", 8);
                    else
                        AppendGListData(&data_00586da8.list, "__restrict", 10);
                    break;
#if VERSION >= VERSION_GC_1_3
                case TK_UNK_115:
                    AppendGListData(&data_00586da8.list, "__vec2x32float__", 16);
                    break;
#endif
                case TK_UU_VECTOR:
                    AppendGListData(&data_00586da8.list, "__vector", 8);
                    break;
#if VERSION >= VERSION_GC_1_3
                case TK_UU_TYPEOF_UU:
                    AppendGListData(&data_00586da8.list, "__typeof__", 10);
                    break;
#endif
                case TK_UU_ATTRIBUTE:
                    AppendGListData(&data_00586da8.list, "__attribute__", 13);
                    break;
#if VERSION >= VERSION_GC_1_3
                case TK_UU_ALIGNOF_UU:
                    AppendGListData(&data_00586da8.list, "__alignof__", 11);
                    break;
#endif
                case TK_UU_UUIDOF:
                    AppendGListData(&data_00586da8.list, "__uuidof", 8);
                    break;
                case TK__COMPLEX:
                    AppendGListData(&data_00586da8.list, "_Complex", 8);
                    break;
                case TK__IMAGINARY:
                    AppendGListData(&data_00586da8.list, "_Imaginary", 10);
                    break;
                case TK_STRING:
                    if (data_005882de != 0) {
                        AppendGListData(&data_00586da8.list, "\"\\p", 3);
                        append_escaped_text((const UInt8 *)string_token_data + 1,
                                            token_value_kind_or_string_length - 1);
                    } else {
                        AppendGListByte(&data_00586da8.list, '"');
                        append_escaped_text((const UInt8 *)string_token_data, token_value_kind_or_string_length - 1);
                    }
                    AppendGListByte(&data_00586da8.list, '"');
                    break;
                case TK_STRING_WIDE:
                    AppendGListData(&data_00586da8.list, "L\"", 2);
                    output_escaped_wide_chars((UInt16 *)string_token_data,
                                              token_value_kind_or_string_length / stwchar.size - 1);
                    AppendGListByte(&data_00586da8.list, '"');
                    break;
                default:
                    if (' ' <= token && token <= 0xff)
                        AppendGListByte(&data_00586da8.list, token);
                    else
                        CError_FATAL(CPREPROCESS_ASSERT_LINE);
                    break;
            }
            break;
        }
        CPrep_ResetBufferedTokenPosition();
        data_00588470 = 0;
        data_00588523 = '\0';
        token = CPrepTokenizer_GetNextToken();
    }
    AppendGListByte(&data_00586da8.list, '\0');
    COS_ResizeHandle(data_00586da8.handle, data_00586da8.list.size);
}
