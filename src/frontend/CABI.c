#define CERROR_FILE "CABI.c"
#include "version.h"
#include "compiler/common.h"
#include "compiler/CABI.h"
#include "compiler/enode.h"
#include "compiler/objects.h"
#include "compiler/scopes.h"
#include "compiler/types.h"
#include "compiler/CClass.h"
#include "compiler/CDecl.h"
#include "compiler/CError.h"
#include "compiler/CException.h"
#include "compiler/CExpr.h"
#include "compiler/CExpr2.h"
#include "compiler/CFunc.h"
#include "compiler/CInit.h"
#include "compiler/CMachine.h"
#include "compiler/CMangler.h"
#include "compiler/CObjC.h"
#include "compiler/CodeGen.h"
#include "compiler/CompilerTools.h"

struct HashNameNode *vtable_name;
struct Object *newh_func;

static VToff *trans_vtboffsets;
#if VERSION >= VERSION_GC_1_3
static Boolean cabi_loop_construct;
static TypeClass *cabi_loop_class;
static BClassList *cabi_pathcur;
static BClassList cabi_pathroot;
#endif
static Object *CABI_ThisArg(void);

#if VERSION >= VERSION_GC_1_3
#define ASSERT_LINE(old, current) (current)
#define VBASE_CTOR_OFFSET_SIZE 4
#define RESET_BASE_PATH(tclass)                                                                                        \
    (cabi_pathroot.next = NULL, cabi_pathroot.type = TYPE(tclass), cabi_pathcur = &cabi_pathroot)
#define BASE_PATH_CAST(expr) CClass_AccessPathCast(&cabi_pathroot, (expr), 0)
#define DEALLOCATION_TAKES_SIZE(func, withSize) (withSize)
#define ASSIGNMENT_NEEDS_CALL(tclass) (!CClass_IsTrivialCopyAssignClass(tclass))
#define COPY_REGION_ALIGN(type) CMach_GetTypeAlign(type)
#define ASSIGNS_BY_BLOCK_COPY(tclass)                                                                                  \
    ((tclass)->mode == CLASS_MODE_UNION || (copts.block_assign && CClass_IsTrivialCopyAssignClass(tclass)))
#else
#define ASSERT_LINE(old, current) (old)
#define VBASE_CTOR_OFFSET_SIZE stunsignedlong.size
#define RESET_BASE_PATH(tclass) (base_path_depth = 0)
#define BASE_PATH_CAST(expr) CClass_AdjustBasePointer((expr), base_path_depth, 0)
#define ASSIGNS_BY_BLOCK_COPY(tclass) 0
#define DEALLOCATION_TAKES_SIZE(func, withSize)                                                                        \
    (TYPE_FUNC((func)->type)->args != NULL && TYPE_FUNC((func)->type)->args->next != NULL)
#define ASSIGNMENT_NEEDS_CALL(tclass) CClass_AssignmentOperator(tclass)
#define COPY_REGION_ALIGN(type) 4
#endif

static inline void CABI_ApplyClassFlags(Object *obj, UInt8 flags)
{
    if (flags & CLASS_EFLAGS_INTERNAL)
        obj->flags |= OBJECT_INTERNAL;
    if (flags & CLASS_EFLAGS_IMPORT)
        obj->flags |= OBJECT_IMPORT;
    if (flags & CLASS_EFLAGS_EXPORT)
        obj->flags |= OBJECT_EXPORT;
}

static inline ENode *CABI_SourceArg(TypeClass *tclass, Boolean flag)
{
    ObjectList *list;

    CError_ASSERT(ASSERT_LINE(991, 1000), list = arguments);
    CError_ASSERT(ASSERT_LINE(992, 1001), list = list->next);
    if (flag && (tclass->flags & CLASS_HAS_VBASES))
        CError_ASSERT(ASSERT_LINE(993, 1002), list = list->next);
    CError_ASSERT(ASSERT_LINE(994, 1003), IS_TYPE_POINTER_ONLY(list->object->type));
    return create_objectnode(list->object);
}

static inline Object *CABI_FlagArg(void)
{
    CError_ASSERT(ASSERT_LINE(967, 976),
                  arguments && arguments->next && arguments->next->object->type->type == TYPEINT);
    return (Object *)arguments->next->object;
}

static inline Boolean CABI_IsOperatorNew(Object *obj)
{
    return obj->otype == OT_OBJECT && obj->type->type == TYPEFUNC && TYPE_FUNC(obj->type)->args &&
           TYPE_FUNC(obj->type)->args->type == TYPE(&stunsignedlong) && TYPE_FUNC(obj->type)->args->next == NULL;
}

static inline Object *CABI_GetNewObject(TypeClass *tclass)
{
    NameResult pr;
    NameSpaceObjectList *list;

    if (!tclass->sominfo && (tclass->flags & CLASS_HANDLEOBJECT)) {
        if (CScope_FindClassMemberObject(tclass, &pr, CMangler_OperatorName(TK_NEW))) {
            if (pr.object) {
                if (CABI_IsOperatorNew(OBJECT(pr.object)))
                    return OBJECT(pr.object);
            } else {
                for (list = pr.objects; list; list = list->next) {
                    if (CABI_IsOperatorNew(OBJECT(list->object)))
                        return OBJECT(list->object);
                }
            }
        }
        return newh_func;
    }
    return NULL;
}

static inline Statement *CABI_InitVBasePtrs(Statement *stmt, TypeClass *tclass)
{
    VClassList *vbase;
    ENode *expr;

    vbase = tclass->vbases;
    trans_vtboffsets = NULL;
    for (; vbase; vbase = vbase->next) {
        expr = build_vbase_ptr_initializers(CABI_MakeThisExpr(NULL, vbase->offset), tclass, tclass, vbase->base, 0);
        stmt = CFunc_InsertAfterStatement(ST_EXPRESSION, stmt);
        stmt->expr = expr;
    }
    return stmt;
}

static inline void CABI_RegisterVBaseDtor(Statement *stmt, VClassList *vbase)
{
    Object *dtor;

    if ((dtor = CClass_Destructor(vbase->base)))
        CExcept_RegisterMember(stmt, CABI_ThisArg(), vbase->offset, dtor, CABI_FlagArg(), 0);
}

static inline char inherit_vtable_member(TypeClass *classType)
{
    VTable *baseVtable;
    ClassList *base;

    for (base = classType->bases; base != NULL; base = base->next) {
        if (base->is_virtual == 0 && (baseVtable = base->base->vtable) != NULL && base->offset == 0) {
            classType->vtable->offset = baseVtable->offset;
            return 1;
        }
    }
    return 0;
}

static inline SInt32 CABI_GetBaseSize(TypeClass *tclass)
{
    SInt32 size = tclass->size;

    if (copts.vbase_abi_v2 && tclass->vbases)
        return tclass->vbases->offset;

    return size;
}

Type *CABI_GetSizeTType(void)
{
    return TYPE(&stunsignedlong);
}

Type *CABI_GetPtrDiffTType(void)
{
    return TYPE(&stsignedlong);
}

SInt16 CABI_ComputeAlignmentPadding(Type *data, SInt32 mask)
{
    SInt16 value;
    SInt32 alignment;

    value = CMachine_GetTypeAlignment(data);
    alignment = value;
    if (alignment <= 1) {
        return 0;
    }
    return (alignment - (mask & (alignment - 1U))) & (alignment - 1U);
}

void CABI_ReverseBitField(TypeBitfield *tbitfield)
{
    UInt32 bits;

    switch (tbitfield->bitfieldtype->size) {
        case 1:
            bits = 8;
            break;
        case 2:
            bits = 16;
            break;
        case 4:
            bits = 32;
            break;
        case 8:
            bits = 64;
            break;
        default:
            CError_FATAL(ASSERT_LINE(168, 172));
    }
    tbitfield->offset = bits - tbitfield->offset - tbitfield->bitlength;
}

void layout_nonvirtual_bases(void *abiContext, TypeClass *derivedClass)
{
    TypeClass *base;
    ClassList *baseEntry;
    SInt32 offset;
    VClassList *virtualBase;
    Boolean previousBaseWasEmpty;

    previousBaseWasEmpty = 0;
    offset = derivedClass->size;
    for (baseEntry = derivedClass->bases; baseEntry != NULL; baseEntry = baseEntry->next) {
        if (!baseEntry->is_virtual) {
            base = baseEntry->base;
            if (!(base->flags & CLASS_EMPTY)) {
                baseEntry->offset = CMach_MemberAlignValue(TYPE(base), offset) + offset;
                if (copts.vbase_abi_v2) {
                    offset = baseEntry->offset + CABI_GetBaseSize(base);
                } else {
                    offset = baseEntry->offset + base->size;
                    for (virtualBase = base->vbases; virtualBase != NULL; virtualBase = virtualBase->next)
                        offset -= virtualBase->base->size;
                }
                previousBaseWasEmpty = 0;
            } else {
                if (previousBaseWasEmpty)
                    baseEntry->offset = ++offset;
                else
                    baseEntry->offset = offset;
                previousBaseWasEmpty = 1;
            }
        }
    }
    derivedClass->size = offset;
}

