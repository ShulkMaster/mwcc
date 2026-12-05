#define CERROR_FILE "CScope.c"
#include "compiler/common.h"
#include "compiler/CScope.h"
#include "compiler/enode.h"
#include "compiler/objects.h"
#include "compiler/scopes.h"
#include "compiler/types.h"
#include "compiler/CClass.h"
#include "compiler/CDecl.h"
#include "compiler/CError.h"
#include "compiler/CExpr2.h"
#include "compiler/CFunc.h"
#include "compiler/CObjC.h"
#include "compiler/CPrepTokenizer.h"
#include "compiler/CodeGen.h"
#include "compiler/CompilerTools.h"
#include <string.h>

UInt8 cscope_is_member_func;

static struct TypeClass *class_path_base;
static struct HashNameNode *class_member_name;
static struct TypeClass *found_class;
static struct TemplClass *data_00580de4;
static UInt32 class_path_offset;
static UInt8 data_00580dec;
static SInt8 data_00580ded;

/* The scope separator. The linker stripped this function; its literal stays in the unit's .data, last, as the unit
   generates its functions in reverse order. */
static char *CScope_ScopeSeparator(void)
{
    return "::";
}




static NameSpaceObjectList *CScope_CopyList(NameSpaceObjectList *list)
{
    NameSpaceObjectList *first;
    NameSpaceObjectList *current;

<<<<<<< ours
    p = lalloc(sizeof(ObjectList));
    newlist = p;
    for (;;) {
        p->object = list->object;
||||||| base
    p = lalloc(sizeof(ObjectList));
    newlist = p;
    for (;;) {
        p->object.value = list->object.value;
=======
    first = current = lalloc(sizeof(NameSpaceObjectList));
    do {
        current->object = list->object;
>>>>>>> theirs
        list = list->next;
        if (!list) {
            current->next = NULL;
            break;
        } else {
            current->next = lalloc(sizeof(NameSpaceObjectList));
            current = current->next;
        }
    } while (1);

    return first;
}

static void CScope_NSIteratorInit(CScopeNSIterator *iterator, NameSpace *nspace, NameResult *result)
{
#if VERSION >= VERSION_GC_2_7
    if (nspace->usings) {
#else
    if (nspace->usings && !result->is_qualified) {
<<<<<<< ours
        iterator->nspace = NULL;
        iterator->lookup = build_namespace_scope_rec(nspace);
||||||| base
        iterator->namespaceCursor = NULL;
        iterator->scopeChain = build_namespace_scope_rec(nspace);
=======
#endif
        iterator->namespaceCursor = NULL;
        iterator->scopeChain = build_namespace_scope_rec(nspace);
>>>>>>> theirs
    } else {
        iterator->nspace = nspace;
        iterator->lookup = NULL;
    }
    iterator->result = result;
}

static Boolean CScope_NSIteratorNext(CScopeNSIterator *iterator)
{
<<<<<<< ours
    if (iterator->lookup)
        return (iterator->lookup = iterator->lookup->next) != NULL;
    if ((iterator->nspace = iterator->nspace->parent)) {
        if (iterator->nspace->usings && !iterator->result->is_qualified) {
            iterator->lookup = build_namespace_scope_rec(iterator->nspace);
            iterator->nspace = NULL;
||||||| base
    if (iterator->scopeChain)
        return (iterator->scopeChain = iterator->scopeChain->outer) != NULL;
    if ((iterator->namespaceCursor = iterator->namespaceCursor->parent)) {
        if (iterator->namespaceCursor->usings && !iterator->lookupState->is_qualified) {
            iterator->scopeChain = build_namespace_scope_rec(iterator->namespaceCursor);
            iterator->namespaceCursor = NULL;
=======
    if (iterator->scopeChain)
        return (iterator->scopeChain = iterator->scopeChain->outer) != NULL;
#if VERSION >= VERSION_GC_2_7
    if (iterator->lookupState->is_qualified)
        return 0;
#endif
    if ((iterator->namespaceCursor = iterator->namespaceCursor->parent)) {
        if (iterator->namespaceCursor->usings && !iterator->lookupState->is_qualified) {
            iterator->scopeChain = build_namespace_scope_rec(iterator->namespaceCursor);
            iterator->namespaceCursor = NULL;
>>>>>>> theirs
        }
        return 1;
    }
    return 0;
}

static NameSpaceObjectList *CScope_NSIteratorFind(CScopeNSIterator *iterator, HashNameNode *name)
{
    NameSpaceObjectList *list;

    if (iterator->lookup) {
        if (iterator->lookup->namespaces)
            return fn_0049a000(iterator->lookup, name, NULL);
        if (iterator->lookup->nspace->theclass)
            return NULL;
        if ((list = CScope_FindName(iterator->lookup->nspace, name)))
            return list;
    } else {
        if (iterator->nspace->theclass)
            return NULL;
        if ((list = CScope_FindName(iterator->nspace, name)))
            return list;
    }
    return NULL;
}

<<<<<<< ours (theirs deleted fn:NextNameSpace#1)
static Boolean NextNameSpace(CScopeNSIterator *ctx)
{
    if (ctx->lookup != NULL) {
        ctx->lookup = ctx->lookup->next;
        return ctx->lookup != NULL;
    }
    ctx->nspace = ctx->nspace->parent;
    if (ctx->nspace != NULL) {
        if (ctx->nspace->usings != NULL && !ctx->result->is_qualified) {
            ctx->lookup = build_namespace_scope_rec(ctx->nspace);
            ctx->nspace = NULL;
        }
        return 1;
    }
    return 0;
}
=======
>>>>>>> theirs











static void AmbiguousError(NameSpace *scope, NameSpace *ns, HashNameNode *name)
{
    if (name != NULL && scope != ns)
        CError_ReportError(ERR_AMBIGUOUS_ACCESS_NAME_FOUND, CError_GetQualifiedHashName(scope, name),
                           CError_GetQualifiedHashName(ns, name));
    else
        CError_ReportError(ERR_AMBIGUOUS_ACCESS_CLASS_STRUCT_UNION_MEMBER);
}

<<<<<<< ours (theirs deleted fn:CScope_FindMemberName#1)
static NameSpaceObjectList *CScope_FindMemberName(HashNameNode *name, NameSpace *nspace)
{
    NameSpaceName *entry;

    if (!nspace->is_hash)
        entry = nspace->data.list;
    else
        entry = nspace->data.hash[name->hashval & 1023];
    while (entry) {
        if (entry->name == name)
            return &entry->first;
        entry = entry->next;
    }
    return NULL;
}
=======
>>>>>>> theirs


static void CScope_AmbigNameError(NameSpace *nspace1, NameSpace *nspace2, HashNameNode *name)
{
    if (name && nspace1 != nspace2)
        CError_ReportError(ERR_AMBIGUOUS_ACCESS_NAME_FOUND, CError_GetQualifiedHashName(nspace1, name),
                           CError_GetQualifiedHashName(nspace2, name));
    else
        CError_ReportError(ERR_AMBIGUOUS_ACCESS_CLASS_STRUCT_UNION_MEMBER);
}

/* CScope_AmbigNameError for found_class's namespace, which is also left in *NSPACE1 (a local of the caller). */
static void CScope_AmbigFoundClassError(NameSpace **nspace1, NameSpace *nspace2, HashNameNode *name)
{
    *nspace1 = found_class->nspace;
    if (name && *nspace1 != nspace2)
        CError_ReportError(ERR_AMBIGUOUS_ACCESS_NAME_FOUND, CError_GetQualifiedHashName(*nspace1, name),
                           CError_GetQualifiedHashName(nspace2, name));
    else
        CError_ReportError(ERR_AMBIGUOUS_ACCESS_CLASS_STRUCT_UNION_MEMBER);
}

static inline NameSpaceLookupList *CScope_FindUsingScope(NameSpaceLookupList *scope, NameSpaceList *used)
{
    NameSpace *ancestor;
    for (; scope; scope = scope->next) {
        for (ancestor = used->nspace; ancestor; ancestor = ancestor->parent)
            if (scope->nspace == ancestor)
                return scope;
    }
#if VERSION >= VERSION_GC_2_7
    CError_FATAL(853);
#else
    CError_FATAL(835);
#endif
    return scope;
}

static Boolean ScSeen(NameSpaceLookupList *base, NameSpaceList *item)
{
    NameSpace *ns = item->nspace;
    NameSpaceLookupList *n;
    NameSpaceList *it;

    for (n = base; n != NULL; n = n->next) {
        if (n->nspace == ns)
            return 1;
        for (it = n->namespaces; it != NULL; it = it->next)
            if (it->nspace == ns)
                return 1;
    }
    return 0;
}

static void ScAdd(NameSpaceLookupList *node, NameSpaceList *item)
{
    NameSpaceList *it;

    it = lalloc(sizeof(NameSpaceList));
    it->nspace = item->nspace;
    it->next = node->next->namespaces;
    node->next->namespaces = it;
}


void CScope_Setup(void)
{
    cscope_current = cscope_root = CScope_NewHashNameSpace(NULL);
    cscope_currentclass = NULL;
    cscope_currentfunc = NULL;
    cscope_is_member_func = 0;
}

void CScope_Cleanup(void)
{
}

void CScope_GetScope(CScopeSave *save)
{
    save->current = cscope_current;
    save->currentclass = cscope_currentclass;
    save->currentfunc = cscope_currentfunc;
    save->is_member_func = cscope_is_member_func;
}

<<<<<<< ours
void CScope_SetNameSpaceScope(NameSpace *nspace, CScopeSave *save)
{
    save->current = cscope_current;
    save->currentclass = cscope_currentclass;
    save->currentfunc = cscope_currentfunc;
    save->is_member_func = cscope_is_member_func;
||||||| base
=======
static inline void CScope_SetNameSpaceScope(NameSpace *nspace, CScopeSave *save)
{
    save->nspace = cscope_current;
    save->theclass = cscope_currentclass;
    save->function = cscope_currentfunc;
    save->member_context = cscope_is_member_func;
>>>>>>> theirs

    cscope_current = nspace;
    cscope_currentclass = nspace->theclass;
    cscope_currentfunc = NULL;
    cscope_is_member_func = 0;
}

void CScope_SetClassScope(TypeClass *cls, CScopeSave *save)
{
    save->current = cscope_current;
    save->currentclass = cscope_currentclass;
    save->currentfunc = cscope_currentfunc;
    save->is_member_func = cscope_is_member_func;

    cscope_current = cls->nspace;
    cscope_currentclass = cls;
    cscope_currentfunc = NULL;
    cscope_is_member_func = 0;
}

void CScope_SetClassDefScope(TypeClass *cls, CScopeSave *save)
{
    save->current = cscope_current;
    save->currentclass = cscope_currentclass;
    save->currentfunc = cscope_currentfunc;
    save->is_member_func = cscope_is_member_func;

    cscope_current = cls->nspace;
    cscope_currentclass = cls;
}

/* Enters FUNCTION's scope, saving the current one in SAVED. */
void CScope_SetFunctionScope(Object *function, CScopeSave *saved)
{
    saved->current = cscope_current;
    saved->currentclass = cscope_currentclass;
    saved->currentfunc = cscope_currentfunc;
    saved->is_member_func = cscope_is_member_func;
    cscope_currentfunc = function;
    cscope_currentclass = NULL;
    cscope_is_member_func = FALSE;
    if ((((TypeMemberFunc *)function->type)->flags & FUNC_METHOD) != 0) {
        cscope_currentclass = ((TypeMemberFunc *)function->type)->theclass;
        cscope_current = cscope_currentclass->nspace;
        cscope_is_member_func = !((TypeMemberFunc *)function->type)->is_static;
    } else {
        cscope_current = function->nspace;
    }
}

/* Enters member function FUNCTION of THECLASS (static when IS_STATIC), saving the current scope in SAVE. */
void CScope_SetMethodScope(Object *cls, TypeClass *ns, unsigned char flag, CScopeSave *save)
{
    save->current = cscope_current;
    save->currentclass = cscope_currentclass;
    save->currentfunc = cscope_currentfunc;
    save->is_member_func = cscope_is_member_func;
    cscope_currentfunc = cls;
    cscope_currentclass = ns;
    cscope_current = ns->nspace;
    cscope_is_member_func = !flag;
}

void CScope_RestoreScope(CScopeSave *save)
{
    cscope_current = save->current;
    cscope_currentclass = save->currentclass;
    cscope_currentfunc = save->currentfunc;
    cscope_is_member_func = save->is_member_func;
}

Boolean CScope_IsEmptySymTable(void)
{
    SInt32 i;
    NameSpaceObjectList *ol;
    NameSpaceName *nsn;

    if (!cscope_root->is_hash)
        CError_FATAL(232);

    for (i = 0; i < 0x400; i++) {
        for (nsn = cscope_root->data.hash[i]; nsn != NULL; nsn = nsn->next) {
            for (ol = &nsn->first; ol != NULL; ol = ol->next) {
                if (ol->object->otype != OT_OBJECT || !CParser_IsPublicRuntimeObject(ol->object))
                    return 0;
            }
        }
    }
    return 1;
}

UInt8 CScope_IsInLocalNameSpace(NameSpace *scope)
{
    if (scope != NULL) {
        do {
            if (!scope->is_global && !scope->is_templ) {
                return 1;
            }
            scope = scope->parent;
        } while (scope != NULL);
    }
    return 0;
}

NameSpaceObjectList *CScope_FindName(NameSpace *nspace, HashNameNode *name)
{
    NameSpaceName *scan;

#if VERSION >= VERSION_GC_2_7
    for (scan = nspace->tparams; scan; scan = scan->next) {
        if (scan->name == name)
            return &scan->first;
    }
#endif

    if (!nspace->is_hash)
        scan = nspace->data.list;
    else
        scan = nspace->data.hash[name->hashval & 0x3ff];

    for (; scan; scan = scan->next) {
        if (scan->name == name)
            return &scan->first;
    }

    return NULL;
}

NameSpaceName *CScope_FindNameSpaceName(NameSpace *nspace, HashNameNode *name)
{
    NameSpaceName *scan;

#if VERSION >= VERSION_GC_2_7
    for (scan = nspace->tparams; scan; scan = scan->next) {
        if (scan->name == name)
            return scan;
    }
#endif

    if (!nspace->is_hash)
        scan = nspace->data.list;
    else
        scan = nspace->data.hash[name->hashval & 0x3ff];

    for (; scan; scan = scan->next) {
        if (scan->name == name)
            return scan;
    }

    return NULL;
}

NameSpaceObjectList *CScope_InsertNameSpaceName(NameSpace *nspace, HashNameNode *name)
{
    NameSpaceName *entry;
    if (nspace->is_global)
        entry = (NameSpaceName *)galloc(sizeof(NameSpaceName));
    else
        entry = (NameSpaceName *)lalloc(sizeof(NameSpaceName));
    entry->name = name;
    entry->first.next = NULL;
    entry->first.object = NULL;
    if (nspace->is_hash) {
        NameSpaceName **bucket = &nspace->data.hash[name->hashval & 1023];
        entry->next = *bucket;
        *bucket = entry;
    } else {
        entry->next = nspace->data.list;
        nspace->data.list = entry;
    }
    nspace->names++;
    return &entry->first;
}

NameSpaceObjectList *CScope_InsertName(NameSpace *scope, HashNameNode *name)
{
    NameSpaceName *entry;
    NameSpace *target;
    NameSpaceName *tail;
    target = scope;
    if (target->is_hash != 0) {
#if VERSION >= VERSION_GC_2_7
        CError_FATAL(387);
#else
        CError_FATAL(369);
#endif
    }
    if (target->is_global != 0) {
        entry = (NameSpaceName *)galloc(sizeof(NameSpaceName));
    } else {
        entry = (NameSpaceName *)lalloc(sizeof(NameSpaceName));
    }
    entry->next = NULL;
    entry->name = name;
    entry->first.next = NULL;
    entry->first.object = NULL;
    if (target->data.list != NULL) {
        tail = target->data.list;
        while (tail->next != NULL) {
            tail = tail->next;
        }
        tail->next = entry;
    } else {
        target->data.list = entry;
    }
    target->names += 1U;
    return &entry->first;
}

NameSpaceList *fn_0049b300(NameSpaceList *list, NameSpace *nspace)
{
    NameSpaceList *n;
    ClassList *e;

    for (n = list; n != NULL; n = n->next) {
        if (n->nspace == nspace)
            return list;
    }

    n = (NameSpaceList *)lalloc(8);
    n->next = list;
    n->nspace = nspace;
    list = n;

    if (nspace->theclass != NULL) {
        list = fn_0049b300(list, nspace->parent);
        for (e = nspace->theclass->bases; e != NULL; e = e->next) {
            list = fn_0049b300(list, e->base->nspace);
        }
    }
    return list;
}

NameSpaceList *collect_type_namespaces(NameSpaceList *acc, Type *type)
{
    FuncArg *arg;

    for (;;) {
        switch ((SInt8)type->type) {
            case TYPEPOINTER:
            case TYPEARRAY:
                type = ((TypePointer *)type)->target;
                continue;
            case TYPEENUM:
                acc = fn_0049b300(acc, ((TypeEnum *)type)->nspace);
                break;
            case TYPEFUNC:
                for (arg = ((TypeFunc *)type)->args; arg != NULL; arg = arg->next) {
                    if (arg->type != NULL)
                        acc = collect_type_namespaces(acc, arg->type);
                }
                type = ((TypeFunc *)type)->functype;
                continue;
            case TYPEMEMBERPOINTER:
                acc = collect_type_namespaces(acc, ((TypeMemberPointer *)type)->ty1);
                type = ((TypeMemberPointer *)type)->ty2;
                if (type->type != TYPECLASS)
                    break;
                /* fall through */
            case TYPECLASS:
                acc = fn_0049b300(acc, ((TypeClass *)type)->nspace);
                break;
            case TYPEVOID:
            case TYPEINT:
            case TYPEFLOAT:
            case TYPESTRUCT:
            case TYPEBITFIELD:
            case TYPETEMPLATE:
            case TYPETEMPLDEPEXPR:
                break;
            default:
#if VERSION >= VERSION_GC_2_7
                CError_FATAL(494);
#else
                CError_FATAL(476);
#endif
                break;
        }
        break;
    }
    return acc;
}

NameSpaceObjectList *CScope_ArgumentDependentNameLookup(NameSpaceObjectList *list, HashNameNode *name,
                                                        ENodeList *argNodes, char flag)
{
    NameSpaceList *scan;
    NameSpaceObjectList *iscan;
    NameSpaceObjectList *iiscan;
    NameSpaceObjectList *newlist;

    for (scan = CScope_BuildAssociatedNameSpaceList(argNodes); scan; scan = scan->next) {
        for (iscan = CScope_FindQualName(scan->nspace, name); iscan; iscan = iscan->next) {
            if (iscan->object->otype != OT_OBJECT)
                continue;
            if (((Object *)iscan->object)->type->type != TYPEFUNC)
                continue;
            if (flag && (((TypeFunc *)((Object *)iscan->object)->type)->flags & FUNC_METHOD))
                continue;

            for (iiscan = list; iiscan; iiscan = iiscan->next) {
                if (iiscan->object->otype == OT_OBJECT &&
                    CScope_IsSameObject((Object *)iiscan->object, (Object *)iscan->object))
                    break;
            }

            if (!iiscan) {
                newlist = lalloc(sizeof(NameSpaceObjectList));
                newlist->object = iscan->object;
                newlist->next = list;
                list = newlist;
            }
        }
    }

    return list;
}

NameSpace *CScope_NewHashNameSpace(HashNameNode *name)
{
    NameSpace *nspace;
    NameSpaceName **hash;
    hash = (NameSpaceName **)galloc(4096U);
    memclrw(hash, 4096U);
    nspace = (NameSpace *)galloc(sizeof(NameSpace));
    memclrw(nspace, sizeof(NameSpace));
    nspace->name = name;
    nspace->data.hash = hash;
    nspace->is_hash = 1;
    nspace->is_global = 1;
    return nspace;
}

NameSpace *CScope_NewListNameSpace(HashNameNode *name, Boolean is_global)
{
    NameSpace *ns;

    if (is_global) {
        ns = (NameSpace *)galloc(sizeof(NameSpace));
        memclrw(ns, sizeof(NameSpace));
    } else {
        ns = (NameSpace *)lalloc(sizeof(NameSpace));
        memclrw(ns, sizeof(NameSpace));
    }
    ns->name = name;
    ns->is_hash = 0;
    ns->is_global = is_global;
    return ns;
}

static inline NameSpaceList *CScope_BuildAssociatedNameSpaceList(ENodeList *enodeList)
{
    NameSpaceList *nslist = NULL;

    while (enodeList) {
        nslist = collect_type_namespaces(nslist, enodeList->node->rtype);
        enodeList = enodeList->next;
    }
    return nslist;
}

static inline Boolean CScope_IsSameObject(Object *a, Object *b)
{
    if (a == b)
        return 1;
    return (a->nspace == b->nspace) && (a->name == b->name) && iscpp_typeequal(a->type, b->type);
}

NameSpace *CScope_FindNonClassNonFunctionNS(NameSpace *nspace)
{
    while (nspace != NULL) {
        if (nspace->theclass == NULL && nspace->is_templ == '\0') {
            return nspace;
        }
        nspace = nspace->parent;
    }
    return cscope_root;
}

NameSpace *CScope_FindGlobalNS(NameSpace *scope)

{
    while (scope != NULL) {
        if (((scope->name != NULL) && (scope->theclass == NULL)) && (scope->is_global != 0)) {
            return scope;
        }
        scope = scope->parent;
    }
    return cscope_root;
}

Boolean CScope_IsStdNameSpace(NameSpace *nspace)
{
    return nspace != NULL && nspace->is_global && nspace->parent == cscope_root && nspace->name != NULL &&
           !strcmp(nspace->name->name, "std");
}

UInt8 CScope_IsEmptyNameSpace(NameSpace *nameSpace)
{
    if (nameSpace->is_hash != '\0') {
#if VERSION >= VERSION_GC_2_7
        CError_FATAL(664);
#else
        CError_FATAL(646);
#endif
    }
    return nameSpace->data.list == NULL;
}

void CScope_MergeNameSpace(NameSpace *dest, NameSpace *source)
{
    NameSpaceName *last;
    if (dest->is_hash != 0 || source->is_hash != 0) {
#if VERSION >= VERSION_GC_2_7
        CError_FATAL(678);
#else
        CError_FATAL(660);
#endif
    }
    if (dest->data.list != NULL) {
        last = dest->data.list;
        while (last->next != NULL)
            last = last->next;
        last->next = source->data.list;
    } else {
        dest->data.list = source->data.list;
    }
}

void CScope_AddObject(NameSpace *scope, HashNameNode *name, ObjBase *object)
{
    HashNameNode *lookupName;
    char kind;
    NameSpaceName **slot;
    NameSpaceObjectList *current;
    NameSpaceName *entry;
    NameSpaceObjectList *first;
    NameSpaceObjectList *newItem;
    Boolean isFunction;
    Boolean isExistingFunction;
    NameSpaceName *newEntry;

    if (!scope->is_hash)
        entry = scope->data.list;
    else
        entry = scope->data.hash[name->hashval & 1023];
    goto search;
nextEntry:
    if (entry->name != (lookupName = name))
        goto advance;
    first = &entry->first;
    goto found;
advance:
    entry = entry->next;
search:
    if (entry)
        goto nextEntry;
    first = NULL;
found:;
    if ((current = first) == NULL)
        goto addName;
    {
        newItem = scope->is_global ? (NameSpaceObjectList *)galloc(sizeof(NameSpaceObjectList))
                                   : (NameSpaceObjectList *)lalloc(sizeof(NameSpaceObjectList));
        if ((kind = object->otype) == 3 || first->object->otype == OT_NAMESPACE) {
            CError_ReportError(ERR_ILLEGAL_NAME_OVERLOADING);
            return;
        }
        if (kind == 2) {
            for (;;) {
                if (current->object->otype == OT_TYPETAG) {
                    CError_ReportError(ERR_ILLEGAL_NAME_OVERLOADING);
                    return;
                }
                if (copts.cplusplus && current->object->otype == OT_TYPE &&
                    !iscpp_typeequal(((ObjType *)object)->type, ((ObjType *)current->object)->type)) {
                    CError_ReportError(ERR_TYPENAME_REDEFINED);
                    return;
                }
                if (!current->next) {
                    current->next = newItem;
                    newItem->next = NULL;
                    newItem->object = object;
                    return;
                }
                current = current->next;
            }
        }
        if (first->object->otype == OT_TYPETAG) {
            if (copts.cplusplus && kind == 1 &&
                !iscpp_typeequal(((ObjType *)object)->type, ((ObjType *)first->object)->type)) {
                CError_ReportError(ERR_TYPENAME_REDEFINED);
                return;
            }
#if VERSION >= VERSION_GC_2_7
            if (first->next)
                CError_FATAL(739);
#else
            if (first->next)
                CError_FATAL(721);
#endif
            newItem->object = first->object;
            newItem->next = NULL;
            first->object = object;
            first->next = newItem;
            goto done;
        }
        if (!copts.cplusplus)
            goto illegalOverload;
        isFunction = kind == 5 && ((Object *)object)->type->type == TYPEFUNC;
        if (isFunction)
            goto functions;
    illegalOverload:
        CError_ReportError(ERR_ILLEGAL_NAME_OVERLOADING);
        return;
    functions:
#if VERSION >= VERSION_GC_2_7
        if (current->object->otype != OT_TYPETAG)
#else
        if ((kind = current->object->otype) != 2)
#endif
            goto checkFunction;
        current->next = (NameSpaceObjectList *)galloc(sizeof(NameSpaceObjectList));
        current->next->next = NULL;
        current->next->object = current->object;
        current->object = object;
        return;
    checkFunction:
#if VERSION >= VERSION_GC_2_7
        isExistingFunction = current->object->otype == OT_OBJECT && ((Object *)current->object)->type->type == TYPEFUNC;
#else
        isExistingFunction = kind == 5 && ((Object *)current->object)->type->type == TYPEFUNC;
#endif
        if (isExistingFunction)
            goto appendFunction;
        CError_ReportError(ERR_ILLEGAL_NAME_OVERLOADING);
        return;
    appendFunction:
        if (current->next != NULL)
            goto nextFunction;
        current->next = (NameSpaceObjectList *)galloc(sizeof(NameSpaceObjectList));
        current->next->next = NULL;
        current->next->object = object;
        return;
    nextFunction:
        current = current->next;
        goto functions;
    }
addName:
    if (scope->theclass && (scope->theclass->flags & (CLASS_IS_TEMPL | CLASS_IS_TEMPL_INST))) {
        CScope_InsertName(scope, name)->object = object;
    } else {
        if (scope->is_global)
            newEntry = (NameSpaceName *)galloc(sizeof(NameSpaceName));
        else
            newEntry = (NameSpaceName *)lalloc(sizeof(NameSpaceName));
        newEntry->name = name;
        newEntry->first.next = NULL;
        newEntry->first.object = NULL;
        if (scope->is_hash) {
            slot = &scope->data.hash[name->hashval & 1023];
            newEntry->next = *slot;
            *slot = newEntry;
        } else {
            newEntry->next = scope->data.list;
            scope->data.list = newEntry;
        }
        scope->names += 1;
        newEntry->first.object = object;
    }
done:
    return;
}

void CScope_AddGlobalObject(Object *object)
{
    object->nspace = cscope_root;
    CScope_AddObject(cscope_root, object->name, (ObjBase *)object);
}

struct NameSpaceLookupList *build_namespace_scope_rec(NameSpace *nspace)
{
    NameSpaceLookupList *rec;
    NameSpaceList head;
    NameSpaceList *scope;
    NameSpaceList *u;
    NameSpaceList *p;
    NameSpaceList *used;
    NameSpaceLookupList *r;

    rec = lalloc(12);
    memclrw(rec, 12);
    rec->nspace = nspace;
    if (nspace->parent)
        rec->next = build_namespace_scope_rec(nspace->parent);
    if (nspace->usings) {
        head.nspace = nspace;
        head.next = NULL;
        for (scope = &head; scope; scope = scope->next) {
            for (u = scope->nspace->usings; u; u = u->next) {
                for (p = &head; p; p = p->next)
                    if (p->nspace == u->nspace)
                        break;
                if (!p) {
                    p = lalloc(8);
                    p->nspace = u->nspace;
                    p->next = scope->next;
                    scope->next = p;
                }
            }
        }
        for (used = head.next; used; used = used->next) {
            r = CScope_FindUsingScope(rec, used);
            for (p = r->namespaces; p; p = p->next)
                if (p->nspace == used->nspace)
                    break;
            if (!p) {
                p = lalloc(8);
                p->nspace = used->nspace;
                p->next = r->namespaces;
                r->namespaces = p;
            }
        }
    }
    return rec;
}

NameSpaceLookupList *CScope_BuildNameSpaceLookupList(NameSpace *ns)
{
    NameSpaceLookupList *scope;
    NameSpaceLookupList root;
    NameSpaceList *namespaceEntry;
    NameSpaceList *usingEntry;

<<<<<<< ours
    root.nspace = ns;
    root.next = NULL;
    root.namespaces = NULL;
    for (scope = &root; scope != NULL; scope = scope->next) {
        if (scope->nspace != NULL) {
            for (usingEntry = scope->nspace->usings; usingEntry != NULL; usingEntry = usingEntry->next) {
||||||| base
    root.ns = ns;
    root.outer = NULL;
    root.list = NULL;
    for (scope = &root; scope != NULL; scope = scope->outer) {
        if (scope->ns != NULL) {
            for (usingEntry = scope->ns->usings; usingEntry != NULL; usingEntry = usingEntry->next) {
=======
    root.ns = ns;
    root.list = NULL;
    root.outer = NULL;
    for (scope = &root; scope != NULL; scope = scope->outer) {
        if (scope->ns != NULL) {
            for (usingEntry = scope->ns->usings; usingEntry != NULL; usingEntry = usingEntry->next) {
>>>>>>> theirs
                if (!ScSeen(&root, usingEntry)) {
                    if (scope->next == NULL) {
                        scope->next = lalloc(sizeof(NameSpaceLookupList));
                        scope->next->nspace = NULL;
                        scope->next->namespaces = NULL;
                        scope->next->next = NULL;
                    }
                    ScAdd(scope, usingEntry);
                }
            }
        }
        for (namespaceEntry = scope->namespaces; namespaceEntry != NULL; namespaceEntry = namespaceEntry->next) {
            for (usingEntry = namespaceEntry->nspace->usings; usingEntry != NULL; usingEntry = usingEntry->next) {
                if (!ScSeen(&root, usingEntry)) {
                    if (scope->next == NULL) {
                        scope->next = lalloc(sizeof(NameSpaceLookupList));
                        scope->next->nspace = NULL;
                        scope->next->namespaces = NULL;
                        scope->next->next = NULL;
                    }
                    ScAdd(scope, usingEntry);
                }
            }
        }
    }
    return root.next;
}

NameSpace *get_object_list_nspace(ObjectList *objects, Boolean *flag)
{
    Type *type;
    for (;;) {
        if (objects == NULL)
            return NULL;
        switch (objects->object->otype) {
            case OT_TYPE:
                type = ((ObjType *)objects->object)->type;
                break;
            case OT_TYPETAG:
                type = ((ObjType *)objects->object)->type;
                break;
            case OT_NAMESPACE:
                return ((ObjNameSpace *)objects->object)->nspace;
            default:
#if VERSION >= VERSION_GC_2_7
                CError_FATAL(1052);
#else
                CError_FATAL(1032);
#endif
                break;
            case OT_ENUMCONST:
            case OT_MEMBERVAR:
            case OT_OBJECT:
                objects = objects->next;
                continue;
        }
        if (type->type != TYPECLASS) {
            if (type->type == TYPETEMPLATE)
                return NULL;
            CError_ReportError(ERR_ILLEGAL_NAMESPACE);
            if (flag != NULL)
                *flag = 1;
            return NULL;
        }
        return TYPE_CLASS(type)->nspace;
    }
}

/* The path to the class (TCLASS or one of its bases, OFFSET into the object) that declares the member searched for
   (class_member_name, looked up as data_00580dec says); an ambiguous match is reported. */
BClassList *find_class_member_path(NameResult *result, TypeClass *tclass, SInt32 offset)
{
<<<<<<< ours
    Boolean fail;
    NameSpace *nspace;
    NameSpaceObjectList *list;
||||||| base
=======
    BClassList *newlist;
    SInt32 thisoffset;
    BClassList *n;
    BClassList *candidate;
>>>>>>> theirs
    ClassList *base;
<<<<<<< ours
    TypeClass *bestClass;
    BClassList *bestBase, *n;
    BClassList *candidate;
    SInt32 thisoffset;
    HashNameNode *name;
    NameSpace *left;
    NameSpace *ns;
||||||| base
    Object *obj;
    Type *type;
    NameSpace *left;
    NameSpaceObjectList *list, *scan;
    BClassList *path, *found, *node;
    Object *oldobj;
    TypeClass *saved;
    TypeClass *oldtype;
    Boolean flag;
    void *value;
=======
    BClassList *bestBase;
    TypeClass *bestClass;
    NameSpaceObjectList *list;
    NameSpace *nspace;
    Boolean fail;
>>>>>>> theirs

<<<<<<< ours
    ns = tclass->nspace;
    name = class_member_name;
    if ((list = CScope_FindMemberName(name, ns))) {
||||||| base
    left = tclass->nspace;
    scan = list = CScope_FindMemberName(left, class_member_name);
    if (scan) {
=======
    if ((list = CScope_FindName(tclass->nspace, class_member_name))) {
>>>>>>> theirs
        if (found_class) {
            if (CClass_ClassDominates(found_class, tclass))
                return NULL;
            if (CClass_ClassDominates(tclass, found_class))
                found_class = NULL;
        }

        switch (data_00580dec) {
            case 2:
                fail = 0;
                if ((nspace = get_object_list_nspace((ObjectList *)list, &fail))) {
                    if (found_class) {
                        if (found_class != tclass) {
<<<<<<< ours
                            CScope_AmbigFoundClassError(&left, tclass->nspace, class_member_name);
||||||| base
                            {
                                HashNameNode *name = class_member_name;
                                NameSpace *right = tclass->nspace;

                                left = found_class->nspace;
                                if (name && left != right)
                                    CError_ReportError(ERR_AMBIGUOUS_ACCESS_NAME_FOUND,
                                                       CError_GetQualifiedHashName(left, name),
                                                       CError_GetQualifiedHashName(right, name));
                                else
                                    CError_ReportError(ERR_AMBIGUOUS_ACCESS_CLASS_STRUCT_UNION_MEMBER);
                            }
=======
                            AmbiguousError(found_class->nspace, tclass->nspace, class_member_name);
>>>>>>> theirs
                            return NULL;
                        }
                        if (class_path_offset != offset)
                            data_00580ded = 1;
                        return NULL;
                    }

                    found_class = tclass;
                    class_path_offset = offset;
                    result->nspace = nspace;
<<<<<<< ours
                    return CScope_NewPath(tclass, NULL);
||||||| base
                    result->nspace = value;
                    return CScope_NewPath(tclass, NULL);
=======

                    newlist = lalloc(sizeof(BClassList));
                    newlist->next = NULL;
                    newlist->type = (Type *)tclass;
                    return newlist;
>>>>>>> theirs
                }
                if (fail)
                    return NULL;
                break;
            case 0:
                if (found_class) {
                    if (list->object->otype == OT_TYPETAG && result->objects->object->otype == OT_TYPETAG &&
                        ((ObjType *)list->object)->type->type == TYPECLASS &&
                        ((ObjType *)result->objects->object)->type->type == TYPECLASS &&
                        (((TypeClass *)((ObjType *)list->object)->type)->flags & CLASS_IS_TEMPL_INST) &&
                        (((TypeClass *)((ObjType *)result->objects->object)->type)->flags & CLASS_IS_TEMPL_INST) &&
<<<<<<< ours
                        ((TemplClassInst *)((ObjType *)list->object)->type)->templ ==
                            ((TemplClassInst *)((ObjType *)result->objects->object)->type)->templ) {
                        data_00580de4 = ((TemplClassInst *)((ObjType *)result->objects->object)->type)->templ;
||||||| base
                        ((Type *)(value = (void *)((ObjType *)list->object)->type))->type == TYPECLASS &&
                        (oldtype = (TypeClass *)((ObjType *)result->objects->object)->type)->type == TYPECLASS &&
                        (((TypeClass *)value)->flags & CLASS_IS_TEMPL_INST) && (oldtype->flags & CLASS_IS_TEMPL_INST) &&
                        ((TemplClassInst *)value)->classTemplate == ((TemplClassInst *)oldtype)->classTemplate) {
                        data_00580de4 = ((TemplClassInst *)oldtype)->classTemplate;
=======
                        ((TemplClassInst *)((ObjType *)list->object)->type)->classTemplate ==
                            ((TemplClassInst *)((ObjType *)result->objects->object)->type)->classTemplate) {
                        data_00580de4 = ((TemplClassInst *)((ObjType *)result->objects->object)->type)->classTemplate;
>>>>>>> theirs
                    } else {
                        if (found_class != tclass) {
<<<<<<< ours
                            CScope_AmbigNameError(found_class->nspace, tclass->nspace, class_member_name);
||||||| base
                            {
                                HashNameNode *name = class_member_name;
                                NameSpace *right = tclass->nspace;

                                left = found_class->nspace;
                                if (name && left != right)
                                    CError_ReportError(ERR_AMBIGUOUS_ACCESS_NAME_FOUND,
                                                       CError_GetQualifiedHashName(left, name),
                                                       CError_GetQualifiedHashName(right, name));
                                else
                                    CError_ReportError(ERR_AMBIGUOUS_ACCESS_CLASS_STRUCT_UNION_MEMBER);
                            }
=======
                            AmbiguousError(found_class->nspace, tclass->nspace, class_member_name);
>>>>>>> theirs
                            return NULL;
                        }
                        if (class_path_offset != offset) {
                            data_00580ded = 1;
                            return NULL;
                        }
                    }
                }

                found_class = tclass;
                class_path_offset = offset;
                result->objects = list;
                newlist = lalloc(sizeof(BClassList));
                newlist->next = NULL;
                newlist->type = (Type *)tclass;
                return newlist;
            case 1:
                for (; list; list = list->next) {
                    if (list->object->otype == OT_TYPETAG) {
                        if (found_class) {
                            if (found_class != tclass) {
<<<<<<< ours
                                CScope_AmbigNameError(found_class->nspace, tclass->nspace, class_member_name);
||||||| base
                                {
                                    HashNameNode *name = class_member_name;
                                    NameSpace *right = tclass->nspace;

                                    left = found_class->nspace;
                                    if (name && left != right)
                                        CError_ReportError(ERR_AMBIGUOUS_ACCESS_NAME_FOUND,
                                                           CError_GetQualifiedHashName(left, name),
                                                           CError_GetQualifiedHashName(right, name));
                                    else
                                        CError_ReportError(ERR_AMBIGUOUS_ACCESS_CLASS_STRUCT_UNION_MEMBER);
                                }
=======
                                AmbiguousError(found_class->nspace, tclass->nspace, class_member_name);
>>>>>>> theirs
                                return NULL;
                            }
                            if (class_path_offset != offset)
                                data_00580ded = 1;
                            return NULL;
                        }

                        found_class = tclass;
                        class_path_offset = offset;
<<<<<<< ours
                        result->type = ((ObjType *)list->object)->type;
                        return CScope_NewPath(tclass, NULL);
||||||| base
                        result->type.base = ((ObjType *)scan->object)->type;
                        return CScope_NewPath(tclass, NULL);
=======
                        result->type.base = ((ObjType *)list->object)->type;
                        newlist = lalloc(sizeof(BClassList));
                        newlist->next = NULL;
                        newlist->type = (Type *)tclass;
                        return newlist;
>>>>>>> theirs
                    }
                }
                break;
            default:
#if VERSION >= VERSION_GC_2_7
                CError_FATAL(1202);
#else
                CError_FATAL(1182);
#endif
        }
    }
<<<<<<< ours
    for (base = tclass->bases, bestBase = NULL; base; base = base->next) {
        thisoffset = base->is_virtual ? CClass_VirtualBaseOffset(class_path_base, base->base) : offset + base->offset;
        if ((candidate = find_class_member_path(result, base->base, thisoffset))) {
            n = lalloc(8);
||||||| base
    found = NULL;
    for (base = tclass->bases; base; base = base->next) {
        path = find_class_member_path(result, base->base,
                                      base->is_virtual ? CClass_VirtualBaseOffset(class_path_base, base->base)
                                                       : offset + base->offset);
        if (path) {
            node = lalloc(8);
            node->next = path;
            node->type = (Type *)tclass;
            if (found && saved == found_class) {
                if (CClass_IsMoreAccessiblePath(node, found))
                    found = node;
=======

    for (base = tclass->bases, bestBase = NULL; base; base = base->next) {
        thisoffset = base->is_virtual ? CClass_VirtualBaseOffset(class_path_base, base->base) : offset + base->offset;
        if ((candidate = find_class_member_path(result, base->base, thisoffset))) {
            n = lalloc(sizeof(BClassList));
>>>>>>> theirs
            n->next = candidate;
            n->type = (Type *)tclass;
            if (bestBase && bestClass == found_class) {
                if (CClass_IsMoreAccessiblePath(n, bestBase))
                    bestBase = n;
            } else {
                bestClass = found_class;
                bestBase = n;
            }
        }
    }
    return bestBase;
}

Boolean find_and_append_class_member_path(NameResult *scope, NameSpace *target, HashNameNode *mode, Boolean flag)
{
    BClassList *node;
    BClassList *list;

    class_path_base = target->theclass;
    found_class = NULL;
    data_00580de4 = NULL;
    class_member_name = mode;
    data_00580dec = flag;
    data_00580ded = 0;
    node = find_class_member_path(scope, class_path_base, 0);
    if (node != NULL) {
        if (data_00580de4 != NULL)
            return 1;
        if (scope->basePath != NULL) {
            list = scope->basePath;
            while (list->next != NULL)
                list = list->next;
            if ((TypeClass *)list->type != class_path_base)
                list->next = node;
            else {
                node = node->next;
                list->next = node;
            }
        } else {
            scope->basePath = node;
        }
        if (data_00580ded != 0)
            scope->isambig = 1;
        return 1;
    }
    return 0;
}

BClassList *find_base_class_path(TypeClass *theclass, TypeClass *target, unsigned int offset)
{
    BClassList *list;
    ClassList *base;
    BClassList *best;

    if (theclass == target) {
        if (found_class && class_path_offset != offset)
            CError_ReportError(ERR_AMBIGUOUS_ACCESS_CLASS_STRUCT_UNION_MEMBER);

        list = lalloc(sizeof(BClassList));
        list->next = NULL;
        list->type = (Type *)theclass;
        found_class = theclass;
        class_path_offset = offset;
        return list;
    }

#if VERSION >= VERSION_GC_2_7
    for (base = theclass->bases, best = NULL; base; base = base->next) {
#else
    best = NULL;
    for (base = theclass->bases; base; base = base->next) {
#endif
        if ((list = find_base_class_path(base->base, target,
                                         base->is_virtual ? CClass_VirtualBaseOffset(class_path_base, base->base)
                                                          : (offset + base->offset))))
            best = list;
    }

    if (best) {
        list = lalloc(sizeof(BClassList));
        list->next = best;
        list->type = (Type *)theclass;
        return list;
    }

    return NULL;
}

<<<<<<< ours
NameSpaceObjectList *fn_0049a000(NameSpaceLookupList *context, HashNameNode *name, NameSpace **outscope)
||||||| base
NameSpaceObjectList *fn_0049a000(ScopeRec *context, HashNameNode *name, NameSpace **outscope)
=======
NameSpaceObjectList *fn_0049a000(ScopeRec *context, HashNameNode *name, NameSpace **foundnspace)
>>>>>>> theirs
{
    NameSpaceObjectList *newlist;
    NameSpaceObjectList *scanOL;
    NameSpaceObjectList *existing;
    Boolean copied;
    NameSpace *found;
    NameSpaceList *scan;
    NameSpaceObjectList *candidate;
    NameSpaceObjectList *result;
    NameSpaceObjectList *tmpOL;
#if VERSION >= VERSION_GC_2_7
    NameSpaceName *scanname;
#endif

<<<<<<< ours
    if ((scope = context->nspace) != NULL) {
        if ((matches = LookupWrap(name, scope, &matches, &index)) != NULL) {
            result = matches;
||||||| base
    if ((scope = context->ns) != NULL) {
        if ((matches = LookupWrap(name, scope, &matches, &index)) != NULL) {
            result = matches;
=======
    if (context->ns) {
#if VERSION >= VERSION_GC_2_7
        for (scanname = context->ns->tparams; scanname; scanname = scanname->next) {
            if (scanname->name == name)
                return &scanname->first;
        }

        if ((tmpOL = CScope_FindName(context->ns, name))) {
#else
        if ((tmpOL = CScope_FindQualName(context->ns, name))) {
#endif
            result = tmpOL;
            found = context->ns;
>>>>>>> theirs
        } else {
            result = NULL;
            found = NULL;
        }
    } else {
        result = NULL;
        found = NULL;
    }
<<<<<<< ours
    (void)index;
    copied = 0;
    for (namespaceEntry = context->namespaces; namespaceEntry != NULL; namespaceEntry = namespaceEntry->next) {
        if ((matches = LookupInScope3(name, namespaceEntry->nspace)) == NULL)
            continue;
        if (result != NULL) {
            NameSpaceObjectList *existing;
||||||| base
    (void)index;
    copied = 0;
    for (namespaceEntry = context->list; namespaceEntry != NULL; namespaceEntry = namespaceEntry->next) {
        if ((matches = LookupInScope3(name, namespaceEntry->nspace)) == NULL)
            continue;
        if (result != NULL) {
            NameSpaceObjectList *existing;
=======
>>>>>>> theirs

    copied = 0;
    for (scan = context->list; scan; scan = scan->next) {
#if VERSION >= VERSION_GC_2_7
        if ((tmpOL = CScope_FindName(scan->nspace, name))) {
#else
        if ((tmpOL = CScope_FindQualName(scan->nspace, name))) {
#endif
            if (result) {
                for (candidate = tmpOL; candidate; candidate = candidate->next) {
                    for (existing = result; existing; existing = existing->next) {
                        if (existing->object == candidate->object)
                            break;
                        if (existing->object->otype == candidate->object->otype) {
                            switch (existing->object->otype) {
                                case OT_TYPE:
                                    if ((((ObjType *)existing->object)->type == ((ObjType *)candidate->object)->type) &&
                                        (((ObjType *)existing->object)->qual == ((ObjType *)candidate->object)->qual))
                                        goto break1;
                                    break;
                                case OT_TYPETAG:
                                    if (((ObjType *)existing->object)->type == ((ObjType *)candidate->object)->type)
                                        goto break1;
                                    break;
                                case OT_ENUMCONST:
                                    if (((ObjEnumConst *)existing->object)->type ==
                                        ((ObjEnumConst *)candidate->object)->type)
                                        goto break1;
                                    break;
                                case OT_OBJECT:
#if VERSION < VERSION_GC_2_7
                                    if (((Object *)existing->object)->type->type == TYPEFUNC)
                                        continue;
                                    if (((Object *)candidate->object)->type->type == TYPEFUNC)
                                        continue;
#endif
                                    if (((Object *)existing->object)->datatype == DALIAS) {
                                        if (((Object *)candidate->object)->datatype == DALIAS) {
                                            if (((Object *)existing->object)->u.alias.object ==
                                                ((Object *)candidate->object)->u.alias.object)
                                                goto break1;
                                        } else {
                                            if (((Object *)existing->object)->u.alias.object ==
                                                (Object *)candidate->object)
                                                goto break1;
                                        }
                                    } else {
                                        if ((((Object *)candidate->object)->datatype == DALIAS) &&
                                            (Object *)existing->object == ((Object *)candidate->object)->u.alias.object)
                                            goto break1;
                                    }
                                    break;
                            }
                        }
                    }
                break1:
#if VERSION >= VERSION_GC_2_7
                    if (!existing) {
                        if (!copied) {
                            result = CScope_CopyList(result);
                            copied = 1;
                        }
                        if (CScope_ObjectIsFunction((Object *)candidate->object)) {
                            for (scanOL = result; scanOL; scanOL = scanOL->next) {
                                if (!CScope_ObjectIsFunction((Object *)scanOL->object)) {
                                    if (scanOL->object->otype != OT_TYPETAG) {
                                        AmbiguousError(found, scan->nspace, name);
                                        break;
                                    }
                                }
                            }
                        } else if (candidate->object->otype == OT_TYPETAG) {
                            for (scanOL = result; scanOL; scanOL = scanOL->next) {
                                if (scanOL->object->otype == OT_TYPETAG) {
                                    AmbiguousError(found, scan->nspace, name);
                                    break;
                                }
                            }
                        } else {
                            for (scanOL = result; scanOL; scanOL = scanOL->next) {
                                if (scanOL->object->otype != OT_TYPETAG) {
                                    AmbiguousError(found, scan->nspace, name);
                                    break;
                                }
                            }
                        }

                        if (!scanOL) {
                            newlist = lalloc(sizeof(NameSpaceObjectList));
                            newlist->object = candidate->object;
                            newlist->next = result;
                            result = newlist;
                        }
                    }
#else
                    if (existing)
                        continue;
                    if (!copied) {
                        NameSpaceObjectList *entry;

                        for (entry = result; entry; entry = entry->next) {
                            if (CScope_ObjectIsFunction((Object *)entry->object))
                                continue;
                            AmbiguousError(found, scan->nspace, name);
                        }
                        result = CScope_CopyList(result);
                        copied = 1;
                    }
                    if (CScope_ObjectIsFunction((Object *)candidate->object)) {
                        newlist = lalloc(sizeof(NameSpaceObjectList));
                        newlist->object = candidate->object;
                        newlist->next = result;
                        result = newlist;
                    } else {
                        AmbiguousError(found, scan->nspace, name);
                    }
#endif
                }
            } else {
                result = tmpOL;
                found = scan->nspace;
            }
        }
    }

    if (foundnspace)
        *foundnspace = found;
    return result;
}

NameSpaceObjectList *find_scope_object_list(CScopeNSIterator *iterator, HashNameNode *name)
{
<<<<<<< ours
    NameSpaceObjectList *result;
    NameSpace *scope;
    NameSpaceLookupList *scopeRecord;
||||||| base
    NameSpaceObjectList *result;
    NameSpace *scope;
    ScopeRec *scopeRecord;
=======
    NameSpaceObjectList *list;
>>>>>>> theirs

<<<<<<< ours
    if ((scopeRecord = ctx->lookup) != NULL) {
        NameSpace *namespace;
        if (scopeRecord->namespaces != NULL)
            return fn_0049a000(scopeRecord, key, NULL);
        if ((namespace = scopeRecord->nspace)->theclass != NULL) {
            if (find_and_append_class_member_path(ctx->result, namespace, key, 0) != 0) {
                result = ctx->result->objects;
                ctx->result->objects = NULL;
                return result;
||||||| base
    if ((scopeRecord = ctx->scopeChain) != NULL) {
        NameSpace *namespace;
        if (scopeRecord->list != NULL)
            return fn_0049a000(scopeRecord, key, NULL);
        if ((namespace = scopeRecord->ns)->theclass != NULL) {
            if (find_and_append_class_member_path(ctx->lookupState, namespace, key, 0) != 0) {
                result = ctx->lookupState->objects;
                ctx->lookupState->objects = NULL;
                return result;
=======
    if (iterator->scopeChain) {
        if (iterator->scopeChain->list)
            return fn_0049a000(iterator->scopeChain, name, NULL);
        if (iterator->scopeChain->ns->theclass) {
            if (find_and_append_class_member_path(iterator->lookupState, iterator->scopeChain->ns, name, 0)) {
                list = iterator->lookupState->objects;
                iterator->lookupState->objects = NULL;
                return list;
            } else {
                return NULL;
>>>>>>> theirs
            }
        }

        if ((list = CScope_FindName(iterator->scopeChain->ns, name)))
            return list;
    } else {
<<<<<<< ours
        if ((scope = ctx->nspace)->theclass != NULL) {
            if (find_and_append_class_member_path(ctx->result, scope, key, 0) != 0) {
                result = ctx->result->objects;
                ctx->result->objects = NULL;
                return result;
||||||| base
        if ((scope = ctx->namespaceCursor)->theclass != NULL) {
            if (find_and_append_class_member_path(ctx->lookupState, scope, key, 0) != 0) {
                result = ctx->lookupState->objects;
                ctx->lookupState->objects = NULL;
                return result;
=======
        if (iterator->namespaceCursor->theclass) {
            if (find_and_append_class_member_path(iterator->lookupState, iterator->namespaceCursor, name, 0)) {
                list = iterator->lookupState->objects;
                iterator->lookupState->objects = NULL;
                return list;
            } else {
                return NULL;
>>>>>>> theirs
            }
        }

        if ((list = CScope_FindName(iterator->namespaceCursor, name)))
            return list;
    }

    return NULL;
}

Boolean set_parse_result_from_objects(NameResult *result, NameSpaceObjectList *objects, HashNameNode *name)
{
    if (objects->next == NULL || objects->next->object->otype == OT_TYPETAG) {
        switch (objects->object->otype) {
            case OT_NAMESPACE:
                CError_ReportError(ERR_ILLEGAL_USE_NAMESPACE_NAME);
                return 0;
            case OT_TYPE:
                result->type = ((ObjType *)objects->object)->type;
                result->qual = ((ObjType *)objects->object)->qual;
                result->object = objects->object;
                result->name = name;
                result->is_type = 1;
                break;
            case OT_TYPETAG:
                result->type = ((ObjType *)objects->object)->type;
                result->qual = 0;
                result->object = objects->object;
                result->name = name;
                result->is_type = 1;
                break;
            default:
                result->object = objects->object;
        }
    } else {
        result->objects = objects;
    }
    return 1;
}

UInt8 CScope_FindQualifiedClassMember(NameResult *holder, TypeClass *type, HashNameNode *name)
{
    Boolean success;
    NameSpaceObjectList *objects;

    memclrw(holder, sizeof(*holder));
    CDecl_CompleteType((Type *)type);
    success = find_and_append_class_member_path(holder, type->nspace, name, 0);
    if (success) {
        if ((objects = holder->objects) == NULL) {
#if VERSION >= VERSION_GC_2_7
            CError_FATAL(1780);
#else
            CError_FATAL(1723);
#endif
        }
        holder->objects = NULL;
        success = set_parse_result_from_objects(holder, objects, name);
        if (success && holder->type == NULL) {
            return 1;
        }
        CError_ReportError(ERR_ILLEGAL_USE_TEMPLATE_ARGUMENT_DEPENDENT_TYPE, name->name);
    }
    return 0;
}

NameSpace *find_name_nspace(NameResult *result, NameSpace *nspace, HashNameNode *name)
{
    Boolean local;
    NameSpace *found;
    NameSpaceList *using;
<<<<<<< ours
    NameSpaceLookupList *scope;
    ObjectList *list;
||||||| base
    ScopeRec *scope;
    ObjectList *list;
=======
    ScopeRec *scope;
    NameSpaceObjectList *list;
>>>>>>> theirs

    local = 0;
    if (nspace->theclass != NULL) {
        if (find_and_append_class_member_path(result, nspace, name, 2) != 0) {
            nspace = result->nspace;
            result->nspace = NULL;
            return nspace;
        }
        return NULL;
    }

    if ((list = CScope_FindQualName(nspace, name)) != NULL &&
        get_object_list_nspace((ObjectList *)list, &local) != NULL)
        return nspace;

    if (local == 0 && nspace->usings != NULL) {
        found = NULL;
<<<<<<< ours
        for (scope = CScope_BuildNameSpaceLookupList(nspace); scope != NULL; scope = scope->next) {
            for (using = scope->namespaces; using != NULL; using = using->next) {
                ObjectList *usingList;
||||||| base
        for (scope = CScope_BuildNameSpaceLookupList(nspace); scope != NULL; scope = scope->outer) {
            for (using = scope->list; using != NULL; using = using->next) {
                ObjectList *usingList;
=======
        for (scope = CScope_BuildNameSpaceLookupList(nspace); scope != NULL; scope = scope->outer) {
            for (using = scope->list; using != NULL; using = using->next) {
>>>>>>> theirs
                nspace = using->nspace;
                if ((list = CScope_FindQualName(nspace, name)) != NULL &&
                    (nspace = get_object_list_nspace((ObjectList *)list, &local)) != NULL) {
                    if (found != NULL && nspace != found)
                        CError_ReportError(ERR_AMBIGUOUS_ACCESS_CLASS_STRUCT_UNION_MEMBER);
                    found = nspace;
                }
                if (local != 0)
                    return NULL;
            }
            if (found != NULL)
                return found;
        }
    }
    return NULL;
}

NameSpaceObjectList *find_namespace_object(NameResult *state, NameSpace *nspace, HashNameNode *name,
                                           NameSpace **foundSpace)
{
    NameSpaceObjectList *result;
<<<<<<< ours
    NameSpaceObjectList *lookupResult;
    NameSpaceLookupList *usingSpace;
||||||| base
    NameSpaceObjectList *lookupResult;
    ScopeRec *usingSpace;
=======
    ScopeRec *usingSpace;
>>>>>>> theirs
    NameSpaceObjectList *usingResult;
    NameSpaceObjectList *classResult;
    if (nspace->theclass != NULL) {
        CDecl_CompleteType((Type *)nspace->theclass);
        if (find_and_append_class_member_path(state, nspace, name, 0) != 0) {
            classResult = state->objects;
            state->objects = NULL;
            return classResult;
        }
        return NULL;
    }
    if ((result = CScope_FindQualName(nspace, name)) != NULL) {
        *foundSpace = nspace;
        return result;
    }
    if (nspace->usings != NULL) {
        usingSpace = CScope_BuildNameSpaceLookupList(nspace);
        while (usingSpace != NULL) {
            usingResult = fn_0049a000(usingSpace, name, foundSpace);
            if (usingResult != NULL) {
                return usingResult;
            }
            usingSpace = usingSpace->next;
        }
    }
    return NULL;
}

Boolean find_type_name_in_scope(NameResult *out, NameSpace *scope, HashNameNode *name)
{
<<<<<<< ours
    NameSpaceObjectList *s;
    NameSpaceObjectList *p;
    NameSpaceList *ol;
    NameSpaceLookupList *nl;
    NameSpace *obj;
    SInt32 offset;
    NameSpace *lastobj;
||||||| base
    NameSpaceObjectList *s;
    NameSpaceObjectList *p;
    NameSpaceList *ol;
    ScopeRec *nl;
    NameSpace *obj;
    SInt32 offset;
    NameSpace *lastobj;
=======
    NameSpaceObjectList *list;
    NameSpaceList *scan;
    ScopeRec *lookup;
    Type *best;
    NameSpace *bestnspace;
>>>>>>> theirs

    if (scope->theclass != NULL) {
        CDecl_CompleteType((Type *)scope->theclass);
        if (find_and_append_class_member_path(out, scope, name, 1))
            return 1;
        return 0;
    }

<<<<<<< ours
    if ((p = FindInScope(scope, name)) != NULL) {
        while (p != NULL) {
            if (p->object->otype == OT_TYPETAG) {
                out->type = ((ObjType *)p->object)->type;
||||||| base
    if ((p = FindInScope(scope, name)) != NULL) {
        while (p != NULL) {
            if (p->object->otype == OT_TYPETAG) {
                out->type.base = ((ObjType *)p->object)->type;
=======
    if ((list = CScope_FindQualName(scope, name)) != NULL) {
        for (; list != NULL; list = list->next) {
            if (list->object->otype == OT_TYPETAG) {
                out->type.base = ((ObjType *)list->object)->type;
>>>>>>> theirs
                return 1;
            }
        }
    }

    if (scope->usings != NULL) {
<<<<<<< ours
        offset = 0;
        for (nl = CScope_BuildNameSpaceLookupList(scope); nl != NULL; nl = nl->next) {
            for (ol = nl->namespaces; ol != NULL; ol = ol->next) {
                obj = ol->nspace;
                for (p = FindInScope((NameSpace *)(void *)obj, name); p != NULL; p = p->next) {
                    if (p->object->otype == OT_TYPETAG) {
                        if (offset != 0 && offset != (SInt32)((ObjType *)p->object)->type) {
                            if (!(name == NULL || obj == lastobj)) {
                                CError_ReportError(ERR_AMBIGUOUS_ACCESS_NAME_FOUND,
                                                   CError_GetQualifiedHashName(obj, name),
                                                   CError_GetQualifiedHashName(lastobj, name));
                            } else {
                                CError_ReportError(ERR_AMBIGUOUS_ACCESS_CLASS_STRUCT_UNION_MEMBER);
                            }
                        }
                        offset = (SInt32)((ObjType *)p->object)->type;
                        lastobj = ol->nspace;
||||||| base
        offset = 0;
        for (nl = CScope_BuildNameSpaceLookupList(scope); nl != NULL; nl = nl->outer) {
            for (ol = nl->list; ol != NULL; ol = ol->next) {
                obj = ol->nspace;
                for (p = FindInScope((NameSpace *)(void *)obj, name); p != NULL; p = p->next) {
                    if (p->object->otype == OT_TYPETAG) {
                        if (offset != 0 && offset != (SInt32)((ObjType *)p->object)->type) {
                            if (!(name == NULL || obj == lastobj)) {
                                CError_ReportError(ERR_AMBIGUOUS_ACCESS_NAME_FOUND,
                                                   CError_GetQualifiedHashName(obj, name),
                                                   CError_GetQualifiedHashName(lastobj, name));
                            } else {
                                CError_ReportError(ERR_AMBIGUOUS_ACCESS_CLASS_STRUCT_UNION_MEMBER);
                            }
                        }
                        offset = (SInt32)((ObjType *)p->object)->type;
                        lastobj = ol->nspace;
=======
        best = NULL;
        for (lookup = CScope_BuildNameSpaceLookupList(scope); lookup != NULL; lookup = lookup->outer) {
            for (scan = lookup->list; scan != NULL; scan = scan->next) {
                for (list = CScope_FindQualName(scan->nspace, name); list != NULL; list = list->next) {
                    if (list->object->otype == OT_TYPETAG) {
                        if (best != NULL && best != ((ObjType *)list->object)->type)
                            AmbiguousError(scan->nspace, bestnspace, name);
                        best = ((ObjType *)list->object)->type;
                        bestnspace = scan->nspace;
>>>>>>> theirs
                        break;
                    }
                }
            }
<<<<<<< ours
            if (offset != 0) {
                out->type = (Type *)offset;
||||||| base
            if (offset != 0) {
                out->type.base = (Type *)offset;
=======
            if (best != NULL) {
                out->type.base = best;
>>>>>>> theirs
                return 1;
            }
        }
    }
    return 0;
}

Type *CScope_GetType(NameSpace *nspace, HashNameNode *name, UInt32 *qual)
{
    CScopeNSIterator iterator;
    NameResult result;
    NameSpaceObjectList *list;

    memclrw(&result, sizeof(result));
    CScope_NSIteratorInit(&iterator, nspace, &result);

<<<<<<< ours
    memclrw(&state, sizeof(NameResult));
    if (nspace->usings != NULL && !state.is_qualified) {
        ctx.nspace = NULL;
        ctx.lookup = build_namespace_scope_rec(nspace);
    } else {
        ctx.nspace = nspace;
        ctx.lookup = NULL;
    }
    ctx.result = &state;
||||||| base
    memclrw(&state, sizeof(NameResult));
    if (nspace->usings != NULL && !state.is_qualified) {
        ctx.namespaceCursor = NULL;
        ctx.scopeChain = build_namespace_scope_rec(nspace);
    } else {
        ctx.namespaceCursor = nspace;
        ctx.scopeChain = NULL;
    }
    ctx.lookupState = &state;
=======
>>>>>>> theirs
    do {
        for (list = find_scope_object_list(&iterator, name); list; list = list->next) {
            if (list->object->otype == OT_TYPETAG) {
                if (qual)
                    *qual = 0;
                return ((ObjType *)list->object)->type;
            }
<<<<<<< ours
        }
        if (ctx.lookup != NULL) {
            ctx.lookup = ctx.lookup->next;
            more = (ctx.lookup != NULL);
        } else {
            ctx.nspace = ctx.nspace->parent;
            if (ctx.nspace != NULL) {
                if (ctx.nspace->usings != NULL && !ctx.result->is_qualified) {
                    ctx.lookup = build_namespace_scope_rec(ctx.nspace);
                    ctx.nspace = NULL;
                }
                more = 1;
            } else {
                more = 0;
||||||| base
        }
        if (ctx.scopeChain != NULL) {
            ctx.scopeChain = ctx.scopeChain->outer;
            more = (ctx.scopeChain != NULL);
        } else {
            ctx.namespaceCursor = ctx.namespaceCursor->parent;
            if (ctx.namespaceCursor != NULL) {
                if (ctx.namespaceCursor->usings != NULL && !ctx.lookupState->is_qualified) {
                    ctx.scopeChain = build_namespace_scope_rec(ctx.namespaceCursor);
                    ctx.namespaceCursor = NULL;
                }
                more = 1;
            } else {
                more = 0;
=======
            if (list->object->otype == OT_TYPE) {
                if (qual)
                    *qual = ((ObjType *)list->object)->qual;
                return ((ObjType *)list->object)->type;
>>>>>>> theirs
            }
        }
    } while (CScope_NSIteratorNext(&iterator));

    return NULL;
}

Type *CScope_GetTagType(NameSpace *nspace, HashNameNode *name)
{
    CScopeNSIterator iterator;
    NameResult result;
    NameSpaceObjectList *list;

    memclrw(&result, sizeof(result));
    CScope_NSIteratorInit(&iterator, nspace, &result);

<<<<<<< ours
    memclrw(&state, sizeof(NameResult));
    if (nspace->usings != NULL && !state.is_qualified) {
        ctx.nspace = NULL;
        ctx.lookup = build_namespace_scope_rec(nspace);
    } else {
        ctx.nspace = nspace;
        ctx.lookup = NULL;
    }
    ctx.result = &state;
||||||| base
    memclrw(&state, sizeof(NameResult));
    if (nspace->usings != NULL && !state.is_qualified) {
        ctx.namespaceCursor = NULL;
        ctx.scopeChain = build_namespace_scope_rec(nspace);
    } else {
        ctx.namespaceCursor = nspace;
        ctx.scopeChain = NULL;
    }
    ctx.lookupState = &state;
=======
>>>>>>> theirs
    do {
        for (list = find_scope_object_list(&iterator, name); list; list = list->next) {
            if (list->object->otype == OT_TYPETAG)
                return ((ObjType *)list->object)->type;
        }
    } while (CScope_NSIteratorNext(&iterator));

    return NULL;
}

<<<<<<< ours (theirs deleted fn:parse_qualified_templdep_type#1)
Boolean parse_qualified_templdep_type(NameResult *context, Type *qualifier, Boolean allowToken328)
{
    TypeTemplDep *node;
    TypeTemplDep *qualifiedType;
    SInt16 token;
    SInt32 savedState;

    CPrep_GetBufferedTokenPosition(&savedState);
    CError_ASSERT(1967, CPrepTokenizer_GetNextToken() == 0x174);
    for (;;) {
        token = CPrepTokenizer_GetNextToken();
        if (token == 0x148 && allowToken328) {
            if (!CParser_ParseOperatorName(NULL, 1))
                return 0;
            node = CDecl_NewTemplDepType(1);
            node->u.qual.type = (TypeTemplDep *)qualifier;
            node->u.qual.name = data_00587fa0;
            CPrep_SetBufferedTokenPosition(&savedState);
            CPrepTokenizer_GetNextToken();
            tk = CPrepTokenizer_GetNextToken();
            context->type = (Type *)node;
            return 1;
        } else if (token == -3) {
            node = CDecl_NewTemplDepType(1);
            node->u.qual.type = (TypeTemplDep *)qualifier;
            node->u.qual.name = data_00587fa0;
            tk = token;
            CPrep_GetBufferedTokenPosition(&savedState);
            token = CPrepTokenizer_GetNextToken();
            data_00587fa0 = node->u.qual.name;
            if (token == 0x174) {
                qualifier = (Type *)node;
                continue;
            }
            if (token == 0x3c) {
                tk = token;
                qualifiedType = node;
                node = CDecl_NewTemplDepType(4);
                node->u.qualtempl.type = qualifiedType;
                node->u.qualtempl.args = CTemplateNew_ParseTemplateArguments(
                    NULL, 1); /* CTemplateNew_ParseTemplateArguments returns the template argument list. */
                CPrep_GetBufferedTokenPosition(&savedState);
                token = CPrepTokenizer_GetNextToken();
                if (token == 0x174) {
                    qualifier = (Type *)node;
                    continue;
                }
            }
            CPrep_SetBufferedTokenPosition(&savedState);
            context->type = (Type *)node;
            return 1;
        } else {
            break;
        }
    }
    CPrep_SetBufferedTokenPosition(&savedState);
    context->type = qualifier;
    return 1;
}
=======
>>>>>>> theirs

Boolean parse_name_in_namespace(NameResult *result, NameSpace *nspace)
{
    NameSpaceObjectList *list;
    HashNameNode *saveidentifier;
    TemplClass *tclass;
    Boolean flag = 0;

    do {
        switch (tk) {
#if VERSION >= VERSION_GC_2_7
            case TK_TEMPLATE:
                if ((tk = CPrepTokenizer_GetNextToken()) != TK_IDENTIFIER) {
                    CError_ReportError(ERR_IDENTIFIER_EXPECTED);
                    return 0;
                }
#endif
            case TK_IDENTIFIER:
                saveidentifier = data_00587fa0;
                if (CPrepTokenizer_GetNextTokenAndRestorePosition() == TK_COLON_COLON) {
                    tk = CPrepTokenizer_GetNextToken();
                    nspace = find_name_nspace(result, nspace, saveidentifier);
                    if (!nspace)
                        return 0;
                    result->is_qualified = 1;
                    tk = CPrepTokenizer_GetNextToken();
                    continue;
                }
                break;
            case TK_OPERATOR:
#if VERSION >= VERSION_GC_2_7
                if (!CParser_ParseOperatorName(NULL, 1, 1))
#else
                if (!CParser_ParseOperatorName(NULL, 1))
#endif
                    return 0;
                CPrep_UngetToken();
                saveidentifier = data_00587fa0;
                break;
            case TK_COMPL:
#if VERSION >= VERSION_GC_2_7
                if (!CScope_CheckDtorName(nspace->theclass, &flag))
                    return 0;
                saveidentifier = destructor_name;
                flag = 1;
                break;
#else
                if (nspace->theclass != NULL) {
                    tk = CPrepTokenizer_GetNextToken();
                    if (tk == TK_IDENTIFIER) {
                        if (nspace->theclass->classname == data_00587fa0 ||
                            CScope_GetType(cscope_current, data_00587fa0, NULL) == (Type *)nspace->theclass) {
                            saveidentifier = destructor_name;
                            flag = 1;
                            break;
                        } else {
                            CError_ReportError(ERR_EXPRESSION_SYNTAX_ERROR);
                            return 0;
                        }
                    }
                }
                CError_ReportError(ERR_IDENTIFIER_EXPECTED);
                return 0;
#endif
            default:
                CError_ReportError(ERR_IDENTIFIER_EXPECTED);
                return 0;
        }

        if (!(list = find_namespace_object(result, nspace, saveidentifier, &result->nspace)) ||
            !set_parse_result_from_objects(result, list, saveidentifier)) {
            if (flag) {
                result->is_destructor = 1;
                return 1;
            }
            if (nspace->theclass && !(nspace->theclass->flags & CLASS_COMPLETED))
                CError_ReportError(ERR_ILLEGAL_USE_INCOMPLETE_STRUCT_UNION_CLASS, nspace->theclass, 0);
            else
                CError_ReportError(ERR_UNDEFINED_IDENTIFIER, saveidentifier->name);
            return 0;
        }
<<<<<<< ours
        if (scope->type != NULL && scope->type->type == TYPECLASS &&
            CPrepTokenizer_GetNextTokenAndRestorePosition() == 0x3c) {
            typeClass = (TemplClass *)scope->type;
            if (typeClass->theclass.flags & CLASS_IS_TEMPL_INST) {
                typeClass = ((TemplClassInst *)typeClass)->templ;
            } else if ((typeClass->theclass.flags & CLASS_IS_TEMPL) == 0) {
||||||| base
        if (scope->type.base != NULL && scope->type.base->type == TYPECLASS &&
            CPrepTokenizer_GetNextTokenAndRestorePosition() == 0x3c) {
            typeClass = (TemplClass *)scope->type.base;
            if (typeClass->base.flags & CLASS_IS_TEMPL_INST) {
                typeClass = (TemplClass *)((TemplClassInst *)typeClass)->classTemplate;
            } else if ((typeClass->base.flags & CLASS_IS_TEMPL) == 0) {
=======

        if (result->type.base && result->type.base->type == TYPECLASS &&
            CPrepTokenizer_GetNextTokenAndRestorePosition() == '<') {
            tclass = (TemplClass *)result->type.base;
            if (tclass->base.flags & CLASS_IS_TEMPL_INST)
                tclass = (TemplClass *)((TemplClassInst *)tclass)->classTemplate;
            else if (!(tclass->base.flags & CLASS_IS_TEMPL))
>>>>>>> theirs
                return 1;

            tk = CPrepTokenizer_GetNextToken();
<<<<<<< ours
            scope->type = fn_004ef5d0(typeClass);
            if (scope->type->type == TYPECLASS && CPrepTokenizer_GetNextTokenAndRestorePosition() == 0x174) {
||||||| base
            scope->type.base = fn_004ef5d0(typeClass);
            if (scope->type.base->type == TYPECLASS && CPrepTokenizer_GetNextTokenAndRestorePosition() == 0x174) {
=======
            result->type.base = fn_004ef5d0(tclass);
            if (result->type.base->type == TYPECLASS &&
                CPrepTokenizer_GetNextTokenAndRestorePosition() == TK_COLON_COLON) {
>>>>>>> theirs
                CPrepTokenizer_GetNextToken();
                tk = CPrepTokenizer_GetNextToken();
<<<<<<< ours
                scope->is_qualified = 1;
                ns = ((TypeClass *)scope->type)->nspace;
                scope->type = NULL;
                scope->object = NULL;
||||||| base
                scope->is_qualified = 1;
                ns = ((TypeClass *)scope->type.base)->nspace;
                scope->type.base = NULL;
                scope->object = NULL;
=======
                result->is_qualified = 1;
                nspace = ((TypeClass *)result->type.base)->nspace;
                result->type.base = NULL;
                result->object = NULL;
>>>>>>> theirs
                continue;
            }
        }

        return 1;
    } while (1);
}

#if VERSION >= VERSION_GC_2_7
Boolean parse_qualified_templdep_type(NameResult *context, Type *qualifier, Boolean flag1, Boolean flag2)
#else
Boolean parse_qualified_templdep_type(NameResult *context, Type *qualifier, Boolean allowToken328)
#endif

{
    TypeTemplDep *node;
    TypeTemplDep *qualifiedType;
    SInt16 token;
    SInt32 savedState;

    CPrep_GetBufferedTokenPosition(&savedState);
#if VERSION >= VERSION_GC_2_7
    CError_ASSERT(2026, CPrepTokenizer_GetNextToken() == TK_COLON_COLON);
#else
    CError_ASSERT(1967, CPrepTokenizer_GetNextToken() == TK_COLON_COLON);
#endif
    for (;;) {
        token = CPrepTokenizer_GetNextToken();
#if VERSION >= VERSION_GC_2_7
        if (token == TK_OPERATOR && flag1) {
#else
        if (token == TK_OPERATOR && allowToken328) {
#endif
#if VERSION >= VERSION_GC_2_7
            if (!CParser_ParseOperatorName(NULL, 1, 1))
#else
            if (!CParser_ParseOperatorName(NULL, 1))
#endif
                return 0;
            node = CDecl_NewTemplDepType(1);
            node->u.qual.type = (TypeTemplDep *)qualifier;
            node->u.qual.name = data_00587fa0;
            CPrep_SetBufferedTokenPosition(&savedState);
            CPrepTokenizer_GetNextToken();
            tk = CPrepTokenizer_GetNextToken();
            context->type.base = (Type *)node;
            return 1;
        }

#if VERSION >= VERSION_GC_2_7
        if (token == TK_TEMPLATE) {
            if (CPrepTokenizer_GetNextToken() != TK_IDENTIFIER) {
                CError_ReportError(ERR_IDENTIFIER_EXPECTED);
                return 0;
            }

            CPrep_GetBufferedTokenPosition(&savedState);
            node = CDecl_NewTemplDepType(1);
            node->u.qual.type = (TypeTemplDep *)qualifier;
            node->u.qual.name = data_00587fa0;
            if ((token = CPrepTokenizer_GetNextToken()) != '<') {
                CError_ReportError(ERR_LESS_EXPECTED);
                return 0;
            }
            tk = token;
            qualifiedType = CDecl_NewTemplDepType(4);
            qualifiedType->u.qualtempl.type = node;
            qualifiedType->u.qualtempl.args = CTemplateNew_ParseTemplateArguments(NULL, 1);
            CPrep_GetBufferedTokenPosition(&savedState);
            if (CPrepTokenizer_GetNextToken() == TK_COLON_COLON) {
                qualifier = (Type *)qualifiedType;
                continue;
            } else {
                CPrep_SetBufferedTokenPosition(&savedState);
                context->type.base = (Type *)qualifiedType;
                return 1;
            }
        }
#endif

        if (token == TK_IDENTIFIER) {
            node = CDecl_NewTemplDepType(1);
            node->u.qual.type = (TypeTemplDep *)qualifier;
            node->u.qual.name = data_00587fa0;
            tk = token;

            CPrep_GetBufferedTokenPosition(&savedState);
            token = CPrepTokenizer_GetNextToken();
            data_00587fa0 = node->u.qual.name;
            if (token == TK_COLON_COLON) {
                qualifier = (Type *)node;
                continue;
            }

#if VERSION >= VERSION_GC_2_7
            if (token == '<' && !flag2) {
#else
            if (token == '<') {
#endif
                tk = token;
                qualifiedType = node;
                node = CDecl_NewTemplDepType(4);
                node->u.qualtempl.type = qualifiedType;
                node->u.qualtempl.args = CTemplateNew_ParseTemplateArguments(NULL, 1);

                CPrep_GetBufferedTokenPosition(&savedState);
                if (CPrepTokenizer_GetNextToken() == TK_COLON_COLON) {
                    qualifier = (Type *)node;
                    continue;
                }
            }

            CPrep_SetBufferedTokenPosition(&savedState);
            context->type.base = (Type *)node;
            return 1;
        }

        break;
    }

    CPrep_SetBufferedTokenPosition(&savedState);
    context->type.base = qualifier;
    return 1;
}

Boolean CScope_ParseExprName(NameResult *result)
{
    CScopeNSIterator iterator;
    HashNameNode *name;
    NameSpaceObjectList *list;
#if VERSION >= VERSION_GC_2_7
    Boolean flag;
#endif

    if (!copts.cplusplus) {
        memclrw(result, sizeof(*result));
        if (tk != TK_IDENTIFIER) {
            CError_ReportError(ERR_IDENTIFIER_EXPECTED);
            return 0;
        }

        name = data_00587fa0;
<<<<<<< ours
        base = cscope_current;
        if (base->usings != NULL && scope->is_qualified == 0) {
            cursor.nspace = NULL;
            cursor.lookup = build_namespace_scope_rec(base);
        } else {
            cursor.nspace = base;
            cursor.lookup = NULL;
        }
        cursor.result = scope;
||||||| base
        base = cscope_current;
        if (base->usings != NULL && scope->is_qualified == 0) {
            cursor.namespaceCursor = NULL;
            cursor.scopeChain = build_namespace_scope_rec(base);
        } else {
            cursor.namespaceCursor = base;
            cursor.scopeChain = NULL;
        }
        cursor.lookupState = scope;
=======
        CScope_NSIteratorInit(&iterator, cscope_current, result);
>>>>>>> theirs
        do {
<<<<<<< ours
            entry = find_scope_object_list(&cursor, name);
            if (entry != NULL && entry->object->otype != OT_TYPETAG) {
                NameSpace *which;
                if (cursor.lookup != NULL)
                    which = cursor.lookup->nspace;
                else
                    which = cursor.nspace;
                scope->nspace = which;
                return set_parse_result_from_objects(scope, entry, name);
            }
            if (cursor.lookup != NULL) {
                cursor.lookup = cursor.lookup->next;
                moreScopes = (cursor.lookup != NULL);
            } else {
                cursor.nspace = cursor.nspace->parent;
                if (cursor.nspace != NULL) {
                    if (cursor.nspace->usings != NULL && cursor.result->is_qualified == 0) {
                        cursor.lookup = build_namespace_scope_rec(cursor.nspace);
                        cursor.nspace = NULL;
                    }
                    moreScopes = 1;
                } else {
                    moreScopes = 0;
                }
||||||| base
            entry = find_scope_object_list(&cursor, name);
            if (entry != NULL && entry->object->otype != OT_TYPETAG) {
                NameSpace *which;
                if (cursor.scopeChain != NULL)
                    which = cursor.scopeChain->ns;
                else
                    which = cursor.namespaceCursor;
                scope->nspace = which;
                return set_parse_result_from_objects(scope, entry, name);
            }
            if (cursor.scopeChain != NULL) {
                cursor.scopeChain = cursor.scopeChain->outer;
                moreScopes = (cursor.scopeChain != NULL);
            } else {
                cursor.namespaceCursor = cursor.namespaceCursor->parent;
                if (cursor.namespaceCursor != NULL) {
                    if (cursor.namespaceCursor->usings != NULL && cursor.lookupState->is_qualified == 0) {
                        cursor.scopeChain = build_namespace_scope_rec(cursor.namespaceCursor);
                        cursor.namespaceCursor = NULL;
                    }
                    moreScopes = 1;
                } else {
                    moreScopes = 0;
                }
=======
            if ((list = find_scope_object_list(&iterator, name)) && (list->object->otype != OT_TYPETAG)) {
                result->nspace = iterator.scopeChain ? iterator.scopeChain->ns : iterator.namespaceCursor;
                return set_parse_result_from_objects(result, list, name);
>>>>>>> theirs
            }
        } while (CScope_NSIteratorNext(&iterator));

<<<<<<< ours
    if ((tk == TK_COLON_COLON || tk == TK_IDENTIFIER) && CScope_ParseQualifiedNameSpace(scope, 1)) {
        if (scope->type != NULL)
            return 1;
        if (scope->nspace == NULL)
            CError_FATAL(2185);
||||||| base
    if ((tk == TK_COLON_COLON || tk == TK_IDENTIFIER) && CScope_ParseQualifiedNameSpace(scope, 1)) {
        if (scope->type.base != NULL)
            return 1;
        if (scope->nspace == NULL)
            CError_FATAL(2185);
=======
        result->nspace = cscope_current;
        result->name = name;
        return 1;
>>>>>>> theirs
    } else {
#if VERSION >= VERSION_GC_2_7
        if ((tk == TK_COLON_COLON || tk == TK_IDENTIFIER) && CScope_ParseQualifiedNameSpace(result, 1, 1)) {
            if (result->type.base)
                return 1;
            CError_ASSERT(2313, result->nspace);
        } else {
#else
        if ((tk == TK_COLON_COLON || tk == TK_IDENTIFIER) && CScope_ParseQualifiedNameSpace(result, 1)) {
            if (result->type.base)
                return 1;
            CError_ASSERT(2185, result->nspace);
        } else {
#endif
            memclrw(result, sizeof(*result));
            result->nspace = cscope_current;
        }

        switch (tk) {
#if VERSION >= VERSION_GC_2_7
            case TK_TEMPLATE:
                if (!result->is_qualified)
                    CError_ReportError(ERR_ILLEGAL_USE_TEMPLATE_PREFIX);

                if ((tk = CPrepTokenizer_GetNextToken()) != TK_IDENTIFIER) {
                    CError_ReportError(ERR_IDENTIFIER_EXPECTED);
                    return 0;
                }
#endif
            case TK_IDENTIFIER:
                name = data_00587fa0;
                break;
            case TK_OPERATOR:
#if VERSION >= VERSION_GC_2_7
                if (!CParser_ParseOperatorName(NULL, 1, 1))
#else
                if (!CParser_ParseOperatorName(NULL, 1))
#endif
                    return 0;
                name = data_00587fa0;
                CPrep_UngetToken();
                break;
            case TK_COMPL:
#if VERSION >= VERSION_GC_2_7
                if (!CScope_CheckDtorName(result->nspace->theclass, &flag))
                    return 0;
                if (flag) {
                    result->is_destructor = 1;
                    return 1;
                }
                name = destructor_name;
                break;
#else
                if (result->nspace->theclass != NULL) {
                    tk = CPrepTokenizer_GetNextToken();
                    if (tk == TK_IDENTIFIER) {
                        if (result->nspace->theclass->classname == data_00587fa0 ||
                            CScope_GetType(cscope_current, data_00587fa0, NULL) == (Type *)result->nspace->theclass) {
                            if (CClass_Destructor(result->nspace->theclass) == NULL) {
                                result->is_destructor = 1;
                                return 1;
                            }
                            name = destructor_name;
                            break;
                        }
                        CError_ReportError(ERR_EXPRESSION_SYNTAX_ERROR);
                        return 0;
                    }
                }
                CError_ReportError(ERR_IDENTIFIER_EXPECTED);
                return 0;
#endif
            default:
                CError_ReportError(ERR_IDENTIFIER_EXPECTED);
                return 0;
        }

<<<<<<< ours
    nspace = scope->nspace;
    if (nspace->usings != NULL && scope->is_qualified == 0) {
        cursor.nspace = NULL;
        cursor.lookup = build_namespace_scope_rec(nspace);
    } else {
        cursor.nspace = nspace;
        cursor.lookup = NULL;
    }
    cursor.result = scope;
    do {
        entry = find_scope_object_list(&cursor, name);
        if (entry != NULL) {
            if (cursor.lookup != NULL)
                found = cursor.lookup->nspace;
            else
                found = cursor.nspace;
            scope->nspace = found;
            return set_parse_result_from_objects(scope, entry, name);
        }
        if (cursor.lookup != NULL) {
            cursor.lookup = cursor.lookup->next;
            moreScopes = (cursor.lookup != NULL);
        } else {
            cursor.nspace = cursor.nspace->parent;
            if (cursor.nspace != NULL) {
                if (cursor.nspace->usings != NULL && cursor.result->is_qualified == 0) {
                    cursor.lookup = build_namespace_scope_rec(cursor.nspace);
                    cursor.nspace = NULL;
                }
                moreScopes = 1;
||||||| base
    nspace = scope->nspace;
    if (nspace->usings != NULL && scope->is_qualified == 0) {
        cursor.namespaceCursor = NULL;
        cursor.scopeChain = build_namespace_scope_rec(nspace);
    } else {
        cursor.namespaceCursor = nspace;
        cursor.scopeChain = NULL;
    }
    cursor.lookupState = scope;
    do {
        entry = find_scope_object_list(&cursor, name);
        if (entry != NULL) {
            if (cursor.scopeChain != NULL)
                found = cursor.scopeChain->ns;
            else
                found = cursor.namespaceCursor;
            scope->nspace = found;
            return set_parse_result_from_objects(scope, entry, name);
        }
        if (cursor.scopeChain != NULL) {
            cursor.scopeChain = cursor.scopeChain->outer;
            moreScopes = (cursor.scopeChain != NULL);
        } else {
            cursor.namespaceCursor = cursor.namespaceCursor->parent;
            if (cursor.namespaceCursor != NULL) {
                if (cursor.namespaceCursor->usings != NULL && cursor.lookupState->is_qualified == 0) {
                    cursor.scopeChain = build_namespace_scope_rec(cursor.namespaceCursor);
                    cursor.namespaceCursor = NULL;
                }
                moreScopes = 1;
=======
        if (result->is_qualified) {
            if (!(list = find_namespace_object(result, result->nspace, name, &result->nspace))) {
                CError_ReportError(ERR_UNDEFINED_IDENTIFIER, CError_GetQualifiedHashName(result->nspace, name));
                return 0;
>>>>>>> theirs
            } else {
                return set_parse_result_from_objects(result, list, name);
            }
        }

        CScope_NSIteratorInit(&iterator, result->nspace, result);
        do {
            if ((list = find_scope_object_list(&iterator, name))) {
                result->nspace = iterator.scopeChain ? iterator.scopeChain->ns : iterator.namespaceCursor;
                return set_parse_result_from_objects(result, list, name);
            }
        } while (CScope_NSIteratorNext(&iterator));

        if (result->is_qualified) {
            CError_ReportError(ERR_UNDEFINED_IDENTIFIER, name->name);
            return 0;
        } else {
            result->nspace = cscope_current;
            result->name = name;
            return 1;
        }
    }
}

Boolean CScope_ParseDeclName(NameResult *result)
{
    HashNameNode *name;
    CScopeNSIterator iterator;
    NameSpace *nspace;
    NameSpaceObjectList *list;
#if VERSION >= VERSION_GC_2_7
    Boolean flag;
    CScopeSave save;
    SInt16 op;
#endif

    if (!copts.cplusplus) {
    non_cpp_mode:
        if (tk != TK_IDENTIFIER) {
            CError_ReportError(ERR_IDENTIFIER_EXPECTED);
            return 0;
        }
        memclrw(result, sizeof(*result));

<<<<<<< ours
            memclrw(lookup, sizeof(*lookup));
            name = data_00587fa0;
            currentScope = cscope_current;
            if (currentScope->usings != NULL && lookup->is_qualified == 0) {
                iterator.nspace = NULL;
                iterator.lookup = build_namespace_scope_rec(currentScope);
            } else {
                iterator.nspace = currentScope;
                iterator.lookup = NULL;
||||||| base
            memclrw(lookup, sizeof(*lookup));
            name = data_00587fa0;
            currentScope = cscope_current;
            if (currentScope->usings != NULL && lookup->is_qualified == 0) {
                iterator.namespaceCursor = NULL;
                iterator.scopeChain = build_namespace_scope_rec(currentScope);
            } else {
                iterator.namespaceCursor = currentScope;
                iterator.scopeChain = NULL;
=======
        name = data_00587fa0;
        CScope_NSIteratorInit(&iterator, cscope_current, result);
        do {
            if ((list = find_scope_object_list(&iterator, name)) &&
                (copts.cplusplus || (list->object->otype != OT_TYPETAG))) {
                result->nspace = iterator.scopeChain != NULL ? iterator.scopeChain->ns : iterator.namespaceCursor;
                return set_parse_result_from_objects(result, list, name);
>>>>>>> theirs
            }
<<<<<<< ours
            iterator.result = lookup;
            do {
                result = find_scope_object_list(&iterator, name);
                if (result != NULL && (copts.cplusplus != 0 || result->object->otype != OT_TYPETAG)) {
                    lookup->nspace = iterator.lookup != NULL ? iterator.lookup->nspace : iterator.nspace;
                    return set_parse_result_from_objects(lookup, result, name);
                }
                if (iterator.lookup != NULL) {
                    iterator.lookup = iterator.lookup->next;
                    more = iterator.lookup != NULL;
                } else {
                    iterator.nspace = iterator.nspace->parent;
                    if (iterator.nspace != NULL) {
                        if (iterator.nspace->usings != NULL && iterator.result->is_qualified == 0) {
                            iterator.lookup = build_namespace_scope_rec(iterator.nspace);
                            iterator.nspace = NULL;
                        }
                        more = 1;
                    } else {
                        more = 0;
                    }
                }
            } while (more);
            lookup->nspace = cscope_current;
            lookup->name = name;
||||||| base
            iterator.lookupState = lookup;
            do {
                result = find_scope_object_list(&iterator, name);
                if (result != NULL && (copts.cplusplus != 0 || result->object->otype != OT_TYPETAG)) {
                    lookup->nspace = iterator.scopeChain != NULL ? iterator.scopeChain->ns : iterator.namespaceCursor;
                    return set_parse_result_from_objects(lookup, result, name);
                }
                if (iterator.scopeChain != NULL) {
                    iterator.scopeChain = iterator.scopeChain->outer;
                    more = iterator.scopeChain != NULL;
                } else {
                    iterator.namespaceCursor = iterator.namespaceCursor->parent;
                    if (iterator.namespaceCursor != NULL) {
                        if (iterator.namespaceCursor->usings != NULL && iterator.lookupState->is_qualified == 0) {
                            iterator.scopeChain = build_namespace_scope_rec(iterator.namespaceCursor);
                            iterator.namespaceCursor = NULL;
                        }
                        more = 1;
                    } else {
                        more = 0;
                    }
                }
            } while (more);
            lookup->nspace = cscope_current;
            lookup->name = name;
=======
        } while (CScope_NSIteratorNext(&iterator));

        result->nspace = cscope_current;
        result->name = name;
        return 0;
    } else {
        if ((tk != TK_COLON_COLON) && (tk != TK_IDENTIFIER)) {
            CError_ReportError(ERR_IDENTIFIER_EXPECTED);
>>>>>>> theirs
            return 0;
        }
<<<<<<< ours
    }
    if (tk != TK_COLON_COLON && tk != TK_IDENTIFIER) {
        CError_ReportError(ERR_IDENTIFIER_EXPECTED);
        return 0;
    }
    if (!CScope_ParseQualifiedNameSpace(lookup, 0))
        goto unqualified;
    if (lookup->type != NULL)
        return 1;
    if ((scope = lookup->nspace) == NULL)
        CError_FATAL(2305);
    switch (tk) {
        case TK_OPERATOR: {
            NameSpace *savedScope = cscope_current;
            TypeClass *savedObject = cscope_currentclass;
            Object *savedOffset = cscope_currentfunc;
            UInt8 savedFlag = cscope_is_member_func;
||||||| base
    }
    if (tk != TK_COLON_COLON && tk != TK_IDENTIFIER) {
        CError_ReportError(ERR_IDENTIFIER_EXPECTED);
        return 0;
    }
    if (!CScope_ParseQualifiedNameSpace(lookup, 0))
        goto unqualified;
    if (lookup->type.base != NULL)
        return 1;
    if ((scope = lookup->nspace) == NULL)
        CError_FATAL(2305);
    switch (tk) {
        case TK_OPERATOR: {
            NameSpace *savedScope = cscope_current;
            TypeClass *savedObject = cscope_currentclass;
            Object *savedOffset = cscope_currentfunc;
            UInt8 savedFlag = cscope_is_member_func;
=======
>>>>>>> theirs

#if VERSION >= VERSION_GC_2_7
        if (!CScope_ParseQualifiedNameSpace(result, 0, 0))
#else
        if (!CScope_ParseQualifiedNameSpace(result, 0))
#endif
            goto non_cpp_mode;

        if (result->type.base)
            return 1;

#if VERSION >= VERSION_GC_2_7
        CError_ASSERT(2435, (nspace = result->nspace) != NULL);
#else
        CError_ASSERT(2305, (nspace = result->nspace) != NULL);
#endif

        switch (tk) {
            case TK_OPERATOR:
#if VERSION >= VERSION_GC_2_7
                CScope_SetNameSpaceScope(nspace, &save);
                if (!CParser_ParseOperatorName(&op, 1, 1)) {
                    CScope_RestoreScope(&save);
                    return 0;
                }
                CScope_RestoreScope(&save);
                if (op)
                    CError_ReportError(ERR_DECLARATION_SYNTAX_ERROR);
                result->is_operator = 1;
                return 1;
#else
            {
                CScopeSave save;
                CScope_SetNameSpaceScope(nspace, &save);
                if (!CParser_ParseOperatorName(NULL, 1)) {
                    CScope_RestoreScope(&save);
                    return 0;
                }
                CScope_RestoreScope(&save);
                tk = TK_IDENTIFIER;
                name = data_00587fa0;
                CPrep_UngetToken();
                break;
            }
#endif
            case TK_IDENTIFIER:
                name = data_00587fa0;
                if (nspace->theclass && nspace->theclass->classname == name)
                    name = constructor_name;
                break;
            case TK_COMPL:
                if (!nspace->theclass) {
                    CError_ReportError(ERR_DECLARATION_SYNTAX_ERROR);
                    return 0;
                }
                tk = CPrepTokenizer_GetNextToken();
                if (tk != TK_IDENTIFIER) {
                    CError_ReportError(ERR_IDENTIFIER_EXPECTED);
                    return 0;
                }
                if (nspace->theclass->classname != data_00587fa0)
                    CError_ReportError(ERR_DECLARATION_SYNTAX_ERROR);
                name = destructor_name;
                break;
            default:
                CError_ReportError(ERR_IDENTIFIER_EXPECTED);
                return 0;
        }
<<<<<<< ours
        return set_parse_result_from_objects(lookup, objects, name);
    }
    if (scope->usings != NULL && lookup->is_qualified == 0) {
        iterator.nspace = NULL;
        iterator.lookup = build_namespace_scope_rec(scope);
    } else {
        iterator.nspace = scope;
        iterator.lookup = NULL;
    }
    iterator.result = lookup;
    do {
        result = find_scope_object_list(&iterator, name);
        if (result != NULL) {
            lookup->nspace = iterator.lookup != NULL ? iterator.lookup->nspace : iterator.nspace;
            return set_parse_result_from_objects(lookup, result, name);
        }
        if (iterator.lookup != NULL) {
            iterator.lookup = iterator.lookup->next;
            more = iterator.lookup != NULL;
        } else {
            iterator.nspace = iterator.nspace->parent;
            if (iterator.nspace != NULL) {
                if (iterator.nspace->usings != NULL && iterator.result->is_qualified == 0) {
                    iterator.lookup = build_namespace_scope_rec(iterator.nspace);
                    iterator.nspace = NULL;
                }
                more = 1;
||||||| base
        return set_parse_result_from_objects(lookup, objects, name);
    }
    if (scope->usings != NULL && lookup->is_qualified == 0) {
        iterator.namespaceCursor = NULL;
        iterator.scopeChain = build_namespace_scope_rec(scope);
    } else {
        iterator.namespaceCursor = scope;
        iterator.scopeChain = NULL;
    }
    iterator.lookupState = lookup;
    do {
        result = find_scope_object_list(&iterator, name);
        if (result != NULL) {
            lookup->nspace = iterator.scopeChain != NULL ? iterator.scopeChain->ns : iterator.namespaceCursor;
            return set_parse_result_from_objects(lookup, result, name);
        }
        if (iterator.scopeChain != NULL) {
            iterator.scopeChain = iterator.scopeChain->outer;
            more = iterator.scopeChain != NULL;
        } else {
            iterator.namespaceCursor = iterator.namespaceCursor->parent;
            if (iterator.namespaceCursor != NULL) {
                if (iterator.namespaceCursor->usings != NULL && iterator.lookupState->is_qualified == 0) {
                    iterator.scopeChain = build_namespace_scope_rec(iterator.namespaceCursor);
                    iterator.namespaceCursor = NULL;
                }
                more = 1;
=======

        if (result->is_qualified) {
            if (!(list = find_namespace_object(result, result->nspace, name, &result->nspace))) {
                CError_ReportError(ERR_UNDEFINED_IDENTIFIER, name->name);
                return 0;
>>>>>>> theirs
            } else {
                return set_parse_result_from_objects(result, list, name);
            }
        }

        CScope_NSIteratorInit(&iterator, nspace, result);
        do {
            if ((list = find_scope_object_list(&iterator, name))) {
                result->nspace = iterator.scopeChain != NULL ? iterator.scopeChain->ns : iterator.namespaceCursor;
                return set_parse_result_from_objects(result, list, name);
            }
        } while (CScope_NSIteratorNext(&iterator));

        CError_ReportError(ERR_UNDEFINED_IDENTIFIER, name->name);
        return 0;
    }
}

#define TCE(t) ((TemplClassInst *)(t))

#if VERSION >= VERSION_GC_2_7
Boolean CScope_ParseQualifiedNameSpace(NameResult *result, Boolean flag1, Boolean flag2)
#else
Boolean CScope_ParseQualifiedNameSpace(NameResult *result, SInt32 flag)
#endif

{
#if VERSION >= VERSION_GC_2_7
    HashNameNode *name;
    NameSpace *nspace;
    SInt16 t;
    Type *type;
    Type *type2;
    NameSpaceObjectList *list;
    CScopeNSIterator iterator;
#else
    Type *type;
    HashNameNode *name;
    NameSpace *nspace;
    SInt32 tokenValue;
    CScopeNSIterator iterator;
    SInt16 t;
    NameSpaceObjectList *list;
    Type *type2;
#endif

    memclrw(result, sizeof(*result));
    nspace = NULL;
    if (tk == TK_COLON_COLON) {
        result->nspace = nspace = cscope_root;
        result->is_qualified = 1;
        tk = CPrepTokenizer_GetNextToken();
    }

restart:
    if (tk != TK_IDENTIFIER) {
#if VERSION >= VERSION_GC_2_7
        if (tk != TK_TEMPLATE)
            return nspace != NULL;
        if (!result->is_qualified)
            CError_ReportError(ERR_ILLEGAL_USE_TEMPLATE_PREFIX);
        if ((tk = CPrepTokenizer_GetNextToken()) != TK_IDENTIFIER) {
            CError_ReportError(ERR_IDENTIFIER_EXPECTED);
            return 0;
        }
#else
        return nspace != NULL;
#endif
    }

    name = data_00587fa0;
    t = CPrepTokenizer_GetNextTokenAndRestorePosition();
    data_00587fa0 = name;

#if VERSION >= VERSION_GC_2_7
    if (t != TK_COLON_COLON && t != '<')
#else
    tokenValue = t;
    if (tokenValue != TK_COLON_COLON && t != '<')
#endif
        return nspace != NULL;

    CScope_NSIteratorInit(&iterator, nspace ? nspace : cscope_current, result);
    do {
        for (list = find_scope_object_list(&iterator, name); list; list = list->next) {
            if (list->object->otype == OT_NAMESPACE) {
#if VERSION >= VERSION_GC_2_7
                CError_ASSERT(2565, !nspace || !nspace->theclass);
#else
                CError_ASSERT(2423, !nspace || !nspace->theclass);
#endif

                result->nspace = nspace = ((ObjNameSpace *)list->object)->nspace;
                if ((tk = CPrepTokenizer_GetNextToken()) != TK_COLON_COLON) {
                    CError_ReportError(ERR_ILLEGAL_USE_NAMESPACE_NAME);
                    return 0;
                }

                result->is_qualified = 1;
                tk = CPrepTokenizer_GetNextToken();
                goto restart;
            }
            if (list->object->otype == OT_TYPETAG) {
                type = ((ObjType *)list->object)->type;
                if (type->type != TYPECLASS) {
                    if (t == '<') {
                        result->type.base = type;
                        return 1;
                    } else {
                        CError_ReportError(ERR_DECLARATION_SYNTAX_ERROR);
                        return 0;
                    }
                }
            parse_thing:
                if (t == '<') {
                    if (TCE(type)->base.flags & CLASS_IS_TEMPL_INST) {
                        type = TCE(type)->classTemplate;
                    } else if (!(TCE(type)->base.flags & CLASS_IS_TEMPL)) {
                        result->type.base = type;
                        return 1;
                    }
                }
                if ((tk = CPrepTokenizer_GetNextToken()) == '<') {
#if VERSION >= VERSION_GC_2_7
                    CError_ASSERT(2609, TCE(type)->base.flags & CLASS_IS_TEMPL);
#else
                    CError_ASSERT(2467, TCE(type)->base.flags & CLASS_IS_TEMPL);
#endif
                    type2 = fn_004ef5d0((TemplClass *)type);
                    if (type2->type == TYPETEMPLATE) {
                        if (CPrepTokenizer_GetNextTokenAndRestorePosition() != TK_COLON_COLON) {
                            result->type.base = type2;
                            return 1;
                        }
#if VERSION >= VERSION_GC_2_7
                        return parse_qualified_templdep_type(result, type2, flag1, flag2);
#else
                        return parse_qualified_templdep_type(result, type2, flag);
#endif
                    } else if (type2->type != TYPECLASS) {
                        return 0;
                    }

                    result->nspace = nspace = TCE(type2)->base.nspace;
                    if (CPrepTokenizer_GetNextTokenAndRestorePosition() != TK_COLON_COLON) {
                        result->type.base = type2;
                        return 1;
                    }
                    tk = CPrepTokenizer_GetNextToken();
                    CDecl_CompleteType(type2);
                } else {
#if VERSION >= VERSION_GC_2_7
                    CError_ASSERT(2632, tk == TK_COLON_COLON);
                    if (!(TCE(type)->base.flags & CLASS_IS_TEMPL) || CParser_CheckTemplateClassScope(type, 1))
#else
                    CError_ASSERT(2490, tk == TK_COLON_COLON);
                    if (!(TCE(type)->base.flags & CLASS_IS_TEMPL) || CParser_CheckTemplateClassScope(type))
#endif
                        result->nspace = nspace = TCE(type)->base.nspace;
#if VERSION >= VERSION_GC_2_7
                    CDecl_CompleteType(type);
#endif
                }

                result->is_qualified = 1;
                tk = CPrepTokenizer_GetNextToken();
                goto restart;
            }
            if (list->object->otype == OT_TYPE) {
                type2 = ((ObjType *)list->object)->type;
                if (type2->type != TYPECLASS) {
#if VERSION >= VERSION_GC_2_7
                    if (type2->type == TYPETEMPLATE) {
                        if (((TypeTemplDep *)type2)->kind == TEMPLDEP_ARGUMENT &&
                            ((TypeTemplDep *)type2)->u.pid.type == TPT_TEMPLATE) {
                            type2 = CTempl_ParseTemplTemplParam((TypeTemplDep *)type2);
                            if (type2->type != TYPETEMPLATE ||
                                (t = CPrepTokenizer_GetNextTokenAndRestorePosition()) != TK_COLON_COLON) {
                                result->type.base = type2;
                                return 1;
                            }
                        }
                        if (t == TK_COLON_COLON)
                            return parse_qualified_templdep_type(result, type2, flag1, flag2);
                    }
#else
                    if (tokenValue == TK_COLON_COLON && type2->type == TYPETEMPLATE)
                        return parse_qualified_templdep_type(result, type2, flag);
#endif
                    if (t == '<') {
                        result->type.base = type2;
                        return 1;
                    } else {
                        CError_ReportError(ERR_DECLARATION_SYNTAX_ERROR);
                        return 0;
                    }
                } else {
#if VERSION >= VERSION_GC_2_7
                    if (t == '<' && (TCE(type2)->base.flags & CLASS_IS_TEMPL)) {
                        type = type2;
                        goto parse_thing;
                    }
#endif
                    if ((tk = CPrepTokenizer_GetNextToken()) == '<') {
                        result->type.base = type2;
                        return 1;
                    }
#if VERSION >= VERSION_GC_2_7
                    CError_ASSERT(2686, tk == TK_COLON_COLON);
#else
                    CError_ASSERT(2525, tk == TK_COLON_COLON);
#endif
                    if (!type2->size)
                        CDecl_CompleteType(type2);
                    result->nspace = nspace = TCE(type2)->base.nspace;
                    result->is_qualified = 1;
                    tk = CPrepTokenizer_GetNextToken();
                    goto restart;
                }
            }
            if (t == '<')
                return nspace != NULL;
        }
    } while (CScope_NSIteratorNext(&iterator));

    CError_ReportError(ERR_UNDEFINED_IDENTIFIER, name->name);
    return 0;
}

<<<<<<< ours (theirs deleted fn:CScope_ParseQualifiedNameSpace#1)
Boolean CScope_ParseQualifiedNameSpace(NameResult *result, SInt32 flag)
{
    Type *classType;
    HashNameNode *name;
    NameSpace *found;
    SInt32 tokenValue;
    CScopeNSIterator iterator;
    SInt16 token;
    NameSpaceObjectList *objects;
    Type *objectType;
    Type *templateType;
    TemplClass *templateClass;
    Boolean hasNext;

    memclrw(result, sizeof(*result));
    found = NULL;
    if (tk == TK_COLON_COLON) {
        result->nspace = found = cscope_root;
        result->is_qualified = 1;
        tk = CPrepTokenizer_GetNextToken();
    }
restart:
    if (tk != TK_IDENTIFIER)
        return found != NULL;
    name = data_00587fa0;
    token = CPrepTokenizer_GetNextTokenAndRestorePosition();
    data_00587fa0 = name;
    tokenValue = token;
    if (tokenValue != 0x174 && token != 0x3c)
        return found != NULL;
    {
        NameSpace *ns;
        if (found != NULL)
            ns = found;
        else
            ns = cscope_current;
        if (ns->usings != NULL && result->is_qualified == 0) {
            iterator.nspace = NULL;
            iterator.lookup = build_namespace_scope_rec(ns);
        } else {
            iterator.nspace = ns;
            iterator.lookup = NULL;
        }
    }
    iterator.result = result;
    do {
        for (objects = find_scope_object_list(&iterator, name); objects != NULL; objects = objects->next) {
            if (objects->object->otype == OT_NAMESPACE) {
                if (found != NULL && found->theclass != NULL)
                    CError_FATAL(2423);
                result->nspace = found = ((ObjNameSpace *)objects->object)->nspace;
                tk = CPrepTokenizer_GetNextToken();
                if (tk != TK_COLON_COLON) {
                    CError_ReportError(ERR_ILLEGAL_USE_NAMESPACE_NAME);
                    return 0;
                }
                result->is_qualified = 1;
                tk = CPrepTokenizer_GetNextToken();
            } else if (objects->object->otype == OT_TYPETAG) {
                classType = ((ObjType *)objects->object)->type;
                if (classType->type != TYPECLASS) {
                    if (token == 0x3c) {
                        result->type = classType;
                        return 1;
                    }
                    CError_ReportError(ERR_DECLARATION_SYNTAX_ERROR);
                    return 0;
                }
                if (token == 0x3c) {
                    if (TCE(classType)->theclass.flags & CLASS_IS_TEMPL_INST) {
                        classType = (Type *)TCE(classType)->templ;
                    } else if ((TCE(classType)->theclass.flags & CLASS_IS_TEMPL) == 0) {
                        result->type = classType;
                        return 1;
                    }
                }
                tk = CPrepTokenizer_GetNextToken();
                if (tk == '<') {
                    if ((TCE(classType)->theclass.flags & CLASS_IS_TEMPL) == 0)
                        CError_FATAL(2467);
                    templateClass = (TemplClass *)classType;
                    templateType = fn_004ef5d0(templateClass);
                    if (templateType->type == TYPETEMPLATE) {
                        if (CPrepTokenizer_GetNextTokenAndRestorePosition() != 0x174) {
                            result->type = templateType;
                            return 1;
                        }
                        return parse_qualified_templdep_type(result, templateType, flag);
                    }
                    if (templateType->type != TYPECLASS)
                        return 0;
                    result->nspace = found = TCE(templateType)->theclass.nspace;
                    if (CPrepTokenizer_GetNextTokenAndRestorePosition() != 0x174) {
                        result->type = templateType;
                        return 1;
                    }
                    tk = CPrepTokenizer_GetNextToken();
                    CDecl_CompleteType(templateType);
                } else {
                    if (tk != TK_COLON_COLON)
                        CError_FATAL(2490);
                    if ((TCE(classType)->theclass.flags & CLASS_IS_TEMPL) == 0 ||
                        CParser_CheckTemplateClassScope(classType)) {
                        result->nspace = found = TCE(classType)->theclass.nspace;
                    }
                }
                result->is_qualified = 1;
                tk = CPrepTokenizer_GetNextToken();
            } else if (objects->object->otype == OT_TYPE) {
                objectType = ((ObjType *)objects->object)->type;
                if (objectType->type != TYPECLASS) {
                    if (tokenValue == 0x174 && objectType->type == TYPETEMPLATE) {
                        return parse_qualified_templdep_type(result, objectType, flag);
                    }
                    if (token == 0x3c) {
                        result->type = objectType;
                        return 1;
                    }
                    CError_ReportError(ERR_DECLARATION_SYNTAX_ERROR);
                    return 0;
                }
                tk = CPrepTokenizer_GetNextToken();
                if (tk == '<') {
                    result->type = objectType;
                    return 1;
                }
                if (tk != TK_COLON_COLON)
                    CError_FATAL(2525);
                if (objectType->size == 0)
                    CDecl_CompleteType(objectType);
                result->nspace = found = TCE(objectType)->theclass.nspace;
                result->is_qualified = 1;
                tk = CPrepTokenizer_GetNextToken();
            } else {
                if (token == 0x3c)
                    return found != NULL;
                continue;
            }
            goto restart;
        }
        if (iterator.lookup != NULL) {
            iterator.lookup = iterator.lookup->next;
            hasNext = (iterator.lookup != NULL);
        } else {
            iterator.nspace = iterator.nspace->parent;
            if (iterator.nspace != NULL) {
                if (iterator.nspace->usings != NULL && iterator.result->is_qualified == 0) {
                    iterator.lookup = build_namespace_scope_rec(iterator.nspace);
                    iterator.nspace = NULL;
                }
                hasNext = 1;
            } else {
                hasNext = 0;
            }
        }
    } while (hasNext);
    CError_ReportError(ERR_UNDEFINED_IDENTIFIER, name->name);
    return 0;
}
=======
>>>>>>> theirs

Boolean CScope_ParseElaborateName(NameResult *result)
{
    CScopeNSIterator iterator;
    HashNameNode *name;
    NameSpaceObjectList *list;

    if (!copts.cplusplus) {
        memclrw(result, sizeof(*result));
        if (tk != TK_IDENTIFIER) {
            CError_ReportError(ERR_IDENTIFIER_EXPECTED);
            return 0;
        }

        name = data_00587fa0;
<<<<<<< ours
        if (currentScope->usings != NULL && result->is_qualified == 0) {
            lookup.nspace = NULL;
            lookup.lookup = build_namespace_scope_rec(currentScope);
        } else {
            lookup.nspace = currentScope;
            lookup.lookup = NULL;
        }
        lookup.result = result;
||||||| base
        if (currentScope->usings != NULL && result->is_qualified == 0) {
            lookup.namespaceCursor = NULL;
            lookup.scopeChain = build_namespace_scope_rec(currentScope);
        } else {
            lookup.namespaceCursor = currentScope;
            lookup.scopeChain = NULL;
        }
        lookup.lookupState = result;
=======
        CScope_NSIteratorInit(&iterator, cscope_current, result);
>>>>>>> theirs
        do {
<<<<<<< ours
            for (objects = find_scope_object_list(&lookup, name); objects != NULL; objects = objects->next) {
                if (objects->object->otype == OT_TYPETAG) {
                    result->nspace = lookup.lookup != NULL ? lookup.lookup->nspace : lookup.nspace;
                    return set_parse_result_from_objects(result, objects, name);
                }
            }
            if (lookup.lookup != NULL) {
                lookup.lookup = lookup.lookup->next;
                more = lookup.lookup != NULL;
            } else {
                lookup.nspace = lookup.nspace->parent;
                if (lookup.nspace != NULL) {
                    if (lookup.nspace->usings != NULL && lookup.result->is_qualified == 0) {
                        lookup.lookup = build_namespace_scope_rec(lookup.nspace);
                        lookup.nspace = NULL;
                    }
                    more = 1;
                } else {
                    more = 0;
||||||| base
            for (objects = find_scope_object_list(&lookup, name); objects != NULL; objects = objects->next) {
                if (objects->object->otype == OT_TYPETAG) {
                    result->nspace = lookup.scopeChain != NULL ? lookup.scopeChain->ns : lookup.namespaceCursor;
                    return set_parse_result_from_objects(result, objects, name);
                }
            }
            if (lookup.scopeChain != NULL) {
                lookup.scopeChain = lookup.scopeChain->outer;
                more = lookup.scopeChain != NULL;
            } else {
                lookup.namespaceCursor = lookup.namespaceCursor->parent;
                if (lookup.namespaceCursor != NULL) {
                    if (lookup.namespaceCursor->usings != NULL && lookup.lookupState->is_qualified == 0) {
                        lookup.scopeChain = build_namespace_scope_rec(lookup.namespaceCursor);
                        lookup.namespaceCursor = NULL;
                    }
                    more = 1;
                } else {
                    more = 0;
=======
            for (list = find_scope_object_list(&iterator, name); list; list = list->next) {
                if (list->object->otype == OT_TYPETAG) {
                    result->nspace = iterator.scopeChain ? iterator.scopeChain->ns : iterator.namespaceCursor;
                    return set_parse_result_from_objects(result, list, name);
>>>>>>> theirs
                }
            }
        } while (CScope_NSIteratorNext(&iterator));

        result->name = name;
        return 1;
    } else {
<<<<<<< ours
        if (result->type != NULL)
            return 1;
        if (result->nspace == NULL)
            CError_FATAL(2600);
        if (tk != TK_IDENTIFIER) {
||||||| base
        if (result->type.base != NULL)
            return 1;
        if (result->nspace == NULL)
            CError_FATAL(2600);
        if (tk != TK_IDENTIFIER) {
=======
        if (tk != TK_COLON_COLON && tk != TK_IDENTIFIER) {
>>>>>>> theirs
            CError_ReportError(ERR_IDENTIFIER_EXPECTED);
            return 0;
        }

#if VERSION >= VERSION_GC_2_7
        if (!CScope_ParseQualifiedNameSpace(result, 0, 0)) {
#else
        if (!CScope_ParseQualifiedNameSpace(result, 0)) {
#endif
            result->nspace = cscope_current;
            if (tk != TK_IDENTIFIER) {
                CError_ReportError(ERR_IDENTIFIER_EXPECTED);
                return 0;
            }
<<<<<<< ours
            return find_type_name_in_scope(result, result->nspace, name);
        }
    }
    parsedScope = result->nspace;
    if (parsedScope->usings != NULL && result->is_qualified == 0) {
        lookup.nspace = NULL;
        lookup.lookup = build_namespace_scope_rec(parsedScope);
    } else {
        lookup.nspace = parsedScope;
        lookup.lookup = NULL;
    }
    lookup.result = result;
    do {
        for (objects = find_scope_object_list(&lookup, name); objects != NULL; objects = objects->next) {
            if (objects->object->otype == OT_TYPETAG || objects->object->otype == OT_TYPE) {
                result->nspace = lookup.lookup != NULL ? lookup.lookup->nspace : lookup.nspace;
                return set_parse_result_from_objects(result, objects, name);
            }
        }
        if (lookup.lookup != NULL) {
            lookup.lookup = lookup.lookup->next;
            more = lookup.lookup != NULL;
||||||| base
            return find_type_name_in_scope(result, result->nspace, name);
        }
    }
    parsedScope = result->nspace;
    if (parsedScope->usings != NULL && result->is_qualified == 0) {
        lookup.namespaceCursor = NULL;
        lookup.scopeChain = build_namespace_scope_rec(parsedScope);
    } else {
        lookup.namespaceCursor = parsedScope;
        lookup.scopeChain = NULL;
    }
    lookup.lookupState = result;
    do {
        for (objects = find_scope_object_list(&lookup, name); objects != NULL; objects = objects->next) {
            if (objects->object->otype == OT_TYPETAG || objects->object->otype == OT_TYPE) {
                result->nspace = lookup.scopeChain != NULL ? lookup.scopeChain->ns : lookup.namespaceCursor;
                return set_parse_result_from_objects(result, objects, name);
            }
        }
        if (lookup.scopeChain != NULL) {
            lookup.scopeChain = lookup.scopeChain->outer;
            more = lookup.scopeChain != NULL;
=======
            name = data_00587fa0;
>>>>>>> theirs
        } else {
<<<<<<< ours
            lookup.nspace = lookup.nspace->parent;
            if (lookup.nspace != NULL) {
                if (lookup.nspace->usings != NULL && lookup.result->is_qualified == 0) {
                    lookup.lookup = build_namespace_scope_rec(lookup.nspace);
                    lookup.nspace = NULL;
||||||| base
            lookup.namespaceCursor = lookup.namespaceCursor->parent;
            if (lookup.namespaceCursor != NULL) {
                if (lookup.namespaceCursor->usings != NULL && lookup.lookupState->is_qualified == 0) {
                    lookup.scopeChain = build_namespace_scope_rec(lookup.namespaceCursor);
                    lookup.namespaceCursor = NULL;
=======
            if (result->type.base)
                return 1;
#if VERSION >= VERSION_GC_2_7
            CError_ASSERT(2760, result->nspace);
#else
            CError_ASSERT(2600, result->nspace);
#endif

            if (tk != TK_IDENTIFIER) {
                CError_ReportError(ERR_IDENTIFIER_EXPECTED);
                return 0;
            }
            name = data_00587fa0;

            if (result->is_qualified) {
                if (result->nspace->theclass) {
                    if (find_and_append_class_member_path(result, result->nspace, name, 1))
                        return 1;
                    return 0;
>>>>>>> theirs
                }
                return find_type_name_in_scope(result, result->nspace, name);
            }
        }

        CScope_NSIteratorInit(&iterator, result->nspace, result);
        do {
            for (list = find_scope_object_list(&iterator, name); list; list = list->next) {
                if (list->object->otype == OT_TYPETAG || list->object->otype == OT_TYPE) {
                    result->nspace = iterator.scopeChain ? iterator.scopeChain->ns : iterator.namespaceCursor;
                    return set_parse_result_from_objects(result, list, name);
                }
            }
        } while (CScope_NSIteratorNext(&iterator));

        result->name = name;
        return 1;
    }
}

Boolean CScope_FindObject(NameSpace *nspace, NameResult *result, HashNameNode *name)
{
    NameSpaceObjectList *list;
    CScopeNSIterator iterator;

    memclrw(result, sizeof(*result));
    CScope_NSIteratorInit(&iterator, nspace, result);
    do {
        for (list = CScope_NSIteratorFind(&iterator, name); list; list = list->next) {
            if (copts.cplusplus || list->object->otype != OT_TYPETAG) {
                result->nspace = iterator.lookup ? iterator.lookup->nspace : iterator.nspace;
                return set_parse_result_from_objects(result, list, name);
            }
        }
    } while (CScope_NSIteratorNext(&iterator));
    return 0;
}

NameSpaceObjectList *CScope_FindObjectList(NameResult *result, HashNameNode *name)
{
    CScopeNSIterator iterator;
    NameSpaceObjectList *list;

    memclrw(result, sizeof(*result));
<<<<<<< ours
    namespace = (NameSpace *)cscope_current;
    if (namespace->usings != NULL && result->is_qualified == 0) {
        state.nspace = NULL;
        state.lookup = build_namespace_scope_rec(namespace);
    } else {
        state.nspace = namespace;
        state.lookup = NULL;
    }
    state.result = result;
||||||| base
    namespace = (NameSpace *)cscope_current;
    if (namespace->usings != NULL && result->is_qualified == 0) {
        state.namespaceCursor = NULL;
        state.scopeChain = build_namespace_scope_rec(namespace);
    } else {
        state.namespaceCursor = namespace;
        state.scopeChain = NULL;
    }
    state.lookupState = result;
=======
    CScope_NSIteratorInit(&iterator, cscope_current, result);
>>>>>>> theirs
    do {
<<<<<<< ours
        for (entry = find_scope_object_list(&state, name); entry != NULL; entry = entry->next) {
            if (copts.cplusplus || entry->object->otype != OT_TYPETAG) {
                result->nspace = state.lookup ? state.lookup->nspace : state.nspace;
                return entry;
||||||| base
        for (entry = find_scope_object_list(&state, name); entry != NULL; entry = entry->next) {
            if (copts.cplusplus || entry->object->otype != OT_TYPETAG) {
                result->nspace = state.scopeChain ? state.scopeChain->ns : state.namespaceCursor;
                return entry;
=======
        for (list = find_scope_object_list(&iterator, name); list; list = list->next) {
            if (copts.cplusplus || list->object->otype != OT_TYPETAG) {
                result->nspace = iterator.scopeChain ? iterator.scopeChain->ns : iterator.namespaceCursor;
                return list;
>>>>>>> theirs
            }
        }
<<<<<<< ours
        if (state.lookup != NULL) {
            state.lookup = state.lookup->next;
            more = (state.lookup != NULL);
        } else {
            state.nspace = state.nspace->parent;
            if (state.nspace != NULL) {
                if (state.nspace->usings != NULL && state.result->is_qualified == 0) {
                    state.lookup = build_namespace_scope_rec(state.nspace);
                    state.nspace = NULL;
                }
                more = 1;
            } else {
                more = 0;
            }
        }
    } while (more);
    return NULL;
||||||| base
        if (state.scopeChain != NULL) {
            state.scopeChain = state.scopeChain->outer;
            more = (state.scopeChain != NULL);
        } else {
            state.namespaceCursor = state.namespaceCursor->parent;
            if (state.namespaceCursor != NULL) {
                if (state.namespaceCursor->usings != NULL && state.lookupState->is_qualified == 0) {
                    state.scopeChain = build_namespace_scope_rec(state.namespaceCursor);
                    state.namespaceCursor = NULL;
                }
                more = 1;
            } else {
                more = 0;
            }
        }
    } while (more);
    return NULL;
=======
    } while (CScope_NSIteratorNext(&iterator));

    return 0;
>>>>>>> theirs
}

Boolean CScope_PossibleTypeName(HashNameNode *name)
{
    CScopeNSIterator iterator;
    NameResult result;
    NameSpaceObjectList *list;

    memclrw(&result, sizeof(result));
<<<<<<< ours
    ns = cscope_current;
    if (ns->usings != NULL && result.is_qualified == 0) {
        lookup.nspace = NULL;
        lookup.lookup = build_namespace_scope_rec(ns);
    } else {
        lookup.nspace = ns;
        lookup.lookup = NULL;
    }
    lookup.result = &result;
||||||| base
    ns = cscope_current;
    if (ns->usings != NULL && result.is_qualified == 0) {
        lookup.namespaceCursor = NULL;
        lookup.scopeChain = build_namespace_scope_rec(ns);
    } else {
        lookup.namespaceCursor = ns;
        lookup.scopeChain = NULL;
    }
    lookup.lookupState = &result;
=======
    CScope_NSIteratorInit(&iterator, cscope_current, &result);
>>>>>>> theirs
    do {
        if ((list = find_scope_object_list(&iterator, name))) {
            switch (list->object->otype) {
                case OT_TYPE:
                case OT_NAMESPACE:
                    return 1;
                case OT_TYPETAG:
                    if (copts.cplusplus)
                        return 1;
                    break;
                default:
                    return 0;
            }
        }
<<<<<<< ours
        if (lookup.lookup != NULL) {
            lookup.lookup = lookup.lookup->next;
            more = (lookup.lookup != NULL);
        } else {
            lookup.nspace = lookup.nspace->parent;
            if (lookup.nspace != NULL) {
                if (lookup.nspace->usings != NULL && lookup.result->is_qualified == 0) {
                    lookup.lookup = build_namespace_scope_rec(lookup.nspace);
                    lookup.nspace = NULL;
                }
                more = 1;
            } else {
                more = 0;
            }
        }
    } while (more);
||||||| base
        if (lookup.scopeChain != NULL) {
            lookup.scopeChain = lookup.scopeChain->outer;
            more = (lookup.scopeChain != NULL);
        } else {
            lookup.namespaceCursor = lookup.namespaceCursor->parent;
            if (lookup.namespaceCursor != NULL) {
                if (lookup.namespaceCursor->usings != NULL && lookup.lookupState->is_qualified == 0) {
                    lookup.scopeChain = build_namespace_scope_rec(lookup.namespaceCursor);
                    lookup.namespaceCursor = NULL;
                }
                more = 1;
            } else {
                more = 0;
            }
        }
    } while (more);
=======
    } while (CScope_NSIteratorNext(&iterator));

>>>>>>> theirs
    return 0;
}

Boolean CScope_FindClassMemberObject(TypeClass *tclass, NameResult *result, HashNameNode *name)
{
    NameSpaceObjectList *objects;
    Boolean success;

    memclrw(result, sizeof(*result));
    success = find_and_append_class_member_path(result, tclass->nspace, name, 0);
    if (success) {
        objects = result->objects;
        result->objects = NULL;
        if (objects != NULL && objects->object->otype == OT_OBJECT) {
            success = set_parse_result_from_objects(result, objects, name);
            return success;
        }
    }
    return 0;
}

int CScope_InitObjectIterator(CScopeObjectIterator *save, NameSpace *obj)
{
    memclrw(save, sizeof(*save));
    save->nspace = obj;
    if (save->nspace->is_hash == 0)
        save->nextname = obj->data.list;
    else
        save->nextname = *obj->data.hash;
}

Object *CScope_NextObjectIteratorObject(CScopeObjectIterator *s)
{
    while (1) {
        if (s->currlist != NULL) {
            do {
                ObjBase *obj = s->currlist->object;
                if (obj->otype == OT_OBJECT) {
                    s->currlist = s->currlist->next;
                    return (Object *)obj;
                }
                s->currlist = s->currlist->next;
            } while (s->currlist != NULL);
        }
        if (s->nextname != NULL) {
            s->currlist = &s->nextname->first;
            s->nextname = s->nextname->next;
            continue;
        }
        if (s->nspace->is_hash == 0 || ++s->hashindex >= 0x400)
            return NULL;
        s->nextname = s->nspace->data.hash[s->hashindex];
    }
}

NameSpaceObjectList *CScope_NextObjectIteratorObjectList(CScopeObjectIterator *state)
{
    NameSpaceName *entry;

    for (;;) {
        if ((entry = state->nextname) != NULL) {
            state->nextname = entry->next;
            return &entry->first;
        }
        if (state->nspace->is_hash == 0 || ++state->hashindex >= 0x400)
            return NULL;
        state->nextname = state->nspace->data.hash[state->hashindex];
    }
}

void CScope_DefineTypeTag(NameSpace *ns, HashNameNode *name, Type *type)
{
    ObjType *tag = galloc(6);
    UInt8 access;
    memclrw(tag, 6);
    tag->otype = OT_TYPETAG;
    if (ns->theclass != NULL)
        access = member_access;
    else
        access = 0;
    tag->access = access;
    tag->type = type;
    CScope_AddObject(ns, name, (ObjBase *)tag);
}

Type *CScope_GetLocalTagType(NameSpace *nspace, HashNameNode *name)
{
    NameSpaceObjectList *list;

    for (list = CScope_FindQualName(nspace, name); list; list = list->next) {
        if (list->object->otype == OT_TYPETAG)
            return ((ObjType *)list->object)->type;
    }
    return NULL;
}

Boolean CScope_FindTypeName(NameSpace *nspace, HashNameNode *name, NameResult *result)
{
    CScopeNSIterator iterator;
    NameSpaceObjectList *list;
    NameSpaceObjectList *scan;

    memclrw(result, sizeof(*result));
<<<<<<< ours
    if (nspace->usings != NULL && result->is_qualified == 0) {
        state.nspace = NULL;
        state.lookup = build_namespace_scope_rec(nspace);
    } else {
        state.nspace = nspace;
        state.lookup = NULL;
    }
    state.result = result;
    for (;;) {
        item = find_scope_object_list(&state, name);
        while (item != NULL) {
            switch (item->object->otype) {
                case 1:
                case 2:
                    return set_parse_result_from_objects(result, item, name);
||||||| base
    if (nspace->usings != NULL && result->is_qualified == 0) {
        state.namespaceCursor = NULL;
        state.scopeChain = build_namespace_scope_rec(nspace);
    } else {
        state.namespaceCursor = nspace;
        state.scopeChain = NULL;
    }
    state.lookupState = result;
    for (;;) {
        item = find_scope_object_list(&state, name);
        while (item != NULL) {
            switch (item->object->otype) {
                case 1:
                case 2:
                    return set_parse_result_from_objects(result, item, name);
=======
    CScope_NSIteratorInit(&iterator, nspace, result);
    do {
        list = find_scope_object_list(&iterator, name);
        for (scan = list; scan; scan = scan->next) {
            switch (scan->object->otype) {
#if VERSION >= VERSION_GC_2_7
                case OT_NAMESPACE:
                    result->nspace = ((ObjNameSpace *)scan->object)->nspace;
                    return 1;
#endif
                case OT_TYPE:
                case OT_TYPETAG:
                    return set_parse_result_from_objects(result, scan, name);
                default:
                    return 0;
>>>>>>> theirs
            }
        }
<<<<<<< ours
        if (state.lookup != NULL) {
            state.lookup = state.lookup->next;
            found = state.lookup != NULL;
        } else {
            state.nspace = state.nspace->parent;
            if (state.nspace != NULL) {
                if (state.nspace->usings != NULL && state.result->is_qualified == 0) {
                    state.lookup = build_namespace_scope_rec(state.nspace);
                    state.nspace = NULL;
                }
                found = 1;
            } else {
                found = 0;
            }
        }
        if (!found)
            break;
    }
||||||| base
        if (state.scopeChain != NULL) {
            state.scopeChain = state.scopeChain->outer;
            found = state.scopeChain != NULL;
        } else {
            state.namespaceCursor = state.namespaceCursor->parent;
            if (state.namespaceCursor != NULL) {
                if (state.namespaceCursor->usings != NULL && state.lookupState->is_qualified == 0) {
                    state.scopeChain = build_namespace_scope_rec(state.namespaceCursor);
                    state.namespaceCursor = NULL;
                }
                found = 1;
            } else {
                found = 0;
            }
        }
        if (!found)
            break;
    }
=======
    } while (CScope_NSIteratorNext(&iterator));
>>>>>>> theirs
    return 0;
}

ObjectList *remove_dalias_objects(NameSpaceObjectList *list)
{
    ObjectList *l;
    ObjectList *newlist;
    ObjectList **pp;
    ObjectList *p;

    l = (ObjectList *)list;
    if (l != NULL) {
        do {
<<<<<<< ours
            if (l->object->otype == OT_OBJECT && l->object->datatype == DALIAS) {
                newlist = CScope_CopyList((ObjectList *)list);
||||||| base
            if (l->object.value->otype == OT_OBJECT && l->object.value->datatype == DALIAS) {
                newlist = CScope_CopyList((ObjectList *)list);
=======
            if (l->object.value->otype == OT_OBJECT && l->object.value->datatype == DALIAS) {
                newlist = (ObjectList *)CScope_CopyList(list);
>>>>>>> theirs
                l = newlist;
                pp = &l;
                while ((p = *pp) != NULL) {
                    if (p->object->otype == OT_OBJECT && p->object->datatype == DALIAS)
                        *pp = p->next;
                    else
                        pp = &p->next;
                }
                return l;
            }
            l = l->next;
        } while (l != NULL);
    }
    return (ObjectList *)list;
}

ObjectList *CScope_GetLocalObject(NameSpace *nspace, HashNameNode *name)
{
    NameSpaceObjectList *nol;
    Object *obj;

    if ((nol = CScope_FindQualName(nspace, name)) != NULL) {
        obj = (Object *)nol->object;
        switch (obj->otype) {
            case OT_OBJECT:
                return remove_dalias_objects(nol);
            case OT_TYPETAG:
                break;
            default:
                CError_ReportError(ERR_IDENTIFIER_REDECLARED, name->name);
                return NULL;
        }
    }
    return NULL;
}

BClassList *CScope_GetClassAccessPath(BClassList *list, TypeClass *tclass)
{
    BClassList *scan;
    BClassList *list2;

    if (!list)
        return NULL;
    list = CScope_GetBaseAccessPathEnd(list);
    for (scan = list; scan; scan = scan->next) {
        if (scan->type == (Type *)tclass)
            return scan;
    }
    if ((list2 = CScope_GetAccessPath(tclass, TYPE_CLASS(list->type)))) {
        for (scan = list2; scan; scan = scan->next) {
            if (scan->type == list->type) {
                scan->next = list->next;
                return list2;
            }
        }
#if VERSION >= VERSION_GC_2_7
        CError_FATAL(3217);
#else
        CError_FATAL(3053);
#endif
    }
    return NULL;
}

Boolean CScope_ParseMemberName(TypeClass *tclass, NameResult *result, Boolean flag)
{
    HashNameNode *name;
#if VERSION >= VERSION_GC_2_7
    NameSpaceObjectList *list;
    Boolean dtorflag;
#endif
    SInt16 t;

    if (tk == TK_COLON_COLON) {
    restart:
        if (!CScope_ParseExprName(result))
            return 0;
<<<<<<< ours
        if (node->type != NULL && node->type->type == TYPETEMPLATE && ((TypeTemplDep *)node->type)->dtype == 1) {
||||||| base
        if (node->type.base != NULL && node->type.base->type == TYPETEMPLATE &&
            ((TypeTemplDep *)node->type.base)->kind == 1) {
=======

        if (result->type.base != NULL && result->type.base->type == TYPETEMPLATE &&
            ((TypeTemplDep *)result->type.base)->kind == 1) {
>>>>>>> theirs
            if (flag)
                return 1;
            CError_ReportError(ERR_ILLEGAL_USE_TEMPLATE_ARGUMENT_DEPENDENT_TYPE,
<<<<<<< ours
                               ((TypeTemplDep *)node->type)->u.qual.name->name);
            node->type = NULL;
||||||| base
                               ((TypeTemplDep *)node->type.base)->u.qual.name->name);
            node->type.base = NULL;
=======
                               ((TypeTemplDep *)result->type.base)->u.qual.name->name);
            result->type.base = NULL;
>>>>>>> theirs
            return 0;
        }

        if (result->is_destructor)
            return 1;
        else
            return CScope_FixMemberResult(tclass, result);
    }

    if (tk == TK_IDENTIFIER) {
        name = data_00587fa0;
        t = CPrepTokenizer_GetNextTokenAndRestorePosition();
        data_00587fa0 = name;
        switch (t) {
            case TK_COLON_COLON:
                memclrw(result, sizeof(*result));
                if (!find_and_append_class_member_path(result, tclass->nspace, name, 2))
                    goto restart;
                break;
            case '<':
                if (flag)
                    goto restart;
                break;
        }
#if VERSION >= VERSION_GC_2_7
    } else if (tk == '~') {
        memclrw(result, sizeof(*result));
        if (CScope_CheckDtorName(tclass, &dtorflag)) {
            if (dtorflag) {
                result->is_destructor = 1;
                return 1;
            }

            if (!(list = find_namespace_object(result, tclass->nspace, destructor_name, &result->nspace))) {
                CError_ReportError(ERR_UNDEFINED_IDENTIFIER,
                                   CError_GetQualifiedHashName(result->nspace, destructor_name));
                return 0;
            } else {
                return set_parse_result_from_objects(result, list, destructor_name);
            }
        }
        return 0;
#endif
    }

    memclrw(result, sizeof(*result));
    return parse_name_in_namespace(result, tclass->nspace);
}

static inline BClassList *CScope_GetBaseAccessPathEnd(BClassList *list)
{
    BClassList *best = list;
    ClassList *scan;

    do {
        if (!list->next)
            return best;
        for (scan = TYPE_CLASS(list->type)->bases; scan; scan = scan->next) {
            if (TYPE_CLASS(list->next->type) == scan->base)
                break;
        }
        if (!scan)
            best = list->next;
        list = list->next;
    } while (1);
}

static inline BClassList *CScope_GetAccessPath(TypeClass *src, TypeClass *dest)
{
    class_path_base = src;
    found_class = NULL;
    return find_base_class_path(src, dest, 0);
}

void add_using_declaration(BClassList *bases, NameSpace *scope, ObjBase *def, HashNameNode *name, char access)
{
    NameSpaceObjectList *lst;

    if (bases != NULL) {
        if (scope->theclass == NULL)
            CError_ReportError(ERR_ILLEGAL_ACCESS_USING_DECLARATION);
        else
            CClass_CheckBaseAccess(bases,
#if VERSION >= VERSION_GC_2_7
                                   NULL,
#endif
                                   def->access);
    }

    if (def->otype == OT_TYPE) {
        if (scope->theclass == NULL) {
            if ((lst = CScope_FindQualName(scope, name)) != NULL) {
                if (lst->object->otype == OT_TYPE && ((ObjType *)def)->type == ((ObjType *)lst->object)->type &&
                    ((ObjType *)def)->qual == ((ObjType *)lst->object)->qual)
                    return;
            }
        }
        {
            ObjType *copy = (ObjType *)galloc(sizeof(ObjType));
            *copy = *(ObjType *)def;
            copy->access = access;
            CScope_AddObject(scope, name, (ObjBase *)copy);
        }
        return;
    }

    if (def->otype == OT_TYPETAG) {
        if (scope->theclass == NULL) {
            if ((lst = CScope_FindQualName(scope, name)) != NULL) {
                if (lst->object->otype == OT_TYPETAG &&
                    ((ObjNameSpace *)def)->nspace == ((ObjNameSpace *)lst->object)->nspace)
                    return;
            }
        }
        {
            ObjNameSpace *copy = (ObjNameSpace *)galloc(sizeof(ObjNameSpace));
            *copy = *(ObjNameSpace *)def;
            copy->access = access;
            CScope_AddObject(scope, name, (ObjBase *)copy);
        }
        return;
    }

    if (def->otype == OT_ENUMCONST) {
        ObjEnumConst *copy = (ObjEnumConst *)galloc(sizeof(ObjEnumConst));
        *copy = *(ObjEnumConst *)def;
        copy->access = access;
        CScope_AddObject(scope, copy->name, (ObjBase *)copy);
        return;
    }

    if (def->otype == OT_MEMBERVAR) {
        if (scope->theclass != NULL) {
            ObjMemberVarPath *copy = galloc(sizeof(ObjMemberVarPath));
            *OBJ_MEMBER_VAR(copy) = *OBJ_MEMBER_VAR(def);
            copy->access = access;
            if ((bases = (BClassList *)CScope_GetClassAccessPath(CClass_GetPathCopy(bases, 1), scope->theclass)) !=
                    NULL &&
                bases->type == (Type *)scope->theclass) {
                copy->has_path = 1;
                copy->path = bases;
            } else {
                CError_ReportError(ERR_ILLEGAL_USE_NON_STATIC_MEMBER);
            }
            CScope_AddObject(scope, copy->name, (ObjBase *)copy);
        } else {
            CError_ReportError(ERR_ILLEGAL_USE_NON_STATIC_MEMBER);
        }
        return;
    }

    if (def->otype == OT_OBJECT) {
        if (scope->theclass == NULL) {
            for (lst = CScope_FindQualName(scope, ((Object *)def)->name); lst != NULL; lst = lst->next) {
                if (lst->object->otype == OT_OBJECT) {
                    Object *target = (Object *)lst->object;
                    while (target->datatype == DALIAS)
                        target = target->u.alias.object;
                    if ((Object *)def == target)
                        return;
                }
            }
        }
        {
            Object *copy = (Object *)galloc(sizeof(Object));
            *copy = *(Object *)def;
            copy->access = access;
            copy->datatype = DALIAS;
            copy->u.alias.object = (Object *)def;
            copy->u.alias.member = NULL;
            copy->u.alias.offset = 0;
            if (((TypeMemberFunc *)copy->type)->type == TYPEFUNC &&
                (((TypeMemberFunc *)copy->type)->flags & FUNC_METHOD) && !((TypeMemberFunc *)copy->type)->is_static) {
                if (scope->theclass == NULL ||
                    (copy->u.alias.member = (BClassList *)CScope_GetClassAccessPath(CClass_GetPathCopy(bases, 1),
                                                                                    scope->theclass)) == NULL ||
                    copy->u.alias.member->type != (Type *)scope->theclass) {
                    CError_ReportError(ERR_ILLEGAL_USE_NON_STATIC_MEMBER);
                    copy->u.alias.member = NULL;
                }
            }
            CScope_AddObject(scope, copy->name, (ObjBase *)copy);
        }
        return;
    }

    CError_ReportError(ERR_ILLEGAL_ACCESS_USING_DECLARATION);
    return;
}

#if VERSION >= VERSION_GC_2_7
static Boolean CScope_CheckDtorName(TypeClass *tclass, Boolean *flag)
{
    if ((tk = CPrepTokenizer_GetNextToken()) != TK_IDENTIFIER)
        CError_ReportError(ERR_IDENTIFIER_EXPECTED);

    if (tclass) {
        *flag = 0;
        if ((tclass->classname == data_00587fa0) ||
            (CScope_GetType(tclass->nspace, data_00587fa0, NULL) == (Type *)tclass) ||
            (CScope_GetType(cscope_current, data_00587fa0, NULL) == (Type *)tclass)) {
            if (!CClass_Destructor(tclass))
                *flag = 1;
            if ((tclass->flags & CLASS_IS_TEMPL_INST) && (CPrepTokenizer_GetNextTokenAndRestorePosition() == '<')) {
                tk = CPrepTokenizer_GetNextToken();
                if (!CTemplTool_EqualArgs(((TemplClassInst *)tclass)->targs,
                                          CTemplateNew_ParseTemplateArguments(NULL, 0)))
                    CError_ReportError(374);
            }
            return 1;
        }
    }

    CError_ReportError(ERR_EXPRESSION_SYNTAX_ERROR);
    return 0;
}
#endif

void CScope_AddClassUsingDeclaration(TypeClass *def, TypeClass *tp, HashNameNode *name, Boolean flag)
{
    NameResult result;
    NameSpaceObjectList *scan;

    memclrw(&result, sizeof(result));
    if (!find_and_append_class_member_path(&result, tp->nspace, name, 0) || !CScope_FixMemberResult(def, &result)) {
        CError_ReportError(ERR_ILLEGAL_USE_TEMPLATE_ARGUMENT_DEPENDENT_TYPE, name->name);
        return;
    }

    if (result.objects) {
        for (scan = result.objects; scan; scan = scan->next) {
            switch (scan->object->otype) {
                case OT_ENUMCONST:
                case OT_MEMBERVAR:
                case OT_OBJECT:
                    add_using_declaration(result.basePath, def->nspace, scan->object, result.name, flag);
                    break;
            }
        }
    } else {
        if (result.object)
            add_using_declaration(result.basePath, def->nspace, result.object, result.name, flag);
        else
            CError_ReportError(ERR_ILLEGAL_USE_TEMPLATE_ARGUMENT_DEPENDENT_TYPE, name->name);
    }
}

static Boolean CScope_ObjectIsFunction(Object *obj)
{
    return obj->otype == OT_OBJECT && obj->type->type == TYPEFUNC;
}

static NameSpaceObjectList *CScope_FindQualName(NameSpace *nspace, HashNameNode *name)
{
    NameSpaceName *scan;

    if (!nspace->is_hash)
        scan = nspace->data.list;
    else
        scan = nspace->data.hash[name->hashval & 0x3ff];

    for (; scan; scan = scan->next) {
        if (scan->name == name)
            return &scan->first;
    }

    return NULL;
}

void CScope_ParseUsingDeclaration(NameSpace *nspace, AccessType flag, Boolean unused)
{
    NameSpace *saveNSpace;
    Boolean isVirtual;
    Boolean consumedToken;
    NameSpaceObjectList *node;
    NameResult info;

    if (nspace->theclass != NULL) {
        isVirtual = (nspace->theclass->flags & Q_VIRTUAL) != 0;
        consumedToken = 0;
        if (tk == TK_TYPENAME) {
            if (!isVirtual)
                CError_ReportError(ERR_ILLEGAL_ACCESS_USING_DECLARATION);
            consumedToken = 1;
            tk = CPrepTokenizer_GetNextToken();
        }
        if (!CScope_ParseMemberName(nspace->theclass, &info, isVirtual)) {
            CError_ReportError(ERR_ILLEGAL_ACCESS_USING_DECLARATION);
            return;
        }
<<<<<<< ours
        if (info.type != NULL && info.type->type == TYPETEMPLATE && ((TypeTemplDep *)info.type)->dtype == 1) {
||||||| base
        if (info.type.base != NULL && info.type.base->type == TYPETEMPLATE &&
            ((TypeTemplDep *)info.type.base)->kind == 1) {
=======
        if (info.type.base != NULL && info.type.base->type == TYPETEMPLATE &&
            ((TypeTemplDep *)info.type.base)->kind == 1) {
#if VERSION >= VERSION_GC_2_7
            CError_ASSERT(3578, isVirtual);
#else
>>>>>>> theirs
            CError_ASSERT(3390, isVirtual);
#endif
            if (consumedToken) {
                ObjType *record = galloc(10);
                memclrw(record, 10);
                record->otype = OT_TYPE;
                record->access = flag;
                record->type = (Type *)info.type;
                CScope_AddObject(nspace, ((TypeTemplDep *)info.type)->u.qual.name, (ObjBase *)record);
            } else {
                CTemplateClass_AppendFuncDeclaration((TemplClass *)nspace->theclass, ((TypeTemplDep *)info.type), flag);
            }
            tk = CPrepTokenizer_GetNextToken();
            if (tk != ';')
                CError_ReportError(ERR_SEMICOLON_EXPECTED);
            return;
        }
        if (info.is_qualified == 0) {
            CError_ReportError(ERR_ILLEGAL_ACCESS_USING_DECLARATION);
            return;
        }
    } else {
        saveNSpace = cscope_current;
        cscope_current = nspace;
        if (!CScope_ParseExprName(&info) || info.is_qualified == 0) {
            cscope_current = saveNSpace;
            CError_ReportError(ERR_ILLEGAL_ACCESS_USING_DECLARATION);
            return;
        }
        cscope_current = saveNSpace;
    }

    if (info.objects != NULL) {
        for (node = info.objects; node != NULL; node = node->next) {
            if (node->object->otype == OT_OBJECT)
                add_using_declaration(info.basePath, nspace, node->object, info.name, flag);
        }
    } else if (info.object != NULL) {
        add_using_declaration(info.basePath, nspace, info.object, info.name, flag);
    } else {
        CError_ReportError(ERR_ILLEGAL_ACCESS_USING_DECLARATION);
    }
    tk = CPrepTokenizer_GetNextToken();
    if (tk != ';')
        CError_ReportError(ERR_SEMICOLON_EXPECTED);
}

static Boolean CScope_FixMemberResult(TypeClass *tclass, NameResult *result)
{
    result->basePath = CScope_GetClassAccessPath(result->basePath, tclass);
    if (result->basePath == NULL) {
        if (result->name != NULL)
            CError_ReportError(ERR_NOT_STRUCT_UNION_CLASS_MEMBER, result->name->name);
        else
            CError_ReportError(ERR_ILLEGAL_CLASS_MEMBER_ACCESS);
        return 0;
    }
    return 1;
}

NameSpace *parse_namespace_name(NameSpace *nameSpace)
{
    NameResult result;
    CScopeNSIterator iterator;
    NameSpaceObjectList *list;

    memclrw(&result, sizeof(result));
    if (tk == TK_COLON_COLON) {
        nameSpace = cscope_root;
        result.is_qualified = 1;
        tk = CPrepTokenizer_GetNextToken();
    }

    do {
        if (tk != TK_IDENTIFIER) {
            CError_ReportError(ERR_IDENTIFIER_EXPECTED);
            break;
        }
<<<<<<< ours
        if (nameSpace->usings != NULL && lookupState.is_qualified == 0) {
            search.nspace = NULL;
            search.lookup = build_namespace_scope_rec(nameSpace);
        } else {
            search.nspace = nameSpace;
            search.lookup = NULL;
        }
        search.result = &lookupState;
||||||| base
        if (nameSpace->usings != NULL && lookupState.is_qualified == 0) {
            search.namespaceCursor = NULL;
            search.scopeChain = build_namespace_scope_rec(nameSpace);
        } else {
            search.namespaceCursor = nameSpace;
            search.scopeChain = NULL;
        }
        search.lookupState = &lookupState;
=======

        CScope_NSIteratorInit(&iterator, nameSpace, &result);
>>>>>>> theirs
        do {
<<<<<<< ours
            result = find_scope_object_list(&search, data_00587fa0);
            if (result != NULL && result->object->otype == OT_NAMESPACE) {
                object = (ObjNameSpace *)result->object;
                nameSpace = object->nspace;
                break;
            }
            if (search.lookup != NULL) {
                search.lookup = search.lookup->next;
                found = (search.lookup != NULL);
            } else {
                search.nspace = search.nspace->parent;
                if (search.nspace != NULL) {
                    if (search.nspace->usings != NULL && search.result->is_qualified == 0) {
                        search.lookup = build_namespace_scope_rec(search.nspace);
                        search.nspace = NULL;
                    }
                    found = 1;
                } else {
                    found = 0;
                }
            }
            if (!found) {
                CError_ReportError(ERR_UNDEFINED_IDENTIFIER, data_00587fa0->name);
                break;
||||||| base
            result = find_scope_object_list(&search, data_00587fa0);
            if (result != NULL && result->object->otype == OT_NAMESPACE) {
                object = (ObjNameSpace *)result->object;
                nameSpace = object->nspace;
                break;
            }
            if (search.scopeChain != NULL) {
                search.scopeChain = search.scopeChain->outer;
                found = (search.scopeChain != NULL);
            } else {
                search.namespaceCursor = search.namespaceCursor->parent;
                if (search.namespaceCursor != NULL) {
                    if (search.namespaceCursor->usings != NULL && search.lookupState->is_qualified == 0) {
                        search.scopeChain = build_namespace_scope_rec(search.namespaceCursor);
                        search.namespaceCursor = NULL;
                    }
                    found = 1;
                } else {
                    found = 0;
                }
            }
            if (!found) {
                CError_ReportError(ERR_UNDEFINED_IDENTIFIER, data_00587fa0->name);
                break;
=======
            if ((list = find_scope_object_list(&iterator, data_00587fa0)) && list->object->otype == OT_NAMESPACE) {
                nameSpace = ((ObjNameSpace *)list->object)->nspace;
                goto some_goto;
>>>>>>> theirs
            }
        } while (CScope_NSIteratorNext(&iterator));
        CError_ReportError(ERR_UNDEFINED_IDENTIFIER, data_00587fa0->name);
    some_goto:
        if ((tk = CPrepTokenizer_GetNextToken()) != TK_COLON_COLON)
            break;
        result.is_qualified = 1;
        tk = CPrepTokenizer_GetNextToken();
    } while (1);

    return nameSpace;
}

void CScope_ParseNameSpaceAlias(HashNameNode *name)
{
    NameSpaceObjectList *list;
    ObjNameSpace *objns;

    if (!(list = CScope_FindQualName(cscope_current, name))) {
        tk = CPrepTokenizer_GetNextToken();
        objns = (ObjNameSpace *)galloc(sizeof(ObjNameSpace));
        memclrw(objns, sizeof(ObjNameSpace));
        objns->otype = OT_NAMESPACE;
        objns->access = ACCESSPUBLIC;
        objns->nspace = parse_namespace_name(cscope_current);
        CScope_AddObject(cscope_current, name, (ObjBase *)objns);
    } else if (list->object->otype != OT_NAMESPACE) {
        CError_ReportError(ERR_ILLEGAL_NAMESPACE);
        tk = CPrepTokenizer_GetNextToken();
        (void)parse_namespace_name(cscope_current);
    } else {
        tk = CPrepTokenizer_GetNextToken();
        if (parse_namespace_name(cscope_current) != ((ObjNameSpace *)list->object)->nspace)
            CError_ReportError(ERR_IDENTIFIER_REDECLARED, name->name);
    }
    if (tk != ';')
        CError_ReportError(ERR_SEMICOLON_EXPECTED);
}

unsigned int CScope_ParseUsingDirective(NameSpace *container)
{
    NameSpaceList *entry;
    NameSpace *object;

    object = parse_namespace_name(container);
    if (object != container) {
        entry = container->usings;
        while (entry) {
            if (entry->nspace == object)
                break;
            entry = entry->next;
        }
        if (!entry) {
            entry = (NameSpaceList *)galloc(sizeof(NameSpaceList));
            entry->next = container->usings;
            entry->nspace = object;
            container->usings = entry;
        }
    } else {
        entry = CError_ReportError(ERR_ILLEGAL_USE_NAMESPACE_NAME);
    }
    if (tk != ';')
        entry = CError_ReportError(ERR_SEMICOLON_EXPECTED);
    return (unsigned int)entry;
}
