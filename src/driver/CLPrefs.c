#define CERROR_FILE "unknown.c"
#include "compiler/common.h"
#include "driver/StringExtras.h"
#include "driver/CLPrefs.h"
#include "driver/AssertionFailure.h"
#include "driver/CLErrors.h"
#include "driver/CLIO.h"
#include "driver/CLMain.h"
#include <string.h>
#include "version.h"

#if VERSION >= VERSION_GC_2_7
#define COMPARE_IGNORE_CASE(left, right) ustrcmp(left, right)
#else
#define COMPARE_IGNORE_CASE(left, right) CLIO_CompareStringsIgnoreCase(left, right)
#endif

#pragma auto_inline off

static NameTableEntry *name_table_entries;

#pragma auto_inline reset

StorageHandle *CLPrefs_CopyDestinationToTemporary(NameTableEntry *preferences)
{
    NameTableEntry *copy;
    unsigned int size;
    copy = preferences;
    size = Memory_GetHandleSize(copy->destination);
    if (copy->temporary == NULL) {
        copy->temporary = (StorageHandle *)Memory_NewHandle(size);
    } else {
        Memory_ResizeStorageHandle(copy->temporary, size);
    }
    if (Memory_GetError() != 0) {
        CLIO_ReportAssertionFailure("MemError()==noErr", "CLPrefs.c", 60);
    }
    fn_00413a00(copy->destination);
    fn_00413a00(copy->temporary);
    memcpy(copy->temporary->data, copy->destination->data, size);
    fn_00413a50(copy->temporary);
    fn_00413a50(copy->destination);
    return copy->temporary;
}

int CLPrefs_CopyStorage(NameTableEntry *storage, StorageHandle *source)
{
    unsigned int size = Memory_GetHandleSize(source);
    if (source != storage->temporary) {
        if (storage->temporary == NULL) {
            storage->temporary = (StorageHandle *)Memory_NewHandle(size);
        } else {
            Memory_ResizeStorageHandle(storage->temporary, size);
        }
        if (Memory_GetError() != 0) {
            return 0;
        }
        fn_00413a00(storage->temporary);
        fn_00413a00(source);
        memcpy(storage->temporary->data, source->data, size);
        fn_00413a50(source);
        fn_00413a50(storage->temporary);
    }
    fn_00413a00(storage->destination);
    fn_00413a00(storage->temporary);
    memcpy(storage->destination->data, storage->temporary->data, size);
    fn_00413a50(storage->temporary);
    fn_00413a50(storage->destination);
    return 1;
}

Boolean CLPrefs_AddPrefPanel(NameTableEntry *entry)
{
    NameTableEntry **link;

    link = &name_table_entries;
    while (*link != NULL) {
        if (strcmp((*link)->name, entry->name) == 0) {
            CLErrors_EmitDiagnostic(0x5a, entry->name);
            return 0;
        }
        link = &(*link)->next;
    }
    if (clState.pluginDebug != '\0') {
        CLIO_FormatAndDispatchText("Defining/adding pref panel '%s'\n", entry->name);
    }
    *link = entry;
    return 1;
}

NameTableEntry *CLPrefs_FindNameTableEntry(char *name)
{
    NameTableEntry *entry = name_table_entries;
    while (entry != NULL) {
        if (COMPARE_IGNORE_CASE(entry->name, name) == 0) {
            break;
        }
        entry = entry->next;
    }
    return entry;
}

unsigned int CLPrefs_ConvertLoneLFToCR(StorageHandle *buffer)
{
    char *cursor;
    char *end;
    int length;
    fn_00413a00(buffer);
    end = buffer->data;
    length = Memory_GetHandleSize(buffer);
    cursor = end;
    while (cursor < end + length) {
        if (*cursor == '\r') {
            if (cursor[1] == '\n')
                cursor += 2;
            else
                cursor++;
        } else {
            if (*cursor == '\n')
                *cursor = '\r';
            cursor++;
        }
    }
    fn_00413a50(buffer);
    return 0;
}

#pragma auto_inline off

#pragma auto_inline reset

#pragma auto_inline off

#pragma auto_inline reset
