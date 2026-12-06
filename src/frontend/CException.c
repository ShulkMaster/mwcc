#define CERROR_FILE "CException.c"
#include "compiler/common.h"
#include "compiler/CException.h"
#include "compiler/enode.h"
#include "compiler/objects.h"
#include "compiler/scopes.h"
#include "compiler/types.h"
#include "compiler/CABI.h"
#include "compiler/CClass.h"
#include "compiler/CDecl.h"
#include "compiler/CError.h"
#include "compiler/CExpr.h"
#include "compiler/CExpr2.h"
#include "compiler/CFunc.h"
#include "compiler/CInit.h"
#include "compiler/CMachine.h"
#include "compiler/CMangler.h"
#include "compiler/CPrepTokenizer.h"
#include "compiler/CodeGen.h"
#include "compiler/CompilerTools.h"
#include <string.h>
#include <stdio.h>

struct Object *throw_func;
struct ECacheNode *cached_objects;
Type exception_temp_object_type;
SInt8 cexcept_magic;
UInt8 exception_cleanup_registered;

#pragma options align = mac68k
static UInt8 data_00581c30;
static struct TemporaryObject *temporary_object_list;
static struct Statement *data_00581c36;
static struct ExceptionAction *currentDobjstack;
static struct ExceptionAction *current_dobjstack;
#if VERSION >= VERSION_GC_2_7
static Boolean cexcept_serialize;
static Boolean cexcept_hastrycatch;
static Boolean cexcept_expandtrycatch;
#endif
#pragma options align = reset

#if VERSION < VERSION_GC_2_7
static inline Boolean CException_HasThrow(Statement *s)
{
    data_00581c30 = 0;
    for (; s != NULL; s = s->next) {
        switch (s->type) {
            case ST_RETURN:
                if (s->expr == NULL)
                    break;
            case ST_EXPRESSION:
            case ST_SWITCH:
            case ST_IFGOTO:
            case ST_IFNGOTO:
            case ST_BEGINCATCH:
            case ST_ENDCATCH:
            case ST_ENDCATCHDTOR:
            case ST_GOTOEXPR:
                CExpr_SearchExprTree(s->expr, fn_004e0b20, 2, 0x36, 0x37);
                if (data_00581c30 != 0)
                    return 1;
                break;
            case ST_NOP:
            case ST_LABEL:
            case ST_GOTO:
            case ST_ASM:
                break;
            default:
                CError_FATAL(2414);
        }
    }
    return 0;
}

#endif

static inline void reverse_one(ENodeList **arr, SInt32 i, ENodeList *found)
{
    if (arr[i] == found)
        return;
    {
        ENode *result = rewrite_expr_temporaries(arr[i]->node);
        arr[i]->node = result;
    }
}

static Statement *InsertPrevStatement(int type)
{
    Statement *stmt = CFunc_InsertAfterStatement(type, data_00581c36);
    stmt->sourceoffset = stmt->next->sourceoffset;
#if VERSION >= VERSION_GC_2_7
    stmt->sourcefilepath = stmt->next->sourcefilepath;
#endif
    stmt->dobjstack = currentDobjstack;
    return stmt;
}

static inline Object *findTemporaryObject(SInt32 uniqueID, ENode *temporaryExpr)
{
    ECacheNode *cached;
    for (cached = cached_objects; cached != NULL; cached = cached->next) {
        if (cached->key == uniqueID)
            return cached->obj;
    }
    cached = galloc(sizeof(ECacheNode));
    cached->next = cached_objects;
    cached_objects = cached;
    cached->key = uniqueID;
    cached->obj = create_temp_object(temporaryExpr->data.temp.type);
    return cached->obj;
}

static TemporaryObject *CException_NewTypeNode(void)
{
    TemporaryObject *t = lalloc(sizeof(TemporaryObject));
    t->next = temporary_object_list;
    temporary_object_list = t;
    return t;
}

static ExceptionAction *CException_NewStmtNode(void)
{
    ExceptionAction *s = lalloc(sizeof(ExceptionAction));
    s->next = currentDobjstack;
    currentDobjstack = s;
    return s;
}

static ExceptionAction *CException_CopyStmtNode(void)
{
    ExceptionAction *s = lalloc(sizeof(ExceptionAction));
    *s = *currentDobjstack;
    s->next = current_dobjstack;
    current_dobjstack = s;
    return s;
}

static inline Object *CException_CachedObject(ENode *node)
{
    SInt32 key;
    if ((key = node->data.temp.uniqueid)) {
        ECacheNode *cache = cached_objects;
        while (cache) {
            if (cache->key == key)
                return cache->obj;
            cache = cache->next;
        }
        cache = (ECacheNode *)galloc(sizeof(ECacheNode));
        cache->next = cached_objects;
        cached_objects = cache;
        cache->key = key;
        cache->obj = create_temp_object(node->data.temp.type);
        return cache->obj;
    }
    return create_temp_object(node->data.temp.type);
}

static inline SInt32 object_statement(Object *o)
{
    Statement *n = CFunc_AppendStatement(0xc);
    n->expr = create_objectrefnode(o);
    return (SInt32)n;
}

static inline void finish_label(CLabel *p)
{
    Statement *n = CFunc_AppendStatement(2);
    n->label = p;
    p->stmt = (Statement *)n;
}

static Boolean CException_IsClassType(Type *ty)
{
    if (ty != NULL) {
        if (ty->type == TYPECLASS) {
            if (CClass_Destructor((TypeClass *)ty) != NULL)
                return 1;
            return 0;
        }
        if (ty->type == TYPEPOINTER) {
            if ((TYPE_POINTER(ty)->qual & Q_REFERENCE) != 0 && TPTR_TARGET(ty)->type == TYPECLASS)
                return 1;
            return 0;
        }
        return 0;
    }
    return 1;
}

static Statement *CExcept_DestroyLocal(ExceptionAction *action, Statement *statement, Object *object, Object *dtor,
                                       SInt32 offset)
{
    ENode *expr;

    expr = create_objectrefnode(object);
    if (offset != 0)
        expr = makediadicnode(expr, intconstnode((Type *)&stunsignedlong, offset), EADD);
    expr = CABI_DestroyObject(dtor, expr, 1, 1, 0);
#if VERSION >= VERSION_GC_2_7
    CError_ASSERT(687, expr->type == EFUNCCALL && expr->data.funccall.funcref->type == EOBJREF);
#else
    CError_ASSERT(609, expr->type == EFUNCCALL && expr->data.funccall.funcref->type == EOBJREF);
#endif
    if (expr->data.funccall.funcref->data.objref->datatype == DVFUNC)
        expr->data.funccall.funcref->flags |= ENODE_FLAG_80;
    statement = CFunc_InsertAfterStatement(ST_EXPRESSION, statement);
    statement->expr = expr;
    statement->dobjstack = action->next;
    return statement;
}

static Object *CException_StdType(void *name)
{
    NameResult lookup;
    NameSpaceObjectList *obj;
    Object *type;
    obj = CScope_FindObjectList(&lookup, GetHashNameNode(name));
    if (obj == NULL || (type = (Object *)obj->object)->otype != 5 || type->datatype != DLOCAL) {
#if VERSION >= VERSION_GC_2_7
        CError_FATAL(580);
#else
        CError_FATAL(502);
#endif
        type = NULL;
    }
    return type;
}

void CExcept_Setup(void)
{
    cexcept_dobjstack = NULL;
#if VERSION >= VERSION_GC_2_7
    cached_objects = NULL;
#endif
    exception_cleanup_registered = 0U;
    cexcept_magic = 0U;
    return;
}

void CExcept_CheckStackRefs(ExceptionAction *node)
{
    while (node != NULL) {
        switch (node->kind) {
            case EAT_DESTROYLOCAL:
                fn_0050f240(node->data.local.dtor);
                break;
            case EAT_DESTROYLOCALCOND:
                fn_0050f240(node->data.types.type[2]);
                break;
            case EAT_DESTROYLOCALOFFSET:
                fn_0050f240(node->data.local.dtor);
                break;
            case EAT_DESTROYLOCALPOINTER:
                fn_0050f240(node->data.local_pointer.dtor);
                break;
            case EAT_DESTROYLOCALARRAY:
                fn_0050f240(node->data.member_array.dtor);
                break;
            case 6:
                fn_0050f240(node->data.types.type[2]);
                break;
            case EAT_DESTROYMEMBER:
            case EAT_DESTROYBASE:
                fn_0050f240(node->data.member.dtor);
                break;
            case EAT_DESTROYMEMBERCOND:
                fn_0050f240(node->data.types.type[2]);
                break;
            case EAT_DESTROYMEMBERARRAY:
                fn_0050f240(node->data.member_array.dtor);
                break;
            case EAT_DELETEPOINTER:
            case EAT_DELETELOCALPOINTER:
                fn_0050f240(node->data.pair.second);
                break;
            case EAT_DELETEPOINTERCOND:
                fn_0050f240(node->data.delete_pointer.deletefunc);
                break;
            case EAT_CATCHBLOCK:
            case EAT_ACTIVECATCHBLOCK:
            case EAT_SPECIFICATION:
            case EAT_TERMINATE:
                break;
            default:
#if VERSION >= VERSION_GC_2_7
                CError_FATAL(192);
#else
                CError_FATAL(131);
#endif
                break;
        }
        node = node->next;
    }
}