void layout_class_ivars(ClassLayout *member, TypeClass *type)
{
    SInt32 unionOffset;
    Boolean removeUnnamed;
    Boolean firstUnionMember;
    SInt32 maximumSize;
    TypeClass *unionType;
    SInt32 offset;
    ObjMemberVar **link;
    ObjMemberVar *mem;
    ObjMemberVar *node;
    SInt32 initialSize;
    HashNameNode *name;
    SInt32 size;

    removeUnnamed = 0;
    initialSize = maximumSize = type->size;
    CMach_StructLayoutInitOffset(initialSize);
    unionType = NULL;
    for (mem = type->ivars; mem != NULL; mem = mem->next) {
        if (mem->anonunion == 0) {
            if ((mem->offset & 0x80000000) == 0) {
                if (type->mode == CLASS_MODE_UNION)
                    CMach_StructLayoutInitOffset(initialSize);
                if (mem->type->type == TYPEBITFIELD)
                    mem->offset = CMach_StructLayoutBitfield(TYPE_BITFIELD(mem->type), mem->qual);
                else
                    mem->offset = CMach_StructLayoutGetOffset(mem->type, mem->qual);
                if (type->mode == CLASS_MODE_UNION && (size = CMach_StructLayoutGetCurSize()) > maximumSize)
                    maximumSize = size;
                unionType = NULL;
            } else {
                if (unionType == NULL)
                    CError_FATAL(ASSERT_LINE(408, 412));
                name = mem->name;
                if (name == NULL) {
                    offset = 0;
                } else {
                    node = unionType->ivars;
                    for (;;) {
                        if (node->name == name) {
                            offset = node->offset;
                            break;
                        }
                        node = node->next;
                        if (node == NULL)
                            CError_FATAL(ASSERT_LINE(358, 362));
                    }
                }
                mem->offset = unionOffset + offset;
                if (firstUnionMember == 0)
                    mem->anonunion = 1;
                firstUnionMember = 0;
            }
            if (mem->name == unnamed_name || mem->name == NULL)
                removeUnnamed = 1;
        } else {
            if (mem->type->type != TYPECLASS)
                CError_FATAL(ASSERT_LINE(418, 422));
            if (type->mode == CLASS_MODE_UNION)
                CMach_StructLayoutInitOffset(initialSize);
            unionOffset = CMach_StructLayoutGetOffset(mem->type, mem->qual);
            unionType = TYPE_CLASS(mem->type);
            firstUnionMember = 1;
            if (type->mode == CLASS_MODE_UNION && (offset = CMach_StructLayoutGetCurSize()) > maximumSize)
                maximumSize = offset;
            removeUnnamed = 1;
        }
        if (member->vtable_ivar == mem)
            type->vtable->offset = mem->offset;
    }
    if (removeUnnamed) {
        link = &type->ivars;
        while ((node = *link) != NULL) {
            if (node->name == NULL || node->name == unnamed_name)
                *link = node->next;
            else
                link = &node->next;
        }
    }
    if (type->mode == CLASS_MODE_UNION)
        type->size = maximumSize;
    else
        type->size = CMach_StructLayoutGetCurSize();
    if (copts.reverse_bitfields != 0) {
        for (mem = type->ivars; mem != NULL; mem = mem->next) {
            if (mem->type->type != TYPEBITFIELD)
                continue;
            CABI_ReverseBitField(TYPE_BITFIELD(mem->type));
        }
    }
}

Object *CABI_FindZeroVirtualBaseMember(TypeClass *scope, Object *key)
{
    NameSpaceObjectList *entry;
    ClassList *node = scope->bases;
    Object *object;
    Object *result;

    while (node != NULL) {
        if (!node->is_virtual && node->offset == 0 && node->voffset == 0 && node->base->vtable != NULL) {
            for (entry = CScope_FindName(node->base->nspace, key->name); entry != NULL; entry = entry->next) {
                if ((object = OBJECT(entry->object))->otype == OT_OBJECT && object->datatype == DVFUNC &&
                    CClass_GetOverrideKind(TYPE_FUNC(object->type), TYPE_FUNC(key->type), 0) == 1) {
                    return object;
                }
            }
            result = CABI_FindZeroVirtualBaseMember(node->base, key);
            if (result != NULL) {
                return result;
            }
        }
        node = node->next;
    }
    return NULL;
}

void CABI_AddVTable(TypeClass *tclass)
{
    tclass->vtable = galloc(sizeof(VTable));
    memclrw(tclass->vtable, sizeof(VTable));
}

SInt32 CABI_GetVTableOffset(TypeClass *tclass)
{
    return 0;
}

int get_vtable_size_without_vbases(TypeClass *cl)
{
    SInt32 result = cl->vtable->size;
    VClassList *vb;

    for (vb = cl->vbases; vb; vb = vb->next) {
        if (vb->base->vtable)
            result = result - get_vtable_size_without_vbases(vb->base);
    }
    return result;
}

void layout_vtable(ClassLayout *layout, TypeClass *classType)
{
    SInt32 size;
    ObjBase *objbase;
    Object *obj;
    ObjMemberVar *ivar;
    ClassList *base;
    VClassList *vbase;
    int i;

    size = 0;

    if (!classType->vtable) {
        CABI_AddVTable(classType);
        layout->firstVirtualSlot = layout->lex_order_count - 1;
    }

    if (!inherit_vtable_member(classType)) {
        ivar = galloc(sizeof(ObjMemberVar));
        memclrw(ivar, sizeof(ObjMemberVar));

        ivar->otype = OT_MEMBERVAR;
        ivar->access = ACCESSPUBLIC;
        ivar->name = vtable_name;
        ivar->type = TYPE(&void_ptr);
        layout->vtable_ivar = ivar;

        for (i = layout->firstVirtualSlot;; i--) {
            if (i < 0) {
                ivar->next = classType->ivars;
                classType->ivars = ivar;
                break;
            }

            CError_ASSERT(ASSERT_LINE(662, 666), layout->objlist[i]);

            if (layout->objlist[i]->otype == OT_MEMBERVAR) {
                ivar->next = OBJ_MEMBER_VAR(layout->objlist[i])->next;
                OBJ_MEMBER_VAR(layout->objlist[i])->next = ivar;
                break;
            }
        }

        if (classType->flags & (CLASS_SINGLE_OBJECT | CLASS_COM_OBJECT))
            size = void_ptr.size;
        else
            size = 8;
    } else {
        layout->vtable_ivar = NULL;
    }

    for (base = classType->bases; base; base = base->next) {
        if (base->base->vtable && !base->is_virtual) {
            base->voffset = size;
            if (copts.vbase_abi_v2) {
                size += get_vtable_size_without_vbases(base->base);
            } else {
                size += base->base->vtable->size;
                for (vbase = base->base->vbases; vbase; vbase = vbase->next) {
                    if (vbase->base->vtable)
                        size -= vbase->base->vtable->size;
                }
            }
        }
    }

    for (i = 0; i < layout->lex_order_count; i++) {
        CError_ASSERT(ASSERT_LINE(710, 714), objbase = layout->objlist[i]);

        if (objbase->otype == OT_OBJECT && OBJECT(objbase)->datatype == DVFUNC) {
            TypeMemberFunc *tmethod = TYPE_METHOD(OBJECT(objbase)->type);
            Object *baseobj = CABI_FindZeroVirtualBaseMember(classType, OBJECT(objbase));

            if (baseobj) {
                tmethod->vtbl_index = TYPE_METHOD(baseobj->type)->vtbl_index;
            } else {
                tmethod->vtbl_index = size;
                size += 4;
            }
        }
    }

    for (vbase = classType->vbases; vbase; vbase = vbase->next) {
        if (vbase->base->vtable) {
            vbase->voffset = size;
            if (copts.vbase_abi_v2)
                size += get_vtable_size_without_vbases(vbase->base);
            else
                size += vbase->base->vtable->size;
        }
    }

    obj = CParser_NewCompilerDefDataObject();
    CABI_ApplyClassFlags(obj, classType->eflags);

    obj->name = CMangler_VTableName(classType);
    obj->type = CDecl_NewStructType(size, 4);
#if VERSION >= VERSION_GC_1_3
    obj->qual = Q_CONST;
#endif
    obj->nspace = classType->nspace;
    switch ((SInt8)classType->action) {
        case 0:
            obj->sclass = TK_STATIC;
            obj->qual |= Q_IMPLICIT_WEAK;
            break;
    }

    CParser_UpdateObject(obj, NULL);

    classType->vtable->object = obj;
    classType->vtable->owner = classType;
    classType->vtable->size = size;
}

