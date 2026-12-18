/* Included only by the optional storage harness. Instrument the allocation that
   survives StoreRegApply's return, including a simulated second-query error. */
#define LAT_REGISTRY_AUDIT 1
static BOOL auditRegistry, failSecondQuery, ledgerError;
static void *liveRegistryBuffer;
static unsigned allocatedRegistryBuffers, freedRegistryBuffers, secondQueries;

static void *registryCalloc(size_t count,size_t size) {
    void *p=calloc(count,size);
    if(auditRegistry && p){
        if(liveRegistryBuffer)ledgerError=TRUE;
        liveRegistryBuffer=p;
        allocatedRegistryBuffers++;
    }
    return p;
}
static void registryFree(void *p) {
    if(auditRegistry && p && p==liveRegistryBuffer){
        freedRegistryBuffers++;
        liveRegistryBuffer=NULL;
    }
    free(p);
}
static LONG registryQuery(HKEY key,LPCWSTR name,LPDWORD reserved,LPDWORD type,LPBYTE buffer,LPDWORD length) {
    if(auditRegistry && buffer){
        secondQueries++;
        if(failSecondQuery)return ERROR_MORE_DATA;
    }
    return RegQueryValueExW(key,name,reserved,type,buffer,length);
}
#define calloc registryCalloc
#define free registryFree
#define RegQueryValueExW registryQuery
#include "storage.inc"
#undef RegQueryValueExW
#undef free
#undef calloc
