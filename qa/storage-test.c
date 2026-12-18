/* The test script includes the production types, defaults and storage implementation. */
#define LAT_STORAGE_TEST
#include "storage-domain.h"

static int assertions;
#define REQUIRE(x) do { ++assertions; if (!(x)) { fprintf(stderr,"FAIL line %d: %s (Win32 %lu)\n",__LINE__,#x,(unsigned long)GetLastError()); return FALSE; } } while(0)

static WCHAR folder[MAX_PATH], oldDir[MAX_PATH], freshDir[MAX_PATH], backupPath[MAX_PATH], badPath[MAX_PATH];
static Config expected, result, proposed, before;
static BOOL writeBytes(const WCHAR *path,const char *bytes,size_t n) {
    HANDLE h=CreateFileW(path,GENERIC_WRITE,0,NULL,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
    if (h==INVALID_HANDLE_VALUE) return FALSE;
    DWORD w=0; BOOL ok=WriteFile(h,bytes,(DWORD)n,&w,NULL) && w==n;
    CloseHandle(h); return ok;
}
static BOOL pathJoin(WCHAR *path,const WCHAR *base,const WCHAR *name) {
    return swprintf(path,MAX_PATH,L"%ls\\%ls",base,name)>0;
}
static BOOL equalAll(const Config *a,const Config *b) {
    if (a->count!=b->count || a->style!=b->style || a->anim!=b->anim || a->intervalSec!=b->intervalSec ||
        a->durationSec!=b->durationSec || a->startup!=b->startup || a->lastDate!=b->lastDate ||
        a->position!=b->position || a->yOffset!=b->yOffset || a->xMargin!=b->xMargin ||
        a->autoFit!=b->autoFit || a->fontIndex!=b->fontIndex || a->fontSize!=b->fontSize ||
        a->cardMode!=b->cardMode || a->cardWidth!=b->cardWidth || a->cardHeight!=b->cardHeight || a->overlay!=b->overlay || a->language!=b->language) return FALSE;
    if(memcmp(a->personal,b->personal,sizeof(a->personal)))return FALSE;
    for (int i=0;i<a->count;++i) {
        const Zikr *x=&a->items[i], *y=&b->items[i];
        if (x->id!=y->id || x->limit!=y->limit || x->shown!=y->shown || wcscmp(x->text,y->text)) return FALSE;
    }
    return TRUE;
}
static BOOL fileMatches(const WCHAR *path,const StoreBytes *expectedBytes) {
    StoreBytes b={0}; DWORD e=StoreRead(path,STORE_BACKUP_MAX,&b);
    BOOL ok=!e && b.size==expectedBytes->size && memcmp(b.bytes,expectedBytes->bytes,b.size)==0;
    free(b.bytes); return ok;
}
static BOOL registeredAs(const WCHAR *expectedPath) {
    HKEY k; LONG e=RegOpenKeyExW(HKEY_CURRENT_USER,storeTestRegKey,0,KEY_QUERY_VALUE,&k);
    if (e) return !expectedPath && e==ERROR_FILE_NOT_FOUND;
    WCHAR val[MAX_PATH+4]={0},cmd[MAX_PATH+4]; DWORD n=sizeof(val),type=0;
    e=RegQueryValueExW(k,REG_RUN_VALUE,NULL,&type,(BYTE *)val,&n); RegCloseKey(k);
    if (!expectedPath) return e==ERROR_FILE_NOT_FOUND;
    swprintf(cmd,STORE_ARRAY(cmd),L"\"%ls\"",expectedPath);
    return !e && type==REG_SZ && wcscmp(val,cmd)==0;
}
static BOOL fixture(void) {
    WCHAR temp[MAX_PATH];
    REQUIRE(GetTempPathW(MAX_PATH,temp)>0);
    REQUIRE(swprintf(folder,MAX_PATH,L"%lsLaTaqnat-storage-%lu-%llu",temp,(unsigned long)GetCurrentProcessId(),GetTickCount64())>0);
    REQUIRE(CreateDirectoryW(folder,NULL));
    REQUIRE(pathJoin(oldDir,folder,L"old")); REQUIRE(CreateDirectoryW(oldDir,NULL));
    REQUIRE(pathJoin(freshDir,folder,L"fresh")); REQUIRE(CreateDirectoryW(freshDir,NULL));
    REQUIRE(pathJoin(backupPath,folder,L"outside.latbackup")); REQUIRE(pathJoin(badPath,folder,L"invalid.latbackup"));
    REQUIRE(pathJoin(g_exePath,oldDir,L"LaTaqnat.exe")); REQUIRE(pathJoin(g_iniPath,oldDir,L"azkar.ini"));
    REQUIRE(swprintf(storeTestRegKey,STORE_ARRAY(storeTestRegKey),L"Software\\LaTaqnat-Storage-Test-%lu-%llu",(unsigned long)GetCurrentProcessId(),GetTickCount64())>0);
    HKEY k; DWORD disposition;
    REQUIRE(RegCreateKeyExW(HKEY_CURRENT_USER,storeTestRegKey,0,NULL,0,KEY_ALL_ACCESS,NULL,&k,&disposition)==ERROR_SUCCESS);
    REQUIRE(disposition==REG_CREATED_NEW_KEY); RegCloseKey(k);
    REQUIRE(LoadConfig()); REQUIRE(g_cfg.count==8 && g_cfg.intervalSec==300 && g_cfg.durationSec==8);
    REQUIRE(g_cfg.language==(PRIMARYLANGID(GetUserDefaultUILanguage())==LANG_ENGLISH));
    REQUIRE(registeredAs(NULL));
    puts("PASS native clean first run and language"); return TRUE;
}

static BOOL migrate(void) {
    const char *text="  سُبْحَانَ | اللهِ = ۱۲۳  ";
    for (int bom=0; bom<=1; ++bom) {
        StoreBytes b={0};
        if (bom) REQUIRE(StoreAppend(&b,"\xef\xbb\xbf",3));
        REQUIRE(StoreFormat(&b,"interval=110\r\nduration=3\r\nstyle=7\r\nanim=2\r\nfontindex=0\r\nlastdate=%d\r\n",TodayInt()));
        REQUIRE(StoreFormat(&b,"zikr=5|2|")); REQUIRE(StoreAppend(&b,text,strlen(text)));
        REQUIRE(StoreFormat(&b,"\r\nzikr=0|0|second entry\r\n"));
        REQUIRE(writeBytes(g_iniPath,b.bytes,b.size)); free(b.bytes);
        REQUIRE(LoadConfig() && g_cfg.language==0 && g_cfg.count==2 && g_cfg.items[0].id==1 && g_cfg.items[1].id==2);
        REQUIRE(g_cfg.intervalSec==110 && g_cfg.durationSec==3 && g_cfg.fontIndex==0);
        REQUIRE(wcscmp(g_cfg.items[0].text,L"  سُبْحَانَ | اللهِ = ۱۲۳  ")==0 && g_cfg.items[0].shown==2);
        before=g_cfg; REQUIRE(LoadConfig() && equalAll(&before,&g_cfg));
    }
    StoreBytes b={0}; REQUIRE(StoreFormat(&b,"duration=bad\r\n"));
    REQUIRE(writeBytes(g_iniPath,b.bytes,b.size)); REQUIRE(!LoadConfig()); REQUIRE(fileMatches(g_iniPath,&b)); free(b.bytes);
    REQUIRE(writeBytes(g_iniPath,"",0)); REQUIRE(!LoadConfig());
    REQUIRE(writeBytes(g_iniPath,"duration=3\r\n",12)); REQUIRE(LoadConfig()); REQUIRE(g_cfg.count==0);
    REQUIRE(LoadConfig() && g_cfg.count==0);
    puts("PASS legacy migration with/without BOM, exact spaces/bars/diacritics, malformed/empty and intentional zero reminders"); return TRUE;
}

static BOOL createBackup(void) {
    expected=g_cfg;
    expected.style=6; expected.anim=4; expected.intervalSec=2345; expected.durationSec=41;
    expected.startup=1; expected.position=2; expected.xMargin=377; expected.yOffset=555; expected.autoFit=0;
    wcscpy(expected.personal[0].digest,L"0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef");wcscpy(expected.personal[0].family,L"Reference only");
    expected.cardMode=3;expected.cardWidth=573;expected.cardHeight=177;expected.overlay=0;
    expected.fontSize=62; expected.fontIndex=5; expected.language=1; expected.lastDate=TodayInt(); expected.count=3;
    expected.items[0].id=47; expected.items[0].limit=17; expected.items[0].shown=9;
    wcscpy(expected.items[0].text,L"  سُبْحَانَ اللهِ | MIX ٢٠٢٦ 💚  ");
    expected.items[1].id=3; expected.items[1].limit=0; expected.items[1].shown=0;
    wcscpy(expected.items[1].text,L"=hello= | | ١\r\nsecond\\line");
    expected.items[2].id=215; expected.items[2].limit=77; expected.items[2].shown=15;
    for (int j=0;j<MAX_TEXT-1;++j) expected.items[2].text[j]=L'ب'; expected.items[2].text[MAX_TEXT-1]=0;
    REQUIRE(CommitConfig(NULL,&expected,FALSE)); REQUIRE(registeredAs(g_exePath));
    REQUIRE(ExportBackup(NULL,backupPath,&g_cfg));
    REQUIRE(!ExportBackup(NULL,g_iniPath,&g_cfg));
    int date=0; REQUIRE(ReadBackup(NULL,backupPath,&result,&date)); REQUIRE(date==TodayInt() && equalAll(&expected,&result));
    REQUIRE(DeleteFileW(g_iniPath)); REQUIRE(RemoveDirectoryW(oldDir));
    REQUIRE(pathJoin(g_iniPath,freshDir,L"azkar.ini")); REQUIRE(pathJoin(g_exePath,freshDir,L"DifferentName.exe"));
    WCHAR previous[MAX_PATH]; REQUIRE(pathJoin(previous,oldDir,L"LaTaqnat.exe"));
    REQUIRE(LoadConfig() && g_cfg.startup==0 && g_cfg.count==8 && registeredAs(previous));
    before=g_cfg; REQUIRE(ReadBackup(NULL,backupPath,&result,&date)); REQUIRE(equalAll(&g_cfg,&before) && registeredAs(previous));
    REQUIRE(CommitConfig(NULL,&result,TRUE) && registeredAs(g_exePath));
    REQUIRE(equalAll(&g_cfg,&expected));
    REQUIRE(ReadBackup(NULL,g_lastRestoreSnapshot,&result,&date)); REQUIRE(equalAll(&result,&before));
    REQUIRE(LoadConfig() && equalAll(&g_cfg,&expected));
    puts("PASS all durable fields, committed snapshots, fresh restore after deleting original folder, changed executable registration and native restart"); return TRUE;
}

static BOOL invalidFiles(void) {
    StoreBytes b={0}; REQUIRE(StoreRead(backupPath,STORE_BACKUP_MAX,&b)==0);
    before=g_cfg; proposed=g_cfg; proposed.fontSize=9; result=proposed;
    int ignored;
    REQUIRE(writeBytes(badPath,b.bytes,b.size-1) && !ReadBackup(NULL,badPath,&result,&ignored));
    REQUIRE(writeBytes(badPath,b.bytes,b.size-53) && !ReadBackup(NULL,badPath,&result,&ignored));
    char *v=strstr(b.bytes,"latbackup=1")+10; *v='8';
    REQUIRE(writeBytes(badPath,b.bytes,b.size) && !ReadBackup(NULL,badPath,&result,&ignored)); *v='1';
    char *field=strstr(b.bytes,"fontid=changa"); REQUIRE(field!=NULL); field[7]='?';
    REQUIRE(writeBytes(badPath,b.bytes,b.size) && !ReadBackup(NULL,badPath,&result,&ignored));
    char *crc=strstr(b.bytes,"crc32="); REQUIRE(crc!=NULL);
    char tail[20]; snprintf(tail,sizeof(tail),"crc32=%08lx\r\n",(unsigned long)StoreCrc(b.bytes+3,(size_t)(crc-b.bytes-3)));
    memcpy(crc,tail,16);
    REQUIRE(writeBytes(badPath,b.bytes,b.size) && !ReadBackup(NULL,badPath,&result,&ignored)); field[7]='c';
    char *item=strstr(b.bytes,"zikr=17|9|"); REQUIRE(item!=NULL); char original=item[11]; item[11]=(char)0xff;
    snprintf(tail,sizeof(tail),"crc32=%08lx\r\n",(unsigned long)StoreCrc(b.bytes+3,(size_t)(crc-b.bytes-3)));
    memcpy(crc,tail,16);
    REQUIRE(writeBytes(badPath,b.bytes,b.size) && !ReadBackup(NULL,badPath,&result,&ignored)); item[11]=original;
    REQUIRE(equalAll(&g_cfg,&before) && equalAll(&result,&proposed));
    char *lang=strstr(b.bytes,"language=1\r\n"); REQUIRE(lang!=NULL);
    memmove(lang,lang+12,b.size-(size_t)(lang-b.bytes)-12+1); b.size-=12;
    crc=strstr(b.bytes,"crc32="); REQUIRE(crc!=NULL);
    snprintf(tail,sizeof(tail),"crc32=%08lx\r\n",(unsigned long)StoreCrc(b.bytes+3,(size_t)(crc-b.bytes-3)));
    memcpy(crc,tail,16);
    REQUIRE(writeBytes(badPath,b.bytes,b.size) && !ReadBackup(NULL,badPath,&result,&ignored));
    free(b.bytes);
    char *large=(char *)calloc(1,STORE_BACKUP_MAX+1); REQUIRE(large!=NULL);
    REQUIRE(writeBytes(badPath,large,STORE_BACKUP_MAX+1)); free(large);
    REQUIRE(!ReadBackup(NULL,badPath,&result,&ignored));
    REQUIRE(equalAll(&g_cfg,&before));
    puts("PASS truncated, unsupported, corrupted, invalid UTF-8, unknown font, oversized, unchanged output; missing v2 language rejected"); return TRUE;
}

static BOOL failures(void) {
    StoreBytes old={0},exported={0}; REQUIRE(StoreRead(g_iniPath,STORE_INI_MAX,&old)==0);
    REQUIRE(StoreRead(backupPath,STORE_BACKUP_MAX,&exported)==0);
    before=g_cfg; proposed=g_cfg; proposed.startup=0; proposed.style=0;
    for (int stage=1;stage<=3;++stage) {
        storeTestFailAt=stage; REQUIRE(!CommitConfig(NULL,&proposed,FALSE));
        REQUIRE(fileMatches(g_iniPath,&old) && equalAll(&before,&g_cfg) && registeredAs(g_exePath)); storeTestFailAt=0;
    }
    HANDLE locked=CreateFileW(g_iniPath,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,0,NULL);
    REQUIRE(locked!=INVALID_HANDLE_VALUE); REQUIRE(!CommitConfig(NULL,&proposed,FALSE)); CloseHandle(locked);
    REQUIRE(fileMatches(g_iniPath,&old) && registeredAs(g_exePath));
    storeTestFailAt=1; REQUIRE(!ExportBackup(NULL,backupPath,&proposed)); storeTestFailAt=0;
    REQUIRE(fileMatches(backupPath,&exported));
    REQUIRE(SetFileAttributesW(backupPath,FILE_ATTRIBUTE_READONLY)); REQUIRE(!ExportBackup(NULL,backupPath,&proposed));
    REQUIRE(SetFileAttributesW(backupPath,FILE_ATTRIBUTE_NORMAL) && fileMatches(backupPath,&exported));
    proposed=g_cfg; proposed.items[0].id=proposed.items[1].id;
    REQUIRE(!CommitConfig(NULL,&proposed,FALSE) && fileMatches(g_iniPath,&old));
    proposed=g_cfg; proposed.items[0].text[1]=(WCHAR)0xd800;
    REQUIRE(!CommitConfig(NULL,&proposed,FALSE) && fileMatches(g_iniPath,&old));
    free(old.bytes); free(exported.bytes);
    proposed=g_cfg; ++proposed.items[0].shown;
    REQUIRE(SaveCounters(NULL,&proposed) && registeredAs(g_exePath)); REQUIRE(LoadConfig() && equalAll(&g_cfg,&proposed));
    proposed=g_cfg; proposed.lastDate=20000101; REQUIRE(CommitConfig(NULL,&proposed,TRUE));
    REQUIRE(g_cfg.lastDate==TodayInt() && g_cfg.items[0].shown==0 && g_cfg.items[2].shown==0);
    proposed=g_cfg; proposed.startup=0; REQUIRE(CommitConfig(NULL,&proposed,FALSE) && registeredAs(NULL));
    /* A stale Run value can survive deletion of an old portable installation. */
    StoreReg stale={0};
    REQUIRE(StoreRegApply(&stale,TRUE)==ERROR_SUCCESS && registeredAs(g_exePath)); StoreRegClose(&stale);
    proposed=g_cfg; REQUIRE(CommitConfig(NULL,&proposed,TRUE) && registeredAs(NULL));
    puts("PASS interrupted write, registry denial, rollback after filesystem failure, native sharing/read-only failures, immutable prior export, IDs, counters, rollover"); return TRUE;
}
static BOOL repeatRecovery(void) {
    int date=0;
    for(int i=0;i<120;i++){
        StoreBytes disk={0};
        before=g_cfg;
        REQUIRE(StoreRead(g_iniPath,STORE_INI_MAX,&disk)==ERROR_SUCCESS);
        proposed=g_cfg;
        proposed.startup=!before.startup;
        proposed.language=!before.language;
        proposed.overlay=!before.overlay;
        proposed.items[0].shown=(i+1)%7;
        storeTestFailAt=1+i%3;
        BOOL wrote=CommitConfig(NULL,&proposed,FALSE);
        storeTestFailAt=0;
        REQUIRE(!wrote && StoreEqual(&g_cfg,&before) && fileMatches(g_iniPath,&disk));
        free(disk.bytes);
        REQUIRE(registeredAs(before.startup?g_exePath:NULL));
        REQUIRE(LoadConfig() && StoreEqual(&g_cfg,&before));
        REQUIRE(CommitConfig(NULL,&proposed,FALSE));
        REQUIRE(LoadConfig() && StoreEqual(&g_cfg,&proposed));
        REQUIRE(registeredAs(proposed.startup?g_exePath:NULL));
        REQUIRE(ExportBackup(NULL,backupPath,&g_cfg));
        REQUIRE(ReadBackup(NULL,backupPath,&result,&date) && StoreEqual(&g_cfg,&result));
    }
    puts("PASS 120 rollback/retry cycles: 40 staged-write errors, 40 replacement errors, 40 registry errors; disk, live config, registration, reload and backup round trip checked");
    return TRUE;
}
static void cleanupDir(const WCHAR *path) {
    if (!*path) return;
    WCHAR pattern[MAX_PATH]; if (!pathJoin(pattern,path,L"*")) return;
    WIN32_FIND_DATAW d; HANDLE f=FindFirstFileW(pattern,&d);
    if (f!=INVALID_HANDLE_VALUE) {
        do { WCHAR file[MAX_PATH]; if (!(d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && pathJoin(file,path,d.cFileName)) DeleteFileW(file); } while (FindNextFileW(f,&d));
        FindClose(f);
    }
    RemoveDirectoryW(path);
}
static BOOL exchange(const WCHAR *mode,const WCHAR *path) {
    REQUIRE(fixture());
    if(!wcscmp(mode,L"restore-images")){
        int date=0;
        REQUIRE(ReadBackup(NULL,path,&result,&date));
        REQUIRE(!wcscmp(result.artwork,L"slot-3"));
        const WCHAR *names[]={L"sample.png",L"rotated.jpg",L"boundary.png"};
        for(int i=0;i<3;i++){
            REQUIRE(result.images[i].size>0 && !wcscmp(result.images[i].name,names[i]));
            HBITMAP bitmap=DecodeArtwork(result.images[i].jpeg,result.images[i].size,NULL);
            REQUIRE(bitmap!=NULL);DeleteObject(bitmap);
        }
        REQUIRE(CommitConfig(NULL,&result,TRUE));
        REQUIRE(LoadConfig());
        REQUIRE(StoreEqual(&g_cfg,&result));
        return TRUE;
    }
    expected=g_cfg;
    expected.language=1;expected.overlay=0;expected.cardMode=3;
    expected.cardWidth=384;expected.cardHeight=147;
    expected.fontIndex=FONT_PERSONAL;
    wcscpy(expected.personal[0].family,L"Personal font");
    wcscpy(expected.personal[0].digest,L"0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef");
    expected.items[0].limit=2;expected.items[0].shown=5;
    wcscpy(expected.items[0].text,L"سُبْحَانَ اللَّهِ وَبِحَمْدِهِ\r\nسُبْحَانَ اللَّهِ الْعَظِيمِ | 42");
    if (!wcscmp(mode,L"export")) return ExportBackup(NULL,path,&expected);
    REQUIRE(!wcscmp(mode,L"restore"));
    int day=0;
    REQUIRE(ReadBackup(NULL,path,&result,&day) && day==TodayInt());
    REQUIRE(equalAll(&result,&expected));
    REQUIRE(CommitConfig(NULL,&result,TRUE));
    REQUIRE(LoadConfig() && equalAll(&g_cfg,&expected));
    return TRUE;
}
#ifdef LAT_REGISTRY_AUDIT
static BOOL registryAudit(void) {
    StoreReg setup={0};
    LONG init=StoreRegApply(&setup,TRUE);
    StoreRegClose(&setup);
    REQUIRE(init==ERROR_SUCCESS && registeredAs(g_exePath));
    DWORD handlesBefore,handlesAfter;
    REQUIRE(GetProcessHandleCount(GetCurrentProcess(),&handlesBefore));
    for(unsigned i=0;i<2048;i++){
        StoreReg state={0};
        failSecondQuery=(i%2==1);
        auditRegistry=TRUE;
        LONG status=StoreRegApply(&state,TRUE);
        BOOL owned=failSecondQuery ? (!state.data && !liveRegistryBuffer) :
                                   (state.data && state.data==liveRegistryBuffer);
        StoreRegClose(&state);
        auditRegistry=FALSE;
        REQUIRE(status==(failSecondQuery?ERROR_MORE_DATA:ERROR_SUCCESS));
        REQUIRE(owned && !liveRegistryBuffer && !ledgerError);
    }
    REQUIRE(GetProcessHandleCount(GetCurrentProcess(),&handlesAfter));
    REQUIRE(handlesBefore==handlesAfter && allocatedRegistryBuffers==2048 &&
            freedRegistryBuffers==2048 && secondQueries==2048 && registeredAs(g_exePath));
    printf("PASS %u buffers allocated and %u freed; 1024 real reads and 1024 injected second-query errors; process handles %lu to %lu\n",
           allocatedRegistryBuffers,freedRegistryBuffers,(unsigned long)handlesBefore,(unsigned long)handlesAfter);
    return TRUE;
}
#endif

int wmain(int argc,WCHAR **argv) {
    if(argc!=1 && argc!=3)return 2;
#ifdef LAT_REGISTRY_AUDIT
    BOOL ok=argc==1 && fixture() && registryAudit();
#else
    BOOL ok=argc==3?exchange(argv[1],argv[2]):fixture() && migrate() && createBackup() && invalidFiles() && failures() && repeatRecovery();
#endif
    if (*storeTestRegKey) RegDeleteKeyW(HKEY_CURRENT_USER,storeTestRegKey);
    cleanupDir(oldDir); cleanupDir(freshDir); cleanupDir(folder);
    printf("%s %d assertions\n",ok?"PASS":"FAILED",assertions);
    return ok?0:1;
}
