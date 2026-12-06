#define CERROR_FILE "CExpr2.c"
#include "version.h"
#include <stdarg.h>
#include "compiler/common.h"
#include "compiler/CExpr2.h"
#include "compiler/enode.h"
#include "compiler/objects.h"
#include "compiler/scopes.h"
#include "compiler/types.h"
#include "compiler/CABI.h"
#include "compiler/CClass.h"
#include "compiler/CDecl.h"
#include "compiler/CError.h"
#include "compiler/CExpr.h"
#include "compiler/CFunc.h"
#include "compiler/CInit.h"
#include "compiler/CInt64.h"
#include "compiler/CMachine.h"
#include "compiler/CMangler.h"
#include "compiler/CObjC.h"
#include "compiler/CObjCModern.h"
#include "compiler/CPrepTokenizer.h"
#include "compiler/CTemplateFunc.h"
#include "compiler/CodeGen.h"
#include "compiler/CompilerTools.h"
#include "compiler/PPCError.h"

#include "Compiler/Types.h"

#if VERSION >= VERSION_GC_1_3
#define ASSERT_LINE(old, current) (current)
#define IS_BASE_CLASS_AT_DEPTH(sourceClass, targetClass, depth)                                                        \
    CClass_IsBaseClass(sourceClass, targetClass, depth, 0, 0)
#define BASE_CLASS_DEPTH(depth) (depth)
#define CALL_NOT_THROUGH_ALIAS(hadAlias) (!(hadAlias))
#define IS_CONSTRUCTOR_CALL(functype) (TYPE_FUNC(functype)->flags & FUNC_IS_CTOR)
#define ENODE_TYPE_COUNT MAXEXPR
#else
#define ASSERT_LINE(old, current) (old)
#define IS_BASE_CLASS_AT_DEPTH(sourceClass, targetClass, depth)                                                        \
    (fn_004eb810(), CClass_FindBasePath(sourceClass, targetClass, 0, 1))
#define BASE_CLASS_DEPTH(depth) CClass_GetBasePathLevel()
#define CALL_NOT_THROUGH_ALIAS(hadAlias) 1
#define IS_CONSTRUCTOR_CALL(functype) 0
#define ENODE_TYPE_COUNT 75
#endif

FuncArg elipsis;
struct Object *array_allocation_runtime_function;
struct ENode *converted_expr;
Boolean (*data_00587fd8)(int value, struct Object *object);
UInt8 data_0058850e;
UInt8 data_0058852b;

static FuncArg data_00555090 = {0};
static FuncArg right_operand_arg = {0};
static FuncArg operator_operand_arg = {&right_operand_arg};

static SInt32 conversion_score;
static void *array_bound;
static ComparisonValues bestComparison;
static UInt8 expr_search_types[ENODE_TYPE_COUNT];
static UInt8 expr_replace_types[75];
static void (*data_00580748)(ENode *);
static SInt32 data_0058074c;
static Type *data_00580750;
static Type *data_00580754;

static void InitLookup(ConversionIterator *lu, TypeClass *tclass);

static ENode *make_intconst(Type *type, SInt32 value);
static ENode *mk_intconst_flat(Type *type, SInt32 value);
static ENode *mk_zero(Type *type);
static ENode *mk_intconst(Type *type, SInt32 value);
static ENode *mk_intconst0(Type *type);

static inline void CExpr_ConversionIteratorInit(ConversionIterator *search, Type *type)
{
    TypeClass *theclass = TYPE_CLASS(type);

    memclrw(search, sizeof(ConversionIterator));
    if ((theclass->flags & CLASS_IS_CONVERTIBLE) != 0) {
        search->coniter = &search->myconiter;
        search->myconiter.tclass = theclass;
        build_convertible_bases_tree(&search->myconiter);
        CScope_InitObjectIterator(&search->objiter, theclass->nspace);
    }
}

static inline ENode *CExpr_OperatorConversion(ENode *expr, Type *type)
{
    if (expr->rtype->type == TYPECLASS && type) {
        if (user_assign_check(expr, type, 0, 1, 0, 1))
            return converted_expr;
        CError_ReportError(ERR_ILLEGAL_OPERAND);
    }
    return expr;
}

static inline void consider_conversion(Object *conversion, ENodeList *args, ArgMatch *match)
{
    match_function_arguments(conversion, &operator_operand_arg, args, match);
    if (match->object == conversion) {
        data_00580750 = operator_operand_arg.type;
        data_00580754 = right_operand_arg.type;
    }
}

static inline Boolean accept_conversion_type(Type *type, short mode)
{
    switch (mode) {
        case 0:
            return type->type == TYPEINT;
        case 1:
            return type->type == TYPEINT || type->type == TYPEFLOAT;
        case 2:
            return type->type == TYPEINT || type->type == TYPEFLOAT || type->type == TYPEPOINTER;
        case 3:
            return type->type == TYPEPOINTER;
        default:
            CError_FATAL(ASSERT_LINE(3728, 3912));
            return 0;
    }
}

static inline ENode *enumOperand(ENode *expr, UInt8 type)
{
    if (type != TYPEENUM) {
        CError_ReportError(ERR_ILLEGAL_OPERAND);
        return nullnode();
    }
    expr->rtype = TYPE_ENUM(expr->rtype)->enumtype;
    return expr;
}

static inline void CExpr_ArithmeticOperand(ENode **expr)
{
    switch ((SInt8)(*expr)->rtype->type) {
        case TYPEINT:
        case TYPEFLOAT:
            break;
        case TYPEENUM:
            (*expr)->rtype = TYPE_ENUM((*expr)->rtype)->enumtype;
            break;
        default:
            CError_ReportError(ERR_ILLEGAL_OPERAND);
            *expr = nullnode();
            break;
    }
}

static inline ENode *CExpr_IntegralPromotion(ENode *expr)
{
    ENode *conv;

    if (expr->rtype->type != TYPEINT)
        expr = forceintegral(expr);
    if (TYPE_INTEGRAL(expr->rtype)->integral >= IT_INT)
        return expr;
    if (expr->type != EINTCONST) {
        conv = lalloc(sizeof(ENode));
        conv->type = ETYPCON;
        conv->cost = expr->cost;
        if (!conv->cost)
            conv->cost = 1;
        conv->flags = expr->flags & ENODE_FLAG_QUALS;
        conv->rtype = expr->rtype;
        conv->data.monadic = expr;
        expr = conv;
    }
    expr->rtype = (Type *)&stsignedint;
    return expr;
}

void fn_004743d0(ENode *e)
{
    ENodeList *list;

    for (;;) {
        if (expr_search_types[e->type] != 0)
            (*data_00580748)(e);
        switch (e->type) {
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
                e = e->data.monadic;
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
                fn_004743d0(e->data.diadic.left);
                e = e->data.diadic.right;
                break;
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
            case EMEMBER:
            case EINSTRUCTION:
            case EVECTOR128CONST:
                return;
            case EFUNCCALL:
            case EFUNCCALLP:
                for (list = e->data.funccall.args; list != NULL; list = list->next)
                    fn_004743d0(list->node);
                e = e->data.funccall.funcref;
                break;
            case ENULLCHECK:
                fn_004743d0(e->data.monadic);
                e = e->data.diadic.right;
                break;
            case EMFPOINTER:
                fn_004743d0(e->data.monadic);
                e = e->data.diadic.right;
                break;
            case ECOND:
                fn_004743d0(e->data.cond.cond);
                fn_004743d0(e->data.cond.expr1);
                e = e->data.cond.expr2;
                break;
#if VERSION >= VERSION_GC_1_3
            case ENEWEXCEPTION:
            case ENEWEXCEPTIONARRAY:
                fn_004743d0(e->data.newexception.initexpr);
                e = e->data.newexception.tryexpr;
                break;
            case EINITTRYCATCH:
                if (e->data.itc.initexpr)
                    fn_004743d0(e->data.itc.initexpr);
                if (e->data.itc.tryexpr)
                    fn_004743d0(e->data.itc.tryexpr);
                if (e->data.itc.catchexpr)
                    fn_004743d0(e->data.itc.catchexpr);
                if (e->data.itc.result)
                    fn_004743d0(e->data.itc.result);
                return;
#endif
            default:
                CError_FATAL(ASSERT_LINE(106, 128));
                return;
        }
    }
}

void CExpr_SearchExprTree(ENode *expr, void (*value)(ENode *), SInt32 count, ...)
{
    va_list ap;
    SInt16 i;

    data_00580748 = value;
    va_start(ap, count);
    for (i = 0; i < ENODE_TYPE_COUNT; i++)
        expr_search_types[i] = 0;
    for (i = 0; i < count; i++)
        expr_search_types[va_arg(ap, SInt32)] = 1;
    va_end(ap);
    fn_004743d0(expr);
}

ENode *replace_expr_tree_nodes(ENode *node)
{
    if (expr_replace_types[node->type] != 0) {
        SInt32 callback = data_0058074c;
        ENode *(*fix)(ENode *) = (ENode * (*)(ENode *)) callback;
        ENode *fixed = fix(node);
        if (fixed == NULL)
            return node;
        node = fixed;
    }

    switch (node->type) {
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
            node->data.monadic = replace_expr_tree_nodes(node->data.monadic);
            return node;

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
            node->data.diadic.left = replace_expr_tree_nodes(node->data.diadic.left);
            node->data.diadic.right = replace_expr_tree_nodes(node->data.diadic.right);
            return node;

        case EINTCONST:
        case EFLOATCONST:
        case ESTRINGCONST:
        case EOBJREF:
        case EPRECOMP:
        case ETEMP:
        case EARGOBJ:
        case ELOCOBJ:
        case ELABEL:
        case EMEMBER:
        case EINSTRUCTION:
        case EVECTOR128CONST:
            return node;

        case EFUNCCALL:
        case EFUNCCALLP: {
            ENodeList *l;
            for (l = node->data.funccall.args; l != NULL; l = l->next)
                l->node = replace_expr_tree_nodes(l->node);
            node->data.funccall.funcref = replace_expr_tree_nodes(node->data.funccall.funcref);
            return node;
        }

        case ENULLCHECK:
            node->data.diadic.left = replace_expr_tree_nodes(node->data.diadic.left);
            node->data.diadic.right = replace_expr_tree_nodes(node->data.diadic.right);
            return node;

        case EMFPOINTER:
            node->data.diadic.left = replace_expr_tree_nodes(node->data.diadic.left);
            node->data.diadic.right = replace_expr_tree_nodes(node->data.diadic.right);
            return node;

        case ECOND:
            node->data.cond.cond = replace_expr_tree_nodes(node->data.cond.cond);
            node->data.cond.expr1 = replace_expr_tree_nodes(node->data.cond.expr1);
            node->data.cond.expr2 = replace_expr_tree_nodes(node->data.cond.expr2);
            return node;

        default:
            CError_FATAL(198);
            return NULL;
    }
}

void CExpr_AliasTransform(ENode *expr)
{
    ENode *n;

    Object *obj = expr->data.objref;
    obj->u.alias.member != NULL;
    if (obj->u.alias.offset != 0) {
        n = makediadicnode(create_objectrefnode(obj->u.alias.object),
                           intconstnode((Type *)&stunsignedlong, obj->u.alias.offset), EADD);
        *expr = *n;
    } else {
        expr->data.objref = obj->u.alias.object;
    }
}

ENode *CExpr_UnaryFloatExpression(ENode *ene)
{
    return ene;
}

ENode *CExpr_BinaryFloatExpression(ENode *node)
{
    return node;
}

ENode *CExpr_NewENode(UInt8 kind)
{
    ENode *node;

    node = lalloc(sizeof(ENode));
    memclrw(node, sizeof(ENode));
    node->type = kind;
    return node;
}

ENode *CExpr_NewTemplDepENode(unsigned int value)
{
    ENode *node = lalloc(sizeof(ENode));
    memclrw(node, sizeof(ENode));
    node->type = ETEMPLDEP;
    node->rtype = &data_0055d5c0;
    node->data.templdep.subtype = value;
    return node;
}

ENode *nullnode(void)
{
    ENode *node = CExpr_NewENode(EINTCONST);
    node->rtype = (Type *)&stsignedlong;
    return node;
}

ENode *intconstnode(Type *valueType, SInt32 value)
{
    ENode *expr = CExpr_NewENode(EINTCONST);
    expr->rtype = valueType;
    CInt64_SetLong(&expr->data.intval, value);
    return expr;
}

ENode *forceintegral(ENode *expr)
{
    if (expr->rtype->type != TYPEENUM) {
        CError_ReportError(ERR_ILLEGAL_OPERAND);
        return nullnode();
    }
    expr->rtype = TYPE_ENUM(expr->rtype)->enumtype;
    return expr;
}

ENode *makemonadicnode(ENode *expr, UInt8 type)
{
    ENode *node;

    node = lalloc(sizeof(ENode));
    node->type = type;
    node->cost = expr->cost;
    if (node->cost == 0) {
        node->cost = 1;
    }
    node->flags = expr->flags & ENODE_FLAG_QUALS;
    node->rtype = expr->rtype;
    node->data.monadic = expr;
    return node;
}

ENode *makediadicnode(ENode *left, ENode *right, UInt8 ty)
{
    ENode *node = lalloc(sizeof(ENode));

    node->type = ty;
    node->rtype = left->rtype;
    node->data.diadic.left = left;
    node->data.diadic.right = right;
    if (left->cost != right->cost) {
        node->cost = right->cost;
        if (left->cost > node->cost) {
            node->cost = left->cost;
        }
    } else {
        node->cost = right->cost + 1;
        if (node->cost > 200) {
            node->cost = 200;
        }
    }
    node->flags = (UInt16)((left->flags | right->flags) & 3);
    return node;
}

ENode *makecommaexpression(ENode *a, ENode *b)
{
    ENode *n;

    if (b->type == EINDIRECT && b->data.monadic->type != EBITFIELD) {
        UInt8 save = copts.cplusplus;
        copts.cplusplus = 1;
        n = makediadicnode(a, getnodeaddress(b, 0), ECOMMA);
        copts.cplusplus = save;
        n->rtype = n->data.diadic.right->rtype;
        n = makemonadicnode(n, EINDIRECT);
    } else {
        n = makediadicnode(a, b, ECOMMA);
    }
    n->rtype = b->rtype;
    n->flags = b->flags;
    return n;
}

SInt16 iszero(ENode *node)
{
    ENode *number;
    switch (node->type) {
        case EINTCONST:
            return (Boolean)(node->data.intval.hi == 0 && node->data.intval.lo == 0);
        case EFLOATCONST:
            number = node;
            return CMach_FloatIsZero(number->data.floatval.data.value);
    }
    return 0;
}

SInt16 isnotzero(ENode *node)
{
    int b;
    ENode *number;
    Object *obj;

    switch (node->type) {
        case EINTCONST:
            return !(Boolean)(node->data.intval.hi == 0 && node->data.intval.lo == 0);
        case EFLOATCONST:
            number = node;
            b = FALSE;
            if (CMach_FloatIsZero(number->data.floatval.data.value) == 0)
                b = TRUE;
            return b;
        case ESTRINGCONST:
        case ETEMP:
            return TRUE;
        case EOBJREF:
            obj = node->data.addr.objref;
            break;
        case EADD:
        case ESUB:
            if (node->data.diadic.left->type == EOBJREF && node->data.diadic.right->type == EINTCONST)
                obj = node->data.diadic.left->data.addr.objref;
            else if (node->data.diadic.left->type == EINTCONST && node->data.diadic.right->type == EOBJREF)
                obj = node->data.diadic.right->data.addr.objref;
            else
                return FALSE;
            break;
        default:
            return FALSE;
    }

    switch (obj->datatype) {
        case DLOCAL:
            return TRUE;
        default:
            return FALSE;
    }
}

UInt8 CExpr_IsOne(ENode *expr)
{
    if (expr->type == EINTCONST) {
        return CInt64_Equal(expr->data.intval, cint64_one);
    }
    if (expr->type == EFLOATCONST) {
        return CMach_FloatIsOne(expr->data.floatval.data.value);
    }
    return 0;
}

UInt8 CExpr_AllBitsSet(ENode *p)
{
#if VERSION >= VERSION_GC_1_3
    SInt32 v;

    if (ENODE_IS(p, EINTCONST)) {
        switch (p->rtype->size) {
            case 1:
                v = CInt64_GetULong(&p->data.intval) & 0xFF;
                return v == 0xFF;
            case 2:
                v = CInt64_GetULong(&p->data.intval) & 0xFFFF;
                return v == 0xFFFF;
            case 3:
                v = CInt64_GetULong(&p->data.intval) & 0xFFFFFF;
                return v == 0xFFFFFF;
            case 4:
                v = CInt64_GetULong(&p->data.intval) & 0xFFFFFFFF;
                return v == 0xFFFFFFFF;
            default:
                return CInt64_Equal(p->data.intval, cint64_negone);
        }
    }
#else
    if (p->type == '2') {
        if (p->rtype->size <= 2) {
            return (0xffff & (unsigned int)p->data.intval.lo) == 0xffff;
        }
        if (p->data.intval.lo != -1) {
            return '\0';
        }
        if (p->rtype->size <= 4) {
            return '\x01';
        }
        return p->data.intval.hi == -1;
    }
#endif
    return '\0';
}

ENode *CExpr_NewETEMPNode(Type *value, unsigned int withAuxiliary)
{
    SInt32 uniqueID;
    ENode *node;

    node = lalloc(sizeof(ENode));
    node->type = ETEMP;
    node->cost = 0;
    node->flags = 0;
    node->rtype = CDecl_NewPointerType(value);
    node->data.temp.type = value;
    if ((Boolean)withAuxiliary)
        uniqueID = CParser_GetUniqueID();
    else
        uniqueID = 0;
    node->data.temp.uniqueid = uniqueID;
    node->data.temp.needs_dtor = 0;
    return node;
}

ENode *CExpr_GetETEMPCopy(ENode *expr)
{
    ENode *temp;
    ENode *tempCopy;
    ENode *target;
    ENode *assignment;
    ENode *result;

    temp = CExpr_NewETEMPNode(expr->rtype, 1);
    temp->flags = expr->flags;

#if VERSION >= VERSION_GC_1_3
    if (temp->rtype->type != TYPEPOINTER)
        CError_FATAL(636);
#endif
    tempCopy = lalloc(sizeof(ENode));
    *tempCopy = *temp;

    target = makemonadicnode(tempCopy, EINDIRECT);
#if VERSION >= VERSION_GC_1_3
    target->rtype = TYPE_POINTER(target->rtype)->target;
#else
    target->rtype = expr->rtype;
#endif

    assignment = makediadicnode(target, expr, EASS);
    assignment->data.diadic.right = lalloc(sizeof(ENode));
    *assignment->data.diadic.right = *expr;
    *expr = *assignment;

    result = makemonadicnode(temp, EINDIRECT);
    result->rtype = expr->rtype;

    return result;
}

ENode *integralpromote(ENode *node)
{
    UInt8 t;
    Type *type;

    if ((t = (type = node->rtype)->type) != TYPEINT) {
        if (t != TYPEENUM) {
            CError_ReportError(ERR_ILLEGAL_OPERAND);
            node = lalloc(sizeof(ENode));
            memclrw(node, sizeof(ENode));
            node->type = EINTCONST;
            node->rtype = (Type *)&stsignedlong;
        } else {
            node->rtype = TYPE_ENUM(type)->enumtype;
        }
    }

    if (TYPE_INTEGRAL(node->rtype)->integral >= IT_INT)
        return node;

    if (node->type != EINTCONST) {
        ENode *newnode = lalloc(sizeof(ENode));

        newnode->type = ETYPCON;
        newnode->cost = node->cost;
        if (newnode->cost == 0)
            newnode->cost = 1;
        newnode->flags = node->flags & ENODE_FLAG_QUALS;
        newnode->rtype = node->rtype;
        newnode->data.monadic = node;
        node = newnode;
    }
    node->rtype = (Type *)&stsignedint;

    return node;
}

CInt64 CExpr_IntConstConvert(Type *type, Type *otherType, CInt64 value)
{
    if (type == (Type *)&stbool)
        return CMach_CalcIntDiadic(otherType, value, 0x169, cint64_zero);
#if VERSION >= VERSION_GC_1_3
    if ((type->type == TYPEINT && TYPE_INTEGRAL(type)->integral >= 0x11) ||
        (otherType->type == TYPEINT && TYPE_INTEGRAL(otherType)->integral >= 0x11))
        return CMach_CalcVec2x32Convert(type, otherType, value);
#endif
    return CMach_CalcIntDiadic(type, value, 0x2b, cint64_zero);
}

ENode *promote(ENode *expr, Type *type)
{
    if (expr->type == EINTCONST) {
        if (type->type == TYPEFLOAT) {
            expr->type = EFLOATCONST;
            expr->data.floatval = CMach_CalcFloatConvertFromInt(expr->rtype, expr->data.intval);
        } else {
            expr->data.intval = CExpr_IntConstConvert(type, expr->rtype, expr->data.intval);
        }
        expr->rtype = type;
        return expr;
    }
    if (expr->type == EFLOATCONST) {
        if (type->type == TYPEFLOAT) {
            expr->data.floatval = CMachine_RoundFloatToType(type, expr->data.floatval);
            expr->rtype = type;
            return expr;
        }
        if (type->type == TYPEINT) {
            expr->data.intval = CMach_CalcIntConvertFromFloat(type, expr->data.floatval.data.value);
            expr->type = EINTCONST;
            expr->rtype = type;
            return expr;
        }
    }
    {
        ENode *node = lalloc(sizeof(ENode));
        node->type = ETYPCON;
        node->cost = expr->cost;
        if (node->cost == 0)
            node->cost = 1;
        node->flags = expr->flags & 3;
        node->rtype = expr->rtype;
        node->data.monadic = expr;
        node->rtype = type;
        return node;
    }
}