void CABI_LayoutClass(struct ClassLayout *members, TypeClass *type)
{
    int baseSize;
    int size;
    int virtualSize;
    ClassList *base;
    int baseClassSize;
    VClassList *vbase;
    SInt32 alignment;
    short padding;
    TypeClass *baseClass;
    char useVirtualOffset;
    int alignmentMask;
    char savedMode;
    savedMode = copts.structalignment;
    type->size = 0;
    if (type->sominfo == NULL) {
        if (type->bases != NULL) {
            layout_nonvirtual_bases(members, type);
        }
        if ((type->flags & CLASS_HAS_VBASES) != 0) {
            baseSize = type->size;
            base = type->bases;
            while (base != NULL) {
                if (base->is_virtual != 0) {
                    base->offset = CMach_MemberAlignValue(TYPE(&void_ptr), baseSize) + baseSize;
                    baseSize = base->offset + void_ptr.size;
                }
                base = base->next;
            }
            type->size = baseSize;
        }
        if (members->has_vtable != 0) {
            layout_vtable(members, type);
        }
        layout_class_ivars(members, type);
        if ((type->flags & CLASS_HAS_VBASES) != 0) {
            virtualSize = type->size;
            vbase = type->vbases;
            while (vbase != NULL) {
                vbase->offset = CMach_MemberAlignValue(TYPE(vbase->base), virtualSize) + virtualSize;
                useVirtualOffset = copts.vbase_abi_v2;
                baseClass = vbase->base;
                baseClassSize = baseClass->size;
                if (useVirtualOffset != 0 && baseClass->vbases != NULL) {
                    baseClassSize = baseClass->vbases->offset;
                }
                virtualSize = vbase->offset + baseClassSize;
                if (vbase->has_override != 0) {
                    virtualSize += CMach_MemberAlignValue(TYPE(&stunsignedlong), virtualSize) + VBASE_CTOR_OFFSET_SIZE;
                }
                vbase = vbase->next;
            }
            type->size = virtualSize;
        }
    } else {
        copts.structalignment = 2;
        layout_class_ivars(members, type);
    }
    type->align = CMach_GetClassAlign(type);
    if (type->size == 0) {
        type->size = 1;
        type->flags |= CLASS_EMPTY;
    } else {
        size = type->size;
        alignment = CMachine_GetTypeAlignment(TYPE(type));
        if (alignment <= 1) {
            padding = 0;
        } else {
            alignmentMask = alignment - 1;
            padding = alignmentMask & alignment - (size & alignmentMask);
        }
        type->size += padding;
    }
    type->flags |= CLASS_COMPLETED;
    copts.structalignment = savedMode;
}

void CABI_MakeDefaultArgConstructor(TypeClass *theclass, Object *function)
{
    DefArgCtorInfo *defaults;
    ENodeList *callArgs;
    FuncArg *arg;
    FuncArg *formalArgs;
    char savedState;
    CScopeSave savedScope;
    Statement body;
    Statement statement;
#if VERSION >= VERSION_GC_1_3
    CError_FATAL(860);
#endif
    if (anyerrors != 0 || function->access == ACCESSNONE) {
        return;
    }
    CError_ASSERT(ASSERT_LINE(857, 866), (defaults = function->u.func.defargdata) != 0);
    CABI_ApplyClassFlags(function, theclass->eflags);
    CScope_SetFunctionScope(function, &savedScope);
    CFunc_FuncGenSetup(&body, function);
    savedState = copts.filesyminfo;
    copts.filesyminfo = 0;
    CFunc_SetupNewFuncArgs(function, TYPE_METHOD(function->type)->args);
    if ((theclass->flags & CLASS_HAS_VBASES) != 0) {
        arguments->next->object->name = unnamed_name;
    }
    body.next = &statement;
    memclrw(&statement, sizeof(statement));
    statement.type = ST_RETURN;
    statement.expr = lalloc(sizeof(ENode));
    statement.expr->type = EFUNCCALL;
    statement.expr->cost = 200;
    statement.expr->flags = 0;
    statement.expr->rtype = TYPE(&void_ptr);
    statement.expr->data.funccall.funcref = CExpr_MakeObjRefNode(defaults->default_func, 0);
    statement.expr->data.funccall.functype = (TypeFunc *)defaults->default_func->type;
    formalArgs = TYPE_METHOD(defaults->default_func->type)->args;
    statement.expr->data.funccall.args = lalloc(sizeof(ENodeList));
    callArgs = statement.expr->data.funccall.args;
    callArgs->node = create_objectnode(arguments->object);
    if ((theclass->flags & CLASS_HAS_VBASES) != 0) {
        formalArgs = formalArgs->next;
        callArgs = callArgs->next = lalloc(sizeof(ENodeList));
        callArgs->node = create_objectnode(arguments->next->object);
    }
    arg = formalArgs->next;
    callArgs = callArgs->next = lalloc(sizeof(ENodeList));
    callArgs->node = fn_00513040(defaults->default_arg, 0);
    while ((arg = arg->next) != NULL && arg->dexpr != NULL) {
        callArgs = callArgs->next = lalloc(sizeof(ENodeList));
        callArgs->node = fn_00513040(arg->dexpr, 0);
    }
    callArgs->next = NULL;
    CFunc_CodeCleanup(&body);
    CFunc_Gen(&body, function, 0);
    CScope_RestoreScope(&savedScope);
    copts.filesyminfo = savedState;
    function->u.func.defargdata = NULL;
}

static Object *CABI_ThisArg(void)
{
    CError_ASSERT(ASSERT_LINE(922, 931), arguments && IS_TYPE_POINTER_ONLY(arguments->object->type));
    return arguments->object;
}

ENode *CABI_MakeThisExpr(TypeClass *typeClass, int count)
{
    ENode *expr;
    if (typeClass != NULL) {
        if (typeClass->sominfo == NULL) {
            expr = create_objectnode(CABI_ThisArg());
#if VERSION < VERSION_GC_1_3
            expr->rtype = TYPE(&void_ptr);
#endif
            if ((typeClass->flags & CLASS_HANDLEOBJECT) != 0) {
                expr = makemonadicnode(expr, EINDIRECT);
            }
        } else {
            expr = CSOM_GetOrCreateLocalObjectNode(typeClass);
        }
    } else {
        expr = create_objectnode(CABI_ThisArg());
        expr->rtype = TYPE(&void_ptr);
    }
    if (count != 0) {
        expr = makediadicnode(expr, intconstnode(TYPE(&stunsignedlong), count), EADD);
    }
    return expr;
}

ENode *build_vbase_ptr_initializers(ENode *expr, TypeClass *func, TypeClass *cls, TypeClass *vbase, SInt32 offset)
{
    ClassList *list;
    VToff *p;
    SInt32 off;
    ENode *n;

    for (list = cls->bases; list; list = list->next) {
        if (list->base == vbase && list->is_virtual) {
            off = offset + list->offset;
            for (p = trans_vtboffsets; p; p = p->next)
                if (off == p->off)
                    break;
            if (!p) {
                p = lalloc(sizeof(VToff));
                p->off = off;
                p->next = trans_vtboffsets;
                trans_vtboffsets = p;
                n = create_objectnode(CABI_ThisArg());
                n->rtype = TYPE(&void_ptr);
                if (off)
                    n = makediadicnode(n, intconstnode(TYPE(&stunsignedlong), off), EADD);
                expr = makediadicnode(makemonadicnode(n, EINDIRECT), expr, EASS);
            }
        }
        if (!list->is_virtual)
            off = offset + list->offset;
        else
            off = CClass_VirtualBaseOffset(func, list->base);
        expr = build_vbase_ptr_initializers(expr, func, list->base, vbase, off);
    }
    return expr;
}

BaseOffsetPath *find_shortest_virtual_base_offset_path(TypeClass *tclass, TypeClass *baseclass)
{
    ClassList *base;
    BaseOffsetPath *best;
    BaseOffsetPath *list;
    BaseOffsetPath *scan;
    short bestLength;
    short length;

    for (base = tclass->bases; base; base = base->next) {
        if (base->base == baseclass && base->is_virtual) {
            best = lalloc(sizeof(BaseOffsetPath));
            best->next = NULL;
            best->offset = base->offset;
            return best;
        }
    }

    best = NULL;

    for (base = tclass->bases; base; base = base->next) {
        if ((list = find_shortest_virtual_base_offset_path(base->base, baseclass))) {
            for (scan = list->next, length = 1; scan; scan = scan->next)
                length++;

            if (base->is_virtual)
                length++;

            if (!best || length < bestLength) {
                if (base->is_virtual) {
                    best = lalloc(sizeof(BaseOffsetPath));
                    best->next = list;
                    best->offset = base->offset;
                } else {
                    best = list;
                    best->offset += base->offset;
                }
                bestLength = length;
            }
        }
    }

    return best;
}

static SInt32 CABI_FindNVBase(TypeClass *tclass, TypeClass *baseclass, SInt32 offset)
{
    ClassList *base;
    SInt32 tmp;

    if (tclass == baseclass)
        return offset;
    for (base = tclass->bases; base; base = base->next) {
        if (!base->is_virtual && (tmp = CABI_FindNVBase(base->base, baseclass, offset + base->offset)) >= 0)
            return tmp;
    }
    return -1;
}

SInt32 CABI_GetCtorOffsetOffset(TypeClass *tclass, TypeClass *baseclass)
{
    SInt32 basesize;
    SInt32 size;
    char savealign;

    size = CABI_GetBaseSize(tclass);
    if (baseclass) {
        basesize = CABI_FindNVBase(tclass, baseclass, 0);
        CError_ASSERT(ASSERT_LINE(1169, 1178), basesize >= 0);
        size -= basesize;
    }
    savealign = copts.structalignment;
    if (tclass->eflags & CLASS_EFLAGS_F0)
        copts.structalignment = ((tclass->eflags & CLASS_EFLAGS_F0) >> 4) - 1;
    size += CMach_MemberAlignValue(TYPE(&stunsignedlong), size);
    copts.structalignment = savealign;
    return size;
}

