#define CERROR_FILE "CPrec.c"
#include "compiler/common.h"
#include "compiler/CPrec.h"
#include "compiler/enode.h"
#include "compiler/objects.h"
#include "compiler/scopes.h"
#include "compiler/types.h"
#include "compiler/CABI.h"
#include "compiler/CClass.h"
#include "compiler/CDecl.h"
#include "compiler/CError.h"
#include "compiler/CException.h"
#include "compiler/CExpr.h"
#include "compiler/CExpr2.h"
#include "compiler/CFunc.h"
#include "compiler/CInit.h"
#include "compiler/CObjC.h"
#include "compiler/CObjCModern.h"
#include "compiler/CodeGen.h"
#include "compiler/CompilerTools.h"
#include "driver/COSToolsCLT.h"
#include "driver/CWPluginsPrivate.h"
#include "driver/cc-eabi-ppc.h"
#include "version.h"
#include <string.h>
#include <stdio.h>

#if VERSION >= VERSION_GC_2_7
#define ASSERT_LINE(old, gc13, gc27) (gc27)
#define PRECOMPILED_HEADER_VERSION 0x1419
#elif VERSION >= VERSION_GC_1_3
#define ASSERT_LINE(old, gc13, gc27) (gc13)
#define PRECOMPILED_HEADER_VERSION 0x417
#else
#define ASSERT_LINE(old, gc13, gc27) (old)
#define PRECOMPILED_HEADER_VERSION 0x412
#endif

struct TemplateFunction *templateFunctions;
struct PendingFunction *pending_functions;
char *data_00587e84;
SInt32 data_00587f6c;
int objc_string_constant_count;
struct Type *sel_type;

#pragma options align = mac68k
static SInt16 precompiled_file;
static GList precompiled_buffer;
static struct CPrecHeader *prec_header;
static struct CPrecWrittenEntry **written_entry_buckets;
static struct SerializedBucketEntry *serialized_bucket_entries;
static struct CPrecElem *serialized_buckets;
static CPrecWrittenEntry **data_00581c02;
static struct PendingBuffer *pending_buffers;
static struct SavedPrepTokenList *saved_prep_tokens;
static SInt32 *global_pointer_entries;
static SInt32 serialized_bucket_count;
static SInt32 prec_position;
static SInt32 flushed_size;
static UInt8 *data_00581c1e;
static UInt8 *precompiled_header_base;
static SInt16 data_00581c26;
static UInt8 data_00581c28;
static SInt32 data_00581c2a;
#pragma options align = reset

#define CPrec_Pad()                                                                                                    \
    do {                                                                                                               \
        if (data_00581c28 != 0) {                                                                                      \
            while ((prec_position & 3) != 0) {                                                                         \
                AppendGListByte(&precompiled_buffer, 0);                                                               \
                prec_position += 1;                                                                                    \
            }                                                                                                          \
        }                                                                                                              \
    } while (0)
static inline SInt16 align_output(SInt16 handle, SInt32 *position)
{
    char padding[8];
    SInt32 count;
    SInt16 result;
    if ((*position & 7) == 0)
        return 0;
    count = 8 - (*position & 7);
    memclrw(padding, 8);
    result = COS_FileWrite(handle, padding, count);
    *position += count;
    return result;
}

static inline SInt32 CPrec_AlignedPosition(void)
{
    CPrec_Pad();
    return prec_position;
}

static inline SInt32 CPrec_Hash(SInt32 value)
{
    CPrecBytes b;
    b.value = value;
    return (b.bytes[0] + value + b.bytes[1] + b.bytes[2] + b.bytes[3]) & 0x3fff;
}

static inline void CPrec_Register(SInt32 v, SInt32 w)
{
    CPrecWrittenEntry **bucket;
    CPrecWrittenEntry *node;
    bucket = &written_entry_buckets[CPrec_Hash(v)];
    node = lalloc(0xc);
    node->object = (void *)v;
    node->image_position = (void *)w;
    node->next = *bucket;
    *bucket = node;
}

static inline void CPrec_SetupBuiltIns(void)
{
    SInt32 i;
    serialized_buckets = lalloc(serialized_bucket_count * 0xc);
    memclrw(serialized_buckets, serialized_bucket_count * 0xc);
    for (i = 0; i < serialized_bucket_count; i++) {
        serialized_buckets[i].object = global_pointer_entries[i];
        serialized_buckets[i].image_position = ~i;
        CPrec_Register(serialized_buckets[i].object, serialized_buckets[i].image_position);
    }
}

static inline SInt32 CPrec_WriteTable(void *array)
{
    HashEntry *value;
    SInt32 wpos;
    SInt32 dst;
    UInt32 index;

    CPrec_Pad();
    wpos = dst = prec_position;
    if (data_00581c28 != 0)
        AppendGListData(&precompiled_buffer, array, 0x1000);
    prec_position += 0x1000;
    for (index = 0; index < 0x400; index++, dst += 4) {
        if ((value = ((HashEntry **)array)[index]) != NULL)
            add_serialized_bucket_entry(dst, (SInt32)write_hash_entry(value));
    }
    return wpos;
}

static inline SInt32 CPrec_WriteList(PendingFunction *node)
{
    SInt32 wpos;
    SInt32 current;
    SInt32 next;

    wpos = current = CPrec_AlignedPosition();
    for (;;) {
        if (data_00581c28 != 0)
            AppendGListData(&precompiled_buffer, node, 0xc);
        prec_position += 0xc;
        add_serialized_bucket_entry(current + 8, write_object(node->cls));
        add_serialized_bucket_entry(current + 4, write_enode((ENode *)node->func));
        if (node->next == NULL)
            break;
        add_serialized_bucket_entry(current, next = CPrec_AlignedPosition());
        current = next;
        node = node->next;
    }
    return wpos;
}

static inline void *CPrec_AppendAlign(void)
{
    if (data_00581c28) {
        while (prec_position & 3) {
            AppendGListByte(&precompiled_buffer, 0);
            prec_position++;
        }
    }
    return (void *)prec_position;
}

static inline void CPrec_AppendData(void *data, SInt32 len)
{
    if (data_00581c28)
        AppendGListData(&precompiled_buffer, data, len);
    prec_position += len;
}

static inline CPrecWrittenEntry *CPrec_FindAddrPatch(void *key)
{
    CPrecWrittenEntry *n;
    for (n = written_entry_buckets[CPrec_Hash((SInt32)key)]; n != NULL; n = n->next)
        if (n->object == key)
            return n;
    return NULL;
}

static inline void CPrec_NewAddrPatch(void *key, void *value)
{
    CPrecWrittenEntry **bucket;
    CPrecWrittenEntry *n;

    bucket = &written_entry_buckets[CPrec_Hash((SInt32)key)];
    n = lalloc(sizeof(CPrecWrittenEntry));
    n->object = key;
    n->image_position = value;
    n->next = *bucket;
    *bucket = n;
}

static inline void CPrec_NamePatch(void *dst, HashNameNode *name)
{
    name->id = 1;
    patch_object_reference((SInt32)dst, name);
}

static inline void set_name_id_and_forward(void *dst, HashNameNode *name)
{
    name->id = 1;
    (void)patch_object_reference((SInt32)(dst), (void *)(name));
}

static inline unsigned hash(void *p)
{
    CPrecBytes b;
    b.value = (SInt32)p;
    return ((UInt32)p + b.bytes[0] + b.bytes[1] + b.bytes[2] + b.bytes[3]) & 0x3fff;
}

static inline CPrecWrittenEntry *find(void *p)
{
    CPrecWrittenEntry *n;
    for (n = written_entry_buckets[hash(p)]; n; n = n->next)
        if (n->object == p)
            return n;
    return NULL;
}

static inline void addpatch(void *p, UInt32 off)
{
    CPrecWrittenEntry **bucket;
    CPrecWrittenEntry *n;
    bucket = &written_entry_buckets[hash(p)];
    n = lalloc(12);
    n->object = p;
    n->image_position = (void *)off;
    n->next = *bucket;
    *bucket = n;
}

static inline SInt16 flush(void)
{
    SInt16 err;
    if (data_00581c28) {
        CPrec_AlignedPosition();
        flushed_size += precompiled_buffer.size;
        COS_LockHandle(precompiled_buffer.data);
        err = encode_zero_runs(*precompiled_buffer.data, precompiled_buffer.size);
        COS_UnlockHandle(precompiled_buffer.data);
        precompiled_buffer.size = 0;
    } else
        err = 0;
    return err;
}

static inline SInt16 checkflush(void)
{
    SInt16 err;
    SInt32 size;
    if ((size = precompiled_buffer.size) > data_00581c2a)
        data_00581c2a = size;
    if (precompiled_buffer.size > 10000) {
        if ((err = flush()) != 0)
            return data_00581c26 = err;
    }
    return 0;
}

static int CPrec_IntHash(void *p)
{
    CPrecBytes b;
    b.value = (SInt32)p;
    return ((UInt32)p + b.bytes[0] + b.bytes[1] + b.bytes[2] + b.bytes[3]) & 0x3fff;
}

static inline ObjectOffsetEntry *CPrec_FindIntHash(void *key)
{
    ObjectOffsetEntry *entry;
#if VERSION >= VERSION_GC_1_3
    entry = (ObjectOffsetEntry *)written_entry_buckets[CPrec_IntHash(key)];
    while (entry) {
        if (entry->object == key)
            return entry;
        entry = entry->next;
    }
#else
    int head;
    entry = (ObjectOffsetEntry *)(head = ((int *)written_entry_buckets)[CPrec_IntHash(key)]);
    if (head != 0) {
        do {
            if ((int)entry->object == (int)key) {
                return entry;
            }
            entry = (ObjectOffsetEntry *)entry->next;
        } while ((int)entry != 0);
    }
#endif
    return NULL;
}

static inline void CPrec_AddIntHash(void *key, SInt32 position)
{
    CPrecWrittenEntry **bucket;
    CPrecWrittenEntry *n;
    bucket = &written_entry_buckets[CPrec_IntHash(key)];
    n = lalloc(sizeof(CPrecWrittenEntry));
    n->object = key;
    n->image_position = (void *)position;
    n->next = *bucket;
    *bucket = n;
}

static inline void CPrec_Float(Object *obj, UInt32 off)
{
    void *d = obj->u.data.u.string;
    SInt32 cur;
    CPrec_AlignedPosition();
    cur = prec_position;
    CPrec_AppendData(d, 8);
    add_serialized_bucket_entry(off + offsetof(Object, u.data.u.floatconst), cur);
}

static inline void append_enum_const(ObjEnumConst *p)
{
    if (data_00581c28)
        AppendGListData(&precompiled_buffer, p, 22);
    prec_position += 22;
}

static inline ObjectOffsetEntry *CPrec_FindWrittenType(Type *type, long *out)
{
    ObjectOffsetEntry *node;
#if VERSION >= VERSION_GC_1_3
    node = (ObjectOffsetEntry *)written_entry_buckets[CPrec_IntHash(type)];
    while (node) {
        if (node->object == (void *)type)
            goto found;
        node = node->next;
    }
#else
    int head;
    node = (ObjectOffsetEntry *)(long)(head = ((int *)written_entry_buckets)[CPrec_IntHash(type)]);
    if (head != 0) {
        do {
            if ((int)node->object == (int)type)
                goto found;
            node = (ObjectOffsetEntry *)((long)node->next);
        } while (node);
    }
#endif
    node = NULL;
found:
    *out = (long)node;
    return node;
}

static inline int CPrec_004dbc00_inline2(Type *type, int size)
{
    int offset;
    offset = align_to_four_byte_boundary();
    add_written_type_entry(type, offset);
    fn_004e0010(type, size);
    return offset;
}

static inline void CPrec_AppendDatum(TData *u, SInt32 position)
{
    SInt32 size;
    void *data;
    void *p;

    size = u->tkstring.size;
    data = u->tkstring.data;
    p = CPrec_AppendAlign();
    CPrec_AppendData(data, size);
    add_serialized_bucket_entry(position + offsetof(TStreamElement, data), (SInt32)(p));
}

static inline int add_serialized_pointer(const void *field, const void *position)
{
    return add_serialized_bucket_entry((SInt32)field, (SInt32)position);
}

static inline SInt32 CPrec_GetTypePatch(Type *type)
{
    CPrecWrittenEntry *e;

    if ((e = fn_004e0680(type)))
        return (SInt32)e->image_position;
    switch ((SInt8)type->type) {
        case TYPEARRAY:
        case TYPEPOINTER: {
            TypePointer *pointerType = (TypePointer *)type;
            return write_pointer_type(pointerType);
        }
        case TYPEENUM: {
            TypeEnum *enumType = (TypeEnum *)type;
            TypeEnum *(*patchEnum)(TypeEnum *) = append_type_enum;
            TypeEnum *patch = patchEnum(enumType);
            return (SInt32)patch;
        }
        case TYPEBITFIELD: {
            TypeBitfield *bitfieldType = (TypeBitfield *)type;
            TypeBitfield *patch = serialize_type_bitfield(bitfieldType);
            return (SInt32)patch;
        }
        case TYPESTRUCT:
            return (SInt32)append_type_struct((TypeStruct *)type);
        case TYPEFUNC: {
            TypeFunc *functionType = (TypeFunc *)type;
            TypeFunc *functionPatch = copy_type_func(functionType);
            return (SInt32)functionPatch;
        }
        case TYPEMEMBERPOINTER:
            return (SInt32)append_member_pointer_type((TypeMemberPointer *)type);
        case TYPETEMPLATE: {
            TypeTemplDep *templateType = (TypeTemplDep *)type;
            return write_templdep(templateType);
        }
        case TYPECLASS: {
            TypeClass *classType = (TypeClass *)type;
            return write_typeclass(classType);
        }
        case TYPEVOID:
        case TYPEINT:
        case TYPEFLOAT:
        case TYPELABEL:
        case TYPEOBJCID:
        case TYPETEMPLDEPEXPR:
        default:
            CError_FATAL(ASSERT_LINE(2691, 2796, 2812));
            return 0;
    }
}

static void CPrec_AppendString(const char *s)
{
    SInt32 len = strlen(s) + 1;
    if (data_00581c28)
        AppendGListData(&precompiled_buffer, (void *)s, len);
    prec_position += len;
}

static void CPrec_AppendWord16(SInt16 v)
{
    if (data_00581c28)
        AppendGListWord(&precompiled_buffer, v);
    prec_position += 2;
}

static void CPrec_AppendWord32(SInt32 v)
{
    if (data_00581c28)
        AppendGListLong(&precompiled_buffer, v);
    prec_position += 4;
}

static inline void CPrec_AppendByte(UInt8 v)
{
    if (data_00581c28)
        AppendGListByte(&precompiled_buffer, v);
    prec_position += 1;
}

static inline void CPrec_AppendOffset(void *key)
{
    CPrecWrittenEntry *r;
    SerializedBucketEntry *np;

    if (key != NULL) {
        if ((r = find(key)) == NULL)
            CError_FATAL(ASSERT_LINE(621, 644, 660));
        if (data_00581c28) {
            np = (SerializedBucketEntry *)lalloc(8);
            np->offset = prec_position;
            np->next = serialized_bucket_entries;
            serialized_bucket_entries = np;
            if ((np->offset & 0x80000001) != 0)
                CError_FATAL(ASSERT_LINE(628, 651, 667));
        }
        CPrec_AppendWord32((SInt32)r->image_position);
    } else {
        CPrec_AppendWord32(0);
    }
}

static inline void CPrec_AppendObj(HashNameNode *key)
{
    if (key != NULL) {
        CPrec_AppendOffset(key);
        key->id = 1;
    }
}

void CException_ResetPrecompiledState(UInt8 c)
{
    precompiled_file = 0;
    precompiled_buffer.data = NULL;
    prec_header = NULL;
    pending_buffers = NULL;
    data_00581c26 = 0;
    return;
}

void fn_004e0970(void)
{
    if (precompiled_file != 0) {
        COS_FileClose(precompiled_file);
        precompiled_file = 0;
    }
    if (precompiled_buffer.data != NULL) {
        FreeGList(&precompiled_buffer);
    }
}

OLinkList *copy_relocation_list(OLinkList *p)
{
    OLinkList *n;
    if (p == NULL)
        return NULL;
    n = galloc(sizeof(OLinkList));
    *n = *p;
    n->next = copy_relocation_list(n->next);
    return n;
}

void CException_AddPendingBuffer(Object *owner, const void *buffer, OLinkList *value, int entryValue)
{
    struct PendingBuffer *entry;

    if (owner->sclass != TK_STATIC && (owner->qual & (Q_IMPLICIT_WEAK | Q_WEAK)) == 0)
        CError_ReportError(ERR_ILLEGAL_USE_PRECOMPILED_HEADER);

    entry = (struct PendingBuffer *)galloc(sizeof(struct PendingBuffer));
    entry->owner = owner;
    entry->entryValue = entryValue;
    entry->next = pending_buffers;
    pending_buffers = entry;

    if (buffer != NULL) {
        entry->buffer = galloc(owner->type->size);
        memcpy(entry->buffer, buffer, owner->type->size);
    } else {
        entry->buffer = NULL;
    }

    entry->value = copy_relocation_list(value);
}

#pragma auto_inline off
unsigned int CException_HashType(Type *type)
{
    union {
        unsigned int value;
        unsigned char bytes[4];
    } address;

    unsigned int hash = (unsigned int)type;
    address.value = hash;
    return (hash + address.bytes[0] + address.bytes[1] + address.bytes[2] + address.bytes[3]) & 0x3fffU;
}
#pragma auto_inline reset

#pragma auto_inline off
CPrecWrittenEntry *fn_004e0680(void *key)
{
    union {
        void *pp;
        UInt8 b[4];
    } u;
    CPrecWrittenEntry *e;

    u.pp = key;
    for (e = written_entry_buckets[(u.b[0] + (UInt32)key + u.b[1] + u.b[2] + u.b[3]) & 0x3fff]; e != NULL; e = e->next)
        if (e->object == key)
            return e;
    return NULL;
}
#pragma auto_inline reset

#pragma auto_inline off
void add_written_type_entry(Type *key, int imagePosition)
{
    union {
        void *pp;
        UInt8 b[4];
    } u;
    CPrecWrittenEntry **slot;
    CPrecWrittenEntry *entry;

    u.pp = key;
    slot = &written_entry_buckets[(u.b[0] + (UInt32)key + u.b[1] + u.b[2] + u.b[3]) & 0x3fff];
    entry = (CPrecWrittenEntry *)lalloc(sizeof(CPrecWrittenEntry));
    entry->object = key;
    entry->image_position = (UInt8 *)imagePosition;
    entry->next = *slot;
    *slot = entry;
}
#pragma auto_inline reset

