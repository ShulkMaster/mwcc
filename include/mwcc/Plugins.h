#include "compiler/common.h"
#include "driver/CLCompilerLinkerDropin_V10.h"

#include "compiler/CPrep.h"

#include "driver/Files.h"
#ifndef MWCC_PLUGINS_H
#define MWCC_PLUGINS_H

extern "C" {
}

#pragma options align=mac68k
class PluginA {
public:
    PluginA(UInt32 code, int size);
    ~PluginA();
    UInt8 pad0[0x9c];
    UInt32 sig;
    UInt32 code;
    UInt8 pada4[0xc];
    void *fb0;
    UInt8 padb4[0x50];
    void *f104;
};

class PluginB : public PluginA {
public:
    PluginB();
    UInt32 first;
    UInt32 second;
    UInt32 third;
    UInt8 intermediateState[8];
    UInt32 fourth;
    UInt32 fifth;
    UInt32 sixth;
    UInt32 seventh;
    UInt32 eighth;
    UInt32 ninth;
    void *dataReference;
};

struct CWTargetInfoV7 {
    CWFileSpec outfile;
    CWFileSpec symfile;
    SInt16 linkType;
    Boolean canRun;
    Boolean canDebug;
    Boolean useRunHelperApp;
    char reserved1;
    UInt32 debuggerCreator;
    UInt32 runHelperCreator;
    SInt32 reserved2[2];
};
struct CWEnvVarInfo;

class PluginC : public PluginA {
public:
    PluginC();
    SInt32 whichfile;
    CWFileSpec sourcefile;
    const char *sourcetext;
    SInt32 sourcetextsize;
    Boolean precompile;
    Boolean autoprecompile;
    Boolean preprocess;
    Boolean cachingPCH;
    Boolean debuginfo;
    SInt16 fileID;
    BrowseOptions browseoptions;
    Boolean recordbrowseinfo;
    void *reserved;
    SInt32 sequenceID;
    PluginC *parentPB;
    void *targetStorage;
    SInt32 reservedcompiler[7];
    StorageHandle *texthandle;
    CWTargetInfoV7 targetinfo_V7;
    TgtRec *targetinfo;
    const char *commandLineArgs;
    CWFileSpec *workingDirectorySpec;
    SInt32 numEnvironmentVariables;
    CWEnvVarInfo *environmentVariables;
    SInt32 workingDirectoryError;
    SInt32 reservedlinker[2];
    ObjectCallbackContext *callbacks;
};
#pragma options align=reset

#endif