Statement *assign_vbase_ctor_offsets(Statement *list, TypeClass *cls)
{
    VClassList *vb;
    ENode *obj;
    BaseOffsetPath *path;
    SInt32 vbaseoffset;
    SInt32 value;
    Object *thisnode;
    ENode *expr;
    SInt32 ctoroffset;

    thisnode = NULL;
    for (vb = cls->vbases; vb != NULL; vb = vb->next) {
        if (vb->has_override) {
            if (thisnode == NULL)
                thisnode = create_temp_object(TYPE(&void_ptr));
            vbaseoffset = CClass_VirtualBaseOffset(cls, vb->base);
            ctoroffset = CABI_GetCtorOffsetOffset(vb->base, NULL);
            path = find_shortest_virtual_base_offset_path(cls, vb->base);
            CError_ASSERT(ASSERT_LINE(1118, 1127), path != NULL);
            value = path->offset;
            obj = create_objectnode(CABI_ThisArg());
            obj->rtype = TYPE(&void_ptr);
            if (value != 0)
                obj = makediadicnode(obj, intconstnode(TYPE(&stunsignedlong), value), EADD);
            obj = makemonadicnode(obj, EINDIRECT);
            while ((path = path->next) != NULL) {
                if (0 != path->offset)
                    obj = makediadicnode(obj, intconstnode(TYPE(&stunsignedlong), path->offset), EADD);
                obj = makemonadicnode(obj, EINDIRECT);
            }
            value = (SInt32)obj;
            CError_ASSERT(ASSERT_LINE(1206, 1215), value != 0);
            expr = makediadicnode(create_objectnode(thisnode), obj, EASS);
            list = CFunc_InsertAfterStatement(ST_EXPRESSION, list);
            list->expr = expr;

            expr = makediadicnode(create_objectnode(thisnode), intconstnode(TYPE(&stunsignedlong), ctoroffset), EADD);
            expr = makemonadicnode(expr, EINDIRECT);
            expr->rtype = TYPE(&stunsignedlong);
            obj = create_objectnode(CABI_ThisArg());
            obj->rtype = TYPE(&void_ptr);
            if (vbaseoffset != 0)
                obj = makediadicnode(obj, intconstnode(TYPE(&stunsignedlong), vbaseoffset), EADD);
            expr = makediadicnode(expr, makediadicnode(obj, create_objectnode(thisnode), ESUB), EASS);
            list = CFunc_InsertAfterStatement(ST_EXPRESSION, list);
            list->expr = expr;
        }
    }
    return list;
}

Statement *assign_vtable_pointers(Statement *stmt, Object *vtableObj, TypeClass *tclass, TypeClass *baseclass,
                                  SInt32 offset, SInt32 voffset)
{
    ClassList *base;
#if VERSION >= VERSION_GC_1_3
    BClassList *orig_pathcur;
    BClassList path;
#endif
    SInt32 newOffset;
    SInt32 newVOffset;
    VToff *offsetList;
    SInt32 vtblOffset;
    ENode *vtblExpr;
    ENode *pathExpr;

    if (baseclass->vtable->owner == baseclass) {
        vtblOffset = offset + baseclass->vtable->offset;
        for (offsetList = trans_vtboffsets; offsetList; offsetList = offsetList->next) {
            if (vtblOffset == offsetList->off)
                break;
        }

        if (!offsetList) {
            offsetList = lalloc(sizeof(VToff));
            offsetList->off = vtblOffset;
            offsetList->next = trans_vtboffsets;
            trans_vtboffsets = offsetList;

            vtblExpr = create_objectrefnode(vtableObj);
            vtblExpr->rtype = TYPE(&void_ptr);
            if (voffset)
                vtblExpr = makediadicnode(vtblExpr, intconstnode(TYPE(&stunsignedlong), voffset), EADD);

            pathExpr = BASE_PATH_CAST(CABI_MakeThisExpr(tclass, 0));
            if (baseclass->vtable->offset != 0 && canadd(pathExpr, baseclass->vtable->offset) == 0) {
                pathExpr =
                    makediadicnode(pathExpr, intconstnode(TYPE(&stunsignedlong), baseclass->vtable->offset), EADD);
                optimizecomm(pathExpr);
            }

            stmt = CFunc_InsertAfterStatement(ST_EXPRESSION, stmt);
            stmt->expr = makediadicnode(makemonadicnode(pathExpr, EINDIRECT), vtblExpr, EASS);
        }
    }

    for (base = baseclass->bases; base; base = base->next) {
        if (base->base->vtable) {
#if VERSION >= VERSION_GC_1_3
            orig_pathcur = cabi_pathcur;

            cabi_pathcur->next = &path;
            path.next = NULL;
            path.type = TYPE(base->base);
            cabi_pathcur = &path;
#else
            base_path[base_path_depth] = base;
            base_path_depth++;
#endif

            if (base->is_virtual) {
                newOffset = CClass_VirtualBaseOffset(tclass, base->base);
                newVOffset = CClass_VirtualBaseVTableOffset(tclass, base->base);
            } else {
                newOffset = offset + base->offset;
                newVOffset = voffset + base->voffset;
            }

            stmt = assign_vtable_pointers(stmt, vtableObj, tclass, base->base, newOffset, newVOffset);

#if VERSION >= VERSION_GC_1_3
            cabi_pathcur = orig_pathcur;
#else
            base_path_depth--;
#endif
        }
    }

    return stmt;
}

Object *CABI_ConstructorCallsNew(TypeClass *tclass)
{
    HashNameNode *name;
    NameResult result;
    NameSpaceObjectList *list;

    if (tclass->sominfo == NULL && (tclass->flags & CLASS_HANDLEOBJECT) != 0) {
        name = CMangler_OperatorName(TK_NEW);
        if (CScope_FindClassMemberObject(tclass, &result, name)) {
            if (result.object != NULL) {
                if (CABI_IsOperatorNew(OBJECT(result.object)))
                    return OBJECT(result.object);
            } else {
                for (list = result.objects; list != NULL; list = list->next) {
                    if (CABI_IsOperatorNew(OBJECT(list->object)))
                        return OBJECT(list->object);
                }
            }
        }
        return newh_func;
    }
    return NULL;
}