void CExpr_ArithmeticConversion(ENode **left, ENode **right)
{
    ENode **temp;

    CExpr_ArithmeticOperand(left);
    CExpr_ArithmeticOperand(right);
    if ((*left)->rtype->type == TYPEFLOAT || (*right)->rtype->type == TYPEFLOAT) {
        if ((*left)->rtype == (*right)->rtype)
            return;
        if (TYPE_INTEGRAL((*left)->rtype)->integral > TYPE_INTEGRAL((*right)->rtype)->integral)
            *right = promote(*right, (*left)->rtype);
        else
            *left = promote(*left, (*right)->rtype);
    } else {
        *left = CExpr_IntegralPromotion(*left);
        *right = CExpr_IntegralPromotion(*right);
        if ((*left)->rtype == (*right)->rtype)
            return;
        if (TYPE_INTEGRAL((*left)->rtype)->integral < TYPE_INTEGRAL((*right)->rtype)->integral) {
            temp = left;
            left = right;
            right = temp;
        }
        if ((*left)->rtype->size == (*right)->rtype->size && !is_unsigned((*left)->rtype) &&
            is_unsigned((*right)->rtype)) {
            if ((*left)->rtype == (Type *)&stsignedlong)
                *left = promote(*left, (Type *)&stunsignedlong);
            else {
                if ((*left)->rtype != (Type *)&stsignedlonglong)
                    CError_FATAL(ASSERT_LINE(735, 838));
                *left = promote(*left, (Type *)&stunsignedlonglong);
            }
        }
        *right = promote(*right, (*left)->rtype);
    }
}

ENode *get_indirect_operand(ENode *node)
{
    for (;;) {
        switch (node->type) {
            case EINDIRECT:
                node = node->data.monadic;
                for (;;) {
                    switch (node->type) {
                        case EOBJREF: {
                            ENode *copy = lalloc(sizeof(ENode));
                            *copy = *node;
                            return copy;
                        }
                        case ECOMMA:
                            node = node->data.diadic.right;
                            break;
                        default:
                            return CExpr_GetETEMPCopy(node);
                    }
                }
            case EPOSTINC:
            case EPOSTDEC:
            case EPREINC:
            case EPREDEC:
                node = node->data.monadic;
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
                node = node->data.diadic.left;
                break;
            case ECOMMA:
                node = node->data.diadic.right;
                break;
            default:
                return NULL;
        }
    }
}

ENode *CExpr_TempModifyExpr(ENode *expr)
{
    Type *type;
    ENode *node;
    ENode *temp;
    ENode *tempRef;
    ENode *assignment;
    ENode *flagRef;
    ENode *trueValue;
    ENode *flagAssignment;
    ENode *sequence;
    ENode *resultRef;

    type = expr->rtype;
    temp = CExpr_NewETEMPNode(type, 1);

    node = get_indirect_operand(expr);
    if (node == NULL) {
        CError_ReportError(ERR_NOT_LVALUE);
        return expr;
    }

    tempRef = makemonadicnode(temp, EINDIRECT);
    tempRef->rtype = type;
    assignment = makediadicnode(tempRef, expr, EASS);
    flagRef = makemonadicnode(node, EINDIRECT);
    flagRef->rtype = type;
    trueValue = make_intconst((Type *)&stbool, 1);
    flagAssignment = makediadicnode(flagRef, trueValue, EASS);
    sequence = makediadicnode(assignment, flagAssignment, ECOMMA);
    resultRef = makemonadicnode(temp, EINDIRECT);
    resultRef->rtype = type;
    return makediadicnode(sequence, resultRef, ECOMMA);
}

static ENode *make_intconst(Type *type, SInt32 value)
{
    ENode *n = lalloc(sizeof(ENode));
    memclrw(n, sizeof(ENode));
    n->type = EINTCONST;
    n->rtype = (Type *)&stsignedlong;
    n->rtype = type;
    n->data.intval.lo = (UInt32)value;
    n->data.intval.hi = (value < 0) ? -1 : 0;
    return n;
}

Boolean CExpr_IsLValue(ENode *expr)
{
    Boolean flag = copts.cplusplus;

    while (expr->type != EINDIRECT) {
        switch (expr->type) {
            case EPREINC:
            case EPREDEC:
                return copts.cplusplus;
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
                if (!flag)
                    return 0;
                expr = expr->data.diadic.left;
                break;
            case ECOMMA:
                if (!flag)
                    return 0;
                expr = expr->data.diadic.right;
                break;
            case ECOND:
                if (copts.cplusplus && iscpp_typeequal(expr->data.cond.expr1->rtype, expr->data.cond.expr2->rtype) &&
                    !(expr->data.cond.expr1->rtype->type == TYPEPOINTER &&
                      (expr->data.cond.expr1->flags & ENODE_FLAG_QUALS) !=
                          (expr->data.cond.expr2->flags & ENODE_FLAG_QUALS)))
                    return CExpr_IsLValue(expr->data.cond.expr1) && CExpr_IsLValue(expr->data.cond.expr2);
                return 0;
            default:
                return 0;
        }
    }

    expr = expr->data.monadic;
    switch (expr->type) {
        case ETEMP:
            return 0;
        case EFUNCCALL:
            if (TYPE_FUNC(expr->data.funccall.functype)->functype->type == TYPEPOINTER &&
                !IS_CONSTRUCTOR_CALL(expr->data.funccall.functype))
                break;
            return 0;
    }
    return 1;
}

ENode *CExpr_LValue(ENode *expr, Boolean checkConst, Boolean reportError)
{
    for (;;) {
        UInt8 objtype = expr->type;
        switch (objtype) {
            case ETYPCON:
                if ((!copts.pointercast_lvalue && copts.ANSIstrict) || expr->rtype->type != TYPEPOINTER ||
                    expr->data.monadic->rtype->type != TYPEPOINTER)
                    break;
                switch (expr->data.monadic->type) {
                    case EINDIRECT:
                    case ETYPCON:
                        expr->data.monadic->rtype = expr->rtype;
                        expr->data.monadic->flags = expr->flags;
                        expr = expr->data.monadic;
                        continue;
                }
                break;

            case EINDIRECT:
                if (reportError) {
                    if (!CExpr_IsLValue(expr))
                        CError_Warning(ERR_NOT_LVALUE);
#if VERSION >= VERSION_GC_1_3
                    if (expr->data.monadic->type == EOBJREF && expr->data.monadic->data.objref->name == this_arg_name &&
                        cscope_currentfunc != NULL && cscope_currentclass != NULL &&
                        expr->data.monadic->data.objref == CClass_ThisSelfObject())
                        CError_ReportError(ERR_ILLEGAL_USE_THIS);
#endif
                }
#if VERSION >= VERSION_GC_1_3
                if (checkConst) {
                    if (CParser_IsConst(expr->rtype, expr->flags & ENODE_FLAG_QUALS))
                        CError_ReportError(ERR_ILLEGAL_ASSIGNMENT_CONSTANT);
                }
#else
                if (checkConst) {
                    UInt32 qual;

                    switch ((SInt8)expr->rtype->type) {
                        case TYPEPOINTER:
                            qual = TYPE_POINTER(expr->rtype)->qual;
                            break;
                        case TYPEMEMBERPOINTER:
                            qual = TYPE_MEMBER_POINTER(expr->rtype)->qual;
                            break;
                        default:
                            qual = expr->flags;
                            break;
                    }
                    if (qual & Q_CONST)
                        CError_ReportError(ERR_ILLEGAL_ASSIGNMENT_CONSTANT);
                }
#endif
                return expr;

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
            case ECOMMA: {
                ENode *tmp, *comma, *result;
                if (!copts.cplusplus)
                    break;
                tmp = get_indirect_operand(expr);
                if (tmp != NULL) {
                    comma = makediadicnode(expr, tmp, ECOMMA);
                    comma->rtype = comma->data.diadic.right->rtype;
                    result = makemonadicnode(comma, EINDIRECT);
                    result->rtype = expr->rtype;
                    return result;
                }
                CError_ReportError(ERR_UNIMPLEMENTED_C_FEATURE);
                return expr;
            }

            case ECOND: {
                ENode *result;
                if (!copts.cplusplus)
                    break;
                if (!iscpp_typeequal(expr->data.cond.expr1->rtype, expr->data.cond.expr2->rtype))
                    break;
                if (expr->data.cond.expr1->rtype->type == TYPEPOINTER &&
                    (expr->data.cond.expr1->flags & 3) != (expr->data.cond.expr2->flags & 3))
                    break;
                expr->data.cond.expr1 = CExpr_LValue(expr->data.cond.expr1, checkConst, reportError);
                expr->data.cond.expr2 = CExpr_LValue(expr->data.cond.expr2, checkConst, reportError);
                if (expr->data.cond.expr1->type != EINDIRECT || expr->data.cond.expr2->type != EINDIRECT ||
                    expr->data.cond.expr1->data.monadic->type == EBITFIELD ||
                    expr->data.cond.expr2->data.monadic->type == EBITFIELD)
                    break;
                expr->data.cond.expr1 = getnodeaddress(expr->data.cond.expr1, 0);
                expr->data.cond.expr2 = getnodeaddress(expr->data.cond.expr2, 0);
                expr->rtype = expr->data.cond.expr1->rtype;
                result = makemonadicnode(expr, EINDIRECT);
                result->rtype = TPTR_TARGET(result->rtype);
                return result;
            }

            case EFUNCCALL: {
                ENode *temp, *tempCopy, *indirect, *assignment, *comma, *result;
                if (expr->rtype->type != TYPECLASS && expr->rtype->type != TYPESTRUCT)
                    break;
                if (Type_RequiresMemoryReturn(expr->rtype))
                    break;
                temp = CExpr_NewETEMPNode(expr->rtype, 1);
                tempCopy = lalloc(sizeof(ENode));
                *tempCopy = *temp;
                indirect = makemonadicnode(temp, EINDIRECT);
                indirect->rtype = expr->rtype;
                assignment = makediadicnode(indirect, expr, EASS);
                comma = makediadicnode(assignment, tempCopy, ECOMMA);
                comma->rtype = tempCopy->rtype;
                result = makemonadicnode(comma, EINDIRECT);
                result->rtype = expr->rtype;
                return result;
            }

            default:
                break;
        }
        break;
    }
    if (reportError)
        CError_ReportError(ERR_NOT_LVALUE);
    return expr;
}

ENode *CExpr_MakeObjRefNode(Object *obj, Boolean flag)
{
    ENode *node;
    if (obj->sclass == TK_TYPEDEF) {
        CError_ReportError(ERR_EXPRESSION_SYNTAX_ERROR);
        return intconstnode((Type *)&void_ptr, 0);
    }
    node = lalloc(sizeof(*node));
    memclrw(node, sizeof(*node));
    node->type = EOBJREF;
    node->data.addr.objref = obj;
    node->rtype = CDecl_NewPointerType(obj->type);
    if (obj->type->type != TYPEFUNC)
        node->flags = obj->qual & Q_CV;
    if (flag)
        obj->flags |= OBJECT_USED;
    return node;
}

ENode *create_objectrefnode(Object *obj)
{
    if (data_00587fd8 != NULL && !data_00587fd8(0, obj))
        return intconstnode((Type *)&void_ptr, 0);
    return CExpr_MakeObjRefNode(obj, 1);
}

ENode *create_objectnode2(Object *obj)
{
    ENode *expr;

    if (data_00587fd8 != NULL && !data_00587fd8(0, obj))
        return nullnode();
    expr = makemonadicnode(CExpr_MakeObjRefNode(obj, 1), EINDIRECT);
    expr->rtype = TYPE_POINTER(expr->rtype)->target;
    return expr;
}

ENode *create_objectnode(Object *object)
{
    return checkreference(create_objectnode2(object));
}

ENode *CExpr_IsTempConstruction(ENode *e, Type *type, ENode **out)
{
    ENodeList *args;

    if (e->type != EINDIRECT || e->rtype != type || e->data.monadic->type != EFUNCCALL ||
        (args = e->data.monadic->data.funccall.args) == NULL)
        return NULL;

    if (e->data.monadic->data.funccall.funcref->type != EOBJREF ||
        CClass_IsConstructor(e->data.monadic->data.funccall.funcref->data.objref) == 0) {
        if (e->data.monadic->data.funccall.functype->functype != type)
            return NULL;
        if (CABI_GetStructResultArgumentIndex(e->data.monadic->data.funccall.functype) == 1) {
            args = args->next;
            if (args == NULL)
#if VERSION >= VERSION_GC_1_3
                CError_FATAL(1277);
#else
                CError_FATAL(1154);
#endif
        }
    }
    if (out != NULL)
        *out = args->node;
    return e->data.monadic;
}

ENode *CExpr_AdjustFunctionCall(ENode *p)
{
    ENodeList *item;
    ENode *node;

    switch ((SInt8)p->data.funccall.functype->functype->type) {
        case TYPECLASS:
            CDecl_CompleteType(p->data.funccall.functype->functype);
        case TYPESTRUCT:
            if (p->data.funccall.functype->functype->size == 0)
                CError_ReportError(ERR_ILLEGAL_USE_INCOMPLETE_STRUCT_UNION_CLASS, p->data.funccall.functype->functype,
                                   0);
            break;
    }

    if (CMach_GetFunctionResultClass(p->data.funccall.functype)) {
        item = lalloc(sizeof(ENodeList));
        if (p->data.funccall.functype->functype->type == TYPECLASS) {
            CDecl_CompleteType(p->data.funccall.functype->functype);
            if (CClass_Destructor(TYPE_CLASS(p->data.funccall.functype->functype)))
                item->node = create_temp_node2(p->rtype);
            else
                item->node = create_temp_node(p->rtype);
        } else {
            item->node = create_temp_node(p->rtype);
        }
        item->next = p->data.funccall.args;
        p->data.funccall.args = item;

        if (p->data.funccall.funcref->flags & 0x10)
            p = CSOM_AppendPointerArgCall(p, item);

        p = makemonadicnode(p, EINDIRECT);
        p->data.monadic->rtype = CDecl_NewPointerType(p->rtype);
        return p;
    }

    if (p->data.funccall.funcref->flags & 0x10)
        p = CSOM_AppendPointerArgCall(p, NULL);
    return p;
}

ENode *funccallexpr(Object *func, ENode *arg1, ENode *arg2, ENode *arg3, ENode *arg4)
{
    ENode *expr;
    TypeFunc *tfunc;
    ENodeList *list;

    tfunc = TYPE_FUNC(func->type);
    CError_ASSERT(ASSERT_LINE(1288, 1411), IS_TYPE_FUNC(tfunc));

    expr = lalloc(sizeof(ENode));
    expr->type = EFUNCCALL;
    expr->cost = 4;
    expr->rtype = tfunc->functype;
    expr->flags = tfunc->qual & ENODE_FLAG_QUALS;
    expr->data.funccall.funcref = create_objectrefnode(func);
    expr->data.funccall.functype = tfunc;

    if (arg1) {
        list = lalloc(sizeof(ENodeList));
        expr->data.funccall.args = list;
        list->node = arg1;
        if (arg2) {
            list->next = lalloc(sizeof(ENodeList));
            list = list->next;
            list->node = arg2;
            if (arg3) {
                list->next = lalloc(sizeof(ENodeList));
                list = list->next;
                list->node = arg3;
                if (arg4) {
                    list->next = lalloc(sizeof(ENodeList));
                    list = list->next;
                    list->node = arg4;
                }
            }
        }
        list->next = NULL;
    } else {
        expr->data.funccall.args = NULL;
    }

    return CExpr_AdjustFunctionCall(expr);
}

ENode *CExpr_FuncCallSix(Object *func, ENode *arg1, ENode *arg2, ENode *arg3, ENode *arg4, ENode *arg5, ENode *arg6)
{
    ENode *expr;
    TypeFunc *tfunc;
    ENodeList *list;

    tfunc = TYPE_FUNC(func->type);
    CError_ASSERT(ASSERT_LINE(1337, 1460), IS_TYPE_FUNC(tfunc));

    expr = lalloc(sizeof(ENode));
    expr->type = EFUNCCALL;
    expr->cost = 4;
    expr->rtype = tfunc->functype;
    expr->flags = tfunc->qual & ENODE_FLAG_QUALS;
    expr->data.funccall.funcref = create_objectrefnode(func);
    expr->data.funccall.functype = tfunc;

    list = lalloc(sizeof(ENodeList));
    expr->data.funccall.args = list;
    list->node = arg1;
    list->next = lalloc(sizeof(ENodeList));
    list = list->next;
    list->node = arg2;
    list->next = lalloc(sizeof(ENodeList));
    list = list->next;
    list->node = arg3;
    list->next = lalloc(sizeof(ENodeList));
    list = list->next;
    list->node = arg4;
    list->next = lalloc(sizeof(ENodeList));
    list = list->next;
    list->node = arg5;
    if (arg6) {
        list->next = lalloc(sizeof(ENodeList));
        list = list->next;
        list->node = arg6;
    }
    list->next = NULL;

    return CExpr_AdjustFunctionCall(expr);
}

void init_comparison_values(unsigned int kind, ComparisonValues *counts, Type *sourceType, unsigned int sourceQual,
                            Type *targetType, unsigned int targetQual, unsigned int flag)
{
    unsigned int compareQual;
    memclrw(counts, sizeof(ComparisonValues));
    switch ((short)kind) {
        case 1:
            counts->kind1 += 1U;
            break;
        case 2:
            counts->kind2 += 1U;
            break;
        case 3:
            counts->kind3 += 1U;
            counts->kind3Weight += conversion_score;
            break;
        default:
            CError_FATAL(ASSERT_LINE(1381, 1504));
            break;
    }
    do {
        if ((unsigned char)flag == 0U) {
            if (targetType->type != TYPEPOINTER)
                break;
            compareQual = (sourceType->type == TYPEPOINTER) || ((TYPE_POINTER(targetType)->qual & Q_REFERENCE) != 0);
            if (compareQual == 0U)
                break;
        }
        if ((targetQual & 1U) == (sourceQual & 1U))
            counts->qualifierMatches += 1U;
        if ((targetQual & 2U) == (sourceQual & 2U))
            counts->qualifierMatches += 1U;
    } while (0);
}

void CExpr_MatchCV(Type *firstType, UInt32 firstQualifiers, Type *secondType, UInt32 secondQualifiers, ArgMatch *match)
{
    Boolean comparePointerQualifiers;

    if (TYPE_POINTER(secondType)->qual & Q_REFERENCE) {
        secondType = TPTR_TARGET(secondType);
        comparePointerQualifiers = 1;
    } else {
        comparePointerQualifiers = 0;
    }

    while (secondType->type == TYPEPOINTER && firstType->type == TYPEPOINTER) {
        if (comparePointerQualifiers) {
            if ((TYPE_POINTER(firstType)->qual & Q_CONST) != (TYPE_POINTER(secondType)->qual & Q_CONST))
                match->qualificationPenalty--;
            if ((TYPE_POINTER(firstType)->qual & Q_VOLATILE) != (TYPE_POINTER(secondType)->qual & Q_VOLATILE))
                match->qualificationPenalty--;
        }
        secondType = TPTR_TARGET(secondType);
        firstType = TPTR_TARGET(firstType);
        comparePointerQualifiers = 1;
    }

    if ((firstQualifiers & Q_CONST) != (secondQualifiers & Q_CONST))
        match->qualificationPenalty--;
    if ((firstQualifiers & Q_VOLATILE) != (secondQualifiers & Q_VOLATILE))
        match->qualificationPenalty--;
}

Boolean CExpr_MatchAssign(Type *target, UInt32 qualifiers, ENode *expression, ArgMatch *scores)
{
    SInt16 score = assign_check(expression, target, qualifiers, 0, 0, 1);
    switch (score) {
        case 0:
            return 0;
        case 1:
            scores->score1Count++;
            break;
        case 2:
            scores->score2Count++;
            break;
        case 3:
            scores->score3Count++;
            scores->score3Value += conversion_score;
            break;
        case 4:
            scores->score4Count++;
            scores->score4Value0 += bestComparison.kind1;
            scores->score4Value1 += bestComparison.kind2;
            scores->score4Value2 += bestComparison.kind3;
            scores->score4Value3 += bestComparison.kind3Weight;
            scores->score4Value4 += bestComparison.qualifierMatches;
            break;
        default:
            CError_FATAL(ASSERT_LINE(1462, 1585));
    }
    if (target->type == TYPEPOINTER) {
        CExpr_MatchCV(expression->rtype, expression->flags & ENODE_FLAG_QUALS, target, qualifiers, scores);
    }
    return 1;
}

SInt16 compare_short_arrays_lexicographically(SInt16 *left, SInt16 *right, Boolean compareFifth)
{
    if (left[0] > right[0])
        return 1;
    if (left[0] == right[0]) {
        if (left[1] > right[1])
            return 1;
        if (left[1] == right[1]) {
            if (left[2] > right[2])
                return 1;
            if (left[2] == right[2]) {
                if (left[3] > right[3])
                    return 1;
                if (left[3] == right[3]) {
                    if (!compareFifth)
                        return 0;
                    if (left[4] > right[4])
                        return 1;
                    if (left[4] == right[4])
                        return 0;
                }
            }
        }
    }
    return -1;
}

SInt32 check_member_pointer_conversion(Type *type, ENode *expr, Boolean convert)
{
    short depth;
    ENode *node = lalloc(sizeof(ENode));
    *node = *expr;
    if (node->rtype->type != TYPEMEMBERPOINTER) {
        node = CExpr_MemberPointerConversion(node, type, convert);
        if (is_typeequal(node->rtype, type) != 0) {
            if (convert != 0)
                converted_expr = node;
            return 3;
        }
    }
    if (node->rtype->type == TYPEMEMBERPOINTER) {
        CError_ASSERT(ASSERT_LINE(1531, 1656), TYPE_MEMBER_POINTER(type)->ty2->type == TYPECLASS);
        CError_ASSERT(ASSERT_LINE(1532, 1657), TYPE_MEMBER_POINTER(node->rtype)->ty2->type == TYPECLASS);
        if (IS_BASE_CLASS_AT_DEPTH(TYPE_CLASS(TYPE_MEMBER_POINTER(type)->ty2),
                                   TYPE_CLASS(TYPE_MEMBER_POINTER(node->rtype)->ty2), &depth) != 0) {
            conversion_score = 1000 - BASE_CLASS_DEPTH(depth);
            if (convert != 0)
                converted_expr =
                    POINTER_TO_MEMBER_CAST(node, TYPE_MEMBER_POINTER(node->rtype), TYPE_MEMBER_POINTER(type), 1);
            return 3;
        }
    }
    return 0;
}

