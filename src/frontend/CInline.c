#define CERROR_FILE "CInline.c"
#include "compiler/common.h"
#include "compiler/CInline.h"
#include "compiler/enode.h"
#include "compiler/objects.h"
#include "compiler/scopes.h"
#include "compiler/types.h"
#include "compiler/BE_symbol.h"
#include "compiler/CABI.h"
#include "compiler/CClass.h"
#include "compiler/CDecl.h"
#include "compiler/CError.h"
#include "compiler/CException.h"
#include "compiler/CExpr.h"
#include "compiler/CExpr2.h"
#include "compiler/CFunc.h"
#include "compiler/CInit.h"
#include "compiler/CInt64.h"
#include "compiler/CMachine.h"
#include "compiler/CMangler.h"
#include "compiler/COptimizer.h"
#include "compiler/CObjC.h"
#include "compiler/CObjCModern.h"
#include "compiler/CParser.h"
#include "compiler/CPrec.h"
#include "compiler/CPrep.h"
#include "compiler/CPrepTokenizer.h"
#include "compiler/CScope.h"
#include "compiler/CTemplateFunc.h"
#include "compiler/CTemplateNew.h"
#include "compiler/CTemplateTools.h"
#include "compiler/CodeGen.h"
#include "compiler/CompilerTools.h"
#include "compiler/DWARF.h"
#include "compiler/DumpIR.h"
#include "compiler/ELF_Endian.h"
#include "compiler/IROUseDef.h"
#include "compiler/InlineAsm.h"
#include "compiler/InlineAsmPPC.h"
#include "compiler/IroBitVect.h"
#include "compiler/IroCSE.h"
#include "compiler/IroJump.h"
#include "compiler/IroLoop.h"
#include "compiler/IroVars.h"
#include "compiler/ObjGen_PPC_EABI.h"
#include "compiler/PCode.h"
#include "compiler/Registers.h"
#include "compiler/Switch.h"
#include "driver/CLPluginRequests.h"
#include "driver/CLPlugins.h"
#include "driver/CWParserPluginsPrivate.h"
#include "driver/CWPluginsPrivate.h"
#include "driver/Files.h"
#include "version.h"
#include <string.h>

#include "compiler/ENode.h"

#if VERSION >= VERSION_GC_1_3
#define ASSERT_LINE(old, current) (current)
#else
#define ASSERT_LINE(old, current) (old)
#endif

#if VERSION >= VERSION_GC_2_7
#define INLINE_STATEMENT_LIMIT 30
#else
#define INLINE_STATEMENT_LIMIT 15
#endif

struct CPrecNode *pendingInlineWork;
SInt32 data_00587184;
UInt32 function_tokenoffset;
#if VERSION >= VERSION_GC_2_7
HashNameNode *function_sourcefilepath;
#endif
UInt32 function_token_line;
Boolean anyerrors;

#if VERSION >= VERSION_GC_1_3
struct UIDTemp {
    struct UIDTemp *next;
    Object *object;
    SInt32 uid;
};
#endif

#pragma options align = mac68k
static EvalMode evalMode;
static AllocState alloc_state;
static struct MemoNode *memo_list;
static Object **data_00582456;
static struct InlineSlot *data_0058245a;
static struct CInlineVar *data_0058245e;
static struct CInlineVar *data_00582462;
static char inline_call_seen;
static char data_00582467;
static SInt16 data_00582468;
static struct IFixup *fixup_list;
static struct Statement *inline_statements;
static struct ENode *inline_call_expressions[16];
static short inline_call_count;
static char inline_statement_mode;
static char data_005824b5;
static struct InlineNode *deferredInlineNodes;
static struct CPrecNode *pending_prec_nodes;
static struct InlineObjectEntry *undefined_function_objects;
#if VERSION >= VERSION_GC_1_3
static Object *cinline_generating_function;
static Boolean cinline_generating_recursive;
static SInt32 inline_max_size;
static struct UIDTemp *cinline_uid_temps;
static Statement *cinline_cur_serial_stmt;
static Statement *cinline_serial_stmt;
#endif
static Boolean dispatching_deferred_node;
static char data_005824c3;
#pragma options align = reset

static ENode *adjust(ENode *f, ENode *e);
static ENode *get_input(SInt32 index);
static SInt32 MemoFirst(ENode *key);
static SInt32 CInline_Memo(ENode *key);
static ENode *CInline_CopyConst(ENode *e);
static void add_chain(ChainRec **head, Statement *node, IStmtRec *ent);
static ENode *gen_expr_save(void *x);

static inline TemplClassInst *CInline_FindNestedTemplInst(TypeClass *tclass)
{
    NameSpace *nspace;

    while (tclass != NULL) {
        if ((tclass->flags & CLASS_IS_TEMPL_INST) != 0)
            return (TemplClassInst *)tclass;
        if (copts.template_patch == 0)
            break;
        nspace = tclass->nspace->parent;
        tclass = NULL;
        while (nspace != NULL) {
            if (nspace->theclass != NULL) {
                tclass = nspace->theclass;
                break;
            }
            nspace = nspace->parent;
        }
    }
    return NULL;
}

static inline Boolean CInline_Cleanup(Statement *stmt)
{
    struct InlineObjectEntry *list;
    while (stmt != NULL) {
        if (stmt->dobjstack != NULL)
            add_undefined_exception_function_objects(stmt->dobjstack);
        switch (stmt->type) {
            case ST_NOP:
            case ST_LABEL:
            case ST_GOTO:
            case ST_BEGINCATCH:
            case ST_ENDCATCH:
            case ST_ENDCATCHDTOR:
            case ST_ASM:
                break;
            case ST_RETURN:
                if (stmt->expr == NULL)
                    break;
            case ST_EXPRESSION:
            case ST_SWITCH:
            case ST_IFGOTO:
            case ST_IFNGOTO:
            case ST_GOTOEXPR:
                CExpr_SearchExprTree(stmt->expr, forward_objref, 1, EOBJREF);
                break;
            default:
                CError_FATAL(ASSERT_LINE(3658, 4368));
        }
        stmt = stmt->next;
    }
    list = undefined_function_objects;
    return fn_0050f120(list);
}

static inline void CInline_EnsurePending(Object *obj)
{
    CPrecNode *p;
    for (p = pending_prec_nodes; p != NULL; p = p->next) {
        if (p->obj == obj)
            return;
    }
    p = galloc(sizeof(CPrecNode));
    memclrw(p, sizeof(CPrecNode));
    p->kind = 3;
    p->obj = obj;
    p->next = pending_prec_nodes;
    pending_prec_nodes = p;
}

static inline void CInline_MovePending(Object *obj)
{
    CPrecNode **prev = &pendingInlineWork;
    CPrecNode *node;
    for (; (node = *prev) != NULL; prev = &node->next) {
        if (obj == node->obj) {
            *prev = node->next;
            node->next = pending_prec_nodes;
            pending_prec_nodes = node;
            TYPE_FUNC(obj->type)->flags &= ~FUNC_INLINE_PENDING;
            return;
        }
    }
    CError_FATAL(ASSERT_LINE(3789, 4499));
}

static inline SInt32 CInline_FindIndex(UInt32 target, Statement **list)
{
    SInt32 i;
    Statement *p;
    UInt32 t = target;

    i = 0;
    p = *list;
    while (p) {
        if ((UInt32)p == t)
            return i;
        p = p->next;
        i++;
    }
    CError_FATAL(ASSERT_LINE(2820, 3517));
    return 0;
}

static inline void CInline_StoreIndex(IStmtRec *sp, Statement **list, Statement *target)
{
    sp->data.targetIndex = (SInt16)CInline_FindIndex((UInt32)target, list);
}

static inline void CInline_SaveVars(ObjectList *ol, CInlineVar **cursor, UInt8 first, CInlineVar *initial)
{
    Object *o;
    UInt8 v;
    *cursor = initial;

    for (; ol != NULL; ol = ol->next) {
        if (first || ol->object->datatype == DLOCAL) {
            (*cursor)->name = ol->object->name;
            (*cursor)->type = ol->object->type;
            (*cursor)->qual = ol->object->qual;
            o = ol->object;
            switch ((SInt16)o->sclass) {
                case 0:
                    v = 0;
                    break;
                case 0x101:
                    v = 1;
                    break;
                case 0x100:
                    v = 2;
                    break;
                default:
                    CError_FATAL(ASSERT_LINE(1068, 1204));
            }
            if (o->flags & 2)
                v |= 0x80;
            (*cursor)->storageFlags = v;
            (*cursor)->used = 0;
            (*cursor)->dirty = first;
            (*cursor)++;
        }
    }
}

static inline ENode *CInline_GetName(ENode *name)
{
    evalMode = 2;
    memo_list = NULL;
    alloc_state = 1;
    return fn_00513240(name);
}

static inline void SaveName(IStmtRec *sp, ENode *name)
{
    ENode *str = CInline_GetName(name);
    fn_005130b0(str, 0);
    sp->data.operand = str;
}

static inline void CopyStatementExpression(ExceptionAction *copy, ExceptionAction *source, char copyExpressions)
{
    copy->data.slots[0] = CInline_GetObjectByIndex(source->data.operands[0].value, copyExpressions);
    copy->data.slots[1] = source->data.slots[1];
}

static inline SInt16 inline_statement_count(const CInlineInfo *info)
{
    return info->nstmts;
}

static inline ENode *InlineArgument(ENode *expr)
{
    char savedFlag = alloc_state;
    char savedMode;
    struct MemoNode *savedState;
    ENode *result;
    alloc_state = 1;
    savedMode = evalMode;
    evalMode = 4;
    savedState = memo_list;
    memo_list = NULL;
    result = fn_00513240(expr);
    alloc_state = savedFlag;
    evalMode = savedMode;
    memo_list = savedState;
    return result;
}

static inline ENode *InlineWrapResult(ENode *expr)
{
    ENode *wrapped;
    if (expr->type == EFORCELOAD) {
        wrapped = expr;
    } else {
        data_005824c3 = 0;
        CExpr_SearchExprTree(expr, fn_005129f0, 3, 4, 54, 55);
        if (data_005824c3 == 0) {
            wrapped = expr;
        } else {
            wrapped = lalloc(sizeof(ENode));
            *wrapped = *expr;
            wrapped->type = EFORCELOAD;
            wrapped->data.monadic = expr;
        }
    }
    return wrapped;
}

static inline SInt16 inline_member_index(HashNameNode *name)
{
    Statement *entry = inline_statements;
    SInt16 index = 0;
    for (; entry != NULL; entry = entry->next, index++)
        if (entry->type == ST_LABEL && entry->label->uniquename == name)
            return index;
    CError_FATAL(ASSERT_LINE(629, 742));
    return 0;
}

static inline void inline_local_index(Object *object, int *index)
{
    ObjectList *local = locals;
    *index = 0;
    while (local != NULL) {
        if (local->object->datatype == DLOCAL) {
            if (local->object == object)
                return;
            (*index)++;
        }
        local = local->next;
    }
    *index = -1;
}

static inline int FindInlineObjectIndex(Object *object)
{
    ObjectList *candidate;
    int index;

    candidate = locals;
    for (index = 0; candidate != NULL; candidate = candidate->next) {
        if (candidate->object->datatype == DLOCAL) {
            if (candidate->object == object)
                return index;
            index++;
        }
    }
    return -1;
}

static inline Boolean InlineObjectModifiable(Object *obj)
{
    if (obj->datatype == DLOCAL && !(obj->flags & 2))
        return 0;
#if VERSION >= VERSION_GC_1_3
    if (is_const_object(obj))
        return 0;
#else
    if ((signed char)obj->type->type >= 11) {
        if (TYPE_POINTER(obj->type)->qual & Q_CONST)
            return 0;
    } else if (obj->qual & Q_CONST)
        return 0;
#endif
    return 1;
}

static inline ENode *CInline_ArrayInitializer(ENode *expr)
{
    return ((ENodeList *)expr->data.newexception.initexpr)->node;
}

void fn_00514220(void)
{
    deferredInlineNodes = NULL;
    pending_prec_nodes = NULL;
    pendingInlineWork = NULL;
    dispatching_deferred_node = 0;
    return;
}

ENode *fold_constants(ENode *node)
{
    ENode *operand;
    ENode *right;
    ENode *left;
    ENodeList *arg;

    switch (node->type) {
        case EINTCONST:
        case EFLOATCONST:
        case ESTRINGCONST:
        case EOBJREF:
        case EPRECOMP:
        case ETEMP:
        case ELABEL:
        case EOBJLIST:
        case EINSTRUCTION:
        case EVECTOR128CONST:
            return node;

        case EMONMIN:
        case EBINNOT:
        case ELOGNOT:
            node->data.monadic = fold_constants(node->data.monadic);
            switch ((operand = node->data.monadic)->type) {
                case EINTCONST:
                    if (((UInt8 *)node)[0] != ELOGNOT) {
                        operand->data.intval =
                            CMach_CalcIntMonadic(node->rtype, CParser_GetOperator(node->type), operand->data.intval);
                    } else {
                        operand->data.intval = CInt64_Not(operand->data.intval);
                    }
                    operand->rtype = node->rtype;
                    return operand;
                case EFLOATCONST:
                    if (((UInt8 *)node)[0] == ELOGNOT) {
                        operand->type = EINTCONST;
                        {
                            SInt32 value = CMach_FloatIsZero(operand->data.floatval.data.value);
                            operand->data.intval.lo = value;
                            operand->data.intval.hi = value < 0 ? -1 : 0;
                        }
                    } else {
                        operand->data.floatval = CMach_CalcFloatMonadic(node->rtype, CParser_GetOperator(node->type),
                                                                        operand->data.floatval.data.value);
                    }
                    operand->rtype = node->rtype;
                    return operand;
            }
            return node;

        case ETYPCON:
            node->data.monadic = fold_constants(node->data.monadic);
            switch (node->data.monadic->type) {
                case EINTCONST: {
                    SInt8 typeKind = node->rtype->type;
                    switch (typeKind) {
                        case TYPEFLOAT:
                            node->type = EFLOATCONST;
                            node->data.floatval = CMach_CalcFloatConvertFromInt(node->data.monadic->rtype,
                                                                                node->data.monadic->data.intval);
                            return node;
                        case TYPEINT:
                            node->type = EINTCONST;
                            node->data.intval = CExpr_IntConstConvert(node->rtype, node->data.monadic->rtype,
                                                                      node->data.monadic->data.intval);
                            break;
                    }
                    break;
                }
                case EFLOATCONST: {
                    SInt8 typeKind = node->rtype->type;
                    switch (typeKind) {
                        case TYPEFLOAT:
                            node->type = EFLOATCONST;
                            node->data.floatval =
                                CMachine_RoundFloatToType(node->rtype, node->data.monadic->data.floatval);
                            return node;
                        case TYPEINT:
                            node->type = EINTCONST;
                            node->data.intval = CMach_CalcIntConvertFromFloat(
                                node->rtype, node->data.monadic->data.floatval.data.value);
                            return node;
                    }
                    break;
                }
            }
            return node;

        case EPOSTINC:
        case EPOSTDEC:
            node->data.monadic = fold_constants(node->data.monadic);
            switch ((operand = node->data.monadic)->type) {
                case EINTCONST:
                case EFLOATCONST:
                    operand->rtype = node->rtype;
                    return node->data.monadic;
            }
            return node;

        case EPREINC:
        case EPREDEC:
        case EINDIRECT:
        case EFORCELOAD:
        case EBITFIELD:
            node->data.monadic = fold_constants(node->data.monadic);
            return node;

        case EMUL:
        case EDIV:
        case EMODULO:
        case EADD:
        case ESUB:
        case ESHL:
        case ESHR:
        case EAND:
        case EXOR:
        case EOR:
            node->data.diadic.left = fold_constants(node->data.diadic.left);
            node->data.diadic.right = fold_constants(node->data.diadic.right);
            if (node->data.diadic.left->type == node->data.diadic.right->type) {
                left = node->data.diadic.left;
                switch (left->type) {
                    case EINTCONST:
                        left->data.intval =
                            CMach_CalcIntDiadic(node->rtype, node->data.diadic.left->data.intval,
                                                CParser_GetOperator(node->type), node->data.diadic.right->data.intval);
                        left->rtype = node->rtype;
                        return left;
                    case EFLOATCONST:
                        left->data.floatval = CMach_CalcFloatDiadic(node->rtype, node->data.diadic.left->data.floatval,
                                                                    CParser_GetOperator(node->type),
                                                                    node->data.diadic.right->data.floatval);
                        left->rtype = node->rtype;
                        return left;
                }
            }
            return node;

        case ELESS:
        case EGREATER:
        case ELESSEQU:
        case EGREATEREQU:
        case EEQU:
        case ENOTEQU:
            node->data.diadic.left = fold_constants(node->data.diadic.left);
            node->data.diadic.right = fold_constants(node->data.diadic.right);
            if (node->data.diadic.left->type == node->data.diadic.right->type) {
                left = node->data.diadic.left;
                switch (left->type) {
                    case EINTCONST:
                        left->data.intval =
                            CMach_CalcIntDiadic(left->rtype, node->data.diadic.left->data.intval,
                                                CParser_GetOperator(node->type), node->data.diadic.right->data.intval);
                        left->rtype = node->rtype;
                        return left;
                    case EFLOATCONST: {
                        ENode *floatRight = node->data.diadic.right;
                        Boolean value = CMach_CalcFloatDiadicBool(
                            left->rtype, node->data.diadic.left->data.floatval.data.value,
                            CParser_GetOperator(node->type), floatRight->data.floatval.data.value);
                        SInt32 integerValue = value;
                        left->data.intval.lo = integerValue;
                        left->data.intval.hi = integerValue < 0 ? -1 : 0;
                        left->type = EINTCONST;
                        left->rtype = node->rtype;
                        return left;
                    }
                }
            }
            return node;

        case ELAND:
            node->data.diadic.left = fold_constants(node->data.diadic.left);
            if (iszero(node->data.diadic.left)) {
                return node->data.diadic.left;
            }
            if (isnotzero(node->data.diadic.left)) {
                right = fold_constants(node->data.diadic.right);
                if (right->type != EINTCONST) {
                    operand = makemonadicnode(right, ELOGNOT);
                    operand->rtype = CParser_GetBoolType();
                    right = makemonadicnode(operand, ELOGNOT);
                } else {
                    right->data.intval = CInt64_Not(CInt64_Not(right->data.intval));
                }
                return right;
            }
            node->data.diadic.right = fold_constants(node->data.diadic.right);
            if (isnotzero(node->data.diadic.right)) {
                left = fold_constants(node->data.diadic.left);
                if (left->type != EINTCONST) {
                    operand = makemonadicnode(left, ELOGNOT);
                    operand->rtype = CParser_GetBoolType();
                    left = makemonadicnode(operand, ELOGNOT);
                } else {
                    left->data.intval = CInt64_Not(CInt64_Not(left->data.intval));
                }
                return left;
            }
            return node;

        case ELOR:
            node->data.diadic.left = fold_constants(node->data.diadic.left);
            if (iszero(node->data.diadic.left)) {
                right = fold_constants(node->data.diadic.right);
                if (right->type != EINTCONST) {
                    operand = makemonadicnode(right, ELOGNOT);
                    operand->rtype = CParser_GetBoolType();
                    right = makemonadicnode(operand, ELOGNOT);
                } else {
                    right->data.intval = CInt64_Not(CInt64_Not(right->data.intval));
                }
                return right;
            }
            if (isnotzero(node->data.diadic.left)) {
                left = fold_constants(node->data.diadic.left);
                if (left->type != EINTCONST) {
                    operand = makemonadicnode(left, ELOGNOT);
                    operand->rtype = CParser_GetBoolType();
                    left = makemonadicnode(operand, ELOGNOT);
                } else {
                    left->data.intval = CInt64_Not(CInt64_Not(left->data.intval));
                }
                return left;
            }
            node->data.diadic.right = fold_constants(node->data.diadic.right);
            if (iszero(node->data.diadic.right)) {
                left = fold_constants(node->data.diadic.left);
                if (left->type != EINTCONST) {
                    operand = makemonadicnode(left, ELOGNOT);
                    operand->rtype = CParser_GetBoolType();
                    left = makemonadicnode(operand, ELOGNOT);
                } else {
                    left->data.intval = CInt64_Not(CInt64_Not(left->data.intval));
                }
                return left;
            }
            return node;

        case EASS:
        case EMULASS:
        case EDIVASS:
        case EMODASS:
        case EADDASS:
        case ESUBASS:
        case ESHLASS:
        case ESHRASS:
        case EANDASS:
        case EXORASS:
        case EORASS:
        case ECOMMA:
        case EROTL:
        case EROTR:
            node->data.diadic.left = fold_constants(node->data.diadic.left);
            node->data.diadic.right = fold_constants(node->data.diadic.right);
            return node;

        case ECOND:
            node->data.cond.cond = fold_constants(node->data.cond.cond);
            if (isnotzero(node->data.cond.cond)) {
                return fold_constants(node->data.cond.expr1);
            }
            if (iszero(node->data.cond.cond)) {
                return fold_constants(node->data.cond.expr2);
            }
            node->data.cond.expr1 = fold_constants(node->data.cond.expr1);
            node->data.cond.expr2 = fold_constants(node->data.cond.expr2);
            return node;

        case EMFPOINTER:
            node->data.diadic.left = fold_constants(node->data.diadic.left);
            node->data.diadic.right = fold_constants(node->data.diadic.right);
            return node;

        case EFUNCCALL:
        case EFUNCCALLP:
            node->data.funccall.funcref = fold_constants(node->data.funccall.funcref);
            for (arg = node->data.funccall.args; arg; arg = arg->next)
                arg->node = fold_constants(arg->node);
            return node;

        case ENULLCHECK:
            node->data.diadic.left = fold_constants(node->data.diadic.left);
            node->data.diadic.right = fold_constants(node->data.diadic.right);
            return node;

        case EMEMBER:
            arg = (ENodeList *)node->data.funccall.funcref;
            if ((operand = arg->node) != NULL) {
                operand = fold_constants(operand);
                arg = (ENodeList *)node->data.funccall.funcref;
                arg->node = operand;
            }
            return node;

        default:
            CError_FATAL(ASSERT_LINE(411, 421));
            return node;
    }
}