void CABI_InsertConstructorInitialization(Object *obj, Statement *stmt, TypeClass *tclass,
                                          Statement *(*callback)(Statement *, TypeClass *, TypeClass *, SInt32,
                                                                 Boolean),
                                          Boolean has_try)
{
    Object *function;
    Statement *current;
    CLabel *label;
    ENode *expr;
    VClassList *virtualBase;
    ClassList *base;
    ObjMemberVar *member;
    CtorChain *initializer;
#if VERSION >= VERSION_GC_1_3
    Object *destructor;
    Boolean errorflag;
#else
    ENode *args;
    ENode *constructorRef;
    ENode *destructorRef;
#endif
    Type *type;
    VTable *vtable;

    current = stmt;
    if ((function = CABI_GetNewObject(tclass))) {
        label = newlabel();
        current = CFunc_InsertAfterStatement(ST_IFGOTO, stmt);
        current->expr = CABI_MakeThisExpr(NULL, 0);
        current->label = label;
        expr = funccallexpr(function, intconstnode(TYPE(&stunsignedlong), tclass->size), NULL, NULL, NULL);
        expr = makediadicnode(CABI_MakeThisExpr(NULL, 0), expr, EASS);
        current = CFunc_InsertAfterStatement(ST_IFGOTO, current);
        current->expr = (ENode *)expr;
        current->label = label;
        current = CFunc_InsertAfterStatement(ST_RETURN, current);
        current->expr = NULL;
        current = CFunc_InsertAfterStatement(ST_LABEL, current);
        current->label = label;
        label->stmt = current;
    }

    if (has_try) {
        for (current = stmt;; current = current->next) {
            CError_ASSERT(ASSERT_LINE(1393, 1408), current);
            if (current->type == ST_BEGINCATCH)
                break;
        }
    }

    if (!tclass->sominfo) {
        if (tclass->flags & CLASS_HAS_VBASES) {
            label = newlabel();
            current = CFunc_InsertAfterStatement(ST_IFGOTO, current);
            expr = create_objectnode(CABI_FlagArg());
            current->expr = CExpr_New_EEQU_Node(expr, intconstnode(TYPE(&stsignedshort), 0));
            current->label = label;
            current = CABI_InitVBasePtrs(current, tclass);

            for (virtualBase = tclass->vbases; virtualBase; virtualBase = virtualBase->next) {
                if (!callback) {
                    for (initializer = ctor_chain; initializer; initializer = initializer->next) {
                        if (initializer->what == INIT_VBASE && initializer->u.vbase == virtualBase)
                            break;
                    }
                    if (initializer) {
                        current = CFunc_InsertAfterStatement(ST_EXPRESSION, current);
                        current->expr = initializer->objexpr;
                    } else {
#if VERSION >= VERSION_GC_1_3
                        expr = CClass_DefaultConstructorCall(virtualBase->base, tclass,
                                                             CABI_MakeThisExpr(NULL, virtualBase->offset), 0, 1, 1,
                                                             &errorflag);
                        if (expr) {
                            current = CFunc_InsertAfterStatement(ST_EXPRESSION, current);
                            current->expr = expr;
                        } else if (errorflag) {
                            CError_ReportError(ERR_CANNOT_CONSTRUCT_BASE_CLASS, tclass, 0, virtualBase->base, 0);
                        }
#else
                        if (CClass_Constructor(virtualBase->base)) {
                            if ((function = CClass_DefaultConstructor(virtualBase->base))) {
                                args = NULL;
                                if (virtualBase->base->flags & CLASS_HAS_VBASES)
                                    args = intconstnode(TYPE(&stsignedshort), 0);
                                current = CFunc_InsertAfterStatement(ST_EXPRESSION, current);
                                current->expr = funccallexpr(function, CABI_MakeThisExpr(NULL, virtualBase->offset),
                                                             args, NULL, NULL);
                            } else {
                                CError_ReportError(ERR_CANNOT_CONSTRUCT_BASE_CLASS, virtualBase->base->classname->name);
                            }
                        }
#endif
                    }
                } else {
                    current = callback(current, tclass, virtualBase->base, virtualBase->offset, 1);
                }
                CABI_RegisterVBaseDtor(current, virtualBase);
            }

            current = CFunc_InsertAfterStatement(ST_LABEL, current);
            current->label = label;
            label->stmt = current;
        }

        for (base = tclass->bases; base; base = base->next) {
            if (!base->is_virtual) {
                if (!callback) {
                    for (initializer = ctor_chain; initializer; initializer = initializer->next) {
                        if (initializer->what == INIT_BASE && initializer->u.base == base)
                            break;
                    }
                    if (initializer) {
                        current = CFunc_InsertAfterStatement(ST_EXPRESSION, current);
                        current->expr = initializer->objexpr;
                    } else {
#if VERSION >= VERSION_GC_1_3
                        expr = CClass_DefaultConstructorCall(base->base, tclass, CABI_MakeThisExpr(NULL, base->offset),
                                                             0, 1, 0, &errorflag);
                        if (expr) {
                            current = CFunc_InsertAfterStatement(ST_EXPRESSION, current);
                            current->expr = expr;
                        } else if (errorflag) {
                            CError_ReportError(ERR_CANNOT_CONSTRUCT_BASE_CLASS, tclass, 0, base->base, 0);
                        }
#else
                        if (CClass_Constructor(base->base)) {
                            if ((function = CClass_DefaultConstructor(base->base))) {
                                args = NULL;
                                if (base->base->flags & CLASS_HAS_VBASES)
                                    args = intconstnode(TYPE(&stsignedshort), 0);
                                current = CFunc_InsertAfterStatement(ST_EXPRESSION, current);
                                current->expr =
                                    funccallexpr(function, CABI_MakeThisExpr(NULL, base->offset), args, NULL, NULL);
                            } else {
                                CError_ReportError(ERR_CANNOT_CONSTRUCT_BASE_CLASS, base->base->classname->name);
                            }
                        }
#endif
                    }
                } else {
                    current = callback(current, tclass, base->base, base->offset, 1);
                }
                if ((function = CClass_Destructor(base->base)))
                    CExcept_RegisterMember(current, CABI_ThisArg(), base->offset, function, NULL, 0);
            }
        }

        if ((vtable = tclass->vtable) && vtable->object && vtable->owner == tclass) {
            RESET_BASE_PATH(tclass);
            trans_vtboffsets = NULL;
            current = assign_vtable_pointers(current, tclass->vtable->object, tclass, tclass, 0, 0);
        }
    }

    if (!tclass->sominfo && (tclass->flags & CLASS_SOM_INIT))
        current = assign_vbase_ctor_offsets(current, tclass);

    if (!callback) {
        for (member = tclass->ivars; member; member = member->next) {
            for (initializer = ctor_chain; initializer; initializer = initializer->next) {
                if (initializer->what == INIT_MEMBER && initializer->u.membervar == member) {
#if VERSION >= VERSION_GC_1_3
                    if (member->type->type == TYPEARRAY)
                        initializer = NULL;
#endif
                    break;
                }
            }
            if (initializer) {
                current = CFunc_InsertAfterStatement(ST_EXPRESSION, current);
                current->expr = initializer->objexpr;
                switch ((SInt8)(type = member->type)->type) {
                    case TYPEARRAY:
                        do {
                            type = TYPE_POINTER(type)->target;
                        } while (type->type == TYPEARRAY);
                        if (type->type == TYPECLASS && (function = CClass_Destructor(TYPE_CLASS(type)))) {
                            CError_ASSERT(ASSERT_LINE(1529, 1560), type->size);
                            CExcept_RegisterMemberArray(current, CABI_ThisArg(), member->offset, function,
                                                        member->type->size / type->size, type->size);
                        }
                        break;
                    case TYPECLASS:
                        if ((function = CClass_Destructor(TYPE_CLASS(type))))
                            CExcept_RegisterMember(current, CABI_ThisArg(), member->offset, function, NULL, 1);
                        break;
                }
            } else {
                switch ((SInt8)(type = member->type)->type) {
                    case TYPEARRAY:
                        do {
                            type = TYPE_POINTER(type)->target;
                        } while (type->type == TYPEARRAY);
                        if (type->type == TYPECLASS && CClass_Constructor(TYPE_CLASS(type))) {
#if VERSION >= VERSION_GC_1_3
                            if ((function = CClass_DefaultConstructor(TYPE_CLASS(type))) ||
                                (function = CClass_DummyDefaultConstructor(TYPE_CLASS(type)))) {
                                destructor = CClass_Destructor(TYPE_CLASS(type));
                                if (destructor)
                                    destructor = CABI_GetDestructorObject(destructor, 1);
                                current = CInit_ConstructClassArray(current, TYPE_CLASS(type), function, destructor,
                                                                    CABI_MakeThisExpr(tclass, member->offset),
                                                                    member->type->size / type->size);
                                if (destructor)
                                    CExcept_RegisterMemberArray(current, CABI_ThisArg(), member->offset, destructor,
                                                                member->type->size / type->size, type->size);
                            } else {
                                CError_ReportError(ERR_CANNOT_CONSTRUCT_DIRECT_MEMBER, tclass, 0, member->name->name);
                            }
#else
                            if ((function = CClass_DefaultConstructor(TYPE_CLASS(type)))) {
                                CError_ASSERT(1558, type->size);
                                constructorRef = create_objectrefnode(function);
                                if ((function = CClass_Destructor(TYPE_CLASS(type))))
                                    destructorRef = create_objectrefnode(function);
                                else
                                    destructorRef = nullnode();
                                current = CFunc_InsertAfterStatement(ST_EXPRESSION, current);
                                current->expr = CExpr_FuncCallSix(
                                    class_array_initializer, CABI_MakeThisExpr(tclass, member->offset), constructorRef,
                                    destructorRef, intconstnode(TYPE(&stsignedlong), type->size),
                                    intconstnode(TYPE(&stsignedlong), member->type->size / type->size), NULL);
                                if (function)
                                    CExcept_RegisterMemberArray(current, CABI_ThisArg(), member->offset, function,
                                                                member->type->size / type->size, type->size);
                            } else {
                                CError_ReportError(ERR_CANNOT_CONSTRUCT_DIRECT_MEMBER, member->name->name);
                            }
#endif
                        }
                        break;
                    case TYPECLASS:
#if VERSION >= VERSION_GC_1_3
                        expr = CClass_DefaultConstructorCall(
                            TYPE_CLASS(type), NULL, CABI_MakeThisExpr(tclass, member->offset), 1, 1, 0, &errorflag);
                        if (expr) {
                            current = CFunc_InsertAfterStatement(ST_EXPRESSION, current);
                            current->expr = expr;
                        } else if (errorflag) {
                            CError_ReportError(ERR_CANNOT_CONSTRUCT_DIRECT_MEMBER, tclass, 0, member->name->name);
                        }
                        if ((function = CClass_Destructor(TYPE_CLASS(type)))) {
                            if (!expr) {
                                current = CFunc_InsertAfterStatement(ST_EXPRESSION, current);
                                current->expr = nullnode();
                            }
                            CExcept_RegisterMember(current, CABI_ThisArg(), member->offset, function, NULL, 1);
                        }
#else
                        if (CClass_Constructor(TYPE_CLASS(type))) {
                            if ((function = CClass_DefaultConstructor(TYPE_CLASS(type)))) {
                                args = NULL;
                                if (TYPE_CLASS(type)->flags & CLASS_HAS_VBASES)
                                    args = intconstnode(TYPE(&stsignedshort), 1);
                                current = CFunc_InsertAfterStatement(ST_EXPRESSION, current);
                                current->expr =
                                    funccallexpr(function, CABI_MakeThisExpr(tclass, member->offset), args, NULL, NULL);
                            } else {
                                CError_ReportError(ERR_CANNOT_CONSTRUCT_DIRECT_MEMBER, member->name->name);
                            }
                            if ((function = CClass_Destructor(TYPE_CLASS(type))))
                                CExcept_RegisterMember(current, CABI_ThisArg(), member->offset, function, NULL, 1);
                        }
#endif
                        break;
                }
            }
        }
    } else {
        current = callback(current, tclass, NULL, 0, 1);
    }

    if (!tclass->sominfo) {
        for (current = stmt->next; current; current = current->next) {
            if (current->type == ST_RETURN) {
                CError_ASSERT(ASSERT_LINE(1619, 1661), !current->expr);
                current->expr = CABI_MakeThisExpr(NULL, 0);
            }
        }
    }
}

