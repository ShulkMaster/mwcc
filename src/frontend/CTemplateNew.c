#define CERROR_FILE "CTemplateNew.c"
#include "compiler/common.h"
#include "compiler/CTemplateNew.h"
#include "compiler/enode.h"
#include "compiler/objects.h"
#include "compiler/scopes.h"
#include "compiler/types.h"
#include "compiler/CBrowse.h"
#include "compiler/CDecl.h"
#include "compiler/CError.h"
#include "compiler/CExpr.h"
#include "compiler/CExpr2.h"
#include "compiler/CFunc.h"
#include "compiler/CInit.h"
#include "compiler/CMangler.h"
#include "compiler/CPrepTokenizer.h"
#include "compiler/CTemplateFunc.h"
#include "compiler/CodeGen.h"
#include <string.h>
#include "version.h"

#if VERSION >= VERSION_GC_1_3
#define ASSERT_LINE(old, current) (current)
#define IS_MEMBER_FUNCTION(obj) ((obj)->type->type == TYPEFUNC && (obj)->datatype != DALIAS)
#define INSTANTIATE_MEMBERS(templ, inst, flag) instantiate_members(inst, flag)
#else
#define ASSERT_LINE(old, current) (old)
#define IS_MEMBER_FUNCTION(obj) ((obj)->type->type == TYPEFUNC)
#define INSTANTIATE_MEMBERS(templ, inst, flag) instantiate_members(templ, inst, flag)
#endif

char template_recordbrowseinfo;

#if VERSION >= VERSION_GC_1_3
#define PARSE_DIRECT_FUNC_DECL(di) (tk = CPrepTokenizer_GetNextToken(), CDecl_ParseDirectFuncDecl(di))
#else
#define PARSE_DIRECT_FUNC_DECL(di) CDecl_ParseDirectFuncDecl(di)
#endif

static jmp_buf template_declaration_jmpbuf;
static Boolean data_00582108;

#define CTEMPL_RECORDSOURCE(templ, startOffset)                                                                        \
    do {                                                                                                               \
        save = template_recordbrowseinfo;                                                                              \
        template_recordbrowseinfo = 1;                                                                                 \
        CPrep_GetBrowseFilePosition(&file, &offset);                                                                   \
        template_recordbrowseinfo = save;                                                                              \
        if (file && *(startOffset) >= 0 && offset > *(startOffset)) {                                                  \
            (templ)->srcfile = file;                                                                                   \
            (templ)->startoffset = *(startOffset);                                                                     \
            (templ)->endoffset = offset + 1;                                                                           \
            if (cprep_cu[0xeb] && file->recordbrowseinfo)                                                              \
                write_template_function_browse_record(templ);                                                          \
        }                                                                                                              \
    } while (0)
#define CTEMPL_DECLARE(di, params)                                                                                     \
    do {                                                                                                               \
        templ = galloc(sizeof(TemplateFunction));                                                                      \
        memclrw(templ, sizeof(TemplateFunction));                                                                      \
        templ->next = templateFunctions;                                                                               \
        templateFunctions = templ;                                                                                     \
        templ->params = params;                                                                                        \
        templ->name = (di).name;                                                                                       \
        templ->deftoken = declaration_token;                                                                           \
        obj = CParser_NewFunctionObject(NULL);                                                                         \
        obj->name = (di).name;                                                                                         \
        obj->u.func.linkname = CParser_GetUniqueName();                                                                \
        obj->type = (di).thetype;                                                                                      \
        obj->qual = (di).qual | Q_MANGLE_NAME;                                                                         \
        obj->sclass = (di).storageclass;                                                                               \
        TYPE_FUNC(obj->type)->flags |= 0x400;                                                                          \
        obj->u.templateFunction = templ;                                                                               \
        if ((di).qual & Q_INLINE)                                                                                      \
            obj->sclass = 0x102;                                                                                       \
        templ->tfunc = obj;                                                                                            \
        CScope_AddObject(cscope_current, (di).name, (ObjBase *)obj);                                                   \
    } while (0)

#if VERSION < VERSION_GC_1_3
static Type *FindInst(TemplClass **templ, TemplArg **inst_args);
#endif

#if VERSION >= VERSION_GC_1_3
static inline Boolean CTempl_GenMemberInstance(TemplClassInst *inst, Object *object, Boolean flag)
{
    TemplateMember *member;
    Object *parent = ((ObjectTemplated *)object)->parent;

    for (member = CTemplateClass_ResolveRelatedClass(inst->templ)->members; member; member = member->next) {
        if (member->object == parent) {
            CTemplateNew_CompileObject(inst->templ, inst, member, object, flag);
            return 1;
        }
    }
    if (flag)
        CError_Warning(ERR_CANNOT_INSTANTIATE, object);
    return 0;
}

#define GEN_MEMBER_FUNCTION_INSTANCE CTempl_GenMemberInstance
#define GEN_MEMBER_DATA_INSTANCE CTempl_GenMemberInstance
#else
static inline char CTempl_GenMemberFunctionInstance(TemplClassInst *inst, Object *object, char flag)
{
    Object *parent;
    TemplClass *templ;
    TemplateMember *member;
    char result;
    templ = inst->templ;
    parent = ((ObjectTemplated *)object)->parent;
    member = CTemplateClass_ResolveRelatedClass(templ)->members;
    while ((int)member != 0) {
        if (member->object == parent) {
            CTemplateNew_CompileObject(templ, inst, member, object, flag);
            return 1;
        }
        member = member->next;
    }
    if (flag != 0) {
        CError_Warning(ERR_CANNOT_INSTANTIATE, object);
    }
    result = 0;
    return result;
}

static inline char CTempl_GenMemberDataInstance(TemplClassInst *inst, Object *object, char flag)
{
    TemplClass *templ;
    Object *parent;
    TemplateMember *member;
    char result;
    templ = inst->templ;
    parent = ((ObjectTemplated *)object)->parent;
    member = CTemplateClass_ResolveRelatedClass(templ)->members;
    while ((int)member != 0) {
        if (member->object == parent) {
            CTemplateNew_CompileObject(templ, inst, member, object, flag);
            return 1;
        }
        member = member->next;
    }
    if (flag != 0) {
        CError_Warning(ERR_CANNOT_INSTANTIATE, object);
    }
    result = 0;
    return result;
}

#define GEN_MEMBER_FUNCTION_INSTANCE CTempl_GenMemberFunctionInstance
#define GEN_MEMBER_DATA_INSTANCE CTempl_GenMemberDataInstance
#endif

static inline HashNameNode *CTempl_FindConversion(TypeClass *tclass, Type *type, UInt32 qual)
{
    CScopeObjectIterator iter;
    Object *obj;

    qual &= Q_CV;
    CScope_InitObjectIterator(&iter, tclass->nspace);
    for (;;) {
        if (!(obj = CScope_NextObjectIteratorObject(&iter)))
            return NULL;
        if (obj->type->type == TYPEFUNC && (TYPE_FUNC(obj->type)->flags & FUNC_CONVERSION) &&
            (TYPE_FUNC(obj->type)->qual & Q_CV) == qual && iscpp_typeequal(TYPE_FUNC(obj->type)->functype, type))
            return obj->name;
    }
}

#if VERSION >= VERSION_GC_1_3
static inline UInt8 CTempl_GetTemplateNestIndex(NameSpace *nspace)
{
    UInt8 count = 0;

    while (nspace) {
        if (nspace->theclass && (nspace->theclass->flags & (CLASS_IS_TEMPL | CLASS_IS_TEMPL_INST)))
            count++;
        nspace = nspace->parent;
    }
    return count;
}
#endif

static inline void CTempl_PushScope(TemplateScopeState *stack, TypeClass *tclass)
{
#if VERSION < VERSION_GC_1_3
    CError_ASSERT(734, !stack->linkedNamespace);
    stack->scope->parent = tclass->nspace->parent;
    tclass->nspace->parent = stack->scope;
    stack->linkedNamespace = tclass->nspace;
#endif
    cscope_current = tclass->nspace;
}

void CTemplateNew_Reset(void)
{
    ctempl_curinstance = NULL;
    class_template_list = NULL;
    templateFunctions = NULL;
    ctempl_instdepth = 0;
    data_00582108 = 0;
    return;
}

void fn_004f0000(void)
{
    return;
}

void skip_balanced_angle_tokens(void)
{
    struct {
        char ch;
        char flag;
    } stack[256];
    int i;

    stack[0].ch = '>';
    stack[0].flag = 1;
    i = 0;
    for (;;) {
        tk = CPrepTokenizer_GetNextToken();
        switch (tk) {
            case ';':
            case '=':
            case '{':
            case '}':
                longjmp(template_declaration_jmpbuf, 1);
                break;
        }
        switch (tk) {
            case '<':
                if (stack[i].flag != 0) {
                    if (i >= 0xff)
                        longjmp(template_declaration_jmpbuf, 1);
                    i++;
                    stack[i].ch = '>';
                    stack[i].flag = 1;
                }
                break;
            case '(':
                if (i >= 0xff)
                    longjmp(template_declaration_jmpbuf, 1);
                i++;
                stack[i].ch = ')';
                stack[i].flag = 0;
                break;
            case '[':
                if (i >= 0xff)
                    longjmp(template_declaration_jmpbuf, 1);
                i++;
                stack[i].ch = ']';
                stack[i].flag = 0;
                break;
            case '>':
                if (stack[i].flag == 0)
                    break;
            case ')':
            case ']':
                if (tk != stack[i].ch)
                    longjmp(template_declaration_jmpbuf, 1);
                i--;
                if (i < 0)
                    return;
                break;
        }
    }
}

ENode *parse_non_type_template_argument(Type *targetType, unsigned int qualifiers)
{
    ENode *expr;
    ENode *copy;
    non_type_template_argument_mode = 1;
#if VERSION >= VERSION_GC_1_3
    if (!copts.old_argmatch)
        expr = assignment_expression();
    else
        expr = conv_assignment_expression();
#else
    expr = conv_assignment_expression();
#endif
    non_type_template_argument_mode = 0;
    if (targetType != NULL && !CTemplTool_IsTemplateArgumentDependentType(targetType) &&
        expr->rtype->type != TYPETEMPLDEPEXPR) {
        expr = argumentpromotion(expr, targetType, qualifiers, 1);
        if (targetType->type == TYPEPOINTER) {
            if (expr->type == ETYPCON && expr->data.monadic->type == EINTCONST) {
                expr = expr->data.monadic;
            }
            if (expr->type == EINTCONST) {
                expr->rtype = targetType;
            }
        }
    }
    if (expr->rtype->type != TYPETEMPLDEPEXPR) {
#if VERSION >= VERSION_GC_1_3
        if (!copts.old_argmatch)
            expr = CExpr_GeneratePointerAndRewriteConst(expr);
#endif
        switch (expr->type) {
            case EOBJREF:
                if (TEMPL_ARG_HAS_INTERNAL_LINKAGE(expr->data.objref)) {
                    CError_ReportError(ERR_TEMPLATE_NON_TYPE_ARGUMENT_OBJECTS_SHALL);
                }
                break;
            case EINTCONST:
#if VERSION < VERSION_GC_1_3
            case EOBJLIST:
#endif
                break;
#if VERSION >= VERSION_GC_1_3
            case EOBJLIST:
                CError_ReportError(ERR_AMBIGUOUS_ACCESS_OVERLOADED_FUNCTION);
                expr = nullnode();
                break;
#endif
            default:
                CError_ReportError(ERR_ILLEGAL_NON_TYPE_TEMPLATE_ARGUMENT);
                expr = nullnode();
                break;
        }
        copy = galloc(sizeof(ENode));
        *copy = *expr;
        return copy;
    }
    return fn_00513040(expr, 1);
}

