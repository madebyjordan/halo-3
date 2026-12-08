// xapilib/loader.obj: from the records 0x90108
// @flags /TC /Ox /Os
// @address 0x9ffd8 XGetModuleSection
#include "xapi/loader.h"
#include "xapi/xerror.h"
#include "xbox/xboxkrnl.h"

// @address 0x723604 XexGetModuleSection

BOOL XGetModuleSection(HANDLE hModule, LPCSTR szSectionName, PVOID *pSectionData, ULONG *pSectionSize)
{
    NTSTATUS Status;

    Status = XexGetModuleSection(hModule, szSectionName, pSectionData, pSectionSize);

    if (Status < 0) {
        XapiSetLastNTError(Status);
        return 0;
    }

    return 1;
}