ENode *CExpr_ClassPointerCast(BClassList *path, ENode *node, Boolean checkNull)
{
    ENode *result = node;
    TypeClass *currentClass = TYPE_CLASS(path->type);
    Boolean changed = 0;
    ClassList *base;
    ENode *constant;

    CError_ASSERT(ASSERT_LINE(1567, 1691), path != NULL);

    if (node->rtype->type != TYPEPOINTER) {
        CError_ReportError(ERR_EXPRESSION_SYNTAX_ERROR);
        return node;
    }

    for (path = path->next; path != NULL; path = path->next) {
        for (base = currentClass->bases; base != NULL; base = base->next) {
            if (TYPE(base->base) == path->type)
                break;
        }

        if (base == NULL) {
            CError_ReportError(ERR_ILLEGAL_USE_NON_STATIC_MEMBER);
            while (path->next != NULL)
                path = path->next;
            constant = lalloc(sizeof(ENode));
            memclrw(constant, sizeof(ENode));
            constant->type = EINTCONST;
            constant->rtype = (Type *)&stsignedlong;
            constant->rtype = CDecl_NewPointerType(path->type);
            return constant;
        }

        if (base->is_virtual) {
            if (base->base->sominfo == NULL) {
                SInt32 offset;
                changed = 1;
                offset = base->offset;
                if (offset != 0) {
                    if (canadd(result, offset) == 0) {
                        constant = intconstnode((Type *)&stunsignedlong, offset);
                        result = makediadicnode(result, constant, EADD);
                        optimizecomm(result);
                    }
                }
                result->rtype = CDecl_NewPointerType(CDecl_NewPointerType(TYPE(base->base)));
                result = makemonadicnode(result, EINDIRECT);
            }
        } else {
            SInt32 offset = base->offset;
            if (offset != 0) {
                changed = 1;
                if (canadd(result, offset) == 0) {
                    constant = intconstnode((Type *)&stunsignedlong, offset);
                    result = makediadicnode(result, constant, EADD);
                    optimizecomm(result);
                }
            }
        }

        switch (result->type) {
            case EPOSTINC:
            case EPOSTDEC:
            case EPREINC:
            case EPREDEC:
                result = makemonadicnode(result, ETYPCON);
                break;
        }

        result->rtype = CDecl_NewPointerType(TYPE(base->base));
        currentClass = TYPE_CLASS(path->type);
    }

    if (checkNull != 0 && changed != 0) {
        result = do_castnullcheck(result, node);
    }
    return result;
}

ENode *CExpr_GetClassAccessNode(BClassList *scope, BClassList *baseList, ENode *node,
#if VERSION >= VERSION_GC_1_3
                                Object *object,
#endif
                                UInt8 access, Boolean checkAccess)
{
    TypeClass *rtype;
    BClassList *classList;

    if (node == NULL) {
        if (cscope_currentfunc == NULL || cscope_currentclass == NULL || cscope_is_member_func == 0 ||
            (node = CClass_CreateThisSelfExpr()) == NULL) {
            CError_ReportError(ERR_ILLEGAL_USE_NON_STATIC_MEMBER);
            return NULL;
        }
        node = makemonadicnode(node, EINDIRECT);
        node->rtype = TYPE(cscope_currentclass);
    }
    CError_ASSERT(ASSERT_LINE(1662, 1786), scope != NULL);
    CError_ASSERT(ASSERT_LINE(1663, 1787), node->rtype->type == TYPECLASS);
    rtype = TYPE_CLASS(node->rtype);
    classList = CScope_GetClassAccessPath(scope, rtype);
    if (classList == NULL || classList->type != TYPE(rtype)) {
        CError_ReportError(ERR_ILLEGAL_USE_NON_STATIC_MEMBER);
        return NULL;
    }
    if (checkAccess > 0)
        CHECK_BASE_ACCESS(classList, object, access);
    if (TYPE_CLASS(classList->type)->sominfo == NULL) {
        if (baseList != NULL)
            classList = CClass_AppendPath(classList, baseList);
        if (node->type != EINDIRECT)
#if VERSION >= VERSION_GC_1_3
            node = CExpr_LValue(node, 0, 0);
#else
            node = CExpr_LValue(node, 0, 1);
#endif
        if (node->type == EINDIRECT) {
            node->data.monadic->flags = node->flags;
            node = node->data.monadic;
            switch (node->type) {
                case EPOSTINC:
                case EPOSTDEC:
                case EPREINC:
                case EPREDEC:
                    node = makemonadicnode(node, ETYPCON);
                    break;
            }
            node = makemonadicnode(CExpr_ClassPointerCast(classList, node, 0), EINDIRECT);
            node->rtype = TYPE(rtype);
        }
    }
    return node;
}

SInt32 match_overloaded_function_pointer(NameSpaceObjectList *list, void *templateArguments, Type *type,
                                         UInt8 reportErrors)
{
    ENode *result;
    Object *match;
    Object *object;
    TemplFuncInstance *specialization;
    ENode *node;
    Boolean ambiguous;
    Boolean haveNonTemplateMatch;

    if (type->type != TYPEPOINTER || (type = TPTR_TARGET(type))->type != TYPEFUNC)
        return 0;
    match = NULL;
    haveNonTemplateMatch = 0;
    ambiguous = 0;
    while (list != NULL) {
        if ((object = OBJECT(list->object))->otype == OT_OBJECT) {
            if (object->type->type == TYPEFUNC && (TYPE_FUNC(object->type)->flags & FUNC_IS_TEMPL)) {
                if (!haveNonTemplateMatch) {
                    if (CTemplateTools_MatchTypeAndCheckBoundSlots(object, type, templateArguments)) {
                        specialization =
                            instantiate_accessible_template_for_type(object, type, templateArguments, NULL, 0);
                        if (specialization == NULL)

                            CError_FATAL(ASSERT_LINE(1736, 1861));
                        if (iscpp_typeequal(specialization->object->type, type)) {
                            if (match != NULL && match != specialization->object)
                                ambiguous = 1;
                            else
                                match = specialization->object;
                        }
                    }
                }
            } else {
                if (iscpp_typeequal(object->type, type)) {
                    if (match != NULL && haveNonTemplateMatch) {
                        Object *candidate;
                        Object *previousMatch;
                        candidate = object;
                        if (object->datatype == DALIAS)
                            candidate = object->u.alias.object;
                        previousMatch = match;
                        if (match->datatype == DALIAS)
                            previousMatch = match->u.alias.object;
                        if (candidate != previousMatch)
                            ambiguous = 1;
                    } else {
                        ambiguous = 0;
                        match = object;
                    }
                    haveNonTemplateMatch = 1;
                }
            }
        }
        list = list->next;
    }
    if (match != NULL) {
        if (reportErrors) {
            if (ambiguous)
                CError_ReportError(ERR_AMBIGUOUS_ACCESS_OVERLOADED_FUNCTION);
            node = CExpr_MakeObjRefNode(match, 1);
            converted_expr = result = node;
            node->rtype = CDecl_NewPointerType(match->type);
            node->flags = object->qual & Q_CV;
            match->flags |= 1;
            if (match->datatype == DINLINEFUNC)
                CError_ReportError(ERR_ILLEGAL_USE_INLINE_FUNCTION);
        }
        return 1;
    }
    return 0;
}

ENode *CExpr_ConvertToBool(ENode *node, Boolean flag)
{
    if (node->rtype->type == TYPEMEMBERPOINTER)
        node = CONVERT_SCALAR_OPERAND(node);
    switch ((SInt8)node->rtype->type) {
        case TYPEINT:
        case TYPEFLOAT:
        case TYPEENUM:
        case TYPEPOINTER:
            if (node->rtype->type == TYPEENUM)
                node = forceintegral(node);
            switch (node->type) {
                case EINTCONST:
                    CInt64_SetLong(&node->data.intval, !CInt64_IsZero(&node->data.intval));
                    break;
                case EFLOATCONST:
                    CInt64_SetLong(&node->data.intval, !CMach_FloatIsZero(node->data.floatval.data.value));
                    node->type = EINTCONST;
                    break;
                default:
                    node = makemonadicnode(node, ELOGNOT);
                    node->rtype = (Type *)&stbool;
                    node = makemonadicnode(node, ELOGNOT);
                    break;
            }
            break;
        default:
            CError_ReportError(flag ? ERR_ILLEGAL_EXPLICIT_CONVERSION_FROM : ERR_ILLEGAL_IMPLICIT_CONVERSION_FROM,
                               node->rtype, node->flags & ENODE_FLAG_QUALS, &stbool, 0);
            node = nullnode();
            break;
    }
    node->rtype = (Type *)&stbool;
    return node;
}

SInt32 check_standard_conversion(ENode *node, Type *ty, Boolean convert, Boolean checkAccess)
{
    SInt32 result;
    TypePointer *sourceType;
    TypePointer *targetType;
    SInt16 conversion;
    BClassList *base;
    NameSpaceObjectList candidates;
    SInt16 pointerCost;
    Boolean pointerAmbiguous;
    SInt16 classCost;
    Boolean classAmbiguous;

    if (copts.cplusplus != 0) {
        data_0058852b = 0;
        conversion = is_typeequal(node->rtype, ty);
        if (conversion != 0) {
            converted_expr = node;
            if (conversion == -1) {
                conversion_score = 1;
                return 3;
            }
            return 1;
        }
        if (convert != 0 && data_0058852b != 0) {
            CError_ReportError(ERR_ILLEGAL_IMPLICIT_CONVERSION_FROM, node->rtype, node->flags & 3, ty, 0);
            return 0;
        }
    } else {
        conversion = is_typesame(node->rtype, ty);
        if (conversion != 0) {
            converted_expr = node;
            return 1;
        }
    }

    if (ty == (Type *)&stbool) {
        switch ((SInt8)node->rtype->type) {
            case TYPEMEMBERPOINTER:
            case TYPEPOINTER:
                conversion_score = 0;
            case TYPEINT:
            case TYPEFLOAT:
            case TYPEENUM:
                if (convert != 0)
                    converted_expr = CExpr_ConvertToBool(node, 0);
                return 3;
        }
        return 0;
    }

    if (node->rtype->type == TYPEENUM && (ty->type == TYPEINT || ty->type == TYPEFLOAT)) {
        result = 3;
        if (ty->type == TYPEINT) {
            if (TYPE_ENUM(node->rtype)->enumtype == ty) {
                result = 2;
            } else if (TYPE_INTEGRAL(TYPE_ENUM(node->rtype)->enumtype)->integral < IT_INT) {
                switch (TYPE_INTEGRAL(ty)->integral) {
                    case IT_INT:
                        if (node->rtype->size < stsignedint.size ||
                            TYPE_ENUM(node->rtype)->enumtype == (Type *)&stsignedshort)
                            result = 2;
                        break;
                    case IT_UINT:
                        if (node->rtype->size >= stsignedint.size &&
                            TYPE_ENUM(node->rtype)->enumtype != (Type *)&stsignedshort)
                            result = 2;
                        break;
                }
            }
        }
        if (convert != 0) {
            node->rtype = TYPE_ENUM(node->rtype)->enumtype;
            converted_expr = promote(node, ty);
        }
        return result;
    }

    if (node->rtype->type == TYPEINT && (ty->type == TYPEINT || ty->type == TYPEFLOAT)) {
        result = 3;
        if (TYPE_INTEGRAL(node->rtype)->integral <= 7) {
            if (ty == (Type *)&stsignedint || ty == (Type *)&stunsignedint) {
                switch (TYPE_INTEGRAL(ty)->integral) {
                    case IT_INT:
                        if (node->rtype->size < stsignedint.size || ty != (Type *)&stunsignedshort)
                            result = 2;
                        break;
                    case IT_UINT:
                        if (node->rtype->size == stsignedint.size && ty == (Type *)&stunsignedshort)
                            result = 2;
                        break;
                }
            }
        }
        if (convert != 0 && ty != node->rtype)
            converted_expr = promote(node, ty);
        else
            converted_expr = node;
        return result;
    }

    if (node->rtype->type == TYPEFLOAT && (ty->type == TYPEINT || ty->type == TYPEFLOAT)) {
        if (ty == (Type *)&stdouble && (node->rtype == (Type *)&stfloat || &node->rtype->type == &stshortdouble.type))
            result = 2;
        else
            result = 3;
        if (convert != 0 && (ty->type != TYPEFLOAT || ty->size != node->rtype->size))
            converted_expr = promote(node, ty);
        else
            converted_expr = node;
        return result;
    }

    if (ty->type == TYPEPOINTER) {
        ENodeType nodeType = node->type;
        if (nodeType == EINTCONST) {
            Boolean isZero = (node->data.intval.hi == 0 && node->data.intval.lo == 0);
            if (isZero && (node->rtype->type == TYPEINT || (copts.cplusplus == 0 && node->rtype->type == TYPEENUM))) {
                if (convert != 0)
                    node->rtype = (Type *)&stunsignedlong;
                converted_expr = node;
                return 3;
            }
        }
        if (nodeType == EOBJLIST)
            return match_overloaded_function_pointer(node->data.objlist.list, node->data.objlist.templargs, ty,
                                                     convert);
        if (node->rtype->type == TYPEPOINTER) {
            if (nodeType == EOBJREF) {
                if (node->data.objref->type->type == TYPEFUNC &&
                    (TYPE_FUNC(node->data.objref->type)->flags & FUNC_IS_TEMPL) != 0) {
                    candidates.next = NULL;
                    candidates.object = (ObjBase *)node->data.objref;
                    return match_overloaded_function_pointer(&candidates, NULL, ty, convert);
                }
            }
            if (copts.objective_c != 0 && CObjC_IsIdCompatiblePointerPair(node->rtype, ty) != 0) {
                conversion_score = 1;
                return 3;
            }
            sourceType = TYPE_POINTER(node->rtype);
            targetType = TYPE_POINTER(ty);
            if (sourceType->target->type == TYPECLASS && targetType->target->type == TYPECLASS) {
                BClassList *base = CClass_GetBasePath(TYPE_CLASS(sourceType->target), TYPE_CLASS(targetType->target),
                                                      &pointerCost, &pointerAmbiguous);
                if (base != NULL) {
                    conversion_score = 1000 - pointerCost;
                    if (convert != 0) {
                        if (pointerAmbiguous != 0)
                            CError_ReportError(ERR_AMBIGUOUS_ACCESS_CLASS_STRUCT_UNION_MEMBER);
                        if (checkAccess != 0)
                            CHECK_BASE_ACCESS(base, NULL, 0);
                        converted_expr = CExpr_ClassPointerCast(base, node, 1);
                    }
                    return 3;
                }
                if (convert != 0) {
                    if (pointerAmbiguous != 0)
                        CError_ReportError(ERR_AMBIGUOUS_ACCESS_CLASS_STRUCT_UNION_MEMBER);
                    else
                        CError_ReportError(ERR_CANNOT_CONVERT, node->rtype, node->flags & 3, ty, 0);
                }
                return 0;
            }
        }
    }

    if (ty->type == TYPEMEMBERPOINTER && node->rtype->type != TYPECLASS)
        return check_member_pointer_conversion(ty, node, convert);

    if (node->rtype->type == TYPECLASS && ty->type == TYPECLASS) {
        BClassList *base = CClass_GetBasePath(TYPE_CLASS(node->rtype), TYPE_CLASS(ty), &classCost, &classAmbiguous);
        if (base != NULL) {
            conversion_score = 1000 - classCost;
            if (convert != 0) {
                if (classAmbiguous != 0)
                    CError_ReportError(ERR_AMBIGUOUS_ACCESS_CLASS_STRUCT_UNION_MEMBER);
                CHECK_BASE_ACCESS(base, NULL, 0);
                converted_expr = getnodeaddress(node, 0);
                converted_expr = CExpr_ClassPointerCast(base, converted_expr, 0);
                converted_expr = makemonadicnode(converted_expr, EINDIRECT);
                converted_expr->rtype = ty;
            }
            return 3;
        }
    }

    if (ty->type == TYPEENUM) {
        switch ((SInt8)node->rtype->type) {
            case TYPEINT:
            case TYPEFLOAT:
            case TYPEENUM:
                if (copts.cplusplus == 0) {
                    if (convert != 0) {
                        if (copts.extended_errorcheck != 0)
                            CError_Warning(ERR_ILLEGAL_IMPLICIT_ENUM_CONVERSION_FROM, node->rtype, node->flags & 3, ty,
                                           0);
                        converted_expr = do_typecast(node, ty, 0);
                        converted_expr->flags = node->flags;
                    }
                    return 2;
                }
                if (convert != 0)
                    CError_ReportError(ERR_ILLEGAL_IMPLICIT_ENUM_CONVERSION_FROM, node->rtype, node->flags & 3, ty, 0);
                break;
        }
    }

    return CodeGen_CheckAltivecStypeMatch(node, ty, convert, checkAccess);
}

void build_convertible_bases_tree(ConIterator *self)
{
    ClassList *base;
    ConIteratorList *item;
    ConIterator *node;

    for (base = self->tclass->bases, item = NULL, node = NULL; base != NULL; base = base->next) {
        if (base->base->flags & CLASS_IS_CONVERTIBLE) {
            node = (ConIterator *)galloc(sizeof(ConIterator));
            memclrw(node, sizeof(ConIterator));
            node->parent = self;
            node->tclass = base->base;
            build_convertible_bases_tree(node);
            item = (ConIteratorList *)galloc(sizeof(ConIteratorList));
            memclrw(item, sizeof(ConIteratorList));
            item->iter = node;
            item->next = self->children;
            self->children = item;
        }
    }
}

Object *CExpr_ConversionIteratorNext(ConversionIterator *ctx)
{
    ConIterator *current;
    Type *foundType;
    Boolean matched;
    Type *candidateType;
    ConIterator *item;
    Type *returnType;
    Type *candidateReturnType;
    Object *candidate;
    Object *found;

    if (ctx->coniter == NULL)
        return NULL;
    current = ctx->coniter;

    for (;;) {
        if ((found = CScope_NextObjectIteratorObject(&ctx->objiter)) != NULL) {
            if (found->type->type == TYPEFUNC && (TYPE_FUNC(found->type)->flags & FUNC_CONVERSION)) {
                CScopeObjectIterator local;
                foundType = found->type;

                for (item = current->parent; item != NULL; item = item->parent) {
                    CScope_InitObjectIterator(&local, item->tclass->nspace);
                    for (;;) {
                        candidate = CScope_NextObjectIteratorObject(&local);
                        if (candidate == NULL)
                            break;
                        if ((candidateType = candidate->type)->type != TYPEFUNC ||
                            !(TYPE_FUNC(candidate->type)->flags & FUNC_CONVERSION))
                            continue;
                        candidateReturnType = TYPE_FUNC(candidateType)->functype;
                        returnType = TYPE_FUNC(foundType)->functype;
                        if (returnType->type == TYPEPOINTER && (TYPE_POINTER(returnType)->qual & Q_REFERENCE))
                            returnType = TYPE_POINTER(returnType)->target;
                        if (candidateReturnType->type == TYPEPOINTER &&
                            (TYPE_POINTER(candidateReturnType)->qual & Q_REFERENCE))
                            candidateReturnType = TYPE_POINTER(candidateReturnType)->target;
                        if (is_typeequal(candidateReturnType, returnType) != 0 &&
                            (TYPE_FUNC(foundType)->args->qual & Q_CONST) ==
                                (TYPE_FUNC(candidateType)->args->qual & Q_CONST) &&
                            (TYPE_FUNC(foundType)->qual & Q_CONST) == (TYPE_FUNC(candidateType)->qual & Q_CONST)) {
                            matched = 1;
                            goto searchDone;
                        }
                    }
                }
                matched = 0;
            searchDone:
                if (matched)
                    continue;
                return found;
            }
        } else {
            for (;;) {
                if (current->children != NULL) {
                    ctx->coniter = current->children->iter;
                    current->children = current->children->next;
                    current = ctx->coniter;
                    CScope_InitObjectIterator(&ctx->objiter, current->tclass->nspace);
                    break;
                }
                current = current->parent;
                if (current == NULL)
                    return NULL;
            }
        }
    }
}