void CExcept_CompareSpecifications(ExceptSpecList *firstSpecs, ExceptSpecList *secondSpecs)
{
    ExceptSpecList *firstCursor;
    ExceptSpecList *secondCursor;
    ExceptSpecList *spec;
    ExceptSpecList *match;

    for (firstCursor = firstSpecs, secondCursor = secondSpecs;;) {
        if (firstCursor == NULL) {
            if (secondCursor == NULL) {
                break;
            }
            CError_ReportError(ERR_EXCEPTION_SPECIFICATION_LIST_MISMATCH);
            return;
        }
        if (secondCursor == NULL) {
            CError_ReportError(ERR_EXCEPTION_SPECIFICATION_LIST_MISMATCH);
            return;
        }
        firstCursor = firstCursor->next;
        secondCursor = secondCursor->next;
    }
    if (firstSpecs->type == NULL) {
        if (secondSpecs->type != NULL) {
            CError_ReportError(ERR_EXCEPTION_SPECIFICATION_LIST_MISMATCH);
        }
        return;
    }
    if (secondSpecs->type == NULL) {
        CError_ReportError(ERR_EXCEPTION_SPECIFICATION_LIST_MISMATCH);
        return;
    }
    for (spec = firstSpecs; spec != NULL; spec = spec->next) {
        for (match = secondSpecs; match != NULL; match = match->next) {
            if (iscpp_typeequal(spec->type, match->type) != 0 && spec->qual == match->qual) {
                break;
            }
        }
        if (match == NULL) {
            CError_ReportError(ERR_EXCEPTION_SPECIFICATION_LIST_MISMATCH);
            return;
        }
    }
}

Boolean CExcept_ActionCompare(ExceptionAction *left, ExceptionAction *right)
{
    if (left->kind == right->kind) {
        switch (left->kind) {
            case EAT_DESTROYLOCAL:
                return left->data.local.object == right->data.local.object;
            case EAT_DESTROYLOCALCOND:
                return left->data.local_cond.object == right->data.local_cond.object;
            case EAT_DESTROYLOCALOFFSET:
                return left->data.local.object == right->data.local.object &&
                       left->data.local.offset == right->data.local.offset;
            case EAT_DESTROYLOCALPOINTER:
                return left->data.local.object == right->data.local.object;
            case EAT_DESTROYLOCALARRAY:
                return left->data.member_array.objectptr == right->data.member_array.objectptr;
            case 6:
                return left->data.types.type[0] == right->data.types.type[0];
            case EAT_DESTROYMEMBER:
            case EAT_DESTROYBASE:
                return left->data.member.objectptr == right->data.member.objectptr &&
                       left->data.member.offset == right->data.member.offset;
            case EAT_DESTROYMEMBERCOND:
                return left->data.member_cond.objectptr == right->data.member_cond.objectptr &&
                       left->data.member_cond.offset == right->data.member_cond.offset;
            case EAT_DESTROYMEMBERARRAY:
                return left->data.member_array.objectptr == right->data.member_array.objectptr &&
                       left->data.member_array.offset == right->data.member_array.offset;
            case EAT_DELETEPOINTER:
            case EAT_DELETELOCALPOINTER:
                return left->data.pair.first == right->data.pair.first &&
                       left->data.pair.second == right->data.pair.second;
            case EAT_DELETEPOINTERCOND:
                return left->data.delete_pointer_cond.cond == right->data.delete_pointer_cond.cond;
            case EAT_CATCHBLOCK:
                return left->data.catch_block.label == right->data.catch_block.label;
            case EAT_ACTIVECATCHBLOCK:
                return left->data.active_catch.info == right->data.active_catch.info;
            case EAT_TERMINATE:
                return 1;
            case EAT_SPECIFICATION:
                return left->data.specification.ids == right->data.specification.ids;
            default:
#if VERSION >= VERSION_GC_2_7
                CError_FATAL(314);
#else
                CError_FATAL(253);
#endif
        }
    }
    return 0;
}

unsigned char CExcept_ActionNeedsDestruction(ExceptionAction *entry)
{
    unsigned char result;
    switch (entry->kind) {
        case EAT_CATCHBLOCK:
            result = 0;
            return result;
        case EAT_DESTROYLOCAL:
        case EAT_DESTROYLOCALOFFSET:
        case EAT_DESTROYLOCALARRAY:
        case EAT_DELETELOCALPOINTER:
        case EAT_ACTIVECATCHBLOCK:
            result = 1;
            return result;
        case 0:
        case EAT_DESTROYMEMBER:
        case EAT_DESTROYMEMBERCOND:
        case EAT_DESTROYMEMBERARRAY:
        case EAT_DESTROYBASE:
            break;
        default:
#if VERSION >= VERSION_GC_2_7
            CError_FATAL(363);
#else
            CError_FATAL(302);
#endif
            break;
    }
    result = 0;
    return result;
}

ENode *CExcept_RegisterDestructorObject(Object *obj, SInt32 value, Object *dtorobj, int flag)
{
    ExceptionAction *rec;
    Object *dtor;
    ENode *result;

    rec = lalloc(sizeof(ExceptionAction));
    memclrw(rec, sizeof(ExceptionAction));
    rec->next = cexcept_dobjstack;
    cexcept_dobjstack = rec;
    result = create_objectrefnode(obj);
    dtorobj = CABI_GetDestructorObject(dtorobj, 1);
    if (value == 0) {
        rec->kind = EAT_DESTROYLOCAL;
        rec->data.local.object = obj;
        rec->data.local.dtor = dtorobj;
    } else {
        rec->kind = EAT_DESTROYLOCALOFFSET;
        rec->data.local.object = obj;
        rec->data.local.dtor = dtorobj;
        rec->data.local.offset = value;
        result = makediadicnode(result, intconstnode(TYPE(&stunsignedlong), value), EADD);
    }
    exception_cleanup_registered = 1;
    return result;
}

void CExcept_RegisterLocalArray(Statement *unused, Object *context, Object *destructor, SInt32 offset, SInt32 count)
{
    ExceptionAction *entry;

    entry = lalloc(sizeof(*entry));
    memclrw(entry, sizeof(*entry));
    entry->next = cexcept_dobjstack;
    cexcept_dobjstack = entry;
    destructor = CABI_GetDestructorObject(destructor, 1);
    entry->kind = EAT_DESTROYLOCALARRAY;
    entry->data.member_array.objectptr = context;
    entry->data.member_array.dtor = destructor;
    entry->data.member_array.offset = offset;
    entry->data.member_array.count = count;
    exception_cleanup_registered = 1;
}

void CExcept_RegisterDeleteObject(Statement *expr, Object *first, Object *second)
{
    ExceptionAction *record;
    record = lalloc(30U);
    memclrw(record, 30U);
    record->next = cexcept_dobjstack;
    cexcept_dobjstack = record;
    record->kind = EAT_DELETELOCALPOINTER;
    record->data.pair.first = first;
    record->data.pair.second = second;
    exception_cleanup_registered = 1U;
}

void insert_exception_action(Statement *stmt, ExceptionAction *action)
{
#if VERSION >= VERSION_GC_2_7
    ExceptionAction *catchScan;
#endif
    ExceptionAction *act;
    ExceptionAction *scan;

    for (act = (ExceptionAction *)stmt->dobjstack; act; act = act->next) {
        switch (act->kind) {
            case EAT_DESTROYMEMBER:
            case EAT_DESTROYMEMBERCOND:
            case EAT_DESTROYMEMBERARRAY:
            case EAT_SPECIFICATION:
            case EAT_DESTROYBASE:
                break;
#if VERSION >= VERSION_GC_2_7
            case EAT_CATCHBLOCK:
                catchScan = act;
                for (;;) {
                    if (catchScan->next == NULL)
                        break;
                    catchScan = catchScan->next;
                    if (catchScan->kind != EAT_CATCHBLOCK)
                        CError_FATAL(481);
                }
                break;
#endif
            default:
                continue;
        }
        break;
    }
    if (!act) {
        for (; stmt; stmt = stmt->next) {
            if ((scan = (ExceptionAction *)stmt->dobjstack)) {
                for (;;) {
                    if (scan == action)
                        break;
                    if (!scan->next) {
                        scan->next = action;
                        break;
                    }
                    scan = scan->next;
                }
            } else {
                stmt->dobjstack = (ExceptionAction *)action;
            }
        }
    } else {
        action->next = act;
        for (; stmt; stmt = stmt->next) {
            if ((scan = (ExceptionAction *)stmt->dobjstack) != act) {
                for (;;) {
                    if (scan == action)
                        break;
                    if (scan->next == act) {
                        scan->next = action;
                        break;
                    }
#if VERSION >= VERSION_GC_2_7
                    if (!(scan = scan->next)) {
                        for (;;) {
                            if (act->kind == EAT_CATCHBLOCK && act->next == NULL)
                                return;
                            if (!(act = act->next))
                                CError_FATAL(531);
                        }
                    }
#else
                    if (!(scan = scan->next))
                        CError_FATAL(455);
#endif
                }
            } else {
                stmt->dobjstack = (ExceptionAction *)action;
            }
        }
    }
}

void CExcept_Terminate(void)
{
    ExceptionAction *entry;

    entry = lalloc(30U);
    memclrw(entry, 30U);
    entry->kind = EAT_TERMINATE;
    entry->next = cexcept_dobjstack;
    cexcept_dobjstack = entry;
}

void CExcept_Magic(void)
{
    cexcept_magic = 1;
    return;
}

void CExcept_ArrayInit(void)
{
    ExceptionAction *rec;

    rec = lalloc(sizeof(*rec));
    memclrw(rec, sizeof(*rec));
    rec->kind = 6;
    rec->data.types.type[0] = CException_StdType("ptr");
    rec->data.types.type[1] = CException_StdType("i");
    rec->data.types.type[2] = CException_StdType("dtor");
    rec->data.types.type[3] = CException_StdType("size");
    rec->next = cexcept_dobjstack;
    cexcept_dobjstack = rec;
}