#if VERSION >= VERSION_GC_1_3
static Type *parse_template_template_argument(TemplParam *parameter)
{
    NameResult lookup;

    if ((tk != TK_IDENTIFIER && tk != TK_COLON_COLON) || !CScope_ParseDeclName(&lookup) || lookup.type == NULL) {
        CError_ReportError(ERR_DECLARATION_SYNTAX_ERROR);
        tk = CPrepTokenizer_GetNextToken();
        return NULL;
    }
    if (lookup.type->type == TYPECLASS && (TYPE_CLASS(lookup.type)->flags & CLASS_IS_TEMPL) != 0) {
        if (parameter != NULL &&
            !CTemplTool_EqualParams(parameter->data.templparam.plist, ((TemplClass *)lookup.type)->templ__params, 0)) {
            CError_ReportError(ERR_TEMPLATE_PARAMETER_MISMATCH);
            tk = CPrepTokenizer_GetNextToken();
            return NULL;
        }
    } else if (!CTemplTool_IsTemplateArgumentDependentType(lookup.type)) {
        CError_ReportError(ERR_ILLEGAL_TYPE);
    }
    tk = CPrepTokenizer_GetNextToken();
    return lookup.type;
}

static inline Type *parse_template_type_argument(UInt32 *qual)
{
    DeclInfo declaration;

    memclrw(&declaration, sizeof(declaration));
    CParser_GetDeclSpecs(&declaration, 0);
    if (declaration.storageclass != 0)
        CError_ReportError(ERR_ILLEGAL_STORAGE_CLASS);
    if (declaration.missingTypeSpecifier != 0)
        CError_ReportError(ERR_DECLARATION_SYNTAX_ERROR);
    CError_ReportIllegalFlags(declaration.qual & ~(Q_CV | Q_PASCAL | Q_REFERENCE | Q_ALIGNED_MASK));
    scandeclarator(&declaration);
    if (declaration.name != NULL)
        CError_ReportError(ERR_DECLARATION_SYNTAX_ERROR);
    CTemplTool_CheckTemplArgType(declaration.thetype);
    *qual = declaration.qual;
    return declaration.thetype;
}
#endif

TemplParam *parse_template_parameter(NameSpace *owner, TemplParam *value, short memberValue, UInt8 memberByte)
{
    TemplParam *declaration;
    DeclInfo parsed;
#if VERSION >= VERSION_GC_1_3
    SInt32 savedState;
    short startToken;
#else
    DeclInfo initializerState;
#endif

    declaration = (TemplParam *)galloc(sizeof(TemplParam));
    memclrw(declaration, sizeof(*declaration));
    declaration->pid.index = memberValue;
    declaration->pid.nindex = memberByte;
#if VERSION >= VERSION_GC_1_3
    CPrep_GetBufferedTokenPosition(&savedState);
    startToken = tk;
#endif
    switch (tk) {
        case TK_CLASS:
        case TK_TYPENAME:
            tk = CPrepTokenizer_GetNextToken();
            if (tk == TK_IDENTIFIER) {
                declaration->name = data_00587fa0;
                tk = CPrepTokenizer_GetNextToken();
            }
#if VERSION >= VERSION_GC_1_3
            switch (tk) {
                case ',':
                case '>':
                    break;
                case '=':
                    tk = CPrepTokenizer_GetNextToken();
                    declaration->data.typeparam.type = parse_template_type_argument(&declaration->data.typeparam.qual);
                    break;
                default:
                    declaration->name = NULL;
                    CPrep_SetBufferedTokenPosition(&savedState);
                    tk = startToken;
                    goto nontype;
            }
            declaration->pid.type = TPT_TYPE;
#else
            if (tk == '=') {
                tk = CPrepTokenizer_GetNextToken();
                memclrw(&initializerState, sizeof(initializerState));
                CParser_GetDeclSpecs((DeclInfo *)&initializerState, '\0');
                if (initializerState.missingTypeSpecifier != '\0') {
                    CError_ReportError(ERR_DECLARATION_SYNTAX_ERROR);
                }
                if (initializerState.storageclass != 0) {
                    CError_ReportError(ERR_ILLEGAL_STORAGE_CLASS);
                }
                CError_ReportIllegalFlags(initializerState.qual & ~(Q_CV | Q_PASCAL | Q_REFERENCE | Q_ALIGNED_MASK));
                scandeclarator(&initializerState);
                declaration->data.typeparam.type = initializerState.thetype;
                declaration->data.typeparam.qual = initializerState.qual,
                declaration->data.typeparam.isTypeDependent =
                    CTemplTool_IsTemplateArgumentDependentType(initializerState.thetype);
            }
            declaration->pid.type = 1;
#endif
            break;
        case TK_TEMPLATE:
#if VERSION >= VERSION_GC_1_3
            if ((tk = CPrepTokenizer_GetNextToken()) != '<') {
                CError_ReportError(ERR_LESS_EXPECTED);
                return NULL;
            }
            tk = CPrepTokenizer_GetNextToken();
            declaration->data.templparam.plist = parse_template_parameter_list(owner, 0);
            if (tk == '>')
                tk = CPrepTokenizer_GetNextToken();
            else
                CError_ReportError(ERR_GREATER_EXPECTED);
            if (tk == TK_CLASS)
                tk = CPrepTokenizer_GetNextToken();
            else
                CError_ReportError(ERR_DECLARATION_SYNTAX_ERROR);
            if (tk == TK_IDENTIFIER) {
                declaration->name = data_00587fa0;
                tk = CPrepTokenizer_GetNextToken();
            }
            if (tk == '=') {
                tk = CPrepTokenizer_GetNextToken();
                declaration->data.templparam.defaultarg = parse_template_template_argument(declaration);
            }
            declaration->pid.type = TPT_TEMPLATE;
            break;
#else
            CError_ReportError(ERR_UNIMPLEMENTED_C_FEATURE);
            return NULL;
#endif
        default:
#if VERSION >= VERSION_GC_1_3
        nontype:
#endif
            memclrw(&parsed, sizeof(parsed));
            CParser_GetDeclSpecs((DeclInfo *)&parsed, '\0');
            if (parsed.storageclass != 0) {
                CError_ReportError(ERR_ILLEGAL_STORAGE_CLASS);
            }
            CError_ReportIllegalFlags(parsed.qual & ~(Q_CV | Q_PASCAL | Q_REFERENCE | Q_ALIGNED_MASK));
            scandeclarator(&parsed);
            switch ((char)parsed.thetype->type) {
#if VERSION >= VERSION_GC_1_3
                case TYPEARRAY:
                    parsed.thetype = CDecl_NewPointerType(TPTR_TARGET(parsed.thetype));
                    break;
                case TYPEFUNC:
                    parsed.thetype = CDecl_NewPointerType(parsed.thetype);
                    break;
#endif
                case TYPEINT:
                case TYPEENUM:
                case TYPETEMPLATE:
                case TYPEPOINTER:
#if VERSION < VERSION_GC_1_3
                case TYPEARRAY:
#endif
                    break;
                case TYPEMEMBERPOINTER:
                    CError_ReportError(ERR_UNIMPLEMENTED_C_FEATURE);
                    parsed.thetype = (Type *)&stsignedint;
                    break;
                default:
                    CError_ReportError(ERR_ILLEGAL_TEMPLATE_DECLARATION);
                    parsed.thetype = (Type *)&stsignedint;
                    break;
            }
#if VERSION >= VERSION_GC_1_3
            parsed.thetype = CParser_RemoveTopMostQualifiers(parsed.thetype, &parsed.qual);
#endif
            declaration->name = parsed.name;
            declaration->data.paramdecl.type = parsed.thetype;
            declaration->data.paramdecl.qual = parsed.qual;
            if (tk == '=') {
                tk = CPrepTokenizer_GetNextToken();
                declaration->data.paramdecl.defaultarg = parse_non_type_template_argument(parsed.thetype, parsed.qual);
            }
#if VERSION >= VERSION_GC_1_3
            declaration->pid.type = TPT_NONTYPE;
#endif
            break;
    }
    if (declaration->name != NULL) {
        CTemplTool_InsertTemplateParameter(owner, declaration);
    }
    return declaration;
}

TemplParam *parse_template_parameter_list(NameSpace *parserState, unsigned char mode)
{
    TemplParam **tail;
    TemplParam *argument;
    TemplParam *previous;
    short index;
    TemplParam *arguments;

    arguments = NULL;
    index = 0;
    tail = &arguments;
    for (;;) {
        argument = parse_template_parameter(parserState, arguments, index, mode);
        if (argument == NULL)
            break;
        if (argument->name != NULL) {
            for (previous = arguments; previous != NULL; previous = previous->next) {
                if (previous->name == argument->name) {
                    CError_ReportError(ERR_IDENTIFIER_REDECLARED, argument->name->name);
                }
            }
        }
        *tail = argument;
        tail = &argument->next;
        if (tk != ',')
            break;
        tk = CPrepTokenizer_GetNextToken();
        index = index + 1;
    }
    if (arguments == NULL) {
        CError_ReportError(ERR_ILLEGAL_TEMPLATE_DECLARATION);
    }
    return arguments;
}