void build_global_pointer_entries(void)
{
    int index, count;
    char counting;
    CPrecPtrU *entries;
    index = count = 0;
    counting = 1;
    for (;;) {
        if (!counting) {
            entries[index].address = (UInt8 *)cscope_root;
            index++;
        } else
            count++;
        if (!counting) {
            entries[index].address = (UInt8 *)&stvoid;
            index++;
        } else
            count++;
        if (!counting) {
            entries[index].address = (UInt8 *)&stbool;
            index++;
        } else
            count++;
        if (!counting) {
            entries[index].address = (UInt8 *)&stchar;
            index++;
        } else
            count++;
        if (!counting) {
            entries[index].address = (UInt8 *)&stsignedchar;
            index++;
        } else
            count++;
        if (!counting) {
            entries[index].address = (UInt8 *)&stunsignedchar;
            index++;
        } else
            count++;
        if (!counting) {
            entries[index].address = (UInt8 *)&stwchar;
            index++;
        } else
            count++;
        if (!counting) {
            entries[index].address = (UInt8 *)&stsignedshort;
            index++;
        } else
            count++;
        if (!counting) {
            entries[index].address = (UInt8 *)&stunsignedshort;
            index++;
        } else
            count++;
        if (!counting) {
            entries[index].address = (UInt8 *)&stsignedint;
            index++;
        } else
            count++;
        if (!counting) {
            entries[index].address = (UInt8 *)&stunsignedint;
            index++;
        } else
            count++;
        if (!counting) {
            entries[index].address = (UInt8 *)&stsignedlong;
            index++;
        } else
            count++;
        if (!counting) {
            entries[index].address = (UInt8 *)&stunsignedlong;
            index++;
        } else
            count++;
        if (!counting) {
            entries[index].address = (UInt8 *)&stsignedlonglong;
            index++;
        } else
            count++;
        if (!counting) {
            entries[index].address = (UInt8 *)&stunsignedlonglong;
            index++;
        } else
            count++;
        if (!counting) {
            entries[index].address = (UInt8 *)&stfloat;
            index++;
        } else
            count++;
        if (!counting) {
            entries[index].address = (UInt8 *)&stshortdouble;
            index++;
        } else
            count++;
        if (!counting) {
            entries[index].address = (UInt8 *)&stdouble;
            index++;
        } else
            count++;
        if (!counting) {
            entries[index].address = (UInt8 *)&stlongdouble;
            index++;
        } else
            count++;
        if (!counting) {
            entries[index].address = (UInt8 *)&elipsis;
            index++;
        } else
            count++;
        if (!counting) {
            entries[index].address = (UInt8 *)&oldstyle;
            index++;
        } else
            count++;
        if (!counting) {
            entries[index].address = (UInt8 *)&type_placeholder;
            index++;
        } else
            count++;
        if (!counting) {
            entries[index].address = (UInt8 *)&data_0055d5c0;
            index++;
        } else
            count++;
        if (!counting) {
            entries[index].address = (UInt8 *)&stvoid;
            index++;
        } else
            count++;
        if (!counting) {
            entries[index].address = (UInt8 *)&void_ptr;
            index++;
        } else
            count++;
        if (!counting) {
            entries[index].address = (UInt8 *)&data_0055d5e8;
            index++;
        } else
            count++;
        if (!counting) {
            entries[index].address = (UInt8 *)&exception_temp_object_type;
            index++;
        } else
            count++;
        if (!counting) {
            entries[index].address = (UInt8 *)newh_func;
            index++;
        } else
            count++;
        if (!counting) {
            entries[index].address = (UInt8 *)data_00587ed0;
            index++;
        } else
            count++;
        if (!counting) {
            entries[index].address = (UInt8 *)data_005870d8;
            index++;
        } else
            count++;
#if VERSION >= VERSION_GC_1_3
        if (!counting) {
            entries[index].address = (UInt8 *)clear_func;
            index++;
        } else
            count++;
#endif
        if (!counting) {
            entries[index].address = (UInt8 *)typeid_func;
            index++;
        } else
            count++;
        if (!counting) {
            entries[index].address = (UInt8 *)dynamic_cast_object;
            index++;
        } else
            count++;
        if (!counting) {
            entries[index].address = (UInt8 *)cast_member_pointer_func;
            index++;
        } else
            count++;
        if (!counting) {
            entries[index].address = (UInt8 *)rt_memberpointercompare;
            index++;
        } else
            count++;
        if (!counting) {
            entries[index].address = (UInt8 *)memberpointercompare_func;
            index++;
        } else
            count++;
        if (!counting) {
            entries[index].address = (UInt8 *)data_0058769c;
            index++;
        } else
            count++;
        if (!counting) {
            entries[index].address = (UInt8 *)data_00587fd0;
            index++;
        } else
            count++;
        if (!counting) {
            entries[index].address = (UInt8 *)data_00587678;
            index++;
        } else
            count++;
        if (!counting) {
            entries[index].address = (UInt8 *)data_00588260;
            index++;
        } else
            count++;
        if (!counting) {
            entries[index].address = (UInt8 *)som_ref_node_rtfunc;
            index++;
        } else
            count++;
        if (!counting) {
            entries[index].address = (UInt8 *)som_ref_node_runtime_object;
            index++;
        } else
            count++;
        if (!counting) {
            entries[index].address = (UInt8 *)data_00588278;
            index++;
        } else
            count++;
        if (!counting) {
            entries[index].address = (UInt8 *)data_00588060;
            index++;
        } else
            count++;
        if (!counting) {
            entries[index].address = (UInt8 *)data_005876c0;
            index++;
        } else
            count++;
        if (!counting) {
            entries[index].address = (UInt8 *)data_00587f80;
            index++;
        } else
            count++;
        if (!counting) {
            entries[index].address = (UInt8 *)member_function_pointer_call_rtfunc;
            index++;
        } else
            count++;
        if (!counting) {
            entries[index].address = (UInt8 *)class_array_initializer;
            index++;
        } else
            count++;
        if (!counting) {
            entries[index].address = (UInt8 *)array_allocation_runtime_function;
            index++;
        } else
            count++;
        if (!counting) {
            entries[index].address = (UInt8 *)data_0058717c;
            index++;
        } else
            count++;
        if (!counting) {
            entries[index].address = (UInt8 *)destructor_aware_call_rtfunc;
            index++;
        } else
            count++;
        if (!counting) {
            entries[index].address = (UInt8 *)destructor_aware_call_func;
            index++;
        } else
            count++;
        if (!counting) {
            entries[index].address = (UInt8 *)destructor_registration_func;
            index++;
        } else
            count++;
        if (!counting) {
            entries[index].address = (UInt8 *)throw_func;
            index++;
        } else
            count++;
        if (!counting) {
            entries[index].address = (UInt8 *)data_005882a4;
            index++;
        } else
            count++;
        if (!counting) {
            entries[index].address = (UInt8 *)data_005875a0;
            index++;
        } else
            count++;
        if (!counting) {
            entries[index].address = (UInt8 *)data_00587654;
            index++;
        } else
            count++;
#if VERSION >= VERSION_GC_1_3
        if (!counting) {
            entries[index].address = (UInt8 *)&stvectorunsignedchar;
            index++;
        } else
            count++;
        if (!counting) {
            entries[index].address = (UInt8 *)&stvectorsignedchar;
            index++;
        } else
            count++;
        if (!counting) {
            entries[index].address = (UInt8 *)&stvectorboolchar;
            index++;
        } else
            count++;
        if (!counting) {
            entries[index].address = (UInt8 *)&stvectorunsignedshort;
            index++;
        } else
            count++;
        if (!counting) {
            entries[index].address = (UInt8 *)&stvectorsignedshort;
            index++;
        } else
            count++;
        if (!counting) {
            entries[index].address = (UInt8 *)&stvectorboolshort;
            index++;
        } else
            count++;
        if (!counting) {
            entries[index].address = (UInt8 *)&stvectorunsignedlong;
            index++;
        } else
            count++;
        if (!counting) {
            entries[index].address = (UInt8 *)&stvectorsignedlong;
            index++;
        } else
            count++;
        if (!counting) {
            entries[index].address = (UInt8 *)&stvectorboollong;
            index++;
        } else
            count++;
        if (!counting) {
            entries[index].address = (UInt8 *)&stvectorfloat;
            index++;
        } else
            count++;
        if (!counting) {
            entries[index].address = (UInt8 *)&stvectorpixel;
            index++;
        } else
            count++;
#endif
#if VERSION >= VERSION_GC_2_7
        if (!counting) {
            entries[index].address = (UInt8 *)&stvec2x32float;
            index++;
        } else
            count++;
#endif
        if (!counting)
            break;
        entries = lalloc(count * sizeof(*entries));
        global_pointer_entries = (SInt32 *)entries;
        serialized_bucket_count = count;
        counting = 0;
    }
}

int add_serialized_bucket_entry(SInt32 offset, SInt32 listIndex)
{
    SerializedBucketEntry *node;
    SInt32 listId;

    if (data_00581c28 != 0) {
        node = (SerializedBucketEntry *)lalloc(sizeof(*node));
        node->offset = offset;
        CError_ASSERT(ASSERT_LINE(484, 507, 523), (node->offset & 0x80000001) == 0);
        if (listIndex < 0) {
            listIndex = ~listIndex;
            CError_ASSERT(ASSERT_LINE(490, 513, 529), listIndex < serialized_bucket_count);
            node->next = serialized_buckets[listIndex].list;
            serialized_buckets[listIndex].list = node;
            listId = 0;
        } else {
            node->next = serialized_bucket_entries;
            serialized_bucket_entries = node;
            listId = listIndex;
        }
        offset -= flushed_size;
        CError_ASSERT(ASSERT_LINE(502, 525, 541), offset >= 0 && offset <= precompiled_buffer.size);
        *(SInt32 *)((char *)*precompiled_buffer.data + offset) = listId;
    }
}

static CPrecWrittenEntry *CPrec_Find(void *p)
{
    CPrecWrittenEntry *n;
    for (n = written_entry_buckets[hash(p)]; n; n = n->next)
        if (n->object == p)
            return n;
    return NULL;
}

#pragma auto_inline off
int patch_object_reference(SInt32 location, HashNameNode *object)
{
    if (data_00581c28) {
        CPrecWrittenEntry *entry;
        SerializedBucketEntry *reference;
        SInt32 index;

        CError_ASSERT(ASSERT_LINE(520, 543, 559), entry = CPrec_Find(object));
        reference = (SerializedBucketEntry *)lalloc(sizeof(SerializedBucketEntry));
        reference->offset = location;
        reference->next = serialized_bucket_entries;
        serialized_bucket_entries = reference;
        CError_ASSERT(ASSERT_LINE(525, 548, 564), (reference->offset & 0x80000001) == 0);
        index = location - flushed_size;
        CError_ASSERT(ASSERT_LINE(529, 552, 568), index >= 0 && index <= precompiled_buffer.size);
        *(void **)(*precompiled_buffer.data + index) = entry->image_position;
    }
}
#pragma auto_inline reset

#pragma auto_inline off
void patch_hash_name_reference(unsigned int value, HashNameNode *record)
{
    record->id = 1;
    patch_object_reference((SInt32)(value), record);
}
#pragma auto_inline reset

#pragma auto_inline off
unsigned int align_to_four_byte_boundary(void)

{
    if (data_00581c28 != '\0') {
        for (; (prec_position & 3) != 0; prec_position += 1) {
            AppendGListByte(&precompiled_buffer, 0);
        }
    }
    return prec_position;
}
#pragma auto_inline reset

#pragma auto_inline off
void fn_004e0010(void *data, UInt32 size)
{
    if (data_00581c28 != 0) {
        AppendGListData(&precompiled_buffer, data, size);
    }
    prec_position += size;
}
#pragma auto_inline reset

void append_hash_names(void)
{
    HashNameNode *name;
    int i;
    SInt32 p;
    SInt32 next;

    if (data_00581c28) {
        i = 0;
        do {
            name = data_00587f88[i];
            while (name && name->id == 0)
                name = name->next;
            if (name) {
                prec_header->hashNameOffsets[i] = (p = CPrec_AlignedPosition());
                while (1) {
                    addpatch(name, p);
                    CPrec_AppendWord32(0);
                    CPrec_AppendWord32(0);
                    CPrec_AppendWord16(name->hashval);
                    CPrec_AppendString(name->name);
                    name = name->next;
                    while (name && name->id == 0)
                        name = name->next;
                    if (!name)
                        break;
                    add_serialized_bucket_entry(p + offsetof(HashNameNode, next), next = CPrec_AlignedPosition());
                    p = next;
                }
            }
        } while (++i < 0x800);
    } else {
        i = 0;
        do {
            if ((name = data_00587f88[i])) {
                p = CPrec_AlignedPosition();
                while (1) {
                    addpatch(name, p);
                    CPrec_AppendWord32(0);
                    CPrec_AppendWord32(0);
                    CPrec_AppendWord16(name->hashval);
                    CPrec_AppendString(name->name);
                    name = name->next;
                    if (!name)
                        break;
                    add_serialized_bucket_entry(p + offsetof(HashNameNode, next), next = CPrec_AlignedPosition());
                    p = next;
                }
            }
        } while (++i < 0x800);
    }
}

void serialize_macros(void)
{
    UInt32 n;
    Macro *p;
    SInt32 j;
    SInt32 i;
    SInt32 pos;
    SInt32 start;
    char *s;

    i = 0;
    do {
        for (p = macro_buckets[i]; p != NULL; p = p->next) {
            if (p->text != NULL) {
                addpatch(p->text, prec_position);
                s = p->text;
                n = strlen(s) + 1;
                if (data_00581c28)
                    AppendGListData(&precompiled_buffer, s, n);
                prec_position += n;
            }
        }
    } while (++i < 0x800);

    i = 0;
    do {
        if ((p = macro_buckets[i]) == NULL)
            continue;
        pos = CPrec_AlignedPosition();
        start = pos;
        if (data_00581c28)
            prec_header->macroOffsets[i] = pos;
        for (;;) {
            CPrec_AppendWord32(0);

            CPrec_AppendObj(p->name);
            CPrec_AppendOffset(p->text);

            CPrec_AppendWord16(p->nargs);
            CPrec_AppendByte(p->flag);
            CPrec_AppendByte(p->isExpanding);

            for (j = 1; j < (p->nargs & 0x7fff); j++)
                CPrec_AppendObj(p->args[j - 1]);

            p = p->next;
            if (p == NULL)
                break;
            CPrec_AlignedPosition();
            pos = prec_position;
            add_serialized_bucket_entry(start, pos);
            start = pos;
        }
    } while (++i < 0x800);
}

SInt32 write_bclass_list(BClassList *classes)
{
    CPrecWrittenEntry *entry;
    SInt32 firstPosition;
    SInt32 currentPosition;
    SInt32 nextPosition;

    if ((entry = find(classes)))
        return (SInt32)entry->image_position;

    addpatch(classes, firstPosition = currentPosition = CPrec_AlignedPosition());
    while (1) {
        CPrec_AppendData(classes, sizeof(BClassList));
        add_serialized_bucket_entry(currentPosition + offsetof(BClassList, type), write_type(classes->type));
        if (!classes->next)
            break;
        nextPosition = CPrec_AlignedPosition();
        add_serialized_bucket_entry(currentPosition + offsetof(BClassList, next), nextPosition);
        currentPosition = nextPosition;
        classes = classes->next;
    }
    return firstPosition;
}

int hash_pointer_type(TypePointer *type)
{
    Type *base;
    int hash;
    FuncArg *arg;
    Type *returnType;
    TypePointer *pointerType;
    hash = type->qual;
    base = type->target;
    for (;;) {
        switch ((signed char)base->type) {
            case TYPECLASS: {
                const TypeClass *classType = (const TypeClass *)base;
                const HashNameNode *className;
                if ((className = classType->classname) != NULL)
                    hash += className->hashval;
                break;
            }
            case TYPEENUM:
                if (((TypeEnum *)base)->enumname != NULL)
                    hash += ((TypeEnum *)base)->enumname->hashval;
                hash += TYPEENUM;
                base = ((TypeEnum *)base)->enumtype;
            case TYPEINT:
            case TYPEFLOAT:
                hash += ((TypeIntegral *)base)->integral;
                break;
            case TYPEPOINTER:
                pointerType = (TypePointer *)base;
                hash += pointerType->qual;
                base = pointerType->target;
                continue;
            case TYPEARRAY:
                hash += base->size;
                base = ((TypePointer *)base)->target;
                continue;
            case TYPEFUNC:
                returnType = ((TypeFunc *)base)->functype;
                hash += (signed char)returnType->type;
                hash += returnType->size;
                arg = ((TypeFunc *)base)->args;
                if (arg != NULL) {
                    do {
                        if (arg->type != NULL) {
                            hash += (signed char)arg->type->type;
                            hash += arg->type->size;
                        }
                        arg = arg->next;
                    } while (arg != NULL);
                }
                break;
            default:
                break;
        }
        break;
    }
    hash += (signed char)base->type + base->size;
    return ((hash >> 8) + ((hash >> 24) + hash + (hash >> 16))) & 1023;
}

SInt32 write_pointer_type(TypePointer *ptr)
{
    SInt32 pos;
    int hash;
    CPrecWrittenEntry *entry;

    if (ptr->qual & Q_IS_OBJC_ID) {
        addpatch(ptr, pos = CPrec_AlignedPosition());
        CPrec_AppendData(ptr, 20);
        if (ptr->protocols[0])
            add_serialized_bucket_entry(pos + 14, (SInt32)write_object_list(ptr->protocols[0]));
    } else {
        if (!copts.faster_pch_gen && data_00581c28 && ptr->size > 0) {
            hash = hash_pointer_type(ptr);
            for (entry = (CPrecWrittenEntry *)data_00581c02[hash]; entry; entry = entry->next) {
                TypePointer *type = ptr, *writtenType = (TypePointer *)entry->object;
                do {
                    if (type->type != writtenType->type || type->size != writtenType->size ||
                        type->qual != writtenType->qual)
                        break;
                    type = (TypePointer *)type->target;
                    writtenType = (TypePointer *)writtenType->target;
                    if (type->type != TYPEPOINTER || type->type != TYPEARRAY) {
                        if (type == writtenType)
                            return (SInt32)entry->image_position;
                        break;
                    }
                } while (1);
            }
            addpatch(ptr, pos = CPrec_AlignedPosition());
            entry = (CPrecWrittenEntry *)lalloc(sizeof(*entry));
            entry->object = ptr;
            entry->image_position = (char *)pos;
            entry->next = (CPrecWrittenEntry *)data_00581c02[hash];
            data_00581c02[hash] = (CPrecWrittenEntry *)entry;
        } else {
            addpatch(ptr, pos = CPrec_AlignedPosition());
        }
        CPrec_AppendData(ptr, 14);
    }
    add_serialized_bucket_entry(pos + 6, write_type(ptr->target));
    return pos;
}

TypeEnum *append_type_enum(TypeEnum *tenum)
{
    SInt32 position;

    addpatch(tenum, position = CPrec_AlignedPosition());
    CPrec_AppendData(tenum, sizeof(TypeEnum));
    if (tenum->nspace)
        add_serialized_bucket_entry(position + offsetof(TypeEnum, nspace), get_namespace_patch(tenum->nspace));
    if (tenum->enumlist)
        add_serialized_bucket_entry(position + offsetof(TypeEnum, enumlist), write_enum_const(tenum->enumlist));
    add_serialized_bucket_entry(position + offsetof(TypeEnum, enumtype), CPrec_GetTypePatch(tenum->enumtype));
    if (tenum->enumname)
        CPrec_NamePatch((void *)(position + offsetof(TypeEnum, enumname)), tenum->enumname);
    return (TypeEnum *)position;
}

#pragma auto_inline off
TypeBitfield *serialize_type_bitfield(TypeBitfield *bitfield)
{
    SInt32 position;

    addpatch(bitfield, position = CPrec_AlignedPosition());
    CPrec_AppendData(bitfield, sizeof(TypeBitfield));
    add_serialized_bucket_entry(position + offsetof(TypeBitfield, bitfieldtype), write_type(bitfield->bitfieldtype));
    return (TypeBitfield *)position;
}
#pragma auto_inline reset

TypeStruct *append_type_struct(TypeStruct *tstruct)
{
    StructMember *member;
    SInt32 position;
    SInt32 current;
    SInt32 next;

    addpatch(tstruct, position = CPrec_AlignedPosition());
    CPrec_AppendData(tstruct, sizeof(TypeStruct));
    if (tstruct->name)
        CPrec_NamePatch((void *)(position + offsetof(TypeStruct, name)), tstruct->name);
    if ((member = tstruct->members)) {
        add_serialized_bucket_entry(position + offsetof(TypeStruct, members), current = CPrec_AlignedPosition());
        while (1) {
            CPrec_AppendData(member, sizeof(StructMember));
            add_serialized_bucket_entry(current + offsetof(StructMember, type), write_type(member->type));
            CPrec_NamePatch((void *)(current + offsetof(StructMember, name)), member->name);
            if (!member->next)
                break;
            add_serialized_bucket_entry(current + offsetof(StructMember, next), next = CPrec_AlignedPosition());
            current = next;
            member = member->next;
        }
    }
    return (TypeStruct *)position;
}

unsigned int write_except_spec_list(ExceptSpecList *record)
{
    SInt32 startOffset;
    SInt32 referenceOffset;
    SInt32 recordOffset;

    if (data_00581c28 != '\0') {
        for (; (prec_position & 3) != 0; prec_position += 1) {
            AppendGListByte(&precompiled_buffer, 0);
        }
    }
    recordOffset = prec_position;
    startOffset = prec_position;
    if (record != NULL) {
        do {
            if (data_00581c28 != '\0') {
                AppendGListData(&precompiled_buffer, record, sizeof(ExceptSpecList));
            }
            prec_position += sizeof(ExceptSpecList);
            if (record->type != NULL) {
                referenceOffset = write_type(record->type);
                add_serialized_bucket_entry(recordOffset + offsetof(ExceptSpecList, type), referenceOffset);
            }
            if (record->next == NULL) {
                break;
            }
            if (data_00581c28 != '\0') {
                for (; (prec_position & 3) != 0; prec_position += 1) {
                    AppendGListByte(&precompiled_buffer, 0);
                }
            }
            referenceOffset = prec_position;
            add_serialized_bucket_entry(recordOffset, prec_position);
            recordOffset = referenceOffset;
            record = record->next;
        } while (record != NULL);
    }
    return startOffset;
}

FuncArg *write_func_args(FuncArg *arg, Boolean naming)
{
    CPrecWrittenEntry *entry;
    SInt32 position;
    SInt32 nextPosition;
    FuncArg *current;
    UInt32 first;
    FuncArg *next;

    if ((entry = find(arg)))
        return entry->image_position;

    first = (UInt32)(current = CPrec_AppendAlign());
    while (1) {
        if (!naming)
            arg->name = NULL;
        CPrec_AppendData(arg, sizeof(*arg));
        if (naming && arg->name)
            set_name_id_and_forward(&current->name, arg->name);
        if (arg->dexpr)
            (void)add_serialized_bucket_entry((SInt32)&current->dexpr, write_enode((ENode *)arg->dexpr));
        if (arg->type) {
            add_serialized_bucket_entry((SInt32)&current->type, (SInt32)write_type(arg->type));
        } else
            CError_FATAL(ASSERT_LINE(1142, 1167, 1183));
        if (!arg->next)
            break;
        if ((entry = find(arg->next))) {
            add_serialized_bucket_entry((SInt32)&current->next, (SInt32)entry->image_position);
            break;
        }
        position = nextPosition = (SInt32)(next = CPrec_AppendAlign());
        add_serialized_bucket_entry((SInt32)&current->next, nextPosition);
        current = next;
        arg = arg->next;
        addpatch(arg, position);
    }
    return (FuncArg *)first;
}