void CExcept_RegisterMember(Statement *statement, Object *objectptr, SInt32 offset, Object *destructor,
                            Object *condition, Boolean complete)
{
    ExceptionAction *node;

    node = (ExceptionAction *)lalloc(sizeof(ExceptionAction));
    memclrw(node, sizeof(ExceptionAction));
    if (condition == NULL) {
        if (complete) {
            node->kind = EAT_DESTROYMEMBER;
            node->data.member.dtor = CABI_GetDestructorObject(destructor, 1);
        } else {
            node->kind = EAT_DESTROYBASE;
            node->data.member.dtor = CABI_GetDestructorObject(destructor, 0);
        }
        node->data.member.objectptr = objectptr;
        node->data.member.offset = offset;
    } else {
#if VERSION >= VERSION_GC_2_7
        CError_ASSERT(632, condition->type == TYPE(&stsignedshort));
#else
        CError_ASSERT(554, &condition->type->type == &stsignedshort.type);
#endif
        node->kind = EAT_DESTROYMEMBERCOND;
        node->data.member_cond.objectptr = objectptr;
        node->data.member_cond.cond = condition;
        node->data.member_cond.dtor = CABI_GetDestructorObject(destructor, 1);
        node->data.member_cond.offset = offset;
    }
    insert_exception_action(statement, node);
    statement->flags |= 2;
}

void CExcept_RegisterMemberArray(Statement *stmt, Object *object, SInt32 offset, Object *dtor, SInt32 count,
                                 SInt32 size)
{
    ExceptionAction *entry;

    entry = (ExceptionAction *)lalloc(sizeof(ExceptionAction));
    memclrw((unsigned char *)entry, sizeof(ExceptionAction));
    entry->kind = EAT_DESTROYMEMBERARRAY;
    entry->data.member_array.objectptr = object;
    entry->data.member_array.dtor = CABI_GetDestructorObject(dtor, 1);
    entry->data.member_array.offset = offset;
    entry->data.member_array.count = count;
    entry->data.member_array.size = size;
    insert_exception_action(stmt, entry);
    stmt->flags |= 2;
}

Statement *CExcept_ActionCleanup(ExceptionAction *cleanup, Statement *statement)
{
    Object *context;
    Object *arrayDtor;
    ENode *dtorExpression;
    Object *deleteObject;
    Object *deleteFunc;
    SInt32 value1;
    SInt32 value2;

    switch (cleanup->kind) {
        case EAT_DESTROYLOCAL:
            statement =
                CExcept_DestroyLocal(cleanup, statement, cleanup->data.local.object, cleanup->data.local.dtor, 0);
            break;
        case EAT_DESTROYLOCALOFFSET:
            statement = CExcept_DestroyLocal(cleanup, statement, cleanup->data.member.objectptr,
                                             cleanup->data.member.dtor, cleanup->data.member.offset);
            break;
        case EAT_DELETELOCALPOINTER:
            deleteFunc = cleanup->data.local.dtor;
            deleteObject = cleanup->data.local.object;
            statement = CFunc_InsertAfterStatement(4, statement);
            statement->expr = funccallexpr(deleteFunc, create_objectnode2(deleteObject), NULL, NULL, NULL);
            statement->dobjstack = cleanup->next;
            break;
        case EAT_DESTROYLOCALARRAY:
            value2 = (SInt32)cleanup->data.member_array.count;
            value1 = (SInt32)cleanup->data.member_array.offset;
            arrayDtor = cleanup->data.member_array.dtor;
            context = cleanup->data.member_array.objectptr;
            statement = CFunc_InsertAfterStatement(4, statement);
            if (arrayDtor != NULL) {
                dtorExpression = create_objectrefnode(CABI_GetDestructorObject(arrayDtor, 1));
            } else {
                dtorExpression = nullnode();
            }
            statement->expr = funccallexpr(data_0058717c, create_objectrefnode(context), dtorExpression,
                                           intconstnode((Type *)&stunsignedlong, value2),
                                           intconstnode((Type *)&stunsignedlong, value1));
            statement->dobjstack = cleanup->next;
            break;
        case EAT_ACTIVECATCHBLOCK:
            statement = CFunc_InsertAfterStatement(14, statement);
            statement->expr = create_objectrefnode(cleanup->data.active_catch.info);
            statement->dobjstack = cleanup->next;
            if (cleanup->data.active_catch.call_dtor == 0) {
                statement->type = ST_ENDCATCH;
            }
            break;
        default:
#if VERSION >= VERSION_GC_2_7
            CError_FATAL(827);
#else
            CError_FATAL(749);
#endif
        case EAT_DESTROYLOCALCOND:
        case EAT_DESTROYLOCALPOINTER:
        case 6:
        case EAT_DESTROYMEMBER:
        case EAT_DESTROYMEMBERCOND:
        case EAT_DESTROYMEMBERARRAY:
        case EAT_DELETEPOINTER:
        case EAT_DELETEPOINTERCOND:
        case EAT_CATCHBLOCK:
        case EAT_SPECIFICATION:
        case EAT_TERMINATE:
        case EAT_DESTROYBASE:
            break;
    }
    return statement;
}

void append_namespace_names(NameSpace *p)
{
    for (; p; p = p->parent)
        if (p->name) {
            append_namespace_names(p->parent);
            AppendGListName(&data_00583548, p->name->name);
            AppendGListName(&data_00583548, "::");
            return;
        }
}

void fn_004e2940(TypeClass *exceptionData)
{
    NameSpace *entry;
    char name[64];

    append_namespace_names(exceptionData->nspace->parent);
    AppendGListName(&data_00583548, exceptionData->classname->name);
    entry = exceptionData->nspace->parent;
    while (entry != NULL) {
        if (entry->is_global == 0 && entry->is_templ == 0 && entry->name == NULL) {
            if (cscope_currentfunc == NULL) {
#if VERSION >= VERSION_GC_2_7
                CError_FATAL(868);
#else
                CError_FATAL(790);
#endif
            }
            sprintf(name, "*%lx*%lx*", &cscope_currentfunc, (int)&entry);
            AppendGListName(&data_00583548, name);
            break;
        }
        entry = entry->parent;
    }
}

void mark_class_and_bases(ClassNode *list, TypeClass *cls)
{
    ClassNode *node;
    ClassList *base;

    for (node = list; node != NULL; node = node->next) {
        if (node->cls == cls)
            node->flage = 1;
    }
    for (base = cls->bases; base != NULL; base = base->next)
        mark_class_and_bases(list, base->base);
}

ClassNode *add_class_and_bases(ClassNode *list, TypeClass *mostDerivedClass, TypeClass *cls, SInt32 offset,
                               Boolean isVirtual, Boolean isPublic)
{
    ClassNode *node;
    ClassList *base;

    for (node = list; node != NULL; node = node->next) {
        if (node->cls == cls) {
            if (isVirtual != 0 && node->flagc != 0) {
                if (isPublic != 0)
                    node->flagd = 1;
            } else {
                mark_class_and_bases(list, cls);
            }
            return list;
        }
    }
    node = (ClassNode *)lalloc(sizeof(*node));
    node->cls = cls;
    node->offset = offset;
    node->flagc = isVirtual;
    node->flagd = isPublic;
    node->flage = 0;
    node->next = list;
    list = node;
    for (base = cls->bases; base != NULL; base = base->next) {
        int baseIsPublic;

        baseIsPublic = 0;
        if (isPublic != 0 && base->access == ACCESSPUBLIC)
            baseIsPublic = 1;
        if (base->is_virtual != 0) {
            list = add_class_and_bases(list, mostDerivedClass, base->base,
                                       CClass_VirtualBaseOffset(mostDerivedClass, base->base), 1, baseIsPublic);
        } else {
            list = add_class_and_bases(list, mostDerivedClass, base->base, offset + base->offset, 0, baseIsPublic);
        }
    }
    return list;
}

void emit_flagged_class_offsets(TypeClass *type)
{
    char buf[16];
    ClassNode *node = add_class_and_bases(NULL, type, type, 0U, 0U, 1U);
    while (node != NULL) {
        if (node->flagd != 0 && node->flage == 0) {
            fn_004e2940(node->cls);
            AppendGListByte(&data_00583548, 33);
            if ((UInt32)node->offset != 0U) {
                sprintf(buf, "%ld!", node->offset);
                AppendGListName(&data_00583548, buf);
            } else {
                AppendGListByte(&data_00583548, 33);
            }
        }
        node = node->next;
    }
}

ENode *create_type_stringconst(Type *type, UInt32 qualifiers, Boolean flag)
{
    TypePointer unqualifiedPointer;
    ENode *node;
    UInt32 manglingQualifiers = qualifiers;

    if (type->type == TYPEPOINTER && (TYPE_POINTER(type)->qual & Q_REFERENCE))
        type = TYPE_POINTER(type)->target;

    if (type->type == TYPECLASS || (type->type == TYPEPOINTER && TYPE_POINTER(type)->target->type == TYPECLASS)) {
        data_00583548.size = 0;
        if (type->type == TYPEPOINTER) {
            AppendGListByte(&data_00583548, 0x2a);
            type = TYPE_POINTER(type)->target;
        } else {
            AppendGListByte(&data_00583548, 0x21);
        }
        if (flag) {
            TypeClass *classType = TYPE_CLASS(type);
            emit_flagged_class_offsets(classType);
        } else {
            TypeClass *classType = TYPE_CLASS(type);
            fn_004e2940(classType);
            AppendGListByte(&data_00583548, 0x21);
        }
    } else {
        if (type->type == TYPEPOINTER) {
            if (TYPE_POINTER(type)->qual & Q_CV) {
                unqualifiedPointer = *TYPE_POINTER(type);
                unqualifiedPointer.qual = 0;
#if VERSION < VERSION_GC_2_7
                manglingQualifiers = 0;
#endif
                type = (Type *)&unqualifiedPointer;
            }
        } else {
            manglingQualifiers = 0;
        }
        fn_004c2ac0(type, manglingQualifiers);
    }

    AppendGListByte(&data_00583548, 0);

#if VERSION >= VERSION_GC_2_7
    node = CExpr_NewENode(ESTRINGCONST);
    node->rtype = CDecl_NewPointerType((Type *)&stchar);
    node->data.string.size = data_00583548.size;
    node->data.string.data = (char *)galloc(data_00583548.size);
#else
    node = (ENode *)lalloc(sizeof(ENode));
    node->type = ESTRINGCONST;
    node->cost = 0;
    node->flags = 0;
    node->rtype = (Type *)&void_ptr;
    node->data.string.size = data_00583548.size;
    node->data.string.data = (char *)galloc(data_00583548.size);
    node->data.string.useExplicitSize = 0;
#endif
    memcpy(node->data.string.data, *data_00583548.data, data_00583548.size);
    return node;
}