TemplArg *CTemplateNew_ParseTemplateArguments(TemplParam *parameter, char useGlobalAllocator)
{
    TemplArg *head;
    TemplArg *tail;
    SInt16 index;
#if VERSION >= VERSION_GC_1_3
    Type *type;
    UInt32 qual;
    Boolean isTemplate;
#else
    char argumentKind;
    DeclInfo declaration;
#endif

    if (tk != '<') {
        CError_ReportError(ERR_LESS_EXPECTED);
        return NULL;
    }
    tk = CPrepTokenizer_GetNextToken();
    if (tk == '>')
        return NULL;
    head = NULL;
    index = 0;
    do {
        if (useGlobalAllocator) {
            if (head != NULL) {
                tail->next = galloc(sizeof(*tail));
                tail = tail->next;
            } else {
                tail = galloc(sizeof(*tail));
                head = tail;
            }
        } else {
            if (head != NULL) {
                tail->next = lalloc(sizeof(*tail));
                tail = tail->next;
            } else {
                tail = galloc(sizeof(*tail));
                head = tail;
            }
        }
        tail->next = NULL;
        if (parameter == NULL) {
            tail->pid.index = index;
            tail->pid.nindex = 0;
#if VERSION >= VERSION_GC_1_3
            if ((type = CParser_ParseTypeID(&qual, &isTemplate))) {
                if (isTemplate) {
                    tail->data.ttargtype = type;
                    tail->pid.type = TPT_TEMPLATE;
                } else {
                    tail->data.typeparam.type = type;
                    tail->data.typeparam.qual = qual;
                    tail->pid.type = TPT_TYPE;
                }
            } else {
                tail->data.paramdecl.expr = parse_non_type_template_argument(NULL, 0);
                tail->pid.type = TPT_NONTYPE;
            }
#else
            argumentKind = isdeclaration(1, 1, 0, 0);
            tail->pid.type = argumentKind;
#endif
        } else {
            tail->pid = parameter->pid;
#if VERSION >= VERSION_GC_1_3
            switch (tail->pid.type) {
                case TPT_TYPE:
                    tail->data.typeparam.type = parse_template_type_argument(&tail->data.typeparam.qual);
                    break;
                case TPT_NONTYPE:
                    tail->data.paramdecl.expr = parse_non_type_template_argument(NULL, 0);
                    break;
                case TPT_TEMPLATE:
                    if (!(tail->data.ttargtype = parse_template_template_argument(parameter)))
                        return NULL;
                    break;
                default:
                    CError_FATAL(674);
            }
#else
            argumentKind = parameter->pid.type;
#endif
            parameter = parameter->next;
        }
#if VERSION < VERSION_GC_1_3
        if (argumentKind != 0) {
            memclrw(&declaration, sizeof(declaration));
            CParser_GetDeclSpecs(&declaration, 0);
            if (declaration.storageclass != 0)
                CError_ReportError(ERR_ILLEGAL_STORAGE_CLASS);
            CError_ReportIllegalFlags(declaration.qual & ~(Q_CV | Q_PASCAL | Q_REFERENCE | Q_ALIGNED_MASK));
            scandeclarator(&declaration);
            if (declaration.name != NULL)
                CError_ReportError(ERR_DECLARATION_SYNTAX_ERROR);
            CTemplTool_CheckTemplArgType(declaration.thetype);
            tail->data.typeparam.type = declaration.thetype;
            tail->data.typeparam.qual = declaration.qual;
        } else {
            tail->data.paramdecl.expr = parse_non_type_template_argument(NULL, 0);
        }
#endif
        if (tk == '>')
            return head;
        if (tk != ',') {
            CError_ReportError(ERR_COMMA_EXPECTED);
            return NULL;
        }
        tk = CPrepTokenizer_GetNextToken();
        index++;
    } while (1);
}

TemplArg *parse_template_arguments(TemplClass **classType, TemplArg **result)
{
    TemplArg *argument;
    TemplParam *parameter;
    TemplArg **tail;
    Type *substituted;
    short token;
    TemplParam *parameters;
    TemplArg *arguments;
    DeclInfo parse;
    unsigned int substitutionInfo;
    TypeDeduce context;
    TypeDeduce defaultContext;
    parameters = (*classType)->templ__params;
    *result = NULL;
    if (tk != '<') {
        CError_ReportError(ERR_LESS_EXPECTED);
        return NULL;
    }
    token = CPrepTokenizer_GetNextToken();
    arguments = NULL;
    tk = token;
    parameter = parameters;
    tail = &arguments;
    for (; parameter != NULL; parameter = parameter->next) {
        argument = (TemplArg *)galloc(sizeof(*argument));
        memclrw(argument, sizeof(*argument));
        *tail = argument;
        tail = &argument->next;
        argument->pid = parameter->pid;
        if (tk != '>') {
            if (argument->pid.type != 0) {
                memclrw(&parse, sizeof(parse));
                CParser_GetDeclSpecs(&parse, 0);
                if (parse.storageclass != 0) {
                    CError_ReportError(ERR_ILLEGAL_STORAGE_CLASS);
                }
                if (parse.missingTypeSpecifier != 0) {
                    CError_ReportError(ERR_DECLARATION_SYNTAX_ERROR);
                }
                CError_ReportIllegalFlags(parse.qual & ~(Q_CV | Q_PASCAL | Q_REFERENCE | Q_ALIGNED_MASK));
                scandeclarator(&parse);
                if (parse.name != NULL) {
                    CError_ReportError(ERR_DECLARATION_SYNTAX_ERROR);
                }
                CTemplTool_CheckTemplArgType(parse.thetype);
                argument->data.typeparam.type = parse.thetype;
                argument->data.typeparam.qual = parse.qual;
            } else if (CTemplTool_IsTemplateArgumentDependentType(parameter->data.paramdecl.type) != 0) {
                substituted = CTemplTool_DeduceArgDepType(arguments, (TypeTemplDep *)parameter->data.paramdecl.type,
                                                          parameter->data.paramdecl.qual, &substitutionInfo);
                argument->data.paramdecl.expr = parse_non_type_template_argument(substituted, substitutionInfo);
            } else {
                argument->data.paramdecl.expr =
                    parse_non_type_template_argument(parameter->data.paramdecl.type, parameter->data.paramdecl.qual);
            }
            if (tk == '>') {
                continue;
            }
            if (tk != ',') {
                CError_ReportError(ERR_ILLEGAL_TEMPLATE_ARGUMENTS);
                return NULL;
            }
            tk = CPrepTokenizer_GetNextToken();
            if (tk != '>') {
                continue;
            }
            CError_ReportError(ERR_ILLEGAL_TEMPLATE_ARGUMENTS);
            return NULL;
        }
        if (argument->pid.type != 0) {
            if (parameter->data.typeparam.type == NULL) {
                CError_ReportError(ERR_ILLEGAL_TEMPLATE_ARGUMENTS);
                return NULL;
            }
            argument->data.typeparam.type = parameter->data.typeparam.type;
            argument->data.typeparam.qual = parameter->data.typeparam.qual;
            if (parameter->data.typeparam.isTypeDependent != 0) {
                memclrw(&context, sizeof(context));
                context.tmclass = *classType;
                context.params = parameters;
                context.inst = NULL;
                context.args = arguments;
                argument->data.typeparam.qual = parameter->data.typeparam.qual;
                argument->data.typeparam.type = CTemplTool_DeduceTypeCopy(&context, argument->data.typeparam.type,
                                                                          (UInt32 *)&argument->data.typeparam.qual);
            }
        } else {
            if (parameter->data.paramdecl.defaultarg == NULL) {
                CError_ReportError(ERR_ILLEGAL_TEMPLATE_ARGUMENTS);
                return NULL;
            }
            if (parameter->data.paramdecl.defaultarg->rtype->type == TYPETEMPLDEPEXPR) {
                memclrw(&defaultContext, sizeof(defaultContext));
                defaultContext.tmclass = *classType;
                defaultContext.params = parameters;
                defaultContext.inst = NULL;
                defaultContext.args = arguments;
                argument->data.paramdecl.expr =
                    fn_00513040(CTemplTool_DeduceExpr(&defaultContext, parameter->data.paramdecl.defaultarg), 1);
            } else {
                argument->data.paramdecl.expr = parameter->data.paramdecl.defaultarg;
            }
        }
    }
    if (tk != '>') {
        CError_ReportError(ERR_GREATER_EXPECTED);
        return NULL;
    }
    if ((*classType)->pspecs != NULL) {
        return arguments;
    }
    return arguments;
}

Type *fn_004ef5d0(TemplClass *record)
{
    TemplArg *key;
    Type *result;
    TemplClass *underlying;
    TemplClass *selected;
    TemplArg *lookupContext;
    underlying = (selected = record)->pspec_owner;
    if (underlying != NULL) {
        selected = underlying;
    }
    key = parse_template_arguments(&selected, &lookupContext);
    if (key == NULL) {
        return &stvoid;
    }
    result = CTemplTool_IsDependentTemplate(selected, key);
    if (result != NULL) {
        return result;
    }
    return (Type *)CTemplateClass_GetInstance(selected, key, lookupContext);
}

UInt8 CTemplateNew_LinkTemplateScope(DeclInfo *context, TypeTemplDep *request, NameSpace **destination)
{
    TemplClass *result;

    if (request->dtype == 1 && (result = CTemplTool_GetSelfRefTemplate(request->u.qual.type)) != NULL) {
        *destination = result->theclass.nspace;
        CError_ASSERT(ASSERT_LINE(757, 948), context->templateScope && (*destination)->theclass);
        CTempl_PushScope(context->templateScope, (*destination)->theclass);
        context->templateScope = NULL;
        return 1;
    }
    return 0;
}