#pragma auto_inline off
TypeFunc *copy_type_func(TypeFunc *tfunc)
{
    SInt32 position;

    addpatch(tfunc, position = CPrec_AlignedPosition());
    CPrec_AppendData(tfunc, (tfunc->flags & FUNC_METHOD) ? sizeof(TypeMemberFunc) : sizeof(TypeFunc));
    add_serialized_bucket_entry(position + offsetof(TypeFunc, functype), write_type(tfunc->functype));
    if (tfunc->args)
        add_serialized_bucket_entry(
            position + offsetof(TypeFunc, args),
            (SInt32)write_func_args(tfunc->args, (tfunc->flags & (FUNC_IS_TEMPL | FUNC_IS_TEMPL_INSTANCE)) != 0));
    if (tfunc->exspecs)
        add_serialized_bucket_entry(position + offsetof(TypeFunc, exspecs), write_except_spec_list(tfunc->exspecs));
    if (tfunc->flags & FUNC_METHOD)
        add_serialized_bucket_entry(position + offsetof(TypeMemberFunc, theclass),
                                    write_type((Type *)TYPE_METHOD(tfunc)->theclass));
    return (TypeFunc *)position;
}
#pragma auto_inline reset

#pragma auto_inline off
TypeMemberPointer *append_member_pointer_type(TypeMemberPointer *tmemp)
{
    SInt32 position;

    addpatch(tmemp, position = CPrec_AlignedPosition());
    CPrec_AppendData(tmemp, sizeof(TypeMemberPointer));
    add_serialized_bucket_entry(position + offsetof(TypeMemberPointer, ty1), write_type(tmemp->ty1));
    add_serialized_bucket_entry(position + offsetof(TypeMemberPointer, ty2), write_type(tmemp->ty2));
    return (TypeMemberPointer *)position;
}
#pragma auto_inline reset

int write_templdep(TypeTemplDep *node)
{
    SInt32 position;

    addpatch(node, position = CPrec_AlignedPosition());
    CPrec_AppendData(node, sizeof(TypeTemplDep));
    switch (node->dtype) {
        case TEMPLDEP_ARGUMENT:
            break;
        case TEMPLDEP_QUALNAME:
            add_serialized_bucket_entry(position + offsetof(TypeTemplDep, u.qual.type),
                                        write_templdep(node->u.qual.type));
            CPrec_NamePatch((void *)(position + offsetof(TypeTemplDep, u.qual.name)), node->u.qual.name);
            break;
        case TEMPLDEP_TEMPLATE:
            add_serialized_bucket_entry(position + offsetof(TypeTemplDep, u.templ.templ),
                                        write_type((Type *)node->u.templ.templ));
            add_serialized_bucket_entry(position + offsetof(TypeTemplDep, u.templ.args),
                                        serialize_ct_state_elems(node->u.templ.args));
            break;
        case TEMPLDEP_ARRAY:
            add_serialized_bucket_entry(position + offsetof(TypeTemplDep, u.array.type),
                                        write_type(node->u.array.type));
            add_serialized_bucket_entry(position + offsetof(TypeTemplDep, u.array.index),
                                        write_enode(node->u.array.index));
            break;
        case TEMPLDEP_QUALTEMPL:
            add_serialized_bucket_entry(position + offsetof(TypeTemplDep, u.qualtempl.type),
                                        write_templdep(node->u.qualtempl.type));
            add_serialized_bucket_entry(position + offsetof(TypeTemplDep, u.qualtempl.args),
                                        serialize_ct_state_elems(node->u.qualtempl.args));
            break;
        case TEMPLDEP_BITFIELD:
            add_serialized_bucket_entry(position + offsetof(TypeTemplDep, u.bitfield.type),
                                        write_type(node->u.bitfield.type));
            add_serialized_bucket_entry(position + offsetof(TypeTemplDep, u.bitfield.size),
                                        write_enode(node->u.bitfield.size));
            break;
        default:
            CError_FATAL(ASSERT_LINE(1270, 1295, 1311));
    }
    return position;
}

ClassList *write_class_list(ClassList *x)
{
    CPrecWrittenEntry *e;
    SInt32 first;
    SInt32 current;
    SInt32 next;

    if ((e = find(x)))
        return e->image_position;
    addpatch(x, first = current = CPrec_AlignedPosition());
    while (1) {
        CPrec_AppendData(x, 0x12);
        add_serialized_bucket_entry(current + offsetof(ClassList, base), write_type((Type *)x->base));
        if (!x->next)
            break;
        if ((e = find(x->next))) {
            add_serialized_bucket_entry(current + offsetof(ClassList, next), (SInt32)e->image_position);
            break;
        }
        add_serialized_bucket_entry(current + offsetof(ClassList, next), next = CPrec_AlignedPosition());
        current = next;
        x = x->next;
    }
    return (ClassList *)first;
}

unsigned int write_vclasslist(VClassList *record)
{
    SInt32 startOffset;
    SInt32 recordOffset;
    SInt32 nextOffset;

    if (data_00581c28 != '\0') {
        while ((prec_position & 3) != 0) {
            AppendGListByte(&precompiled_buffer, 0);
            prec_position += 1;
        }
    }
    recordOffset = prec_position;
    startOffset = prec_position;
    for (;;) {
        if (data_00581c28 != '\0') {
            AppendGListData(&precompiled_buffer, record, sizeof(*record));
        }
        prec_position += sizeof(*record);
        add_serialized_bucket_entry(recordOffset + offsetof(VClassList, base), write_type((Type *)record->base));
        if (record->next == NULL)
            break;
        if (data_00581c28 != '\0') {
            while ((prec_position & 3) != 0) {
                AppendGListByte(&precompiled_buffer, 0);
                prec_position += 1;
            }
        }
        nextOffset = prec_position;
        add_serialized_bucket_entry(recordOffset + offsetof(VClassList, next), nextOffset);
        recordOffset = nextOffset;
        record = record->next;
    }
    return startOffset;
}

unsigned int serialize_entry_list(ClassFriend *record)
{
    SInt32 startOffset;
    SInt32 serializedOffset;
    SInt32 recordOffset;

    if (data_00581c28 != '\0') {
        while ((prec_position & 3) != 0) {
            AppendGListByte(&precompiled_buffer, 0);
            prec_position += 1;
        }
    }
    recordOffset = prec_position;
    startOffset = prec_position;
    for (;; record = record->next) {
        if (data_00581c28 != '\0') {
            AppendGListData(&precompiled_buffer, record, sizeof(ClassFriend));
        }
        prec_position += sizeof(ClassFriend);
        if (record->isclass != 0) {
            serializedOffset = write_type(TYPE(record->u.theclass));
            add_serialized_bucket_entry(recordOffset + 4, serializedOffset);
        } else {
            serializedOffset = write_object(record->u.obj);
            add_serialized_bucket_entry(recordOffset + 4, serializedOffset);
        }
        if (record->next == NULL)
            break;
        if (data_00581c28 != '\0') {
            while ((prec_position & 3) != 0) {
                AppendGListByte(&precompiled_buffer, 0);
                prec_position += 1;
            }
        }
        serializedOffset = prec_position;
        add_serialized_bucket_entry(recordOffset, serializedOffset);
        recordOffset = serializedOffset;
    }
    return startOffset;
}

unsigned int write_prec_type_entries(struct PrecTypeEntry *entry)
{
    SInt32 firstOffset;
    SInt32 entryOffset;
    SInt32 nextEntryOffset;

    if (data_00581c28 != '\0') {
        while ((prec_position & 3) != 0) {
            AppendGListByte(&precompiled_buffer, 0);
            prec_position += 1;
        }
    }
    entryOffset = prec_position;
    firstOffset = prec_position;
    for (;;) {
        if (data_00581c28 != '\0') {
            AppendGListData(&precompiled_buffer, entry, sizeof(*entry));
        }
        prec_position += sizeof(*entry);
        add_serialized_bucket_entry(entryOffset + offsetof(struct PrecTypeEntry, type),
                                    write_type((Type *)entry->type));
        if (entry->next == NULL)
            break;
        if (data_00581c28 != '\0') {
            while ((prec_position & 3) != 0) {
                AppendGListByte(&precompiled_buffer, 0);
                prec_position += 1;
            }
        }
        nextEntryOffset = prec_position;
        add_serialized_bucket_entry(entryOffset + offsetof(struct PrecTypeEntry, next), nextEntryOffset);
        entryOffset = nextEntryOffset;
        entry = entry->next;
    }
    return firstOffset;
}

unsigned int write_vtable(VTable *record)
{
    UInt32 recordOffset;
    SInt32 relocationOffset;

    if (data_00581c28 != 0) {
        while ((prec_position & 3) != 0) {
            AppendGListByte(&precompiled_buffer, 0);
            prec_position += 1;
        }
    }
    recordOffset = prec_position;
    if (data_00581c28 != 0) {
        AppendGListData(&precompiled_buffer, record, sizeof(*record));
    }
    prec_position += sizeof(*record);
    if (record->object != NULL) {
        relocationOffset = write_object(record->object);
        add_serialized_bucket_entry(recordOffset, relocationOffset);
    }
    if (record->owner != NULL) {
        relocationOffset = write_type((Type *)record->owner);
        add_serialized_bucket_entry(recordOffset + 4, relocationOffset);
    }
    return recordOffset;
}

SInt32 write_som_info(SOMInfo *entry)
{
    SInt32 start;
    SInt32 pos;
    SOMInfoEntry *node;
    SInt32 listStart;

    if (data_00581c28) {
        while ((prec_position & 3) != 0) {
            AppendGListByte(&precompiled_buffer, 0);
            prec_position++;
        }
    }
    start = prec_position;
    if (data_00581c28) {
        AppendGListData(&precompiled_buffer, entry, 0x16);
    }
    prec_position += 0x16;
    if (entry->baseClass != NULL) {
        add_serialized_bucket_entry(start, write_type((Type *)entry->baseClass));
    }
    if (entry->classDataObject != NULL) {
        add_serialized_bucket_entry(start + 4, write_object(entry->classDataObject));
    }
    if (entry->methodNameList != NULL) {
        node = entry->methodNameList;
        if (data_00581c28) {
            while ((prec_position & 3) != 0) {
                AppendGListByte(&precompiled_buffer, 0);
                prec_position++;
            }
        }
        listStart = pos = prec_position;
        for (;;) {
            if (data_00581c28) {
                AppendGListData(&precompiled_buffer, node, 0xa);
            }
            prec_position += 0xa;
            {
                HashNameNode *reference = node->name;
                reference->id = 1;
                patch_object_reference(pos + offsetof(SOMInfoEntry, name), reference);
            }
            if (node->next == NULL)
                break;
            if (data_00581c28) {
                while ((prec_position & 3) != 0) {
                    AppendGListByte(&precompiled_buffer, 0);
                    prec_position++;
                }
            }
            {
                SInt32 nextPos = prec_position;
                add_serialized_bucket_entry(pos + offsetof(SOMInfoEntry, next), nextPos);
                pos = nextPos;
                node = node->next;
            }
        }
        add_serialized_bucket_entry(start + 8, listStart);
    }
    return start;
}

SInt32 write_objc_parameter_nodes(ObjCParameterNode *p)
{
    SInt32 start;
    SInt32 offset;
    SInt32 next;
    if (data_00581c28) {
        while ((prec_position & 3) != 0) {
            AppendGListByte(&precompiled_buffer, 0);
            prec_position++;
        }
    }
    offset = prec_position;
    start = prec_position;
    for (;;) {
        if (data_00581c28)
            AppendGListData(&precompiled_buffer, p, 0x20);
        prec_position += 0x20;
        if (p->selectorName) {
            HashNameNode *mark = p->selectorName;
            mark->id = 1;
            patch_object_reference(offset + 4, mark);
        }
        if (p->name) {
            HashNameNode *mark = p->name;
            mark->id = 1;
            patch_object_reference(offset + 8, mark);
        }

        if (p->type)
            add_serialized_bucket_entry(offset + 12, write_type(p->type));
        if (!p->next)
            break;
        if (data_00581c28) {
            while ((prec_position & 3) != 0) {
                AppendGListByte(&precompiled_buffer, 0);
                prec_position++;
            }
        }
        next = prec_position;
        add_serialized_bucket_entry(offset, prec_position);
        offset = next;
        p = p->next;
    }
    return start;
}

SelectorMethod *write_selector_methods(SelectorMethod *method)
{
    CPrecWrittenEntry *entry;
    SInt32 first;
    SInt32 current;
    SInt32 next;
    SInt32 imagePosition;
    SInt32 serializedNext;

    if ((entry = find(method)))
        return entry->image_position;
    addpatch(method, first = current = CPrec_AlignedPosition());
    while (1) {
        CPrec_AppendData(method, sizeof(*method));
        if (method->method)
            add_serialized_bucket_entry(current + offsetof(SelectorMethod, method),
                                        (SInt32)write_methrec(method->method));
        if (!method->next)
            break;
        if ((entry = find(method->next))) {
            add_serialized_bucket_entry(current + offsetof(SelectorMethod, next), (SInt32)entry->image_position);
            break;
        }
        imagePosition = next = (SInt32)CPrec_AppendAlign();
        add_serialized_bucket_entry(current + offsetof(SelectorMethod, next), serializedNext = next);
        current = next;
        method = method->next;
        addpatch(method, imagePosition);
    }
    return (SelectorMethod *)first;
}

HashEntry *write_hash_entry(HashEntry *x)
{
    CPrecWrittenEntry *e;
    SInt32 first;
    SInt32 current;
    SInt32 next;
    SInt32 value;
    SInt32 tmp;

    if ((e = find(x)))
        return e->image_position;
    addpatch(x, first = current = CPrec_AlignedPosition());
    while (1) {
        CPrec_AppendData(x, sizeof(HashEntry));
        if (x->obj)
            add_serialized_bucket_entry(current + offsetof(HashEntry, obj), write_object(x->obj));
        CPrec_NamePatch((void *)(current + offsetof(HashEntry, name)), x->name);
        if (x->methods)
            add_serialized_bucket_entry(current + offsetof(HashEntry, methods),
                                        (SInt32)write_selector_methods(x->methods));
        if (!x->next)
            break;
        if ((e = find(x->next))) {
            add_serialized_bucket_entry(current + offsetof(HashEntry, next), (SInt32)e->image_position);
            break;
        }
        value = tmp = next = CPrec_AlignedPosition();
        add_serialized_bucket_entry(current + offsetof(HashEntry, next), tmp);
        current = next;
        x = x->next;
        addpatch(x, value);
    }
    return (HashEntry *)first;
}

MethRec *write_methrec(MethRec *method)
{
    CPrecWrittenEntry *entry;
    SInt32 first;
    SInt32 current;
    SInt32 next;
    SInt32 value;
    SInt32 tmp;

    if ((entry = find(method)))
        return entry->image_position;

    addpatch(method, first = current = CPrec_AlignedPosition());
    while (1) {
        CPrec_AppendData(method, sizeof(*method));
        if (method->function)
            add_serialized_bucket_entry(current + offsetof(MethRec, function), write_object(method->function));
        if (method->ftype)
            add_serialized_bucket_entry(current + offsetof(MethRec, ftype), write_type((Type *)method->ftype));
        if (method->selector)
            add_serialized_bucket_entry(current + offsetof(MethRec, selector),
                                        (SInt32)write_hash_entry(method->selector));
        if (method->rtype)
            add_serialized_bucket_entry(current + offsetof(MethRec, rtype), write_type(method->rtype));
        if (method->args)
            add_serialized_bucket_entry(current + offsetof(MethRec, args), write_objc_parameter_nodes(method->args));
        if (!method->next)
            break;
        if ((entry = find(method->next))) {
            add_serialized_bucket_entry(current + offsetof(MethRec, next), (SInt32)entry->image_position);
            break;
        }
        value = tmp = next = CPrec_AlignedPosition();
        add_serialized_bucket_entry(current + offsetof(MethRec, next), tmp);
        current = next;
        method = method->next;
        addpatch(method, value);
    }
    return (MethRec *)first;
}

struct CRec *write_crec(struct CRec *record)
{
    CPrecWrittenEntry *entry;
    SInt32 first;
    SInt32 current;
    SInt32 next;
    SInt32 value;
    SInt32 tmp;

    if ((entry = find(record)))
        return entry->image_position;
    addpatch(record, first = current = CPrec_AlignedPosition());
    while (1) {
        CPrec_AppendData(record, sizeof(CRec));
        CPrec_NamePatch((void *)(current + offsetof(CRec, name)), record->name);
        if (record->bases)
            add_serialized_bucket_entry(current + offsetof(CRec, bases), (SInt32)write_object_list(record->bases));
        if (record->methods)
            add_serialized_bucket_entry(current + offsetof(CRec, methods), (SInt32)write_methrec(record->methods));
        if (record->info)
            add_serialized_bucket_entry(current + offsetof(CRec, info), write_object(record->info));
        if (!record->next)
            break;
        if ((entry = find(record->next))) {
            add_serialized_bucket_entry(current + offsetof(CRec, next), (SInt32)entry->image_position);
            break;
        }
        value = tmp = next = CPrec_AlignedPosition();
        add_serialized_bucket_entry(current + offsetof(CRec, next), tmp);
        current = next;
        record = record->next;
        addpatch(record, value);
    }
    return (CRec *)first;
}

ObjectList *write_object_list(ObjectList *x)
{
    CPrecWrittenEntry *e;
    SInt32 first;
    SInt32 current;
    SInt32 next;

    if ((e = find(x)))
        return e->image_position;
    addpatch(x, first = current = CPrec_AlignedPosition());
    while (1) {
        CPrec_AppendData(x, sizeof(ObjectList));
        add_serialized_bucket_entry(current + offsetof(ObjectList, object), (SInt32)write_crec((CRec *)x->object));
        if (!x->next)
            break;
        add_serialized_bucket_entry(current + offsetof(ObjectList, next), next = CPrec_AlignedPosition());
        current = next;
        x = x->next;
    }
    return (ObjectList *)first;
}

CRec *write_crec_list(CRec *record)
{
    CPrecWrittenEntry *entry;
    SInt32 value;
    SInt32 tmp;
    SInt32 current;
    SInt32 first;
    SInt32 next;

    if ((entry = find(record)))
        return (CRec *)entry->image_position;
    addpatch(record, first = current = CPrec_AlignedPosition());

    while (1) {
        CPrec_AppendData(record, 0x10);
        CPrec_NamePatch((void *)(current + offsetof(CRec, name)), record->name);
        if (record->bases)
            add_serialized_bucket_entry(current + offsetof(CRec, bases), (SInt32)write_object_list(record->bases));
        if (record->methods)
            add_serialized_bucket_entry(current + offsetof(CRec, methods), (SInt32)write_methrec(record->methods));
        if (!record->next)
            break;
        if ((entry = find(record->next))) {
            add_serialized_bucket_entry(current + offsetof(CRec, next), (SInt32)entry->image_position);
            break;
        }
        value = tmp = next = CPrec_AlignedPosition();
        add_serialized_bucket_entry(current + offsetof(CRec, next), tmp);
        current = next;
        record = record->next;
        addpatch(record, value);
    }
    return (CRec *)first;
}

unsigned int serialize_objc_info(struct ObjCInfo *info)
{
    SInt32 infoPosition;
    SInt32 objectPosition;
    Object *auxiliaryObject;

    if (data_00581c28 != '\0') {
        while ((prec_position & 3) != 0) {
            AppendGListByte(&precompiled_buffer, 0);
            prec_position++;
        }
    }
    infoPosition = prec_position;
    if (data_00581c28 != '\0') {
        AppendGListData(&precompiled_buffer, info, 0x1a);
    }
    prec_position += 0x1a;
    if (info->classobject != NULL) {
        objectPosition = write_object(info->classobject);
        add_serialized_bucket_entry(infoPosition, objectPosition);
    }
    if (info->metaclassobject != NULL) {
        objectPosition = write_object(info->metaclassobject);
        add_serialized_bucket_entry(infoPosition + offsetof(struct ObjCInfo, metaclassobject), objectPosition);
    }
    if ((auxiliaryObject = info->auxiliaryObject) != NULL) {
        objectPosition = write_object(auxiliaryObject);
        add_serialized_bucket_entry(infoPosition + offsetof(struct ObjCInfo, auxiliaryObject), objectPosition);
    }
    if (info->methods != NULL) {
        MethRec *methods = write_methrec(info->methods);
        add_serialized_bucket_entry(infoPosition + offsetof(struct ObjCInfo, methods), (SInt32)methods);
    }
    if (info->protocols != NULL) {
        ObjectList *protocols = write_object_list(info->protocols);
        add_serialized_bucket_entry(infoPosition + offsetof(struct ObjCInfo, protocols), (SInt32)protocols);
    }
    if (info->vars != NULL) {
        CRec *variables = write_crec_list(info->vars);
        add_serialized_bucket_entry(infoPosition + offsetof(struct ObjCInfo, vars), (SInt32)variables);
    }
    return infoPosition;
}