void CExcept_ScanExceptionSpecification(TypeFunc *func)
{
    ExceptSpecList *list;
    ExceptSpecList *existing;
    ExceptSpecList *node;
    TypePointer *unqualifiedType;
    DeclInfo decl;

    list = NULL;
    if (CPrepTokenizer_GetNextToken() != '(') {
        CError_ReportError(ERR_LPAREN_EXPECTED);
        return;
    }
    tk = CPrepTokenizer_GetNextToken();
    if (tk != ')') {
        for (;;) {
            memclrw(&decl, sizeof(decl));
            CParser_GetDeclSpecs(&decl, 0);
            if (decl.storageclass != 0)
                CError_ReportError(ERR_ILLEGAL_STORAGE_CLASS);
            CError_ReportIllegalFlags(decl.qual & ~(Q_CV | Q_PASCAL | Q_ALIGNED_MASK));
            scandeclarator(&decl);
            if (decl.name != NULL)
                CError_ReportError(ERR_ILLEGAL_TYPE);
            if (decl.thetype->type == TYPEPOINTER) {
                if (TYPE_POINTER(decl.thetype)->qual & Q_CV) {
                    unqualifiedType = (TypePointer *)galloc(sizeof(TypePointer));
                    *unqualifiedType = *TYPE_POINTER(decl.thetype);
                    unqualifiedType->qual = 0;
                    decl.thetype = (Type *)unqualifiedType;
                }
            } else {
                decl.qual = 0;
            }
            for (existing = list; existing != NULL; existing = existing->next) {
                if (iscpp_typeequal(existing->type, decl.thetype) != 0 && existing->qual == decl.qual)
                    break;
            }
            if (existing == NULL) {
                node = (ExceptSpecList *)galloc(sizeof(ExceptSpecList));
                memclrw(node, sizeof(ExceptSpecList));
                node->next = list;
                node->type = decl.thetype;
                node->qual = decl.qual;
                list = node;
            }
            if (tk == ')')
                break;
            if (tk != ',') {
                CError_ReportError(ERR_RPAREN_EXPECTED);
                break;
            }
            tk = CPrepTokenizer_GetNextToken();
        }
    }
    if (list == NULL) {
        list = (ExceptSpecList *)galloc(sizeof(ExceptSpecList));
        memclrw(list, sizeof(ExceptSpecList));
    }
    func->exspecs = list;
    tk = CPrepTokenizer_GetNextToken();
}

ENode *create_call_with_arg_and_default_args(Object *func, TypeClass *cls, ENode *which, ENode *arg)
{
    ENodeList *list;
    FuncArg *fa;
    ENode *call;
    ENodeList *p;

#if VERSION >= VERSION_GC_2_7
    CError_ASSERT(1169, IS_TYPE_FUNC(func->type) && (fa = TYPE_FUNC(func->type)->args) != 0 && (fa = fa->next) != 0);
#else
    CError_ASSERT(1092, IS_TYPE_FUNC(func->type) && (fa = TYPE_FUNC(func->type)->args) != 0 && (fa = fa->next) != 0);
#endif

    call = funccallexpr(func, which, NULL, NULL, NULL);
    list = call->data.funccall.args;

    if (cls->flags & CLASS_HAS_VBASES) {
#if VERSION >= VERSION_GC_2_7
        CError_ASSERT(1179, (fa = fa->next) != 0);
#else
        CError_ASSERT(1102, (fa = fa->next) != 0);
#endif
        list->next = (ENodeList *)lalloc(8);
        list = list->next;
        list->next = NULL;
        list->node = intconstnode((Type *)&stsignedshort, 1);
    }

    list->next = (ENodeList *)lalloc(8);
    p = list->next;
    p->next = NULL;
    p->node = arg;
    while ((fa = fa->next) != NULL) {
#if VERSION >= VERSION_GC_2_7
        CError_ASSERT(1195, fa->dexpr != 0);
#else
        CError_ASSERT(1118, fa->dexpr != 0);
#endif
        p->next = (ENodeList *)lalloc(8);
        p = p->next;
        p->next = NULL;
#if VERSION >= VERSION_GC_2_7
        p->node = CExpr_GetDefaultArgument(call->data.funccall.funcref, fa);
#else
        p->node = fn_00513040(fa->dexpr, 0);
#endif
    }
    return call;
}

ENode *CExcept_ScanThrowExpression(void)
{
    Object *cls;
    ENode *e;
    ENode *nd;
    ENode *objref;
    Object *obj;
    ENode *node;

    if (!copts.exceptions)
        CError_ReportError(ERR_EXCEPTION_HANDLING_OPTION_DISABLED);
    tk = CPrepTokenizer_GetNextToken();
    switch (tk) {
        case ')':
        case ',':
        case ':':
        case ';':
            e = funccallexpr(throw_func, nullnode(), nullnode(), nullnode(), NULL);
            break;
        default:
            node = CExpr_GeneratePointerAndRewriteConst(assignment_expression());
            obj = create_temp_object(node->rtype);
            if (node->rtype->type != TYPECLASS || (nd = CExpr_IsTempConstruction(node, node->rtype, &e)) == NULL) {
                objref = create_objectrefnode(obj);
                if (node->rtype->type == TYPECLASS && (cls = CClass_CopyConstructor(TYPE_CLASS(node->rtype))) != NULL) {
                    nd = create_call_with_arg_and_default_args(cls, TYPE_CLASS(node->rtype), objref,
                                                               getnodeaddress(node, 0));
                } else {
                    if (node->rtype->size == 0)
                        CError_ReportError(ERR_ILLEGAL_TYPE);
                    nd = makemonadicnode(objref, EINDIRECT);
                    nd->rtype = node->rtype;
                    nd = makediadicnode(nd, node, EASS);
                    nd = makediadicnode(nd, create_objectrefnode(obj), ECOMMA);
                    nd->rtype = (Type *)&void_ptr;
                }
            } else {
                *e = *create_objectrefnode(obj);
            }
            e = create_type_stringconst(node->rtype, node->flags & 3, 1);
            if (node->rtype->type == TYPECLASS && (cls = CClass_Destructor((TypeClass *)node->rtype)) != NULL) {
                e = funccallexpr(throw_func, e, nd, create_objectrefnode(CABI_GetDestructorObject(cls, 1)), NULL);
            } else {
                e = funccallexpr(throw_func, e, nd, nullnode(), NULL);
            }
            break;
    }
    e->flags |= Q_VOLATILE;
    return e;
}

void fn_004e1fb0(Statement *firstScope, Statement *insertionScope, Statement *lastScope,
                 ExceptionHandlerRecord *entries)
{
    ExceptionAction *originalList;
    SInt32 entryValue;
    Boolean hasClassType;
    ExceptionAction *firstEntry;
    ExceptionAction *replacementList;
    ExceptionAction *entry;
    ENode *stringNode;
    Statement *scope;
    ExceptionAction *current;

    entryValue = (SInt32)entries->exceptionObject;
    hasClassType = 0;
    originalList = replacementList = firstScope->dobjstack;
    firstEntry = NULL;

    if (entries != NULL) {
        do {
            entry = (ExceptionAction *)lalloc(sizeof(ExceptionAction));
            memclrw(entry, sizeof(ExceptionAction));
            entry->next = replacementList;
            replacementList = entry;
            if (firstEntry == NULL)
                firstEntry = entry;
            entry->kind = EAT_CATCHBLOCK;
            entry->data.catch_block.object = (Object *)entries->catchObject;
            entry->data.catch_block.label = entries->handlerEntry->label;
            if (entries->exceptionType != NULL) {
                stringNode = create_type_stringconst(entries->exceptionType, entries->declarationData, 0);
#if VERSION >= VERSION_GC_2_7
                CError_ASSERT(1086, stringNode->type == ESTRINGCONST);
#else
                CError_ASSERT(1009, stringNode->type == ESTRINGCONST);
#endif
                entry->data.catch_block.typeInfo =
                    CInit_DeclareString(stringNode->data.string.data, stringNode->data.string.size, 0, 0);
            }
            entry->data.catch_block.info = (Object *)entryValue;
            if (!hasClassType && CException_IsClassType(entries->exceptionType))
                hasClassType = 1;
            entry->data.catch_block.exceptionType = entries->exceptionType;
            entry->data.catch_block.declarationData = entries->declarationData;
            entries = entries->previous;
        } while (entries != NULL);
    }

    scope = firstScope;
    for (;;) {
        if ((current = scope->dobjstack) != originalList) {
            for (;;) {
                if (current == NULL)
#if VERSION >= VERSION_GC_2_7
                    CError_FATAL(1404);
#else
                    CError_FATAL(1320);
#endif
                if (current->next == replacementList)
                    break;
                if (current->next == originalList) {
                    current->next = replacementList;
                    break;
                }
                current = current->next;
            }
        } else {
            scope->dobjstack = replacementList;
        }
        if (scope == lastScope)
            break;
        if (scope == insertionScope) {
            ExceptionAction *scopeEntry = (ExceptionAction *)lalloc(sizeof(ExceptionAction));
            memclrw(scopeEntry, sizeof(ExceptionAction));
            scopeEntry->next = originalList;
            scopeEntry->kind = EAT_ACTIVECATCHBLOCK;
            scopeEntry->data.active_catch.info = (Object *)entryValue;
            scopeEntry->data.active_catch.call_dtor = hasClassType;
            replacementList = scopeEntry;
        }
        scope = scope->next;
#if VERSION >= VERSION_GC_2_7
        CError_ASSERT(1426, scope);
#endif
    }
    exception_cleanup_registered = 1;
}

