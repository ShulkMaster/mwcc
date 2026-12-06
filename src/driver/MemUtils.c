#define CERROR_FILE "unknown.c"
#include "version.h"
#include "compiler/common.h"
#include "driver/MemUtils.h"
#include "driver/CLBrowser.h"
#include "driver/CLErrors.h"
#include "driver/CLPlugins.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

#if VERSION >= VERSION_GC_1_3
#define MEMUTILS_CALL __stdcall
#define MEMUTILS_SIZE int
#else
#define MEMUTILS_CALL
#define MEMUTILS_SIZE unsigned int
#endif

void *MEMUTILS_CALL xmalloc(const char *what, MEMUTILS_SIZE size)
{
#if VERSION < VERSION_GC_1_3
    char message[80];
#endif
    void *memory;

    memory = malloc(size ? size : 1);
    if (!memory) {
#if VERSION >= VERSION_GC_1_3
        fprintf(stderr, "*** Out of memory when allocating %d bytes%s%s", size, what ? " for " : "", what ? what : "");
        exit(-23);
#else
        sprintf(message, "Out of memory when allocating %d bytes%s%s", size, what ? " for " : "", what ? what : "");
        CLErrors_FatalError(message);
        longjmp(driver_jmp_buf, 1);
#endif
        return NULL;
    }
    return memory;
}

void *MEMUTILS_CALL xcalloc(const char *what, MEMUTILS_SIZE size)
{
    void *memory;

    memory = xmalloc(what, size);
    memset(memory, 0, size);
    return memory;
}

void *MEMUTILS_CALL xrealloc(const char *what, void *old, MEMUTILS_SIZE size)
{
#if VERSION < VERSION_GC_1_3
    char message[80];
#endif
    void *memory;

    memory = realloc(old, size ? size : 1);
    if (!memory) {
#if VERSION >= VERSION_GC_1_3
        fprintf(stderr, "*** Out of memory when resizing buffer to %d bytes%s%s", size, what ? " for " : "",
                what ? what : "");
        exit(-23);
#else
        sprintf(message, "Out of memory when resizing buffer to %d bytes%s%s", size, what ? " for " : "",
                what ? what : "");
        CLErrors_FatalError(message);
        longjmp(driver_jmp_buf, 1);
#endif
        return NULL;
    }
    return memory;
}

char *MEMUTILS_CALL xstrdup(const char *s)
{
    return strcpy(xmalloc(NULL, strlen(s) + 1), s);
}

int __stdcall MemUtils_CallPluginEntry(Plugin *entry)
{
    short result;
    result = CLPlugins_CallEntry(entry, entry->object);
    return result;
}

#pragma auto_inline reset