SInt32 serialize_ct_state_elems(TemplArg *element)
{
    SInt32 base;
    SInt32 pos;
    SInt32 nextPos;
    SInt32 index;

    if (data_00581c28) {
        while ((prec_position & 3) != 0) {
            AppendGListByte(&precompiled_buffer, 0);
            prec_position++;
        }
    }
    pos = prec_position;
    base = pos;
    for (;;) {
        if (data_00581c28) {
            AppendGListData(&precompiled_buffer, element, sizeof(*element));
        }
        prec_position += sizeof(*element);
#if VERSION >= VERSION_GC_1_3
        switch (element->pid.type) {
            case TPT_TYPE:
                if (element->data.typeparam.type) {
                    index = write_type(element->data.typeparam.type);
                    add_serialized_bucket_entry(pos + offsetof(TemplArg, data), index);
                }
                break;
            case TPT_NONTYPE:
                if (element->data.paramdecl.expr) {
                    index = write_enode(element->data.paramdecl.expr);
                    add_serialized_bucket_entry(pos + offsetof(TemplArg, data), index);
                }
                break;
            case TPT_TEMPLATE:
                if (element->data.ttargtype) {
                    index = write_type(element->data.ttargtype);
                    add_serialized_bucket_entry(pos + offsetof(TemplArg, data), index);
                }
                break;
            default:
                CError_FATAL(ASSERT_LINE(0, 1879, 1895));
        }
#else
        if (element->pid.type) {
            if (element->data.typeparam.type) {
                index = write_type(element->data.typeparam.type);
                add_serialized_bucket_entry(pos + offsetof(TemplArg, data), index);
            }
        } else {
            if (element->data.paramdecl.expr) {
                index = write_enode(element->data.paramdecl.expr);
                add_serialized_bucket_entry(pos + offsetof(TemplArg, data), index);
            }
        }
#endif
        if (element->next == NULL)
            break;
        if (data_00581c28) {
            while ((prec_position & 3) != 0) {
                AppendGListByte(&precompiled_buffer, 0);
                prec_position++;
            }
        }
        nextPos = prec_position;
        add_serialized_bucket_entry(pos, nextPos);
        pos = nextPos;
        element = element->next;
    }

    return base;
}

SInt32 serialize_pre_nodes(TemplParam *node)
{
    TemplParam *parameter = node;
    SInt32 firstOffset;
    SInt32 nodeOffset;
    SInt32 nextOffset;
    HashNameNode *name;

    if (data_00581c28) {
        while (prec_position & 3) {
            AppendGListByte(&precompiled_buffer, 0);
            prec_position++;
        }
    }
    nodeOffset = prec_position;
    firstOffset = nodeOffset;
    for (;;) {
        if (data_00581c28) {
            AppendGListData(&precompiled_buffer, parameter, sizeof(*parameter));
        }
        prec_position += sizeof(*parameter);
        if ((name = parameter->name) != NULL) {
            name->id = 1;
            patch_object_reference(nodeOffset + 4, name);
        }
#if VERSION >= VERSION_GC_1_3
        switch (parameter->pid.type) {
            case TPT_TYPE:
                if (parameter->data.typeparam.type != NULL) {
                    add_serialized_bucket_entry(nodeOffset + offsetof(TemplParam, data.typeparam.type),
                                                write_type(parameter->data.typeparam.type));
                }
                break;
            case TPT_NONTYPE:
                add_serialized_bucket_entry(nodeOffset + offsetof(TemplParam, data.paramdecl.type),
                                            write_type(parameter->data.paramdecl.type));
                if (parameter->data.paramdecl.defaultarg != NULL) {
                    add_serialized_bucket_entry(nodeOffset + offsetof(TemplParam, data.paramdecl.defaultarg),
                                                write_enode(parameter->data.paramdecl.defaultarg));
                }
                break;
            case TPT_TEMPLATE:
                if (parameter->data.templparam.plist != NULL) {
                    add_serialized_bucket_entry(nodeOffset + offsetof(TemplParam, data.templparam.plist),
                                                serialize_pre_nodes(parameter->data.templparam.plist));
                }
                CError_ASSERT(ASSERT_LINE(0, 1953, 1969), !parameter->data.templparam.defaultarg);
                break;
            default:
                CError_FATAL(ASSERT_LINE(0, 1958, 1974));
        }
#else
        if (parameter->pid.type != 0) {
            if (parameter->data.typeparam.type != NULL) {
                add_serialized_bucket_entry(nodeOffset + 12, write_type(parameter->data.typeparam.type));
            }
        } else {
            add_serialized_bucket_entry(nodeOffset + 12, write_type(parameter->data.paramdecl.type));
            if (parameter->data.paramdecl.defaultarg != NULL) {
                add_serialized_bucket_entry(nodeOffset + 20, write_enode(parameter->data.paramdecl.defaultarg));
            }
        }
#endif
        if (parameter->next == NULL) {
            break;
        }
        if (data_00581c28) {
            while (prec_position & 3) {
                AppendGListByte(&precompiled_buffer, 0);
                prec_position++;
            }
        }
        nextOffset = prec_position;
        add_serialized_bucket_entry(nodeOffset, nextOffset);
        nodeOffset = nextOffset;
        parameter = parameter->next;
    }
    return firstOffset;
}

TStreamElement *append_saved_prep_tokens(TStreamElement *recs, SInt32 n)
{
    TStreamElement *rp;
    SInt32 first;
    SInt32 current;
    TStreamElement tmp;
    SavedPrepTokenList *node;
    HashNameNode *d;
    SInt32 i;

    for (rp = recs, i = 0; i < n; i++, rp++) {
        tmp = *rp;
        memclrw(rp, sizeof(TStreamElement));
        switch (rp->tokentype = tmp.tokentype) {
            case -3:
                rp->data.tkstring.data = tmp.data.tkstring.data;
                break;
            case -1:
                rp->subtype = tmp.subtype;
                rp->data = tmp.data;
                break;
            case -2:
                rp->subtype = tmp.subtype;
                rp->data = tmp.data;
                break;
            case -5:
            case -4:
                rp->subtype = tmp.subtype;
                rp->data = tmp.data;
                break;
        }
    }

    first = current = CPrec_AlignedPosition();
    CPrec_AppendData(recs, n * sizeof(TStreamElement));
    if (data_00581c28) {
        node = lalloc(sizeof(SavedPrepTokenList));
        node->offset = (TStreamElement *)current;
        node->count = n;
        node->next = saved_prep_tokens;
        saved_prep_tokens = node;
    }

    for (rp = recs, i = 0; i < n; i++, rp++, current += sizeof(TStreamElement)) {
        switch (rp->tokentype) {
            case -3:
                d = (HashNameNode *)rp->data.tkstring.data;
                d->id = 1;
                patch_object_reference(current + offsetof(TStreamElement, data), d);
                break;
            case -5:
            case -4:
                CPrec_AppendDatum(&rp->data, current);
                break;
            case -7:
            case -2:
            case -1:
                break;
            default:
                CError_ASSERT(ASSERT_LINE(1974, 2063, 2079), rp->tokentype >= 0);
                break;
        }
    }

    return (TStreamElement *)first;
}

#if VERSION >= VERSION_GC_1_3
TemplFuncInstance *write_templ_func_instances(TemplFuncInstance *inst)
{
    CPrecWrittenEntry *entry;
    SInt32 first;
    SInt32 current;
    SInt32 next;
    SInt32 value;
    SInt32 tmp;

    if ((entry = find(inst)))
        return entry->image_position;
    addpatch(inst, first = current = CPrec_AlignedPosition());
    while (1) {
        CPrec_AppendData(inst, sizeof(TemplFuncInstance));
        add_serialized_bucket_entry(current + offsetof(TemplFuncInstance, object), write_object(inst->object));
        add_serialized_bucket_entry(current + offsetof(TemplFuncInstance, args), serialize_ct_state_elems(inst->args));
        if (!inst->next)
            break;
        if ((entry = find(inst->next))) {
            add_serialized_bucket_entry(current + offsetof(TemplFuncInstance, next), (SInt32)entry->image_position);
            break;
        }
        value = tmp = next = CPrec_AlignedPosition();
        add_serialized_bucket_entry(current + offsetof(TemplFuncInstance, next), tmp);
        current = next;
        inst = inst->next;
        addpatch(inst, value);
    }
    return (TemplFuncInstance *)first;
}
#endif

UInt32 serialize_prec_records(TemplateMember *record)
{
    SInt32 first_offset;
    SInt32 record_offset;
    SInt32 next_offset;

    if (data_00581c28 != 0) {
        while (prec_position & 3) {
            AppendGListByte(&precompiled_buffer, 0);
            prec_position++;
        }
    }
    record_offset = prec_position;
    first_offset = record_offset;
    for (;;) {
        memclrw(&record->fileoffset.file,
                offsetof(TemplateMember, stream.tokens) - offsetof(TemplateMember, fileoffset.file));
        record->srcfile = NULL;
        record->startoffset = NULL;
        record->endoffset = NULL;
        if (data_00581c28 != 0) {
            AppendGListData(&precompiled_buffer, record, sizeof(*record));
        }
        prec_position += sizeof(*record);
        if (record->params != NULL) {
            add_serialized_bucket_entry(record_offset + offsetof(TemplateMember, params),
                                        serialize_pre_nodes(record->params));
        }
        add_serialized_bucket_entry(record_offset + offsetof(TemplateMember, object), write_object(record->object));
        if (record->stream.firsttoken != NULL) {
            add_serialized_bucket_entry(
                record_offset + offsetof(TemplateMember, stream.firsttoken),
                (SInt32)append_saved_prep_tokens(record->stream.firsttoken, record->stream.tokens));
        }
        if (record->next == NULL) {
            break;
        }
        if (data_00581c28 != 0) {
            while (prec_position & 3) {
                AppendGListByte(&precompiled_buffer, 0);
                prec_position++;
            }
        }
        next_offset = prec_position;
        add_serialized_bucket_entry(record_offset + offsetof(TemplateMember, next), next_offset);
        record_offset = next_offset;
        record = record->next;
    }
    return first_offset;
}

unsigned int serialize_reference_entries(TemplPartialSpec *record)
{
    SInt32 startOffset;
    SInt32 targetOffset;
    SInt32 recordOffset;

    if (data_00581c28 != '\0') {
        while ((prec_position & 3) != 0) {
            AppendGListByte(&precompiled_buffer, 0);
            prec_position += 1;
        }
    }
    recordOffset = prec_position;
    startOffset = prec_position;
    while (1) {
        if (data_00581c28 != '\0') {
            AppendGListData(&precompiled_buffer, record, sizeof(*record));
        }
        prec_position += sizeof(*record);
        if (record->templ != NULL) {
            targetOffset = write_type((Type *)record->templ);
            add_serialized_bucket_entry(recordOffset + 4, targetOffset);
        }
        if (record->args != NULL) {
            TemplArg *args = record->args;
            targetOffset = serialize_ct_state_elems(args);
            add_serialized_bucket_entry(recordOffset + 8, targetOffset);
        }
        if (record->next == NULL)
            break;
        if (data_00581c28 != '\0') {
            while ((prec_position & 3) != 0) {
                AppendGListByte(&precompiled_buffer, 0);
                prec_position += 1;
            }
        }
        targetOffset = prec_position;
        add_serialized_bucket_entry(recordOffset, targetOffset);
        recordOffset = targetOffset;
        record = record->next;
    }
    return startOffset;
}

unsigned int write_prec_input_record(TemplateFriend *record)
{
    SInt32 offset;
    SInt32 reference;

    memclrw(&record->fileoffset, sizeof(record->fileoffset));
    if (data_00581c28 != '\0') {
        while ((prec_position & 3) != 0) {
            AppendGListByte(&precompiled_buffer, 0);
            ++prec_position;
        }
    }
    offset = prec_position;
    if (data_00581c28 != '\0') {
        AppendGListData(&precompiled_buffer, record, sizeof(*record));
    }
    prec_position += sizeof(*record);
    if (record->decl.thetype != NULL) {
        reference = write_type(record->decl.thetype);
        add_serialized_bucket_entry(offset, reference);
    }
    if (record->decl.nspace != NULL) {
        SInt32 namespaceReference = get_namespace_patch(record->decl.nspace);
        add_serialized_bucket_entry(offset + 8, namespaceReference);
    }
    if (record->decl.name != NULL) {
        HashNameNode *target = record->decl.name;
        target->id = 1;
        patch_object_reference(offset + 0xc, target);
    }
    if (record->decl.expltargs != NULL) {
        reference = serialize_ct_state_elems(record->decl.expltargs);
        add_serialized_bucket_entry(offset + 0x10, reference);
    }
    if (record->stream.firsttoken != NULL) {
        TStreamElement *entries = append_saved_prep_tokens(record->stream.firsttoken, record->stream.tokens);
        add_serialized_bucket_entry(offset + offsetof(TemplateFriend, stream.firsttoken), (SInt32)entries);
    }
    return offset;
}

SInt32 serialize_template_class_declarations(TemplateAction *list)
{
    TemplateAction *declaration;
    SInt32 result;
    SInt32 imageOffset;
    SInt32 nextOffset;

    declaration = list;
    if (data_00581c28) {
        while ((prec_position & 3) != 0) {
            AppendGListByte(&precompiled_buffer, 0);
            prec_position++;
        }
    }
    imageOffset = prec_position;
    result = imageOffset;
    for (;;) {
        memclrw(&declaration->source_ref, sizeof(declaration->source_ref));
        if (data_00581c28)
            AppendGListData(&precompiled_buffer, declaration, sizeof(*declaration));
        prec_position += sizeof(*declaration);
        switch (declaration->type) {
            case TAT_NESTEDCLASS:
                add_serialized_bucket_entry(imageOffset + offsetof(TemplateAction, u.tclasstype),
                                            write_type(TYPE(declaration->u.tclasstype)));
                break;
            case TAT_ENUMTYPE:
                add_serialized_bucket_entry(imageOffset + offsetof(TemplateAction, u.enumtype),
                                            write_type(TYPE(declaration->u.enumtype)));
                break;
            case TAT_FRIEND:
                add_serialized_bucket_entry(imageOffset + offsetof(TemplateAction, u.tfriend),
                                            write_prec_input_record(declaration->u.tfriend));
                break;
            case TAT_ENUMERATOR:
                add_serialized_bucket_entry(imageOffset + offsetof(TemplateAction, u.enumerator.objenumconst),
                                            write_enum_const(declaration->u.enumerator.objenumconst));
                if (declaration->u.enumerator.initexpr)
                    add_serialized_bucket_entry(imageOffset + offsetof(TemplateAction, u.enumerator.initexpr),
                                                write_enode(declaration->u.enumerator.initexpr));
                break;
            case TAT_BASE:
                add_serialized_bucket_entry(imageOffset + offsetof(TemplateAction, u.base.type),
                                            write_type(declaration->u.base.type));
                if (declaration->u.base.insert_after)
                    add_serialized_bucket_entry(imageOffset + offsetof(TemplateAction, u.base.insert_after),
                                                (SInt32)write_class_list(declaration->u.base.insert_after));
                break;
            case TAT_OBJECTINIT:
                add_serialized_bucket_entry(imageOffset + offsetof(TemplateAction, u.objectinit.object),
                                            write_object(declaration->u.objectinit.object));
                add_serialized_bucket_entry(imageOffset + offsetof(TemplateAction, u.objectinit.initexpr),
                                            write_enode(declaration->u.objectinit.initexpr));
                break;
            case TAT_USINGDECL:
                add_serialized_bucket_entry(imageOffset + offsetof(TemplateAction, u.usingdecl.type),
                                            write_templdep(declaration->u.usingdecl.type));
                break;
            case TAT_OBJECTDEF:
                add_serialized_bucket_entry(imageOffset + offsetof(TemplateAction, u.refobj),
                                            dispatch_obj_by_otype(declaration->u.refobj));
                break;
            default:
                CError_FATAL(ASSERT_LINE(2313, 2410, 2426));
                break;
        }
        if (declaration->next == NULL)
            break;
        if (data_00581c28) {
            while ((prec_position & 3) != 0) {
                AppendGListByte(&precompiled_buffer, 0);
                prec_position++;
            }
        }
        nextOffset = prec_position;
        add_serialized_bucket_entry(imageOffset, nextOffset);
        imageOffset = nextOffset;
        declaration = declaration->next;
    }
    return result;
}

TemplateFunction *write_template_function(TemplateFunction *function)
{
    CPrecWrittenEntry *entry;
#if VERSION < VERSION_GC_1_3
    TemplFuncInstance *firstObject;
#endif
    TemplateFunction *nextImage;
    TemplFuncInstance *currentObject;
    TemplFuncInstance *object;
    TemplateFunction *next;
    TemplateFunction *current;
    TemplateFunction *first;

    if ((entry = find(function)))
        return entry->image_position;
    addpatch(function, (UInt32)(first = current = CPrec_AppendAlign()));
    while (1) {
        memclrw(&function->deftoken, sizeof(function->deftoken));
        function->srcfile = NULL;
        function->startoffset = 0;
        function->endoffset = 0;
        CPrec_AppendData(function, sizeof(*function));
        if (function->original)
            add_serialized_bucket_entry((SInt32)&current->original,
                                        (SInt32)write_template_function(function->original));
        CPrec_NamePatch(&current->name, function->name);
        if (function->params)
            add_serialized_bucket_entry((SInt32)&current->params, serialize_pre_nodes(function->params));
        if (function->stream.firsttoken)
            add_serialized_bucket_entry(
                (SInt32)&current->stream.firsttoken,
                (SInt32)append_saved_prep_tokens(function->stream.firsttoken, function->stream.tokens));
        add_serialized_bucket_entry((SInt32)&current->tfunc, write_object(function->tfunc));
#if VERSION >= VERSION_GC_1_3
        if (function->instances)
            add_serialized_bucket_entry((SInt32)&current->instances,
                                        (SInt32)write_templ_func_instances(function->instances));
#else
        if ((object = function->instances)) {
            TemplFuncInstance *nextObject;
            firstObject = currentObject = CPrec_AppendAlign();
            while (1) {
                CPrec_AppendData(object, sizeof(*object));
                add_serialized_bucket_entry((SInt32)&currentObject->object, write_object(object->object));
                add_serialized_bucket_entry((SInt32)&currentObject->args, serialize_ct_state_elems(object->args));
                if (!object->next)
                    break;
                add_serialized_bucket_entry((SInt32)&currentObject->next, (SInt32)(nextObject = CPrec_AppendAlign()));
                currentObject = nextObject;
                object = object->next;
            }
            add_serialized_bucket_entry((SInt32)&current->instances, (SInt32)firstObject);
        }
#endif
        if (!function->next)
            break;
        if ((entry = find(function->next))) {
            add_serialized_bucket_entry((SInt32)&current->next, (SInt32)entry->image_position);
            break;
        }
        {
            TemplateFunction *image;
            add_serialized_bucket_entry((SInt32)&current->next,
                                        (SInt32)(nextImage = next = CPrec_AppendAlign(), image = next));
            current = next;
            function = function->next;
            addpatch(function, (UInt32)nextImage);
        }
    }
    return first;
}

static UInt32 hashptr(void *p)
{
    union {
        void *pp;
        UInt8 b[4];
    } u;
    u.pp = p;
    return (u.b[0] + (UInt32)p + u.b[1] + u.b[2] + u.b[3]) & 0x3fff;
}

static CPrecWrittenEntry *findentry(void *key)
{
    CPrecWrittenEntry *e;

    for (e = written_entry_buckets[hashptr(key)]; e != NULL; e = e->next)
        if (e->object == key)
            return e;
    return NULL;
}

static UInt32 align_counter_with_zero_padding(void)
{
    if (data_00581c28 != 0) {
        for (; (prec_position & 3) != 0; prec_position++)
            AppendGListByte(&precompiled_buffer, 0);
    }
    return prec_position;
}