void CABI_GenerateClassFunction(TypeClass *cl, Object *func)
{
    CScopeSave save;
    Statement fg;
    Statement stmt;
    UInt8 savesym;

    if (anyerrors != 0 || func->access == ACCESSNONE)
        return;

    CABI_ApplyClassFlags(func, cl->eflags);

    CScope_SetFunctionScope(func, &save);
    CFunc_FuncGenSetup(&fg, func);

    savesym = copts.filesyminfo;
    copts.filesyminfo = 0;
    CFunc_SetupNewFuncArgs(func, TYPE_FUNC(func->type)->args);
    ctor_chain = NULL;

    if (cl->flags & CLASS_HAS_VBASES) {
        arguments->next->object->name = CParser_GetUniqueName();
    }

    fg.next = &stmt;
    memclrw(&stmt, sizeof(stmt));
    stmt.type = ST_RETURN;
    CABI_InsertConstructorInitialization(func, &fg, cl, NULL, 0);
    CFunc_CodeCleanup(&fg);
    CFunc_Gen(&fg, func, 0);
    CScope_RestoreScope(&save);
    copts.filesyminfo = savesym;
}

static inline ENode *CABI_AssignObject(TypeClass *tclass, ENode *expr1, ENode *expr2)
{
    Object *assignfunc;
#if VERSION >= VERSION_GC_1_3
    FuncArg *arg;
#endif

    assignfunc = CClass_AssignmentOperator(tclass);
    if (!assignfunc) {
        expr1 = makemonadicnode(expr1, EINDIRECT);
        expr1->rtype = TYPE(tclass);
        return makediadicnode(expr1, expr2, EASS);
    }

#if VERSION >= VERSION_GC_1_3
    CError_ASSERT(1731,
                  IS_TYPE_FUNC(assignfunc->type) && (arg = TYPE_FUNC(assignfunc->type)->args) && (arg = arg->next));

    expr2 = argumentpromotion(expr2, arg->type, arg->qual, 1);
    return funccallexpr(assignfunc, expr1, expr2, NULL, NULL);
#else
    return funccallexpr(assignfunc, expr1, getnodeaddress(expr2, 0), NULL, NULL);
#endif
}

OffsetEntry *fn_0050bf30(OffsetEntry *list, Type *type, SInt32 offset, Boolean flag)
{
    OffsetEntry *e;
    SInt32 end;

    if (type->type == TYPEBITFIELD)
        type = TYPE_BITFIELD(type)->bitfieldtype;
    end = offset + type->size;

    if (flag) {
        for (e = list; e; e = e->next) {
            if (e->flag) {
                if (e->start <= offset && e->end >= end)
                    return list;
                if (e->start >= offset && e->end <= end) {
                    e->type = type;
                    e->start = offset;
                    e->end = end;
                    for (e = e->next; e; e = e->next) {
                        if (e->start >= offset && e->end <= end)
                            e->end = e->start;
                    }
                    return list;
                }
            }
        }
    }

    if (list) {
        for (e = list; e->next; e = e->next)
            ;
        e->next = lalloc(sizeof(OffsetEntry));
        e = e->next;
    } else {
        list = e = lalloc(sizeof(OffsetEntry));
    }
    e->next = NULL;
    e->type = type;
    e->start = offset;
    e->end = end;
    e->flag = flag;
    return list;
}

#if VERSION >= VERSION_GC_1_3
ENode *CABI_ClassInitLoopCallBack(ENode *var1, ENode *var2)
{
    ENodeList *list;

    var2 = makemonadicnode(var2, EINDIRECT);
    var2->rtype = TYPE(cabi_loop_class);

    if (cabi_loop_construct) {
        list = lalloc(sizeof(ENodeList));
        memclrw(list, sizeof(ENodeList));
        list->node = var2;
        return CExpr_ConstructObject(TYPE(cabi_loop_class), var1, list, 1, 1, 0, 1, 1);
    } else {
        return CABI_AssignObject(cabi_loop_class, var1, var2);
    }
}

#endif
Statement *make_baseclass_and_ivars_copy_statements(Statement *stmt, TypeClass *tclass, TypeClass *baseclass,
                                                    SInt32 offset, Boolean flag)
{
    ENode *expr;
    ENode *src;
    ENode *this_expr;
    ENodeList *args;
    Object *func;
    Object *dtor;
    ObjMemberVar *ivar;
    OffsetEntry *regions;
    Type *type;
    SInt32 i;
    SInt32 count;
    SInt32 off;
#if VERSION >= VERSION_GC_1_3
    ENode *startExpr;
    ENode *endExpr;
    Boolean isFlagNotSet;
#endif

    if (baseclass) {
        if (baseclass->flags & CLASS_EMPTY) {
            if ((flag && !CClass_CopyConstructor(baseclass)) || (!flag && !CClass_AssignmentOperator(baseclass)))
                return stmt;
        }

        src = CABI_SourceArg(tclass, flag);
        src->rtype = TYPE(baseclass);
        src->data.monadic = CClass_DirectBasePointerCast(src->data.monadic, tclass, baseclass);

        stmt = CFunc_InsertAfterStatement(ST_EXPRESSION, stmt);
        if (flag) {
            args = lalloc(sizeof(ENodeList));
            args->next = NULL;
            args->node = src;
            stmt->expr = CExpr_ConstructObject(TYPE(baseclass), CABI_MakeThisExpr(NULL, offset), args, 1, 0, 0, 0, 1);
        } else {
            stmt->expr = CABI_AssignObject(
                baseclass, CClass_DirectBasePointerCast(CABI_MakeThisExpr(NULL, 0), tclass, baseclass), src);
        }
    } else {
#if VERSION >= VERSION_GC_1_3
        isFlagNotSet = !flag;
#endif
        for (ivar = tclass->ivars, regions = NULL; ivar; ivar = ivar->next) {
            if (ivar->name == vtable_name)
                continue;

#if VERSION >= VERSION_GC_1_3
            if (isFlagNotSet) {
                if (CParser_IsConst(ivar->type, ivar->qual) ||
                    (ivar->type->type == TYPEPOINTER && (TYPE_POINTER(ivar->type)->qual & Q_REFERENCE)) != 0) {
                    CError_ReportError(ERR_IMPLICIT_COPY_ASSIGNMENT_CONST_OR_REFERENCE_MEMBER, tclass, 0);
                    isFlagNotSet = 0;
                }
            }
#endif

            switch ((SInt8)(type = ivar->type)->type) {
                case TYPEARRAY:
                    while (type->type == TYPEARRAY)
                        type = TYPE_POINTER(type)->target;
                    if (type->type != TYPECLASS) {
                        regions = fn_0050bf30(regions, ivar->type, ivar->offset, 1);
                        break;
                    }
                case TYPECLASS:
                    if (flag) {
                        if (CClass_CopyConstructor(TYPE_CLASS(type)) || CClass_CopyConstructor(TYPE_CLASS(type))) {
                            regions = fn_0050bf30(regions, ivar->type, ivar->offset, 0);
                            break;
                        }
                    } else {
                        if (ASSIGNMENT_NEEDS_CALL(TYPE_CLASS(type))) {
                            regions = fn_0050bf30(regions, ivar->type, ivar->offset, 0);
                            break;
                        }
                    }
                default:
                    regions = fn_0050bf30(regions, ivar->type, ivar->offset, 1);
                    break;
            }
        }

        for (; regions; regions = regions->next) {
            if (regions->start >= regions->end)
                continue;

            type = regions->type;
            src = CABI_SourceArg(tclass, flag);
            src->rtype = type;
            if (!canadd(src->data.monadic, regions->start)) {
                src->data.monadic =
                    makediadicnode(src->data.monadic, intconstnode(TYPE(&stunsignedlong), regions->start), EADD);
                optimizecomm(src->data.monadic);
            }

            if (!regions->flag) {
                if (type->type == TYPEARRAY) {
                    while (type->type == TYPEARRAY)
                        type = TYPE_POINTER(type)->target;
                    CError_ASSERT(ASSERT_LINE(1875, 1969), type->type == TYPECLASS);
                    if (!type->size)
                        continue;

                    count = regions->type->size / type->size;
#if VERSION >= VERSION_GC_1_3
                    if (count > 4) {
                        startExpr = CABI_MakeThisExpr(tclass, regions->start);
                        endExpr = CABI_MakeThisExpr(tclass, regions->start + regions->type->size);
                        expr = CABI_SourceArg(tclass, flag)->data.monadic;
                        if (!canadd(expr, regions->start)) {
                            expr = makediadicnode(expr, intconstnode(TYPE(&stunsignedlong), regions->start), EADD);
                            optimizecomm(expr);
                        }

                        cabi_loop_class = TYPE_CLASS(type);
                        cabi_loop_construct = flag;
                        stmt = CFunc_GenerateLoop(stmt, CDecl_NewPointerType(type), startExpr, endExpr,
                                                  intconstnode(TYPE(&stunsignedlong), type->size), expr,
                                                  CABI_ClassInitLoopCallBack);
                    } else
#endif
                    {
                        for (i = 0, off = regions->start; i < count; i++, off += type->size) {
                            src = CABI_SourceArg(tclass, flag);
                            src->rtype = type;
                            if (!canadd(src->data.monadic, off)) {
                                src->data.monadic =
                                    makediadicnode(src->data.monadic, intconstnode(TYPE(&stunsignedlong), off), EADD);
                                optimizecomm(src->data.monadic);
                            }

                            stmt = CFunc_InsertAfterStatement(ST_EXPRESSION, stmt);
                            if (flag) {
                                args = lalloc(sizeof(ENodeList));
                                memclrw(args, sizeof(ENodeList));
                                args->node = src;
                                stmt->expr =
                                    CExpr_ConstructObject(type, CABI_MakeThisExpr(tclass, off), args, 1, 1, 0, 1, 1);
                            } else {
                                stmt->expr = CABI_AssignObject(TYPE_CLASS(type), CABI_MakeThisExpr(tclass, off), src);
                            }
                        }
                    }

                    if (flag && (dtor = CClass_Destructor(TYPE_CLASS(type))))
                        CExcept_RegisterMemberArray(stmt, CABI_ThisArg(), regions->start, dtor, count, type->size);
                    continue;
                }

                CError_ASSERT(ASSERT_LINE(1909, 2030), type->type == TYPECLASS);
                stmt = CFunc_InsertAfterStatement(ST_EXPRESSION, stmt);
                if (flag) {
                    args = lalloc(sizeof(ENodeList));
                    memclrw(args, sizeof(ENodeList));
                    args->node = src;
                    stmt->expr =
                        CExpr_ConstructObject(type, CABI_MakeThisExpr(tclass, regions->start), args, 1, 1, 0, 1, 1);
                    if ((dtor = CClass_Destructor(TYPE_CLASS(type))))
                        CExcept_RegisterMember(stmt, CABI_ThisArg(), regions->start, dtor, NULL, 1);
                    continue;
                }

                this_expr = CABI_MakeThisExpr(tclass, regions->start);
                if (!(func = CClass_AssignmentOperator(TYPE_CLASS(type)))) {
                    this_expr = makemonadicnode(this_expr, EINDIRECT);
                    this_expr->rtype = type;
                    expr = makediadicnode(this_expr, src, EASS);
                } else {
                    expr = funccallexpr(func, this_expr, getnodeaddress(src, 0), NULL, NULL);
                }
            } else {
                if (type->type == TYPEARRAY) {
                    if (type->size > 1 && ((regions->start & 1) || (type->size & 1))) {
                        stmt = CFunc_InsertAfterStatement(ST_EXPRESSION, stmt);
                        stmt->expr =
                            funccallexpr(data_005870d8, CABI_MakeThisExpr(tclass, regions->start),
                                         getnodeaddress(src, 0), intconstnode(TYPE(&stunsignedlong), type->size), NULL);
                        continue;
                    }
                    type = CDecl_NewStructType(type->size, COPY_REGION_ALIGN(type));
                    src->rtype = type;
                }
                this_expr = makemonadicnode(CABI_MakeThisExpr(tclass, regions->start), EINDIRECT);
                this_expr->rtype = type;
                stmt = CFunc_InsertAfterStatement(ST_EXPRESSION, stmt);
                expr = makediadicnode(this_expr, src, EASS);
            }
            stmt->expr = expr;
        }
    }

    return stmt;
}