void parse_template_member_definition(void *context, TypeClass *template_info, DeclInfo *declaration, SInt32 *position)
{
    Object *object;
    ObjectList *entry;
    int is_saved_function;
    struct TemplateMember *instance;
    char saved_state;
    TemplateFunction *function_info;
    TokenStream parsed_body;
    Boolean option;
    CPrepFileInfo *start;
    SInt32 end;

#if VERSION >= VERSION_GC_1_3
    if (template_info->flags & CLASS_IS_TEMPL)
#endif
        declaration->thetype =
            CTemplTool_ResolveMemberSelfRefs((TemplClass *)template_info, declaration->thetype, &declaration->qual);
    if (declaration->thetype->type == TYPEFUNC) {
        TypeFunc *function_type;
        object = CDecl_GetFunctionObject(declaration, NULL, &option, 0);
        if (object == NULL) {
            CError_ReportError(ERR_UNDEFINED_IDENTIFIER, declaration->name->name);
            return;
        }
        if (tk != '{' && tk != TK_TRY && tk != ':') {
            if (tk != ';') {
                CError_ReportError(ERR_SEMICOLON_EXPECTED);
            } else {
                tk = CPrepTokenizer_GetNextToken();
            }
            return;
        }
        function_type = (TypeFunc *)object->type;
#if VERSION >= VERSION_GC_1_3
        if ((function_type->flags & FUNC_DEFINED) &&
            (!(function_type->flags & FUNC_IS_TEMPL) || object->u.templateFunction->instances))
#else
        if ((function_type->flags & FUNC_DEFINED) != 0)
#endif
            CError_ReportError(ERR_OBJECT_REDEFINED, object);
        function_type = (TypeFunc *)object->type;
        function_type->flags |= FUNC_IS_TEMPL_INSTANCE | FUNC_DEFINED;
        CPrep_SaveFunctionBodyTokens(&parsed_body, NULL, 1);
        saved_state = template_recordbrowseinfo;
        template_recordbrowseinfo = 1;
        CPrep_GetBrowseFilePosition(&start, &end);
        template_recordbrowseinfo = saved_state;
        if (start != NULL && start->recordbrowseinfo != 0 && *position >= 0 && end > *position) {
            CBrowse_ForwardObjectFileRange(object, start, start, *position, end + 1);
        }
    } else {
        entry = CScope_GetLocalObject(template_info->nspace, declaration->name);
        if (entry == NULL) {
            CError_ReportError(ERR_UNDEFINED_IDENTIFIER, declaration->name->name);
            return;
        }
        object = entry->object;
        if (object->otype != OT_OBJECT) {
            CError_ReportError(ERR_IDENTIFIER_REDECLARED, declaration->name->name);
            return;
        }
        if (iscpp_typeequal(declaration->thetype, object->type) == 0 ||
            (object->qual & (Q_CV | Q_PASCAL)) != (declaration->qual & (Q_CV | Q_PASCAL))) {
            CError_ReportError(ERR_IDENTIFIER_REDECLARED_WAS_DECLARED_AS_NOW, CError_GetObjectString(object),
                               object->type, object->qual, declaration->thetype, declaration->qual);
            return;
        }
        CError_ASSERT(ASSERT_LINE(869, 1070), object->datatype == DDATA);
        CPrep_BufferTokensThroughSemicolon(&parsed_body, NULL);
    }
    if (parsed_body.tokens != 0) {
        is_saved_function = object->type->type == TYPEFUNC && (TYPE_FUNC(object->type)->flags & FUNC_IS_TEMPL) != 0;
        if (is_saved_function) {
            if (CTemplTool_EqualParams(object->u.templateFunction->params, context, 0) == 0) {
                CError_ReportError(ERR_TEMPLATE_PARAMETER_MISMATCH);
            }
            function_info = object->u.templateFunction;
            function_info->stream = parsed_body;
        } else {
#if VERSION >= VERSION_GC_1_3
            if (!(template_info->flags & CLASS_IS_TEMPL)) {
                CError_ReportError(ERR_UNIMPLEMENTED_C_FEATURE);
                return;
            }
#endif
            instance = CTemplateClass_AddTemplateArgumentOverride((TemplClass *)template_info, object,
                                                                  &function_fileinfo, &parsed_body);
            if (TEMPL_CLASS(template_info)->templ__params != NULL) {
                if (CTemplTool_EqualParams(TEMPL_CLASS(template_info)->templ__params, context, 0) == 0) {
                    CError_ReportError(ERR_TEMPLATE_PARAMETER_MISMATCH);
                } else {
                    instance->params = context;
                }
            }
        }
    }
}

#if VERSION >= VERSION_GC_1_3
static TemplateFunction *declare_template_function(DeclInfo *di, TemplParam *params, TypeClass *tclass,
                                                   AccessType access, Boolean isstatic)
{
    TemplateFunction *templ;
    Object *obj;

    if (tclass) {
        CError_ASSERT(1122, cscope_current->theclass);
        di->thetype = (Type *)CDecl_MakeTypeMemberFunc(TYPE_FUNC(di->thetype), cscope_current->theclass, isstatic);
    } else {
        access = ACCESSPUBLIC;
    }
    templ = galloc(sizeof(TemplateFunction));
    memclrw(templ, sizeof(TemplateFunction));
    templ->next = templateFunctions;
    templateFunctions = templ;
    templ->params = params;
    templ->name = di->name;
    templ->deftoken = declaration_token;
    obj = CParser_NewFunctionObject(NULL);
    obj->access = access;
    obj->name = di->name;
    obj->u.func.linkname = CParser_GetUniqueName();
    obj->type = di->thetype;
    obj->qual = di->qual | Q_MANGLE_NAME;
    obj->sclass = di->storageclass;
    TYPE_FUNC(obj->type)->flags |= FUNC_IS_TEMPL;
    obj->u.templateFunction = templ;
    if (di->qual & Q_INLINE)
        obj->sclass = TK_STATIC;
    templ->tfunc = obj;
    CScope_AddObject(cscope_current, di->name, (ObjBase *)obj);
    return templ;
}

static void parse_template_function_body(TemplateFunction *templ, TypeClass *tclass, SInt32 *startOffset)
{
    Object *obj;
    CPrepFileInfo *file;
    SInt32 offset;
    Boolean save;

    obj = templ->tfunc;
    if (tk == '{' || tk == ':' || tk == TK_TRY) {
        if (tclass) {
            obj->qual |= Q_INLINE;
            obj->sclass = TK_STATIC;
        }
        if (TYPE_FUNC(obj->type)->flags & FUNC_DEFINED)
            CError_ReportError(ERR_OBJECT_REDEFINED, obj);
        TYPE_FUNC(obj->type)->flags |= FUNC_IS_TEMPL_INSTANCE | FUNC_DEFINED;
        CPrep_SaveFunctionBodyTokens(&templ->stream, NULL, 0);
        if (CPrepTokenizer_GetNextTokenAndRestorePosition() == ';')
            tk = CPrepTokenizer_GetNextToken();
        else
            tk = ';';
        CTEMPL_RECORDSOURCE(templ, startOffset);
    } else if (tk != ';') {
        CError_ReportError(ERR_DECLARATION_SYNTAX_ERROR);
    }
}

static inline void parse_conversion_function_template(DeclInfo *di, TemplateScopeState *stack, TemplParam *params,
                                                      TypeClass *tclass, SInt32 *startOffset, AccessType access)
{
    TemplateFunction *templ;

    tk = CPrepTokenizer_GetNextToken();
    if (!tclass) {
        CError_ReportError(ERR_DECLARATION_SYNTAX_ERROR);
        return;
    }
    tclass->flags |= CLASS_IS_CONVERTIBLE;
    CError_ReportIllegalFlags(di->qual & ~Q_INLINE);
    conversion_type_name(di);
    CDecl_NewConvFuncType(di);
    if (cscope_current->is_templ) {
        CError_ASSERT(1260, cscope_current == stack->scope);
        cscope_current = stack->scope->parent;
    }
    templ = declare_template_function(di, params, tclass, access, 0);
    parse_template_function_body(templ, tclass, startOffset);
}

void parse_function_template_declaration(TemplateScopeState *stack, TemplParam *params, TypeClass *tclass,
                                         SInt32 *startOffset, AccessType access, Boolean isSpecialization)
#else
void parse_function_template_declaration(TemplateScopeState *stack, TemplParam *params, TypeClass *tclass,
                                         SInt32 *startOffset)