UInt32 write_typeclass(TypeClass *node)
{
    UInt32 result;
    UInt32 offset;
    UInt32 nextClassOffset;
    UInt32 nextOtherOffset;
    CPrecWrittenEntry *existingEntry;
    CPrecWrittenEntry **bucket;
    CPrecWrittenEntry *entry;
    Boolean hasNextClass;
    Boolean hasNextOther;
    HashNameNode *referencedNode;

    result = offset = align_counter_with_zero_padding();

    for (;;) {
        hasNextClass = hasNextOther = 0;
        bucket = &written_entry_buckets[hashptr(node)];
        entry = (CPrecWrittenEntry *)lalloc(sizeof(*entry));
        entry->object = node;
        entry->image_position = (UInt8 *)offset;
        entry->next = *bucket;
        *bucket = entry;

        if ((node->flags & CLASS_IS_TEMPL) != 0) {
            if (data_00581c28 != 0)
                AppendGListData(&precompiled_buffer, node, sizeof(TemplClass));
            prec_position += sizeof(TemplClass);
            if (((TemplClass *)node)->next != NULL)
                hasNextClass = 1;
            if (((TemplClass *)node)->templ_parent != NULL)
                add_serialized_bucket_entry(offset + 0x36, write_type((Type *)((TemplClass *)node)->templ_parent));
            if (((TemplClass *)node)->inst_parent != NULL)
                add_serialized_bucket_entry(offset + 0x3a, write_type(TYPE(((TemplClass *)node)->inst_parent)));
            if (((TemplClass *)node)->templ__params != NULL)
                add_serialized_bucket_entry(offset + 0x3e, serialize_pre_nodes(((TemplClass *)node)->templ__params));
            if (((TemplClass *)node)->members != NULL)
                add_serialized_bucket_entry(offset + 0x42, serialize_prec_records(((TemplClass *)node)->members));
            if (((TemplClass *)node)->instances != NULL)
                add_serialized_bucket_entry(offset + 0x46, write_type((Type *)((TemplClass *)node)->instances));
            if (((TemplClass *)node)->pspec_owner != NULL)
                add_serialized_bucket_entry(offset + 0x4a, write_type(TYPE(((TemplClass *)node)->pspec_owner)));
            if (((TemplClass *)node)->pspecs != NULL)
                add_serialized_bucket_entry(offset + 0x4e, serialize_reference_entries(((TemplClass *)node)->pspecs));
            if (((TemplClass *)node)->actions != NULL)
                add_serialized_bucket_entry(offset + 0x52,
                                            serialize_template_class_declarations(((TemplClass *)node)->actions));
        } else if ((node->flags & CLASS_IS_TEMPL_INST) != 0) {
            if (data_00581c28 != 0)
                AppendGListData(&precompiled_buffer, node, sizeof(TemplClassInst));
            prec_position += sizeof(TemplClassInst);
            if (((TemplClassInst *)node)->next != NULL)
                hasNextOther = 1;
            if (((TemplClassInst *)node)->parent != NULL)
                add_serialized_bucket_entry(offset + 0x36, write_type(TYPE(((TemplClassInst *)node)->parent)));
            if (((TemplClassInst *)node)->templ != NULL)
                add_serialized_bucket_entry(offset + 0x3a, write_type(TYPE(((TemplClassInst *)node)->templ)));
            if (((TemplClassInst *)node)->inst_args != NULL)
                add_serialized_bucket_entry(offset + 0x3e,
                                            serialize_ct_state_elems(((TemplClassInst *)node)->inst_args));
            if (((TemplClassInst *)node)->oargs != NULL)
                add_serialized_bucket_entry(offset + 0x42, serialize_ct_state_elems(((TemplClassInst *)node)->oargs));
        } else {
            if (data_00581c28 != 0)
                AppendGListData(&precompiled_buffer, node, sizeof(*node));
            prec_position += sizeof(*node);
        }

        if (node->nspace != NULL)
            add_serialized_bucket_entry(offset + 0x06, get_namespace_patch(node->nspace));
        if (node->classname != NULL) {
            referencedNode = node->classname;
            referencedNode->id = 1;
            patch_object_reference(offset + 0x0a, referencedNode);
        }
        if (node->bases != NULL)
            add_serialized_bucket_entry(offset + 0x0e, (SInt32)write_class_list(node->bases));
        if (node->vbases != NULL)
            add_serialized_bucket_entry(offset + 0x12, write_vclasslist(node->vbases));
        if (node->ivars != NULL)
            add_serialized_bucket_entry(offset + 0x16, serialize_membervars(node->ivars));
        if (node->friends != NULL)
            add_serialized_bucket_entry(offset + 0x1a, serialize_entry_list(node->friends));
        if (node->vtable != NULL)
            add_serialized_bucket_entry(offset + 0x1e, write_vtable(node->vtable));
        if (node->sominfo != NULL)
            add_serialized_bucket_entry(offset + 0x22, write_som_info(node->sominfo));
        if (node->objcinfo != NULL)
            add_serialized_bucket_entry(offset + 0x26, serialize_objc_info(node->objcinfo));

        if (hasNextClass != 0) {
            existingEntry = entry = findentry(((TemplClass *)node)->next);
            if (existingEntry == NULL) {
                add_serialized_bucket_entry(offset + 0x32, nextClassOffset = align_counter_with_zero_padding());
                offset = nextClassOffset;
                node = (TypeClass *)((TemplClass *)node)->next;
                continue;
            }
            add_serialized_bucket_entry(offset + 0x32, (SInt32)entry->image_position);
        }
        if (hasNextOther != 0) {
            existingEntry = entry = findentry(((TemplClassInst *)node)->next);
            if (existingEntry == NULL) {
                add_serialized_bucket_entry(offset + 0x32, nextOtherOffset = align_counter_with_zero_padding());
                offset = nextOtherOffset;
                node = (TypeClass *)((TemplClassInst *)node)->next;
                continue;
            }
            add_serialized_bucket_entry(offset + 0x32, (SInt32)entry->image_position);
        }
        break;
    }
    return result;
}

int write_type(Type *type)
{
    long found;
    CPrecWrittenEntry *entry;
    int offset;
    Type *baseType;
    CPrecWrittenEntry *baseEntry;
    UInt32 baseOffset;
    TypeBitfield *bitfieldPatch;
    int functionOffset;
    CPrecWrittenEntry *newEntry;
    unsigned int hash;
    CPrecWrittenEntry **bucket;
    int memberPointerOffset;
    int cachedOffset;
    int enumOffset;

    entry = (CPrecWrittenEntry *)(long)CPrec_FindWrittenType(type, &found);
    if (found != 0)
        return (int)entry->image_position;

    switch ((signed char)type->type) {
        case TYPEPOINTER:
        case TYPEARRAY: {
            TypePointer *pointerType = (TypePointer *)type;
            return write_pointer_type(pointerType);
        }
        case TYPEENUM: {
            enumOffset = CPrec_004dbc00_inline2(type, sizeof(TypeEnum));
            if (((TypeEnum *)type)->nspace != NULL)
                add_serialized_bucket_entry(enumOffset + offsetof(TypeEnum, nspace),
                                            get_namespace_patch(((TypeEnum *)type)->nspace));
            if (((TypeEnum *)type)->enumlist != NULL)
                add_serialized_bucket_entry(enumOffset + offsetof(TypeEnum, enumlist),
                                            write_enum_const(((TypeEnum *)type)->enumlist));
            add_serialized_bucket_entry(enumOffset + offsetof(TypeEnum, enumtype),
                                        write_type(((TypeEnum *)type)->enumtype));
            if (((TypeEnum *)type)->enumname != NULL)
                patch_hash_name_reference(enumOffset + offsetof(TypeEnum, enumname), ((TypeEnum *)type)->enumname);
            return enumOffset;
        }
        case TYPEBITFIELD: {
            cachedOffset = offset = align_to_four_byte_boundary();
            hash = CException_HashType(type);
            bucket = &written_entry_buckets[hash];
            newEntry = (CPrecWrittenEntry *)lalloc(sizeof(*newEntry));
            newEntry->object = type;
            newEntry->image_position = (TypeBitfield *)cachedOffset;
            newEntry->next = *bucket;
            *bucket = newEntry;
            if (data_00581c28 != 0)
                AppendGListData(&precompiled_buffer, type, sizeof(TypeBitfield));
            prec_position += sizeof(TypeBitfield);
            baseType = ((TypeBitfield *)type)->bitfieldtype;
            baseEntry = fn_004e0680(baseType);
            if (baseEntry != NULL) {
                baseOffset = (int)baseEntry->image_position;
            } else {
                switch ((signed char)baseType->type) {
                    case TYPEPOINTER:
                    case TYPEARRAY: {
                        TypePointer *pointerType = (TypePointer *)baseType;
                        baseOffset = write_pointer_type(pointerType);
                        break;
                    }
                    case TYPEENUM: {
                        TypeEnum *enumType = (TypeEnum *)baseType;
                        TypeEnum *enumPatch = append_type_enum(enumType);
                        baseOffset = (int)enumPatch;
                        break;
                    }
                    case TYPEBITFIELD: {
                        TypeBitfield *baseBitfield = (TypeBitfield *)baseType;
                        bitfieldPatch = serialize_type_bitfield(baseBitfield);
                        baseOffset = (int)bitfieldPatch;
                        break;
                    }
                    case TYPESTRUCT:
                        baseOffset = (int)append_type_struct((TypeStruct *)baseType);
                        break;
                    case TYPEFUNC: {
                        TypeFunc *functionType = (TypeFunc *)baseType;
                        TypeFunc *functionPatch = copy_type_func(functionType);
                        baseOffset = (int)functionPatch;
                        break;
                    }
                    case TYPEMEMBERPOINTER:
                        baseOffset = (int)append_member_pointer_type((TypeMemberPointer *)baseType);
                        break;
                    case TYPETEMPLATE: {
                        TypeTemplDep *templateType = (TypeTemplDep *)baseType;
                        baseOffset = write_templdep(templateType);
                        break;
                    }
                    case TYPECLASS: {
                        TypeClass *baseClass = (TypeClass *)baseType;
                        UInt32 classPatch = write_typeclass(baseClass);
                        baseOffset = classPatch;
                        break;
                    }
                    case TYPEVOID:
                    case TYPETEMPLDEPEXPR:
                    default:
                        CError_FATAL(ASSERT_LINE(2691, 2796, 2812));
                        baseOffset = 0;
                }
            }
            add_serialized_bucket_entry(offset + offsetof(TypeBitfield, bitfieldtype), baseOffset);
            return offset;
        }
        case TYPESTRUCT:
            return (int)append_type_struct((TypeStruct *)type);
        case TYPEFUNC: {
            functionOffset = align_to_four_byte_boundary();
            add_written_type_entry(type, functionOffset);
            fn_004e0010(type, (((TypeMemberFunc *)type)->flags & FUNC_METHOD) != 0 ? sizeof(TypeMemberFunc)
                                                                                   : sizeof(TypeFunc));
            add_serialized_bucket_entry(functionOffset + offsetof(TypeFunc, functype),
                                        write_type(((TypeMemberFunc *)type)->functype));
            if (((TypeMemberFunc *)type)->args != NULL)
                add_serialized_bucket_entry(functionOffset + offsetof(TypeFunc, args),
                                            (SInt32)write_func_args(((TypeMemberFunc *)type)->args,
                                                                    (((TypeMemberFunc *)type)->flags &
                                                                     (FUNC_IS_TEMPL | FUNC_IS_TEMPL_INSTANCE)) != 0));
            if (((TypeMemberFunc *)type)->exspecs != NULL)
                add_serialized_bucket_entry(functionOffset + offsetof(TypeFunc, exspecs),
                                            (SInt32)write_except_spec_list(((TypeMemberFunc *)type)->exspecs));
            if ((((TypeMemberFunc *)type)->flags & FUNC_METHOD) != 0)
                add_serialized_bucket_entry(functionOffset + offsetof(TypeMemberFunc, theclass),
                                            write_type((Type *)((TypeMemberFunc *)type)->theclass));
            return functionOffset;
        }
        case TYPEMEMBERPOINTER: {
            memberPointerOffset = CPrec_004dbc00_inline2(type, sizeof(TypeMemberPointer));
            add_serialized_bucket_entry(memberPointerOffset + offsetof(TypeMemberPointer, ty1),
                                        write_type(((TypeMemberPointer *)type)->ty1));
            add_serialized_bucket_entry(memberPointerOffset + offsetof(TypeMemberPointer, ty2),
                                        write_type(((TypeMemberPointer *)type)->ty2));
            return memberPointerOffset;
        }
        case TYPETEMPLATE: {
            TypeTemplDep *templateType = (TypeTemplDep *)type;
            return write_templdep(templateType);
        }
        case TYPECLASS: {
            TypeClass *classType = (TypeClass *)type;
            UInt32 classPatch = write_typeclass(classType);
            return classPatch;
        }
        case TYPEVOID:
        case TYPETEMPLDEPEXPR:
        default:
            CError_FATAL(ASSERT_LINE(2691, 2796, 2812));
            return 0;
    }
}

SInt32 serialize_cpsi_list(ExceptionAction *item)
{
    SInt32 first;
    SInt32 current;
    SInt32 next;
    SInt32 objects;
    int i;

    first = current = CPrec_AlignedPosition();
    while (1) {
        CPrec_AppendData(item, 0x1e);
        switch (item->kind) {
            case EAT_DESTROYLOCAL:
                add_serialized_bucket_entry(current + offsetof(ExceptionAction, data.local.dtor),
                                            write_object(item->data.local.dtor));
                break;
            case EAT_DESTROYLOCALCOND:
                add_serialized_bucket_entry(current + offsetof(ExceptionAction, data.local_cond.dtor),
                                            write_object(item->data.local_cond.dtor));
                break;
            case EAT_DESTROYLOCALOFFSET:
                add_serialized_bucket_entry(current + offsetof(ExceptionAction, data.local.dtor),
                                            write_object(item->data.local.dtor));
                break;
            case EAT_DESTROYLOCALPOINTER:
                add_serialized_bucket_entry(current + offsetof(ExceptionAction, data.local.dtor),
                                            write_object(item->data.local.dtor));
                break;
            case EAT_DESTROYLOCALARRAY:
                add_serialized_bucket_entry(current + offsetof(ExceptionAction, data.local.dtor),
                                            write_object(item->data.local.dtor));
                break;
            case 6:
                break;
            case EAT_DESTROYMEMBER:
            case EAT_DESTROYBASE:
                add_serialized_bucket_entry(current + offsetof(ExceptionAction, data.local.dtor),
                                            write_object(item->data.local.dtor));
                break;
            case EAT_DESTROYMEMBERCOND:
                add_serialized_bucket_entry(current + offsetof(ExceptionAction, data.local_cond.dtor),
                                            write_object(item->data.local_cond.dtor));
                break;
            case EAT_DESTROYMEMBERARRAY:
                add_serialized_bucket_entry(current + offsetof(ExceptionAction, data.local.dtor),
                                            write_object(item->data.local.dtor));
                break;
            case EAT_DELETEPOINTER:
            case EAT_DELETELOCALPOINTER:
                add_serialized_bucket_entry(current + offsetof(ExceptionAction, data.local.dtor),
                                            write_object(item->data.local.dtor));
                break;
            case EAT_DELETEPOINTERCOND:
                add_serialized_bucket_entry(current + offsetof(ExceptionAction, data.local.dtor),
                                            write_object(item->data.local.dtor));
                break;
            case EAT_CATCHBLOCK:
                if (item->data.catch_block.typeInfo) {
                    add_serialized_bucket_entry(current + offsetof(ExceptionAction, data.catch_block.typeInfo),
                                                write_object(item->data.catch_block.typeInfo));
                    add_serialized_bucket_entry(current + offsetof(ExceptionAction, data.catch_block.exceptionType),
                                                (SInt32)write_type(item->data.catch_block.exceptionType));
                }
                break;
            case EAT_ACTIVECATCHBLOCK:
                break;
            case EAT_SPECIFICATION:
                if (item->data.specification.ids) {
                    add_serialized_bucket_entry(current + offsetof(ExceptionAction, data.specification.ids),
                                                objects = CPrec_AlignedPosition());
                    CPrec_AppendData(item->data.specification.ids, item->data.specification.count * sizeof(Object *));
                    for (i = 0; i < item->data.specification.count; i++)
                        add_serialized_bucket_entry(objects + i * sizeof(Object *),
                                                    write_object(item->data.specification.ids[i]));
                }
                break;
            case EAT_TERMINATE:
                break;
            default:
                CError_FATAL(ASSERT_LINE(2800, 2905, 2921));
                break;
        }
        if (!item->next)
            break;
        add_serialized_bucket_entry(current + offsetof(ExceptionAction, next), next = CPrec_AlignedPosition());
        current = next;
        item = item->next;
    }
    return first;
}

unsigned int write_member_func_ref(EMemberInfo *entry)
{
    SInt32 offset;

    CError_FATAL(ASSERT_LINE(2848, 2953, 2969));
    if (data_00581c28) {
        while (prec_position & 3) {
            AppendGListByte(&precompiled_buffer, 0);
            prec_position += 1;
        }
    }
    offset = prec_position;
    if (data_00581c28)
        AppendGListData(&precompiled_buffer, entry, sizeof(*entry));
    prec_position += sizeof(*entry);
    if (entry->path)
        add_serialized_bucket_entry(offset, write_bclass_list(entry->path));
    if (entry->expr)
        add_serialized_bucket_entry(offset + 4, write_enode(entry->expr));
    if (entry->templargs)
        CError_FATAL(ASSERT_LINE(2863, 2968, 2984));
    add_serialized_bucket_entry(offset + 8, write_namespace_object_list(entry->list));
    return offset;
}

SInt32 write_enode(ENode *node)
{
    SInt32 listOffset;
    SInt32 firstOffset;
    SInt32 nextOffset;
    ENodeList *list;
    HashNameNode *templateName;
    HashNameNode *name;
    char *stringData;
    SInt32 stringSize;
    SInt32 offset;

    if (node->type == ETEMPLDEP && node->data.templdep.subtype == TDE_SOURCEREF)
        node->data.objlist.templargs = NULL;

    offset = CPrec_AlignedPosition();
    CPrec_AppendData(node, sizeof(*node));
    add_serialized_bucket_entry(offset + offsetof(ENode, rtype), write_type(node->rtype));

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
            add_serialized_bucket_entry(offset + offsetof(ENode, data.monadic), write_enode(node->data.monadic));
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
            add_serialized_bucket_entry(offset + offsetof(ENode, data.diadic.left),
                                        write_enode(node->data.diadic.left));
            add_serialized_bucket_entry(offset + offsetof(ENode, data.diadic.right),
                                        write_enode(node->data.diadic.right));
            break;
        case ECOND:
            add_serialized_bucket_entry(offset + offsetof(ENode, data.cond.cond), write_enode(node->data.cond.cond));
            add_serialized_bucket_entry(offset + offsetof(ENode, data.cond.expr1), write_enode(node->data.cond.expr1));
            add_serialized_bucket_entry(offset + offsetof(ENode, data.cond.expr2), write_enode(node->data.cond.expr2));
            break;
        case ESTRINGCONST:
            stringSize = node->data.string.size;
            stringData = node->data.string.data;
            listOffset = CPrec_AlignedPosition();
            CPrec_AppendData(stringData, stringSize);
            add_serialized_bucket_entry(offset + offsetof(ENode, data.string.data), listOffset);
            break;
        case EOBJREF:
            add_serialized_bucket_entry(offset + offsetof(ENode, data.objref), write_object(node->data.objref));
            break;
        case EOBJLIST:
            add_serialized_bucket_entry(offset + offsetof(ENode, data.objlist.list),
                                        write_namespace_object_list(node->data.objlist.list));
            CError_ASSERT(ASSERT_LINE(2938, 3043, 3059), node->data.objlist.templargs == 0);
            if ((name = node->data.objlist.name) != NULL) {
                name->id = 1;
                patch_object_reference(offset + offsetof(ENode, data.objlist.name), name);
            }
            break;
        case EMFPOINTER:
            add_serialized_bucket_entry(offset + offsetof(ENode, data.diadic.left),
                                        write_enode(node->data.diadic.left));
            add_serialized_bucket_entry(offset + offsetof(ENode, data.diadic.right),
                                        write_enode(node->data.diadic.right));
            break;
        case ENULLCHECK:
            add_serialized_bucket_entry(offset + offsetof(ENode, data.diadic.left),
                                        write_enode(node->data.diadic.left));
            add_serialized_bucket_entry(offset + offsetof(ENode, data.diadic.right),
                                        write_enode(node->data.diadic.right));
            break;
        case ETEMP:
            add_serialized_bucket_entry(offset + offsetof(ENode, data.temp.type), write_type(node->data.temp.type));
            break;
        case EFUNCCALL:
        case EFUNCCALLP:
            add_serialized_bucket_entry(offset + offsetof(ENode, data.funccall.funcref),
                                        write_enode(node->data.funccall.funcref));
            add_serialized_bucket_entry(offset + offsetof(ENode, data.funccall.functype),
                                        write_type((Type *)node->data.funccall.functype));
            if ((list = node->data.funccall.args) != NULL) {
                firstOffset = listOffset = CPrec_AlignedPosition();
                for (;;) {
                    CPrec_AppendData(list, sizeof(*list));
                    add_serialized_bucket_entry(listOffset + offsetof(ENodeList, node), write_enode(list->node));
                    if (list->next == NULL)
                        break;
                    nextOffset = CPrec_AlignedPosition();
                    add_serialized_bucket_entry(listOffset + offsetof(ENodeList, next), nextOffset);
                    listOffset = nextOffset;
                    list = list->next;
                }
                add_serialized_bucket_entry(offset + offsetof(ENode, data.funccall.args), firstOffset);
            }
            break;
        case EMEMBER:
            add_serialized_bucket_entry(offset + offsetof(ENode, data.emember),
                                        write_member_func_ref(node->data.emember));
            break;
        case ETEMPLDEP:
            switch (node->data.templdep.subtype) {
                case TDE_SIZEOF:
#if VERSION >= VERSION_GC_1_3
                case TDE_ALIGNOF:
#endif
                    add_serialized_bucket_entry(offset + offsetof(ENode, data.templdep.u.typeexpr.type),
                                                write_type(node->data.templdep.u.typeexpr.type));
                    break;
                case TDE_CAST:
                    if ((list = node->data.templdep.u.cast.args) != NULL) {
                        SInt32 entryOffset, followingOffset, firstEntryOffset;
                        firstEntryOffset = entryOffset = CPrec_AlignedPosition();
                        for (;;) {
                            CPrec_AppendData(list, sizeof(*list));
                            add_serialized_bucket_entry(entryOffset + offsetof(ENodeList, node),
                                                        write_enode(list->node));
                            if (list->next == NULL)
                                break;
                            followingOffset = CPrec_AlignedPosition();
                            add_serialized_bucket_entry(entryOffset + offsetof(ENodeList, next), followingOffset);
                            entryOffset = followingOffset;
                            list = list->next;
                        }
                        add_serialized_bucket_entry(offset + offsetof(ENode, data.templdep.u.cast.args),
                                                    firstEntryOffset);
                    }
                    add_serialized_bucket_entry(offset + offsetof(ENode, data.templdep.u.cast.type),
                                                write_type(node->data.templdep.u.cast.type));
                    break;
                case TDE_QUALNAME:
                    templateName = node->data.templdep.u.qual.name;
                    templateName->id = 1;
                    patch_object_reference(offset + offsetof(ENode, data.templdep.u.qual.name), templateName);
                    add_serialized_bucket_entry(offset + offsetof(ENode, data.templdep.u.qual.type),
                                                write_type(TYPE(node->data.templdep.u.qual.type)));
                    break;
                case TDE_OBJ:
                    add_serialized_bucket_entry(offset + offsetof(ENode, data.templdep.u.obj),
                                                write_object(node->data.templdep.u.obj));
                    break;
                case TDE_SOURCEREF:
                    add_serialized_bucket_entry(offset + offsetof(ENode, data.templdep.u.sourceref.expr),
                                                write_enode(node->data.templdep.u.sourceref.expr));
                    break;
#if VERSION >= VERSION_GC_1_3
                case TDE_ADDRESS_OF:
                    add_serialized_bucket_entry(offset + offsetof(ENode, data.templdep.u.monadic),
                                                write_enode(node->data.templdep.u.monadic));
                    break;
#endif
                case 0:
                    break;
                default:
                    CError_FATAL(ASSERT_LINE(3025, 3136, 3152));
                    break;
            }
            break;
        case EINTCONST:
        case EFLOATCONST:
        case EPRECOMP:
        case EARGOBJ:
        case ELOCOBJ:
        case ELABEL:
        case EINSTRUCTION:
        case EVECTOR128CONST:
            break;
        default:
            CError_FATAL(ASSERT_LINE(3031, 3142, 3158));
            break;
    }
    return offset;
}