SInt16 user_assign_check(ENode *operand, Type *targetType, UInt32 targetQual, Boolean diagnose, Boolean allowExplicit,
                         Boolean conversionMode)
{
    TypeMemberFunc *ft;
    Object *candidate;
    SInt16 bestQualCount;
    Object *bestObject;
    Boolean ambiguous;
    Object *constructor;
    ENode *constructorArg;
    Boolean hasConversion;
    Boolean hasConstructor;
    ConversionIterator lookup;
    ComparisonValues best;
    ComparisonValues constructorBest;
    ComparisonValues rank;
    BClassList target;
    SInt32 score;
    UInt32 operandFlags;
    UInt32 argumentQual;
    Object *object;
    SInt16 qualCount;
    FuncArg *firstArg;
    FuncArg *argument;
    Type *argumentType;
    ENodeList *args;
    ENode *node;
    NameSpaceObjectList *constructors;
    ENode *expr;
    ENode *call;

#if VERSION >= VERSION_GC_1_3
    CError_ASSERT(2378, copts.old_argmatch != 0);
#endif
    memclrw(&best, sizeof(best));
    hasConversion = 0;
    ambiguous = 0;
    hasConstructor = 0;

    if (targetType->size == 0)
        CDecl_CompleteType(targetType);
    if (operand->rtype->size == 0)
        CDecl_CompleteType(operand->rtype);

    if (operand->rtype->type == TYPECLASS) {
        bestQualCount = 0;
        InitLookup(&lookup, TYPE_CLASS(operand->rtype));
        while ((candidate = CExpr_ConversionIteratorNext(&lookup)) != NULL) {
            ft = TYPE_METHOD(candidate->type);
            call = lalloc(sizeof(*call));
            memclrw(call, sizeof(*call));
            call->type = ETEMP;
            expr = call;
            call->rtype = ft->functype;
            if (call->rtype->type == TYPEPOINTER && (TYPE_POINTER(call->rtype)->qual & Q_REFERENCE)) {
                call->rtype = TYPE_POINTER(call->rtype)->target;
                if (!CParser_IsConst(call->rtype, ft->qual)) {
                    expr = makemonadicnode(expr, EINDIRECT);
                    expr->data.monadic->rtype = TYPE(&void_ptr);
                    expr = makemonadicnode(expr, EINDIRECT);
                    expr->data.monadic->rtype = TYPE(&void_ptr);
                }
            }
            score = check_standard_conversion(expr, targetType, 0, conversionMode);
            if ((SInt16)score != 0) {
                init_comparison_values(score, &rank, ft->functype, ft->qual, targetType, targetQual, 1);
                if ((argument = ft->args) == NULL || argument->type->type != TYPEPOINTER)
                    CError_FATAL(ASSERT_LINE(2344, 2419));
                operandFlags = operand->flags;
                argumentQual = ft->args->qual;
                if ((argumentQual & Q_CONST) || !(operandFlags & Q_CONST)) {
                    if ((argumentQual & Q_VOLATILE) || !(operandFlags & Q_VOLATILE)) {
                        qualCount = 0;
                        if ((argumentQual & Q_CONST) == (operandFlags & Q_CONST))
                            qualCount++;
                        if ((argumentQual & Q_VOLATILE) == (operandFlags & Q_VOLATILE))
                            qualCount++;
                        switch (compare_short_arrays_lexicographically(&rank.kind1, &best.kind1, 1)) {
                            case -1:
                                continue;
                            case 0:
                                if (bestObject == candidate || qualCount < bestQualCount)
                                    continue;
                                if (qualCount == bestQualCount) {
                                    ambiguous = 1;
                                    continue;
                                }
                        }
                        bestObject = candidate;
                        best = rank;
                        hasConversion = 1;
                        ambiguous = 0;
                        bestQualCount = qualCount;
                    }
                }
            }
        }
    }

    if (targetType->type == TYPECLASS) {
        constructors = CClass_Constructor(TYPE_CLASS(targetType));
        if (constructors != NULL) {
            memclrw(&constructorBest, sizeof(constructorBest));
            for (; constructors != NULL; constructors = constructors->next) {
                if ((object = OBJECT(constructors->object))->otype != OT_OBJECT || object->type->type != TYPEFUNC)
                    continue;
                if (!allowExplicit && (object->qual & Q_EXPLICIT))
                    continue;
                ft = TYPE_METHOD(object->type);
                if (!(firstArg = ft->args) || !(argument = firstArg->next))
                    continue;
                if ((TYPE_CLASS(targetType)->flags & CLASS_HAS_VBASES) && !(argument = argument->next))
                    continue;
                if (argument == &elipsis)
                    continue;
                if (argument->next != NULL && argument->next->dexpr == NULL && argument->next != &elipsis)
                    continue;
                argumentType = argument->type;
                if (argumentType->type == TYPEPOINTER && (TYPE_POINTER(argumentType)->qual & Q_REFERENCE)) {
                    argumentType = TYPE_POINTER(argumentType)->target;
                    if (!CParser_IsConst(argumentType, argument->qual) && !CExpr_IsLValue(operand))
                        continue;
                }
                score = check_standard_conversion(operand, argumentType, 0, conversionMode);
                if ((SInt16)score != 0) {
                    init_comparison_values(score, &rank, ft->functype, ft->qual, targetType, targetQual, 0);
                    switch (compare_short_arrays_lexicographically(&rank.kind1, &constructorBest.kind1, 1)) {
                        case -1:
                        case 0:
                            break;
                        default:
                            constructorArg = operand;
                            constructorBest = rank;
                            hasConstructor = 1;
                            constructor = object;
                    }
                }
            }
            if (hasConstructor) {
                if (hasConversion) {
                    switch (compare_short_arrays_lexicographically(&best.kind1, &constructorBest.kind1, 1)) {
                        case -1:
                            best = constructorBest;
                            hasConversion = 0;
                            break;
                        case 0:
                            ambiguous = 1;
                            break;
                    }
                } else {
                    best = constructorBest;
                }
            }
        }
    }

    if (ambiguous && diagnose)
        CError_ReportError(ERR_AMBIGUOUS_ACCESS_OVERLOADED_FUNCTION);

    if (hasConversion || hasConstructor) {
        if (diagnose) {
            if (hasConversion) {
                ft = TYPE_METHOD(bestObject->type);
                if (!(ft->flags & FUNC_METHOD))
                    CError_FATAL(2462);
                node = create_objectrefnode(bestObject);
                bestObject->flags |= OBJECT_USED;
                args = lalloc(sizeof(*args));
                args->next = NULL;
                operand = getnodeaddress(operand, 0);
                args->node =
                    oldassignmentpromotion(operand, CDecl_NewPointerType(TYPE(ft->theclass)), operand->flags, 0);
                call = lalloc(sizeof(*call));
                call->type = EFUNCCALL;
                call->cost = 4;
                call->rtype = ft->functype;
                call->flags = ft->qual & Q_CV;
                call->data.funccall.funcref = node;
                call->data.funccall.args = args;
                call->data.funccall.functype = TYPE_FUNC(bestObject->type);
                converted_expr = checkreference(CExpr_AdjustFunctionCall(call));
                if (converted_expr->rtype != targetType)
                    converted_expr = oldassignmentpromotion(converted_expr, targetType, targetQual, 1);
                if (!((ft->functype->type == TYPEPOINTER) && (TYPE_POINTER(ft->functype)->qual & Q_REFERENCE)))
                    data_0058850e = 1;
            } else {
                args = lalloc(sizeof(*args));
                args->next = NULL;
                args->node = constructorArg;
                if (TYPE_CLASS(targetType)->flags & CLASS_HAS_VBASES) {
                    args->next = lalloc(sizeof(*args->next));
                    args->next->node = constructorArg;
                    args->next->next = NULL;
                    args->node = intconstnode(TYPE(&stsignedshort), 1);
                }
                target.next = NULL;
                target.type = targetType;
                converted_expr = makemonadicnode(create_temp_node(targetType), EINDIRECT);
                converted_expr->rtype = targetType;
                converted_expr =
                    CExpr_GenericFuncCall(&target, converted_expr, 0, constructor, NULL, NULL, args, 0, 0, 1);
                if (converted_expr->type == EFUNCCALL || converted_expr->type == EFUNCCALLP) {
                    converted_expr->rtype = CDecl_NewPointerType(targetType);
                    converted_expr = makemonadicnode(converted_expr, EINDIRECT);
                    converted_expr->rtype = targetType;
                }
                data_0058850e = 1;
            }
        }
        bestComparison = best;
        return 4;
    }

    if (diagnose)
        CError_ReportError(ERR_CANNOT_CONVERT, operand->rtype, operand->flags & Q_CV, targetType, targetQual);
    return 0;
}

static void InitLookup(ConversionIterator *lu, TypeClass *tclass)
{
    memclrw(lu, sizeof(ConversionIterator));
    if (tclass->flags & CLASS_IS_CONVERTIBLE) {
        lu->coniter = &lu->myconiter;
        lu->myconiter.tclass = tclass;
        build_convertible_bases_tree(&lu->myconiter);
        CScope_InitObjectIterator(&lu->objiter, tclass->nspace);
    }
}

ENode *CExpr2_ConvertScalarOperand(ENode *result, Boolean integerOnly, Boolean preferBool)
{
    UInt8 type;
    result = CExpr_GeneratePointerAndRewriteConst(result);
    switch ((SInt8)(type = result->rtype->type)) {
        case TYPEENUM:
            result = enumOperand(result, type);
            break;
        case TYPECLASS: {
            ConversionIterator state;
            TypeClass *classType;
            Boolean found;
            Boolean ambiguous;
            Object *conversion;
            TypeFunc *functionType;
            Type *selectedType;

            CDecl_CompleteType(result->rtype);
            found = ambiguous = 0;
            classType = TYPE_CLASS(result->rtype);
            memclrw(&state, sizeof(state));
            if (classType->flags & CLASS_IS_CONVERTIBLE) {
                ConIterator *list = &state.myconiter;
                state.myconiter.tclass = classType;
                state.coniter = list;
                build_convertible_bases_tree(list);
                CScope_InitObjectIterator(&state.objiter, classType->nspace);
            }
            while ((conversion = CExpr_ConversionIteratorNext(&state)) != NULL) {
                functionType = TYPE_FUNC(conversion->type);
                if (functionType->functype->type == TYPEINT ||
                    (integerOnly == 0 &&
                     (functionType->functype->type == TYPEFLOAT || functionType->functype->type == TYPEPOINTER))) {
                    if (preferBool != 0 && functionType->functype == (Type *)&stbool) {
                        found = 1;
                        ambiguous = 0;
                        selectedType = functionType->functype;
                        break;
                    }
                    if (found)
                        ambiguous = 1;
                    selectedType = functionType->functype;
                    found = 1;
                }
            }
            if (ambiguous)
                CError_ReportError(ERR_AMBIGUOUS_ACCESS_OVERLOADED_FUNCTION);
            if (found) {
                if (user_assign_check(result, selectedType, 0, 1, 0, 1) != 0)
                    result = converted_expr;
            }
            break;
        }
        case TYPEMEMBERPOINTER:
            if (integerOnly == 0) {
                ENode *zero = nullnode();
                result = memberpointercompare(ENOTEQU, result, zero);
            }
            break;
    }
    return result;
}

void CExpr_CheckArithmConversion(ENode *node, Type *type)
{
    CInt64 convertedValue, restoredValue;

    if (node->rtype == type)
        return;
    if (node->rtype == (Type *)&stbool)
        return;
    if (node->rtype->type == TYPEINT) {
        if (type->type == TYPEFLOAT)
            return;
        CError_ASSERT(ASSERT_LINE(2616, 2772), type->type == TYPEINT);
        if (type->size > node->rtype->size)
            return;
        if (type->size == node->rtype->size) {
            if (is_unsigned(type) == is_unsigned(node->rtype))
                return;
        }
        switch (node->type) {
            case EINTCONST: {
                Boolean isNegative;
                isNegative = (node->data.intval.hi & 0x80000000) != 0;
                if (isNegative && !is_unsigned(node->rtype) && is_unsigned(type))
                    break;
                convertedValue = CExpr_IntConstConvert(type, node->rtype, node->data.intval);
                restoredValue = CExpr_IntConstConvert(node->rtype, type, convertedValue);
                if (CInt64_Equal(restoredValue, node->data.intval))
                    return;
                break;
            }
            case ELOGNOT:
            case ELESS:
            case EGREATER:
            case ELESSEQU:
            case EGREATEREQU:
            case EEQU:
            case ENOTEQU:
            case ELAND:
            case ELOR:
                return;
            default:
                break;
        }
    } else if (type->type == TYPEFLOAT && type->size >= node->rtype->size) {
        return;
    }
    CError_Warning(ERR_IMPLICIT_ARITHMETIC_CONVERSION_FROM, node->rtype, 0, type, 0);
}

ENode *get_address_of_temp_copy(ENode *expr, char materialize)
{
    Object *object;
    ENode *address, *result, *indirect, *assignment;
    Type *type;
    unsigned char buffer[64];

    if (materialize != 0) {
        if (expr->type == EINTCONST || expr->type == EFLOATCONST) {
            object = CParser_NewCompilerDefDataObject();
            object->type = expr->rtype;
            object->name = CParser_GetUniqueName();
            object->sclass = TK_STATIC;
            if (expr->type == EINTCONST) {
                switch ((signed char)(type = expr->rtype)->type) {
                    case TYPEENUM:
                        type = TYPE_ENUM(type)->enumtype;
                        break;
                    case TYPEPOINTER:
                        type = (Type *)&stunsignedlong;
                        break;
                    default:
                        CError_FATAL(ASSERT_LINE(2695, 2857));
                    case TYPEINT:
                        break;
                }
                CMach_InitIntMem(type, expr->data.intval, buffer);
            } else {
                CMach_InitFloatMem(expr->rtype, expr->data.floatval, buffer);
            }
            CInit_DeclareData(object, buffer, NULL, object->type->size);
            result = create_objectrefnode(object);
            return result;
        }
        if (!data_0058757c)
            address = CExpr_NewETEMPNode(expr->rtype, 1);
        else
            address = data_0058757c(expr->rtype, 0);
        indirect = lalloc(sizeof(ENode));
        indirect->type = EINDIRECT;
        indirect->cost = address->cost;
        if (indirect->cost == 0)
            indirect->cost = 1;
        indirect->flags = address->flags & 3, indirect->rtype = address->rtype;
        indirect->data.monadic = address;
        indirect->rtype = TYPE_POINTER(indirect->rtype)->target;
        assignment = lalloc(sizeof(ENode));
        assignment->type = EASS;
        assignment->rtype = indirect->rtype;
        assignment->data.diadic.left = indirect;
        assignment->data.diadic.right = expr;
        if (indirect->cost != expr->cost) {
            assignment->cost = expr->cost;
            if (indirect->cost > assignment->cost)
                assignment->cost = indirect->cost;
        } else {
            assignment->cost = expr->cost + 1;
            if (assignment->cost > 200)
                assignment->cost = 200;
        }
        assignment->flags = (indirect->flags | expr->flags) & 3;
        return makecommaexpression(assignment, indirect->data.monadic);
    }
    result = lalloc(sizeof(ENode));
    memclrw(result, sizeof(ENode));
    result->type = EINTCONST;
    result->rtype = (Type *)&stsignedlong;
    result->data.intval.lo = -1;
    result->data.intval.hi = -1;
    result->rtype = CDecl_NewPointerType(expr->rtype);
    return result;
}

SInt16 assign_check(ENode *operand, Type *targetType, SInt32 targetQual, Boolean convert, Boolean isExplicit,
                    Boolean checkAccess)
{
    Type *conversionType;
    SInt16 result;
    Boolean isReference;
    Boolean isArray;

    conversion_score = 1000;
    isReference = FALSE;
    isArray = FALSE;
    data_0058850e = 0;
    conversionType = targetType;
    if (targetType->type == TYPEPOINTER && (TYPE_POINTER(targetType)->qual & Q_REFERENCE) != 0 &&
        TPTR_TARGET(targetType)->type != TYPEFUNC) {
        conversionType = TPTR_TARGET(targetType);
        isReference = TRUE;
    }
    converted_expr = operand;
    if (conversionType->type == TYPEARRAY) {
        isArray = TRUE;
        conversionType = CDecl_NewPointerType(TPTR_TARGET(conversionType));
    }
    if (conversionType->size == 0) {
        CDecl_CompleteType(conversionType);
        if (conversionType->size == 0 && !isReference) {
            if (convert) {
                if (conversionType->type == TYPECLASS)
                    CError_ReportError(ERR_ILLEGAL_USE_INCOMPLETE_STRUCT_UNION_CLASS, conversionType, 0);
                else
                    CError_ReportError(ERR_CANNOT_CONVERT, operand->rtype, operand->flags & Q_CV, conversionType,
                                       targetQual);
            }
            return 0;
        }
    }
    if (copts.warn_implicitconv && convert && !isExplicit) {
        if (conversionType->type == TYPEINT || conversionType->type == TYPEFLOAT) {
            if (operand->rtype->type == TYPEINT || operand->rtype->type == TYPEFLOAT)
                CExpr_CheckArithmConversion(operand, conversionType);
        }
    }
    result = check_standard_conversion(operand, conversionType, convert, checkAccess);
    if (result == 0) {
        if (operand->rtype->type == TYPECLASS || conversionType->type == TYPECLASS) {
            result = user_assign_check(operand, conversionType, targetQual, convert, isExplicit, checkAccess);
        } else if (convert) {
            CError_ReportError(ERR_CANNOT_CONVERT, operand->rtype, operand->flags & Q_CV, conversionType, targetQual);
        }
    }
    if (isReference && result != 0) {
        if (convert) {
            if (converted_expr->type != EINDIRECT) {
                if (!isArray) {
                    converted_expr = CExpr_LValue(converted_expr, 0, 0);
                    if (converted_expr->type != EINDIRECT) {
                        converted_expr = get_address_of_temp_copy(converted_expr, 1);
                        data_0058850e = 1;
                    } else {
                        converted_expr = getnodeaddress(converted_expr, 0);
                    }
                }
            } else {
                if (!CExpr_IsLValue(converted_expr))
                    data_0058850e = 1;
                if (!isArray)
                    converted_expr = getnodeaddress(converted_expr, 0);
            }
        } else {
            if (!isArray) {
                if (!CExpr_IsLValue(converted_expr)) {
                    if (!CParser_IsConst(TPTR_TARGET(targetType), targetQual))
                        result = 0;
                }
            }
        }
    }
    return result;
}

Boolean CExpr_MatchCompare(Object *obj, ArgMatch *dst, ArgMatch *src)
{
    ObjectList *link;

    switch (compare_short_arrays_lexicographically(&src->score1Count, &dst->score1Count, 0)) {
        case -1:
            return 0;
        case 0:
            if (dst->score4Count > src->score4Count)
                return 0;
            if (dst->score4Count == src->score4Count) {
                switch (compare_short_arrays_lexicographically(&src->score4Value0, &dst->score4Value0, 1)) {
                    case -1:
                        return 0;
                    case 0:
                        if (dst->qualificationPenalty > src->qualificationPenalty)
                            return 0;
                        if (dst->qualificationPenalty == src->qualificationPenalty && dst->object != NULL) {
                            if (dst->object->datatype == obj->datatype) {
                            insert:
                                link = lalloc(sizeof(ObjectList));
                                link->next = dst->list;
                                dst->list = link;
                                link->object = obj;
                                return 0;
                            }
                            if (obj->datatype == DALIAS)
                                return 0;
                            if (dst->object->datatype != DALIAS)
                                goto insert;
                        }
                        break;
                }
            }
            break;
    }
    *dst = *src;
    dst->object = obj;
    return 1;
}

void match_function_arguments(Object *signature, FuncArg *argument, ENodeList *objects, ArgMatch *value)
{
    ArgMatch conversions;
    if (signature->type->type == TYPEFUNC && (TYPE_FUNC(signature->type)->flags & FUNC_IS_TEMPL) == 0) {
        memclrw(&conversions, sizeof(ArgMatch));
        for (;;) {
            if (argument == NULL || argument->type == &stvoid) {
                if (objects == NULL)
                    break;
                return;
            }
            if (argument == &elipsis || argument == &oldstyle)
                break;
            if (objects == NULL) {
                if (argument->dexpr == NULL)
                    return;
                break;
            }
            if (CExpr_MatchAssign(argument->type, argument->qual, objects->node, &conversions) == 0U)
                return;
            objects = objects->next;
            argument = argument->next;
        }
        CExpr_MatchCompare(signature, value, &conversions);
    }
}

Boolean CExpr_GetFuncMatchArgs(Object *obj, ENodeList *arguments, ENode *instance, MemberCallArguments *result)
{
    if (!(TYPE_METHOD(obj->type)->flags & FUNC_METHOD)) {
        result->arguments = arguments;
        result->parameters = TYPE_METHOD(obj->type)->args;
        return 1;
    }
    if (TYPE_METHOD(obj->type)->is_static) {
        result->arguments = arguments;
        result->parameters = TYPE_METHOD(obj->type)->args;
        return 1;
    }
    if (TYPE_METHOD(obj->type)->flags & FUNC_IS_CTOR) {
        result->arguments = arguments;
        result->parameters = TYPE_METHOD(obj->type)->args->next;
        return 1;
    }
    if (instance != NULL) {
        ENode *node = lalloc(sizeof(ENode));
        node->type = EINTCONST;
        node->cost = 0;
        node->flags = instance->flags;
        node->rtype = CDecl_NewPointerType(instance->rtype);
        node->data.intval = cint64_zero;
        result->arguments = lalloc(sizeof(ENodeList));
        result->arguments->next = arguments;
        result->arguments->node = node;
        if (obj->datatype == DALIAS) {
            result->parameters = lalloc(sizeof(FuncArg));
            *result->parameters = *TYPE_METHOD(obj->type)->args;
            result->parameters->type = CDecl_NewPointerType(instance->rtype);
        } else {
            result->parameters = TYPE_METHOD(obj->type)->args;
        }
        return 1;
    }
    return 0;
}

#if VERSION >= VERSION_GC_1_3
static inline ObjectList *CExpr_CopyNameSpaceObjectList(NameSpaceObjectList *list)
{
    ObjectList *first;
    ObjectList *work;

    first = work = lalloc(sizeof(ObjectList));
    for (;;) {
        work->object = OBJECT(list->object);
        if ((list = list->next) == NULL) {
            work->next = NULL;
            break;
        }
        work = work->next = lalloc(sizeof(ObjectList));
    }
    return first;
}
#endif

void CExpr_FuncArgMatch(NameSpaceObjectList *source, void *context, ENodeList *objects, ArgMatch *state, ENode *mode,
                        char exclude)
{
    NameSpaceObjectList *entry;
    ENodeList *objectEntry;
    char hasFlag;
    ObjectList *copyEntry;
    ObjectList *scan;
    Object *object;
    ObjectList *copy;
    MemberCallArguments result;
#if VERSION >= VERSION_GC_1_3
    if (copts.old_argmatch == 0) {
        fn_0054ed30(CExpr_CopyNameSpaceObjectList(source), context, objects, state, mode, exclude);
    } else {
#endif
        entry = source;
        copyEntry = lalloc(sizeof(ObjectList));
        copy = copyEntry;
        for (;;) {
            copyEntry->object = OBJECT(entry->object);
            if ((entry = entry->next) == NULL) {
                copyEntry->next = NULL;
                break;
            }
            copyEntry = copyEntry->next = lalloc(sizeof(ObjectList));
        }
        objectEntry = objects;
        while (objectEntry != NULL) {
            CDecl_CompleteType(objectEntry->node->rtype);
            objectEntry = objectEntry->next;
        }
        scan = copy;
        hasFlag = 0;
        while (scan != NULL) {
            if ((object = scan->object)->otype == OT_OBJECT && object->type->type == TYPEFUNC &&
                (exclude == 0 || (object->qual & Q_EXPLICIT) == 0)) {
                if ((TYPE_FUNC(object->type)->flags & FUNC_IS_TEMPL) == 0) {
                    if (CExpr_GetFuncMatchArgs(object, objects, mode, &result) != 0) {
                        match_function_arguments(object, result.parameters, result.arguments, state);
                    }
                } else {
                    hasFlag = 1;
                }
            }
            scan = scan->next;
        }
        if (hasFlag != 0 &&
            (state->object == NULL || state->score2Count != 0 || state->score3Count != 0 || state->score4Count != 0)) {
            fn_00514380(copy, context, objects, state, mode);
        }
#if VERSION >= VERSION_GC_1_3
    }
#endif
}