unsigned int CInline_GetObjectIndex(Object *object)
{
    ObjectList *entry;
    int index;

    if (object != NULL) {
        for (entry = arguments, index = 0; entry != NULL; entry = entry->next, index++) {
            if (entry->object == object) {
                data_0058245e[index].used = 1;
                data_0058245e[index].dirty = 0;
                return index + 0x80000001U;
            }
        }

        index = FindInlineObjectIndex(object);
        if (index < 0)
            CError_FATAL(ASSERT_LINE(455, 465));
        data_00582462[index].used = 1;
        return index + 1;
    }
    return 0;
}

Boolean fn_00513910(ENode *expr)
{
    Object *object;
    for (;;) {
        switch (expr->type) {
            case EINTCONST:
            case EFLOATCONST:
            case EOBJREF:
            case EARGOBJ:
            case ELOCOBJ:
            case EVECTOR128CONST:
            case EOBJLIST:
                return 0;
            case ESTRINGCONST:
                return copts.dont_reuse_strings;
            case EMEMBER:
                if (CInline_ArrayInitializer(expr) != NULL)
                    return fn_00513910(CInline_ArrayInitializer(expr));
                return 0;
            case EINDIRECT:
                if (expr->data.monadic->type == EOBJREF) {
                    object = expr->data.monadic->data.objref;
                    return InlineObjectModifiable(object);
                }
                return 1;
            case EPOSTINC:
            case EPOSTDEC:
            case EPREINC:
            case EPREDEC:
            case EFORCELOAD:
            case EASS:
            case EMULASS:
            case EDIVASS:
            case EMODASS:
            case EADDASS:
            case ESUBASS:
            case ESHLASS:
            case ESHRASS:
            case EANDASS:
            case EXORASS:
            case EORASS:
            case EFUNCCALL:
            case EFUNCCALLP:
            case EMFPOINTER:
            case ENULLCHECK:
            case EPRECOMP:
            case ETEMP:
            case ELABEL:
            case EINSTRUCTION:
                return 1;
            case EMONMIN:
            case EBINNOT:
            case ELOGNOT:
            case ETYPCON:
            case EBITFIELD:
                expr = expr->data.monadic;
                break;
            case EMUL:
            case EDIV:
            case EMODULO:
            case EADD:
            case ESUB:
            case ESHL:
            case ESHR:
            case ELESS:
            case EGREATER:
            case ELESSEQU:
            case EGREATEREQU:
            case EEQU:
            case ENOTEQU:
            case EAND:
            case EXOR:
            case EOR:
            case ELAND:
            case ELOR:
            case ECOMMA:
            case EROTL:
            case EROTR:
                if (fn_00513910(expr->data.diadic.left))
                    return 1;
                expr = expr->data.diadic.right;
                break;
            case ECOND:
                if (fn_00513910(expr->data.cond.cond))
                    return 1;
                if (fn_00513910(expr->data.cond.expr1))
                    return 1;
                expr = expr->data.cond.expr2;
                break;
            default:
                CError_FATAL(ASSERT_LINE(576, 582));
                break;
        }
    }
}

#if VERSION >= VERSION_GC_1_3
Boolean CInline_ExpressionHasSideEffect(ENode *expr)
{
    for (;;) {
        switch (expr->type) {
            case EINTCONST:
            case EFLOATCONST:
            case ESTRINGCONST:
            case EOBJREF:
            case EPRECOMP:
            case ETEMP:
            case EARGOBJ:
            case ELOCOBJ:
            case ELABEL:
            case EOBJLIST:
            case EVECTOR128CONST:
                return 0;
            case EPOSTINC:
            case EPOSTDEC:
            case EPREINC:
            case EPREDEC:
            case EASS:
            case EMULASS:
            case EDIVASS:
            case EMODASS:
            case EADDASS:
            case ESUBASS:
            case ESHLASS:
            case ESHRASS:
            case EANDASS:
            case EXORASS:
            case EORASS:
            case EFUNCCALL:
            case EFUNCCALLP:
            case EINSTRUCTION:
                return 1;
            case EINDIRECT:
            case EMONMIN:
            case EBINNOT:
            case ELOGNOT:
            case EFORCELOAD:
            case ETYPCON:
            case EBITFIELD:
                expr = expr->data.monadic;
                break;
            case EMUL:
            case EDIV:
            case EMODULO:
            case EADD:
            case ESUB:
            case ESHL:
            case ESHR:
            case ELESS:
            case EGREATER:
            case ELESSEQU:
            case EGREATEREQU:
            case EEQU:
            case ENOTEQU:
            case EAND:
            case EXOR:
            case EOR:
            case ELAND:
            case ELOR:
            case ECOMMA:
            case EROTL:
            case EROTR:
                if (CInline_ExpressionHasSideEffect(expr->data.diadic.left))
                    return 1;
                expr = expr->data.diadic.right;
                break;
            case EMEMBER:
                if (expr->data.emember->expr)
                    return CInline_ExpressionHasSideEffect(expr->data.emember->expr);
                return 0;
            case EMFPOINTER:
                if (CInline_ExpressionHasSideEffect(expr->data.diadic.left))
                    return 1;
                expr = expr->data.diadic.right;
                break;
            case ENULLCHECK:
                if (CInline_ExpressionHasSideEffect(expr->data.diadic.left))
                    return 1;
                expr = expr->data.diadic.right;
                break;
            case ECOND:
                if (CInline_ExpressionHasSideEffect(expr->data.cond.cond))
                    return 1;
                if (CInline_ExpressionHasSideEffect(expr->data.cond.expr1))
                    return 1;
                expr = expr->data.cond.expr2;
                break;
            default:
                CError_FATAL(689);
                break;
        }
    }
}
#endif

ENodeList *copy_enode_list(ENodeList *values)
{
    ENodeList *head;
    ENodeList *tail;
    ENodeList *node;

    head = NULL;
    if (values != NULL) {
        do {
            if (alloc_state != '\0') {
                node = galloc(sizeof(ENodeList));
            } else {
                node = lalloc(sizeof(ENodeList));
            }
            node->node = fn_00513240(values->node);
            node->next = NULL;
            if (head != NULL) {
                tail->next = node;
                tail = node;
            } else {
                head = tail = node;
            }
            values = values->next;
        } while (values != NULL);
    }
    return head;
}

ENode *fn_00513240(ENode *expr)
{
    ENode *node;
    ObjectList *objects;
    int index;
    Object *object;

    if (alloc_state)
        node = galloc(sizeof(ENode));
    else
        node = lalloc(sizeof(ENode));
    for (;;) {
        *node = *expr;
        switch (node->type) {
            case ETEMPLDEP:
                switch (node->data.templdep.subtype) {
                    case TDE_CAST: {
                        ENodeList *values = node->data.templdep.u.cast.args;
                        values = copy_enode_list(values);
                        node->data.templdep.u.cast.args = values;
                        break;
                    }
                    case TDE_SOURCEREF:
                        node->data.templdep.u.sourceref.expr = fn_00513240(node->data.templdep.u.sourceref.expr);
                        break;
#if VERSION >= VERSION_GC_1_3
                    case TDE_ADDRESS_OF:
                        node->data.templdep.u.monadic = fn_00513240(node->data.templdep.u.monadic);
                        break;
                    case TDE_ALIGNOF:
#endif
                    case TDE_PARAM:
                    case TDE_SIZEOF:
                    case TDE_QUALNAME:
                    case TDE_OBJ:
                        break;
                    default:
                        CError_FATAL(ASSERT_LINE(722, 840));
                }
                break;
            case ETEMP:
#if VERSION >= VERSION_GC_1_3
                if (evalMode == EM_ARG && node->data.diadic.right != NULL)
#else
                if (node->data.diadic.right != NULL)
#endif
                    node->data.diadic.right = (ENode *)MemoFirst(node->data.diadic.right);
                break;
            case ELABEL:
                switch (evalMode) {
                    case EM_REG: {
                        SInt16 memberIndex = inline_member_index(node->data.label->uniquename);
                        node->data.longval = memberIndex;
                        return node;
                    }
                    case EM_ARG:
                    case EM_LOCAL: {
                        IFixup *entry;
                        entry = lalloc(sizeof(IFixup));
                        entry->next = fixup_list;
                        fixup_list = entry;
                        entry->labelIndex = node->data.longval;
                        entry->destination = (CLabel **)&node->data.longval;
                        return node;
                    }
                }
                break;
            case EPOSTINC:
            case EPOSTDEC:
            case EPREINC:
            case EPREDEC:
            case EMONMIN:
            case EBINNOT:
            case ELOGNOT:
            case EFORCELOAD:
            case ETYPCON:
            case EBITFIELD:
                node->data.monadic = fn_00513240(node->data.monadic);
                break;
            case EMUL:
            case EMULV:
            case EDIV:
            case EMODULO:
            case EADDV:
            case ESUBV:
            case EADD:
            case ESUB:
            case ESHL:
            case ESHR:
            case ELESS:
            case EGREATER:
            case ELESSEQU:
            case EGREATEREQU:
            case EEQU:
            case ENOTEQU:
            case EAND:
            case EXOR:
            case EOR:
            case ELAND:
            case ELOR:
            case EASS:
            case EMULASS:
            case EDIVASS:
            case EMODASS:
            case EADDASS:
            case ESUBASS:
            case ESHLASS:
            case ESHRASS:
            case EANDASS:
            case EXORASS:
            case EORASS:
            case ECOMMA:
            case EPMODULO:
            case EROTL:
            case EROTR:
            case EBCLR:
            case EBTST:
            case EBSET:
                node->data.diadic.left = fn_00513240(node->data.diadic.left);
                node->data.diadic.right = fn_00513240(node->data.diadic.right);
                break;
            case ECOND:
                node->data.cond.cond = fn_00513240(node->data.cond.cond);
                node->data.cond.expr1 = fn_00513240(node->data.cond.expr1);
                node->data.cond.expr2 = fn_00513240(node->data.cond.expr2);
                break;
            case EMFPOINTER:
                node->data.diadic.left = fn_00513240(node->data.diadic.left);
                node->data.diadic.right = fn_00513240(node->data.diadic.right);
                break;
            case EFUNCCALL:
            case EFUNCCALLP:
                node->data.funccall.funcref = fn_00513240(node->data.funccall.funcref);
                node->data.funccall.args = copy_enode_list(node->data.funccall.args);
                break;
            case ENULLCHECK:
                node->data.cond.expr2 = (ENode *)CInline_Memo(node->data.cond.expr2);
                node->data.diadic.left = fn_00513240(node->data.diadic.left);
                node->data.diadic.right = fn_00513240(node->data.diadic.right);
                break;
            case EPRECOMP:
                node->data.monadic = (ENode *)CInline_Memo(node->data.monadic);
                break;
            case EINDIRECT: {
                MemoNode *saved_list;
                EvalMode saved_mode;
                AllocState saved_flag;
                ENode *input;
                ENode *copy;
                ENode *result;
                if (evalMode == EM_LOCAL) {
                    if (node->data.monadic->type == EARGOBJ) {
                        if (data_0058245a[node->data.monadic->data.longval].var == NULL) {
                            if (data_0058245a[node->data.monadic->data.longval].expr == NULL)
                                CError_FATAL(ASSERT_LINE(792, 910));
                            (void)data_0058245a[node->data.monadic->data.longval].expr;
                            input = get_input(node->data.monadic->data.longval);
                            saved_flag = alloc_state;
                            alloc_state = AS_GLOBAL;
                            saved_mode = evalMode;
                            evalMode = EM_LOCAL;
                            saved_list = memo_list;
                            memo_list = NULL;
                            copy = fn_00513240(input);
                            result = copy;
                            alloc_state = saved_flag;
                            evalMode = saved_mode;
                            memo_list = saved_list;
                            (void)expr->rtype, (void)copy->rtype;
                            result = adjust(copy, expr);
                            return result;
                        }
                    }
                }
                node->data.monadic = fn_00513240(node->data.monadic);
                break;
            }
            case EOBJREF: {
                UInt8 datatype;
                if (evalMode != EM_REG)
                    break;
                if ((datatype = expr->data.objref->datatype) == DALIAS) {
                    CExpr_AliasTransform(expr);
                    continue;
                }
                if (datatype == DDATA)
                    return node;
                for (objects = arguments, index = 0; objects != NULL; objects = objects->next, index++)
                    if (objects->object == node->data.objref) {
                        node->type = EARGOBJ;
                        node->data.longval = index;
                        return node;
                    }
                object = node->data.objref;
                inline_local_index(object, &index);
                if (index >= 0) {
                    node->type = ELOCOBJ;
                    node->data.longval = index;
                    return node;
                }
                if (datatype == DLOCAL)
                    CError_FATAL(ASSERT_LINE(831, 949));
                break;
            }
            case EARGOBJ:
                switch (evalMode) {
                    case EM_LOCAL:
                        CError_ASSERT(ASSERT_LINE(839, 957), data_0058245a[node->data.longval].var != NULL);
                        node->type = EOBJREF;
                        node->data.objref = data_0058245a[node->data.longval].var;
                        return node;
                    case EM_ARG:
                        for (objects = arguments, index = 0; objects != NULL; objects = objects->next, index++)
                            if (index == node->data.longval) {
                                node->type = EOBJREF;
                                node->data.objref = objects->object;
                                CError_ASSERT(ASSERT_LINE(848, 966), node->data.objref != NULL);
                                return node;
                            }
                        break;
                }
                CError_FATAL(ASSERT_LINE(853, 971));
            case ELOCOBJ:
                switch (evalMode) {
                    case EM_LOCAL:
                        node->type = EOBJREF;
                        node->data.objref = data_00582456[node->data.longval];
                        return node;
                    case EM_ARG:
                        objects = locals;
                        index = 0;
                        for (; objects != NULL; objects = objects->next, index++)
                            if (index == node->data.longval) {
                                node->type = EOBJREF;
                                node->data.objref = objects->object;
                                CError_ASSERT(ASSERT_LINE(868, 986), node->data.objref != NULL);
                                return node;
                            }
                        break;
                }
                CError_FATAL(ASSERT_LINE(873, 991));
                break;
            case ENEWEXCEPTION:
            case ENEWEXCEPTIONARRAY:
                node->data.diadic.left = fn_00513240(node->data.diadic.left);
                node->data.diadic.right = fn_00513240(node->data.diadic.right);
                break;
#if VERSION >= VERSION_GC_1_3
            case EINITTRYCATCH:
                node->data.itc.initexpr = fn_00513240(node->data.itc.initexpr);
                node->data.itc.tryexpr = fn_00513240(node->data.itc.tryexpr);
                node->data.itc.catchexpr = fn_00513240(node->data.itc.catchexpr);
                node->data.itc.result = fn_00513240(node->data.itc.result);
                break;
#endif
            case EMEMBER: {
                EMemberInfo *dst;
                EMemberInfo *src = node->data.emember;
                if (alloc_state)
                    dst = galloc(sizeof(EMemberInfo));
                else
                    dst = lalloc(sizeof(EMemberInfo));
                *dst = *src;
                if (dst->path != NULL)
                    dst->path = CClass_GetPathCopy(dst->path, alloc_state);
                if (dst->expr != NULL)
                    dst->expr = fn_00513240(dst->expr);
                node->data.emember = dst;
                break;
            }
            case EINTCONST:
            case EFLOATCONST:
            case ESTRINGCONST:
            case EOBJLIST:
            case EINSTRUCTION:
            case EVECTOR128CONST:
                break;
            default:
                CError_FATAL(ASSERT_LINE(890, 1015));
        }
        break;
    }
    return node;
}