#pragma auto_inline off
unsigned int write_precompiled_expression_record(InlineSwitchData *record)
{
    SInt32 offset;
    SInt32 size;
    offset = CPrec_AlignedPosition();
    size = sizeof(InlineSwitchData) + (record->caseCount - 1) * sizeof(CIBEntry);
    if (data_00581c28)
        AppendGListData(&precompiled_buffer, record, size);
    prec_position += size;
    add_serialized_bucket_entry(offset + offsetof(InlineSwitchData, expression), write_enode(record->expression));
    add_serialized_bucket_entry(offset + offsetof(InlineSwitchData, valueType), write_type(record->valueType));
    return offset;
}
#pragma auto_inline reset

static inline UInt32 write_inline_asm(ParsedAsmInstruction *table, SInt32 size)
{
    UInt32 tableOffset;
    SInt32 entryIndex;
    SInt32 entryOffset;
    Object *object;

    tableOffset = align_counter_with_zero_padding();
    if (data_00581c28 != 0) {
        AppendGListData(&precompiled_buffer, table, size);
    }
    prec_position += size;
    entryIndex = 0;
    for (;;) {
        object = InlineAsm_GetObjectByIndex(table, entryIndex, &entryOffset);
        if (object == NULL) {
            break;
        }
        add_serialized_bucket_entry(tableOffset + entryOffset, write_object(object));
        entryIndex++;
    }
    return tableOffset;
}

UInt32 write_prec_recs(IStmtRec *recs, SInt16 count)
{
    UInt32 recordOffset;
    SInt16 index;
    UInt32 start;
#if VERSION < VERSION_GC_1_3
    SInt32 entryOffset;
#endif

#if VERSION >= VERSION_GC_1_3
    for (index = 0; index < count; index++) {
        recs[index].sourcefilepath = NULL;
        recs[index].sourceoffset = -1;
    }
#endif
    start = recordOffset = align_counter_with_zero_padding();
    if (data_00581c28 != 0) {
        AppendGListData(&precompiled_buffer, recs, count * sizeof(*recs));
    }
    prec_position += count * sizeof(*recs);
    for (index = 0; index < count; index++) {
#if VERSION >= VERSION_GC_2_7
        if (recs->sourcefilepath != NULL)
            CPrec_NamePatch((void *)(recordOffset + offsetof(IStmtRec, sourcefilepath)), recs->sourcefilepath);
#endif
        if (recs->exceptionActions != NULL) {
            add_serialized_bucket_entry(recordOffset + offsetof(IStmtRec, exceptionActions),
                                        serialize_cpsi_list(recs->exceptionActions));
        }
        switch (recs->type) {
            case 1:
            case 2:
            case 3:
                break;
            case 4:
            case 8:
            case 12:
            case 13:
            case 14:
                if (recs->data.operand != NULL) {
                    add_serialized_bucket_entry(recordOffset + offsetof(IStmtRec, data),
                                                write_enode(recs->data.operand));
                }
                break;
            case 6:
            case 7:
                add_serialized_bucket_entry(recordOffset + offsetof(IStmtRec, data), write_enode(recs->data.operand));
                break;
            case 5:
                add_serialized_bucket_entry(recordOffset + offsetof(IStmtRec, data),
                                            write_precompiled_expression_record(recs->data.switchInfo));
                break;
            case 16:
#if VERSION >= VERSION_GC_1_3
                add_serialized_bucket_entry(recordOffset + offsetof(IStmtRec, data),
                                            write_inline_asm(recs->data.assembly, recs->secondaryOperand.assemblyData));
#else
            {
                UInt32 tableSize = recs->secondaryOperand.assemblyData;
                ParsedAsmInstruction *table = recs->data.assembly;
                UInt32 tableOffset;
                SInt32 entryIndex;
                Object *object;

                tableOffset = align_counter_with_zero_padding();
                if (data_00581c28 != 0) {
                    AppendGListData(&precompiled_buffer, table, tableSize);
                }
                prec_position += tableSize;
                entryIndex = 0;
                for (;;) {
                    object = InlineAsm_GetObjectByIndex(table, entryIndex, &entryOffset);
                    if (object == NULL) {
                        break;
                    }
                    add_serialized_bucket_entry(tableOffset + entryOffset, write_object(object));
                    entryIndex++;
                }
                add_serialized_bucket_entry(recordOffset + offsetof(IStmtRec, data), tableOffset);
            }
#endif
                break;
            default:
                CError_FATAL(ASSERT_LINE(3141, 3261, 3328));
                break;
        }
        recordOffset += sizeof(*recs);
        recs++;
    }
    return start;
}

#pragma auto_inline off
unsigned int serialize_reference_type_entries(CInlineVar *vars, short count)
{
    SInt32 first;
    SInt32 current;
    short i;

    first = current = CPrec_AlignedPosition();
    CPrec_AppendData(vars, sizeof(CInlineVar) * count);
    for (i = 0; i < count; i++) {
        CPrec_NamePatch((void *)(current + offsetof(CInlineVar, name)), vars->name);
        add_serialized_bucket_entry(current + offsetof(CInlineVar, type), write_type(vars->type));
        current += sizeof(CInlineVar);
        vars++;
    }
    return first;
}
#pragma auto_inline reset

SInt32 serialize_cprec_rec(CInlineInfo *record)
{
    SInt32 base;

    memclrw(&record->fileinfo, sizeof(record->fileinfo));
    record->f1c = 0;
    record->tokenoffset = 0;
#if VERSION >= VERSION_GC_1_3
    record->sourcefilepath = NULL;
#endif
    record->tokenline = 0;

    if (data_00581c28 != 0) {
        for (; (prec_position & 3) != 0; prec_position++) {
            AppendGListByte(&precompiled_buffer, 0);
        }
    }

    base = prec_position;
    if (data_00581c28 != 0) {
        AppendGListData(&precompiled_buffer, record, sizeof(*record));
    }
    prec_position += sizeof(*record);

    if (record->nargs != 0) {
        add_serialized_bucket_entry(base + 2, serialize_reference_type_entries(record->arginfo, record->nargs));
    }
    if (record->nlocals != 0) {
        add_serialized_bucket_entry(base + 8, serialize_reference_type_entries(record->localinfo, record->nlocals));
    }
    if (record->nstmts != 0) {
        add_serialized_bucket_entry(base + 0xe, write_prec_recs((IStmtRec *)record->stmtinfo, record->nstmts));
    }
    return base;
}

SInt32 write_enum_const(ObjEnumConst *enumConst)
{
    CPrecWrittenEntry *entry;
    SInt32 result;
    SInt32 pos;
    SInt32 next;
    SInt32 value;

    if ((entry = find(enumConst)) != NULL)
        return (SInt32)entry->image_position;
    addpatch(enumConst, result = pos = CPrec_AlignedPosition());
    for (;;) {
        append_enum_const(enumConst);
        if (data_00581c28) {
            if (enumConst->access == 255)
                CError_FATAL(ASSERT_LINE(3228, 3349, 3416));
            enumConst->access = 255;
        }
        CPrec_NamePatch((void *)(pos + offsetof(ObjEnumConst, name)), enumConst->name);
        add_serialized_bucket_entry(pos + offsetof(ObjEnumConst, type), write_type(enumConst->type));
        if (!enumConst->next)
            break;
        if ((entry = find(enumConst->next)) != NULL) {
            add_serialized_bucket_entry(pos + offsetof(ObjEnumConst, next), (SInt32)entry->image_position);
            break;
        }
        next = CPrec_AlignedPosition();
        value = next;
        add_serialized_bucket_entry(pos + offsetof(ObjEnumConst, next), next);
        pos = next;
        enumConst = enumConst->next;
        addpatch(enumConst, value);
    }
    return result;
}

#pragma auto_inline off
ObjType *write_objtype(ObjType *x)
{
    CPrecWrittenEntry *e;
    SInt32 position;

    if ((e = find(x)))
        return e->image_position;
    addpatch(x, position = CPrec_AlignedPosition());
    CPrec_AppendData(x, 10);
    add_serialized_bucket_entry(position + offsetof(ObjType, type), write_type(x->type));
    return (ObjType *)position;
}
#pragma auto_inline reset

#pragma auto_inline off
ObjType *append_objtype_image(ObjType *x)
{
    CPrecWrittenEntry *e;
    SInt32 position;

    if ((e = find(x)))
        return e->image_position;
    addpatch(x, position = CPrec_AlignedPosition());
    CPrec_AppendData(x, 6);
    add_serialized_bucket_entry(position + offsetof(ObjType, type), write_type(x->type));
    return (ObjType *)position;
}
#pragma auto_inline reset

SInt32 serialize_membervars(ObjMemberVar *object)
{
    ObjectOffsetEntry *entry;
    SInt32 first;
    SInt32 current;
    SInt32 next;

    if ((entry = CPrec_FindIntHash(object)))
        return entry->offset;

    CPrec_AddIntHash(object, first = current = CPrec_AlignedPosition());
    while (1) {
        if (object->has_path) {
            CPrec_AppendData(object, sizeof(ObjMemberVarPath));
            if (((ObjMemberVarPath *)object)->path)
                add_serialized_bucket_entry(current + offsetof(ObjMemberVarPath, path),
                                            write_bclass_list(((ObjMemberVarPath *)object)->path));
        } else {
            CPrec_AppendData(object, sizeof(ObjMemberVar));
        }
        if (object->name)
            CPrec_NamePatch((void *)(current + offsetof(ObjMemberVar, name)), object->name);
        add_serialized_bucket_entry(current + offsetof(ObjMemberVar, type), write_type(object->type));
        if (!object->next)
            break;
        if ((entry = CPrec_FindIntHash(object->next))) {
            add_serialized_bucket_entry(current + offsetof(ObjMemberVar, next), entry->offset);
            break;
        }
        next = CPrec_AlignedPosition();
        add_serialized_bucket_entry(current + offsetof(ObjMemberVar, next), next);
        current = next;
        object = object->next;
        CPrec_AddIntHash(object, current);
    }
    return first;
}

static UInt32 hash_pointer(void *pv)
{
    CPrecBytes b;
    b.value = (SInt32)pv;
    return ((UInt32)pv + b.bytes[0] + b.bytes[1] + b.bytes[2] + b.bytes[3]) & 0x3fff;
}

static CPrecWrittenEntry *find_written_entry(Object *x)
{
    CPrecWrittenEntry *e;
    for (e = written_entry_buckets[hash_pointer(x)]; e != NULL; e = e->next) {
        if (e->object == x)
            return e;
    }
    return NULL;
}

static UInt32 CPrec_HashNew(void *p)
{
    return hash_pointer(p);
}

UInt32 write_object(Object *obj)
{
    CPrecWrittenEntry *entry;
    SInt32 offset;
    HashNameNode *name;

    if (fn_0041b910(compiler_plugin_cu.context) != 0)
        CError_Longjmp();

    if ((entry = find_written_entry(obj)) != NULL)
        return (UInt32)entry->image_position;

    {
        UInt32 value;
        CPrecWrittenEntry **bucket;
        CPrecWrittenEntry *entry;
        value = offset = CPrec_AlignedPosition();
        bucket = &written_entry_buckets[CPrec_HashNew(obj)];
        entry = (CPrecWrittenEntry *)lalloc(sizeof(CPrecWrittenEntry));
        entry->object = obj;
        entry->image_position = (void *)value;
        entry->next = *bucket;
        *bucket = entry;
    }

    obj->dwarfLinks.toc = NULL;
    obj->debugInfo.symbol = NULL;

    if ((obj->qual & Q_IS_TEMPLATED) != 0 && obj->datatype != DALIAS) {
        CPrec_AppendData(obj, sizeof(ObjectTemplated));
        add_serialized_bucket_entry(offset + offsetof(ObjectTemplated, parent),
                                    write_object(((ObjectTemplated *)obj)->parent));
    } else
        CPrec_AppendData(obj, sizeof(Object));

    if (obj->nspace != NULL)
        add_serialized_bucket_entry(offset + offsetof(Object, nspace), get_namespace_patch(obj->nspace));

    if ((name = obj->name) != NULL)
        CPrec_NamePatch((void *)(offset + offsetof(Object, name)), name);

    add_serialized_bucket_entry(offset + offsetof(Object, type), write_type(obj->type));

    switch (obj->datatype) {
        case DLOCAL:
            CError_FATAL(ASSERT_LINE(3459, 3580, 3647));
            break;
        case DFUNC:
        case DVFUNC: {
            Type *type;
            DefArgCtorInfo *defarg;
            if ((type = obj->type)->type == TYPEFUNC && (((TypeFunc *)type)->flags & FUNC_IS_TEMPL) != 0)
                add_serialized_bucket_entry(offset + offsetof(Object, u.templateFunction),
                                            (SInt32)write_template_function(obj->u.templateFunction));
            else if ((obj->qual & Q_INLINE) != 0 && obj->u.func.u != NULL)
                add_serialized_bucket_entry(offset + offsetof(Object, u.func.u),
                                            serialize_cprec_rec((CInlineInfo *)obj->u.func.u));
            if ((defarg = obj->u.func.defargdata) != NULL) {
#if VERSION >= VERSION_GC_1_3
                SInt32 defargOffset = CPrec_AlignedPosition();
                CPrec_AppendData(defarg, sizeof(*defarg));
#else
                UInt32 defargOffset = align_to_four_byte_boundary();
                fn_004e0010(defarg, sizeof(*defarg));
#endif
                add_serialized_bucket_entry(defargOffset + offsetof(DefArgCtorInfo, default_func),
                                            write_object(defarg->default_func));
                add_serialized_bucket_entry(defargOffset + offsetof(DefArgCtorInfo, default_arg),
                                            write_enode(defarg->default_arg));
                add_serialized_bucket_entry(offset + offsetof(Object, u.func.defargdata), defargOffset);
            }
            if ((name = obj->u.func.linkname) != NULL)
                CPrec_NamePatch((void *)(offset + offsetof(Object, u.func.linkname)), name);
#if VERSION >= VERSION_GC_1_3
            if (obj->u.func.inst != NULL)
                add_serialized_bucket_entry(offset + offsetof(Object, u.func.inst),
                                            (SInt32)write_templ_func_instances(obj->u.func.inst));
#endif
            break;
        }
        case DDATA: {
            if (obj->u.data.info != NULL)
                CError_FATAL(ASSERT_LINE(3494, 3622, 3689));
            if ((obj->qual & Q_INLINE_DATA) != 0) {
                switch ((SInt8)obj->type->type) {
                    case TYPEFLOAT:
                        CPrec_Float(obj, offset);
                        break;
                    case TYPEINT:
                    case TYPEENUM:
                    case TYPEPOINTER:
                        break;
                    default:
                        CError_FATAL(ASSERT_LINE(3510, 3638, 3705));
                }
            }
            if ((name = obj->u.data.linkname) != NULL)
                CPrec_NamePatch((void *)(offset + offsetof(Object, u.data.linkname)), name);
            break;
        }
        case DINLINEFUNC: {
            unsigned char *data;
            SInt32 size;
            UInt32 dataOffset;
            SInt32 current, first;
            InlineXRef *xref;
            size = obj->u.ifunc.size;
            data = obj->u.ifunc.data;
            dataOffset = CPrec_AlignedPosition();
            CPrec_AppendData(data, size);
            add_serialized_bucket_entry(offset + offsetof(Object, u.ifunc.data), dataOffset);
            if ((xref = obj->u.ifunc.xrefs) != NULL) {
                SInt32 next;
                CPrec_AlignedPosition();
                first = current = prec_position;
                for (;;) {
                    UInt32 xrefSize;
                    xrefSize = (UInt32)(xref->numxrefs - 1) * sizeof(xref->xref[0]) + sizeof(*xref);
                    CPrec_AppendData(xref, (SInt32)xrefSize);
                    add_serialized_bucket_entry(current + offsetof(InlineXRef, object), write_object(xref->object));
                    if (xref->next == NULL)
                        break;
                    next = CPrec_AlignedPosition();
                    add_serialized_bucket_entry(current + offsetof(InlineXRef, next), next);
                    current = next;
                    xref = xref->next;
                }
                add_serialized_bucket_entry(offset + offsetof(Object, u.ifunc.xrefs), first);
            }
            break;
        }
        case DALIAS:
            add_serialized_bucket_entry(offset + offsetof(Object, u.alias.object), write_object(obj->u.alias.object));
            if (obj->u.alias.member != NULL)
                add_serialized_bucket_entry(offset + offsetof(Object, u.alias.member),
                                            write_bclass_list(obj->u.alias.member));
            break;
        case DABSOLUTE:
            break;
        default:
            CError_FATAL(ASSERT_LINE(3549, 3677, 3744));
    }

    if (data_00581c28 != 0)
        obj->datatype = 0xff;

    return offset;
}

static ObjNameSpace *CPrec_GetObjNameSpacePatch(ObjNameSpace *obj)
{
    CPrecWrittenEntry *e;
    ObjNameSpace *p;

    if ((e = find(obj)))
        return e->image_position;
    addpatch(obj, (UInt32)(p = CPrec_AppendAlign()));
    CPrec_AppendData(obj, 6);
    add_serialized_bucket_entry((SInt32)(&p->nspace), get_namespace_patch(obj->nspace));
    return p;
}

SInt32 dispatch_obj_by_otype(ObjBase *obj)
{
    switch (obj->otype) {
        default:
            CError_FATAL(ASSERT_LINE(3566, 3694, 3761));
        case OT_ENUMCONST: {
            ObjEnumConst *enumobj = (ObjEnumConst *)obj;
            return write_enum_const(enumobj);
        }
        case OT_TYPE:
            return (SInt32)write_objtype((ObjType *)obj);
        case OT_TYPETAG:
            return (SInt32)append_objtype_image((ObjType *)obj);
        case OT_NAMESPACE:
            return (SInt32)CPrec_GetObjNameSpacePatch((ObjNameSpace *)obj);
        case OT_MEMBERVAR: {
            ObjMemberVar *member = (ObjMemberVar *)obj;
            return serialize_membervars(member);
        }
        case OT_OBJECT:
            return write_object((Object *)obj);
    }
}