ENode *make_funccall_with_dexprs(ENode *funcref, ENodeList *args, TypeFunc *ftype, FuncArg *arglist)
{
    ENode *n;
    ENodeList *node;
    ENodeList *p;
    ENode *t;

    while (arglist != NULL) {
        if (arglist->dexpr != NULL) {
            if (args != NULL) {
                p = args;
                while (p->next != NULL)
                    p = p->next;
                p->next = lalloc(sizeof(ENodeList));
                node = p->next;
            } else {
                args = lalloc(sizeof(ENodeList));
                node = args;
            }
            node->next = NULL;
#if VERSION >= VERSION_GC_1_3
            if (IsTemplDep(arglist->dexpr)) {
                CError_ASSERT(3264, funcref->type == EOBJREF);
                t = CTemplTool_DeduceDefaultArg(funcref->data.objref, fn_00513040(arglist->dexpr, 0));
                t = argumentpromotion(t, arglist->type, arglist->qual, 1);
            } else {
                t = fn_00513040(arglist->dexpr, 0);
            }
#else
            t = fn_00513040(arglist->dexpr, 0);
            if (t->type == ETEMPLDEP) {
                CError_ASSERT(3096, t->data.templdep.subtype == TDE_CAST);
                t = CExpr_DoExplicitConversion(t->data.templdep.u.cast.type, t->data.templdep.u.cast.qual,
                                               t->data.templdep.u.cast.args);
            }
#endif
            node->node = t;
        }
        arglist = arglist->next;
    }

    n = lalloc(sizeof(ENode));
    n->type = EFUNCCALL;
    n->cost = 4;
    n->rtype = ftype->functype;
    n->flags = (UInt16)(ftype->qual & ENODE_FLAG_QUALS);
    n->data.funccall.funcref = funcref;
    n->data.funccall.funcref->rtype = CDecl_NewPointerType(TYPE(ftype));
    n->data.funccall.args = args;
    n->data.funccall.functype = ftype;
    funcref->data.objref->flags |= OBJECT_USED;
    return CExpr_AdjustFunctionCall(n);
}

Boolean has_class_objref(ENode *node)
{
    if (node->type == EOBJREF) {
        Type *type = node->data.objref->type;
        while (type->type == TYPEARRAY)
            type = TPTR_TARGET(type);
        return type->type == TYPECLASS;
    }
    if (node->type == EADD || node->type == ESUB) {
        if (has_class_objref(node->data.diadic.left))
            return 1;
        if (has_class_objref(node->data.diadic.right))
            return 1;
    }
    return 0;
}

unsigned char has_indirect_class_objref(ENode *expr, TypeClass *classType)
{
    unsigned int result;
    ENode *node;
    ENode *operand;
    node = expr;
    result = 0U;
    if (node->type == EINDIRECT) {
        operand = node->data.monadic;
        if (has_class_objref(operand) != 0U) {
            result = 1U;
        }
    }
    return result;
}

ENode *CExpr_VarArgPromotion(ENode *expr, Boolean allowWarning)
{
#if VERSION >= VERSION_GC_1_3
    if (copts.old_argmatch == 0)
        expr = CExpr_GeneratePointerAndRewriteConst(expr);
#endif
    switch ((char)expr->rtype->type) {
        case 0:
        case 6:
            CError_ReportError(ERR_CANNOT_PASS_VOID_FUNCTION_PARAMETER);
            expr = lalloc(sizeof(ENode));
            memclrw(expr, sizeof(ENode));
            expr->type = EINTCONST;
            expr->rtype = (Type *)&stsignedlong;
            break;
        case 1:
        case 3:
            expr = CExpr_IntegralPromotion(expr);
            break;
        case 2:
            if (TYPE_INTEGRAL(expr->rtype)->integral >= IT_DOUBLE)
                break;
            expr = promote(expr, (Type *)&stdouble);
            break;
        case 5:
            expr = classargument(expr);
            break;
    }
    if (CMach_PassResultInHiddenArg(expr->rtype))
        expr = argumentpromotion(expr, expr->rtype, expr->flags, 1);
    if (!allowWarning && copts.warn_largeargs &&
        ((expr->rtype->type == TYPEINT && TYPE_INTEGRAL(expr->rtype)->integral >= IT_LONGLONG) ||
         expr->rtype->type == TYPEFLOAT))
        CError_Warning(ERR_ASSIGNING_NON_INT_NUMERIC_VALUE_UNPROTOTYPED);
    return expr;
}

#if VERSION >= VERSION_GC_1_3
ENode *CExpr_ConvertToIntegral(ENode *expr)
{
    ConversionIterator search;
    Type *found;
    Object *conversion;

    switch ((SInt8)expr->rtype->type) {
        case TYPEINT:
        case TYPEENUM:
            return CExpr_IntegralPromotion(expr);
        case TYPECLASS:
            CDecl_CompleteType(expr->rtype);
            found = NULL;
            CExpr_ConversionIteratorInit(&search, expr->rtype);
            while ((conversion = CExpr_ConversionIteratorNext(&search)) != NULL) {
                if (TYPE_FUNC(conversion->type)->functype->type == TYPEINT ||
                    TYPE_FUNC(conversion->type)->functype->type == TYPEENUM) {
                    if (found != NULL) {
                        CError_ReportError(ERR_AMBIGUOUS_ACCESS_OVERLOADED_FUNCTION);
                        break;
                    }
                    found = TYPE_FUNC(conversion->type)->functype;
                }
            }
            if (found != NULL)
                return CExpr_IntegralPromotion(CExpr_Convert(expr, found, 0, 0, 1));
            break;
    }
    CError_ReportError(376, expr->rtype, expr->flags & ENODE_FLAG_QUALS);
    return nullnode();
}

ENode *CExpr_ConvertToCondition(ENode *expr)
{
    switch ((SInt8)expr->rtype->type) {
        case TYPEINT:
        case TYPEFLOAT:
        case TYPEPOINTER:
            return expr;
        case TYPEENUM:
            expr->rtype = TYPE_ENUM(expr->rtype)->enumtype;
            return expr;
        case TYPEMEMBERPOINTER:
            return memberpointercompare(ENOTEQU, expr, nullnode());
        case TYPECLASS:
            return CExpr_Convert(expr, (Type *)&stbool, 0, 0, 1);
        default:
            CError_ReportError(376, expr->rtype, expr->flags & ENODE_FLAG_QUALS);
            return nullnode();
    }
}
#endif

ENode *CExpr_GenericFuncCall(BClassList *scope, ENode *instance, Boolean qualified, Object *function, void *candidates,
                             void *matchContext, ENodeList *arguments, SInt32 extraArguments, Boolean ambiguousAccess,
                             Boolean checkAccess)
{
    TypeMemberFunc *type;
    UInt8 access;
    BClassList *path;
    ENode *result;
    ArgMatch resolution;
    ObjectList list;
    FuncArg *formal;
    ENodeList *argument;
#if VERSION >= VERSION_GC_1_3
    Boolean hadAlias;
#endif

    memclrw(&resolution, sizeof(resolution));

    if (function == NULL ||
        (function->type->type == TYPEFUNC && (TYPE_FUNC(function->type)->flags & FUNC_IS_TEMPL) != 0)) {
        if (instance == NULL && cscope_currentfunc != NULL && cscope_currentclass != NULL &&
            cscope_is_member_func != 0) {
            instance = CClass_CreateThisSelfExpr();
            if (instance != NULL) {
                instance = makemonadicnode(instance, EINDIRECT);
                instance->rtype = TYPE(cscope_currentclass);
            }
        }
        if (function != NULL) {
            list.next = NULL;
            list.object = function;
            candidates = &list;
        }
        CExpr_FuncArgMatch(candidates, matchContext, arguments, &resolution, instance, extraArguments);
        if (resolution.object == NULL) {
            CError_FunctionCallError(ERR_FUNCTION_CALL_STAR_DOES_NOT_MATCH, candidates, arguments);
            return nullnode();
        }
        if (resolution.list != NULL)
            CError_OverloadedFunctionError(resolution.object, resolution.list);
        function = resolution.object;
    }

    result = create_objectrefnode(function);

    type = TYPE_METHOD(function->type);
    if (type->type != TYPEFUNC) {
        CError_ReportError(ERR_CALL_NON_FUNCTION);
        return nullnode();
    }

    if ((type->flags & FUNC_METHOD) != 0 && type->is_static == 0) {
#if VERSION >= VERSION_GC_1_3
        hadAlias = 0;
#endif
        path = NULL;
        access = function->access;
        while (function->datatype == DALIAS) {
            if (path != NULL)
                path = CClass_AppendPath(path, CClass_GetPathCopy(function->u.alias.member, 0));
            else
                path = CClass_GetPathCopy(function->u.alias.member, 0);
            function = function->u.alias.object;

            result = create_objectrefnode(function);
#if VERSION >= VERSION_GC_1_3
            hadAlias = 1;
#endif
        }
        if (ambiguousAccess != 0)
            CError_ReportError(ERR_AMBIGUOUS_ACCESS_CLASS_STRUCT_UNION_MEMBER);

        if (type->theclass->sominfo != NULL &&
            (((function->qual & Q_INLINE) == 0) || (function->datatype == DVFUNC && qualified == 0))) {
            BClassList *members = CClass_GetPathCopy(scope, 0);
            instance = GET_CLASS_ACCESS_NODE(scope, path, instance, function, access, checkAccess);
            if (instance == NULL)
                return nullnode();
            result = CSOM_MakeMethodReference(members, function, qualified);
        } else {
            if (function->datatype == DVFUNC &&
                (qualified != 0 || (copts.f7a == 0 && CALL_NOT_THROUGH_ALIAS(hadAlias) && instance != NULL &&
                                    has_indirect_class_objref(instance, type->theclass) != 0)))
                result->flags |= ENODE_FLAG_80;

            instance = GET_CLASS_ACCESS_NODE(scope, path, instance, function, access, checkAccess);
            if (instance == NULL)
                return nullnode();
        }

        if ((type->flags & FUNC_PURE) != 0 && cscope_currentfunc != NULL) {
            TypeFunc *enclosingType = TYPE_FUNC(cscope_currentfunc->type);
            if ((enclosingType->flags & (FUNC_IS_CTOR | FUNC_IS_DTOR)) != 0 && cscope_currentclass == type->theclass &&
                instance->type == EINDIRECT && instance->data.monadic->type == EINDIRECT &&
                instance->data.monadic->data.monadic->type == EOBJREF &&
                instance->data.monadic->data.monadic->data.objref->name == this_arg_name &&
                (result->flags & ENODE_FLAG_80) == 0)
                CError_Warning(ERR_ILLEGAL_USE_PURE_FUNCTION);
        }

        {
            ENodeList *thisArgument = lalloc(sizeof(*thisArgument));
            thisArgument->next = arguments;
            thisArgument->node = instance->data.monadic;
            if (thisArgument->node->type == EOBJREF)
                thisArgument->node->data.objref->flags |= OBJECT_FLAGS_2;

            if (((instance->flags & Q_CONST) != 0 && ((type->args->qual & Q_CONST) == 0)) ||
                ((instance->flags & Q_VOLATILE) != 0 && ((type->args->qual & Q_VOLATILE) == 0))) {
                if ((type->flags & (FUNC_IS_CTOR | FUNC_IS_DTOR)) == 0)
                    CError_ReportError(ERR_CANNOT_PASS_CONST_VOLATILE_DATA_OBJECT);
            }

            arguments = thisArgument;
            argument = thisArgument->next;
            formal = type->args->next;
        }
    } else {
        if (checkAccess != 0 && function->access != ACCESSPROTECTED)
            CClass_CheckObjectAccess(scope, function);
        formal = type->args;
        argument = arguments;
        if ((type->flags & FUNC_METHOD) != 0 && type->theclass->sominfo != NULL)
            CError_FATAL(ASSERT_LINE(3415, 3599));
    }

    while (argument != NULL) {
        if (formal != NULL && formal != &elipsis && formal != &oldstyle) {
            argument->node = argumentpromotion(argument->node, formal->type, formal->qual, 1);
            formal = formal->next;
        } else {
            if (formal == NULL) {
                list.next = NULL;
                list.object = function;
                CError_FunctionCallError(ERR_FUNCTION_CALL_STAR_DOES_NOT_MATCH, &list, arguments);
            }
            argument->node = CExpr_VarArgPromotion(argument->node, formal == &elipsis);
        }
        argument = argument->next;
    }

    if (formal != NULL) {
        if (formal != &elipsis && formal != &oldstyle) {
            if (formal->dexpr == NULL) {
                list.next = NULL;
                list.object = function;
                CError_FunctionCallError(ERR_FUNCTION_CALL_STAR_DOES_NOT_MATCH, &list, arguments);
                formal = NULL;
            }
        } else {
            formal = NULL;
        }
    }
    return make_funccall_with_dexprs(result, arguments, TYPE_FUNC(type), formal);
}

ENode *CExpr_GenericPtmfCall(Object *obj, Type *functype, ENodeList *args)
{
    TypeFunc *ftype;
    ENodeList *list;
    FuncArg *arg;
    ENode *node;

    list = args;
    ftype = TYPE_FUNC(functype);
    arg = ftype->args;
    if (args != NULL) {
        do {
            if (arg == NULL) {
                CError_ReportError(ERR_FUNCTION_CALL_DOES_NOT_MATCH_PROTOTYPE);
                node = lalloc(sizeof(*node));
                memclrw(node, sizeof(*node));
                node->type = EINTCONST;
                node->rtype = (Type *)&stsignedlong;
                return node;
            }
            if (arg != &elipsis && arg != &oldstyle) {
                list->node = argumentpromotion(list->node, arg->type, arg->qual, 1);
                arg = arg->next;
            } else {
                list->node = CExpr_VarArgPromotion(list->node, arg == &elipsis);
            }
            list = list->next;
        } while (list != NULL);
    }
    if (arg != NULL) {
        if (arg != &elipsis && arg != &oldstyle) {
            if (arg->dexpr == NULL) {
                CError_ReportError(ERR_FUNCTION_CALL_DOES_NOT_MATCH_PROTOTYPE);
                arg = NULL;
            }
        } else {
            arg = NULL;
        }
    }
    return make_funccall_with_dexprs(create_objectrefnode(obj), args, TYPE_FUNC(functype), arg);
}

ENode *convert_memberfunc_to_setconst_or_objref(ENode *expr)
{
    ENode *result;
    ENode *node;
    Object *object;
    CInt64 *value;
    if (expr->data.emember->list->next || expr->data.emember->templargs) {
        node = lalloc(sizeof(ENode));
        memclrw(node, sizeof(ENode));
        node->type = EOBJLIST;
        node->rtype = OBJECT(expr->data.emember->list->object)->type;
        node->data.objlist.list = expr->data.emember->list;
        node->data.objlist.templargs = expr->data.emember->templargs;
        return node;
    }
    if (expr->data.emember->list->object->otype != OT_OBJECT)
        return NULL;
    object = OBJECT(expr->data.emember->list->object);
    if (object->sclass == TK_TYPEDEF) {
        CError_ReportError(ERR_EXPRESSION_SYNTAX_ERROR);
        result = lalloc(sizeof(ENode));
        memclrw(result, sizeof(ENode));
        result->type = EINTCONST;
        result->rtype = (Type *)&void_ptr;
        value = &result->data.intval;
        value->lo = 0;
        value->hi = 0;
    } else {
        result = lalloc(sizeof(ENode));
        memclrw(result, sizeof(ENode));
        result->type = EOBJREF;
        result->data.objref = object;
        result->rtype = CDecl_NewPointerType(object->type);
        if (object->type->type != TYPEFUNC)
            result->flags = object->qual & ENODE_FLAG_QUALS;
        object->flags |= 1;
    }
    return result;
}

ENode *CExpr_MakeFunctionCall(ENode *expr, ENodeList *args)
{
    ENode *result;
    ENode *call;
    UInt8 flag10;
    UInt8 flag12;
    Boolean variadic;
    ENodeList *arg;
    FuncArg *formal;
    Type *type;
    TypeFunc *functionType;
    BClassList *candidateObject;
    EMemberInfo *candidate;
    Object *object;
    ENode *candidateExpr;
    ENode *value;
    TypeFunc *builtinType;
    ENodeList *defaultArg;

    if (expr->type == EOBJLIST && expr->data.funccall.functype != NULL) {
        expr->data.objlist.list =
            CScope_ArgumentDependentNameLookup(expr->data.objlist.list, expr->data.objlist.name, args, 0);
        if (expr->data.funccall.funcref == NULL) {
            CError_ReportError(ERR_UNDEFINED_IDENTIFIER, CError_GetQualifiedHashName(NULL, expr->data.objlist.name));
            result = lalloc(sizeof(ENode));
            memclrw(result, sizeof(ENode));
            result->type = EINTCONST;
            result->rtype = (Type *)&stsignedlong;
            return result;
        }
        if ((object = expr->data.overloadCandidates->object)->otype == OT_OBJECT) {
            if (((builtinType = TYPE_FUNC(object->type))->flags & FUNC_INTRINSIC) != 0) {
                value = CodeGen_MakeAltivecCall(object, args);
                if (value != NULL)
                    return value;
            }
        }
        return CExpr_GenericFuncCall(NULL, NULL, 0, NULL, expr->data.funccall.funcref, expr->data.objlist.templargs,
                                     args, 0, 0, 1);
    }

    if (expr->type == EMEMBER) {
        candidate = expr->data.emember;
        candidateObject = candidate->path;
        candidateExpr = candidate->expr;
        flag10 = candidate->is_qualified;
        flag12 = candidate->isambig;
        expr = convert_memberfunc_to_setconst_or_objref(expr);
        if (expr == NULL) {
            CError_ReportError(ERR_CALL_NON_FUNCTION);
            return nullnode();
        }
    } else {
        candidateObject = NULL;
        candidateExpr = NULL;
        flag10 = 0;
        flag12 = 0;
    }

    if (expr->type == EOBJREF) {
        if ((functionType = (TypeFunc *)OBJECT(expr->data.funccall.funcref)->type)->type == TYPEFUNC &&
            (functionType->flags & FUNC_INTRINSIC) != 0) {
            value = CodeGen_MakeAltivecCall(expr->data.objref, args);
            if (value == NULL)
                value = CExpr_GenericFuncCall(candidateObject, candidateExpr, flag10, expr->data.objref, NULL, NULL,
                                              args, 0, flag12, 1);
            return value;
        }
    }
    if (expr->type == EOBJLIST) {
        return CExpr_GenericFuncCall(candidateObject, candidateExpr, flag10, NULL, expr->data.funccall.funcref,
                                     expr->data.objlist.templargs, args, 0, flag12, 1);
    }
    if ((type = expr->rtype)->type != TYPEPOINTER || (functionType = (TypeFunc *)TPTR_TARGET(type))->type != TYPEFUNC) {
        CError_ReportError(ERR_CALL_NON_FUNCTION);
        return nullnode();
    }
    if (expr->type == EOBJREF) {
        return CExpr_GenericFuncCall(candidateObject, candidateExpr, flag10, expr->data.objref, NULL, NULL, args, 0,
                                     flag12, 1);
    }

#if VERSION >= VERSION_GC_1_3
    arg = args;
    formal = functionType->args;
#else
    formal = functionType->args;
    arg = args;
#endif
    variadic = 0;
    if (args != NULL) {
        do {
            if (!variadic) {
                if (formal == NULL) {
                    CError_ReportError(ERR_FUNCTION_CALL_DOES_NOT_MATCH_PROTOTYPE);
                    return nullnode();
                }
                if (formal == &elipsis || formal == &oldstyle) {
                    arg->node = CExpr_VarArgPromotion(arg->node, formal == &elipsis);
                    variadic = 1;
                } else {
                    arg->node = argumentpromotion(arg->node, formal->type, formal->qual, 1);
                    formal = formal->next;
                }
            } else {
                arg->node = CExpr_VarArgPromotion(arg->node, 0);
            }
            arg = arg->next;
        } while (arg != NULL);
    }
    if (!variadic && formal != NULL && formal != &elipsis && formal != &oldstyle) {
        do {
            ENodeList *tail;

            if (formal->dexpr == NULL) {
                CError_ReportError(ERR_FUNCTION_CALL_DOES_NOT_MATCH_PROTOTYPE);
                return nullnode();
            }
            if (args != NULL) {
                tail = args;
                while (tail->next != NULL)
                    tail = tail->next;
                defaultArg = tail->next = lalloc(sizeof(ENodeList));
            } else {
                args = defaultArg = lalloc(sizeof(ENodeList));
            }
            defaultArg->next = NULL;
#if VERSION >= VERSION_GC_1_3
            if (IsTemplDep(formal->dexpr)) {
                CError_ASSERT(3264, expr->type == EOBJREF);
                value = CTemplTool_DeduceDefaultArg(expr->data.objref, fn_00513040(formal->dexpr, 0));
                value = argumentpromotion(value, formal->type, formal->qual, 1);
            } else {
                value = fn_00513040(formal->dexpr, 0);
            }
#else
            value = fn_00513040(formal->dexpr, 0);
            if (value->type == ETEMPLDEP) {
                if (value->data.templdep.subtype != TDE_CAST)
                    CError_FATAL(3096);
                value = CExpr_DoExplicitConversion(value->data.templdep.u.cast.type, value->data.templdep.u.cast.qual,
                                                   value->data.templdep.u.cast.args);
            }
#endif
            defaultArg->node = value;
            formal = formal->next;
        } while (formal != NULL && formal != &elipsis && formal != &oldstyle);
    }

    call = lalloc(sizeof(ENode));
    memclrw(call, sizeof(ENode));
    call->type = EFUNCCALL;
    call->cost = 4;
    call->rtype = functionType->functype;
    call->flags = functionType->qual & ENODE_FLAG_QUALS;
    call->data.funccall.funcref = expr;
    call->data.funccall.args = args;
    call->data.funccall.functype = functionType;
    return CExpr_AdjustFunctionCall(call);
}

Boolean fn_0046e3e0(Type *type, SInt16 op)
{
    switch (op) {
        case 0:
            return type->type == TYPEINT;
        case 1:
            return type->type == TYPEINT || type->type == TYPEFLOAT;
        case 2:
            return type->type == TYPEINT || type->type == TYPEFLOAT || type->type == TYPEPOINTER;
        case 3:
            return type->type == TYPEPOINTER;
        default:
            CError_FATAL(3728);
            return 0;
    }
}

unsigned char convert_class_binary_operands(ENode *left, ENode *right, BinaryOperatorResult *result)
{
    ConversionIterator search;
    Object *conversion;
    Type *check;
    Type *leftType;
    Type *rightType;

    leftType = rightType = NULL;
    if (left->rtype->type == TYPECLASS) {
        CExpr_ConversionIteratorInit(&search, left->rtype);
        while ((conversion = CExpr_ConversionIteratorNext(&search)) != NULL) {
            check = TYPE_METHOD(conversion->type)->functype;
            if (accept_conversion_type(check, 2)) {
                while ((conversion = CExpr_ConversionIteratorNext(&search)) != NULL) {
                    if (accept_conversion_type(TYPE_METHOD(conversion->type)->functype, 2))
                        CError_ReportError(ERR_AMBIGUOUS_ACCESS_OVERLOADED_FUNCTION);
                }
                leftType = check;
                goto leftDone;
            }
        }
        return 0;
    }
leftDone:
    if (right->rtype->type == TYPECLASS) {
        CExpr_ConversionIteratorInit(&search, right->rtype);
        while ((conversion = CExpr_ConversionIteratorNext(&search)) != NULL) {
            check = TYPE_METHOD(conversion->type)->functype;
            if (accept_conversion_type(check, 2)) {
                while ((conversion = CExpr_ConversionIteratorNext(&search)) != NULL) {
                    if (accept_conversion_type(TYPE_METHOD(conversion->type)->functype, 2))
                        CError_ReportError(ERR_AMBIGUOUS_ACCESS_OVERLOADED_FUNCTION);
                }
                rightType = check;
                goto rightDone;
            }
        }
        return 0;
    }
rightDone:
    result->expression = NULL;
    result->left = CExpr_OperatorConversion(left, leftType);
    result->right = CExpr_OperatorConversion(right, rightType);
    return 1;
}