ENode *create_catch_object_init(DeclInfo *info, ExceptionHandlerRecord *args)
{
    Object *obj;
    ENode *node;
    ENode *monad;
    Object *cls;
    Object *cls2;
    ENode *objnode;
    ENode *m;

    if (CScope_FindName(cscope_current, info->name) != NULL)
        CError_ReportError(ERR_IDENTIFIER_REDECLARED, info->name->name);

    obj = CParser_NewLocalDataObject(info, 1);
    CFunc_SetupLocalVarInfo(obj);
    CScope_AddObject(cscope_current, info->name, (ObjBase *)obj);
    args->catchObject = obj;

    node = makediadicnode(create_objectrefnode(args->exceptionObject), intconstnode((Type *)&stunsignedlong, 12), EADD);
    node->rtype = CDecl_NewPointerType(CDecl_NewPointerType(info->thetype));
    monad = makemonadicnode(node, EINDIRECT);
    monad->rtype = CDecl_NewPointerType(info->thetype);

    if (info->thetype->type == TYPEPOINTER && (TYPE_POINTER(info->thetype)->qual & Q_REFERENCE) != 0) {
        return makediadicnode(create_objectnode2(obj), monad, EASS);
    }

    if (info->thetype->type == TYPECLASS) {
        cls = CClass_CopyConstructor(TYPE_CLASS(info->thetype));
        if (cls != NULL) {
            cls2 = CClass_Destructor(TYPE_CLASS(info->thetype));
            if (cls2 == NULL)
                objnode = create_objectrefnode(obj);
            else
                objnode = CExcept_RegisterDestructorObject(obj, 0, cls2, 0);
            return create_call_with_arg_and_default_args(cls, TYPE_CLASS(info->thetype), objnode, monad);
        }
    }

    m = makemonadicnode(monad, EINDIRECT);
    m->rtype = info->thetype;
    return makediadicnode(create_objectnode(obj), m, EASS);
}

void CExcept_ScanTryBlock(void *context, char rethrow)
{
    Statement *tryBody;
    ExceptionHandlerRecord *previous;
    CLabel *handlerLabel;
    Statement *handlerStart;
    Object *exceptionObject;
    CLabel *endLabel;
    ExceptionHandlerRecord *handler;
    Statement *entry;
    struct DeclBlock *cleanup;
    Statement *lastStatement;
    ENode *initializer;
    DeclInfo declaration;

    if (copts.exceptions == 0)
        CError_ReportError(ERR_EXCEPTION_HANDLING_OPTION_DISABLED);

    exceptionObject = create_temp_object(&exception_temp_object_type);
    if (cexcept_magic != 0) {
        exceptionObject->name = GetHashNameNode("__exception_magic");
        CScope_AddObject(cscope_current, exceptionObject->name, (ObjBase *)exceptionObject);
    }

    entry = CFunc_AppendStatement(2);
    entry->flags = 1;
    handlerLabel = newlabel();
    entry->label = handlerLabel;
    entry->label->stmt = entry;

    tryBody = (Statement *)object_statement(exceptionObject);

    if (tk != '{') {
        CError_ReportError(ERR_LBRACE_EXPECTED);
        return;
    }
    CFunc_CompoundStatement(context);
    if (tk != TK_CATCH) {
        CError_ReportError(ERR_CATCH_EXPECTED);
        return;
    }

    handlerStart = CFunc_AppendStatement(3);
    handlerStart->label = newlabel();
    handlerLabel = handlerStart->label;

    endLabel = newlabel();
    previous = NULL;

    for (;;) {
#if VERSION >= VERSION_GC_2_7
        CPrep_GetFileOffsetInfo2(&function_fileinfo, &sourceoffset, &sourcefilepath);
#else
        sourceoffset = CPrep_UpdateTokenLine(&function_fileinfo);
#endif

        lastStatement = CFunc_AppendStatement(2);
        lastStatement->flags = 1;
        lastStatement->label = newlabel();
        lastStatement->label->stmt = lastStatement;
        cleanup = NULL;

        handler = (ExceptionHandlerRecord *)lalloc(sizeof(*handler));
        memclrw(handler, sizeof(*handler));
        handler->previous = previous;
        previous = handler;
        handler->handlerEntry = lastStatement;
        handler->exceptionObject = exceptionObject;

        tk = CPrepTokenizer_GetNextToken();
        if (tk != '(') {
            CError_ReportError(ERR_LPAREN_EXPECTED);
            break;
        }
        tk = CPrepTokenizer_GetNextToken();
        if (tk == TK_ELLIPSIS) {
            tk = CPrepTokenizer_GetNextToken();
        } else {
            memclrw(&declaration, sizeof(declaration));
            CParser_GetDeclSpecs(&declaration, 0);
            if (declaration.missingTypeSpecifier != 0)
                CError_ReportError(ERR_DECLARATION_SYNTAX_ERROR);
            if (declaration.storageclass != 0)
                CError_ReportError(ERR_ILLEGAL_STORAGE_CLASS);
            CError_ReportIllegalFlags(declaration.qual & 0xe1fffff4u);
            scandeclarator(&declaration);
            if (declaration.thetype->type == TYPEFUNC)
                declaration.thetype = CDecl_NewPointerType(declaration.thetype);
            else if (declaration.thetype->type == TYPEARRAY)
                declaration.thetype = CDecl_NewPointerType(TPTR_TARGET(declaration.thetype));
            CanAllocObject(declaration.thetype);
            if (declaration.thetype->type == TYPECLASS &&
                (TYPE_CLASS(declaration.thetype)->flags & CLASS_ABSTRACT) != 0)
                CError_IllegalUseAbstractClass(TYPE_CLASS(declaration.thetype));
            handler->exceptionType = declaration.thetype;
            handler->declarationData = declaration.qual;
            if (declaration.name != NULL) {
                cleanup = CFunc_NewDeclBlock();
                initializer = create_catch_object_init(&declaration, handler);
                lastStatement = CFunc_AppendStatement(4);
                lastStatement->expr = initializer;
            }
        }

        if (tk != ')') {
            CError_ReportError(ERR_RPAREN_EXPECTED);
            break;
        }
        tk = CPrepTokenizer_GetNextToken();
        if (tk != '{') {
            CError_ReportError(ERR_LBRACE_EXPECTED);
            break;
        }
        CFunc_CompoundStatement(context);
        if (rethrow != 0) {
            lastStatement = CFunc_AppendStatement(4);
            lastStatement->expr = funccallexpr(throw_func, nullnode(), nullnode(), nullnode(), NULL);
        }
        handler->handlerEnd = lastStatement;
        if (cleanup != NULL)
            CFunc_RestoreBlock(cleanup);
        if (tk != TK_CATCH)
            break;
        {
            Statement *branch = CFunc_AppendStatement(3);
            branch->label = endLabel;
        }
    }

    {
        Statement *end = CFunc_AppendStatement(2);
        end->label = endLabel;
        endLabel->stmt = end;
        fn_004e1fb0(tryBody, handlerStart, end, handler);
    }
    finish_label(handlerLabel);
}

Object *CException_GetTempObject(ENode *obj)
{
    ECacheNode *p;
    SInt32 key;

    if ((key = obj->data.temp.uniqueid) != 0) {
        p = cached_objects;
        while (p != NULL) {
            if (p->key == key)
                return p->obj;
            p = p->next;
        }
        p = (ECacheNode *)galloc(sizeof(ECacheNode));
        p->next = cached_objects;
        cached_objects = p;
        p->key = key;
        p->obj = create_temp_object(obj->data.temp.type);
        return p->obj;
    }
    return create_temp_object(obj->data.temp.type);
}

ENode *fn_004e1940(ENode *node)
{
    Object *obj;
    obj = CException_CachedObject(node);

    if (node->data.temp.needs_dtor) {
        TemporaryObject *type = CException_NewTypeNode();
        ExceptionAction *stmt;
        type->object = obj;
        type->initializationFlag = NULL;
#if VERSION >= VERSION_GC_2_7
        CError_ASSERT(1749, node->data.objref->otype == OT_OBJECT &&
                                (type->classObject = CClass_Destructor((TypeClass *)node->data.objref)) != 0);
#else
        CError_ASSERT(1643, node->data.objref->otype == OT_OBJECT &&
                                (type->classObject = CClass_Destructor((TypeClass *)node->data.objref)) != 0);
#endif
        stmt = CException_NewStmtNode();
        stmt->kind = EAT_DESTROYLOCAL;
        stmt->data.local.object = type->object;
        stmt->data.local.dtor = CABI_GetDestructorObject(type->classObject, 1);
        CException_CopyStmtNode();
    }

    node->type = EOBJREF;
    node->data.objref = obj;
    return node;
}