SInt32 write_namespace_object_list(NameSpaceObjectList *x)
{
    CPrecWrittenEntry *e;
    SInt32 first;
    SInt32 current;
    SInt32 next;
    SInt32 value;
    SInt32 tmp;

    if ((e = find(x)))
        return (SInt32)e->image_position;
    addpatch(x, first = current = CPrec_AlignedPosition());
    while (1) {
        CPrec_AppendData(x, sizeof(NameSpaceObjectList));
        add_serialized_bucket_entry(current + offsetof(NameSpaceObjectList, object), dispatch_obj_by_otype(x->object));
        if (!x->next)
            break;
        if ((e = find(x->next))) {
            add_serialized_bucket_entry(current + offsetof(NameSpaceObjectList, next), (SInt32)e->image_position);
            break;
        }
        value = next = (SInt32)CPrec_AppendAlign();
        add_serialized_bucket_entry(current + offsetof(NameSpaceObjectList, next), tmp = next);
        current = next;
        x = x->next;
        addpatch(x, value);
    }
    return first;
}

SInt32 write_namespace_name(NameSpaceName *namespaceName, Boolean allowFlush)
{
    CPrecWrittenEntry *entry;
    SInt32 currentPosition, firstPosition, nextPosition, patchPosition;

    if ((entry = find(namespaceName)) != NULL)
        return (SInt32)entry->image_position;
    firstPosition = currentPosition = CPrec_AlignedPosition();
    addpatch(namespaceName, patchPosition = currentPosition);
    for (;;) {
        CPrec_AppendData(namespaceName, sizeof(NameSpaceName));
        CPrec_NamePatch((void *)(currentPosition + offsetof(NameSpaceName, name)), namespaceName->name);
        add_serialized_bucket_entry(currentPosition + offsetof(NameSpaceName, first.object),
                                    dispatch_obj_by_otype(namespaceName->first.object));
        if (namespaceName->first.next)
            add_serialized_bucket_entry(currentPosition + offsetof(NameSpaceName, first.next),
                                        write_namespace_object_list(namespaceName->first.next));
        if (!namespaceName->next)
            break;
        if ((entry = find(namespaceName->next)) != NULL) {
            add_serialized_bucket_entry(currentPosition + offsetof(NameSpaceName, next), (SInt32)entry->image_position);
            break;
        }
        patchPosition = nextPosition = CPrec_AlignedPosition();
        add_serialized_bucket_entry(currentPosition + offsetof(NameSpaceName, next), patchPosition = nextPosition);
        currentPosition = nextPosition;
        namespaceName = namespaceName->next;
        addpatch(namespaceName, patchPosition);
        if (allowFlush && data_00581c28 && checkflush())
            break;
    }
    return firstPosition;
}

static SInt32 CPrec_GetNSUsingPatch(NameSpaceList *u)
{
    SInt32 first;
    SInt32 current;
    SInt32 next;

    first = current = CPrec_AlignedPosition();
    while (1) {
        CPrec_AppendData(u, sizeof(NameSpaceList));
        add_serialized_bucket_entry(current + offsetof(NameSpaceList, nspace), get_namespace_patch(u->nspace));
        if (!u->next)
            break;
        add_serialized_bucket_entry(current + offsetof(NameSpaceList, next), next = CPrec_AlignedPosition());
        current = next;
        u = u->next;
    }
    return first;
}
SInt32 get_namespace_patch(NameSpace *nspace)
{
    SInt32 image;
    CPrecWrittenEntry *entry;
    SInt32 hashtable;
    SInt32 i;

    if ((entry = find(nspace)))
        return (SInt32)entry->image_position;
    addpatch(nspace, image = CPrec_AlignedPosition());
    CPrec_AppendData(nspace, sizeof(NameSpace));
    if (nspace->parent)
        add_serialized_bucket_entry(image + offsetof(NameSpace, parent), get_namespace_patch(nspace->parent));
    if (nspace->name)
        CPrec_NamePatch((void *)(image + offsetof(NameSpace, name)), nspace->name);
    if (nspace->usings)
        add_serialized_bucket_entry(image + offsetof(NameSpace, usings), CPrec_GetNSUsingPatch(nspace->usings));
    if (nspace->theclass)
        add_serialized_bucket_entry(image + offsetof(NameSpace, theclass), write_type((Type *)nspace->theclass));
    if (nspace->is_hash) {
        hashtable = CPrec_AlignedPosition();
        add_serialized_bucket_entry(image + offsetof(NameSpace, data.hash), hashtable);
        CPrec_AppendData(nspace->data.hash, 0x400 * sizeof(NameSpaceName *));
        for (i = 0; i < 0x400; i++) {
            if (nspace->data.hash[i])
                add_serialized_bucket_entry(hashtable + i * sizeof(NameSpaceName *),
                                            write_namespace_name(nspace->data.hash[i], 0));
        }
    } else if (nspace->data.list) {
        add_serialized_bucket_entry(image + offsetof(NameSpace, data.list), write_namespace_name(nspace->data.list, 0));
    }
    return image;
}

void serialize_namespace_usings_and_hash(void)
{
    SInt32 usingsOffset;
    SInt32 entryOffset;
    NameSpaceList *usingEntry;
    SInt32 nextOffset;
    SInt32 bucket;
    SInt32 nameOffset;

    CError_ASSERT(ASSERT_LINE(3777, 3905, 3972), cscope_root->is_hash);

    if ((usingEntry = cscope_root->usings) != NULL) {
        if (data_00581c28) {
            while (prec_position & 3) {
                AppendGListByte(&precompiled_buffer, 0);
                prec_position++;
            }
        }
        entryOffset = prec_position;
        usingsOffset = entryOffset;
        for (;;) {
            if (data_00581c28)
                AppendGListData(&precompiled_buffer, usingEntry, sizeof(*usingEntry));
            prec_position += sizeof(*usingEntry);
            add_serialized_bucket_entry(entryOffset + offsetof(NameSpaceList, nspace),
                                        get_namespace_patch(usingEntry->nspace));
            if (usingEntry->next == NULL)
                break;
            if (data_00581c28) {
                while (prec_position & 3) {
                    AppendGListByte(&precompiled_buffer, 0);
                    prec_position++;
                }
            }
            nextOffset = prec_position;
            add_serialized_bucket_entry(entryOffset + offsetof(NameSpaceList, next), nextOffset);
            entryOffset = nextOffset;
            usingEntry = usingEntry->next;
        }
        if (data_00581c28)
            prec_header->usingsOffset = usingsOffset;
    }
    if (data_00581c28)
        prec_header->nameCount = cscope_root->names;

    for (bucket = 0; bucket < 0x400; bucket++) {
        if (cscope_root->data.hash[bucket] != NULL) {
            nameOffset = write_namespace_name(cscope_root->data.hash[bucket], 1);
            if (data_00581c28) {
                if (data_00581c26 != 0)
                    return;
                prec_header->namespaceNameOffsets[bucket] = nameOffset;
            }
        }
    }
}

unsigned int write_csomrefnode_list(struct CSOMRefNode *record)
{
    unsigned int listOffset;
    SInt32 recordOffset;
    SInt32 nextOffset;

    if (data_00581c28 != 0) {
        while ((prec_position & 3) != 0) {
            AppendGListByte(&precompiled_buffer, 0);
            prec_position += 1;
        }
    }
    recordOffset = prec_position;
    listOffset = prec_position;
    for (;;) {
        if (data_00581c28 != 0) {
            AppendGListData(&precompiled_buffer, record, 0x12);
        }
        prec_position += 0x12;
        add_serialized_bucket_entry(recordOffset + offsetof(struct CSOMRefNode, object), write_object(record->object));
        add_serialized_bucket_entry(recordOffset + offsetof(struct CSOMRefNode, theclass),
                                    write_type((Type *)record->theclass));
        if (record->next == NULL)
            break;
        if (data_00581c28 != 0) {
            while ((prec_position & 3) != 0) {
                AppendGListByte(&precompiled_buffer, 0);
                prec_position += 1;
            }
        }
        nextOffset = prec_position;
        add_serialized_bucket_entry(recordOffset + offsetof(struct CSOMRefNode, next), nextOffset);
        recordOffset = nextOffset;
        record = record->next;
    }
    return listOffset;
}

PendingBuffer *serialize_pending_buffers(PendingBuffer *item)
{
    SInt32 first;
    SInt32 current;
    OLinkList *relocation;
    SInt32 currentRelocation;
    SInt32 firstRelocation;
    SInt32 size;
    char *buffer;

    first = current = CPrec_AlignedPosition();
    while (1) {
        SInt32 next;
        CPrec_AppendData(item, sizeof(PendingBuffer));
        add_serialized_bucket_entry(current + offsetof(PendingBuffer, owner), write_object(item->owner));
        if (item->buffer) {
            char *data = item->buffer;
            size = item->owner->type->size;
            buffer = CPrec_AppendAlign();
            CPrec_AppendData(data, size);
            add_serialized_bucket_entry(current + offsetof(PendingBuffer, buffer), (SInt32)buffer);
        }
        if ((relocation = item->value)) {
            firstRelocation = currentRelocation = CPrec_AlignedPosition();
            while (1) {
                SInt32 nextRelocation;
                CPrec_AppendData(relocation, sizeof(OLinkList));
                add_serialized_bucket_entry(currentRelocation + offsetof(OLinkList, obj),
                                            write_object(relocation->obj));
                if (!relocation->next)
                    break;
                add_serialized_bucket_entry(currentRelocation + offsetof(OLinkList, next),
                                            nextRelocation = CPrec_AlignedPosition());
                currentRelocation = nextRelocation;
                relocation = relocation->next;
            }
            add_serialized_bucket_entry(current + offsetof(PendingBuffer, value), firstRelocation);
        }
        if (!item->next)
            break;
        add_serialized_bucket_entry(current + offsetof(PendingBuffer, next), next = CPrec_AlignedPosition());
        current = next;
        item = item->next;
    }
    return (PendingBuffer *)first;
}

unsigned int serialize_pending_object_class_list(struct CallbackAction *entry)
{
    SInt32 firstOffset;
    SInt32 recordOffset;
    SInt32 valueOffset;

    if (data_00581c28 != '\0') {
        while ((prec_position & 3) != 0) {
            AppendGListByte(&precompiled_buffer, 0);
            prec_position += 1;
        }
    }
    recordOffset = prec_position;
    firstOffset = prec_position;
    for (;;) {
        if (data_00581c28 != '\0') {
            AppendGListData(&precompiled_buffer, entry, sizeof(*entry));
        }
        prec_position += sizeof(*entry);
        add_serialized_bucket_entry(recordOffset + offsetof(struct CallbackAction, obj), write_object(entry->obj));
        add_serialized_bucket_entry(recordOffset + offsetof(struct CallbackAction, tclass),
                                    write_type((Type *)entry->tclass));
        if (entry->next == NULL)
            break;
        if (data_00581c28 != '\0') {
            while ((prec_position & 3) != 0) {
                AppendGListByte(&precompiled_buffer, 0);
                prec_position += 1;
            }
        }
        valueOffset = prec_position;
        add_serialized_bucket_entry(recordOffset + offsetof(struct CallbackAction, next), valueOffset);
        recordOffset = valueOffset;
        entry = entry->next;
    }
    return firstOffset;
}

UInt32 serialize_cprec_nodes(CPrecNode *info)
{
    CPrecNode *node = info;
    SInt32 nodeOffset;
    SInt32 result;
    SInt32 specializationOffset;
    SInt32 firstSpecializationOffset;
    TemplFuncInstance *specialization;
    SInt32 nextOffset;

    if (data_00581c28 != 0) {
        while ((prec_position & 3) != 0) {
            AppendGListByte(&precompiled_buffer, 0);
            prec_position++;
        }
    }
    result = nodeOffset = prec_position;
    for (;;) {
        if (node->kind == 0) {
            memclrw(&node->u.k0.location, sizeof(node->u.k0.location));
        }
        if (data_00581c28 != 0) {
            AppendGListData(&precompiled_buffer, node, sizeof(*node));
        }
        prec_position += sizeof(*node);
        add_serialized_bucket_entry(nodeOffset + 4, write_object(node->obj));
        switch (node->kind) {
            case 0:
                if (node->u.k0.tokenBuffer.firsttoken != NULL) {
                    add_serialized_bucket_entry(nodeOffset + 0x16,
                                                (SInt32)append_saved_prep_tokens(node->u.k0.tokenBuffer.firsttoken,
                                                                                 node->u.k0.tokenBuffer.tokens));
                }
                if (node->u.k0.contextClass != NULL) {
                    add_serialized_bucket_entry(nodeOffset + 0x1a, write_type((Type *)node->u.k0.contextClass));
                }
                break;
            case 1:
                add_serialized_bucket_entry(nodeOffset + 8, write_type((Type *)node->u.k1.classTemplate));
                add_serialized_bucket_entry(nodeOffset + 0xc, write_type((Type *)node->u.k1.context));
                add_serialized_bucket_entry(nodeOffset + 0x10, serialize_prec_records(node->u.k1.source));
                break;
            case 2:
                add_serialized_bucket_entry(nodeOffset + 8, (SInt32)write_template_function(node->u.k2.definition));
                specialization = node->u.k2.specialization;
                if (data_00581c28 != 0) {
                    while ((prec_position & 3) != 0) {
                        AppendGListByte(&precompiled_buffer, 0);
                        prec_position++;
                    }
                }
                firstSpecializationOffset = specializationOffset = prec_position;
                for (;;) {
                    if (data_00581c28 != 0) {
                        AppendGListData(&precompiled_buffer, specialization, sizeof(*specialization));
                    }
                    prec_position += sizeof(*specialization);
                    add_serialized_bucket_entry(specializationOffset + 4, write_object(specialization->object));
                    add_serialized_bucket_entry(specializationOffset + 8,
                                                serialize_ct_state_elems(specialization->args));
                    if (specialization->next == NULL) {
                        break;
                    }
                    if (data_00581c28 != 0) {
                        while ((prec_position & 3) != 0) {
                            AppendGListByte(&precompiled_buffer, 0);
                            prec_position++;
                        }
                    }
                    nextOffset = prec_position;
                    add_serialized_bucket_entry(specializationOffset, nextOffset);
                    specializationOffset = nextOffset;
                    specialization = specialization->next;
                }
                add_serialized_bucket_entry(nodeOffset + 0xc, firstSpecializationOffset);
                break;
            case 3:
                break;
            default:
                CError_FATAL(4045);
        }
        if (node->next == NULL) {
            break;
        }
        if (data_00581c28 != 0) {
            while ((prec_position & 3) != 0) {
                AppendGListByte(&precompiled_buffer, 0);
                prec_position++;
            }
        }
        specializationOffset = prec_position;
        add_serialized_bucket_entry(nodeOffset, specializationOffset);
        nodeOffset = specializationOffset;
        node = node->next;
    }
    return result;
}

void write_serialized_buckets(void)
{
    SerializedBucketEntry *entry;
    unsigned int value;
    int entryCount;
    int bucketIndex;

    bucketIndex = 0;
    if (0 < serialized_bucket_count) {
        do {
            entryCount = 0;
            for (entry = serialized_buckets[bucketIndex].list; entry != NULL; entry = entry->next)
                entryCount++;
            if (entryCount != 0) {
                if (data_00581c28 != '\0') {
                    AppendGListLong(&precompiled_buffer, entryCount);
                }
                prec_position += 4;
                if (data_00581c28 != '\0') {
                    AppendGListLong(&precompiled_buffer, bucketIndex);
                }
                prec_position += 4;
                for (entry = serialized_buckets[bucketIndex].list; entry != NULL; entry = entry->next) {
                    value = entry->offset;
                    if (data_00581c28 != '\0') {
                        AppendGListLong(&precompiled_buffer, value);
                    }
                    prec_position += 4;
                }
            }
            bucketIndex = bucketIndex + 1;
        } while (bucketIndex < serialized_bucket_count);
    }
    if (data_00581c28 != '\0') {
        AppendGListLong(&precompiled_buffer, 0);
    }
    prec_position += 4;
}

short encode_zero_runs(char *data, int size)
{
    char buffer[2304];
    int outputSize = 0;
    char *cursor = data;
    char *end = data + size;
    int runLength;
    int runStart;
    short result;

    for (;;) {
        do {
            if (cursor < end) {
                if (*cursor == 0) {
                    runLength = 0xe0;
                    while (*cursor == 0 && cursor < end && runLength < 0x100) {
                        runLength++;
                        cursor++;
                    }
                    buffer[outputSize] = runLength - 1;
                    outputSize++;
                } else {
                    runStart = outputSize;
                    outputSize++;
                    runLength = 0;
                    while (cursor < end && runLength < 0xe0) {
                        if (*cursor == 0 && cursor[1] == 0)
                            break;
                        buffer[outputSize] = *cursor;
                        cursor++;
                        outputSize++;
                        runLength++;
                    }
                    buffer[runStart] = runLength - 1;
                }
            }
        } while (cursor < end && outputSize <= 0x800);
        result = COS_FileWrite(precompiled_file, buffer, outputSize);
        if (result)
            return result;
        if (cursor >= end)
            break;
        outputSize = 0;
    }
    return 0;
}

static void putlong(SInt32 value)
{
    BVWord u;
    u.l = value;
    CPrec_AppendByte(u.b[3]);
    CPrec_AppendByte(u.b[2]);
    CPrec_AppendByte(u.b[1]);
    CPrec_AppendByte(u.b[0]);
}

SInt32 write_serialized_bucket_offsets(void)
{
    SerializedBucketEntry *p;
    SInt32 count;
    SInt32 value;
    SInt32 prev;
    SInt32 delta;

    precompiled_buffer.size = 0;
    p = serialized_bucket_entries;
    count = prev = 0;
    while (p != NULL) {
        CError_ASSERT(ASSERT_LINE(4207, 4339, 4406), (p->offset & 0x80000001) == 0);
        delta = p->offset - prev;
        value = p->offset;
        if (delta >= -128 && delta <= 126) {
            CPrec_AppendByte((UInt8)((delta >> 1) | 0x80));
        } else {
            putlong(value);
        }
        prev = p->offset;
        p = p->next;
        count++;
    }
    return count;
}

static SInt16 CPrec_Flush(void)
{
    if (data_00581c28 != 0) {
        SInt16 r;
        char **buffer;
        CPrec_Pad();
        flushed_size += precompiled_buffer.size;
        COS_LockHandle(precompiled_buffer.data);
        buffer = precompiled_buffer.data;
        r = encode_zero_runs(*buffer, precompiled_buffer.size);
        COS_UnlockHandle(precompiled_buffer.data);
        precompiled_buffer.size = 0;
        return r;
    }
    return 0;
}