char try_class_conversion_to_kind(ENode *expr, short kind, BinaryOperatorResult *result)
{
    Object *other;
    Type *conversionType;
    Object *conversion;
    Type *type;
    ConversionIterator search;

    if ((type = expr->rtype)->type != TYPECLASS)
        return 0;

    if (kind + 0 == 4)
        kind = 2;
    else if (kind + 0 == 5)
        kind = 1;

    CExpr_ConversionIteratorInit(&search, type);
    while ((conversion = CExpr_ConversionIteratorNext(&search)) != NULL) {
        conversionType = TYPE_METHOD(conversion->type)->functype;
        if (accept_conversion_type(conversionType, kind) != 0) {
            other = CExpr_ConversionIteratorNext(&search);
            while (other != NULL) {
                if (accept_conversion_type(TYPE_METHOD(other->type)->functype, kind) != 0)
                    CError_ReportError(ERR_AMBIGUOUS_ACCESS_OVERLOADED_FUNCTION);
                other = CExpr_ConversionIteratorNext(&search);
            }
            result->expression = NULL;
            result->left = CExpr_OperatorConversion(expr, conversionType);
            result->right = NULL;
            return 1;
        }
    }
    return 0;
}

Boolean select_operator_operand_types(Type *leftType, Type *rightType, SInt16 op)
{
    SInt16 leftKind, rightKind;

    if (leftType->type == TYPEENUM)
        leftType = TYPE_ENUM(leftType)->enumtype;
    if (rightType->type == TYPEENUM)
        rightType = TYPE_ENUM(rightType)->enumtype;
    if (leftType->type == TYPEPOINTER && (TYPE_POINTER(leftType)->qual & Q_REFERENCE))
        leftType = TYPE_POINTER(leftType)->target;
    if (rightType->type == TYPEPOINTER && (TYPE_POINTER(rightType)->qual & Q_REFERENCE))
        rightType = TYPE_POINTER(rightType)->target;

    leftKind = (SInt8)leftType->type;
    rightKind = (SInt8)rightType->type;

    switch (op) {
        case 3:
            if (leftKind != TYPEPOINTER || rightKind != TYPEPOINTER)
                return 0;
        pointer_conversion:
            operator_operand_arg.type = leftType;
            right_operand_arg.type = rightType;
            return is_typeequal(leftType, rightType);

        case 7:
            if ((leftKind == TYPEPOINTER && rightKind == TYPEINT) ||
                (leftKind == TYPEINT && rightKind == TYPEPOINTER)) {
                operator_operand_arg.type = leftType;
                right_operand_arg.type = rightType;
                return 1;
            }
            return 0;

        case 6:
            if ((leftKind == TYPEPOINTER && rightKind == TYPEINT) ||
                (leftKind == TYPEINT && rightKind == TYPEPOINTER)) {
                operator_operand_arg.type = leftType;
                right_operand_arg.type = rightType;
                return 1;
            }
        case 2:
            if (leftKind == TYPEPOINTER || rightKind == TYPEPOINTER)
                goto pointer_conversion;
        case 1:
        arithmetic_conversion:
            if (leftKind == TYPEFLOAT || rightKind == TYPEFLOAT) {
                if (leftKind == TYPEFLOAT) {
                    if (rightKind == TYPEFLOAT) {
                        if (TYPE_INTEGRAL(rightType)->integral > TYPE_INTEGRAL(leftType)->integral)
                            leftType = rightType;
                        operator_operand_arg.type = right_operand_arg.type = leftType;
                        return 1;
                    }
                    if (rightKind != TYPEINT)
                        return 0;
                    operator_operand_arg.type = right_operand_arg.type = leftType;
                    return 1;
                }
                if (leftKind != TYPEINT)
                    return 0;
                operator_operand_arg.type = right_operand_arg.type = rightType;
                return 1;
            }
        case 0:
            if (leftKind != TYPEINT || rightKind != TYPEINT)
                return 0;
            if (TYPE_INTEGRAL(rightType)->integral > TYPE_INTEGRAL(leftType)->integral)
                leftType = rightType;
            if (TYPE_INTEGRAL(leftType)->integral < IT_INT)
                leftType = (Type *)&stsignedint;
            operator_operand_arg.type = right_operand_arg.type = leftType;
            return 1;

        case 4:
            if (leftKind == TYPEPOINTER) {
                if (rightKind != TYPEINT)
                    return 0;
                operator_operand_arg.type = leftType;
                right_operand_arg.type = rightType;
                return 1;
            }
            if (rightKind == TYPEPOINTER) {
                if (leftKind != TYPEINT)
                    return 0;
                operator_operand_arg.type = leftType;
                right_operand_arg.type = rightType;
                return 1;
            }
            goto arithmetic_conversion;

        case 5:
            if (leftKind == TYPEPOINTER) {
                if (rightKind == TYPEPOINTER)
                    goto pointer_conversion;
                if (rightKind != TYPEINT)
                    return 0;
                operator_operand_arg.type = leftType;
                right_operand_arg.type = rightType;
                return 1;
            }
            goto arithmetic_conversion;

        default:
            CError_FATAL(ASSERT_LINE(3948, 4132));
            return 0;
    }
}

Boolean CExpr_CheckOperatorConversion(short token, ENode *left, ENode *right, ENodeList *args,
                                      BinaryOperatorResult *out)
{
    short kind;
    ArgMatch match;

    switch (token) {
        case 42:
            if (!right) {
                kind = 3;
                break;
            }
        case 47:
            kind = 1;
            break;
        case 38:
            if (!right)
                return 0;
        case 37:
        case 94:
        case 124:
        case 126:
        case 364:
        case 365:
            kind = 0;
            break;
        case 91:
            kind = 7;
            break;
        case 43:
            kind = 4;
            break;
        case 45:
            kind = 5;
            break;
        case 33:
        case 58:
        case 60:
        case 62:
        case 362:
        case 363:
            kind = 2;
            break;
        case 360:
        case 361:
            kind = 6;
            break;
        case 358:
        case 359:
            return convert_class_binary_operands(left, right, out);
        default:
            return 0;
    }
    if (!right)
        return try_class_conversion_to_kind(left, kind, out);
    data_00580750 = data_00580754 = NULL;
    memclrw(&match, sizeof(ArgMatch));
    if (left->rtype->type == TYPECLASS) {
        if (right->rtype->type == TYPECLASS) {
            ConversionIterator rightSearch, leftSearch;
            Object *conversion, *other;
            short mode;
            mode = kind;
            if (mode == 6)
                mode = 2;
            CExpr_ConversionIteratorInit(&leftSearch, left->rtype);
            while ((conversion = CExpr_ConversionIteratorNext(&leftSearch)) != NULL) {
                CExpr_ConversionIteratorInit(&rightSearch, right->rtype);
                while ((other = CExpr_ConversionIteratorNext(&rightSearch)) != NULL) {
                    if (select_operator_operand_types(TYPE_METHOD(conversion->type)->functype,
                                                      TYPE_METHOD(other->type)->functype, mode))
                        consider_conversion(conversion, args, &match);
                }
            }
        } else {
            ConversionIterator search;
            Object *conversion;
            short mode;
            mode = kind;
            if (mode == 6) {
                if (!(right->type == EINTCONST && CInt64_IsZero(&right->data.intval) && right->rtype->type == TYPEINT))
                    mode = 2;
            }
            CExpr_ConversionIteratorInit(&search, left->rtype);
            while ((conversion = CExpr_ConversionIteratorNext(&search)) != NULL) {
                if (select_operator_operand_types(TYPE_METHOD(conversion->type)->functype, right->rtype, mode))
                    consider_conversion(conversion, args, &match);
            }
        }
    } else {
        if (right->rtype->type == TYPECLASS) {
            ConversionIterator search;
            Object *conversion;
            short mode;
            mode = kind;
            if (mode == 6) {
                if (!(left->type == EINTCONST && CInt64_IsZero(&left->data.intval) && left->rtype->type == TYPEINT))
                    mode = 2;
            }
            CExpr_ConversionIteratorInit(&search, right->rtype);
            while ((conversion = CExpr_ConversionIteratorNext(&search)) != NULL) {
                if (select_operator_operand_types(left->rtype, TYPE_METHOD(conversion->type)->functype, mode))
                    consider_conversion(conversion, args, &match);
            }
        } else
            return 0;
    }
    if (!match.object)
        return 0;
    if (match.list)
        CError_OverloadedFunctionError(match.object, match.list);
    out->expression = NULL;
    out->left = CExpr_OperatorConversion(left, data_00580750);
    out->right = CExpr_OperatorConversion(right, data_00580754);
    return 1;
}

Boolean CExpr_CheckOperator(short token, ENode *left, ENode *right, BinaryOperatorResult *out)
{
    Object *previous;
    HashNameNode *operatorName;
    Object *memberNode;
    BClassList *bclass;
#if VERSION >= VERSION_GC_1_3
    NameResult callName;
#endif
    NameResult name;
    ArgMatch res;
    NameSpaceObjectList globalObject;
    NameSpaceObjectList memberObject;
    ENodeList *args;

#if VERSION >= VERSION_GC_1_3
    if (copts.old_argmatch == 0) {
        if (token == '(') {
            EMemberInfo *call;
            ENode *node;

            CDecl_CompleteType(left->rtype);
            if (left->rtype->type == TYPECLASS &&
                CScope_FindClassMemberObject(TYPE_CLASS(left->rtype), &callName, CMangler_OperatorName(token))) {
                if (callName.objects != NULL || (callName.object != NULL && callName.object->otype == OT_OBJECT &&
                                                 OBJECT(callName.object)->type->type == TYPEFUNC)) {
                    call = (EMemberInfo *)lalloc((sizeof(*call) + 3) & ~3);
                    memclrw(call, (sizeof(*call) + 3) & ~3);
                    call->path = callName.basePath;
                    call->expr = left;
                    call->is_qualified = callName.is_qualified;
                    if (callName.objects == NULL) {
                        call->list = (NameSpaceObjectList *)galloc(sizeof(*call->list));
                        call->list->next = NULL;
                        call->list->object = callName.object;
                    } else
                        call->list = callName.objects;

                    node = lalloc(sizeof(*node));
                    memclrw(node, sizeof(*node));
                    node->type = EMEMBER;
                    node->rtype = &stvoid;
                    node->data.emember = call;
                    tk = (UInt32)CPrepTokenizer_GetNextToken();
                    node = CExpr_MakeFunctionCall(node, CExpr_ScanExpressionList(1));
                    out->expression = checkreference(node);
                    out->left = NULL;
                    out->right = NULL;
                    tk = (UInt32)CPrepTokenizer_GetNextToken();
                    return TRUE;
                }
                CError_FATAL(4371);
            }
            return FALSE;
        }
        return fn_0054d5b0(token, left, right, out);
    }
#endif

    if (left->rtype->type != TYPECLASS) {
        if (left->rtype->type != TYPEENUM) {
            if (right == NULL)
                return FALSE;
            if (right->rtype->type != TYPECLASS && right->rtype->type != TYPEENUM)
                return FALSE;
        }
    } else
        CDecl_CompleteType(left->rtype);

    memclrw(&res, sizeof(res));
    operatorName = CMangler_OperatorName(token);

    if (token == '(') {
        EMemberInfo *call;
        ENode *node;

        if (left->rtype->type == TYPECLASS &&
            CScope_FindClassMemberObject(TYPE_CLASS(left->rtype), &name, operatorName)) {
            if (name.objects != NULL || (name.object != NULL && name.object->otype == OT_OBJECT &&
                                         OBJECT(name.object)->type->type == TYPEFUNC)) {
                call = (EMemberInfo *)lalloc((sizeof(*call) + 3) & ~3);
                memclrw(call, (sizeof(*call) + 3) & ~3);
                call->path = name.basePath;
                call->expr = left;
                call->is_qualified = name.is_qualified;
                if (name.objects == NULL) {
                    call->list = (NameSpaceObjectList *)galloc(sizeof(*call->list));
                    call->list->next = NULL;
                    call->list->object = name.object;
                } else
                    call->list = name.objects;

                node = lalloc(sizeof(*node));
                memclrw(node, sizeof(*node));
                node->type = EMEMBER;
                node->rtype = &stvoid;
                node->data.emember = call;
                tk = (UInt32)CPrepTokenizer_GetNextToken();
                node = CExpr_MakeFunctionCall(node, CExpr_ScanExpressionList(1));
                out->expression = checkreference(node);
                out->left = NULL;
                out->right = NULL;
                tk = (UInt32)CPrepTokenizer_GetNextToken();
                return TRUE;
            }
            CError_FATAL(ASSERT_LINE(4253, 4439));
        }
        return FALSE;
    }

    args = lalloc(sizeof(*args));
    args->node = left;
    if (right != NULL) {
        args->next = lalloc(sizeof(*args->next));
        args->next->node = right;
        args->next->next = NULL;
    } else
        args->next = NULL;

    memberNode = NULL;

    if (left->rtype->type == TYPECLASS) {
        if (CScope_FindClassMemberObject(TYPE_CLASS(left->rtype), &name, operatorName)) {
            if (name.object != NULL) {
                memberObject.next = NULL;
                memberObject.object = name.object;
                name.objects = &memberObject;
            } else if (name.objects == NULL)
                CError_FATAL(ASSERT_LINE(4284, 4470));

            if (token != '=' || (name.basePath->type == left->rtype && name.basePath->next == NULL)) {
                previous = res.object;
                CExpr_FuncArgMatch(name.objects, NULL, args->next, &res, left, 0);
                if (previous != res.object) {
                    memberNode = res.object;
                    bclass = name.basePath;
                }
            }
        }
    }

    if (CScope_FindObject(cscope_current, &name, operatorName)) {
        if (name.object != NULL) {
            globalObject.next = NULL;
            globalObject.object = name.object;
            name.objects = &globalObject;
        }
    } else
        name.objects = NULL;

    if (copts.arg_dep_lookup != 0)
        name.objects = CScope_ArgumentDependentNameLookup(name.objects, operatorName, args, 1);

    if (name.objects != NULL)
        CExpr_FuncArgMatch(name.objects, NULL, args, &res, NULL, 0);

    if (res.object == NULL) {
        if (left->rtype->type != TYPECLASS && (right == NULL || right->rtype->type != TYPECLASS))
            return FALSE;
        return CExpr_CheckOperatorConversion(token, left, right, args, out);
    }

    if ((token != '&' || right != NULL) && token != ',') {
        if (left->rtype->type != TYPECLASS && (right == NULL || right->rtype->type != TYPECLASS) &&
            res.score4Count != 0)
            return FALSE;
        if (right != NULL && res.score4Count == 2) {
            if (CExpr_CheckOperatorConversion(token, left, right, args, out))
                return TRUE;
        }
    }

    if (res.list != NULL)
        CError_OverloadedFunctionError(res.object, res.list);

    if (res.object == memberNode)
        out->expression = CExpr_GenericFuncCall(bclass, args->node, 0, res.object, NULL, NULL, args->next, 0, 0, 1);
    else
        out->expression = CExpr_GenericFuncCall(NULL, NULL, 0, res.object, NULL, NULL, args, 0, 0, 1);

    out->expression = checkreference(out->expression);
    out->left = NULL;
    out->right = NULL;
    return TRUE;
}

#if VERSION >= VERSION_GC_1_3
static inline Boolean CExpr2_IsTemplateFunction(ObjBase *base)
{
    int found = 0;
    int isFunction = base->otype == OT_OBJECT && OBJECT(base)->type->type == TYPEFUNC;

    if (isFunction && (TYPE_FUNC(OBJECT(base)->type)->flags & FUNC_IS_TEMPL) != 0)
        found = 1;
    return found;
}
#endif

ENode *CExpr_ConstructObject(Type *type, ENode *ptr, ENodeList *arguments, Boolean keepResult,
                             Boolean initializeVirtualBases, Boolean forceConstructor, SInt32 constructorFlags,
                             Boolean suppressAccessCheck)
{
    ENodeList *virtualBaseArguments;
    NameSpaceObjectList *constructors;
    ENode *virtualBaseFlag;
    BClassList classArgument;
    CInt64 *flagValue;
    SInt32 flagHigh;

    CError_ASSERT(ASSERT_LINE(4409, 4602), ptr->rtype->type == TYPEPOINTER);
    ptr = makemonadicnode(ptr, EINDIRECT);
    ptr->rtype = type;

    if (!forceConstructor && arguments != NULL && arguments->next == NULL && arguments->node->rtype == type &&
        CClass_CopyConstructor(TYPE_CLASS(type)) == NULL) {
        CError_ASSERT(ASSERT_LINE(4419, 4612), ptr->rtype->type == TYPECLASS);
        ptr = makediadicnode(ptr, arguments->node, EASS);
        if (!keepResult)
            ptr = getnodeaddress(ptr, 0);
        return ptr;
    }

    constructors = CClass_Constructor(TYPE_CLASS(type));
#if VERSION >= VERSION_GC_1_3
    if (constructors != NULL && arguments != NULL && arguments->next == NULL && arguments->node->rtype == type) {
        NameSpaceObjectList *scan;
        NameSpaceObjectList *filtered;
        NameSpaceObjectList *entry;
        for (scan = constructors; scan != NULL; scan = scan->next) {
            if (CExpr2_IsTemplateFunction(scan->object)) {
                filtered = NULL;
                for (; constructors != NULL; constructors = constructors->next) {
                    if (!CExpr2_IsTemplateFunction(constructors->object)) {
                        entry = (NameSpaceObjectList *)lalloc(sizeof(*entry));
                        *entry = *constructors;
                        entry->next = filtered;
                        filtered = entry;
                    }
                }
                constructors = filtered;
                break;
            }
        }
    }
#endif
    if (constructors != NULL) {
        if (TYPE_CLASS(type)->flags & CLASS_HAS_VBASES) {
            virtualBaseArguments = lalloc(sizeof(*virtualBaseArguments));
            virtualBaseArguments->next = arguments;
            arguments = virtualBaseArguments;
            virtualBaseFlag = lalloc(sizeof(ENode));
            memclrw(virtualBaseFlag, sizeof(ENode));
            virtualBaseFlag->type = EINTCONST;
            virtualBaseFlag->rtype = (Type *)&stsignedshort;
            flagValue = &virtualBaseFlag->data.intval;
            flagValue->lo = initializeVirtualBases ? 1 : 0;
            flagHigh = initializeVirtualBases ? 1 : 0;
            flagValue->hi = flagHigh < 0 ? -1 : 0;
            virtualBaseArguments->node = virtualBaseFlag;
        }
        classArgument.next = NULL;
        classArgument.type = type;
        ptr = CExpr_GenericFuncCall(&classArgument, ptr, 0, NULL, constructors, NULL, arguments, !suppressAccessCheck,
                                    0, constructorFlags);
        if (ptr->type == EFUNCCALL || ptr->type == EFUNCCALLP)
            ptr->rtype = CDecl_NewPointerType(type);
        if (keepResult) {
            ptr = makemonadicnode(ptr, EINDIRECT);
            ptr->rtype = type;
        }
        return ptr;
    }

    if (arguments != NULL) {
        if (arguments->next == NULL && ptr->type == EINDIRECT)
            return makediadicnode(ptr, oldassignmentpromotion(arguments->node, type, 0, 1), EASS);
        CError_ReportError(ERR_ILLEGAL_INITIALIZATION);
    }
    return ptr;
}

#if VERSION >= VERSION_GC_1_3
#define QUALIFIER_TOKEN_FIRST 290
#else
#define QUALIFIER_TOKEN_FIRST 289
#endif

unsigned int fn_0046cea0(void)
{
    unsigned int flags = 0U;
    int v;
    v = (tk = (short)CPrepTokenizer_GetNextToken(), tk);
    while (v >= QUALIFIER_TOKEN_FIRST && v <= 310) {
        switch (v) {
            case QUALIFIER_TOKEN_FIRST:
                if (flags & 1U)
                    CError_ReportError(ERR_DECLARATION_SYNTAX_ERROR);
                flags |= 1U;
                break;
            case QUALIFIER_TOKEN_FIRST + 1:
                if (flags & 2U)
                    CError_ReportError(ERR_DECLARATION_SYNTAX_ERROR);
                flags |= 2U;
                break;
            default:
                CError_ReportError(ERR_DECLARATION_SYNTAX_ERROR);
                break;
        }
        v = (tk = (short)CPrepTokenizer_GetNextToken(), tk);
    }
    return flags;
}