#if VERSION >= VERSION_GC_2_7
static ENode *CExcept_TransInitTryCatch(ENode *expr, Boolean isCond)
{
    Statement *stmt;
    ExceptionAction *action;
    CLabel *label1;
    CLabel *label2;
    CLabel *label3;
    Object *catchInfo;

    cexcept_hastrycatch = 1;

    if (isCond) {
        CError_ASSERT(1877, !cexcept_expandtrycatch);

        cexcept_serialize = 1;
        expr->data.itc.initexpr = rewrite_expr_temporaries(expr->data.itc.initexpr);
        expr->data.itc.tryexpr = rewrite_expr_temporaries(expr->data.itc.tryexpr);
        expr->data.itc.catchexpr = rewrite_expr_temporaries(expr->data.itc.catchexpr);
        expr->data.itc.result = rewrite_expr_temporaries(expr->data.itc.result);
        return expr;
    }

    expr->data.itc.initexpr = fn_004e1050(expr->data.itc.initexpr);
    expr->data.itc.tryexpr = fn_004e1050(expr->data.itc.tryexpr);
    expr->data.itc.catchexpr = fn_004e1050(expr->data.itc.catchexpr);
    expr->data.itc.result = fn_004e1050(expr->data.itc.result);

    if (!cexcept_expandtrycatch)
        return expr;

    label1 = newlabel();
    label2 = newlabel();
    label3 = newlabel();

    catchInfo = create_temp_object(&exception_temp_object_type);

    stmt = InsertPrevStatement(ST_IFNGOTO);
    stmt->expr = expr->data.itc.initexpr;
    stmt->label = label3;

    action = lalloc(sizeof(ExceptionAction));
    memclrw(action, sizeof(ExceptionAction));
    action->kind = EAT_CATCHBLOCK;
    action->data.catch_block.label = label2;
    action->data.catch_block.info = catchInfo;
    action->next = stmt->dobjstack;

    stmt = CFunc_InsertAfterStatement(ST_LABEL, stmt);
    stmt->flags = 1;
    stmt->label = label1;
    label1->stmt = stmt;
    stmt->dobjstack = action;

    stmt = CFunc_InsertAfterStatement(ST_BEGINCATCH, stmt);
    stmt->expr = create_objectrefnode(catchInfo);

    stmt = CFunc_InsertAfterStatement(ST_EXPRESSION, stmt);
    stmt->expr = expr->data.itc.tryexpr;

    stmt = CFunc_InsertAfterStatement(ST_GOTO, stmt);
    stmt->label = label3;

    CError_ASSERT(1928, stmt->dobjstack == action);

    stmt->dobjstack = action->next;

    action = lalloc(sizeof(ExceptionAction));
    memclrw(action, sizeof(ExceptionAction));
    action->kind = EAT_ACTIVECATCHBLOCK;
    action->data.active_catch.info = catchInfo;
    action->next = stmt->dobjstack;

    stmt = CFunc_InsertAfterStatement(ST_LABEL, stmt);
    stmt->flags = 1;
    stmt->label = label2;
    label2->stmt = stmt;
    stmt->dobjstack = action;

    stmt = CFunc_InsertAfterStatement(ST_EXPRESSION, stmt);
    stmt->expr = expr->data.itc.catchexpr;

    stmt = CFunc_InsertAfterStatement(ST_EXPRESSION, stmt);
    stmt->expr = funccallexpr(throw_func, nullnode(), nullnode(), nullnode(), NULL);

    stmt = CFunc_InsertAfterStatement(ST_LABEL, stmt);
    stmt->label = label3;
    label3->stmt = stmt;

    CError_ASSERT(1968, stmt->dobjstack == action);

    stmt->dobjstack = action->next;

    data_00581c36 = stmt;
    return expr->data.itc.result;
}
#endif

ENode *lower_newexception(ENode *node, Boolean useExpression)
{
    Statement *initialStatement;
    Statement *statement;
    Boolean isArgumentObject;
    Object *cleanupFlag;
    CLabel *label;
    ExceptionAction *cleanup;
    ENode *expression;
    ENode *result;

    isArgumentObject = (node->type == ENEWEXCEPTIONARRAY);

    if (useExpression) {
        node->data.newexception.initexpr = rewrite_expr_temporaries(node->data.newexception.initexpr);
        node->data.newexception.tryexpr = rewrite_expr_temporaries(node->data.newexception.tryexpr);
        cleanupFlag = create_temp_object((Type *)&stchar);
        initialStatement = InsertPrevStatement(ST_EXPRESSION);
        initialStatement->expr = makediadicnode(create_objectnode(cleanupFlag), intconstnode((Type *)&stchar, 0), EASS);
        data_00581c36 = initialStatement;
        cleanup = (ExceptionAction *)lalloc(sizeof(ExceptionAction));
        cleanup->next = currentDobjstack;
        currentDobjstack = cleanup;
        cleanup->kind = EAT_DELETEPOINTERCOND;
        cleanup->data.delete_pointer_cond.pointer = node->data.newexception.pointertemp;
        cleanup->data.delete_pointer_cond.deletefunc = node->data.newexception.deletefunc;
        cleanup->data.delete_pointer_cond.cond = cleanupFlag;
        if (isArgumentObject) {
            expression = makediadicnode(create_objectnode(cleanupFlag), intconstnode((Type *)&stchar, 1), EASS);
            expression = makediadicnode(node->data.newexception.initexpr, expression, ECOMMA);
            expression = makediadicnode(expression, node->data.newexception.tryexpr, ECOMMA);
            expression = makediadicnode(
                expression, makediadicnode(create_objectnode(cleanupFlag), intconstnode((Type *)&stchar, 0), EASS),
                ECOMMA);
            result = makediadicnode(expression, create_objectnode(node->data.newexception.pointertemp), ECOMMA);
        } else {
            expression = makediadicnode(create_objectnode(cleanupFlag), intconstnode((Type *)&stchar, 1), EASS);
            expression = makediadicnode(expression, node->data.newexception.tryexpr, ECOMMA);
            expression = makediadicnode(
                expression, makediadicnode(create_objectnode(cleanupFlag), intconstnode((Type *)&stchar, 0), EASS),
                ECOMMA);
            expression = makediadicnode(node->data.newexception.initexpr, expression, ELAND);
            result = makediadicnode(expression, create_objectnode(node->data.newexception.pointertemp), ECOMMA);
        }
    } else {
        node->data.newexception.initexpr = fn_004e1050(node->data.newexception.initexpr);
        node->data.newexception.tryexpr = fn_004e1050(node->data.newexception.tryexpr);
        if (isArgumentObject) {
            statement = InsertPrevStatement(ST_EXPRESSION);
            statement->expr = node->data.newexception.initexpr;
        } else {
            statement = InsertPrevStatement(ST_IFNGOTO);
            statement->expr = node->data.newexception.initexpr;
            label = newlabel();
            statement->label = label;
        }
        statement = CFunc_InsertAfterStatement(ST_EXPRESSION, statement);
        statement->expr = node->data.newexception.tryexpr;
        cleanup = (ExceptionAction *)lalloc(sizeof(ExceptionAction));
        cleanup->next = currentDobjstack;
        cleanup->kind = EAT_DELETEPOINTER;
        cleanup->data.delete_pointer.pointer = node->data.newexception.pointertemp;
        cleanup->data.delete_pointer.deletefunc = node->data.newexception.deletefunc;
        statement->dobjstack = cleanup;
        if (!isArgumentObject) {
            statement = CFunc_InsertAfterStatement(ST_LABEL, statement);
            statement->label = label;
            label->stmt = statement;
            statement->dobjstack = currentDobjstack;
        }
        data_00581c36 = statement;
        result = create_objectnode(node->data.newexception.pointertemp);
    }
    result->rtype = node->rtype;
    return result;
}

ENode *rewrite_funccall_temporaries(ENode *node, Boolean reverse)
{
    ENodeList **args;
    ENodeList **reverseArgs;
    ENodeList *temporaryArg = NULL;
    ENodeList *argument;
    Type *resultType;
    ENode *result;
    TemporaryObject *temporary;
    SInt32 uniqueID;
    SInt32 index;
    SInt32 count;
    ExceptionAction *cleanupCopy;
    ExceptionAction *cleanup;
    Statement *statement;
    ENode *temporaryExpr;

    temporaryArg = NULL;
    if (node->data.funccall.args != NULL) {
        if ((temporaryExpr = node->data.funccall.args->node)->type == ETEMP) {
            if (temporaryExpr->data.temp.needs_dtor)
                temporaryArg = node->data.funccall.args;
        } else if (node->data.funccall.args->next != NULL) {
            if ((temporaryExpr = node->data.funccall.args->next->node)->type == ETEMP &&
                temporaryExpr->data.temp.needs_dtor)
                temporaryArg = node->data.funccall.args->next;
        }
    }

    if (temporaryArg != NULL) {
        if (reverse) {
            argument = node->data.funccall.args;
            count = 0;
            while (argument != NULL) {
                count++;
                argument = argument->next;
            }
            reverseArgs = lalloc(count * sizeof(ENodeList *));
            argument = node->data.funccall.args;
            index = 0;
            while (argument != NULL) {
                reverseArgs[index++] = argument;
                argument = argument->next;
            }
            while (index > 0) {
                index--;
                reverse_one(reverseArgs, index, temporaryArg);
            }
        } else {
            for (argument = node->data.funccall.args; argument != NULL; argument = argument->next) {
                if (argument != temporaryArg)
                    argument->node = fn_004e1050(argument->node);
            }
        }
        temporary = lalloc(sizeof(TemporaryObject));
        temporary->next = temporary_object_list;
        temporary_object_list = temporary;

        uniqueID = temporaryExpr->data.temp.uniqueid;
        if (uniqueID != 0) {
            temporary->object = findTemporaryObject(uniqueID, temporaryExpr);
        } else {
            temporary->object = create_temp_object(temporaryExpr->data.temp.type);
        }
        temporary->initializationFlag = NULL;
        if (temporaryExpr->data.temp.type->type != TYPECLASS ||
            !(temporary->classObject = CClass_Destructor((TypeClass *)temporaryExpr->data.temp.type)))
#if VERSION >= VERSION_GC_2_7
            CError_FATAL(2046);
#else
            CError_FATAL(1825);
#endif
        temporaryExpr->type = EOBJREF;
        temporaryExpr->data.objref = temporary->object;

        if (reverse) {
            resultType = node->rtype;
            temporary->initializationFlag = create_temp_object((Type *)&stchar);
            node = makediadicnode(node,
                                  makediadicnode(create_objectnode(temporary->initializationFlag),
                                                 intconstnode((Type *)&stchar, 1), EASS),
                                  ECOMMA);
            result = makediadicnode(node, create_objectrefnode(temporary->object), ECOMMA);
            result->rtype = resultType;
            statement = InsertPrevStatement(ST_EXPRESSION);
            statement->expr = makediadicnode(create_objectnode(temporary->initializationFlag),
                                             intconstnode((Type *)&stchar, 0), EASS);
            data_00581c36 = statement;
            cleanup = lalloc(sizeof(ExceptionAction));
            cleanup->next = currentDobjstack;
            currentDobjstack = cleanup;
            cleanup->kind = EAT_DESTROYLOCALCOND;
            cleanup->data.local_cond.object = temporary->object;
            cleanup->data.local_cond.dtor = CABI_GetDestructorObject(temporary->classObject, 1);
            cleanup->data.local_cond.cond = temporary->initializationFlag;
            cleanupCopy = lalloc(sizeof(ExceptionAction));
            *cleanupCopy = *currentDobjstack;
            cleanupCopy->next = current_dobjstack;
            current_dobjstack = cleanupCopy;
        } else {
            statement = InsertPrevStatement(ST_EXPRESSION);
            statement->expr = node;
            data_00581c36 = statement;
            cleanup = lalloc(sizeof(ExceptionAction));
            cleanup->next = currentDobjstack;
            currentDobjstack = cleanup;
            cleanup->kind = EAT_DESTROYLOCAL;
            cleanup->data.local.object = temporary->object;
            cleanup->data.local.dtor = CABI_GetDestructorObject(temporary->classObject, 1);
            cleanupCopy = lalloc(sizeof(ExceptionAction));
            *cleanupCopy = *currentDobjstack;
            cleanupCopy->next = current_dobjstack;
            current_dobjstack = cleanupCopy;
            result = lalloc(sizeof(ENode));
            *result = *statement->expr;
            result->type = EOBJREF;
            result->data.objref = temporaryArg->node->data.objref;
        }
        return result;
    }

    if (reverse) {
        argument = node->data.funccall.args;
        count = 0;
        while (argument != NULL) {
            count++;
            argument = argument->next;
        }
        args = lalloc(count * sizeof(ENodeList *));
        argument = node->data.funccall.args;
        index = 0;
        while (argument != NULL) {
            args[index++] = argument;
            argument = argument->next;
        }
        while (index > 0) {
            index--;
            args[index]->node = rewrite_expr_temporaries(args[index]->node);
        }
        node->data.funccall.funcref = rewrite_expr_temporaries(node->data.funccall.funcref);
    } else {
        for (argument = node->data.funccall.args; argument != NULL; argument = argument->next)
            argument->node = fn_004e1050(argument->node);
        node->data.funccall.funcref = fn_004e1050(node->data.funccall.funcref);
    }
    return node;
}