SInt16 serialize_precompiled_data(Boolean writePositions)
{
    SInt32 blockPosition;

    freelheap();
    written_entry_buckets = (CPrecWrittenEntry **)lalloc(0x4000 * sizeof(*written_entry_buckets));
    memclrw(written_entry_buckets, 0x4000 * sizeof(*written_entry_buckets));
    data_00581c02 = (CPrecWrittenEntry **)lalloc(0x400 * sizeof(CPrecWrittenEntry *));
    memclrw(data_00581c02, 0x400 * sizeof(CPrecWrittenEntry *));
    serialized_bucket_entries = NULL;
    saved_prep_tokens = NULL;
    prec_position = 0;
    flushed_size = 0;
    data_00581c28 = writePositions;
    data_00581c26 = 0;
    build_global_pointer_entries();
    CPrec_SetupBuiltIns();

    if (data_00581c28)
        AppendGListLong(&precompiled_buffer, 0);
    prec_position += sizeof(SInt32);
    append_hash_names();
    {
        SInt16 flushResult;
        if ((flushResult = CPrec_Flush()) != 0)
            return flushResult;
    }

    serialize_macros();
    {
        SInt16 flushResult;
        if ((flushResult = CPrec_Flush()) != 0)
            return flushResult;
    }

    serialize_namespace_usings_and_hash();
    if (writePositions) {
        if (data_00581c26)
            return data_00581c26;
        {
            SInt16 flushResult;
            if ((flushResult = CPrec_Flush()) != 0)
                return flushResult;
        }
    }

    if (class_template_list) {
        blockPosition = write_type((Type *)class_template_list);
        if (writePositions)
            prec_header->classExtensionOffset = blockPosition;
        {
            SInt16 flushResult;
            if ((flushResult = CPrec_Flush()) != 0)
                return flushResult;
        }
    }

    if (templateFunctions) {
        TemplateFunction *serializedFunctions = write_template_function(templateFunctions);
        if (writePositions)
            prec_header->templateFunctionsOffset = (SInt32)serializedFunctions;
        {
            SInt16 flushResult;
            if ((flushResult = CPrec_Flush()) != 0)
                return flushResult;
        }
    }

    if (somReferences) {
        blockPosition = write_csomrefnode_list(somReferences);
        if (writePositions)
            prec_header->somReferencesOffset = blockPosition;
        {
            SInt16 flushResult;
            if ((flushResult = CPrec_Flush()) != 0)
                return flushResult;
        }
    }

    if (pending_buffers) {
        PendingBuffer *serializedBuffers = serialize_pending_buffers(pending_buffers);
        if (writePositions)
            prec_header->pendingBuffersOffset = (SInt32)serializedBuffers;
        {
            SInt16 flushResult;
            if ((flushResult = CPrec_Flush()) != 0)
                return flushResult;
        }
    }

    if (pending_object_classes) {
        blockPosition = serialize_pending_object_class_list(pending_object_classes);
        if (writePositions)
            prec_header->pendingObjectClassesOffset = blockPosition;
        {
            SInt16 flushResult;
            if ((flushResult = CPrec_Flush()) != 0)
                return flushResult;
        }
    }

    if (class_pointer_type) {
        blockPosition = write_type(class_pointer_type);
        if (writePositions)
            prec_header->classPointerTypeOffset = blockPosition;
        {
            SInt16 flushResult;
            if ((flushResult = CPrec_Flush()) != 0)
                return flushResult;
        }
    }

    if (id_type) {
        blockPosition = write_type(id_type);
        if (writePositions)
            prec_header->idTypeOffset = blockPosition;
        {
            SInt16 flushResult;
            if ((flushResult = CPrec_Flush()) != 0)
                return flushResult;
        }
    }

    if (sel_type) {
        blockPosition = write_type(sel_type);
        if (writePositions)
            prec_header->selTypeOffset = blockPosition;
        {
            SInt16 flushResult;
            if ((flushResult = CPrec_Flush()) != 0)
                return flushResult;
        }
    }

    if (selector_hash) {
        blockPosition = CPrec_WriteTable(selector_hash);
        if (writePositions)
            prec_header->selectorHashOffset = blockPosition;
        {
            SInt16 flushResult;
            if ((flushResult = CPrec_Flush()) != 0)
                return flushResult;
        }
    }

    if (class_type_entries) {
        blockPosition = write_prec_type_entries(class_type_entries);
        if (writePositions)
            prec_header->classTypeEntriesOffset = blockPosition;
        {
            SInt16 flushResult;
            if ((flushResult = CPrec_Flush()) != 0)
                return flushResult;
        }
    }

    if (data_00588064) {
        struct CRec *serializedRecords = write_crec(data_00588064);
        if (writePositions)
            prec_header->objcRecordsOffset = (SInt32)serializedRecords;
        {
            SInt16 flushResult;
            if ((flushResult = CPrec_Flush()) != 0)
                return flushResult;
        }
    }

    if (pending_functions) {
        blockPosition = CPrec_WriteList(pending_functions);
        if (writePositions)
            prec_header->pendingFunctionsOffset = blockPosition;
        {
            SInt16 flushResult;
            if ((flushResult = CPrec_Flush()) != 0)
                return flushResult;
        }
    }

    if (pendingInlineWork) {
        blockPosition = serialize_cprec_nodes(pendingInlineWork);
        if (writePositions)
            prec_header->pendingInlineWorkOffset = blockPosition;
        {
            SInt16 flushResult;
            if ((flushResult = CPrec_Flush()) != 0)
                return flushResult;
        }
    }

    return 0;
}

SInt16 write_precompiled_file(void)
{
    SInt32 position;
    char message[128];
    HashNameNode *node;
    SavedPrepTokenList *patchNode;
    SInt32 bucket;
    SInt16 error;
    SInt32 value;

    if (InitGList(&precompiled_buffer, 0x40000))
        CError_LongJump();

    CompilerGetCString(10, message);
    fn_0041b8d0(compiler_plugin_cu.context, message, "");
    CPrep_RemoveFlaggedMacros();

    bucket = 0;
    do {
        for (node = data_00587f88[bucket]; node != NULL; node = node->next)
            node->id = 0;
    } while (++bucket < 0x800);

    error = serialize_precompiled_data(0);
    if (error)
        return error;

    CompilerGetCString(11, message);
    fn_0041b8d0(compiler_plugin_cu.context, message, "");

    prec_header = galloc(0x50e8);
    memclrw(prec_header, 0x50e8);
    prec_header->magic = (SInt32)0xbeefface;
    prec_header->version = PRECOMPILED_HEADER_VERSION;
    prec_header->kind = 2;
    prec_header->flag = copts.check_header_flags;
    prec_header->cplusplus = copts.cplusplus;
    prec_header->uniqueID = CParser_GetUniqueID();
    prec_header->selectorReferenceCount = selector_reference_count;
    prec_header->objcState = data_00587f6c;
    prec_header->objcStringConstantCount = objc_string_constant_count;

    error = COS_FileWrite(precompiled_file, prec_header, 0x50e8);
    if (error)
        return error;

    position = 0x50e8;
    error = serialize_precompiled_data(1);
    if (error)
        return error;

    prec_header->fileSize = prec_position;
    prec_header->dataOffset = position;

    error = COS_FileGetPos(precompiled_file, &position);
    if (error)
        return error;

    prec_header->compressedSize = position - prec_header->dataOffset;
    prec_header->relocationCount = write_serialized_bucket_offsets();
    prec_header->relocationSize = precompiled_buffer.size;
    prec_header->relocationOffset = position;

    if (prec_header->relocationCount != 0) {
        error = COS_FileWrite(precompiled_file, *precompiled_buffer.data, precompiled_buffer.size);
        if (error)
            return error;
        position += precompiled_buffer.size;
    }

    if ((error = align_output(precompiled_file, &position)) != 0)
        return error;

    precompiled_buffer.size = 0;
    write_serialized_buckets();
    prec_header->objectPatchSize = precompiled_buffer.size;
    prec_header->objectPatchOffset = position;

    error = COS_FileWrite(precompiled_file, *precompiled_buffer.data, precompiled_buffer.size);
    if (error)
        return error;

    position += precompiled_buffer.size;

    if (saved_prep_tokens != NULL) {
        precompiled_buffer.size = 0;
        for (patchNode = saved_prep_tokens; patchNode != NULL; patchNode = patchNode->next) {
            value = (SInt32)patchNode->offset;
            if (data_00581c28)
                AppendGListLong(&precompiled_buffer, value);
            prec_position += 4;
            value = patchNode->count;
            if (data_00581c28)
                AppendGListLong(&precompiled_buffer, value);
            prec_position += 4;
        }
        if (data_00581c28)
            AppendGListLong(&precompiled_buffer, 0);
        prec_position += 4;
        prec_header->sourcePatchSize = precompiled_buffer.size;
        prec_header->sourcePatchOffset = position;
        error = COS_FileWrite(precompiled_file, *precompiled_buffer.data, precompiled_buffer.size);
        if (error)
            return error;
        position += precompiled_buffer.size;
    }

    error = COS_FileSetPos(precompiled_file, 0);
    if (error)
        return error;

    error = COS_FileWrite(precompiled_file, prec_header, 0x50e8);
    if (error)
        return error;

    return 0;
}

int CPrec_WritePrecompiledFile(void)
{
    unsigned int status;
    short messageKind;
    short error;
    struct FileProcessingInfo fileInfo;
    char message[128];
    struct StorageHandle *fileHandle;
    CPrepCU *context;

    fileInfo.info = ((CPrepCU *)cprep_cu)->mainFile;
    context = (CPrepCU *)cprep_cu;
    status = CPrep_InvokeCompilerCallback(context->context, &fileInfo, data_00587e84);
    if (status != 0) {
        return status;
    }
    messageKind = 3;
    error = COS_FileNew(&fileInfo.info, &precompiled_file, copts.precompiledHeaderCreator,
                        copts.precompiledHeaderFileTypes[0]);
    if (error == 0) {
        messageKind = 4;
        error = write_precompiled_file();
    }
    if (precompiled_file != 0) {
        COS_FileClose(precompiled_file);
        precompiled_file = 0;
    }
    if (precompiled_buffer.data != NULL) {
        FreeGList(&precompiled_buffer);
    }
    if (error != 0) {
        CompilerGetCString(messageKind, message);
        sprintf(error_message_buffer, message, error);
        context = (CPrepCU *)cprep_cu;
        CWPluginsPrivate_InvokeMessageCallback((struct DispatchObject_0041b830 *)context->context, NULL,
                                               error_message_buffer, NULL, 2, 0);
    } else {
        fileHandle = NULL;
        context = (CPrepCU *)cprep_cu;
        CWPluginsPrivate_CallFileProcessingCallback(context->context, &fileInfo, (void **)&fileHandle, 1);
    }
}

static void CPrec_ReadData(SInt32 offset, void *buffer, SInt32 size)
{
    if (COS_FileSetPos(precompiled_file, offset) != 0 || COS_FileRead(precompiled_file, buffer, size) != 0)
        CError_FatalError(ERR_ILLEGAL_DATA_PRECOMPILED_HEADER);
}

void decompress_precompiled_header(void)
{
    UInt8 *end;
    UInt8 *dst;
    UInt8 *src;
    SInt32 n;
    UInt32 size;
    UInt32 csize;

    if (data_00581c1e == NULL) {
        size = prec_header->fileSize;
        size = (size >> 7) + size + 0x40;
        dst = galloc(size);
        precompiled_header_base = dst;
        src = dst + size - prec_header->compressedSize;
        csize = prec_header->compressedSize;
        if (COS_FileSetPos(precompiled_file, prec_header->dataOffset) != 0 ||
            COS_FileRead(precompiled_file, src, csize) != 0)
            CError_FatalError(ERR_ILLEGAL_DATA_PRECOMPILED_HEADER);
    } else {
        dst = galloc(prec_header->fileSize);
        precompiled_header_base = dst;
        src = data_00581c1e + prec_header->dataOffset;
    }
    end = src + prec_header->compressedSize;
    while (src < end) {
        if ((n = *src++) >= 0xe0) {
            n -= 0xe0;
            do {
                *dst++ = 0;
            } while (--n >= 0);
        } else {
            do {
                *dst++ = *src++;
            } while (--n >= 0);
        }
    }
    if (src != end || dst != precompiled_header_base + prec_header->fileSize)
        CError_FatalError(ERR_ILLEGAL_DATA_PRECOMPILED_HEADER);
}

void apply_relocations(void)
{
    UInt8 *cursor;
    SInt32 remaining;
    SInt32 offset;
    UInt32 base;
    UInt8 *relocations;
    LongBytes decoded;

    remaining = prec_header->relocationCount;
    if (remaining != 0) {
        if (data_00581c1e == NULL) {
            relocations = lalloc(prec_header->relocationSize);
            CPrec_ReadData(prec_header->relocationOffset, relocations, prec_header->relocationSize);
        } else {
            relocations = data_00581c1e + prec_header->relocationOffset;
        }
        offset = 0;
        cursor = relocations;
        base = (UInt32)precompiled_header_base;
        do {
            if ((*cursor & 0x80) == 0) {
                decoded.b[3] = *(cursor++);
                decoded.b[2] = *(cursor++);
                decoded.b[1] = *(cursor++);
                decoded.b[0] = *(cursor++);
                offset = decoded.l;
            } else {
                offset += (SInt8)(*cursor << 1);
                cursor += 1;
            }
            *(UInt32 *)(base + offset) += base;
        } while (--remaining > 0);
        freelheap();
        relocations += prec_header->relocationSize;
        if (cursor != relocations)
            CError_FatalError(ERR_ILLEGAL_DATA_PRECOMPILED_HEADER);
    }
}

void apply_object_patches(void)
{
    SInt32 count;
    SInt32 value;
    SInt32 *p;
    union CPrecInputPointer input;
    UInt8 *base;

    if (prec_header->objectPatchSize != 0) {
        build_global_pointer_entries();
        if (data_00581c1e == NULL) {
            p = lalloc(prec_header->objectPatchSize);
            CPrec_ReadData(prec_header->objectPatchOffset, p, prec_header->objectPatchSize);
        } else {
            input.bytes = data_00581c1e + prec_header->objectPatchOffset;
            p = input.words;
        }

        base = precompiled_header_base;
        for (;;) {
            if ((count = *p++) == 0)
                break;
            value = global_pointer_entries[*p++];
            do {
                *(SInt32 *)(base + *p++) = value;
            } while (--count);
        }
    }
}

void patch_buffered_token_locations(void)
{
    TStreamElement *token;
    UInt32 index;
    UInt32 tokenCount;
    CPrepFileInfo *currentFile;
    SInt32 currentOffset;
    SInt32 *patchCursor;
    union CPrecInputPointer input;
    UInt8 *headerBase;
    SInt32 tokenOffset;

    if (prec_header->sourcePatchSize != 0) {
        CPrep_GetPosition(&currentFile, &currentOffset);

        if (data_00581c1e == NULL) {
            patchCursor = lalloc(prec_header->sourcePatchSize);
            CPrec_ReadData(prec_header->sourcePatchOffset, patchCursor, prec_header->sourcePatchSize);
        } else {
            input.bytes = data_00581c1e + prec_header->sourcePatchOffset;
            patchCursor = input.words;
        }

        headerBase = precompiled_header_base;
        for (;;) {
            if ((tokenOffset = *patchCursor++) == 0)
                break;
            token = (TStreamElement *)(headerBase + tokenOffset);
            tokenCount = *patchCursor++;
            for (index = 0; index < tokenCount; index++, token++) {
                token->tokenfile = currentFile;
                token->tokenoffset = currentOffset;
            }
        }
    }
}

void restore_macro_lists(void)
{
    int i;
    int j;
    int count;
    UInt8 *buffer;
    SInt32 *prec_table;
    Macro **table;
    Macro *macro;
    SInt32 offset;

    buffer = precompiled_header_base;
    prec_table = prec_header->macroOffsets;
    table = macro_buckets;

    i = 0;
    do {
        for (macro = *table; macro; macro = macro->next) {
            macro->name = GetHashNameNode(macro->name->name);
            count = macro->nargs & 0x7FFF;
            for (j = 1; j < count; j++)
                macro->args[j - 1] = GetHashNameNode(macro->args[j - 1]->name);
        }

        if ((offset = *prec_table)) {
            if (*table) {
                macro = (Macro *)(buffer + offset);
                while (macro->next)
                    macro = macro->next;
                macro->next = *table;
            }
            *table = (Macro *)(buffer + offset);
        }

        prec_table++;
        table++;
    } while (++i < 0x800);
}

void CPrec_LoadPrecompiledHeader(short file, UInt8 *buffer)
{
    struct CPrecHeader *header;
    SInt32 offset;
    UInt8 *base;
    SInt32 index;
    SInt32 bucket;
    HashNameNode *name;
    SInt32 *offsets;
    HashNameNode **hashEntries;
    PendingBuffer *record;

    precompiled_file = file;
    data_00581c1e = buffer;
    CPrep_RemoveFlaggedMacros();
    if (!CScope_IsEmptySymTable())
        CError_FatalError(ERR_ILLEGAL_USE_PRECOMPILED_HEADER);

    if (data_00581c1e == NULL) {
        prec_header = galloc(sizeof(struct CPrecHeader));
        header = prec_header;
        if (COS_FileSetPos(precompiled_file, 0) != 0 || COS_FileRead(precompiled_file, header, sizeof(*header)) != 0)
            CError_FatalError(ERR_ILLEGAL_DATA_PRECOMPILED_HEADER);
    } else {
        header = (struct CPrecHeader *)data_00581c1e;
        prec_header = header;
    }

    if (prec_header->magic != 0xbeefface)
        CError_FatalError(ERR_ILLEGAL_DATA_PRECOMPILED_HEADER);
    if (prec_header->version != PRECOMPILED_HEADER_VERSION)
        CError_FatalError(ERR_ILLEGAL_PRECOMPILED_HEADER_VERSION);
    if (prec_header->kind != 2)
        CError_FatalError(ERR_ILLEGAL_PRECOMPILED_HEADER_COMPILER_FLAGS_TARGET);

    copts.check_header_flags = prec_header->flag;
    copts.check_header_flags != 0;
    decompress_precompiled_header();
    apply_relocations();
    apply_object_patches();

    hashEntries = data_00587f88;
    offsets = prec_header->hashNameOffsets;
    base = precompiled_header_base;
    index = 0;
    do {
        offset = *offsets;
        if (offset != 0)
            *hashEntries = (HashNameNode *)(base + offset);
        else
            *hashEntries = NULL;
        offsets++;
        hashEntries++;
    } while (++index < 0x800);

    bucket = 0;
    do {
        name = data_00587f88[bucket];
        if (name) {
            do {
                name->id = -1;
                name = name->next;
            } while (name != NULL);
        }
    } while (++bucket < 0x800);

    restore_macro_lists();
    patch_buffered_token_locations();

    CError_ASSERT(ASSERT_LINE(4845, 4981, 5048), cscope_root->is_hash != 0);
    {
        SInt32 namespaceOffset;
        UInt8 *namespaceBase;
        SInt32 namespaceIndex;
        SInt32 *namespaceOffsets;
        NameSpaceName **namespaceEntries;

        cscope_root->names = prec_header->nameCount, namespaceEntries = cscope_root->data.hash;
        namespaceOffsets = prec_header->namespaceNameOffsets;
        namespaceBase = precompiled_header_base;
        namespaceIndex = 0;
        do {
            namespaceOffset = *namespaceOffsets;
            if (namespaceOffset != 0)
                *namespaceEntries = (NameSpaceName *)(namespaceBase + namespaceOffset);
            else
                *namespaceEntries = NULL;
            namespaceOffsets++;
            namespaceEntries++;
        } while (++namespaceIndex < 0x400);
    }

    if (!prec_header->usingsOffset)
        cscope_root->usings = NULL;
    else
        cscope_root->usings = (struct NameSpaceList *)(precompiled_header_base + prec_header->usingsOffset);

    if (!prec_header->classExtensionOffset)
        class_template_list = NULL;
    else
        class_template_list = (TemplClass *)(precompiled_header_base + prec_header->classExtensionOffset);

    if (!prec_header->templateFunctionsOffset)
        templateFunctions = NULL;
    else
        templateFunctions = (struct TemplateFunction *)(precompiled_header_base + prec_header->templateFunctionsOffset);

    if (!prec_header->somReferencesOffset)
        somReferences = NULL;
    else
        somReferences = (struct CSOMRefNode *)(precompiled_header_base + prec_header->somReferencesOffset);

    if (!prec_header->pendingBuffersOffset)
        pending_buffers = NULL;
    else
        pending_buffers = (PendingBuffer *)(precompiled_header_base + prec_header->pendingBuffersOffset);

    if (!prec_header->pendingObjectClassesOffset)
        pending_object_classes = NULL;
    else
        pending_object_classes =
            (struct CallbackAction *)(precompiled_header_base + prec_header->pendingObjectClassesOffset);

    if (!prec_header->classPointerTypeOffset)
        class_pointer_type = NULL;
    else
        class_pointer_type = (Type *)(precompiled_header_base + prec_header->classPointerTypeOffset);

    if (!prec_header->idTypeOffset)
        id_type = NULL;
    else
        id_type = (Type *)(precompiled_header_base + prec_header->idTypeOffset);

    if (!prec_header->selTypeOffset)
        sel_type = NULL;
    else
        sel_type = (Type *)(precompiled_header_base + prec_header->selTypeOffset);

    if (!prec_header->selectorHashOffset)
        selector_hash = NULL;
    else
        selector_hash = (struct HashEntry **)(precompiled_header_base + prec_header->selectorHashOffset);

    if (!prec_header->classTypeEntriesOffset)
        class_type_entries = NULL;
    else
        class_type_entries = (struct PrecTypeEntry *)(precompiled_header_base + prec_header->classTypeEntriesOffset);

    if (!prec_header->objcRecordsOffset)
        data_00588064 = NULL;
    else
        data_00588064 = (struct CRec *)(precompiled_header_base + prec_header->objcRecordsOffset);

    if (!prec_header->pendingFunctionsOffset)
        pending_functions = NULL;
    else
        pending_functions = (struct PendingFunction *)(precompiled_header_base + prec_header->pendingFunctionsOffset);

    if (!prec_header->pendingInlineWorkOffset)
        pendingInlineWork = NULL;
    else
        pendingInlineWork = (CPrecNode *)(precompiled_header_base + prec_header->pendingInlineWorkOffset);

    CParser_SetUniqueID(prec_header->uniqueID);
    selector_reference_count = prec_header->selectorReferenceCount;
    data_00587f6c = prec_header->objcState;
    objc_string_constant_count = prec_header->objcStringConstantCount;

    precompiled_file = 0;
    if (precompiled_buffer.data != NULL)
        FreeGList(&precompiled_buffer);
    cscope_current = cscope_root;
    if (!CParser_ReInitRuntimeObjects(1))
        CError_FatalError(ERR_ILLEGAL_DATA_PRECOMPILED_HEADER);
    CPrep_RegisterPredefinedMacros();

    if (cprep_cu[0xe0] != 1) {
        record = pending_buffers;
        pending_buffers = NULL;
        for (; record != NULL; record = record->next)
            CInit_DeclareData(record->owner, record->buffer, record->value, record->entryValue);
    }
}