void parse_pointer_and_array_declarator(Type **type, char allowNonconstant)
{
    ENode *node;
    SInt32 count;
#if VERSION < VERSION_GC_1_3
    BinaryOperatorResult conversion;
#endif
    NameResult lookup;

    switch (tk) {
        case '*':
            makethetypepointer(type, fn_0046cea0());
            if (tk != '[') {
                parse_pointer_and_array_declarator(type, allowNonconstant);
            }
            break;
        case TK_IDENTIFIER:
        case TK_COLON_COLON:
            if (PARSE_QUALIFIED_NAMESPACE(&lookup, 1, 0) && lookup.nspace != NULL && lookup.nspace->theclass != NULL &&
                tk == '*') {
                makememberpointertype(type, lookup.nspace->theclass, fn_0046cea0());
                if (tk != '[') {
                    parse_pointer_and_array_declarator(type, allowNonconstant);
                }
            } else {
                CError_ReportError(ERR_DECLARATION_SYNTAX_ERROR);
            }
            break;
    }
    if (tk == '[') {
        tk = CPrepTokenizer_GetNextToken();
        node = s_expression();
#if VERSION >= VERSION_GC_1_3
        if (node->rtype->type == TYPEENUM)
            node->rtype = TYPE_ENUM(node->rtype)->enumtype;
        if (node->rtype->type != TYPEINT) {
            CError_ReportError(ERR_ILLEGAL_TYPE);
        }
#else
        switch ((SInt8)node->rtype->type) {
            case TYPEENUM:
                node->rtype = TYPE_ENUM(node->rtype)->enumtype;
                break;
            case TYPECLASS:
                if (try_class_conversion_to_kind(node, 0, &conversion)) {
                    if (conversion.expression != NULL) {
                        CError_FATAL(4571);
                    }
                    if ((node = conversion.left) == NULL) {
                        CError_FATAL(4572);
                    }
                }
                break;
        }
        if (node->rtype->type != TYPEINT) {
            CError_ReportError(ERR_ILLEGAL_CONSTANT_EXPRESSION);
        }
#endif
        if (tk != ']') {
            CError_ReportError(ERR_RBRACKET_EXPECTED);
        } else {
            tk = CPrepTokenizer_GetNextToken();
        }
        if (tk == '[') {
            parse_pointer_and_array_declarator(type, 0);
        }
        if (CDecl_CheckObjectType(*type) && CanAllocObject(*type)) {
            *type = CDecl_NewArrayType(*type, 0);
            if (node->type != EINTCONST) {
                count = 1;
                if (allowNonconstant == 0) {
                    CError_ReportError(ERR_ILLEGAL_CONSTANT_EXPRESSION);
                } else {
                    array_bound = node;
                }
            } else {
                count = node->data.intval.lo;
            }
            (*type)->size = count * TPTR_TARGET(*type)->size;
        } else {
            CError_ReportError(ERR_ILLEGAL_ARRAY_DEFINITION);
        }
    }
}

ENode *make_class_member_or_global_call(Type *classType, ENodeList *arguments, char forceGlobal, Boolean isArray)
{
    NameResult lookup;
    Boolean found = 0;
    NameSpaceObjectList *overloads;
    Object *function;

    if (!forceGlobal && classType->type == TYPECLASS) {
        NameSpaceName *operatorName;
        overloads = NULL;
        function = NULL;
        operatorName = (isArray && copts.array_new_delete) ? data_00588008 : runtime_operator_namespace_name;
        if (CScope_FindClassMemberObject(TYPE_CLASS(classType), &lookup, operatorName->name)) {
            overloads = lookup.objects;
            function = (Object *)lookup.object;
            CError_ASSERT(ASSERT_LINE(4635, 4968), overloads != NULL || function != NULL);
            found = 1;
        } else if (TYPE_CLASS(classType)->flags & CLASS_HANDLEOBJECT) {
            if (isArray)
                CError_FATAL(ASSERT_LINE(4642, 4975));
            function = newh_func;
            found = 1;
        }
    }
    if (!found) {
        NameSpaceName *operatorName;
        if (isArray && copts.array_new_delete)
            operatorName = data_00588008;
        else
            operatorName = runtime_operator_namespace_name;
        overloads = &operatorName->first;
        function = NULL;
    }
    return CExpr_GenericFuncCall(NULL, NULL, 0, function, overloads, NULL, arguments, 0, 0, 1);
}

#if VERSION >= VERSION_GC_1_3
static ENode *CExpr_DerefETEMPCopy(ENode *expr)
{
    ENode *copy;

    CError_ASSERT(636, expr->rtype->type == TYPEPOINTER);
    copy = lalloc(sizeof(ENode));
    *copy = *expr;
    copy = makemonadicnode(copy, EINDIRECT);
    copy->rtype = TYPE_POINTER(copy->rtype)->target;
    return copy;
}

static ENode *CExpr_CopyPlacementNewArg(ENodeList *list)
{
    switch (list->node->type) {
        case EINDIRECT:
            if (list->node->data.monadic->type != EOBJREF)
                break;
            if (list->node->data.monadic->data.objref->datatype != DLOCAL &&
                !is_const_object(list->node->data.monadic->data.objref))
                break;
        case EINTCONST:
        case EFLOATCONST:
        case ESTRINGCONST:
        case EOBJREF:
        case EARGOBJ:
        case ELOCOBJ:
        case EOBJLIST:
        case EVECTOR128CONST:
            return fn_00513040(list->node, 0);
    }

    switch ((SInt8)list->node->rtype->type) {
        default:
            CError_FATAL(4759);
        case TYPEINT:
        case TYPEFLOAT:
        case TYPEENUM:
        case TYPESTRUCT:
        case TYPECLASS:
        case TYPEMEMBERPOINTER:
        case TYPEPOINTER:
        case TYPEOBJCID:
            return CExpr_GetETEMPCopy(list->node);
    }
}

static ENode *CExpr_PlacementDeleteCall(Type *type, ENode *expr, Object *obj, Boolean useAlternate, Boolean skipLookup)
{
    ENodeList *list;
    Object *func;
    ENode *result;
    ENodeList *arg;
    Boolean withSize;

    CError_ASSERT(4785, expr->type == EFUNCCALL && expr->data.funccall.funcref->type == EOBJREF);

    func = expr->data.funccall.funcref->data.objref;
    CError_ASSERT(4789, IS_TYPE_FUNC(func->type) && TYPE_FUNC(func->type)->args && TYPE_FUNC(func->type)->args->next);

    func = CParser_FindDeallocationObject(type, TYPE_FUNC(func->type)->args->next, useAlternate, skipLookup, &withSize);
    if (!func)
        return NULL;

    result = CExpr_NewENode(EFUNCCALL);
    result->type = EFUNCCALL;
    result->cost = 4;
    result->rtype = &stvoid;
    result->data.funccall.funcref = create_objectrefnode(func);
    result->data.funccall.functype = TYPE_FUNC(func->type);
    func->flags |= OBJECT_USED;

    list = lalloc(sizeof(ENodeList));
    list->node = create_objectnode(obj);
    result->data.funccall.args = list;

    CError_ASSERT(4813, (arg = expr->data.funccall.args) && (arg = arg->next));

    do {
        list->next = lalloc(sizeof(ENodeList));
        list = list->next;
        list->node = CExpr_CopyPlacementNewArg(arg);
        arg = arg->next;
    } while (arg);
    list->next = NULL;

    return result;
}

static ENode *CExpr_NewExceptionSafeAlloc(Type *type, ENode *node, ENodeList *args, Boolean useAlternate,
                                          Boolean skipLookup, Object **temporary)
{
    Object *obj;
    ENode *result;
    ENode *catchexpr;
    Object *deletefunc;
    Boolean withSize;

    if (!cscope_currentfunc || !copts.delete_exception || !copts.exceptions)
        return NULL;

    obj = create_temp_object((Type *)&void_ptr);
    *temporary = obj;
    deletefunc = NULL;
    catchexpr = NULL;
    withSize = 0;
    if (args)
        catchexpr = CExpr_PlacementDeleteCall(type, node, obj, useAlternate, skipLookup);
    else
        deletefunc = CParser_FindDeallocationObject(type, NULL, useAlternate, skipLookup, &withSize);

    if (!deletefunc && !catchexpr)
        return NULL;

    result = lalloc(sizeof(ENode));
    *result = *node;
    node = makediadicnode(create_objectnode(obj), node, EASS);
    if (!catchexpr && !withSize) {
        result->type = ENEWEXCEPTION;
        result->data.newexception.initexpr = node;
        result->data.newexception.tryexpr = NULL;
        result->data.newexception.pointertemp = obj;
        result->data.newexception.deletefunc = deletefunc;
    } else {
        if (!catchexpr)
            catchexpr = make_call_with_optional_size_arg(deletefunc, create_objectnode(obj), type, withSize);
        result->type = EINITTRYCATCH;
        result->data.itc.initexpr = node;
        result->data.itc.tryexpr = NULL;
        result->data.itc.result = create_objectnode(obj);
        result->data.itc.catchexpr = catchexpr;
    }

    return result;
}

static ENode *CExpr_NewExceptionSafeInit(ENode *expr, ENode *tryexpr)
{
    switch (expr->type) {
        case ENEWEXCEPTION:
            expr->data.newexception.tryexpr = tryexpr;
            break;
        case EINITTRYCATCH:
            expr->data.itc.tryexpr = tryexpr;
            break;
        default:
            CError_FATAL(5089);
    }
    return expr;
}

static ENode *CExpr_NewSimpleClass(TypeClass *tclass, ENode *expr, ENodeList *args)
{
    ENode *precomp;
    ENode *nullcheck;

    precomp = lalloc(sizeof(ENode));
    *precomp = *expr;
    precomp->type = EPRECOMP;
    precomp->data.longval = CParser_GetUniqueID();

    nullcheck = lalloc(sizeof(ENode));
    *nullcheck = *expr;
    nullcheck->type = ENULLCHECK;
    nullcheck->cost = 4;
    nullcheck->data.precomp.label = expr;
    nullcheck->data.precomp.expression = CExpr_ConstructObject(TYPE(tclass), precomp, args, 0, 1, 1, 1, 1);
    nullcheck->data.precomp.labelId = precomp->data.longval;
    return nullcheck;
}

static ENode *CExpr_NewClass(TypeClass *tclass, ENode *expr, ENodeList *initlist, ENodeList *placement, Boolean global)
{
    Object *temporary;
    ENode *safeAlloc;

    if (!placement && !global && CABI_ConstructorCallsNew(tclass)) {
        expr = nullnode();
        expr->rtype = CDecl_NewPointerType(TYPE(tclass));
        return CExpr_ConstructObject(TYPE(tclass), expr, initlist, 0, 1, 1, 1, 1);
    } else {
        safeAlloc = CExpr_NewExceptionSafeAlloc(TYPE(tclass), expr, placement, 0, global, &temporary);
        if (safeAlloc) {
            return CExpr_NewExceptionSafeInit(
                safeAlloc, CExpr_ConstructObject(TYPE(tclass), create_objectnode(temporary), initlist, 0, 1, 1, 1, 1));
        } else {
            return CExpr_NewSimpleClass(tclass, expr, initlist);
        }
    }
}
#endif

#if VERSION >= VERSION_GC_1_3
ENode *build_array_allocation_expression(Type *type, UInt32 qual, ENodeList *placement, char global)
{
    Type *pointerType;
    Type *sizeType;
    Type *element;
    ENode *result;
    Object *constructor;
    Object *destructor;
    ENodeList *args;
    ENode *countAssignment;
    ENode *count;
    ENode *size;
    SInt32 elementCount;
    ENode *allocation;
    ENode *safeAlloc;
    Object *temporary;
    ENode *call;

    pointerType = CDecl_NewPointerType(TYPE_POINTER(type)->target);
    sizeType = CABI_GetSizeTType();
    element = TYPE_POINTER(type)->target;
    while (element->type == TYPEARRAY)
        element = TYPE_POINTER(element)->target;

    if (!CanCreateObject(element) || !CanAllocObject(element))
        return nullnode();

    args = lalloc(sizeof(ENodeList));
    args->next = placement;
    if (tk == '(') {
        tk = CPrepTokenizer_GetNextToken();
        if (CExpr_ScanExpressionList(1))
            CError_ReportError(ERR_ILLEGAL_INITIALIZATION);
        if (tk == ')')
            tk = CPrepTokenizer_GetNextToken();
        else
            CError_ReportError(ERR_RPAREN_EXPECTED);
    }

    if (element->type != TYPECLASS || CClass_IsPODClass(TYPE_CLASS(element))) {
        args->node = intconstnode(sizeType, type->size);
        if (array_bound) {
            args->node = makediadicnode(args->node, promote(array_bound, sizeType), EMUL);
            optimizecomm(args->node);
        }
        result = make_class_member_or_global_call(element, args, global, 1);
        result->rtype = pointerType;
        result->flags |= qual & ENODE_FLAG_QUALS;
        return result;
    }

    constructor = NULL;
    if (CClass_Constructor(TYPE_CLASS(element))) {
        constructor = CClass_DefaultConstructor(TYPE_CLASS(element));
        if (constructor) {
            constructor->flags |= OBJECT_USED;
        } else {
            constructor = CClass_DummyDefaultConstructor(TYPE_CLASS(element));
            if (!constructor)
                CError_ReportError(ERR_CLASS_NO_DEFAULT_CONSTRUCTOR);
        }
    }

    destructor = CClass_Destructor(TYPE_CLASS(element));
    if (destructor)
        destructor = CABI_GetDestructorObject(destructor, 1);

    countAssignment = NULL;
    if (array_bound) {
        count = CExpr_NewETEMPNode(sizeType, 1);
        size = promote(array_bound, sizeType);
        if ((elementCount = element->size ? type->size / element->size : 0) > 1) {
            size = makediadicnode(size, intconstnode(sizeType, elementCount), EMUL);
            optimizecomm(size);
        }
        countAssignment = makediadicnode(CExpr_DerefETEMPCopy(count), size, EASS);
        size = makediadicnode(CExpr_DerefETEMPCopy(count), intconstnode(sizeType, element->size), EMUL);
        optimizecomm(size);
        size = makediadicnode(size, intconstnode(sizeType, 16), EADD);
        optimizecomm(size);
        args->node = size;
        count = CExpr_DerefETEMPCopy(count);
    } else {
        args->node = intconstnode(sizeType, type->size + 16);
        elementCount = element->size ? type->size / element->size : 0;
        count = intconstnode(sizeType, elementCount);
    }

    allocation = make_class_member_or_global_call(element, args, global, 1);
    allocation->rtype = pointerType;
    safeAlloc = CExpr_NewExceptionSafeAlloc(element, allocation, placement, 1, global, &temporary);
    if (safeAlloc) {
        call = CExpr_FuncCallSix(array_allocation_runtime_function, create_objectnode(temporary),
                                 constructor ? create_objectrefnode(constructor) : nullnode(),
                                 destructor ? create_objectrefnode(destructor) : nullnode(),
                                 intconstnode(sizeType, element->size), count, NULL);
        result = CExpr_NewExceptionSafeInit(safeAlloc, makediadicnode(create_objectnode(temporary), call, EASS));
    } else {
        result = CExpr_FuncCallSix(array_allocation_runtime_function, allocation,
                                   constructor ? create_objectrefnode(constructor) : nullnode(),
                                   destructor ? create_objectrefnode(destructor) : nullnode(),
                                   intconstnode(sizeType, element->size), count, NULL);
    }

    if (countAssignment)
        result = makecommaexpression(countAssignment, result);
    result->rtype = pointerType;
    result->flags |= qual & ENODE_FLAG_QUALS;
    return result;
}
#else
ENode *build_array_allocation_expression(Type *type, ENodeList *placement, char global)
{
    Type *element;
    Object *constructor;
    Object *temporary;
    TypePointer *pointerType;
    Object *layout;
    ENodeList *pair;
    ENode *count;
    Object *destructor;
    Object *countObject;
    ENode *countAssignment;
    ENode *allocationSize;
    SInt32 elementCount;
    Boolean needsDestructor;
    ENode *result;
    Boolean withSize;

    pointerType = galloc(0xe);
    *pointerType = *TYPE_POINTER(type);
    pointerType->type = TYPEPOINTER;
    pointerType->size = 4;
    pointerType->qual = 0;

    element = TPTR_TARGET(type);
    while (element->type == TYPEARRAY)
        element = TPTR_TARGET(element);

    if (!CanCreateObject(element) || !CanAllocObject(element))
        return nullnode();

    layout = NULL;
    needsDestructor = 0;
    if (element->type == TYPECLASS) {
        if (CClass_Constructor(TYPE_CLASS(element))) {
            layout = CClass_DefaultConstructor(TYPE_CLASS(element));
            if (layout != NULL) {
                layout->flags |= OBJECT_USED;
                needsDestructor = 1;
            } else {
                CError_ReportError(ERR_CLASS_NO_DEFAULT_CONSTRUCTOR);
            }
        } else if (CClass_Destructor(TYPE_CLASS(element)) != NULL) {
            needsDestructor = 1;
        }
    }

    if (needsDestructor) {
        ENode *allocation;
        countAssignment = NULL;
        if (element->type != TYPECLASS)
            CError_FATAL(4706);
        destructor = CClass_Destructor(TYPE_CLASS(element));
        if (destructor != NULL)
            destructor = CABI_GetDestructorObject(destructor, 1);
        pair = lalloc(sizeof(ENodeList));
        pair->next = placement;
        if (array_bound != NULL) {
            Type *countType = (Type *)&stunsignedlong;
            countObject = create_temp_object((Type *)&stunsignedlong);
            count = promote(array_bound, countType);
            if ((elementCount = element->size ? type->size / element->size : 0) > 1) {
                ENode *factor = mk_intconst((Type *)&stunsignedlong, elementCount);
                count = makediadicnode(count, factor, EMUL);
                optimizecomm(count);
            }
            countAssignment = makediadicnode(create_objectnode(countObject), count, EASS);
            {
                ENode *product = makediadicnode(create_objectnode(countObject),
                                                mk_intconst((Type *)&stunsignedlong, element->size), EMUL);
                optimizecomm(product);
                allocationSize = makediadicnode(product, mk_intconst((Type *)&stunsignedlong, 8), EADD);
                optimizecomm(allocationSize);
            }
            pair->node = allocationSize;
            array_bound = create_objectnode(countObject);
        } else {
            pair->node = mk_intconst((Type *)&stunsignedlong, type->size + 8);
            elementCount = element->size ? type->size / element->size : 0;
            array_bound = mk_intconst((Type *)&stunsignedlong, elementCount);
        }
        allocation = make_class_member_or_global_call(element, pair, global, 1);
        allocation->rtype = TYPE(pointerType);
        if (cscope_currentfunc != NULL && placement == NULL && copts.delete_exception != 0 &&
            (constructor = FIND_DEALLOCATION_OBJECT(element, 1, global, &withSize)) != NULL) {
            ENode *sizeNode;
            ENode *destructorNode;
            ENode *layoutNode;
            result = lalloc(sizeof(ENode));
            *result = *allocation;
            temporary = create_temp_object((Type *)&void_ptr);
            sizeNode = makediadicnode(create_objectnode(temporary), allocation, EASS);
            result->type = ENEWEXCEPTIONARRAY;
            result->data.argobj.allocationAssignment = sizeNode;
            sizeNode = mk_intconst((Type *)&stunsignedlong, element->size);
            destructorNode = destructor ? create_objectrefnode(destructor) : mk_zero((Type *)&stsignedlong);
            layoutNode = layout ? create_objectrefnode(layout) : mk_zero((Type *)&stsignedlong);
            result->data.argobj.initialization =
                CExpr_FuncCallSix(array_allocation_runtime_function, create_objectnode(temporary), layoutNode,
                                  destructorNode, sizeNode, array_bound, NULL);
            result->data.argobj.initialization =
                makediadicnode(create_objectnode(temporary), result->data.argobj.initialization, EASS);
            result->data.argobj.temporary = temporary;
            result->data.argobj.constructor = constructor;
        } else {
            ENode *sizeNode = mk_intconst_flat((Type *)&stunsignedlong, element->size);
            ENode *destructorNode = destructor ? create_objectrefnode(destructor) : nullnode();
            ENode *layoutNode = layout ? create_objectrefnode(layout) : nullnode();
            result = CExpr_FuncCallSix(array_allocation_runtime_function, allocation, layoutNode, destructorNode,
                                       sizeNode, array_bound, NULL);
        }
        if (countAssignment != NULL)
            result = makecommaexpression(countAssignment, result);
        result->rtype = TYPE(pointerType);
        return result;
    } else {
        pair = lalloc(sizeof(ENodeList));
        pair->next = placement;
        pair->node = mk_intconst((Type *)&stunsignedlong, type->size);
        if (array_bound != NULL) {
            Type *countType = (Type *)&stunsignedlong;
            ENode *countNode = promote(array_bound, countType);
            pair->node = makediadicnode(pair->node, countNode, EMUL);
            optimizecomm(pair->node);
        }
        result = make_class_member_or_global_call(element, pair, global, 1);
        result->rtype = TYPE(pointerType);
        return result;
    }
}
#endif