#endif
{
    TemplateFunction *templ;
    NameSpaceObjectList *list;
    Object *obj;
#if VERSION >= VERSION_GC_1_3
    TemplParam *param;
#endif
    Boolean isstatic;
    TemplClass *templclass;
    Type *conversionType;
    UInt32 conversionQual;
    DeclInfo di;
    DeclInfo destructorDecl;
#if VERSION < VERSION_GC_1_3
    CPrepFileInfo *file;
    SInt32 offset;
    Boolean save;
    TypeMemberFunc *member;
#endif

#if VERSION >= VERSION_GC_1_3
    for (param = params; param; param = param->next) {
        switch (param->pid.type) {
            case TPT_TYPE:
                if (param->data.typeparam.type) {
                    CError_ReportError(ERR_ILLEGAL_USE_DEFAULT_TEMPLATE_ARGUMENT);
                    param->data.typeparam.type = NULL;
                }
                break;
            case TPT_NONTYPE:
                if (param->data.paramdecl.defaultarg) {
                    CError_ReportError(ERR_ILLEGAL_USE_DEFAULT_TEMPLATE_ARGUMENT);
                    param->data.paramdecl.defaultarg = NULL;
                }
                break;
            case TPT_TEMPLATE:
                if (param->data.templparam.defaultarg) {
                    CError_ReportError(ERR_ILLEGAL_USE_DEFAULT_TEMPLATE_ARGUMENT);
                    param->data.templparam.defaultarg = NULL;
                }
                break;
            default:
                CError_FATAL(1317);
        }
    }
#endif
    isstatic = 0;
    data_00582108 = 1;
    memclrw(&di, sizeof(di));
#if VERSION >= VERSION_GC_1_3
    di.allowTemplateArguments = isSpecialization;
    if (tk == TK_OPERATOR) {
        parse_conversion_function_template(&di, stack, params, tclass, startOffset, access);
        return;
    }
#endif
    CParser_GetDeclSpecs((DeclInfo *)&di, 1);
#if VERSION >= VERSION_GC_1_3
    if (tk == ';' && di.thetype->type == TYPECLASS && (TYPE_CLASS(di.thetype)->flags & CLASS_IS_TEMPL))
        return;
    if (di.resolvedObject || di.resolvedObjects) {
        if (di.resolvedObjects) {
            di.resolvedObject = di.resolvedObjects->object;
            CError_ASSERT(1342, di.resolvedObject->otype == OT_OBJECT);
        }
        CError_ASSERT(1344, OBJECT(di.resolvedObject)->type->type == TYPEFUNC);
        if (TYPE_FUNC(OBJECT(di.resolvedObject)->type)->flags & FUNC_CONVERSION) {
            di.thetype = TYPE_FUNC(OBJECT(di.resolvedObject)->type)->functype;
            di.qual |= TYPE_FUNC(OBJECT(di.resolvedObject)->type)->qual;
            di.nspace = OBJECT(di.resolvedObject)->nspace;
            di.name = OBJECT(di.resolvedObject)->name;
        } else if (TYPE_FUNC(OBJECT(di.resolvedObject)->type)->flags & FUNC_IS_CTOR) {
            di.thetype = (Type *)&void_ptr;
            di.nspace = OBJECT(di.resolvedObject)->nspace;
            di.name = OBJECT(di.resolvedObject)->name;
        } else {
            CError_ReportError(ERR_DECLARATION_SYNTAX_ERROR);
            return;
        }
        if ((tk = CPrepTokenizer_GetNextToken()) == '(') {
            tk = CPrepTokenizer_GetNextToken();
            CDecl_ParseDirectFuncDecl(&di);
            if (di.thetype->type == TYPEFUNC)
                goto parsed;
        } else {
            CError_ReportError(ERR_LPAREN_EXPECTED);
        }
    }
#endif
    if (di.storageclass) {
        if (tclass) {
            if (di.storageclass == 0x102)
                isstatic = 1;
            else
                CError_ReportError(ERR_ILLEGAL_STORAGE_CLASS);
            di.storageclass = 0;
        } else if ((SInt32)di.storageclass != 0x102 && (SInt32)di.storageclass != 0x103) {
            CError_ReportError(ERR_ILLEGAL_STORAGE_CLASS);
            di.storageclass = 0;
        }
    }
    CError_ReportIllegalFlags(di.qual & ~(Q_CV | Q_ASM | Q_PASCAL | Q_INLINE | Q_EXPLICIT | Q_IMPLICIT_WEAK | Q_WEAK |
                                          Q_ALIGNED_MASK | Q_INTERRUPT));
#if VERSION >= VERSION_GC_1_3
    if (tk == TK_OPERATOR && di.parserOption) {
        parse_conversion_function_template(&di, stack, params, tclass, startOffset, access);
        return;
    }
#endif

    if (!di.hasTypename) {
        if (tclass && di.thetype->type == TYPECLASS && di.thetype == (Type *)tclass && tk == '(') {
#if VERSION >= VERSION_GC_1_3
            CError_ASSERT(1418, cscope_current == tclass->nspace);
#else
            CError_ASSERT(1027, cscope_current->parent == tclass->nspace);
#endif
            CError_ReportIllegalFlags(di.qual & ~(Q_INLINE | Q_EXPLICIT));
            di.thetype = (Type *)&void_ptr;
            di.isConstructor = 1;
            PARSE_DIRECT_FUNC_DECL(&di);
            if (di.thetype->type == TYPEFUNC) {
                FuncArg *args;
                if ((args = TYPE_FUNC(di.thetype)->args) && !args->next && args->type == (Type *)tclass) {
                    CError_ReportError(ERR_ILLEGAL_COPY_CONSTRUCTOR);
                    TYPE_FUNC(di.thetype)->args = NULL;
                }
                if (tclass->flags & CLASS_HAS_VBASES)
                    CDecl_PrependFuncArg(TYPE_FUNC(di.thetype), &stsignedshort);
                TYPE_FUNC(di.thetype)->flags |= FUNC_IS_CTOR;
                di.name = constructor_name;
#if VERSION >= VERSION_GC_1_3
                stack->scope->tparams = NULL;
                templ = declare_template_function(&di, params, tclass, access, isstatic);
                parse_template_function_body(templ, tclass, startOffset);
                return;
#else
                cscope_current = stack->scope->parent;
                goto declare;
#endif
            }
            CError_ReportError(ERR_ILLEGAL_CONSTRUCTOR_DESTRUCTOR_DECLARATION);
        }

        if (di.thetype->type == TYPETEMPLATE) {
            if (tk == '(' && TYPE_TEMPLATE(di.thetype)->dtype == 1 &&
                (templclass = CTemplTool_GetSelfRefTemplate(TYPE_TEMPLATE(di.thetype)->u.qual.type)) &&
                TYPE_TEMPLATE(di.thetype)->u.qual.name == templclass->theclass.classname) {
                if (tclass)
                    CError_ReportError(ERR_ILLEGAL_TEMPLATE_DECLARATION);
                di.thetype = (Type *)&void_ptr;
                di.isConstructor = 1;
                CTempl_PushScope(stack, &templclass->theclass);
                PARSE_DIRECT_FUNC_DECL(&di);
                if (di.thetype->type == TYPEFUNC) {
                    di.name = constructor_name;
                    if (templclass->theclass.flags & CLASS_HAS_VBASES)
                        CDecl_PrependFuncArg(TYPE_FUNC(di.thetype), &stsignedshort);
                    TYPE_FUNC(di.thetype)->flags |= FUNC_IS_CTOR;
                    parse_template_member_definition(params, &templclass->theclass, &di, startOffset);
                    return;
                }
                CError_ReportError(ERR_ILLEGAL_CONSTRUCTOR_DESTRUCTOR_DECLARATION);
                return;
            }

            if (tk == TK_COLON_COLON && TYPE_TEMPLATE(di.thetype)->dtype == TEMPLDEP_TEMPLATE &&
                (templclass = CTemplTool_GetSelfRefTemplate(TYPE_TEMPLATE(di.thetype)))) {
                if (tclass)
                    CError_ReportError(ERR_ILLEGAL_TEMPLATE_DECLARATION);
                tk = CPrepTokenizer_GetNextToken();
                if (tk == '~') {
                    tk = CPrepTokenizer_GetNextToken();
                    if (!(tk == TK_IDENTIFIER && data_00587fa0 == templclass->theclass.classname &&
                          (tk = CPrepTokenizer_GetNextToken()) == '(')) {
                        if (tk == '<') {
                            CPrep_UngetToken();
                            tk = TK_IDENTIFIER;
                            data_00587fa0 = templclass->theclass.classname;
                            memclrw(&destructorDecl, sizeof(destructorDecl));
                            CParser_GetDeclSpecs((DeclInfo *)&destructorDecl, 0);
                            if (tk != '(')
                                CError_ReportError(ERR_ILLEGAL_CONSTRUCTOR_DESTRUCTOR_DECLARATION);
                            if (destructorDecl.thetype != (Type *)templclass &&
                                !(destructorDecl.thetype->type == TYPETEMPLATE &&
                                  CTemplTool_IsTemplate(TYPE_TEMPLATE(destructorDecl.thetype)) ==
                                      (TypeClass *)templclass))
                                CError_ReportError(ERR_ILLEGAL_CONSTRUCTOR_DESTRUCTOR_DECLARATION);
                        } else {
                            CError_ReportError(ERR_ILLEGAL_CONSTRUCTOR_DESTRUCTOR_DECLARATION);
                        }
                    }
                    di.thetype = (Type *)&void_ptr;
                    CTempl_PushScope(stack, &templclass->theclass);
                    PARSE_DIRECT_FUNC_DECL(&di);
                    if (di.thetype->type == TYPEFUNC) {
                        if (templclass->theclass.sominfo)
                            di.qual |= Q_VIRTUAL;
                        else
                            CDecl_PrependFuncArg(TYPE_FUNC(di.thetype), &stsignedshort);
                        di.name = destructor_name;
                        TYPE_FUNC(di.thetype)->flags |= FUNC_IS_DTOR;
                        parse_template_member_definition(params, &templclass->theclass, &di, startOffset);
                        return;
                    }
                    CError_ReportError(ERR_ILLEGAL_CONSTRUCTOR_DESTRUCTOR_DECLARATION);
                    return;
                }
                if (tk == TK_OPERATOR) {
                    CTempl_PushScope(stack, &templclass->theclass);
                    tk = CPrepTokenizer_GetNextToken();
                    if (CMangler_OperatorName(tk)) {
                        CError_ReportError(ERR_IMPLICIT_INT_NO_LONGER_SUPPORTED_C);
                        return;
                    }
                    CError_ReportIllegalFlags(di.qual & ~(Q_INLINE | Q_VIRTUAL));
                    conversion_type_name(&di);
#if VERSION < VERSION_GC_1_3
                    if (tk != '(')
                        CError_ReportError(ERR_LPAREN_EXPECTED);
                    else
                        tk = CPrepTokenizer_GetNextToken();
                    if (tk == TK_VOID)
                        tk = CPrepTokenizer_GetNextToken();
                    if (tk != ')')
                        CError_ReportError(ERR_RPAREN_EXPECTED);
                    else
                        tk = CPrepTokenizer_GetNextToken();
#endif
                    conversionType = di.thetype;
                    conversionQual = di.qual;
                    CDecl_NewConvFuncType(&di);
                    if (CTemplTool_IsTemplateArgumentDependentType(conversionType) &&
                        !(di.name = CTempl_FindConversion(&templclass->theclass, conversionType, conversionQual))) {
                        CError_ReportError(ERR_NOT_STRUCT_UNION_CLASS_MEMBER, "conversion function");
                        return;
                    }
                    parse_template_member_definition(params, &templclass->theclass, &di, startOffset);
                    return;
                }
                CError_ReportError(ERR_DECLARATION_SYNTAX_ERROR);
                return;
            }

            if (TYPE_TEMPLATE(di.thetype)->dtype == 1 && !di.isType)
                CError_Warning(ERR_TYPENAME_MISSING_TEMPLATE_ARGUMENT_DEPENDENT_QUALIFIED);
        }
    }

    di.templateParameters = params;
    di.templateScope = stack;
    scandeclarator(&di);
    data_00582108 = 0;
#if VERSION >= VERSION_GC_1_3
parsed:
#endif
    if (cscope_current->is_templ) {
        CError_ASSERT(ASSERT_LINE(1192, 1589), cscope_current == stack->scope);
#if VERSION >= VERSION_GC_1_3
        stack->scope->tparams = NULL;
#else
        cscope_current = stack->scope->parent;
#endif
    }

#if VERSION >= VERSION_GC_1_3
    if (!di.name) {
        CError_ReportError(ERR_ILLEGAL_TEMPLATE_DECLARATION);
        return;
    }
    if (di.nspace) {
        if (di.nspace->theclass) {
            if (tclass)
                CError_ReportError(ERR_ILLEGAL_TEMPLATE_DECLARATION);
            parse_template_member_definition(params, di.nspace->theclass, &di, startOffset);
            return;
        }
        if (di.thetype->type != TYPEFUNC) {
            CError_ReportError(ERR_ILLEGAL_TEMPLATE_DECLARATION);
            return;
        }
        CScope_FindName(di.nspace, di.name);
    } else {
        if (di.thetype->type != TYPEFUNC) {
            CError_ReportError(ERR_ILLEGAL_TEMPLATE_DECLARATION);
            return;
        }
        CScope_FindName(cscope_current, di.name);
    }
    for (list = CScope_FindName(di.nspace ? di.nspace : cscope_current, di.name); list; list = list->next) {
#else
    if (di.name && di.nspace && di.nspace->theclass && (di.nspace->theclass->flags & CLASS_IS_TEMPL)) {
        if (tclass)
            CError_ReportError(ERR_ILLEGAL_TEMPLATE_DECLARATION);
        parse_template_member_definition(params, di.nspace->theclass, &di, startOffset);
        return;
    }

    if (!di.name || di.thetype->type != TYPEFUNC || (di.nspace && di.nspace->theclass)) {
        CError_ReportError(ERR_ILLEGAL_TEMPLATE_DECLARATION);
        return;
    }

    for (list = CScope_FindName(cscope_current, di.name); list; list = list->next) {
#endif
        if ((obj = OBJECT(list->object))->otype == OT_OBJECT && obj->type->type == TYPEFUNC &&
            (TYPE_FUNC(obj->type)->flags & FUNC_IS_TEMPL)) {
            templ = CTemplTool_GetFuncTempl(obj);
            if (CTemplTool_EqualParams(templ->params, params, 0) && iscpp_typeequal(obj->type, di.thetype)) {
                if (tk != ';' && templ->stream.tokens)
                    CError_ReportError(ERR_TEMPLATE_REDEFINED);
                if (tk == '{' || tk == ':' || tk == TK_TRY)
                    CError_ASSERT(ASSERT_LINE(1227, 1654), CTemplTool_EqualParams(templ->params, params, 1));
#if VERSION >= VERSION_GC_1_3
                if (di.qual & Q_INLINE)
                    obj->qual |= Q_INLINE;
#endif
                TYPE_FUNC(obj->type)->args = TYPE_FUNC(di.thetype)->args;
                break;
            }
        }
    }

#if VERSION >= VERSION_GC_1_3
    if (!list) {
        if (di.nspace)
            CError_ReportError(ERR_ILLEGAL_TEMPLATE_DECLARATION);
        templ = declare_template_function(&di, params, tclass, access, isstatic);
    }
    parse_template_function_body(templ, tclass, startOffset);
#else
    if (!list) {
    declare:
        if (tclass) {
            CError_ASSERT(1240, cscope_current->theclass);
            member = CDecl_MakeTypeMemberFunc(TYPE_FUNC(di.thetype), cscope_current->theclass, isstatic, 1);
            di.thetype = (Type *)member;
        }
        CTEMPL_DECLARE(di, params);
    }

    if (tk == '{' || tk == ':' || tk == TK_TRY) {
        if (tclass) {
            obj->qual |= Q_INLINE;
            obj->sclass = TK_STATIC;
        }
        if (TYPE_FUNC(obj->type)->flags & FUNC_DEFINED)
            CError_ReportError(ERR_OBJECT_REDEFINED, obj);
        TYPE_FUNC(obj->type)->flags |= FUNC_IS_TEMPL_INSTANCE | FUNC_DEFINED;
        CPrep_SaveFunctionBodyTokens(&templ->stream, NULL, 0);
        if (CPrepTokenizer_GetNextTokenAndRestorePosition() == ';')
            tk = CPrepTokenizer_GetNextToken();
        else
            tk = ';';
        CTEMPL_RECORDSOURCE(templ, startOffset);
    } else if (tk != ';') {
        CError_ReportError(ERR_DECLARATION_SYNTAX_ERROR);
    }
#endif
}

void parse_explicit_template_instantiation(void)
{
#if VERSION < VERSION_GC_1_3
    NameResult lookupResult;
#endif
    DeclInfo declaration;
#if VERSION >= VERSION_GC_1_3
    short token;
    Object *object;
#else
    TemplClass *templateClass;
    TemplArg *arguments;
    NameSpaceObjectList *objects;
    UInt8 declarationFlags;
    UInt8 hasQualifiedName;
#endif
    UInt8 instantiate;
#if VERSION < VERSION_GC_1_3
    TemplArg *instanceData;
    TemplClass *templateData;
    TemplClassInst *instance;
#endif
    HashNameNode *name;

    memclrw(&declaration, sizeof(declaration));
    declaration.allowTemplateArguments = 1;
    instantiate = 1;
    if (tk == TK_IDENTIFIER) {
        name = data_00587fa0;
        if (memcmp(name->name, "__dont_instantiate", 19) == 0) {
            instantiate = 0;
            tk = CPrepTokenizer_GetNextToken();
        }
    }
    switch (tk) {
        case TK_STRUCT:
        case TK_UNION:
        case TK_CLASS:
#if VERSION >= VERSION_GC_1_3
            memclrw(&declaration, sizeof(declaration));
            CParser_GetDeclSpecs(&declaration, 0);
            if (tk == ';') {
                if (declaration.thetype->type == TYPECLASS &&
                    (TYPE_CLASS(declaration.thetype)->flags & CLASS_IS_TEMPL_INST) != 0) {
                    CTemplateClass_InstantiateClass(TYPE_CLASS(declaration.thetype));
                    if ((TYPE_CLASS(declaration.thetype)->flags & CLASS_COMPLETED) != 0 &&
                        (TYPE_CLASS(declaration.thetype)->eflags & CLASS_EFLAGS_IMPORT) == 0) {
                        if (instantiate)
                            instantiate_members(TEMPL_CLASS_INST(declaration.thetype), 1);
                        else
                            TEMPL_CLASS_INST(declaration.thetype)->is_extern = 1;
                    } else {
                        CError_ReportError(ERR_ILLEGAL_USE_INCOMPLETE_STRUCT_UNION_CLASS, declaration.thetype, 0);
                    }
                } else {
                    CError_ReportError(ERR_ILLEGAL_EXPLICIT_TEMPLATE_INSTANTIATION);
                }
                return;
            }
#else
            tk = CPrepTokenizer_GetNextToken();
            if (tk == TK_UU_DECLSPEC)
                declarationFlags = CDecl_ParseClassDeclSpec();
            else
                declarationFlags = 0;
            if (tk != TK_IDENTIFIER) {
                CError_ReportError(ERR_IDENTIFIER_EXPECTED);
                return;
            }
            declaration.thetype = CScope_GetTagType(cscope_current, data_00587fa0);
            if (declaration.thetype == NULL) {
                name = data_00587fa0;
                CError_ReportError(ERR_UNDEFINED_IDENTIFIER, name->name);
                return;
            }
            if (declaration.thetype->type == TYPECLASS &&
                (TEMPL_CLASS_INST(declaration.thetype)->theclass.flags & CLASS_IS_TEMPL) != 0) {
                templateClass = (TemplClass *)declaration.thetype;
                tk = CPrepTokenizer_GetNextToken();
                if (tk != '<') {
                    CError_ReportError(ERR_LESS_EXPECTED);
                    return;
                }
                templateData = (TemplClass *)(TypeClass *)templateClass;
                if (templateData->pspec_owner)
                    templateData = templateData->pspec_owner;
                declaration.thetype = FindInst(&templateData, &instanceData);
                tk = CPrepTokenizer_GetNextToken();
                if (tk == ';') {
                    if (declaration.thetype->type == TYPECLASS) {
                        TemplClassInst *instantiated;
                        instantiated = (TemplClassInst *)declaration.thetype;
                        CTemplateClass_InstantiateClass(&instantiated->theclass);
                        if ((TEMPL_CLASS_INST(declaration.thetype)->theclass.flags & CLASS_COMPLETED) != 0) {
                            if ((declarationFlags & 2) == 0) {
                                instance = (templateClass)->instances;
                                while (instance) {
                                    if (instance == (TemplClassInst *)declaration.thetype) {
                                        if (instantiate)
                                            instantiate_members(templateClass, instance, 1);
                                        else
                                            instance->is_extern = 1;
                                        break;
                                    }
                                    instance = instance->next;
                                }
                                if (instance == NULL)
                                    CError_ReportError(ERR_ILLEGAL_EXPLICIT_TEMPLATE_INSTANTIATION);
                            }
                        } else
                            CError_ReportError(ERR_ILLEGAL_USE_INCOMPLETE_STRUCT_UNION_CLASS, declaration.thetype, 0);
                    } else
                        CError_ReportError(ERR_ILLEGAL_EXPLICIT_TEMPLATE_INSTANTIATION);
                    return;
                }
            }
#endif
            break;
        default:
            memclrw(&declaration, sizeof(declaration));
            CParser_GetDeclSpecs(&declaration, 0);
            break;
    }
#if VERSION >= VERSION_GC_1_3
    declaration.allowTemplateArguments = 1;
    scandeclarator(&declaration);
    token = tk;
    declaration.templateFunction = NULL;
    if (declaration.name != NULL && declaration.thetype->type == TYPEFUNC &&
        (object = CDecl_GetFunctionObject(&declaration, declaration.nspace, NULL, 1)) != NULL &&
        object->type->type == TYPEFUNC && object->u.func.inst != NULL && declaration.templateFunction != NULL) {
        if (!instantiate)
            object->u.func.inst->is_extern = 1;
        else
            CTemplateNew_InstantiateFunction(declaration.templateFunction, object->u.func.inst, 1);
    } else {
        CError_ReportError(ERR_ILLEGAL_EXPLICIT_TEMPLATE_INSTANTIATION);
    }
    if (token != ';')
        CError_ReportError(ERR_SEMICOLON_EXPECTED);
#else
    if (tk == '*' || tk == TK_BITAND)
        CDecl_ScanPointer(&declaration, NULL, 0);
    if (tk != TK_IDENTIFIER) {
        if (tk != TK_OPERATOR) {
            CError_ReportError(ERR_IDENTIFIER_EXPECTED);
            return;
        }
        if (!PARSE_OPERATOR_NAME(NULL, 1, 1))
            return;
        hasQualifiedName = 1;
    } else
        hasQualifiedName = 0;
    declaration.name = data_00587fa0;
    objects = CScope_FindObjectList(&lookupResult, data_00587fa0);
    if (objects == NULL) {
        name = data_00587fa0;
        CError_ReportError(ERR_UNDEFINED_IDENTIFIER, name->name);
        return;
    }
    if (!hasQualifiedName)
        tk = CPrepTokenizer_GetNextToken();
    if (tk == '<') {
        arguments = CTemplateNew_ParseTemplateArguments(NULL, 0);
        if (tk != '>') {
            CError_ReportError(ERR_GREATER_EXPECTED);
            return;
        }
        tk = CPrepTokenizer_GetNextToken();
    } else
        arguments = NULL;
    if (tk != '(') {
        CError_ReportError(ERR_LPAREN_EXPECTED);
        return;
    }
    PARSE_DIRECT_FUNC_DECL(&declaration);
    if (declaration.thetype->type != TYPEFUNC) {
        CError_ReportError(ERR_ILLEGAL_EXPLICIT_TEMPLATE_INSTANTIATION);
        return;
    }
    if (tk != ';')
        CError_ReportError(ERR_SEMICOLON_EXPECTED);
    for (; objects != NULL; objects = objects->next) {
        Object *object;
        TemplFuncInstance *result;
        TemplateFunction *nameSpace;

        if ((object = (Object *)objects->object)->otype != OT_OBJECT || object->type->type != TYPEFUNC ||
            (TYPE_FUNC(object->type)->flags & FUNC_IS_TEMPL) == 0)
            continue;
        nameSpace = CTemplTool_GetFuncTempl(object);
        result = CTemplateFunc_FindOrCreateMatchedSpecialization(object, declaration.thetype, arguments, NULL);
        if (result == NULL)
            continue;
        if (!instantiate)
            result->is_extern = 1;
        else
            CTemplateNew_InstantiateFunction(nameSpace, result, 1);
        break;
    }
    if (objects == NULL)
        CError_ReportError(ERR_ILLEGAL_EXPLICIT_TEMPLATE_INSTANTIATION);
#endif
}

#if VERSION < VERSION_GC_1_3
static Type *FindInst(TemplClass **templ, TemplArg **inst_args)
{
    Type *type;
    TemplArg *args;

    args = parse_template_arguments(templ, inst_args);
    if (args == NULL)
        type = &stvoid;
    else {
        type = CTemplTool_IsDependentTemplate(*templ, args);
        if (type == NULL)
            type = (Type *)CTemplateClass_GetInstance(*templ, args, *inst_args);
    }
    return type;
}
#endif

void parse_explicit_template_specialization(void)
{
#if VERSION >= VERSION_GC_1_3
    Boolean hasParameters;
    TemplParam *params;
#endif
    int depth;
    DeclInfo ctx;
#if VERSION >= VERSION_GC_1_3
    TemplateScopeState scopeState;
#endif

#if VERSION >= VERSION_GC_1_3
    hasParameters = 0;
#endif
    depth = 1;
#if VERSION >= VERSION_GC_1_3
    while (tk == TK_TEMPLATE) {
        if ((tk = CPrepTokenizer_GetNextToken()) != '<') {
            CError_ReportError(ERR_LESS_EXPECTED);
            break;
        }
        if ((tk = CPrepTokenizer_GetNextToken()) != '>') {
            if (!hasParameters) {
                scopeState.scope = cscope_current;
                scopeState.linkedNamespace = NULL;
                cscope_current->tparams = NULL;
                hasParameters = 1;
            }
            params = parse_template_parameter_list(scopeState.scope, depth);
            if (tk != '>')
                CError_ReportError(ERR_GREATER_EXPECTED);
        } else if (hasParameters) {
            CError_ReportError(ERR_ILLEGAL_EXPLICIT_TEMPLATE_SPECIALIZATION);
        }
        depth++;
        tk = CPrepTokenizer_GetNextToken();
    }
    if (hasParameters) {
        SInt32 startOffset = -1;
        parse_function_template_declaration(&scopeState, params, NULL, &startOffset, ACCESSPUBLIC, 1);
        return;
    }
#endif
    memclrw(&ctx, sizeof(ctx));
    ctx.requireTemplateClassMember = depth;
    ctx.allowTemplateArguments = 1;
    CParser_GetDeclSpecs(&ctx, 1);
    if (tk == ';') {
        if (ctx.thetype->type == TYPECLASS && (TYPE_CLASS(ctx.thetype)->flags & CLASS_IS_TEMPL_INST) != 0)
            TEMPL_CLASS_INST(ctx.thetype)->is_specialized = 1;
        else
            CError_ReportError(ERR_ILLEGAL_EXPLICIT_TEMPLATE_SPECIALIZATION);
    } else {
        CDecl_ScanDeclarator(&ctx);
        if ((tk != ';' && tk != '}') || ctx.requireTemplateClassMember != 0)
            CError_ReportError(ERR_ILLEGAL_EXPLICIT_TEMPLATE_SPECIALIZATION);
    }
#if VERSION >= VERSION_GC_1_3
    if (hasParameters)
        scopeState.scope->tparams = NULL;
#endif
}

#if VERSION >= VERSION_GC_1_3
void CTemplateNew_ParseTemplateDeclaration(TypeClass *templateClass, AccessType access)
#else
void CTemplateNew_ParseTemplateDeclaration(TypeClass *templateClass)
#endif
{
#if VERSION >= VERSION_GC_1_3
    TemplParam *parameters;
    UInt8 templateDepth;
    short classKind;
    Boolean isSpecialization;
#else
    char templateDepth;
    char emptyParameters;
    NameSpace *scope;
    TemplParam *parameters;
    NameSpace *linkedNamespace;
    char isSpecialization;
    short classKind;
    int token;
#endif
    CScopeSave scopeSave;
    TemplateScopeState namespaceState;
    struct ParserPosition savedPosition;
    SInt32 tokenState[1];
#if VERSION >= VERSION_GC_1_3
    UInt8 classDeclSpec;
#endif

    savedPosition.position = CPrep_GetCurrentTextOffset();
    CScope_GetScope(&scopeSave);
    tk = CPrepTokenizer_GetNextToken();
    if (tk != '<') {
        if (templateClass != NULL)
            CError_ReportError(ERR_ILLEGAL_EXPLICIT_TEMPLATE_INSTANTIATION);
        parse_explicit_template_instantiation();
        CScope_RestoreScope(&scopeSave);
        return;
    }
#if VERSION >= VERSION_GC_1_3
    tk = CPrepTokenizer_GetNextToken();
    if (tk == '>') {
        if (templateClass != NULL)
            CError_ReportError(ERR_ILLEGAL_EXPLICIT_TEMPLATE_SPECIALIZATION);
        tk = CPrepTokenizer_GetNextToken();
        parse_explicit_template_specialization();
        CScope_RestoreScope(&scopeSave);
        return;
    }
    namespaceState.scope = cscope_current;
    namespaceState.linkedNamespace = NULL;
    cscope_current->tparams = NULL;
    templateDepth = CTempl_GetTemplateNestIndex(namespaceState.scope);
#else
    emptyParameters = 0;
    tk = CPrepTokenizer_GetNextToken();
    if (tk == '>') {
        if (templateClass == NULL || (templateClass->flags & CLASS_IS_TEMPL) == 0) {
            tk = CPrepTokenizer_GetNextToken();
            parse_explicit_template_specialization();
            CScope_RestoreScope(&scopeSave);
            return;
        }
        emptyParameters = 1;
    }
    namespaceState.scope = CScope_NewListNameSpace(NULL, 0);
    namespaceState.linkedNamespace = NULL;
    templateDepth = 0;
    namespaceState.scope->parent = cscope_current;
    parameters = NULL;
    namespaceState.scope->is_templ = 1;
    cscope_current = namespaceState.scope;
    scope = namespaceState.scope;
    if (scope) {
        do {
            if (scope->theclass != NULL && (scope->theclass->flags & CLASS_IS_TEMPL) != 0)
                ++templateDepth;
            scope = scope->parent;
        } while (scope);
    }
    (void)scope;
#endif
    for (;;) {
#if VERSION < VERSION_GC_1_3
        if (tk == '>') {
            parameters = NULL;
            tk = CPrepTokenizer_GetNextToken();
            if (tk != TK_TEMPLATE)
                break;
            CError_ReportError(ERR_UNIMPLEMENTED_C_FEATURE);
            break;
        }
#endif
        parameters = parse_template_parameter_list(namespaceState.scope, templateDepth);
        if (tk != '>')
            CError_ReportError(ERR_GREATER_EXPECTED);
        tk = CPrepTokenizer_GetNextToken();
        if (tk != TK_TEMPLATE)
            break;
        if (templateClass != NULL)
            CError_ReportError(ERR_DECLARATION_SYNTAX_ERROR);
        tk = CPrepTokenizer_GetNextToken();
        if (tk != '<')
            CError_ReportError(ERR_LESS_EXPECTED);
        else
            tk = CPrepTokenizer_GetNextToken();
        ++templateDepth;
    }
    switch (tk) {
        case TK_CLASS:
            classKind = 2;
            break;
        case TK_UNION:
            classKind = 1;
            break;
        case TK_STRUCT:
            classKind = 0;
            break;
        default:
            classKind = -1;
    }
    do {
#if VERSION >= VERSION_GC_1_3
        if (classKind >= 0) {
            classDeclSpec = 0;
            isSpecialization = 0;
            CPrep_GetBufferedTokenPosition(tokenState);
            if ((tk = CPrepTokenizer_GetNextToken()) == TK_UU_DECLSPEC)
                CDecl_ParseClassDeclSpec(&classDeclSpec);
            if (tk == TK_IDENTIFIER) {
                if ((tk = CPrepTokenizer_GetNextToken()) == '<' && _Setjmp(template_declaration_jmpbuf) == 0) {
                    skip_balanced_angle_tokens();
                    isSpecialization = 1;
                    tk = CPrepTokenizer_GetNextToken();
                }
                switch (tk) {
                    case ':':
                    case ';':
                    case '{':
                        CPrep_SetPosition(tokenState);
                        if (isSpecialization)
                            CTemplateClass_ParsePartialSpecialization(&namespaceState, parameters, classKind,
                                                                      &savedPosition.position);
                        else
                            CTemplateClass_ParseClassDeclaration(&namespaceState, parameters, classKind,
                                                                 &savedPosition.position);
                        continue;
                }
            }
            CPrep_SetPosition(tokenState);
        }
        parse_function_template_declaration(&namespaceState, parameters, templateClass, &savedPosition.position, access,
                                            0);
#else
        if (classKind >= 0) {
            isSpecialization = 0;
            CPrep_GetBufferedTokenPosition(tokenState);
            if (CPrepTokenizer_GetNextToken() == -3) {
                tk = CPrepTokenizer_GetNextToken();
                if (tk == '<' && _Setjmp(template_declaration_jmpbuf) == 0) {
                    skip_balanced_angle_tokens();
                    isSpecialization = 1;
                    tk = CPrepTokenizer_GetNextToken();
                }
                (token = (int)tk) == 372;
                switch (token) {
                    case 58:
                    case 59:
                    case 123:
                    case TK_UU_DECLSPEC:
                    case 335:
                        CPrep_SetPosition(tokenState);
                        if (isSpecialization != 0)
                            CTemplateClass_ParsePartialSpecialization(&namespaceState, parameters, classKind,
                                                                      &savedPosition.position);
                        else
                            CTemplateClass_ParseClassDeclaration(&namespaceState, parameters, classKind,
                                                                 &savedPosition.position);
                        continue;
                }
            }
            CPrep_SetPosition(tokenState);
        }
        if (emptyParameters != 0) {
            CError_ReportError(ERR_UNIMPLEMENTED_C_FEATURE);
            return;
        }
        parse_function_template_declaration(&namespaceState, parameters, templateClass, &savedPosition.position);
#endif
    } while (0);
#if VERSION >= VERSION_GC_1_3
    namespaceState.scope->tparams = NULL;
#else
    if ((linkedNamespace = namespaceState.linkedNamespace) != NULL) {
        CError_ASSERT(1609, linkedNamespace->parent == namespaceState.scope);
        namespaceState.linkedNamespace->parent = namespaceState.scope->parent;
    }
#endif
    CScope_RestoreScope(&scopeSave);
}

void CTemplateNew_ParseFuncDef(Object *object, TemplClassInst *context, TypeClass *tclass)
{
    DeclInfo declInfo;
    CScopeSave contextSave;
    TemplStack objectSave;
    TemplParam *templateParameters;
    NameSpace *arguments;
    TemplateMember *node;
    Object *parent;

    templateParameters = context->templ->templ__params;
    if ((object->qual & Q_IS_TEMPLATED) != 0) {
        for (node = CTemplateClass_ResolveRelatedClass(context->templ)->members,
            parent = ((ObjectTemplated *)object)->parent;
             node != NULL; node = node->next) {
            if (node->object == parent) {
                if (node->params != NULL)
                    templateParameters = node->params;
                break;
            }
        }
    }
    CTemplTool_PushInstance(&objectSave, NULL, object);
    arguments = CTemplTool_InsertTemplateArgumentNameSpace(templateParameters, context, &contextSave);
    if (tclass != NULL)
        cscope_current = tclass->nspace;
    memclrw(&declInfo, sizeof(declInfo));
    CFunc_ParseFuncDef(object, &declInfo, NULL, 0, 0, tclass != NULL ? cscope_current : NULL);
    CTemplTool_RemoveTemplateArgumentNameSpace(arguments, context, &contextSave);
    CTemplTool_PopInstance(&objectSave);
}

Boolean CTemplateNew_InstantiateFunction(TemplateFunction *definition, TemplFuncInstance *specialization,
                                         Boolean report)
{
    UInt8 savedFileSymbolInfo;
    SInt32 savedStream;
    DeclInfo workspace;
    struct TemplStack parserState;
    NameSpace *namespace;

    if (specialization->is_extern != 0 && !report)
        return 0;
#if VERSION >= VERSION_GC_1_3
    for (;;) {
        if (definition->stream.tokens != 0)
            break;
        if (definition->original == NULL)
            break;
        definition = definition->original;
    }
#endif
    if (definition->stream.tokens == 0) {
        if (report) {
            CError_SetBufferedToken(&definition->deftoken);
            CError_ReportError(ERR_CANNOT_INSTANTIATE, specialization->object);
        }
        return 0;
    }
    specialization->is_instantiated = 1;
    CPrep_InsertTokenBuffer(&definition->stream, &savedStream);
    savedFileSymbolInfo = copts.filesyminfo;
    if (copts.nosyminline != 0 || definition->deftoken.tokenfile == NULL)
        copts.filesyminfo = 0;
    tk = CPrepTokenizer_GetNextToken();
    if (tk != '{' && tk != ':' && tk != TK_TRY)
        CError_FATAL(ASSERT_LINE(1689, 2112));
    declaration_token = *CPrep_GetLastBufferedToken();
    if (copts.filesyminfo != 0) {
        CPrep_GetFOI(&function_fileinfo, &definition->deftoken);
        data_00587184 = data_00588454;
    }
    if (specialization->object->sclass != TK_STATIC) {
        if (report)
            specialization->object->sclass = TK_EXTERN;
        else
            specialization->object->qual |= Q_WEAK;
    }
    memclrw(&workspace, sizeof(workspace));
    workspace.file2 = definition->srcfile;
    workspace.file = CPrep_GetPFile();
    workspace.sourceoffset = definition->startoffset;
    CTemplTool_PushInstance(&parserState, NULL, specialization->object);
    CTemplTool_MergeArgNames(definition->tfunc->type, specialization->object->type);
    namespace = CTemplTool_SetupTemplateArgumentNameSpace(definition->params, specialization->args, 0);
    namespace->parent = specialization->object->nspace;
    specialization->object->nspace = namespace;
    CTemplTool_SetupOuterTemplateArgumentNameSpace(namespace);
    CFunc_ParseFuncDef(specialization->object, &workspace, NULL, 0, 0, namespace);
    CTemplTool_RemoveOuterTemplateArgumentNameSpace(namespace);
    specialization->object->nspace = namespace->parent;
    CTemplTool_PopInstance(&parserState);
    CPrep_RemoveBufferedTokens(&definition->stream, &savedStream);
    copts.filesyminfo = savedFileSymbolInfo;
    if (workspace.file->recordbrowseinfo != 0)
        CBrowse_ForwardObjectFileRange(specialization->object, workspace.file, workspace.file2, workspace.sourceoffset,
                                       definition->endoffset);
    return 1;
}

void CTemplateNew_CompileObject(TemplClass *templateClass, TemplClassInst *context, TemplateMember *source,
                                Object *object, Boolean reset)
{
    CScopeSave scope;
    SInt32 savedState;
    DeclInfo compilation;
    NameSpace *arguments;
    UInt8 savedFileSymInfo;
    UInt8 savedTemplateState;
    struct TemplStack sa;

    CTemplTool_PushInstance(&sa, NULL, object);
    arguments = CTemplTool_InsertTemplateArgumentNameSpace(
        source->params ? source->params : templateClass->templ__params, context, &scope);
    CPrep_InsertTokenBuffer(&source->stream, &savedState);
    savedTemplateState = template_recordbrowseinfo;
    template_recordbrowseinfo = 1;
    declaration_token.tokenoffset = source->startoffset;
    tk = CPrepTokenizer_GetNextToken();
    declaration_token = *CPrep_GetLastBufferedToken();
    savedFileSymInfo = copts.filesyminfo;
    if (copts.filesyminfo) {
        CPrep_GetFOI(&function_fileinfo, &declaration_token);
        data_00587184 = data_00588454;
    }
    if (object->sclass != TK_STATIC) {
        if (reset)
            object->sclass = TK_EOF;
        else
            object->qual |= Q_WEAK;
    }
    memclrw(&compilation, sizeof(compilation));
    compilation.file2 = source->srcfile;
    compilation.file = CPrep_GetPFile();
    compilation.sourceoffset = source->startoffset;
    switch (object->datatype) {
        case DFUNC:
        case DVFUNC:
            CTemplTool_MergeArgNames(source->object->type, object->type);
            CFunc_ParseFuncDef(object, &compilation, &context->theclass, 0, 0, NULL);
            break;
        case DDATA:
            CDecl_CompleteType(object->type);
            CInit_InitializeData(object);
            break;
        default:
            CError_FATAL(ASSERT_LINE(1796, 2227));
    }
    CTemplTool_PopInstance(&sa);
    CTemplTool_RemoveTemplateArgumentNameSpace(arguments, context, &scope);
    CPrep_RemoveBufferedTokens(&source->stream, &savedState);
    copts.filesyminfo = savedFileSymInfo;
    template_recordbrowseinfo = savedTemplateState;
}

#if VERSION >= VERSION_GC_1_3
unsigned char instantiate_members(TemplClassInst *state, Boolean force)
#else
unsigned char instantiate_members(TemplClass *templ, TemplClassInst *state, char force)
#endif
{
    Object *entry;
    char functionResult;
    char entryResult;
    char changed;
    CScopeObjectIterator iterator;
    changed = 0;
    if (force == 0 && state->is_extern != 0)
        return (char)0;
    CScope_InitObjectIterator(&iterator, state->theclass.nspace);
    entry = CScope_NextObjectIteratorObject(&iterator);
    while (entry != NULL) {
        if (IS_MEMBER_FUNCTION(entry)) {
            if ((force != 0 || (entry->flags & 2) != 0) &&
                (TYPE_FUNC(entry->type)->flags & (FUNC_AUTO_GENERATED | FUNC_DEFINED)) == 0) {
                functionResult = GEN_MEMBER_FUNCTION_INSTANCE(state, entry, force);
                if (functionResult != 0 && (TYPE_FUNC(entry->type)->flags & FUNC_DEFINED) != 0)
                    changed = 1;
            }
        } else if (state->static_instantiated == 0 && entry->datatype == DDATA && (entry->qual & Q_INLINE_DATA) == 0 &&
                   (entry->flags & 4) == 0) {
            entryResult = GEN_MEMBER_DATA_INSTANCE(state, entry, force);
            if (entryResult != 0)
                changed = 1;
        }
        entry = CScope_NextObjectIteratorObject(&iterator);
    }
    state->static_instantiated = 1;
    return changed;
}

Boolean CTemplateNew_InstantiatePendingTemplates(void)
{
    Boolean result;
    TemplClass *node;
    TemplateFunction *nspace;
    TemplClassInst *classEntry;
    TemplClass *classTemplate;
    TemplPartialSpec *pair;
    TemplClassInst *nestedClass;
    NameSpaceObjectList *found;
    TemplFuncInstance *entry;

    result = 0;
    node = class_template_list;
    if (node != NULL) {
        do {
            for (classEntry = node->instances; classEntry != NULL; classEntry = classEntry->next) {
                if ((classEntry->theclass.flags & CLASS_IS_TEMPL_INST) != 0 && classEntry->is_specialized == 0 &&
                    (classTemplate = classEntry->templ, INSTANTIATE_MEMBERS(classTemplate, classEntry, 0)))
                    result = 1;
            }
            for (pair = node->pspecs; pair != NULL; pair = pair->next) {
                for (nestedClass = pair->templ->instances; nestedClass != NULL; nestedClass = nestedClass->next) {
                    if ((nestedClass->theclass.flags & CLASS_IS_TEMPL_INST) != 0 && nestedClass->is_specialized == 0 &&
                        INSTANTIATE_MEMBERS(pair->templ, nestedClass, 0))
                        result = 1;
                }
            }
            node = node->next;
        } while (node != NULL);
    }

    for (nspace = templateFunctions; nspace != NULL; nspace = nspace->next) {
        for (entry = nspace->instances; entry != NULL; entry = entry->next) {
            if (entry->is_instantiated == 0 && entry->is_specialized == 0) {
#if VERSION >= VERSION_GC_1_3
                if ((entry->object->flags & 2) == 0 || (TYPE_FUNC(entry->object->type)->flags & FUNC_DEFINED) != 0)
                    continue;
#else
                found = CScope_FindName(entry->object->nspace, entry->object->name);
                while (found != NULL) {
                    if (found->object->otype == OT_OBJECT &&
                        iscpp_typeequal(entry->object->type, OBJECT(found->object)->type) != 0)
                        break;
                    found = found->next;
                }
                if (!((found == NULL && (entry->object->flags & 2) != 0 &&
                       (TYPE_FUNC(entry->object->type)->flags & FUNC_DEFINED) == 0) ||
                      (found != NULL && (TYPE_FUNC(OBJECT(found->object)->type)->flags & FUNC_DEFINED) == 0 &&
                       (OBJECT(found->object)->flags & 2) != 0)))
                    continue;
#endif
                entry->is_instantiated = 1;
                if (CTemplateNew_InstantiateFunction(nspace, entry, 0))
                    result = 1;
            }
        }
    }
    return result;
}

Boolean CTemplateNew_InstantiateInlineTemplateObject(Object *obj)
{
    ObjectTemplated *node;
    TemplClassInst *theclass;
    Object *func;
    TemplateMember *entry;

    CError_ASSERT(ASSERT_LINE(1981, 2422), obj->type->type == TYPEFUNC && (obj->qual & Q_IS_TEMPLATED));
    if (!(TYPE_FUNC(obj->type)->flags & FUNC_DEFINED)) {
        theclass = (TemplClassInst *)TYPE_METHOD(obj->type)->theclass;
        if (!theclass->is_specialized) {
            node = (ObjectTemplated *)obj;
            func = node->parent;
            if (func->qual & Q_INLINE) {
                entry = CTemplateClass_ResolveRelatedClass(theclass->templ)->members;
                for (; entry != NULL; entry = entry->next) {
                    obj->qual |= Q_INLINE;
                    if (entry->object == func) {
                        CTemplTool_MergeArgNames(entry->object->type, obj->type);
                        CInline_AddFunctionPrecNode(obj, &theclass->theclass, &entry->fileoffset, &entry->stream, 0);
                        return 1;
                    }
                }
            }
        }
    }
    return 0;
}