void CABI_GenClassFunction(TypeClass *tclass, Object *function)
{
    CScopeSave scopeSave;
    Statement body;
    Statement returnStatement;
    UInt8 savedFileSymInfo;

    if (anyerrors || function->access == ACCESSNONE)
        return;

    CABI_ApplyClassFlags(function, tclass->eflags);

    CScope_SetFunctionScope(function, &scopeSave);
    CFunc_FuncGenSetup(&body, function);

    savedFileSymInfo = copts.filesyminfo;
    copts.filesyminfo = 0;
    CFunc_SetupNewFuncArgs(function, TYPE_FUNC(function->type)->args);
    ctor_chain = NULL;

    if (tclass->flags & CLASS_HAS_VBASES) {
        HashNameNode *name = CParser_GetUniqueName();
        arguments->next->object->name = name;
    }

    body.next = &returnStatement;
    memclrw(&returnStatement, sizeof(Statement));
    returnStatement.type = ST_RETURN;

    CABI_InsertConstructorInitialization(function, &body, tclass, make_baseclass_and_ivars_copy_statements, 0);
    CFunc_CodeCleanup(&body);
    CFunc_Gen(&body, function, 0);
    CScope_RestoreScope(&scopeSave);
    copts.filesyminfo = savedFileSymInfo;
}

void CABI_MakeDefaultConstructor(TypeClass *tclass, Object *func)
{
    Boolean saveDebugInfo;
    Statement *stmt;
    ClassList *base;
    VClassList *vbase;
    ENode *expr1;
    ENode *expr2;
    CScopeSave savedScope;
    Statement firstStmt;

    if (anyerrors || func->access == ACCESSNONE)
        return;

    CABI_ApplyClassFlags(func, tclass->eflags);

    CScope_SetFunctionScope(func, &savedScope);

    CFunc_FuncGenSetup(&firstStmt, func);

    saveDebugInfo = copts.filesyminfo;
    copts.filesyminfo = 0;

    CFunc_SetupNewFuncArgs(func, TYPE_FUNC(func->type)->args);

    stmt = curstmt;

    if (ASSIGNS_BY_BLOCK_COPY(tclass)) {
        expr1 = makemonadicnode(CABI_MakeThisExpr(tclass, 0), EINDIRECT);
        expr1->rtype = TYPE(tclass);

        expr2 = CABI_SourceArg(tclass, 0);
        expr2->rtype = TYPE(tclass);

        stmt = CFunc_InsertAfterStatement(ST_EXPRESSION, stmt);
        stmt->expr = makediadicnode(expr1, expr2, EASS);
    } else {
        for (vbase = tclass->vbases; vbase; vbase = vbase->next)
            stmt = make_baseclass_and_ivars_copy_statements(stmt, tclass, vbase->base, vbase->offset, 0);

        for (base = tclass->bases; base; base = base->next) {
            if (!base->is_virtual)
                stmt = make_baseclass_and_ivars_copy_statements(stmt, tclass, base->base, base->offset, 0);
        }

        stmt = make_baseclass_and_ivars_copy_statements(stmt, tclass, NULL, 0, 0);
    }

    stmt = CFunc_InsertAfterStatement(ST_RETURN, stmt);
    stmt->expr = CABI_MakeThisExpr(NULL, 0);

    CFunc_CodeCleanup(&firstStmt);
    CFunc_Gen(&firstStmt, func, 0);

    CScope_RestoreScope(&savedScope);
    copts.filesyminfo = saveDebugInfo;
}

Statement *destroy_members(Statement *stmt, ObjMemberVar *ivars, TypeClass *tclass)
{
    Type *type;
    Object *dtor;
    ENode *expr;

    for (; ivars; ivars = ivars->next) {
        type = ivars->type;

        if (IS_TYPE_ARRAY(type)) {
            while (IS_TYPE_ARRAY(type))
                type = TPTR_TARGET(type);

            if (IS_TYPE_CLASS(type) && (dtor = CClass_Destructor(TYPE_CLASS(type)))) {
                dtor = CABI_GetDestructorObject(dtor, 1);
                stmt = destroy_members(stmt, ivars->next, tclass);
                expr = create_objectrefnode(dtor);
                expr->flags |= ENODE_FLAG_80;

                stmt = CFunc_InsertAfterStatement(ST_EXPRESSION, stmt);
                stmt->expr = funccallexpr(data_0058717c, CABI_MakeThisExpr(tclass, ivars->offset), expr,
                                          intconstnode(TYPE(&stsignedlong), type->size),
                                          intconstnode(TYPE(&stsignedlong), ivars->type->size / type->size));
                return stmt;
            }
        } else {
            if (IS_TYPE_CLASS(type) && (dtor = CClass_Destructor(TYPE_CLASS(type)))) {
                stmt = destroy_members(stmt, ivars->next, tclass);

                stmt = CFunc_InsertAfterStatement(ST_EXPRESSION, stmt);
                stmt->expr = CABI_DestroyObject(dtor, CABI_MakeThisExpr(tclass, ivars->offset), 1, 1, 0);
                return stmt;
            }
        }
    }

    return stmt;
}

Statement *destroy_nonvirtual_bases(Statement *stmt, ClassList *bases)
{
    ClassList *base;
    Object *dtor;
    SInt32 count;
    SInt32 i;

    base = bases;
    count = 0;
    while (base) {
        base = base->next;
        count++;
    }

    while (count > 0) {
        base = bases;
        i = 1;
        while (i < count) {
            i++;
            base = base->next;
        }

        if (!base->is_virtual && (dtor = CClass_Destructor(base->base))) {
            stmt = CFunc_InsertAfterStatement(ST_EXPRESSION, stmt);
            stmt->expr = CABI_DestroyObject(dtor, CABI_MakeThisExpr(NULL, base->offset), 0, 1, 0);
        }

        count--;
    }

    return stmt;
}