void fn_005130b0(ENode *node, Boolean flag)
{
    ENodeList *l;

    for (;;) {
        switch (node->type) {
            case EARGOBJ:
                data_0058245e[node->data.longval].used = 1;
                data_0058245e[node->data.longval].dirty = 0;
                return;

            case ELOCOBJ:
                data_00582462[node->data.longval].used = 1;
                return;

            case EINDIRECT:
                node = node->data.monadic;
                if (node->type == EARGOBJ) {
                    data_0058245e[node->data.longval].used = 1;
                    if (flag)
                        data_0058245e[node->data.longval].dirty = 0;
                    return;
                }
                flag = 0;
                break;

            case EMONMIN:
            case EBINNOT:
            case ELOGNOT:
            case EFORCELOAD:
            case ETYPCON:
            case EBITFIELD:
                node = node->data.monadic;
                flag = 0;
                break;

            case EPOSTINC:
            case EPOSTDEC:
            case EPREINC:
            case EPREDEC:
                node = node->data.monadic;
                flag = 1;
                break;

            case EASS:
            case EMULASS:
            case EDIVASS:
            case EMODASS:
            case EADDASS:
            case ESUBASS:
            case ESHLASS:
            case ESHRASS:
            case EANDASS:
            case EXORASS:
            case EORASS:
                fn_005130b0(node->data.diadic.left, 1);
                node = node->data.diadic.right;
                flag = 0;
                break;

            case EMUL:
            case EDIV:
            case EMODULO:
            case EADD:
            case ESUB:
            case ESHL:
            case ESHR:
            case ELESS:
            case EGREATER:
            case ELESSEQU:
            case EGREATEREQU:
            case EEQU:
            case ENOTEQU:
            case EAND:
            case EXOR:
            case EOR:
            case ELAND:
            case ELOR:
            case ECOMMA:
            case EROTL:
            case EROTR:
                fn_005130b0(node->data.diadic.left, 0);
                node = node->data.diadic.right;
                flag = 0;
                break;

            case EINTCONST:
            case EFLOATCONST:
            case ESTRINGCONST:
            case EOBJREF:
            case EPRECOMP:
            case ETEMP:
            case ELABEL:
            case EOBJLIST:
            case EVECTOR128CONST:
                return;

            case EMEMBER:
                node = ((ENodeList *)node->data.monadic)->node;
                if (node != NULL)
                    fn_005130b0(node, 0);
                return;

            case EFUNCCALL:
            case EFUNCCALLP:
                fn_005130b0(node->data.funccall.funcref, 0);
                for (l = node->data.funccall.args; l != NULL; l = l->next)
                    fn_005130b0(l->node, 0);
                return;

            case ENULLCHECK:
                fn_005130b0(node->data.diadic.left, 0);
                node = node->data.diadic.right;
                flag = 0;
                break;

            case EMFPOINTER:
                fn_005130b0(node->data.diadic.left, 0);
                node = node->data.diadic.right;
                flag = 0;
                break;

            case ECOND:
                fn_005130b0(node->data.cond.cond, 0);
                fn_005130b0(node->data.cond.expr1, 0);
                node = node->data.cond.expr2;
                flag = 0;
                break;

            case EINSTRUCTION:
                return;

            default:
                CError_FATAL(ASSERT_LINE(1021, 1146));
        }
    }
}

ENode *fn_00513040(ENode *expr, UInt8 mode)
{
    evalMode = mode;
#if VERSION >= VERSION_GC_1_3
    switch (mode) {
        case 0:
        case 4:
            memo_list = NULL;
            alloc_state = 0;
            expr = fn_00513240(expr);
            break;
        case 3:
            alloc_state = 0;
            expr = fn_00513240(expr);
            break;
        case 1:
            memo_list = NULL;
            alloc_state = 1;
            expr = fn_00513240(expr);
            break;
        case 2:
            memo_list = NULL;
            alloc_state = 1;
            expr = fn_00513240(expr);
            fn_005130b0(expr, 0);
            break;
    }
#else
    memo_list = NULL;
    switch (mode) {
        case 0:
        case 3:
        case 4:
            alloc_state = 0;
            expr = fn_00513240(expr);
            break;
        case 1:
            alloc_state = 1;
            expr = fn_00513240(expr);
            break;
        case 2:
            alloc_state = 1;
            expr = fn_00513240(expr);
            fn_005130b0(expr, 0);
    }
#endif
    return expr;
}

void set_object_sclass(Object *object, UInt8 kind)
{
    if (kind & 0x80) {
        object->flags |= OBJECT_FLAGS_2;
        kind &= 0x7f;
    }
    switch (kind) {
        case 0:
            object->sclass = TK_EOF;
            break;
        case 1:
            object->sclass = TK_REGISTER;
            break;
        case 2:
            object->sclass = TK_AUTO;
            break;
        default:
            CError_FATAL(ASSERT_LINE(1093, 1229));
    }
}

Object *create_local_object(Type *type, short qual, UInt8 sflags)
{
    Object *object = CParser_NewLocalDataObject(NULL, 1);
    object->name = CParser_GetUniqueName();
    object->type = type;
    object->qual = qual;
    set_object_sclass(object, sflags);
    CFunc_SetupLocalVarInfo(object);
    return object;
}

#if VERSION >= VERSION_GC_1_3
ENode *copy_result_reference(ENode *e, Boolean flag)
#else
ENode *copy_result_reference(ENode *e)
#endif
{
    ENodeList *args;
    SInt16 k;

    while (e->type == ECOMMA)
        e = e->data.diadic.right;

    switch (e->type) {
        case EOBJREF:
        case ETEMP:
#if VERSION >= VERSION_GC_1_3
            if (flag)
                return CInline_CopyConst(e);
            break;
#else
            return CInline_CopyConst(e);
#endif

        case EFUNCCALL:
            if (e->rtype->type != TYPEPOINTER || TPTR_TARGET(e->rtype)->type != TYPECLASS)
                break;
            if (e->data.funccall.funcref->type == EOBJREF &&
                CClass_IsConstructor(e->data.funccall.funcref->data.addr.objref) &&
                (args = e->data.funccall.args) != NULL)
                return CInline_CopyConst(args->node);
            if (TPTR_TARGET(e->rtype) != e->data.funccall.functype->functype)
                break;
            if (CMach_GetFunctionResultClass(e->data.funccall.functype) != 1)
                break;
            if ((args = e->data.funccall.args) == NULL)
                break;
            switch (CABI_GetStructResultArgumentIndex(e->data.funccall.functype)) {
                case 0:
                    break;
                case 1:
                    args = args->next;
                    if (args != NULL)
                        break;
                    CError_FATAL(ASSERT_LINE(1177, 1313));
                default:
                    CError_FATAL(ASSERT_LINE(1178, 1314));
                    break;
            }
            return CInline_CopyConst(args->node);
    }
    return NULL;
}

ENode *setup_inline_locals_and_arguments(Object *function, CInlineInfo *inlineInfo, ENodeList *arguments)
{
    Boolean targetMatches;
    CInlineVar *parameter;
    ENodeList *argument;
    ENode *initializers;
    ENode *expression;
    Object *variable;
    Object **locals;
    int i;

    targetMatches = 0;
    if (TYPE_FUNC(function->type)->args == &oldstyle)
        targetMatches = 1;

    locals = lalloc(inlineInfo->nlocals << 2);
    data_00582456 = locals;
    data_0058245a = lalloc(inlineInfo->nargs * 0xc);

    i = 0;
    parameter = inlineInfo->localinfo;
    while (i < inlineInfo->nlocals) {
        if (parameter->used != 0) {
            data_00582456[i] =
                (variable = create_local_object(parameter->type, parameter->qual, parameter->storageFlags));
            if (parameter->dirty == 0)
                variable->flags |= OBJECT_FLAGS_2;
        } else {
            data_00582456[i] = NULL;
        }
        i++, parameter++;
    }

    i = 0;
    parameter = inlineInfo->arginfo;
    argument = arguments;
    for (; i < inlineInfo->nargs; i++, parameter++) {
        data_0058245a[i].arg = NULL;
        if (parameter->used == 0) {
            data_0058245a[i].var = NULL;
            data_0058245a[i].expr = NULL;
        } else if (argument != NULL && parameter->dirty != 0 && fn_00513910(argument->node) == 0 &&
                   !(targetMatches && argument->node->rtype->size != parameter->type->size)) {
            data_0058245a[i].var = NULL;
            data_0058245a[i].expr = argument->node;
        } else if (argument != NULL && parameter->dirty != 0 && parameter->type->type == TYPEPOINTER &&
                   (TYPE_POINTER(parameter->type)->qual & Q_REFERENCE) != 0 &&
#if VERSION >= VERSION_GC_1_3
                   (expression = copy_result_reference(argument->node, 1)) != NULL) {
#else
                   (expression = copy_result_reference(argument->node)) != NULL) {
#endif
            data_0058245a[i].var = NULL;
            data_0058245a[i].expr = expression;
            data_0058245a[i].arg = argument->node;
        } else {
            data_0058245a[i].var = create_local_object(parameter->type, parameter->qual, parameter->storageFlags);
            data_0058245a[i].expr = NULL;
        }
        if (argument != NULL)
            argument = argument->next;
    }

    initializers = NULL;
    i = 0;
    argument = arguments;
    while (argument != NULL) {
        if (i >= inlineInfo->nargs) {
            if (initializers == NULL)
                initializers = argument->node;
            else
                initializers = makecommaexpression(argument->node, initializers);
#if VERSION >= VERSION_GC_1_3
        } else if (data_0058245a[i].var == NULL || data_0058245a[i].arg != NULL) {
#else
        } else if (data_0058245a[i].var == NULL) {
#endif
            if (data_0058245a[i].arg != NULL) {
                if (initializers == NULL)
                    initializers = data_0058245a[i].arg;
                else
                    initializers = makecommaexpression(data_0058245a[i].arg, initializers);
            } else if (data_0058245a[i].expr == NULL) {
                if (fn_00513910(argument->node) != 0) {
                    if (initializers == NULL)
                        initializers = argument->node;
                    else
                        initializers = makecommaexpression(argument->node, initializers);
                    if (argument->node->type == EPRECOMP)
                        CError_FATAL(ASSERT_LINE(1283, 1470));
                }
            }
        } else {
            if (targetMatches && argument->node->rtype->size != data_0058245a[i].var->type->size) {
                argument->node = makemonadicnode(argument->node, ETYPCON);
                argument->node->rtype = data_0058245a[i].var->type;
            }
            expression = makediadicnode(create_objectnode2(data_0058245a[i].var), argument->node, EASS);
            if (initializers == NULL)
                initializers = expression;
            else
                initializers = makecommaexpression(expression, initializers);
        }
        argument = argument->next;
        i++;
    }
    return initializers;
}

void fn_005129f0(ENode *expr)
{
    data_005824c3 = 1U;
    return;
}

ENode *inline_call_expression(ENode *expr)
{
    ENode *source;
    SInt32 argumentIndex;
    ENode *statementExpr;
    ENode *argument;
    ENode *statementSource;
    ENode *firstSource;
    ENode *result;
    CInlineInfo *body;
    Object *object;
    SInt16 index;
    Boolean memoryReturn;

    object = expr->data.funccall.funcref->data.objref;
#if VERSION >= VERSION_GC_1_3
    if (object->datatype == DALIAS)
        object = object->u.alias.object;
#endif
    if ((body = (CInlineInfo *)object->u.func.u) == NULL) {
        return expr;
    }
    if (body->kind < 6) {
#if VERSION >= VERSION_GC_1_3
        if (body->kind == 3) {
            if (inline_statement_mode != 0 && inline_call_count < 16) {
                inline_call_expressions[inline_call_count] = expr;
                inline_call_count += 1;
            }
            data_005824b5 = 1;
        }
#else
        if (inline_statement_mode != 0 && inline_call_count < 16 && body->kind == 3) {
            inline_call_expressions[inline_call_count] = expr;
            inline_call_count += 1;
        }
#endif
        return expr;
    }
    memoryReturn = CMach_GetFunctionResultClass(TYPE_FUNC(object->type)) == 1;
    result = setup_inline_locals_and_arguments(object, body, expr->data.funccall.args);
    for (index = 0; index < (SInt16)body->nstmts; ++index) {
        switch (body->stmtinfo[index].type) {
            case 8:
                if ((source = body->stmtinfo[index].data.operand) == NULL) {
                    break;
                }
                evalMode = 4;
                memo_list = NULL;
                alloc_state = 0;
                statementExpr = fn_00513240(source);
                if (memoryReturn != 0) {
                    if (result != NULL) {
                        statementExpr = makecommaexpression(result, statementExpr);
                    }
                    argumentIndex = CABI_GetStructResultArgumentIndex(TYPE_FUNC(object->type));
                    if (data_0058245a[argumentIndex].var == NULL) {
                        argument = InlineArgument(data_0058245a[argumentIndex].expr);
                    } else {
                        argument = create_objectnode(data_0058245a[argumentIndex].var);
                    }
                    result = makecommaexpression(statementExpr, argument);
                    break;
                }
                if (result != NULL) {
                    result = makecommaexpression(result, InlineWrapResult(statementExpr));
                    break;
                }
                result = InlineWrapResult(statementExpr);
                break;
            case 4:
                if (result != NULL) {
                    statementSource = body->stmtinfo[index].data.operand;
                    evalMode = 4;
                    memo_list = NULL;
                    alloc_state = 0;
                    result = makecommaexpression(result, fn_00513240(statementSource));
                    break;
                }
                firstSource = body->stmtinfo[index].data.operand;
                evalMode = 4;
                memo_list = NULL;
                alloc_state = 0;
                result = fn_00513240(firstSource);
                break;
            default:
                CError_FATAL(ASSERT_LINE(1437, 1632));
        }
    }
    if (result == NULL) {
        result = nullnode();
    }
    if (expr->rtype->type != TYPEVOID) {
        result->rtype = expr->rtype;
    }
    inline_call_seen = 1;
#if VERSION >= VERSION_GC_1_3
    return fold_constants(result);
#else
    return result;
#endif
}

#if VERSION >= VERSION_GC_1_3
static Boolean CInline_CanExpand(ENode *expr)
{
    Object *object = expr->data.objref;
    TypeFunc *tfunc = TYPE_FUNC(object->type);

    if (tfunc->type == TYPEFUNC && ((object->qual & Q_INLINE) || (tfunc->flags & FUNC_AUTO_INLINE)) &&
        (object->datatype == DFUNC || (object->datatype == DVFUNC && (expr->flags & ENODE_FLAG_80))))
        return 1;
    return 0;
}

static SInt32 CInline_EstimateSizeOfFunc(CInlineInfo *funcdata, SInt32 size, SInt32 level);