ENode *rewrite_expr_temporaries(ENode *expr)
{
    switch (expr->type) {
        case ETEMP:
            return fn_004e1940(expr);
        case ENEWEXCEPTION:
        case ENEWEXCEPTIONARRAY:
            return lower_newexception(expr, 1);
#if VERSION >= VERSION_GC_2_7
        case EINITTRYCATCH:
            return CExcept_TransInitTryCatch(expr, 1);
#endif
        case ENULLCHECK:
            expr->data.diadic.left = rewrite_expr_temporaries(expr->data.diadic.left);
            expr->data.diadic.right = rewrite_expr_temporaries(expr->data.diadic.right);
            return expr;
        case ECOND:
            expr->data.cond.cond = rewrite_expr_temporaries(expr->data.cond.cond);
            expr->data.cond.expr1 = rewrite_expr_temporaries(expr->data.cond.expr1);
            expr->data.cond.expr2 = rewrite_expr_temporaries(expr->data.cond.expr2);
            return expr;
        case ELAND:
        case ELOR:
            expr->data.diadic.left = rewrite_expr_temporaries(expr->data.diadic.left);
            expr->data.diadic.right = rewrite_expr_temporaries(expr->data.diadic.right);
            return expr;
        case EFUNCCALL:
        case EFUNCCALLP:
            return rewrite_funccall_temporaries(expr, 1);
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
        case ECOMMA:
#if VERSION >= VERSION_GC_2_7
        case EROTL:
        case EROTR:
#endif
            expr->data.diadic.left = rewrite_expr_temporaries(expr->data.diadic.left);
            expr->data.diadic.right = rewrite_expr_temporaries(expr->data.diadic.right);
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
            expr->data.monadic = rewrite_expr_temporaries(expr->data.monadic);
            return expr;
        case EINTCONST:
        case EFLOATCONST:
        case ESTRINGCONST:
        case EOBJREF:
        case EPRECOMP:
        case ELABEL:
        case EINSTRUCTION:
        case EVECTOR128CONST:
            return expr;
        default:
#if VERSION >= VERSION_GC_2_7
            CError_FATAL(2236);
#else
            CError_FATAL(2016);
#endif
            return expr;
    }
}

ENode *fn_004e1050(ENode *expression)
{
    switch (expression->type) {
        case ETEMP:
            return fn_004e1940(expression);
        case ENEWEXCEPTION:
        case ENEWEXCEPTIONARRAY:
            return lower_newexception(expression, 0);
#if VERSION >= VERSION_GC_2_7
        case EINITTRYCATCH:
            return CExcept_TransInitTryCatch(expression, 0);
#endif
        case ENULLCHECK:
            expression->data.diadic.left = fn_004e1050(expression->data.diadic.left);
            expression->data.diadic.right = rewrite_expr_temporaries(expression->data.diadic.right);
            return expression;
        case ECOND:
            expression->data.diadic.left = fn_004e1050(expression->data.diadic.left);
            expression->data.diadic.right = rewrite_expr_temporaries(expression->data.diadic.right);
            expression->data.cond.expr2 = rewrite_expr_temporaries(expression->data.cond.expr2);
            return expression;
        case ELAND:
        case ELOR:
        case ECOMMA:
            expression->data.diadic.left = fn_004e1050(expression->data.diadic.left);
            expression->data.diadic.right = rewrite_expr_temporaries(expression->data.diadic.right);
            return expression;
        case EFUNCCALL:
        case EFUNCCALLP:
            return rewrite_funccall_temporaries(expression, 0);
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
        case EROTL:
        case EROTR:
            expression->data.diadic.left = fn_004e1050(expression->data.diadic.left);
            expression->data.diadic.right = fn_004e1050(expression->data.diadic.right);
            return expression;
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
            expression->data.diadic.left = fn_004e1050(expression->data.diadic.left);
            return expression;
        case EINTCONST:
        case EFLOATCONST:
        case ESTRINGCONST:
        case EOBJREF:
        case EMFPOINTER:
        case EPRECOMP:
        case ELABEL:
        case EOBJLIST:
        case EMEMBER:
        case EINSTRUCTION:
        case EVECTOR128CONST:
            return expression;
        default:
#if VERSION >= VERSION_GC_2_7
            CError_FATAL(2350);
#else
            CError_FATAL(2127);
#endif
            return expression;
    }
}

Statement *generate_temporary_object_destruction(Statement *arg)
{
    TemporaryObject *p = temporary_object_list;
    Statement *stmt = arg;
    CLabel *label;
    while (p != NULL) {
        if (current_dobjstack != NULL &&
            (current_dobjstack->kind == EAT_DESTROYLOCAL || current_dobjstack->kind == EAT_DESTROYLOCALCOND) &&
            current_dobjstack->data.local.object == p->object)
            current_dobjstack = current_dobjstack->next;
        else
#if VERSION >= VERSION_GC_2_7
            CError_FATAL(2374);
#else
            CError_FATAL(2151);
#endif
        if (p->initializationFlag != NULL) {
            stmt = CFunc_InsertAfterStatement(ST_IFNGOTO, stmt);
            stmt->expr = create_objectnode(p->initializationFlag);
            stmt->dobjstack = current_dobjstack;
            stmt->label = newlabel();
            label = stmt->label;
        }
        stmt = CFunc_InsertAfterStatement(ST_EXPRESSION, stmt);
        stmt->expr = CABI_DestroyObject(p->classObject, create_objectrefnode(p->object), 1, 1, 0);
        stmt->dobjstack = current_dobjstack;
        if (p->initializationFlag != NULL) {
            stmt = CFunc_InsertAfterStatement(ST_LABEL, stmt);
            stmt->label = label;
            label->stmt = stmt;
        }
        p = p->next;
    }
    return stmt;
}