Statement *build_base_destruction_statements(Statement *stmt, VClassList *vbases)
{
    Object *dtor;

    for (; vbases; vbases = vbases->next) {
        if ((dtor = CClass_Destructor(vbases->base))) {
            stmt = build_base_destruction_statements(stmt, vbases->next);
            stmt = CFunc_InsertAfterStatement(ST_EXPRESSION, stmt);
            stmt->expr = CABI_DestroyObject(dtor, CABI_MakeThisExpr(NULL, vbases->offset), 0, 1, 0);
            break;
        }
    }

    return stmt;
}

void CABI_TransDestructor(Object *destructor, Object *completeDestructor, Statement *stmt, TypeClass *tclass, int mode)
{
    Statement *current;
    CLabel *exitLabel;
    ENode *node;
    Object *deleteFunction;
    Statement *next;
    Statement *conditional;
    CLabel *label;
    Boolean destroyBases;
    Boolean handleDelete;
    Boolean destroyVirtualBases;
    Boolean destroyMembers;
    Boolean withSize;

    if (tclass->sominfo != NULL) {
        handleDelete = destroyBases = destroyVirtualBases = 0;
        destroyMembers = 1;
    } else {
        handleDelete = destroyBases = destroyMembers = destroyVirtualBases = 1;
    }

    label = newlabel();

    current = stmt;
    if (current != NULL) {
        do {
            if (current->type == ST_RETURN) {
                CError_ASSERT(ASSERT_LINE(2297, 2334), current->expr == 0);
                current->type = ST_GOTO;
                current->label = label;
            }
            if ((next = current->next) != NULL && next->type == ST_RETURN && next->next == NULL) {
                CError_ASSERT(ASSERT_LINE(2302, 2339), next->expr == 0);
                current->next = NULL;
                break;
            }
            current = next;
        } while (next != NULL);
    }

    current = stmt;
    if (handleDelete) {
        exitLabel = newlabel();
        current = CFunc_InsertAfterStatement(ST_IFNGOTO, stmt);
        node = create_objectnode(CABI_ThisArg());
        node->rtype = TYPE(&void_ptr);
        current->expr = node;
        current->label = exitLabel;
    }

    if (destroyBases && tclass->vtable != NULL && tclass->vtable->object != NULL && tclass->vtable->owner == tclass) {
        RESET_BASE_PATH(tclass);
        trans_vtboffsets = NULL;
        current = assign_vtable_pointers(current, tclass->vtable->object, tclass, tclass, 0, 0);
    }

    if (tclass->sominfo == NULL && (tclass->flags & CLASS_SOM_INIT) != 0) {
        assign_vbase_ctor_offsets(current, tclass);
    }

    next = stmt;
    while (next->next != NULL)
        next = next->next;
    current = CFunc_InsertAfterStatement(ST_LABEL, next);
    current->label = label;
    current->dobjstack = NULL;
    label->stmt = current;

    if (destroyMembers && (tclass->flags & CLASS_HANDLEOBJECT) == 0) {
        current = destroy_members(current, tclass->ivars, tclass);
    }

    if (destroyBases && tclass->bases != NULL) {
        current = destroy_nonvirtual_bases(current, tclass->bases);
    }

    if (destroyVirtualBases && (tclass->flags & CLASS_HAS_VBASES) != 0) {
        label = newlabel();
        current = CFunc_InsertAfterStatement(ST_IFNGOTO, current);
        CError_ASSERT(ASSERT_LINE(967, 976),
                      arguments != 0 && arguments->next != 0 && arguments->next->object->type->type == TYPEINT);
        node = create_objectnode(arguments->next->object);
        current->expr = node;
        current->label = label;
        current = build_base_destruction_statements(current, tclass->vbases);
        current = CFunc_InsertAfterStatement(ST_LABEL, current);
        current->label = label;
        label->stmt = current;
    }

    if (handleDelete) {
        conditional = CFunc_InsertAfterStatement(ST_IFGOTO, current);
        CError_ASSERT(ASSERT_LINE(967, 976),
                      arguments != 0 && arguments->next != 0 && arguments->next->object->type->type == TYPEINT);
        node = create_objectnode(arguments->next->object);
        node = CExpr_New_ELESSEQU_Node(node, intconstnode(TYPE(&stsignedshort), 0));
        conditional->expr = node;
        conditional->label = exitLabel;
        current = CFunc_InsertAfterStatement(ST_EXPRESSION, conditional);
        deleteFunction = FIND_DEALLOCATION_OBJECT(TYPE(tclass), 0, 0, &withSize);
        if (DEALLOCATION_TAKES_SIZE(deleteFunction, withSize)) {
            node = create_objectnode(CABI_ThisArg());
            node->rtype = TYPE(&void_ptr);
            current->expr =
                funccallexpr(deleteFunction, node, intconstnode(TYPE(&stunsignedlong), tclass->size), NULL, NULL);
        } else {
            node = create_objectnode(CABI_ThisArg());
            node->rtype = TYPE(&void_ptr);
            current->expr = funccallexpr(deleteFunction, node, NULL, NULL, NULL);
        }
        current = CFunc_InsertAfterStatement(ST_LABEL, current);
        current->label = exitLabel;
        exitLabel->stmt = current;
    }

    current = CFunc_InsertAfterStatement(ST_RETURN, current);
    if (tclass->sominfo != NULL) {
        current->expr = NULL;
    } else {
        node = create_objectnode(CABI_ThisArg());
        node->rtype = TYPE(&void_ptr);
        current->expr = node;
    }
}

void CABI_MakeDefaultDestructor(TypeClass *tclass, Object *func)
{
    Boolean savedebuginfo;
    CScopeSave savedscope;
    Statement firststmt;
    Statement returnstmt;

    if (anyerrors || func->access == ACCESSNONE)
        return;

    CABI_ApplyClassFlags(func, tclass->eflags);
    CScope_SetFunctionScope(func, &savedscope);
    CFunc_FuncGenSetup(&firststmt, func);
    savedebuginfo = copts.filesyminfo;
    copts.filesyminfo = 0;
    CFunc_SetupNewFuncArgs(func, TYPE_FUNC(func->type)->args);

    firststmt.next = &returnstmt;
    memclrw(&returnstmt, sizeof(Statement));
    returnstmt.type = ST_RETURN;

    CFunc_CodeCleanup(&firststmt);
    CABI_TransDestructor(func, func, &firststmt, tclass, 0);
    CFunc_Gen(&firststmt, func, 0);
    CScope_RestoreScope(&savedscope);
    copts.filesyminfo = savedebuginfo;
}

Object *CABI_GetDestructorObject(Object *obj, UInt8 mode)
{
    return obj;
}

ENode *CABI_DestroyObject(Object *dtor, ENode *objexpr, UInt8 mode, Boolean flag1, Boolean flag2)
{
    ENode *expr;
    ENodeList *list;
    short val;

    switch (mode) {
        case 2:
        case 3:
            if (flag2)
                val = 1;
            else
                val = -1;
            break;
        case 1:
            val = -1;
            break;
        case 0:
            val = 0;
            break;
        default:
            CError_FATAL(ASSERT_LINE(2751, 2791));
    }

    expr = lalloc(sizeof(ENode));
    expr->type = EFUNCCALL;
    expr->cost = 200;
    expr->flags = 0;
    expr->rtype = &stvoid;
    expr->data.funccall.funcref = create_objectrefnode(dtor);
    if (flag1)
        expr->data.funccall.funcref->flags |= ENODE_FLAG_80;
    expr->data.funccall.functype = TYPE_FUNC(dtor->type);
    dtor->flags |= OBJECT_USED;

    list = lalloc(sizeof(ENodeList));
    list->node = objexpr;
    expr->data.funccall.args = list;
    list->next = lalloc(sizeof(ENodeList));
    list = list->next;
    list->next = NULL;
    list->node = intconstnode(TYPE(&stsignedshort), val);
    return expr;
}

MessageArgument *CABI_SplitNameIntoMessageArguments(HashNameNode *hname, char *flag)
{
    char *separator;
    MessageArgument *argument;
    char *segment;
    MessageArgument *tail;
    MessageArgument *head;
    segment = hname->name;
    head = NULL;
    for (;;) {
        separator = segment;
        while (*separator != '_') {
            if (*separator == 0) {
                if (head == NULL) {
                    argument = lalloc(sizeof(MessageArgument));
                    memclrw(argument, sizeof(MessageArgument));
                    argument->name = hname;
                    *flag = 1;
                    return argument;
                }
                tail->next = lalloc(sizeof(MessageArgument));
                tail = tail->next;
                tail->next = NULL;
                tail->name = GetHashNameNodeExport(segment);
                tail->expression = NULL;
                *flag = 0;
                return head;
            }
            separator++;
        }
        if (head != NULL) {
            tail->next = lalloc(sizeof(MessageArgument));
            tail = tail->next;
        } else {
            tail = lalloc(sizeof(MessageArgument));
            head = tail;
        }
        *separator = 0;
        tail->next = NULL;
        tail->name = GetHashNameNodeExport(segment);
        tail->expression = NULL;
        *separator = '_';
        if (separator[1] == 0) {
            *flag = 0;
            return head;
        }
        separator++;
        segment = separator;
    }
}