static SInt32 CInline_EstimateSizeOfExpr(ENode *expr, SInt32 size, SInt32 level)
{
    ENodeList *list;

    switch (expr->type) {
        case EPOSTINC:
        case EPOSTDEC:
        case EPREINC:
        case EPREDEC:
        case EINDIRECT:
        case EMONMIN:
        case EBINNOT:
        case ELOGNOT:
        case EFORCELOAD:
        case ETYPCON:
        case EBITFIELD:
            size = CInline_EstimateSizeOfExpr(expr->data.monadic, size, level) + 1;
            break;

        case EMUL:
        case EMULV:
        case EDIV:
        case EMODULO:
        case EADDV:
        case ESUBV:
        case EADD:
        case ESUB:
        case ESHL:
        case ESHR:
        case ELESS:
        case EGREATER:
        case ELESSEQU:
        case EGREATEREQU:
        case EEQU:
        case ENOTEQU:
        case EAND:
        case EXOR:
        case EOR:
        case ELAND:
        case ELOR:
        case EASS:
        case EMULASS:
        case EDIVASS:
        case EMODASS:
        case EADDASS:
        case ESUBASS:
        case ESHLASS:
        case ESHRASS:
        case EANDASS:
        case EXORASS:
        case EORASS:
        case ECOMMA:
        case EPMODULO:
        case EROTL:
        case EROTR:
        case EBCLR:
        case EBTST:
        case EBSET:
            size = CInline_EstimateSizeOfExpr(expr->data.diadic.left, size, level);
            if (size <= inline_max_size)
                size = CInline_EstimateSizeOfExpr(expr->data.diadic.right, size, level) + 1;
            break;

        case EFUNCCALL:
        case EFUNCCALLP:
            if (expr->data.funccall.funcref->type == EOBJREF && expr->data.funccall.funcref->data.objref->u.func.u &&
                CInline_CanExpand(expr->data.funccall.funcref)) {
                cinline_generating_recursive |= expr->data.funccall.funcref->data.objref == cinline_generating_function;
                if (level == 0) {
                    if (!cinline_generating_recursive)
                        size = inline_max_size + 1;
                } else {
                    size =
                        CInline_EstimateSizeOfFunc(expr->data.funccall.funcref->data.objref->u.func.u, size, level - 1);
                }
            } else {
                size++;
            }

            for (list = expr->data.funccall.args; list; list = list->next) {
                if (size > inline_max_size)
                    break;
                size = CInline_EstimateSizeOfExpr(list->node, size, level);
            }
            break;

        case ECOND:
            size = CInline_EstimateSizeOfExpr(expr->data.cond.cond, size, level);
            if (size <= inline_max_size)
                size = CInline_EstimateSizeOfExpr(expr->data.cond.expr1, size, level) + 1;
            if (size <= inline_max_size)
                size = CInline_EstimateSizeOfExpr(expr->data.cond.expr2, size, level) + 1;
            break;

        case ENULLCHECK:
            size = CInline_EstimateSizeOfExpr(expr->data.diadic.left, size, level);
            if (size <= inline_max_size)
                size = CInline_EstimateSizeOfExpr(expr->data.diadic.right, size, level) + 1;
            break;

        case EMFPOINTER:
            size = CInline_EstimateSizeOfExpr(expr->data.diadic.left, size, level);
            if (size <= inline_max_size)
                size = CInline_EstimateSizeOfExpr(expr->data.diadic.right, size, level) + 1;
            break;

        case EMEMBER:
            if (expr->data.emember->expr)
                size = CInline_EstimateSizeOfExpr(expr->data.emember->expr, size, level) + 1;
            break;

        default:
            size++;
    }

    return size;
}

static SInt32 CInline_EstimateSizeOfFunc(CInlineInfo *funcdata, SInt32 size, SInt32 level)
{
    IStmtRec *stmt;
    SInt32 i;

    size += (SInt16)funcdata->nstmts;
    if (size > inline_max_size)
        return size;

    for (i = 0, stmt = funcdata->stmtinfo; i < (SInt16)funcdata->nstmts; i++, stmt++) {
        switch (stmt->type) {
            case ST_NOP:
            case ST_LABEL:
            case ST_GOTO:
            case ST_ASM:
                break;
            case ST_EXPRESSION:
            case ST_IFGOTO:
            case ST_IFNGOTO:
            case ST_BEGINCATCH:
            case ST_ENDCATCH:
            case ST_ENDCATCHDTOR:
            case ST_GOTOEXPR:
                size = CInline_EstimateSizeOfExpr(stmt->data.operand, size, level);
                break;
            case ST_SWITCH:
                size = CInline_EstimateSizeOfExpr(stmt->data.switchInfo->expression, size, level);
                break;
            case ST_RETURN:
                if (stmt->data.operand)
                    size = CInline_EstimateSizeOfExpr(stmt->data.operand, size, level);
                break;
            default:
                CError_FATAL(1840);
        }

        if (size > inline_max_size)
            break;
    }

    return size;
}

static SInt32 EstimateExpandedSizeOfExpr(ENode *expr, SInt32 level)
{
    ENodeList *list;
    SInt32 size;

    size = 0;

    switch (expr->type) {
        case EPOSTINC:
        case EPOSTDEC:
        case EPREINC:
        case EPREDEC:
        case EINDIRECT:
        case EMONMIN:
        case EBINNOT:
        case ELOGNOT:
        case EFORCELOAD:
        case ETYPCON:
        case EBITFIELD:
            size++;
            size += EstimateExpandedSizeOfExpr(expr->data.monadic, level);
            break;

        case EMUL:
        case EMULV:
        case EDIV:
        case EMODULO:
        case EADDV:
        case ESUBV:
        case EADD:
        case ESUB:
        case ESHL:
        case ESHR:
        case ELESS:
        case EGREATER:
        case ELESSEQU:
        case EGREATEREQU:
        case EEQU:
        case ENOTEQU:
        case EAND:
        case EXOR:
        case EOR:
        case ELAND:
        case ELOR:
        case EASS:
        case EMULASS:
        case EDIVASS:
        case EMODASS:
        case EADDASS:
        case ESUBASS:
        case ESHLASS:
        case ESHRASS:
        case EANDASS:
        case EXORASS:
        case EORASS:
        case ECOMMA:
        case EPMODULO:
        case EROTL:
        case EROTR:
        case EBCLR:
        case EBTST:
        case EBSET:
            size++;
            size += EstimateExpandedSizeOfExpr(expr->data.diadic.left, level);
            size += EstimateExpandedSizeOfExpr(expr->data.diadic.right, level);
            break;

        case EFUNCCALL:
        case EFUNCCALLP:
            if (expr->data.funccall.funcref->type == EOBJREF && expr->data.funccall.funcref->data.objref->u.func.u &&
                CInline_CanExpand(expr->data.funccall.funcref)) {
                if (level) {
                    SInt32 est =
                        CInline_EstimateSizeOfFunc(expr->data.funccall.funcref->data.objref->u.func.u, size, level - 1);
                    if (est > inline_max_size)
                        size++;
                    else
                        size += est;
                } else {
                    size++;
                }
            } else {
                size++;
            }

            for (list = expr->data.funccall.args; list; list = list->next)
                size += EstimateExpandedSizeOfExpr(list->node, level);
            break;

        case ECOND:
            size++;
            size += EstimateExpandedSizeOfExpr(expr->data.cond.cond, level);
            size += EstimateExpandedSizeOfExpr(expr->data.cond.expr1, level);
            size += EstimateExpandedSizeOfExpr(expr->data.cond.expr2, level);
            break;

        case ENULLCHECK:
            size++;
            size += EstimateExpandedSizeOfExpr(expr->data.diadic.left, level);
            size += EstimateExpandedSizeOfExpr(expr->data.diadic.right, level);
            break;

        case EMFPOINTER:
            size++;
            size += EstimateExpandedSizeOfExpr(expr->data.diadic.left, level);
            size += EstimateExpandedSizeOfExpr(expr->data.diadic.right, level);
            break;

        case EMEMBER:
            if (expr->data.emember->expr)
                size = EstimateExpandedSizeOfExpr(expr->data.emember->expr, level);
            break;

        default:
            size++;
    }

    return size;
}

static SInt32 EstimateExpandedSizeOfFunction(Statement *stmt)
{
    SInt32 size;
    SInt32 level;

    level = copts.inlineLimit;
    if (!level)
        level = 8;

    size = 0;

    while (stmt) {
        switch (stmt->type) {
            case ST_NOP:
                break;
            case ST_EXPRESSION:
            case ST_SWITCH:
            case ST_IFGOTO:
            case ST_IFNGOTO:
            case ST_BEGINCATCH:
            case ST_ENDCATCH:
            case ST_ENDCATCHDTOR:
            case ST_GOTOEXPR:
                size++;
                size += EstimateExpandedSizeOfExpr(stmt->expr, level);
                break;
            case ST_RETURN:
                size++;
                if (stmt->expr)
#if VERSION >= VERSION_GC_2_7
                    size += EstimateExpandedSizeOfExpr(stmt->expr, level);
#else
                    size = EstimateExpandedSizeOfExpr(stmt->expr, level);
#endif
                break;
            case ST_LABEL:
            case ST_GOTO:
            case ST_ASM:
                size++;
                break;
            default:
                CError_FATAL(2015);
        }

        stmt = stmt->next;
    }

    return size;
}
#endif