void insert_temporary_object_destruction(Statement *statement, char flag1, char flag2)
{
#if VERSION >= VERSION_GC_2_7
    Statement *last;
    Statement *previous;
    Statement *next;
#endif
    Object *object;
    ENode *expr;
    union {
        Statement statement;
        unsigned int words[7];
    } saved;

#if VERSION >= VERSION_GC_2_7
    previous = data_00581c36;
    last = statement;
#endif
    temporary_object_list = NULL;
#if VERSION >= VERSION_GC_2_7
    cexcept_serialize = 0;
    cexcept_expandtrycatch = 0;
    cexcept_hastrycatch = 0;
#endif
    statement->expr = fn_004e1050(statement->expr);
#if VERSION >= VERSION_GC_2_7
    if (cexcept_hastrycatch) {
        cexcept_expandtrycatch = 1;
        if (cexcept_serialize) {
            next = statement->next;
            CInline_SerializeStatement(statement);
            data_00581c36 = statement;
            last = statement;
            while (1) {
                CError_ASSERT(2428, last);
                if (last->next == next)
                    break;
                last = last->next;
            }
        } else {
            data_00581c36 = previous;
        }

        while (1) {
            CError_ASSERT(2435, previous);
            switch (previous->type) {
                case ST_RETURN:
                    CError_ASSERT(2439, previous->expr != NULL);
                case ST_EXPRESSION:
                case ST_SWITCH:
                case ST_IFGOTO:
                case ST_IFNGOTO:
                    previous->expr = fn_004e1050(previous->expr);
            }
            if (previous == statement)
                break;
            data_00581c36 = previous;
            previous = previous->next;
        }
    }
#endif
    if (temporary_object_list != NULL) {
        if (flag1 == 0) {
            if (flag2 != 0) {
                expr = statement->expr;
#if VERSION >= VERSION_GC_2_7
                CError_ASSERT(2466, expr->rtype->type != TYPECLASS || !CClass_Destructor((TypeClass *)expr->rtype));
#else
                CError_ASSERT(2194, expr->rtype->type != TYPECLASS || !CClass_Destructor((TypeClass *)expr->rtype));
#endif
                object = create_temp_object(expr->rtype);
                statement->expr = makediadicnode(create_objectnode(object), expr, 30);
            }
            saved.statement = *statement;
            statement->type = ST_EXPRESSION;
#if VERSION >= VERSION_GC_2_7
            statement = generate_temporary_object_destruction(last);
#else
            statement = generate_temporary_object_destruction(statement);
#endif
            statement = CFunc_InsertAfterStatement(saved.words[1], statement);
            statement->label = saved.statement.label;
            if (flag2 != 0)
                statement->expr = create_objectnode(object);
            else
                statement->expr = nullnode();
        } else {
#if VERSION >= VERSION_GC_2_7
            generate_temporary_object_destruction(last);
#else
            generate_temporary_object_destruction(statement);
#endif
        }
    }
}

void update_statement_dobjstacks(Statement *node)
{
    Statement *p;
    ExceptionAction *info;
    ENode *e;
    ENodeList *args;

    p = data_00581c36 = node;
    while (p != NULL) {
        currentDobjstack = current_dobjstack = p->dobjstack;
        if ((p->flags & 2) != 0) {
            currentDobjstack = currentDobjstack->next;
        } else if (p->type == ST_EXPRESSION) {
            e = p->expr;
            while (e->type == ECOMMA)
                e = e->data.diadic.left;
            if (e->type == EINDIRECT)
                e = e->data.monadic;
            if (e->type == EFUNCCALL) {
                if (e->data.funccall.funcref->type == EOBJREF &&
                    CClass_IsConstructor(e->data.funccall.funcref->data.objref) && (info = p->dobjstack) != NULL &&
                    info->kind == EAT_DESTROYLOCAL && (args = e->data.funccall.args) != NULL &&
                    args->node->type == EOBJREF && args->node->data.objref == info->data.local.object) {
                    currentDobjstack = currentDobjstack->next;
                }
            }
        }
        switch (p->type) {
            case ST_EXPRESSION:
                insert_temporary_object_destruction(p, 1, 0);
                break;
            case ST_SWITCH:
            case ST_IFGOTO:
            case ST_IFNGOTO:

                insert_temporary_object_destruction(p, 0, 1);
                break;
            case ST_RETURN:
                if (p->expr != NULL)
                    insert_temporary_object_destruction(
                        p, 0, CMach_GetFunctionResultClass((TypeFunc *)cscope_currentfunc->type) != 1);
                break;
        }
        p->dobjstack = currentDobjstack;
        data_00581c36 = p;
        p = p->next;
    }
}

void setup_exception_specification(struct Statement *statements, struct ExceptSpecList *handlers)
{
    ExceptionAction *region;
    Statement *statement;
    ExceptionAction *tail;
    CLabel *end_label;
    CLabel *start_label;
    Object *object;
    ExceptSpecList *handler;
    SInt32 handler_count;
    SInt32 handler_index;
    ExceptionAction *object_region;
    Statement *end_statement;
    Statement *assignment;
    ENode *expression;
    Statement *return_statement;

    region = lalloc(sizeof(*region));
    memclrw(region, sizeof(*region));
    region->kind = EAT_SPECIFICATION;
    for (statement = statements; statement != NULL; statement = statement->next) {
        if (statement->dobjstack != NULL) {
            tail = statement->dobjstack;
            do {
                if (tail->kind == EAT_SPECIFICATION)
                    break;
                if (tail->next == NULL) {
                    tail->next = region;
                    break;
                }
                tail = tail->next;
            } while (1);
        } else {
            statement->dobjstack = region;
        }
    }
    for (statement = statements; statement->next != NULL; statement = statement->next)
        ;
    if (statement->type != ST_GOTO && statement->type != ST_RETURN) {
        statement = CFunc_InsertAfterStatement(8, statement);
        statement->expr = NULL;
        statement->dobjstack = NULL;
        if (TYPE_FUNC(cscope_currentfunc->type)->functype != &stvoid &&
            (copts.extended_errorcheck != 0 || copts.cplusplus != 0)) {
            CError_Warning(ERR_RETURN_VALUE_EXPECTED);
        }
    }
    statement = CFunc_InsertAfterStatement(2, statement);
    start_label = newlabel();
    statement->label = start_label;
    statement->label->stmt = statement;
    statement->flags = 1;
    statement->dobjstack = NULL;
    object = create_temp_object(&exception_temp_object_type);
    if (handlers->type == NULL)
        handlers = NULL;
    handler_count = 0;
    handler = handlers;
    while (handler != NULL) {
        handler_count++;
        handler = handler->next;
    }
    region->data.specification.count = handler_count;
    region->data.specification.ids = galloc(handler_count * sizeof(*region->data.specification.ids));
    region->data.specification.label = statement->label;
    region->data.specification.info = object;
    handler_index = 0;
    for (handler = handlers; handler != NULL; handler = handler->next) {
        expression = create_type_stringconst(handler->type, handler->qual, 0);
#if VERSION >= VERSION_GC_2_7
        CError_ASSERT(1086, expression->type == ESTRINGCONST);
#else
        CError_ASSERT(1009, expression->type == ESTRINGCONST);
#endif
        region->data.specification.ids[handler_index++] =
            CInit_DeclareString(expression->data.string.data, expression->data.string.size, 0, 0);
    }
    assignment = CFunc_InsertAfterStatement(4, statement);
    assignment->expr = funccallexpr(data_00587654, create_objectrefnode(object), NULL, NULL, NULL);
    object_region = lalloc(sizeof(*object_region));
    memclrw(object_region, sizeof(*object_region));
    object_region->kind = EAT_ACTIVECATCHBLOCK;
    object_region->data.active_catch.info = object;
    object_region->data.active_catch.call_dtor = 1;
    assignment->dobjstack = object_region;
    end_statement = CFunc_InsertAfterStatement(2, assignment);
    end_label = newlabel();
    end_statement->label = end_label;
    end_statement->label->stmt = end_statement;
    end_statement->dobjstack = NULL;
    return_statement = CFunc_InsertAfterStatement(3, end_statement);
    return_statement->label = end_label;
}

void fn_004e0b20(ENode *expr)
{
#if VERSION >= VERSION_GC_2_7
    ENode *funcref = expr->data.funccall.funcref;
    if (ENODE_IS(funcref, EOBJREF)) {
        Object *func = funcref->data.objref;
        if (CExcept_CanThrowException(func, func->datatype == DVFUNC && (expr->flags & ENODE_FLAG_80) == 0))
            data_00581c30 = 1;
    } else {
        data_00581c30 = 1;
    }
#else
    data_00581c30 = 1U;
#endif
}

unsigned char fn_004e0ab0(
#if VERSION >= VERSION_GC_2_7
    Object *func,
#endif
    Statement *node)
{
    data_00581c30 = 0;
    for (; node != NULL; node = node->next) {
        switch (node->type) {
            case ST_NOP:
            case ST_LABEL:
            case ST_GOTO:
            case ST_ASM:
                break;
            case ST_RETURN:
                if (node->expr == NULL) {
                    break;
                }
            case ST_EXPRESSION:
            case ST_SWITCH:
            case ST_IFGOTO:
            case ST_IFNGOTO:
            case ST_BEGINCATCH:
            case ST_ENDCATCH:
            case ST_ENDCATCHDTOR:
            case ST_GOTOEXPR:
                CExpr_SearchExprTree(node->expr, fn_004e0b20, 2U, 54U, 55U);
#if VERSION >= VERSION_GC_2_7
                if (data_00581c30 != 0)
                    continue;
#else
                if (data_00581c30 != 0) {
                    return 1;
                }
#endif
                break;
            default:
#if VERSION >= VERSION_GC_2_7
                CError_FATAL(2698);
#else
                CError_FATAL(2414);
#endif
                break;
        }
    }
#if VERSION >= VERSION_GC_2_7
    if (data_00581c30 == 0) {
        TYPE_FUNC(cscope_currentfunc->type)->flags |= 0x400;
        return 0;
    } else {
        return 1;
    }
#else
    return 0;
#endif
}

void CExcept_ExceptionTansform(Statement *stmt)
{
#if VERSION >= VERSION_GC_2_7
    cached_objects = NULL;
#endif
    update_statement_dobjstacks(stmt);
#if VERSION >= VERSION_GC_2_7
    if (cscope_currentfunc != NULL && fn_004e0ab0(cscope_currentfunc, stmt)) {
        CError_ASSERT(2727, IS_TYPE_FUNC(cscope_currentfunc->type));
        if (TYPE_FUNC(cscope_currentfunc->type)->exspecs != NULL && copts.exceptions != 0)
            setup_exception_specification(stmt, TYPE_FUNC(cscope_currentfunc->type)->exspecs);
    }
#else
    if (cscope_currentfunc != NULL && copts.exceptions != 0 && TYPE_FUNC(cscope_currentfunc->type)->exspecs != NULL) {
        if (CException_HasThrow(stmt)) {
            setup_exception_specification(stmt, TYPE_FUNC(cscope_currentfunc->type)->exspecs);
        }
    }
#endif
}
