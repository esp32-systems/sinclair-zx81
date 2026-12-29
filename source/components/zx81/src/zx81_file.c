// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      zx81_file.c
//      Purpose :   Reading files, some of which are in a .zip.
//      Date :      29th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include "common_module.h"
#include "storage_module.h"
#include "archive_module.h"
#include "zx81_module.h"
#ifndef RUNTIME
#include "esp_heap_caps.h"
#endif

void *FILAllocate(int size) {
    #ifdef RUNTIME
    return malloc(size);
    #else
    return heap_caps_malloc(size,MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    #endif
}

static bool _IsType(const char *name,const char *const *types) {
    const char *type = strrchr(name,'.');
    for (;type != NULL && *types != NULL;types++) if (strcasecmp(type + 1,*types) == 0) return true;
    return false;
}

bool FILIsZip(const char *name) { static const char *const types[] = { "zip",NULL };return _IsType(name,types); }

static bool _IsUseful(const char *name,uint32_t size) {
    static const char *const types[] = { "p","p81","81","tzx","wav","csw",NULL };
    return size > 0 && name[0] != '.' && strstr(name,"/.") == NULL && _IsType(name,types); // (A Mac adds files that start with a dot.)
}

uint8_t *FILFromZip(const uint8_t *data,int size,char *name,int *length) {
    ARCENTRY entry;
    if (!ARCFind(data,size,0,_IsUseful,&entry)) return NULL;
    uint8_t *out = ARCExtract(data,size,&entry);
    *length = entry.size;
    snprintf(name,FS_MAXFILENAMESIZE+1,"%s",entry.name);
    return out;
}

/**
 * @brief      Read a file on the storage, which may be the first useful one in a .zip.
 *
 * @param      type  It is given the name that says what the data is : 129 characters. NULL if a .zip won't do
 */
uint8_t *FILRead(const char *name,int most,char *type,int *size) {
    const int32_t h = STGIsAvailable() ? FSOpenMode((char *)name,FSMODE_READ) : -1;
    if (h < 0) return NULL;
    *size = FSSize(h);
    uint8_t *data = (*size > 0 && *size <= most) ? FILAllocate(*size) : NULL;
    const bool ok = data != NULL && FSRead(h,data,*size) == *size;
    FSClose(h);
    if (!ok) { free(data);return NULL; }
    if (type == NULL) return data;
    snprintf(type,FS_MAXFILENAMESIZE+1,"%s",name);
    if (!FILIsZip(name)) return data;
    uint8_t *inside = FILFromZip(data,*size,type,size);
    free(data);
    return inside;
}