Boolean can_inline(ENode *node)
{
    Object *function = node->data.objref;
    CInlineInfo *inlineInfo;
#if VERSION >= VERSION_GC_1_3
    SInt32 level;
#endif

#if VERSION >= VERSION_GC_1_3
    if (function->datatype == DALIAS)
        function = function->u.alias.object;
#endif
    if (function->type->type == TYPEFUNC &&
        ((function->qual & Q_INLINE) || (TYPE_METHOD(function->type)->flags & FUNC_AUTO_INLINE)) &&
        (function->datatype == DFUNC || (function->datatype == DVFUNC && (node->flags & ENODE_FLAG_80)))) {
#if VERSION >= VERSION_GC_1_3
        if (copts.alwaysinline)
            return 1;
        if (copts.inline_bottom_up) {
            if (!function->u.func.u)
                return 0;
            level = copts.inlineLimit == 0 ? 7 - data_00582468 : copts.inlineLimit - data_00582468 - 1;
            if (CInline_EstimateSizeOfFunc(function->u.func.u, 0, level) > inline_max_size)
                return 0;
        } else if (data_00582468 > 0 && copts.inlineLimit == 0) {
#else
        if (!copts.alwaysinline && data_00582468 > 0 && copts.inlineLimit == 0) {
#endif
            inlineInfo = function->u.func.u;
            if (inlineInfo == NULL)
                return 0;
            if (inline_statement_count(inlineInfo) > 10)
                return 0;
            if (data_00582468 > 1 && inline_statement_count(inlineInfo) > 7)
                return 0;
            if (data_00582468 > 2 && inline_statement_count(inlineInfo) > 3)
                return 0;
        }
        return 1;
    }
    return 0;
}

ENode *inline_expression(ENode *node)
{
    switch (node->type) {
        case EPOSTINC:
        case EPOSTDEC:
        case EPREINC:
        case EPREDEC:
        case EINDIRECT:
        case EMONMIN:
        case EBINNOT:
        case ELOGNOT:
        case ETYPCON:
        case EBITFIELD:
            node->data.monadic = inline_expression(node->data.monadic);
            break;

        case EFORCELOAD:
            node->data.monadic = inline_expression(node->data.monadic);
            if (node->data.monadic->type == EFORCELOAD)
                node->data.monadic = node->data.monadic->data.monadic;
            break;

        case EMUL:
        case EDIV:
        case EMODULO:
        case EADD:
        case ESUB:
        case ESHL:
        case ESHR:
        case ELESS:
        case EGREATER:
        case ELESSEQU:
        case EGREATEREQU:
        case EEQU:
        case ENOTEQU:
        case EAND:
        case EXOR:
        case EOR:
        case EASS:
        case EMULASS:
        case EDIVASS:
        case EMODASS:
        case EADDASS:
        case ESUBASS:
        case ESHLASS:
        case ESHRASS:
        case EANDASS:
        case EXORASS:
        case EORASS:
        case EPMODULO:
        case EROTL:
        case EROTR:
            node->data.diadic.left = inline_expression(node->data.diadic.left);
            node->data.diadic.right = inline_expression(node->data.diadic.right);
            break;

        case ELAND:
        case ELOR:
        case ECOMMA:
            node->data.diadic.left = inline_expression(node->data.diadic.left);
            {
                Boolean save = inline_statement_mode;
                inline_statement_mode = 0;
                node->data.diadic.right = inline_expression(node->data.diadic.right);
                inline_statement_mode = save;
            }
            break;

        case EFUNCCALL:
        case EFUNCCALLP:
            node->data.funccall.funcref = inline_expression(node->data.funccall.funcref);
            {
                ENodeList *p;
                for (p = node->data.funccall.args; p != NULL; p = p->next)
                    p->node = inline_expression(p->node);
            }
            if (node->data.funccall.funcref->type == EOBJREF && can_inline(node->data.funccall.funcref))
                node = inline_call_expression(node);
            break;

        case ENULLCHECK:
            node->data.diadic.left = inline_expression(node->data.diadic.left);
            {
                Boolean save = inline_statement_mode;
                inline_statement_mode = 0;
                node->data.diadic.right = inline_expression(node->data.diadic.right);
                inline_statement_mode = save;
            }
            break;

        case EMFPOINTER:
            node->data.diadic.left = inline_expression(node->data.diadic.left);
            node->data.diadic.right = inline_expression(node->data.diadic.right);
            break;

        case ECOND:
            node->data.cond.cond = inline_expression(node->data.cond.cond);
            {
                Boolean save = inline_statement_mode;
                inline_statement_mode = 0;
                node->data.cond.expr1 = inline_expression(node->data.cond.expr1);
                node->data.cond.expr2 = inline_expression(node->data.cond.expr2);
                inline_statement_mode = save;
            }
            break;

        case EMEMBER:
            if (((ENodeList *)node->data.monadic)->node)
                node = inline_expression(((ENodeList *)node->data.monadic)->node);
            else
                node = nullnode();
            break;

        case EINTCONST:
        case EFLOATCONST:
        case ESTRINGCONST:
        case EOBJREF:
        case EPRECOMP:
        case ELABEL:
        case EOBJLIST:
        case EINSTRUCTION:
        case EVECTOR128CONST:
            break;

        default:
            CError_FATAL(ASSERT_LINE(2035, 2235));
    }
    return node;
}

#if VERSION >= VERSION_GC_1_3
static Statement *CInline_NewStatement(UInt8 sttype);
static ENode *CInline_LoadToTemp(ENode *expr, Object **objectptr);
static ENode *CInline_SerializeExpr(ENode *expr);

static ENode *CInline_SerializeEFORCELOAD(ENode *expr)
{
    Statement *stmt;
    Object *temp = NULL;

    while (expr->data.monadic->type == EFORCELOAD)
        expr->data.monadic = expr->data.monadic->data.monadic;

    expr->data.monadic = CInline_SerializeExpr(expr->data.monadic);
    stmt = CInline_NewStatement(ST_EXPRESSION);
    stmt->expr = CInline_LoadToTemp(expr->data.monadic, &temp);
    return create_objectnode(temp);
}

static ENode *CInline_SerializeECOMMA(ENode *expr)
{
    Statement *stmt;

    expr->data.diadic.left = CInline_SerializeExpr(expr->data.diadic.left);
    stmt = CInline_NewStatement(ST_EXPRESSION);
    stmt->expr = expr->data.diadic.left;
    return CInline_SerializeExpr(expr->data.diadic.right);
}

static ENode *CInline_SerializeELOR(ENode *expr)
{
    ENode *n;
    Statement *stmt;
    CLabel *label;
    Object *temp = NULL;

    label = newlabel();

    n = CInline_SerializeExpr(expr->data.diadic.left);
    n = makemonadicnode(n, ELOGNOT);
    n->rtype = expr->rtype;
    n = makemonadicnode(n, ELOGNOT);
    n = CInline_LoadToTemp(n, &temp);
    stmt = CInline_NewStatement(ST_IFGOTO);
    stmt->expr = n;
    stmt->label = label;

    n = CInline_SerializeExpr(expr->data.diadic.right);
    n = makemonadicnode(n, ELOGNOT);
    n->rtype = expr->rtype;
    n = makemonadicnode(n, ELOGNOT);
    n = CInline_LoadToTemp(n, &temp);
    stmt = CInline_NewStatement(ST_EXPRESSION);
    stmt->expr = n;

    stmt = CInline_NewStatement(ST_LABEL);
    stmt->label = label;
    label->stmt = stmt;

    return create_objectnode(temp);
}

static ENode *CInline_SerializeELAND(ENode *expr)
{
    ENode *n;
    Statement *stmt;
    CLabel *label;
    Object *temp = NULL;

    label = newlabel();

    n = CInline_SerializeExpr(expr->data.diadic.left);
    n = makemonadicnode(n, ELOGNOT);
    n->rtype = expr->rtype;
    n = makemonadicnode(n, ELOGNOT);
    n = CInline_LoadToTemp(n, &temp);
    stmt = CInline_NewStatement(ST_IFNGOTO);
    stmt->expr = n;
    stmt->label = label;

    n = CInline_SerializeExpr(expr->data.diadic.right);
    n = makemonadicnode(n, ELOGNOT);
    n->rtype = expr->rtype;
    n = makemonadicnode(n, ELOGNOT);
    n = CInline_LoadToTemp(n, &temp);
    stmt = CInline_NewStatement(ST_EXPRESSION);
    stmt->expr = n;

    stmt = CInline_NewStatement(ST_LABEL);
    stmt->label = label;
    label->stmt = stmt;

    return create_objectnode(temp);
}

static ENode *CInline_SerializeEPRECOMP(ENode *expr)
{
    struct UIDTemp *uidtemp;

    uidtemp = cinline_uid_temps;
    while (1) {
        if (!uidtemp)
            CError_FATAL(2449);
        if (uidtemp->uid == expr->data.longval)
            return create_objectnode(uidtemp->object);
        uidtemp = uidtemp->next;
    }
}

static ENode *CInline_SerializeENULLCHECK(ENode *expr)
{
    Statement *stmt;
    CLabel *label;
    ENode *n;
    Object *temp = NULL;
    struct UIDTemp uidtemp;

    label = newlabel();

    n = CInline_SerializeExpr(expr->data.diadic.left);
    stmt = CInline_NewStatement(ST_IFNGOTO);
    stmt->expr = CInline_LoadToTemp(n, &temp);
    stmt->label = label;

    uidtemp.next = cinline_uid_temps;
    uidtemp.object = temp;
    uidtemp.uid = expr->data.precomp.labelId;
    cinline_uid_temps = &uidtemp;

    n = CInline_SerializeExpr(expr->data.diadic.right);
    stmt = CInline_NewStatement(ST_EXPRESSION);
    stmt->expr = CInline_LoadToTemp(n, &temp);

    cinline_uid_temps = uidtemp.next;

    stmt = CInline_NewStatement(ST_LABEL);
    stmt->label = label;
    label->stmt = stmt;

    return create_objectnode(temp);
}

static ENode *CInline_SerializeECOND(ENode *expr)
{
    ENode *n;
    Statement *stmt;
    CLabel *label1;
    CLabel *label2;
    Object *temp = NULL;

    label1 = newlabel();
    label2 = newlabel();

    n = CInline_SerializeExpr(expr->data.cond.cond);
    stmt = CInline_NewStatement(ST_IFNGOTO);
    stmt->expr = n;
    stmt->label = label1;

    n = CInline_SerializeExpr(expr->data.cond.expr1);
    n = CInline_LoadToTemp(n, &temp);
    stmt = CInline_NewStatement(ST_EXPRESSION);
    stmt->expr = n;

    stmt = CInline_NewStatement(ST_GOTO);
    stmt->label = label2;

    stmt = CInline_NewStatement(ST_LABEL);
    stmt->label = label1;
    label1->stmt = stmt;

    n = CInline_SerializeExpr(expr->data.cond.expr2);
    n = CInline_LoadToTemp(n, &temp);
    stmt = CInline_NewStatement(ST_EXPRESSION);
    stmt->expr = n;

    stmt = CInline_NewStatement(ST_LABEL);
    stmt->label = label2;
    label2->stmt = stmt;

    if (!temp) {
        n = nullnode();
        n->rtype = &stvoid;
        return n;
    }

    return create_objectnode(temp);
}

static ENode *CInline_SerializeExpr(ENode *expr)
{
    ENodeList *list;

    switch (expr->type) {
        case EFORCELOAD:
            return CInline_SerializeEFORCELOAD(expr);
        case ECOMMA:
            return CInline_SerializeECOMMA(expr);
        case ELAND:
            return CInline_SerializeELAND(expr);
        case ELOR:
            return CInline_SerializeELOR(expr);
        case EPRECOMP:
            return CInline_SerializeEPRECOMP(expr);
        case ENULLCHECK:
            return CInline_SerializeENULLCHECK(expr);
        case ECOND:
            return CInline_SerializeECOND(expr);

        case EINITTRYCATCH:
            expr->data.itc.initexpr = CInline_SerializeExpr(expr->data.itc.initexpr);
            expr->data.itc.tryexpr = CInline_SerializeExpr(expr->data.itc.tryexpr);
            expr->data.itc.catchexpr = CInline_SerializeExpr(expr->data.itc.catchexpr);
            expr->data.itc.result = CInline_SerializeExpr(expr->data.itc.result);
            return expr;

        case EPOSTINC:
        case EPOSTDEC:
        case EPREINC:
        case EPREDEC:
        case EINDIRECT:
        case EMONMIN:
        case EBINNOT:
        case ELOGNOT:
        case ETYPCON:
        case EBITFIELD:
            expr->data.monadic = CInline_SerializeExpr(expr->data.monadic);
            return expr;

        case EMUL:
        case EDIV:
        case EMODULO:
        case EADD:
        case ESUB:
        case ESHL:
        case ESHR:
        case ELESS:
        case EGREATER:
        case ELESSEQU:
        case EGREATEREQU:
        case EEQU:
        case ENOTEQU:
        case EAND:
        case EXOR:
        case EOR:
        case EASS:
        case EMULASS:
        case EDIVASS:
        case EMODASS:
        case EADDASS:
        case ESUBASS:
        case ESHLASS:
        case ESHRASS:
        case EANDASS:
        case EXORASS:
        case EORASS:
        case EPMODULO:
        case EROTL:
        case EROTR:
            expr->data.diadic.left = CInline_SerializeExpr(expr->data.diadic.left);
            expr->data.diadic.right = CInline_SerializeExpr(expr->data.diadic.right);
            return expr;

        case EINTCONST:
        case EFLOATCONST:
        case ESTRINGCONST:
        case EOBJREF:
        case ELABEL:
        case EOBJLIST:
        case EINSTRUCTION:
        case EVECTOR128CONST:
            return expr;

        case EFUNCCALL:
        case EFUNCCALLP:
            expr->data.funccall.funcref = CInline_SerializeExpr(expr->data.funccall.funcref);
            for (list = expr->data.funccall.args; list; list = list->next)
                list->node = CInline_SerializeExpr(list->node);
            return expr;

        case EMFPOINTER:
            expr->data.diadic.left = CInline_SerializeExpr(expr->data.diadic.left);
            expr->data.diadic.left = CInline_SerializeExpr(expr->data.diadic.right);
            return expr;

        case EMEMBER:
            if (expr->data.emember->expr)
                return CInline_SerializeExpr(expr->data.emember->expr);
            return expr;

        default:
            CError_FATAL(2684);
            return expr;
    }
}

void CInline_SerializeStatement(Statement *stmt)
{
    Statement *scan;
    Statement *copy;

    cinline_serial_stmt = NULL;
    cinline_uid_temps = NULL;
    stmt->expr = CInline_SerializeExpr(stmt->expr);

    if (cinline_serial_stmt) {
        for (scan = cinline_serial_stmt; scan; scan = scan->next) {
            scan->value = stmt->value;
            scan->dobjstack = stmt->dobjstack;
            scan->sourceoffset = stmt->sourceoffset;
            scan->sourcefilepath = stmt->sourcefilepath;
        }

        copy = CInline_NewStatement(ST_EXPRESSION);
        *copy = *stmt;

        *stmt = *cinline_serial_stmt;
    }
}

static Statement *CInline_NewStatement(UInt8 sttype)
{
    Statement *stmt = lalloc(sizeof(Statement));
    memclrw(stmt, sizeof(Statement));

    stmt->type = sttype;
    if (cinline_serial_stmt)
        cinline_cur_serial_stmt->next = stmt;
    else
        cinline_serial_stmt = stmt;
    return cinline_cur_serial_stmt = stmt;
}

static ENode *CInline_LoadToTemp(ENode *expr, Object **objectptr)
{
    Object *object;

    if (!(object = *objectptr)) {
        switch ((SInt8)expr->rtype->type) {
            case TYPEVOID:
                return expr;
            case TYPEINT:
            case TYPEFLOAT:
            case TYPEENUM:
            case TYPESTRUCT:
            case TYPECLASS:
            case TYPEMEMBERPOINTER:
            case TYPEPOINTER:
                object = create_temp_object(expr->rtype);
                *objectptr = object;
                break;
            default:
                CError_FATAL(2288);
        }
    }

    return makediadicnode(create_objectnode(object), expr, EASS);
}
#endif

void reconstruct_switch_info(Statement *statement, IStmtRec *record, CLabel **labelTable)
{
    SwitchInfo *switchInfo;
    SwitchCase *switchCase;
    SInt16 caseIndex;

    switchInfo = lalloc(sizeof(SwitchInfo));
    statement->label = (CLabel *)switchInfo;
    switchInfo->defaultlabel = labelTable[record->data.switchInfo->defaultStatementIndex];
    CError_ASSERT(ASSERT_LINE(2054, 2730), switchInfo->defaultlabel != NULL);
    switchInfo->sizetype = record->data.switchInfo->valueType;

    for (caseIndex = 0; caseIndex < record->data.switchInfo->caseCount; caseIndex++) {
        if (caseIndex == 0) {
            switchCase = lalloc(sizeof(SwitchCase));
            switchInfo->cases = switchCase;
        } else {
            switchCase->next = lalloc(sizeof(SwitchCase));
            switchCase = switchCase->next;
        }
        switchCase->next = NULL;
        switchCase->min = record->data.switchInfo->entries[caseIndex].caseValue;
        switchCase->label = labelTable[record->data.switchInfo->entries[caseIndex].statementIndex];
        CError_ASSERT(ASSERT_LINE(2064, 2740), switchCase->label != NULL);
    }
}

Object *CInline_GetObjectByIndex(SInt32 index, char useTable)
{
    ObjectList *list;

    if (index != 0) {
        if (index & 0x80000000u) {
            index = (index & 0x7fffffffu) - 1;
            if (useTable) {
                if (data_0058245a[index].var == NULL)
                    CError_FATAL(ASSERT_LINE(2085, 2761));
                return data_0058245a[index].var;
            }
            for (list = arguments; list != NULL; list = list->next, index--) {
                if (index == 0)
                    return list->object;
            }
            CError_FATAL(ASSERT_LINE(2089, 2765));
        } else {
            index--;
            if (useTable) {
                if (data_00582456[index] == NULL)
                    CError_FATAL(ASSERT_LINE(2096, 2772));
                return data_00582456[index];
            }
            for (list = locals; list != NULL; list = list->next, index--) {
                if (index == 0)
                    return list->object;
            }
            CError_FATAL(ASSERT_LINE(2100, 2776));
        }
    }
    return NULL;
}

ExceptionAction *copy_exception_actions(IStmtRec *parent, char copyExpressions)
{
    ExceptionAction *source;
    ExceptionAction *copy;
    ExceptionAction *copies;

    for (source = parent->exceptionActions, copies = NULL; source != NULL; source = source->next) {
        copy = galloc(sizeof(ExceptionAction));
        copy->next = copies;
        copies = copy;
        copy->kind = source->kind;
        switch (source->kind) {
            case EAT_DESTROYLOCAL:
                CopyStatementExpression(copy, source, copyExpressions);
                break;
            case EAT_DESTROYLOCALCOND:
                copy->data.slots[0] = CInline_GetObjectByIndex(source->data.operands[0].value, copyExpressions);
                copy->data.slots[2] = source->data.slots[2];
                copy->data.slots[1] = CInline_GetObjectByIndex(source->data.operands[1].value, copyExpressions);
                break;
            case EAT_DESTROYLOCALOFFSET:
                CopyStatementExpression(copy, source, copyExpressions);
                copy->data.slots[2] = source->data.slots[2];
                break;
            case EAT_DESTROYLOCALPOINTER:
                CopyStatementExpression(copy, source, copyExpressions);
                break;
            case EAT_DESTROYLOCALARRAY:
                CopyStatementExpression(copy, source, copyExpressions);
                copy->data.slots[2] = source->data.slots[2];
                copy->data.slots[3] = source->data.slots[3];
                break;
            case 6:
                copy->data.slots[0] = CInline_GetObjectByIndex(source->data.operands[0].value, copyExpressions);
                copy->data.slots[1] = CInline_GetObjectByIndex(source->data.operands[1].value, copyExpressions);
                copy->data.slots[2] = CInline_GetObjectByIndex(source->data.operands[2].value, copyExpressions);
                copy->data.slots[3] = CInline_GetObjectByIndex(source->data.operands[3].value, copyExpressions);
                break;
            case EAT_DESTROYMEMBER:
            case EAT_DESTROYBASE:
                CopyStatementExpression(copy, source, copyExpressions);
                copy->data.slots[2] = source->data.slots[2];
                break;
            case EAT_DESTROYMEMBERCOND:
                copy->data.slots[0] = CInline_GetObjectByIndex(source->data.operands[0].value, copyExpressions);
                copy->data.slots[1] = CInline_GetObjectByIndex(source->data.operands[1].value, copyExpressions);
                copy->data.slots[2] = source->data.slots[2];
                copy->data.slots[3] = source->data.slots[3];
                break;
            case EAT_DESTROYMEMBERARRAY:
                CopyStatementExpression(copy, source, copyExpressions);
                copy->data.slots[2] = source->data.slots[2];
                copy->data.slots[3] = source->data.slots[3];
                copy->data.slots[4] = source->data.slots[4];
                break;
            case EAT_DELETEPOINTER:
            case EAT_DELETELOCALPOINTER:
                CopyStatementExpression(copy, source, copyExpressions);
                break;
            case EAT_DELETEPOINTERCOND:
                CopyStatementExpression(copy, source, copyExpressions);
                copy->data.slots[2] = CInline_GetObjectByIndex(source->data.operands[2].value, copyExpressions);
                break;
            case EAT_CATCHBLOCK:
                copy->data.slots[0] = CInline_GetObjectByIndex(source->data.operands[0].value, copyExpressions);
                copy->data.slots[1] = CInline_GetObjectByIndex(source->data.operands[1].value, copyExpressions);
                {
                    IFixup *fixup = lalloc(sizeof(IFixup));
                    fixup->next = fixup_list;
                    fixup_list = fixup;
                    fixup->labelIndex = (UInt16)source->data.slots[2];
                    fixup->destination = &copy->data.catch_block.label;
                }
                copy->data.slots[3] = source->data.slots[3];
                copy->data.slots[4] = source->data.slots[4];
                copy->data.slots[5] = source->data.slots[5];
                break;
            case EAT_ACTIVECATCHBLOCK:
                copy->data.slots[0] = CInline_GetObjectByIndex(source->data.operands[0].value, copyExpressions);
                break;
            case EAT_SPECIFICATION:
                copy->data.slots[0] = source->data.slots[0];
                copy->data.slots[1] = source->data.slots[1];
                {
                    IFixup *fixup = lalloc(sizeof(IFixup));
                    fixup->next = fixup_list;
                    fixup_list = fixup;
                    fixup->labelIndex = (UInt16)source->data.slots[2];
                    fixup->destination = &copy->data.specification.label;
                }
                copy->data.slots[3] = CInline_GetObjectByIndex(source->data.operands[3].value, copyExpressions);
                break;
            case EAT_TERMINATE:
                break;
            default:
                CError_FATAL(ASSERT_LINE(2228, 2904));
        }
    }
    return copies;
}

Statement *generate_inline_statements(Object *function, Statement *tail, CInlineInfo *args, ENode *result,
                                      CLabel *returnLabel, Object *returnObject, UInt8 appendStatement)
{
    ChainRec *chain;
    CLabel **labels;
    SInt16 i;
    UInt8 originalType;
    Boolean convertReturn;
    Statement templateStmt;
    IStmtRec *entry;
    ENode *initializer;

    templateStmt = *tail;
    convertReturn = (CMach_GetFunctionResultClass(TYPE_FUNC(function->type)) == 1);
    initializer = setup_inline_locals_and_arguments(function, args, result->data.funccall.args);
    if (initializer != NULL) {
        tail->type = ST_EXPRESSION;
        tail->expr = fold_constants(initializer);
    } else {
        tail->type = ST_NOP;
    }
    chain = NULL;
    fixup_list = NULL;
    labels = (CLabel **)lalloc((SInt16)args->nstmts * sizeof(*labels));
    memclrw(labels, (SInt16)args->nstmts * sizeof(*labels));
    i = 0;
    entry = (IStmtRec *)args->stmtinfo;
    originalType = templateStmt.type;
    for (; i < (SInt16)args->nstmts; i++, entry++) {
        Statement *node;

        tail->next = lalloc(sizeof(*tail));
        tail = tail->next;
        *tail = templateStmt;
        node = tail;
        node->type = entry->type;
        node->flags = entry->flags;
        node->value += (SInt16)entry->value;
        if (entry->exceptionActions != NULL) {
            ExceptionAction *list = copy_exception_actions(entry, 1);

            if (node->dobjstack != NULL) {
                ExceptionAction *last = list;

                while (last->next != NULL)
                    last = last->next;
                last->next = node->dobjstack;
            }
            node->dobjstack = list;
        }
        switch (node->type) {
            case ST_EXPRESSION:
            case ST_BEGINCATCH:
            case ST_ENDCATCH:
            case ST_ENDCATCHDTOR:
            case ST_GOTOEXPR:
                node->expr = fold_constants(fn_00513040(entry->data.operand, 4));
                break;
            case ST_RETURN:
                if (entry->data.operand != NULL) {
                    node->expr = fold_constants(fn_00513040(entry->data.operand, 4));
                    if (convertReturn) {
                        SInt32 index = CABI_GetStructResultArgumentIndex(TYPE_FUNC(function->type));
                        ENode *conversion;

                        if (data_0058245a[index].var == NULL)
                            conversion = gen_expr_save(data_0058245a[index].expr);
                        else
                            conversion = create_objectnode(data_0058245a[index].var);
                        node->expr = makecommaexpression(node->expr, conversion);
                    }
                    if (returnObject != NULL) {
                        node->type = ST_EXPRESSION;
                        node->expr = makediadicnode(create_objectnode2(returnObject), node->expr, EASS);
                    } else {
                        node->type = originalType;
#if VERSION >= VERSION_GC_1_3
                        if (node->type == ST_EXPRESSION && !CInline_ExpressionHasSideEffect(node->expr))
                            node->type = ST_NOP;
#endif
                    }
                    if (returnLabel != NULL) {
                        tail->next = lalloc(sizeof(*tail));
                        tail = tail->next;
                        *tail = templateStmt;
                        tail->type = ST_GOTO;
                        tail->label = returnLabel;
                    }
                } else if (returnLabel != NULL) {
                    node->type = ST_GOTO;
                    node->label = returnLabel;
                } else {
                    node->type = ST_NOP;
                }
                break;
            case ST_LABEL:
                node->label = newlabel();
                labels[i] = node->label;
                node->label->stmt = node;
                break;
            case ST_IFGOTO:
            case ST_IFNGOTO:
                node->expr = fold_constants(fn_00513040(entry->data.operand, 4));
            case ST_GOTO:
                add_chain(&chain, node, entry);
                break;
            case ST_SWITCH:
                node->expr = fold_constants(fn_00513040(entry->data.switchInfo->expression, 4));
            case ST_ASM:
                add_chain(&chain, node, entry);
                break;
            case ST_NOP:
                break;
            default:
                CError_FATAL(ASSERT_LINE(2360, 3040));
        }
    }
    if (returnLabel != NULL) {
        tail->next = lalloc(sizeof(*tail));
        tail = tail->next;
        *tail = templateStmt;
        tail->type = ST_LABEL;
        tail->label = returnLabel;
        returnLabel->stmt = tail;
        if (appendStatement != 0) {
            tail->next = lalloc(sizeof(*tail));
            tail = tail->next;
            *tail = templateStmt;
        }
    }
    while (chain != NULL) {
        Statement *node = chain->node;
        IStmtRec *entry = chain->ent;

        switch (node->type) {
            case ST_GOTO:
                node->label = labels[entry->data.targetIndex];
                if (node->label == NULL)
                    CError_FATAL(ASSERT_LINE(2380, 3060));
                break;
            case ST_IFGOTO:
            case ST_IFNGOTO:
                node->label = labels[entry->secondaryOperand.targetIndex];
                if (node->label == NULL)
                    CError_FATAL(ASSERT_LINE(2385, 3065));
                break;
            case ST_SWITCH:
                reconstruct_switch_info(node, entry, labels);
                break;
            case ST_ASM:
                InlineAsm_CopyInstructionAndResolveOperands(node, labels, 1, entry->data.assembly,
                                                            entry->secondaryOperand.assemblyData);
                break;
            default:
                CError_FATAL(ASSERT_LINE(2396, 3076));
        }
        chain = chain->next;
    }
    while (fixup_list != NULL) {
        if ((*fixup_list->destination = labels[fixup_list->labelIndex]) == NULL)
            CError_FATAL(ASSERT_LINE(2403, 3083));
        fixup_list = fixup_list->next;
    }
    return tail;
}

Statement *try_inline_statement(Statement *obj, char *flag)
{
    CInlineInfo *rec;
    Object *t;
    SInt16 n;
    SInt16 i;
    CLabel *v;

    *flag = 0;
    t = obj->expr->data.funccall.funcref->data.objref;
#if VERSION >= VERSION_GC_1_3
    if (t->datatype == DALIAS)
        t = t->u.alias.object;
#endif
    if ((rec = t->u.func.u) == NULL || rec->kind < 3)
        return obj;
    if (obj->type != ST_EXPRESSION) {
        n = rec->nstmts;
        for (i = 0; i < n - 1; i++) {
            if (rec->stmtinfo[i].type == ST_RETURN)
                return obj;
        }
        if (rec->stmtinfo[n - 1].type != ST_RETURN)
            return obj;
        v = NULL;
    } else {
        v = newlabel();
    }
    *flag = 1;
    return generate_inline_statements(t, obj, rec, obj->expr, v, NULL, 0);
}

Statement *expand_inline_calls(Statement *stmt)
{
    TypeFunc *ftype;
    SInt16 i;
    CInlineInfo *expr;
    ENode *node;
    Object *tempobj;
    ENode *x;
    Object *obj;

    i = 0;
    if (inline_call_count > 0) {
        do {
            x = inline_call_expressions[i];
            obj = x->data.funccall.funcref->data.addr.objref;
#if VERSION >= VERSION_GC_1_3
            if (obj->datatype == DALIAS)
                obj = obj->u.alias.object;
#endif
            if ((expr = obj->u.func.u) != NULL) {
                ftype = TYPE_FUNC(obj->type);
                CError_ASSERT(ASSERT_LINE(2459, 3141), IS_TYPE_FUNC(ftype));
                if (ftype->functype->type != TYPEVOID) {
                    if (CMach_GetFunctionResultClass(TYPE_FUNC(obj->type)) == 1)
                        tempobj = create_local_object(CDecl_NewPointerType(ftype->functype), 0, 0);
                    else
                        tempobj = create_local_object(ftype->functype, 0, 0);
                } else {
                    tempobj = NULL;
                }
                stmt = generate_inline_statements(obj, stmt, expr, x, newlabel(), tempobj, 1);
                if (tempobj != NULL)
                    node = create_objectnode2(tempobj);
                else
                    node = nullnode();
                *x = *node;
            }
            i++;
        } while (i < inline_call_count);
    }
    return stmt;
}

Statement *inline_statement(Statement *statement)
{
    ENode *expression;
    Statement *result;
    Statement *split;
    char changed;
    do {
        changed = 0;
        if (statement->type == ST_EXPRESSION && statement->expr->type == EINDIRECT &&
            CParser_IsVolatile(statement->expr->rtype, statement->expr->flags & 3) == 0) {
            statement->expr = statement->expr->data.diadic.left;
            changed = 1;
            if (statement->expr->type == EOBJREF || statement->expr->type == EBITFIELD) {
                statement->expr = nullnode();
            }
        }
        if (statement->expr->type == ECOMMA) {
            split = lalloc(sizeof(Statement));
            *split = *statement;
            statement->next = split;
            statement->type = ST_EXPRESSION;
            statement->expr = statement->expr->data.diadic.left;
            split->expr = split->expr->data.diadic.right;
            changed = 1;
        }
    } while (changed != 0);
    if (((expression = statement->expr)->type == EFUNCCALL || expression->type == EFUNCCALLP) &&
        expression->data.diadic.left->type == EOBJREF && can_inline(expression->data.diadic.left) != 0) {
        result = try_inline_statement(statement, &changed);
        statement = result;
        if (changed != 0) {
            data_00582467 = 1;
            return result;
        }
    }
    inline_call_seen = 0;
    inline_statement_mode = 1;
    data_005824b5 = 0;
    inline_call_count = 0;
    statement->expr = inline_expression(statement->expr);
#if VERSION >= VERSION_GC_1_3
    if (data_005824b5 != 0) {
        inline_statement_mode = 1;
        data_005824b5 = 0;
        inline_call_count = 0;
        CInline_SerializeStatement(statement);
        statement->expr = inline_expression(statement->expr);
    }
#endif
    if (inline_call_seen != 0) {
        statement->expr = fold_constants(statement->expr);
        data_00582467 = 1;
    }
#if VERSION >= VERSION_GC_1_3
    if (inline_call_count != 0) {
#else
    if (inline_call_count != 0 && data_005824b5 == 0) {
#endif
        statement = expand_inline_calls(statement);
        data_00582467 = 1;
    }
    return statement;
}

void fn_005114e0(ENode *node)
{
    TypeClass *value1;
    UInt32 value2;

    for (;;) {
        switch (node->type) {
            case EOBJREF:
                fn_0050f240(node->data.objref);
                if (node->data.objref->datatype == TYPEFUNC) {
                    CExpr_AliasTransform(node);
                    break;
                }
                return;

            case EPOSTINC:
            case EPOSTDEC:
            case EPREINC:
            case EPREDEC:
            case EINDIRECT:
            case EMONMIN:
            case EBINNOT:
            case ELOGNOT:
            case EFORCELOAD:
            case ETYPCON:
            case EBITFIELD:
                node = node->data.monadic;
                break;

            case EMUL:
            case EMULV:
            case EDIV:
            case EMODULO:
            case EADDV:
            case ESUBV:
            case EADD:
            case ESUB:
            case ESHL:
            case ESHR:
            case ELESS:
            case EGREATER:
            case ELESSEQU:
            case EGREATEREQU:
            case EEQU:
            case ENOTEQU:
            case EAND:
            case EXOR:
            case EOR:
            case ELAND:
            case ELOR:
            case EASS:
            case EMULASS:
            case EDIVASS:
            case EMODASS:
            case EADDASS:
            case ESUBASS:
            case ESHLASS:
            case ESHRASS:
            case EANDASS:
            case EXORASS:
            case EORASS:
            case ECOMMA:
            case EPMODULO:
            case EROTL:
            case EROTR:
            case EBCLR:
            case EBTST:
            case EBSET:
                fn_005114e0(node->data.diadic.left);
                node = node->data.diadic.right;
                break;

            case EINTCONST:
            case EFLOATCONST:
            case ESTRINGCONST:
            case EPRECOMP:
            case EINSTRUCTION:
            case EVECTOR128CONST:
                return;

            case ELABEL: {
                InlineMemberPointerTarget *target;
                if ((target = node->data.memberFunctionPointer->target) != NULL)
                    target->flags |= 1;
                return;
            }

            case EFUNCCALL:
            case EFUNCCALLP: {
                ENodeList *argument;
                for (argument = node->data.funccall.args; argument != NULL; argument = argument->next)
                    fn_005114e0(argument->node);
                node = node->data.funccall.funcref;
                if (copts.warn_notinlined && !copts.dontinline && node->type == EOBJREF &&
                    (node->data.objref->qual & Q_INLINE) && node->data.objref->datatype != TYPECLASS &&
                    !CParser_IsVirtualFunction(node->data.objref, &value1, &value2))
                    CError_Warning(ERR_INLINE_FUNCTION_CALL_NOT_INLINED, node->data.objref);
                break;
            }

            case ENULLCHECK:
                fn_005114e0(node->data.diadic.left);
                node = node->data.diadic.right;
                break;

            case EMFPOINTER:
                *node = *nullnode();
                break;

            case ECOND:
                fn_005114e0(node->data.cond.cond);
                fn_005114e0(node->data.cond.expr1);
                node = node->data.cond.expr2;
                break;

            case EMEMBER: {
                ENode *expression;
                if ((expression = node->data.emember->expr) != NULL) {
                    *node = *expression;
                    break;
                }
            }
            case EOBJLIST:
                *node = *nullnode();
                break;

            default:
                CError_FATAL(ASSERT_LINE(2682, 3372));
                break;
        }
    }
}

void inline_statement_list(Statement *list)
{
    SInt16 limit;
    Statement *statement;
    Statement *result;
    struct CPrepCU *compilation;

    if (copts.dontinline == 0 && copts.inlineLimit >= 0) {
#if VERSION >= VERSION_GC_1_3
        if (copts.inline_bottom_up) {
            inline_max_size = copts.inlineMaxSize;
            while (inline_max_size > 1 && EstimateExpandedSizeOfFunction(list) > copts.inlineMaxTotalSize)
                inline_max_size >>= 1;
        }
#endif
        data_00582468 = 0;
        do {
            data_00582467 = 0;
            for (statement = list; statement != NULL; statement = statement->next) {
                switch (statement->type) {
                    case ST_RETURN:
                        if (statement->expr == NULL)
                            break;
                    case ST_EXPRESSION:
                    case ST_SWITCH:
                    case ST_IFGOTO:
                    case ST_IFNGOTO:
                    case ST_GOTOEXPR:
                        result = inline_statement(statement);
                        statement = result;
                        break;
                    case ST_NOP:
                    case ST_LABEL:
                    case ST_GOTO:
                    case ST_BEGINCATCH:
                    case ST_ENDCATCH:
                    case ST_ENDCATCHDTOR:
                    case ST_ASM:
                        break;
                    default:
                        CError_FATAL(ASSERT_LINE(2742, 3438));
                }
            }
#if VERSION >= VERSION_GC_1_3
            if (!copts.inline_bottom_up && data_00582467 == 0)
                break;
            if (copts.alwaysinline == 0 || copts.inline_bottom_up) {
#else
            if (data_00582467 == 0)
                break;
            if (copts.alwaysinline == 0) {
#endif
                if ((limit = copts.inlineLimit) == 0) {
#if VERSION >= VERSION_GC_1_3
                    if (copts.inline_bottom_up) {
                        if (data_00582468 + 1 >= 8)
                            break;
                    } else {
                        if (data_00582468 >= 3)
                            break;
                    }
#else
                    if (data_00582468 >= 3)
                        break;
#endif
                } else if (data_00582468 + 1 >= limit) {
                    break;
                }
            }
            compilation = (struct CPrepCU *)cprep_cu;
            if (CPrep_CallCompilerCallback(compilation->context, line_count) != 0)
                CError_Longjmp();
            data_00582468++;
        } while (1);
    }
    for (statement = list; statement != NULL; statement = statement->next) {
        if (statement->dobjstack != NULL)
            CExcept_CheckStackRefs(statement->dobjstack);
        switch (statement->type) {
            case ST_RETURN:
                if (statement->expr == NULL)
                    break;
            case ST_EXPRESSION:
            case ST_SWITCH:
            case ST_IFGOTO:
            case ST_IFNGOTO:
            case ST_GOTOEXPR:
                fn_005114e0(statement->expr);
                break;
            case ST_NOP:
            case ST_LABEL:
            case ST_GOTO:
            case ST_BEGINCATCH:
            case ST_ENDCATCH:
            case ST_ENDCATCHDTOR:
            case ST_ASM:
                break;
            default:
                CError_FATAL(ASSERT_LINE(2804, 3501));
        }
    }
}

SInt16 CInline_GetStatementIndex(Statement *link, Statement *target)
{
    SInt16 index = 0;

    while (link != NULL) {
        if (link == target)
            return index;
        link = link->next;
        index++;
    }
    CError_FATAL(ASSERT_LINE(2820, 3517));
    return 0;
}

void *create_inline_switch_data(Statement *base, Statement *classInfo)
{
    SwitchInfo *list;
    SwitchCase *node;
    InlineSwitchData *result;
    SInt16 count;

    list = (SwitchInfo *)classInfo->label;

    node = list->cases;
    count = 0;
    while (node != NULL) {
        count++;
        node = node->next;
    }

    result = galloc(count * 10 + 12);

    result->expression = fn_00513040(classInfo->expr, 2);

    result->defaultStatementIndex = CInline_GetStatementIndex(base, list->defaultlabel->stmt);
    result->valueType = list->sizetype;
    result->caseCount = count;

    for (node = list->cases, count = 0; node != NULL; node = node->next, count++) {
        result->entries[count].statementIndex = CInline_GetStatementIndex(base, node->label->stmt);
        result->entries[count].caseValue = node->min;
    }
    return result;
}

unsigned char fn_00511180(Object *function, Statement *statement)
{
    FuncArg *arg;
    Boolean status;
    unsigned char result;

    status = CMach_GetFunctionResultClass(TYPE_FUNC(function->type));
    if (status != 0) {
        if (status != 1 || (TYPE_FUNC(function->type)->functype->type == TYPECLASS &&
                            CClass_Destructor(TYPE_CLASS(TYPE_FUNC(function->type)->functype)) != NULL))
            return 0;
    }
    for (arg = TYPE_FUNC(function->type)->args; arg != NULL; arg = arg->next) {
        if (arg == &elipsis)
            return 0;
        if (arg == &oldstyle)
            break;
        if (arg->type->type == TYPECLASS) {
            if (CClass_Destructor(TYPE_CLASS(arg->type)) != NULL)
                return 0;
        }
    }
    result = 6;
    for (; statement != NULL; statement = statement->next) {
        if (statement->dobjstack != NULL)
            return 3;
        switch (statement->type) {
            case ST_EXPRESSION:
                break;
            case ST_RETURN:
                if (statement->next == NULL) {
                    if (statement->expr != NULL)
                        break;
                    if (TYPE_FUNC(function->type)->functype == &stvoid)
                        break;
                }
            default:
                result = 3;
                break;
        }
    }
    return result;
}

ExceptionAction *fn_005102f0(Statement *indexMap, Statement *info)
{
    ExceptionAction *src = info->dobjstack;
    ExceptionAction *dst = NULL;

    while (src != NULL) {
        ExceptionAction *copy = galloc(0x1e);

        copy->next = dst;
        dst = copy;
        copy->kind = src->kind;
        switch (src->kind) {
            case EAT_DESTROYLOCAL:
                copy->data.operands[0].value = CInline_GetObjectIndex(src->data.operands[0].object);
                copy->data.operands[1].value = src->data.operands[1].value;
                break;
            case EAT_DESTROYLOCALCOND:
                copy->data.operands[0].value = CInline_GetObjectIndex(src->data.operands[0].object);
                copy->data.operands[2].value = src->data.operands[2].value;
                copy->data.operands[1].value = CInline_GetObjectIndex(src->data.operands[1].object);
                break;
            case EAT_DESTROYLOCALOFFSET:
                copy->data.operands[0].value = CInline_GetObjectIndex(src->data.operands[0].object);
                copy->data.operands[1].value = src->data.operands[1].value;
                copy->data.operands[2].value = src->data.operands[2].value;
                break;
            case EAT_DESTROYLOCALPOINTER:
                copy->data.operands[0].value = CInline_GetObjectIndex(src->data.operands[0].object);
                copy->data.operands[1].value = src->data.operands[1].value;
                break;
            case EAT_DESTROYLOCALARRAY:
                copy->data.operands[0].value = CInline_GetObjectIndex(src->data.operands[0].object);
                copy->data.operands[1].value = src->data.operands[1].value;
                copy->data.operands[2].value = src->data.operands[2].value;
                copy->data.operands[3].value = src->data.operands[3].value;
                break;
            case 6:
                copy->data.operands[0].value = CInline_GetObjectIndex(src->data.operands[0].object);
                copy->data.operands[1].value = CInline_GetObjectIndex(src->data.operands[1].object);
                copy->data.operands[2].value = CInline_GetObjectIndex(src->data.operands[2].object);
                copy->data.operands[3].value = CInline_GetObjectIndex(src->data.operands[3].object);
                break;
            case EAT_DESTROYMEMBER:
            case EAT_DESTROYBASE:
                copy->data.operands[0].value = CInline_GetObjectIndex(src->data.operands[0].object);
                copy->data.operands[1].value = src->data.operands[1].value;
                copy->data.operands[2].value = src->data.operands[2].value;
                break;
            case EAT_DESTROYMEMBERCOND:
                copy->data.operands[0].value = CInline_GetObjectIndex(src->data.operands[0].object);
                copy->data.operands[1].value = CInline_GetObjectIndex(src->data.operands[1].object);
                copy->data.operands[2].value = src->data.operands[2].value;
                copy->data.operands[3].value = src->data.operands[3].value;
                break;
            case EAT_DESTROYMEMBERARRAY:
                copy->data.operands[0].value = CInline_GetObjectIndex(src->data.operands[0].object);
                copy->data.operands[1].value = src->data.operands[1].value;
                copy->data.operands[2].value = src->data.operands[2].value;
                copy->data.operands[3].value = src->data.operands[3].value;
                copy->data.operands[4].value = src->data.operands[4].value;
                break;
            case EAT_DELETEPOINTER:
            case EAT_DELETELOCALPOINTER:
                copy->data.operands[0].value = CInline_GetObjectIndex(src->data.operands[0].object);
                copy->data.operands[1].value = src->data.operands[1].value;
                break;
            case EAT_DELETEPOINTERCOND:
                copy->data.operands[0].value = CInline_GetObjectIndex(src->data.operands[0].object);
                copy->data.operands[1].value = src->data.operands[1].value;
                copy->data.operands[2].value = CInline_GetObjectIndex(src->data.operands[2].object);
                break;
            case EAT_CATCHBLOCK:
                copy->data.operands[0].value = CInline_GetObjectIndex(src->data.operands[0].object);
                copy->data.operands[1].value = CInline_GetObjectIndex(src->data.operands[1].object);
                copy->data.operands[2].value =
                    CInline_GetStatementIndex(indexMap->next, src->data.operands[2].label->stmt);
                copy->data.operands[3].value = src->data.operands[3].value;
                copy->data.operands[4].value = src->data.operands[4].value;
                copy->data.operands[5].value = src->data.operands[5].value;
                break;
            case EAT_ACTIVECATCHBLOCK:
                copy->data.operands[0].value = CInline_GetObjectIndex(src->data.operands[0].object);
                copy->data.operands[1].byte = src->data.operands[1].byte;
                break;
            case EAT_SPECIFICATION:
                copy->data.operands[0].value = src->data.operands[0].value;
                copy->data.operands[1].value = src->data.operands[1].value;
                copy->data.operands[2].value =
                    CInline_GetStatementIndex(indexMap->next, src->data.operands[2].label->stmt);
                copy->data.operands[3].value = CInline_GetObjectIndex(src->data.operands[3].object);
                break;
            case EAT_TERMINATE:
                break;
            default:
                CError_FATAL(ASSERT_LINE(3023, 3720));
                break;
        }
        src = src->next;
    }
    return dst;
}

void CInline_SaveInfo(CInlineInfo *out, Statement *list, Object *function)
{
    Statement *statement;
    CInlineVar *savedVar;
    IStmtRec *savedStatement;
    ObjectList *objects;
    ENode *expression;
    SInt32 count, nlocals;

    inline_statements = list->next;
    memclrw(out, sizeof(*out));
    out->kind = fn_00511180(function, list->next);
    if (copts.filesyminfo) {
        out->fileinfo = function_fileinfo;
        out->fileinfo.is_inline = 1;
        out->f1c = data_00587184;
        out->tokenoffset = function_tokenoffset;
#if VERSION >= VERSION_GC_2_7
        out->sourcefilepath = function_sourcefilepath;
#endif
        out->tokenline = function_token_line;
    }
    for (objects = arguments, count = 0; objects != NULL; objects = objects->next)
        count++;
    out->nargs = count;
    if (out->nargs > 0) {
        out->arginfo = galloc(count * sizeof(CInlineVar));
        data_0058245e = out->arginfo;
        memclrw(out->arginfo, count * sizeof(CInlineVar));
        CInline_SaveVars(arguments, &savedVar, 1, out->arginfo);
    }
    for (objects = locals, nlocals = 0; objects != NULL; objects = objects->next)
        if (objects->object->datatype == DLOCAL)
            nlocals++;
    out->nlocals = nlocals;
    if (out->nlocals > 0) {
        out->localinfo = galloc(nlocals * sizeof(CInlineVar));
        data_00582462 = out->localinfo;
        memclrw(out->localinfo, nlocals * sizeof(CInlineVar));
        CInline_SaveVars(locals, &savedVar, 0, out->localinfo);
    }
    count = 0;
    for (statement = list->next; statement != NULL; statement = statement->next)
        count++;
    out->nstmts = count;
    out->stmtinfo = galloc(count * sizeof(IStmtRec));
    statement = list->next;
    savedStatement = out->stmtinfo;
    for (; statement != NULL; statement = statement->next) {
        savedStatement->type = statement->type;
        savedStatement->flags = statement->flags;
        savedStatement->value = statement->value;
        savedStatement->exceptionActions = fn_005102f0(list, statement);
        savedStatement->sourceoffset = statement->sourceoffset;
#if VERSION >= VERSION_GC_2_7
        savedStatement->sourcefilepath = statement->sourcefilepath;
#endif
        switch (statement->type) {
            case ST_EXPRESSION:
            case ST_BEGINCATCH:
            case ST_ENDCATCH:
            case ST_ENDCATCHDTOR:
            case ST_GOTOEXPR:
                SaveName(savedStatement, statement->expr);
                break;
            case ST_RETURN:
                if (statement->expr) {
                    expression = CInline_GetName(statement->expr);
                    fn_005130b0(expression, 0);
                    savedStatement->data.operand = expression;
                } else {
                    savedStatement->data.operand = NULL;
                }
                break;
            case ST_GOTO:
                CInline_StoreIndex(savedStatement, (Statement **)list, statement->label->stmt);
                break;
            case ST_IFGOTO:
            case ST_IFNGOTO:
                expression = CInline_GetName(statement->expr);
                fn_005130b0(expression, 0);
                savedStatement->data.operand = expression;
                savedStatement->secondaryOperand.targetIndex =
                    CInline_GetStatementIndex(list->next, statement->label->stmt);
                break;
            case ST_SWITCH:
                savedStatement->data.switchInfo = create_inline_switch_data(list->next, statement);
                break;
            case ST_ASM:
                InlineAsm_CopyAndRemapParsedAsmInstruction(statement, list->next, &savedStatement->data.assembly,
                                                           &savedStatement->secondaryOperand.assemblyData);
                break;
            case ST_LABEL:
            case ST_NOP:
                break;
            default:
                CError_FATAL(ASSERT_LINE(3160, 3862));
        }
        savedStatement++;
    }
}

void CInline_ReconstructFunction(Object *function, CInlineInfo *rec, Statement *out)
{
    CInlineVar *arg;
    CLabel **table;
    Statement *cursor;
    IStmtRec *record;
    Statement *stmt;
    SInt32 i;
    ObjectList *node;
    Object *obj;
    ENode *expression;

    i = 0;
    function_fileinfo = rec->fileinfo;
    data_00587184 = rec->f1c;
    function_tokenoffset = rec->tokenoffset;
#if VERSION >= VERSION_GC_2_7
    function_sourcefilepath = rec->sourcefilepath;
#endif
    function_token_line = rec->tokenline;

    for (i = 0, arg = rec->arginfo; i < rec->nargs; i++, arg++) {
        if (i == 0) {
            arguments = node = lalloc(sizeof(ObjectList));
        } else {
            node = node->next = lalloc(sizeof(ObjectList));
        }
        obj = galloc(sizeof(Object));
        memclrw(obj, sizeof(Object));
        node->object = obj;
        node->next = NULL;
        obj->otype = OT_OBJECT;
        obj->access = ACCESSPUBLIC;
        obj->datatype = DLOCAL;
        obj->name = arg->name;
        obj->type = arg->type;
        obj->qual = arg->qual;
        set_object_sclass(obj, arg->storageFlags);
        CFunc_SetupLocalVarInfo(obj);
        if (rec->fileinfo.file) {
            obj->u.var.info->deftoken.tokenfile = (struct CPrepFileInfo *)rec->fileinfo.file;
            obj->u.var.info->deftoken.tokenoffset = rec->tokenoffset;
        }
    }

    for (i = 0, arg = rec->localinfo; i < rec->nlocals; i++, arg++) {
        if (i == 0) {
            locals = node = lalloc(sizeof(ObjectList));
        } else {
            node = node->next = lalloc(sizeof(ObjectList));
        }
        obj = galloc(sizeof(Object));
        memclrw(obj, sizeof(Object));
        node->object = obj;
        node->next = NULL;
        obj->otype = OT_OBJECT;
        obj->access = ACCESSPUBLIC;
        obj->datatype = DLOCAL;
        obj->name = arg->name;
        obj->type = arg->type;
        obj->qual = arg->qual;
        set_object_sclass(obj, arg->storageFlags);
        CFunc_SetupLocalVarInfo(obj);
        if (rec->fileinfo.file) {
            obj->u.var.info->deftoken.tokenfile = (struct CPrepFileInfo *)rec->fileinfo.file;
            obj->u.var.info->deftoken.tokenoffset = rec->tokenoffset;
        }
    }

#if VERSION >= VERSION_GC_1_3
    memo_list = NULL;
#endif
    fixup_list = NULL;
    table = (CLabel **)lalloc((SInt16)rec->nstmts * sizeof(*table));
    memclrw(table, (SInt16)rec->nstmts * sizeof(*table));
    for (i = 0, cursor = out, record = rec->stmtinfo; i < (SInt16)rec->nstmts; i++, record++) {
        cursor->next = lalloc(sizeof(Statement));
        cursor = cursor->next;
        cursor->type = record->type;
        cursor->value = record->value;
        cursor->flags = record->flags;
        cursor->sourceoffset = record->sourceoffset;
#if VERSION >= VERSION_GC_2_7
        cursor->sourcefilepath = record->sourcefilepath;
#endif
        cursor->dobjstack = copy_exception_actions(record, 0);
        cursor->next = NULL;
        switch (cursor->type) {
            case ST_NOP:
            case ST_GOTO:
                break;
            case ST_EXPRESSION:
            case ST_BEGINCATCH:
            case ST_ENDCATCH:
            case ST_ENDCATCHDTOR:
            case ST_GOTOEXPR:
                cursor->expr = fn_00513040(record->data.operand, 3);
                break;
            case ST_RETURN:
                if (record->data.operand != NULL) {
                    cursor->expr = fn_00513040(record->data.operand, 3);
                } else {
                    cursor->expr = NULL;
                }
                break;
            case ST_LABEL:
                cursor->label = newlabel();
                table[i] = cursor->label;
                cursor->label->stmt = cursor;
                break;
            case ST_IFGOTO:
            case ST_IFNGOTO:
                cursor->expr = fn_00513040(record->data.operand, 3);
                break;
            case ST_SWITCH:
                cursor->expr = fn_00513040(record->data.switchInfo->expression, 3);
                break;
            case ST_ASM:
                break;
            default:
                CError_FATAL(ASSERT_LINE(3305, 4017));
                break;
        }
    }

    stmt = out->next;
    record = rec->stmtinfo;
    while (stmt != NULL) {
        switch (stmt->type) {
            case ST_GOTO:
                if ((stmt->label = table[record->data.targetIndex]) == NULL)
                    CError_FATAL(ASSERT_LINE(3312, 4024));
                break;
            case ST_IFGOTO:
            case ST_IFNGOTO:
                if ((stmt->label = table[record->secondaryOperand.targetIndex]) == NULL)
                    CError_FATAL(ASSERT_LINE(3317, 4029));
                break;
            case ST_SWITCH:
                reconstruct_switch_info(stmt, record, table);
                break;
            case ST_ASM:
                InlineAsm_CopyInstructionAndResolveOperands(stmt, table, 0, record->data.assembly,
                                                            record->secondaryOperand.assemblyData);
                break;
        }
        stmt = stmt->next;
        record++;
    }

    inline_statements = out->next;
    while (fixup_list != NULL) {
        if (!(*fixup_list->destination = table[fixup_list->labelIndex]))
            CError_FATAL(ASSERT_LINE(3333, 4045));
        (void)table;
        (void)table;
        fixup_list = fixup_list->next;
    }
}

void generate_inline_code(Object *object, CInlineInfo *input, char mode)
{
    char savedFlag;
    Statement statement;
    CScopeSave savedScope;

    if (cprep_cu[0xe0] == 1) {
        return;
    }
    if (input == NULL) {
        return;
    }
    fn_0048b2c0();
    CScope_SetFunctionScope(object, &savedScope);
    CFunc_FuncGenSetup(&statement, object);
    CInline_ReconstructFunction(object, input, &statement);
    savedFlag = copts.filesyminfo;
    if ((copts.nosyminline != 0) || ((data_00587184 == 0 && (function_token_line == 0)))) {
        copts.filesyminfo = 0;
    }
#if VERSION >= VERSION_GC_1_3
    cinline_generating_function = object;
    cinline_generating_recursive = 0;
#endif
    inline_statement_list(&statement);
    if (anyerrors == 0) {
        if (copts.filesyminfo != 0) {
            fn_0043f1f0(&function_fileinfo);
        }
        CodeGen_Generator(&statement, object, mode, 0);
    }
    CScope_RestoreScope(&savedScope);
    copts.filesyminfo = savedFlag;
}

void CInline_AddFunctionPrecNode(Object *func, TypeClass *value, FileOffsetInfo *key, TokenStream *pair, Boolean flag)
{
    CPrecNode *entry = flag ? pendingInlineWork : pending_prec_nodes;
    CPrecNode *node;

    while (entry != NULL) {
        if (entry->obj == func)
            return;
        entry = entry->next;
    }

    CError_ASSERT(ASSERT_LINE(3422, 4132), func->type->type == TYPEFUNC);
    TYPE_FUNC(func->type)->flags |= FUNC_IS_TEMPL_INSTANCE;

    node = galloc(sizeof(CPrecNode));
    memclrw(node, sizeof(CPrecNode));
    node->kind = 0;
    node->obj = func;
    node->u.k0.contextClass = value;
    node->u.k0.location = *key;
    node->u.k0.tokenBuffer = *pair;
    if (flag) {
        node->next = pendingInlineWork;
        pendingInlineWork = node;
        TYPE_FUNC(func->type)->flags |= FUNC_INLINE_PENDING;
    } else {
        node->next = pending_prec_nodes;
        pending_prec_nodes = node;
    }
}

void CInline_AddSpecialization(Object *func, void *definition, void *specialization)
{
    CPrecNode *work;

    for (work = pendingInlineWork; work != NULL; work = work->next) {
        if (work->obj == func)
            return;
    }

    work = galloc(sizeof(*work));
    memclrw(work, sizeof(*work));
    work->kind = 2;
    work->obj = func;
    work->u.k2.definition = definition;
    work->u.k2.specialization = specialization;
    work->next = pendingInlineWork;
    pendingInlineWork = work;
    TYPE_FUNC(func->type)->flags |= FUNC_INLINE_PENDING;
}

void add_undefined_function_object(Object *object)
{
    InlineObjectEntry *entry;
    InlineObjectEntry *newEntry;
    if (!(((object->datatype == DFUNC) || (object->datatype == DVFUNC)) && ((object->flags & OBJECT_DEFINED) == 0) &&
          ((object->type->type != TYPEFUNC) || ((TYPE_FUNC(object->type)->flags & FUNC_IS_TEMPL) == 0)))) {
        return;
    }
    entry = undefined_function_objects;
    if (undefined_function_objects != NULL) {
        do {
            if (entry->object == object) {
                return;
            }
            entry = entry->next;
        } while (entry != NULL);
    }
    newEntry = lalloc(sizeof(InlineObjectEntry));
    newEntry->object = object;
    newEntry->next = undefined_function_objects;
    undefined_function_objects = newEntry;
    if ((object->qual & Q_INLINE) != 0 && (object->u.func.u != NULL)) {
        collect_undefined_function_objects(object->u.func.u);
    }
}

void add_undefined_exception_function_objects(ExceptionAction *entry)
{
    if (entry != NULL) {
        do {
            switch (entry->kind) {
                case EAT_DESTROYLOCAL:
                    add_undefined_function_object(entry->data.local.dtor);
                    break;
                case EAT_DESTROYLOCALCOND:
                    add_undefined_function_object(entry->data.local_cond.dtor);
                    break;
                case EAT_DESTROYLOCALOFFSET:
                    add_undefined_function_object(entry->data.local.dtor);
                    break;
                case EAT_DESTROYLOCALPOINTER:
                    add_undefined_function_object(entry->data.local_pointer.dtor);
                    break;
                case EAT_DESTROYLOCALARRAY:
                    add_undefined_function_object(entry->data.member_array.dtor);
                    break;
                case 6:
                    add_undefined_function_object(entry->data.operands[2].object);
                    break;
                case EAT_DESTROYMEMBER:
                case EAT_DESTROYBASE:
                    add_undefined_function_object(entry->data.member.dtor);
                    break;
                case EAT_DESTROYMEMBERCOND:
                    add_undefined_function_object(entry->data.member_cond.dtor);
                    break;
                case EAT_DESTROYMEMBERARRAY:
                    add_undefined_function_object(entry->data.member_array.dtor);
                    break;
                case EAT_DELETEPOINTER:
                case EAT_DELETELOCALPOINTER:
                    add_undefined_function_object(entry->data.delete_pointer.deletefunc);
                    break;
                case EAT_DELETEPOINTERCOND:
                    add_undefined_function_object(entry->data.delete_pointer_cond.deletefunc);
                    break;
                case EAT_CATCHBLOCK:
                case EAT_ACTIVECATCHBLOCK:
                case EAT_SPECIFICATION:
                case EAT_TERMINATE:
                    break;
                default:
                    CError_FATAL(ASSERT_LINE(3597, 4307));
            }
            entry = entry->next;
        } while (entry != NULL);
    }
}

void forward_objref(ENode *expr)
{
    Object *object;
    object = expr->data.objref;
    add_undefined_function_object(object);
}

void forward_statement_objrefs(Statement *stmt)
{
    while (stmt != NULL) {
        if (stmt->dobjstack != NULL)
            add_undefined_exception_function_objects(stmt->dobjstack);
        switch (stmt->type) {
            case ST_NOP:
            case ST_LABEL:
            case ST_GOTO:
            case ST_BEGINCATCH:
            case ST_ENDCATCH:
            case ST_ENDCATCHDTOR:
            case ST_ASM:
                break;
            case ST_RETURN:
                if (stmt->expr == NULL)
                    break;
            case ST_EXPRESSION:
            case ST_SWITCH:
            case ST_IFGOTO:
            case ST_IFNGOTO:
            case ST_GOTOEXPR:
                CExpr_SearchExprTree(stmt->expr, forward_objref, 1, EOBJREF);
                break;
            default:
                CError_FATAL(ASSERT_LINE(3658, 4368));
        }
        stmt = stmt->next;
    }
}

void collect_undefined_function_objects(CInlineInfo *inlineData)
{
    SInt16 statementIndex;
    ExceptionAction *action;

    for (statementIndex = 0; statementIndex < (SInt16)inlineData->nstmts; statementIndex++) {
        switch (inlineData->stmtinfo[statementIndex].type) {
            case 4:
            case 12:
            case 13:
            case 14:
            case 15:
                CExpr_SearchExprTree(inlineData->stmtinfo[statementIndex].data.operand, forward_objref, 1, EOBJREF);
                break;
            case 8:
                if (inlineData->stmtinfo[statementIndex].data.operand != NULL)
                    CExpr_SearchExprTree(inlineData->stmtinfo[statementIndex].data.operand, forward_objref, 1, EOBJREF);
                break;
            case 6:
            case 7:
                CExpr_SearchExprTree(inlineData->stmtinfo[statementIndex].data.operand, forward_objref, 1, EOBJREF);
                break;
            case 5:
                CExpr_SearchExprTree(
                    ((InlineSwitchData *)inlineData->stmtinfo[statementIndex].data.operand)->expression, forward_objref,
                    1, EOBJREF);
                break;
            case 1:
            case 2:
            case 3:
            case 16:
                break;
            default:
                CError_FATAL(ASSERT_LINE(3710, 4420));
        }
        for (action = inlineData->stmtinfo[statementIndex].exceptionActions; action != NULL; action = action->next) {
            switch (action->kind) {
                case EAT_DESTROYLOCAL:
                    add_undefined_function_object(action->data.local.dtor);
                    break;
                case EAT_DESTROYLOCALCOND:
                    add_undefined_function_object(action->data.local_cond.dtor);
                    break;
                case EAT_DESTROYLOCALOFFSET:
                    add_undefined_function_object(action->data.local_pointer.dtor);
                    break;
                case EAT_DESTROYLOCALPOINTER:
                    add_undefined_function_object(action->data.member_array.dtor);
                    break;
                case EAT_DESTROYLOCALARRAY:
                    add_undefined_function_object(action->data.member.dtor);
                    break;
                case EAT_DESTROYMEMBER:
                case EAT_DESTROYBASE:
                    add_undefined_function_object(action->data.delete_pointer.deletefunc);
                    break;
                case EAT_DESTROYMEMBERCOND:
                    add_undefined_function_object(action->data.member_cond.dtor);
                    break;
                case EAT_DESTROYMEMBERARRAY:
                    add_undefined_function_object(action->data.member_array.dtor);
                    break;
                case EAT_DELETEPOINTER:
                case EAT_DELETELOCALPOINTER:
                    add_undefined_function_object(action->data.pair.second);
                    break;
                case EAT_DELETEPOINTERCOND:
                    add_undefined_function_object(action->data.delete_pointer_cond.deletefunc);
                    break;
                case 6:
                case EAT_CATCHBLOCK:
                case EAT_ACTIVECATCHBLOCK:
                case EAT_SPECIFICATION:
                case EAT_TERMINATE:
                    break;
                default:
                    CError_FATAL(ASSERT_LINE(3760, 4470));
            }
        }
    }
}

void fn_0050f240(Object *object)
{
    CInlineInfo *body;
    InlineNode *pending;
    UInt32 functionFlags;
    TypeFunc *functionType;
    object->flags |= OBJECT_FLAGS_2;
    switch (object->datatype) {
        case DFUNC:
        case DVFUNC:
            if ((object->qual & Q_INLINE) != 0) {
                if ((body = (CInlineInfo *)object->u.func.u) != NULL && (object->flags & OBJECT_DEFINED) == 0 &&
                    ((functionType = TYPE_FUNC(object->type))->flags & FUNC_IS_TEMPL) == 0) {
                    pending = galloc(sizeof(InlineNode));
                    pending->func = object;
                    pending->body = body;
                    pending->flag = 0;
                    pending->next = deferredInlineNodes;
                    deferredInlineNodes = pending;
                    object->flags |= OBJECT_DEFINED;
                    return;
                }
            }
            functionType = TYPE_FUNC(object->type);
            if (((functionFlags = functionType->flags) & FUNC_AUTO_GENERATED) != 0 &&
                (functionFlags & FUNC_DEFINED) == 0) {
                CInline_EnsurePending(object);
                return;
            }
            if ((functionFlags & FUNC_INLINE_PENDING) != 0) {
                CInline_MovePending(object);
                return;
            }
            return;
        case DALIAS:
            fn_0050f240(object->u.alias.object);
            return;
        case DDATA:
            if ((object->qual & Q_INLINE_DATA) != 0) {
                CInit_ExportConst(object);
            }
            if ((object->flags & OBJECT_LAZY) != 0) {
                object->flags &= ~OBJECT_LAZY;
                CParser_CallBackAction(object);
            }
            return;
        default:
            return;
    }
}

Boolean fn_0050f120(struct InlineObjectEntry *list)
{
    Boolean result = 0;
    while (list != NULL) {
        Object *obj = list->object;
        CPrecNode *p;
        if ((TYPE_FUNC(obj->type)->flags & FUNC_AUTO_GENERATED) && !(TYPE_FUNC(obj->type)->flags & FUNC_DEFINED)) {
            CInline_EnsurePending(obj);
            result = 1;
        } else if ((obj->qual & Q_IS_TEMPLATED) != 0 && CTemplateNew_InstantiateInlineTemplateObject(obj)) {
            result = 1;
        } else {
            for (p = pending_prec_nodes; p != NULL; p = p->next) {
                if (obj == p->obj) {
                    result = 1;
                    break;
                }
            }
            if ((TYPE_FUNC(obj->type)->flags & FUNC_INLINE_PENDING) != 0) {
                CInline_MovePending(obj);
                result = 1;
            }
        }
        list = list->next;
    }
    return result;
}

Boolean check_statement_count_and_locals_size(Object *func, Statement *stmt)
{
    ObjectList *list;
    SInt32 count = 0;
    SInt32 size;
    UInt8 type;

    while (stmt != NULL) {
        if ((type = stmt->type) != ST_NOP && type != ST_LABEL)
            count++;
        if (count > INLINE_STATEMENT_LIMIT)
            return 0;
        stmt = stmt->next;
    }

    for (list = locals, size = 0; list != NULL; list = list->next)
        size += list->object->type->size;

    if (size > 0x400)
        return 0;
    return 1;
}

void fn_0050ee60(Statement *stmt, Object *func, Boolean flag)
{
    Boolean autoInline;
    Boolean isInline;
    CInlineInfo *tmp;

    TYPE_FUNC(func->type)->flags |= FUNC_DEFINED;
    isInline = autoInline = 0;

    if (!(func->qual & Q_INLINE)) {
        if (copts.auto_inline && !copts.dontinline && fn_00511180(func, stmt->next) &&
            check_statement_count_and_locals_size(func, stmt->next)) {
            isInline = autoInline = 1;
            TYPE_FUNC(func->type)->flags |= FUNC_AUTO_INLINE;
        }
    } else {
        isInline = 1;
    }

    if (isInline) {
        DumpIR_OptimizeStatementList(func, stmt);
        tmp = galloc(sizeof(CInlineInfo));
        CInline_SaveInfo(tmp, stmt, func);
        func->u.func.u = tmp;
        if (!autoInline && !(func->flags & 2)) {
            if (dispatching_deferred_node) {
                undefined_function_objects = NULL;
                CInline_Cleanup(stmt);
            }
            return;
        }
    }

    func->flags |= 4;
    undefined_function_objects = NULL;

    if (CInline_Cleanup(stmt) || copts.defer_codegen) {
        CInlineInfo *body;
        InlineNode *node;

        if (!isInline) {
            body = galloc(sizeof(CInlineInfo));
            CInline_SaveInfo(body, stmt, func);
        } else {
            body = func->u.func.u;
        }
        node = galloc(sizeof(InlineNode));
        node->func = func;
        node->body = body;
        node->flag = flag;
        node->next = deferredInlineNodes;
        deferredInlineNodes = node;
    } else {
#if VERSION >= VERSION_GC_1_3
        cinline_generating_function = func;
        cinline_generating_recursive = 0;
#endif
        inline_statement_list(stmt);
        if (copts.filesyminfo)
            fn_0043f1f0(&function_fileinfo);
        if (!anyerrors)
            CodeGen_Generator(stmt, func, flag, 0);
    }
}

void make_auto_generated_method(Object *func)
{
    TypeClass *tclass;

    CError_ASSERT(ASSERT_LINE(4062, 4771), TYPE_METHOD(func->type)->flags & FUNC_AUTO_GENERATED);
    CError_ASSERT(ASSERT_LINE(4063, 4772), TYPE_METHOD(func->type)->flags & FUNC_METHOD);

    tclass = TYPE_METHOD(func->type)->theclass;

    if (func == CClass_DefaultConstructor(tclass)) {
        if (func->u.func.defargdata != NULL)
            CABI_MakeDefaultArgConstructor(tclass, func);
        else
            CABI_GenerateClassFunction(tclass, func);
        return;
    }
    if (func == CClass_CopyConstructor(tclass)) {
        CABI_GenClassFunction(tclass, func);
        return;
    }
    if (func == CClass_AssignmentOperator(tclass)) {
        CABI_MakeDefaultConstructor(tclass, func);
        return;
    }
    if (func == CClass_Destructor(tclass)) {
        CABI_MakeDefaultDestructor(tclass, func);
        return;
    }
    CError_FATAL(ASSERT_LINE(4097, 4806));
}

static ENode *adjust(ENode *f, ENode *e)
{
    Type *et;
    Type *ft;
    ENode *r = f;
    ft = f->rtype;
    et = e->rtype;
    if (ft != et) {
        if (ft->type == TYPEINT && et->type == TYPEINT)
            r = makemonadicnode(r, ETYPCON);
        r->rtype = e->rtype;
    }
    return r;
}

static ENode *get_input(SInt32 index)
{
    return data_0058245a[index].expr;
}

static SInt32 MemoFirst(ENode *key)
{
    MemoNode *fresh;
    MemoNode *m;
    ENode *k;
    k = key, m = memo_list;
    for (; m; m = m->next)
        if (m->key == k)
            return m->val;
    fresh = lalloc(12);
    fresh->next = memo_list;
    memo_list = fresh;
    fresh->key = key;
    fresh->val = CParser_GetUniqueID();
    return fresh->val;
}

static SInt32 CInline_Memo(ENode *key)
{
    ENode *k;
    MemoNode *m;
    k = key, m = memo_list;
    for (; m != NULL; m = m->next)
        if (m->key == k)
            return m->val;
    (m = lalloc(12))->next = memo_list;
    memo_list = m;
    m->key = key;
    m->val = CParser_GetUniqueID();
    {
        SInt32 result = m->val;
        return result;
    }
}

void parse_inline_definition(struct CPrecNode *inlineInfo)
{
    Object *object;
    TemplClassInst *methodClass;
    TemplClassInst *contextClass;
    DeclInfo parseState;
    SInt32 inputState;

    object = inlineInfo->obj;
    CPrep_InsertTokenBuffer(&inlineInfo->u.k0.tokenBuffer, &inputState);
    function_fileinfo = inlineInfo->u.k0.location;
    data_00587184 = data_00588454;
    tk = CPrepTokenizer_GetNextToken();
    switch (tk) {
        default:
            CError_FATAL(ASSERT_LINE(4152, 4861));
        case ':':
        case '{':
        case TK_TRY: {
            declaration_token = *CPrep_GetLastBufferedToken();
            TYPE_FUNC(object->type)->flags &= ~FUNC_DEFINED;
            if (object->type->type == TYPEFUNC && (TYPE_METHOD(object->type)->flags & FUNC_METHOD) != 0 &&
                (methodClass = CInline_FindNestedTemplInst(TYPE_METHOD(object->type)->theclass)) != NULL) {
                CTemplateNew_ParseFuncDef(object, methodClass, NULL);
            } else {
                memclrw(&parseState, sizeof(parseState));
                if (inlineInfo->u.k0.contextClass != NULL) {
                    if ((contextClass = CInline_FindNestedTemplInst((TypeClass *)inlineInfo->u.k0.contextClass)) !=
                        NULL) {
                        CTemplateNew_ParseFuncDef(object, contextClass, (TypeClass *)inlineInfo->u.k0.contextClass);
                    } else {
                        CFunc_ParseFuncDef(object, &parseState, inlineInfo->u.k0.contextClass, 0, 0, NULL);
                    }
                } else {
                    CFunc_ParseFuncDef(object, &parseState, NULL, 0, 0, NULL);
                }
            }
        }
    }
    CPrep_RemoveBufferedTokens(&inlineInfo->u.k0.tokenBuffer, &inputState);
}

unsigned char fn_0050ebc0(void)
{
    CPrecNode *node;

    if (anyerrors == 0U) {
        for (node = pending_prec_nodes; node != NULL; node = node->next) {
            if (node->kind == 0U) {
                return 0;
            }
        }
    }
    return 1;
}

static ENode *CInline_CopyConst(ENode *e)
{
    ENode *r;

    switch (e->type) {
        case EOBJREF:
            r = lalloc(sizeof(ENode));
            *r = *e;
            return r;
        case ETEMP:
            CError_FATAL(ASSERT_LINE(1136, 1272));
            break;
    }
    return NULL;
}

static void add_chain(ChainRec **head, Statement *node, IStmtRec *ent)
{
    ChainRec *r = lalloc(12);
    r->next = *head;
    *head = r;
    r->node = node;
    r->ent = ent;
}

static ENode *gen_expr_save(void *x)
{
    UInt8 v1;
    UInt8 v0;
    struct MemoNode *v2;

    v1 = alloc_state;
    alloc_state = 1;
    v0 = evalMode;
    evalMode = 4;
    v2 = memo_list;
    memo_list = NULL;
    x = fn_00513240(x);
    alloc_state = v1;
    evalMode = v0;
    memo_list = v2;
    return (ENode *)x;
}

Boolean CInline_DispatchNextDeferredNode(void)
{
    CPrecNode *work;
    TypeFunc *functionType;

    if (!anyerrors) {
        work = pending_prec_nodes;
        if (work != NULL) {
            pending_prec_nodes = pending_prec_nodes->next;
            dispatching_deferred_node = 1;
            switch (work->kind) {
                case 3:
                    make_auto_generated_method(work->obj);
                    break;
                case 0:
                    if (!(work->obj->flags & 4))
                        parse_inline_definition(work);
                    break;
                case 1:
                    functionType = TYPE_FUNC(work->obj->type);
                    if (!(functionType->flags & FUNC_DEFINED))
                        CTemplateNew_CompileObject(work->u.k1.classTemplate, work->u.k1.context, work->u.k1.source,
                                                   work->obj, 0);
                    break;
                case 2:
                    functionType = TYPE_FUNC(work->obj->type);
                    if (!(functionType->flags & FUNC_DEFINED))
                        CTemplateNew_InstantiateFunction(work->u.k2.definition, work->u.k2.specialization, 0);
                    break;
                default:
                    CError_FATAL(ASSERT_LINE(4292, 5002));
            }
            dispatching_deferred_node = 0;
            return 1;
        }
        if (deferredInlineNodes != NULL && copts.defer_codegen == 0) {
            InlineNode *deferred = deferredInlineNodes;

            deferredInlineNodes = deferred->next;
            generate_inline_code(deferred->func, deferred->body, deferred->flag);
            return 1;
        }
    }
    return 0;
}

PendingFunction *generate_guarded_initializers(PendingFunction *pending)
{
    Statement *lastStatement;
    CLabel *label;
    Object *group;
    Statement *statement;
    Object *function;
    HashNameNode *groupName;

    group = pending->cls;
    function = CParser_NewCompilerDefDataObject();
    function->type = TYPE(&stsignedchar);
    groupName = COptimizer_GetFunctionObject(group);
    function->name = CParser_NameConcat("__init__", groupName->name);
    function->qual = Q_WEAK;
    CInit_DeclareData(function, NULL, NULL, function->type->size);
    statement = CFunc_AppendStatement(6);
    statement->expr = create_objectnode(function);
    label = newlabel();
    statement->label = label;
    do {
        statement = CFunc_AppendStatement(ST_EXPRESSION);
        statement->expr = fn_00513040((ENode *)pending->func, 0);
        pending = pending->next;
    } while (pending && pending->cls == group);
    lastStatement = CFunc_AppendStatement(4);
    lastStatement->expr = makediadicnode(create_objectnode(function), intconstnode(TYPE(&stsignedchar), 1), EASS);
    lastStatement = CFunc_AppendStatement(2);
    lastStatement->label = label;
    label->stmt = lastStatement;
    return pending;
}

void CInline_GeneratePendingFunctionBody(void)
{
    Statement body;
    PendingFunction *pending;
    NameSpace *functionNamespace;
    Statement *statement;
    UInt8 savedFileSymInfo;
    struct InlineObjectEntry *objects;

    if (pending_functions == NULL || anyerrors != 0) {
        return;
    }
    undefined_function_objects = NULL;
    for (pending = pending_functions; pending != NULL; pending = pending->next) {
        CExpr_SearchExprTree((ENode *)pending->func, forward_objref, 1, EOBJREF);
    }
    objects = undefined_function_objects;
    fn_0050f120(objects);
    while (CInline_DispatchNextDeferredNode()) {
    }
    functionNamespace = CFunc_FuncGenSetup(&body, NULL);
    savedFileSymInfo = copts.filesyminfo;
    copts.filesyminfo = 0;
    pending = pending_functions;
    while (pending != NULL) {
        if (pending->cls->nspace->theclass != NULL &&
            (pending->cls->nspace->theclass->flags & CLASS_IS_TEMPL_INST) != 0) {
            pending = generate_guarded_initializers(pending);
        } else {
            statement = CFunc_AppendStatement(ST_EXPRESSION);
            statement->expr = fn_00513040((ENode *)pending->func, 0);
            pending = pending->next;
        }
    }
    CFunc_CodeCleanup(&body);
#if VERSION >= VERSION_GC_1_3
    cinline_generating_function = NULL;
    cinline_generating_recursive = 0;
#endif
    inline_statement_list(&body);
    if (!anyerrors) {
        if (copts.filesyminfo != 0) {
            fn_0043f1f0(&function_fileinfo);
        }
        CodeGen_Generator(&body, NULL, 0, 1);
    }
    cscope_current = functionNamespace->parent;
    copts.filesyminfo = savedFileSymInfo;
}

#pragma auto_inline off
SInt16 CABI_GetStructResultArgumentIndex(TypeFunc *type)
{
    return 0;
}

#pragma auto_inline reset