ENode *scannew(char global)
{
    ENodeList *placement;
    Type *type;
    ENodeList *args;
    ENodeList *initlist;
    ENode *result;
    Object *deleteFunction;
    Object *pointerTemp;
    ENode *objectExpr;
    ENode *constructedExpr;
    ENode *tempExpr;
    ENode *assignment;
    ENode *condition;
    unsigned int tempid;
    Boolean withSize;
#if VERSION >= VERSION_GC_1_3
    UInt32 qual;
    Object *temporary;
    ENode *safeAlloc;
#endif
#if VERSION >= VERSION_GC_1_3
    type = NULL;
    placement = NULL;
    array_bound = NULL;
    tk = CPrepTokenizer_GetNextToken();
#else
    tk = CPrepTokenizer_GetNextToken();
    type = NULL;
    placement = NULL;
    array_bound = NULL;
#endif
    if (tk == '(') {
        tk = CPrepTokenizer_GetNextToken();
        if (!isdeclaration(1, 1, 1, ')')) {
            placement = CExpr_ScanExpressionList(1);
        } else {
            DeclInfo di;
            memclrw(&di, sizeof(di));
            CParser_GetDeclSpecs(&di, 0);
            di.isNewExpression = 1;
            scandeclarator(&di);
            if (di.name)
                CError_ReportError(ERR_ILLEGAL_TYPE);
            array_bound = di.arrayBound;
#if VERSION >= VERSION_GC_1_3
            qual = di.qual;
#endif
            type = di.thetype;
        }
        if (tk != ')')
            CError_ReportError(ERR_RPAREN_EXPECTED);
        else
            tk = CPrepTokenizer_GetNextToken();
    }
    if (!type) {
        if (tk == '(') {
            DeclInfo di;
            tk = CPrepTokenizer_GetNextToken();
            memclrw(&di, sizeof(di));
            CParser_GetDeclSpecs(&di, 0);
            di.isNewExpression = 1;
            scandeclarator(&di);
            if (di.name)
                CError_ReportError(ERR_ILLEGAL_TYPE);
            array_bound = di.arrayBound;
#if VERSION >= VERSION_GC_1_3
            qual = di.qual;
#endif
            type = di.thetype;
            if (tk != ')')
                CError_ReportError(ERR_RPAREN_EXPECTED);
            else
                tk = CPrepTokenizer_GetNextToken();
        } else {
            DeclInfo di;
            memclrw(&di, sizeof(di));
            di.isNewTypeId = 1;
            CParser_GetDeclSpecs(&di, 0);
            parse_pointer_and_array_declarator(&di.thetype, 1);
#if VERSION >= VERSION_GC_1_3
            qual = di.qual;
#endif
            type = di.thetype;
        }
    }
    if (type->type == TYPEARRAY)
#if VERSION >= VERSION_GC_1_3
        return build_array_allocation_expression(type, qual, placement, global);
#else
        return build_array_allocation_expression(type, placement, global);
#endif
    if (type->type == TYPECLASS) {
        if (TYPE_CLASS(type)->sominfo)
            return CSOM_BuildNewObjectInstance(TYPE_CLASS(type));
        if (TYPE_CLASS(type)->objcinfo)
            return CObjCModern_CreateAllocMessage(TYPE_CLASS(type));
    }
#if VERSION >= VERSION_GC_1_3
    if (!CanAllocObject(type) || !CanCreateObject(type))
        return nullnode();
    args = lalloc(sizeof(*args));
    args->next = placement;
    args->node = intconstnode(CABI_GetSizeTType(), type->size);
    result = make_class_member_or_global_call(type, args, global, 0);
    result->rtype = CDecl_NewPointerType(type);
    result->flags |= qual & ENODE_FLAG_QUALS;
    if (tk == '(') {
        tk = CPrepTokenizer_GetNextToken();
        initlist = CExpr_ScanExpressionList(1);
        if (!initlist && type->type != TYPECLASS) {
            initlist = lalloc(sizeof(*initlist));
            memclrw(initlist, sizeof(*initlist));
            initlist->node = do_typecast(nullnode(), type, 0);
        }
        if (tk == ')')
            tk = CPrepTokenizer_GetNextToken();
        else
            CError_ReportError(ERR_RPAREN_EXPECTED);
    } else {
        initlist = NULL;
    }
    if (result->type == EINTCONST)
        return result;
    if (type->type == TYPECLASS && CClass_Constructor(TYPE_CLASS(type)))
        return CExpr_NewClass(TYPE_CLASS(type), result, initlist, placement, global);
    if (initlist) {
        if (initlist->next) {
            CError_ReportError(ERR_ILLEGAL_INITIALIZATION);
            return nullnode();
        }
        safeAlloc = CExpr_NewExceptionSafeAlloc(type, result, placement, 0, global, &temporary);
        if (safeAlloc) {
            objectExpr = makemonadicnode(create_objectnode(temporary), EINDIRECT);
            objectExpr->rtype = type;
            objectExpr->flags = initlist->node->flags & ENODE_FLAG_QUALS;
            return CExpr_NewExceptionSafeInit(
                safeAlloc,
                makediadicnode(objectExpr, CExpr_AssignmentPromotion(initlist->node, type, safeAlloc->flags, 1), EASS));
        } else {
            tempExpr = CExpr_GetETEMPCopy(result);
            objectExpr = makemonadicnode(tempExpr, EINDIRECT);
            objectExpr->rtype = type;
            objectExpr->flags = initlist->node->flags & ENODE_FLAG_QUALS;
            assignment =
                makediadicnode(objectExpr, CExpr_AssignmentPromotion(initlist->node, type, objectExpr->flags, 1), EASS);
            condition = CExpr_NewENode(ECOND);
            condition->cost = 4;
            condition->rtype = &stvoid;
            condition->data.cond.cond = result;
            condition->data.cond.expr1 = assignment;
            condition->data.cond.expr2 = nullnode();
            condition = makecommaexpression(condition, tempExpr);
            condition->rtype = tempExpr->rtype;
            condition->flags = tempExpr->flags;
            return condition;
        }
    }
    return result;
#else
    if (!CanAllocObject(type) || !CanCreateObject(type))
        return nullnode();
    args = lalloc(sizeof(*args));
    args->next = placement;
    args->node = mk_intconst((Type *)&stunsignedlong, type->size);
    result = make_class_member_or_global_call(type, args, global, 0);
    result->rtype = CDecl_NewPointerType(type);
    if (tk == '(') {
        tk = CPrepTokenizer_GetNextToken();
        initlist = CExpr_ScanExpressionList(1);
        if (!initlist && type->type != TYPECLASS) {
            initlist = lalloc(sizeof(*initlist));
            memclrw(initlist, sizeof(*initlist));
            initlist->node = do_typecast(nullnode(), type, 0);
        }
        if (tk == ')')
            tk = CPrepTokenizer_GetNextToken();
        else
            CError_ReportError(ERR_RPAREN_EXPECTED);
    } else
        initlist = NULL;
    if (type->type == TYPECLASS && CClass_Constructor(TYPE_CLASS(type))) {
        if (!placement && !global && CABI_ConstructorCallsNew(TYPE_CLASS(type))) {
            objectExpr = mk_zero((Type *)&stsignedlong);
            objectExpr->rtype = CDecl_NewPointerType(type);
            return CExpr_ConstructObject(type, objectExpr, initlist, 0, 1, 1, 1, 1);
        }
        if (cscope_currentfunc && !placement && copts.delete_exception &&
            (deleteFunction = FIND_DEALLOCATION_OBJECT(type, 0, global, &withSize)) != NULL) {
            constructedExpr = lalloc(sizeof(*constructedExpr));
            *constructedExpr = *result;
            pointerTemp = create_temp_object((Type *)&void_ptr);
            assignment = makediadicnode(create_objectnode(pointerTemp), result, EASS);
            constructedExpr->type = ENEWEXCEPTION;
            constructedExpr->data.newexception.initexpr = assignment;
            constructedExpr->data.newexception.tryexpr =
                CExpr_ConstructObject(type, create_objectnode(pointerTemp), initlist, 0, 1, 1, 1, 1);
            constructedExpr->data.newexception.pointertemp = pointerTemp;
            constructedExpr->data.newexception.deletefunc = deleteFunction;
        } else {
            objectExpr = lalloc(sizeof(*objectExpr));
            *objectExpr = *result;
            objectExpr->type = EPRECOMP;
            tempid = CParser_GetUniqueID();
            objectExpr->data.longval = tempid;
            constructedExpr = lalloc(sizeof(*constructedExpr));
            *constructedExpr = *result;
            constructedExpr->type = ENULLCHECK;
            constructedExpr->cost = 4;
            constructedExpr->data.precomp.label = result;
            constructedExpr->data.precomp.expression = CExpr_ConstructObject(type, objectExpr, initlist, 0, 1, 1, 1, 1);
            constructedExpr->data.precomp.labelId = objectExpr->data.longval;
        }
        return constructedExpr;
    }
    if (initlist) {
        if (initlist->next) {
            CError_ReportError(ERR_ILLEGAL_INITIALIZATION);
            return nullnode();
        }
        tempExpr = CExpr_GetETEMPCopy(result);
        objectExpr = makemonadicnode(tempExpr, EINDIRECT);
        objectExpr->rtype = type;
        objectExpr->flags = initlist->node->flags & 3;
        assignment =
            makediadicnode(objectExpr, oldassignmentpromotion(initlist->node, type, objectExpr->flags, 1), EASS);
        condition = lalloc(sizeof(*condition));
        memclrw(condition, sizeof(*condition));
        condition->type = ECOND;
        condition->cost = 4;
        condition->rtype = &stvoid;
        condition->data.cond.cond = result;
        condition->data.cond.expr1 = assignment;
        condition->data.cond.expr2 = nullnode();
        constructedExpr = makecommaexpression(condition, tempExpr);
        constructedExpr->rtype = tempExpr->rtype;
        constructedExpr->flags = tempExpr->flags;
        return constructedExpr;
    }
    return result;
#endif
}

static ENode *mk_intconst_flat(Type *type, SInt32 value)
{
    ENode *node = lalloc(sizeof(ENode));
    memclrw(node, sizeof(ENode));
    node->type = EINTCONST;
    node->rtype = type;
    {
        CInt64 *p = &node->data.intval;
        p->lo = value;
        p->hi = value < 0 ? -1 : 0;
    }
    return node;
}

static ENode *mk_zero(Type *type)
{
    return mk_intconst0(type);
}

static ENode *mk_intconst(Type *type, SInt32 value)
{
    ENode *node = mk_intconst0(type);
    {
        CInt64 *p = &node->data.intval;
        p->lo = value;
        p->hi = value < 0 ? -1 : 0;
    }
    return node;
}

static ENode *mk_intconst0(Type *type)
{
    ENode *node = lalloc(sizeof(ENode));
    memclrw(node, sizeof(ENode));
    node->type = EINTCONST;
    node->rtype = type;
    return node;
}

#if VERSION >= VERSION_GC_1_3
ENode *make_call_with_optional_size_arg(Object *func, ENode *arg, Type *argtype, Boolean includeSize)
#else
ENode *make_call_with_optional_size_arg(Object *func, ENode *arg, Type *argtype)
#endif
{
    ENode *call;
    ENode *fnref;
    ENodeList *args;
    ENode *sizearg;

    call = lalloc(sizeof(ENode));
    call->type = EFUNCCALL;
    call->cost = 4;
    call->flags = 0;
    call->rtype = &stvoid;

#if VERSION >= VERSION_GC_1_3
    fnref = create_objectrefnode(func);
#else
    if (data_00587fd8 != NULL && data_00587fd8(0, func) == 0) {
        fnref = intconstnode((Type *)&void_ptr, 0);
    } else if (func->sclass == TK_TYPEDEF) {
        CError_ReportError(ERR_EXPRESSION_SYNTAX_ERROR);
        fnref = intconstnode((Type *)&void_ptr, 0);
    } else {
        fnref = lalloc(sizeof(ENode));
        memclrw(fnref, sizeof(ENode));
        fnref->type = EOBJREF;
        fnref->data.addr.objref = func;
        fnref->rtype = CDecl_NewPointerType(func->type);
        if (func->type->type != TYPEFUNC) {
            fnref->flags = func->qual & Q_CV;
        }
        func->flags |= 1;
    }
#endif

    call->data.funccall.funcref = fnref;
    call->data.funccall.functype = TYPE_FUNC(func->type);
    func->flags |= 1;
    args = lalloc(sizeof(ENodeList));
    args->node = arg;
    call->data.funccall.args = args;
#if VERSION >= VERSION_GC_1_3
    if (includeSize) {
#else
    if (TYPE_FUNC(func->type)->args != NULL && TYPE_FUNC(func->type)->args->next != NULL) {
#endif
        CInt64 *sizevalue;
        SInt32 size;
        args->next = lalloc(sizeof(ENodeList));
        sizearg = lalloc(sizeof(ENode));
        memclrw(sizearg, sizeof(ENode));
        sizearg->type = EINTCONST;
        sizearg->rtype = (Type *)&stsignedlong;
        args->next->node = sizearg;
        size = argtype->size;
        sizevalue = &args->next->node->data.intval;
        sizevalue->lo = size;
        sizevalue->hi = (size < 0) ? -1 : 0;
        args->next->node->rtype = CABI_GetSizeTType();
        args->next->next = NULL;
    } else {
        args->next = NULL;
    }

    return call;
}

ENode *build_destructor_aware_call(ENode *expression, Type *type, Boolean skipLookup)
{
#if VERSION >= VERSION_GC_1_3
    Object *node;
    Object *dtor;
    Boolean withSize;
    ENode *tmp;
    SInt32 precompid;
    ENode *result;

    node = FIND_DEALLOCATION_OBJECT(type, 1, skipLookup, &withSize);
    if (type->type != TYPECLASS || CClass_IsPODClass(TYPE_CLASS(type)))
        return make_call_with_optional_size_arg(node, expression, type, withSize);

    dtor = CClass_Destructor(TYPE_CLASS(type));
    if (dtor != NULL || withSize) {
        if (node->nspace == cscope_root && !withSize)
            return funccallexpr(destructor_aware_call_rtfunc, expression,
                                dtor ? create_objectrefnode(dtor) : nullnode(), NULL, NULL);
        return funccallexpr(destructor_aware_call_func, expression, dtor ? create_objectrefnode(dtor) : nullnode(),
                            create_objectrefnode(node), intconstnode((Type *)&stsignedshort, withSize));
    }

    tmp = lalloc(sizeof(ENode));
    *tmp = *expression;
    tmp->type = EPRECOMP;
    tmp->data.longval = precompid = CParser_GetUniqueID();
    tmp = make_call_with_optional_size_arg(node, makediadicnode(tmp, intconstnode(CABI_GetSizeTType(), 16), ESUB), type,
                                           0);

    result = CExpr_NewENode(ENULLCHECK);
    result->rtype = &stvoid;
    result->cost = 4;
    result->data.precomp.label = expression;
    result->data.precomp.expression = tmp;
    result->data.precomp.labelId = precompid;
    return result;
#else
    Object *dtor;
    Object *node;
    Boolean needsCleanup;
    NameSpaceName *operatorName;
    Boolean withSize;

    node = FIND_DEALLOCATION_OBJECT(type, 1, skipLookup, &withSize);
    if (type->type == TYPECLASS) {
        dtor = CClass_Destructor(TYPE_CLASS(type));
        if (dtor != NULL) {
            dtor = CABI_GetDestructorObject(dtor, 1);
            dtor->flags |= OBJECT_USED;
            needsCleanup = 1;
        } else if (CClass_Constructor(TYPE_CLASS(type)) != NULL) {
            needsCleanup = 1;
        } else {
            dtor = NULL;
            needsCleanup = 0;
        }
    } else {
        dtor = NULL;
        needsCleanup = 0;
    }
    if (needsCleanup) {
        operatorName = data_00587e64;
        if (node != (Object *)operatorName->first.object) {
            expression = funccallexpr(destructor_aware_call_func, expression,
                                      dtor ? create_objectrefnode(dtor) : nullnode(), NULL, NULL);
            return funccallexpr(node, expression, NULL, NULL, NULL);
        } else {
            return funccallexpr(destructor_aware_call_rtfunc, expression,
                                dtor ? create_objectrefnode(dtor) : nullnode(), NULL, NULL);
        }
    }
    return MAKE_DELETE_CALL(node, expression, type, withSize);
#endif
}

struct ENode *scandelete(char mode)
{
    ENode *expr;
    Object *objectOrType;
    char hasReference;
    unsigned char isArray;
    Type *conversionType;
    ENode *originalExpr;
    SInt32 referenceExpr;
    Boolean withSize;
    ENode *objectExpr;
    ConversionIterator frame;
    ENode *destructorCall;
    BClassList typeContext;
    ENode *result;
    Object *constructor;
#if VERSION >= VERSION_GC_1_3
    UInt32 conversionQual;
#endif
    Type *target;
    ENode *call;

    tk = CPrepTokenizer_GetNextToken();
    if (tk == '[') {
        tk = CPrepTokenizer_GetNextToken();
        if (tk != ']') {
            CError_ReportError(ERR_RBRACKET_EXPECTED);
        } else {
            tk = CPrepTokenizer_GetNextToken();
        }
        isArray = 1;
    } else {
        isArray = 0;
    }
    expr = cast_expression();
    if (expr->rtype->type != TYPEPOINTER) {
#if VERSION >= VERSION_GC_1_3
        if (expr->rtype->type == TYPECLASS) {
            conversionType = NULL;
            InitLookup(&frame, TYPE_CLASS(expr->rtype));
            while ((objectOrType = CExpr_ConversionIteratorNext(&frame)) != NULL) {
                TypeFunc *owner = TYPE_FUNC(objectOrType->type);
                if (owner->functype->type == TYPEPOINTER) {
                    if (conversionType != NULL) {
                        CError_ReportError(ERR_AMBIGUOUS_ACCESS_OVERLOADED_FUNCTION);
                        break;
                    }
                    conversionType = owner->functype;
                    conversionQual = owner->qual;
                }
            }
            if (conversionType != NULL) {
                if (copts.old_argmatch == 0) {
                    expr = CExpr_Convert(expr, conversionType, conversionQual, 1, 1);
                } else if (user_assign_check(expr, conversionType, conversionQual, 1, 0, 1) != 0) {
                    expr = converted_expr;
                }
            }
        }
#else
        if (expr->rtype->type == TYPECLASS) {
            TypeClass *conversionClass;
            conversionType = NULL;
            conversionClass = TYPE_CLASS(target = expr->rtype);
            memclrw(&frame, sizeof(frame));
            if ((TYPE_CLASS(target)->flags & CLASS_IS_CONVERTIBLE) != 0) {
                frame.myconiter.tclass = conversionClass;
                frame.coniter = &frame.myconiter;
                build_convertible_bases_tree(&frame.myconiter);
                CScope_InitObjectIterator(&frame.objiter, conversionClass->nspace);
            }
            {
                TypeFunc *owner;
                Object *candidate;
                while ((candidate = CExpr_ConversionIteratorNext(&frame)) != NULL) {
                    owner = TYPE_FUNC(candidate->type);
                    if (TYPE_FUNC(candidate->type)->functype->type == TYPEPOINTER) {
                        if (conversionType != NULL) {
                            CError_ReportError(ERR_AMBIGUOUS_ACCESS_OVERLOADED_FUNCTION);
                            break;
                        }
                        conversionType = owner->functype;
                    }
                }
            }
            if (conversionType != NULL && user_assign_check(expr, conversionType, 0, 1, 0, 1) != 0) {
                expr = converted_expr;
            }
        }
#endif
        if (expr->rtype->type != TYPEPOINTER) {
            CError_ReportError(ERR_ILLEGAL_TYPE);
            expr = nullnode();
            return expr;
        }
    }
    target = TYPE_POINTER(expr->rtype)->target;
    if (target->size == 0) {
        CDecl_CompleteType(target);
    }
    if ((target->type == TYPEARRAY) && !isArray) {
        CError_ReportError(ERR_ILLEGAL_TYPE);
    }
    if (isArray) {
        while (target->type == TYPEARRAY) {
            target = TYPE_POINTER(target)->target;
        }
        return build_destructor_aware_call(expr, target, mode);
    }
    if (copts.objective_c != 0 && CObjC_IsIdOrSelType(expr->rtype) != 0) {
        return CObjCModern_MakeDeallocMessage(NULL, expr);
    }
    if (target->type != TYPECLASS) {
        objectOrType = FIND_DEALLOCATION_OBJECT(target, 0, mode, &withSize);
        CClass_CheckObjectAccess(NULL, objectOrType);
        return MAKE_DELETE_CALL(objectOrType, expr, target, withSize);
    }
    if (TYPE_CLASS(target)->sominfo != NULL) {
        return CSOM_CallReleaseObjectReference(TYPE_CLASS(target), expr);
    }
    if (TYPE_CLASS(target)->objcinfo != NULL) {
        return CObjCModern_MakeDeallocMessage(TYPE_CLASS(target), expr);
    }
    if ((TYPE_CLASS(target)->flags & CLASS_COMPLETED) == 0 && copts.extended_errorcheck != 0) {
        CError_Warning(ERR_ILLEGAL_USE_INCOMPLETE_STRUCT_UNION_CLASS, TYPE_CLASS(target), 0);
    }
    objectOrType = FIND_DEALLOCATION_OBJECT(target, 0, mode, &withSize);
    CClass_CheckObjectAccess(NULL, objectOrType);
    constructor = CClass_Destructor(TYPE_CLASS(target));
    if (constructor == NULL) {
        return MAKE_DELETE_CALL(objectOrType, expr, target, withSize);
    }
    typeContext.next = NULL;
    typeContext.type = target;
    CClass_CheckObjectAccess(&typeContext, constructor);
    call = lalloc(sizeof(*call));
    call->type = EFUNCCALL;
    call->cost = 4;
    call->flags = 0;
    call->rtype = &stvoid;
    if (constructor->datatype == DVFUNC) {
        originalExpr = expr;
        expr = lalloc(sizeof(*originalExpr));
        *expr = *originalExpr;
        expr->type = EPRECOMP;
        referenceExpr = CParser_GetUniqueID();
        expr->data.longval = referenceExpr;
        hasReference = TRUE;
    } else {
        hasReference = FALSE;
    }
    if (mode == 0) {
        result = CABI_DestroyObject(constructor, expr, 2, 0, 1);
    } else {
#if VERSION >= VERSION_GC_1_3
        CError_ASSERT(5683, !withSize);
        result = CABI_DestroyObject(constructor, expr, 2, 0, 0);
        result->rtype = (Type *)&void_ptr;
        result = funccallexpr(objectOrType, result, NULL, NULL, NULL);
        objectOrType->flags |= OBJECT_USED;
#else
        destructorCall = CABI_DestroyObject(constructor, expr, 2, 0, 0);
        destructorCall->rtype = (Type *)&void_ptr;
        result = lalloc(sizeof(*result));
        result->type = EFUNCCALL;
        result->cost = 4;
        result->flags = 0;
        result->rtype = &stvoid;
        result->data.funccall.args = lalloc(sizeof(*result->data.funccall.args));
        result->data.funccall.args->next = NULL;
        result->data.funccall.args->node = destructorCall;
        if (data_00587fd8 != NULL && (*data_00587fd8)(0, objectOrType) == 0) {
            objectExpr = lalloc(sizeof(*objectExpr));
            memclrw(objectExpr, sizeof(*objectExpr));
            objectExpr->type = EINTCONST;
            objectExpr->rtype = (Type *)&void_ptr;
            {
                CInt64 *operands = &objectExpr->data.intval;
                operands->lo = 0;
                operands->hi = 0;
            }
        } else {
            if (objectOrType->sclass == TK_TYPEDEF) {
                CError_ReportError(ERR_EXPRESSION_SYNTAX_ERROR);
                objectExpr = lalloc(sizeof(*objectExpr));
                memclrw(objectExpr, sizeof(*objectExpr));
                objectExpr->type = EINTCONST;
                objectExpr->rtype = (Type *)&void_ptr;
                {
                    CInt64 *operands = &objectExpr->data.intval;
                    operands->lo = 0;
                    operands->hi = 0;
                }
            } else {
                objectExpr = lalloc(sizeof(*objectExpr));
                memclrw(objectExpr, sizeof(*objectExpr));
                objectExpr->type = EOBJREF;
                objectExpr->data.objref = objectOrType;
                {
                    Type *pointerType = CDecl_NewPointerType(objectOrType->type);
                    objectExpr->rtype = pointerType;
                }
                if (objectOrType->type->type != TYPEFUNC) {
                    objectExpr->flags = objectOrType->qual & Q_CV;
                }
                objectOrType->flags |= 1;
            }
        }
        result->data.diadic.left = objectExpr;
        result->data.funccall.functype = TYPE_FUNC(objectOrType->type);
        objectOrType->flags |= 1;
#endif
    }
    if (hasReference) {
        call = lalloc(sizeof(*call));
        call->type = ENULLCHECK;
        call->rtype = &stvoid;
        call->cost = 4;
        call->flags = 0;
        call->data.diadic.left = originalExpr;
        call->data.diadic.right = result;
        call->data.precomp.labelId = referenceExpr;
        return call;
    }
    return result;
}
