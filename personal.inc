/* Local files only. Navigation and staging never use a shell namespace. */
#include <bcrypt.h>
#define FONT_BYTE_LIMIT (4u*1024u*1024u)
#define FONT_UNAVAILABLE (FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_OFFLINE|0x40000u|0x400000u)
static BOOL LocalFontPath(const WCHAR *path) {
    if (!path || wcslen(path)>=MAX_PATH || path[1]!=L':' || path[2]!=L'\\' ||
        wcschr(path+2,L':') || wcschr(path,L'/')) return FALSE;
    WCHAR root[4]={path[0],L':',L'\\',0};
    UINT drive=GetDriveTypeW(root);
    if (drive!=DRIVE_FIXED && drive!=DRIVE_REMOVABLE) return FALSE;
    WCHAR resolved[MAX_PATH];
    DWORD n=GetFullPathNameW(path,MAX_PATH,resolved,NULL);
    if (!n || n>=MAX_PATH || _wcsicmp(path,resolved))return FALSE;
    for (WCHAR *p=resolved+3;;p++) {
        if (*p && *p!=L'\\')continue;
        WCHAR end=*p;*p=0;
        DWORD a=GetFileAttributesW(resolved);
        if (a==INVALID_FILE_ATTRIBUTES || (a&FONT_UNAVAILABLE))return FALSE;
        if(!end)return TRUE;
        *p=end;
    }
}
static BOOL FontSuffix(const WCHAR *name) {
    const WCHAR *dot=wcsrchr(name,L'.');
    return dot && (!_wcsicmp(dot,L".ttf") || !_wcsicmp(dot,L".otf"));
}
static unsigned U16be(const BYTE *p){return (unsigned)p[0]*256+p[1];}
static DWORD U32be(const BYTE *p){return ((DWORD)U16be(p)<<16)|U16be(p+2);}
static BOOL FontFamily(const BYTE *data,size_t len,WCHAR *family) {
    if(len<12)return FALSE;
    unsigned count=U16be(data+4);
    if(count>(len-12)/16)return FALSE;
    for(unsigned i=0;i<count;i++){
        const BYTE *table=data+12+i*16;
        DWORD off=U32be(table+8),size=U32be(table+12);
        if(off>len || size>len-off || size<6 || memcmp(table,"name",4))continue;
        const BYTE *base=data+off;
        unsigned names=U16be(base+2),strings=U16be(base+4);
        if(names>(size-6)/12 || strings>size)return FALSE;
        for(unsigned j=0;j<names;j++){
            const BYTE *name=base+6+j*12;
            if(U16be(name)!=3 || U16be(name+6)!=1)continue;
            unsigned bytes=U16be(name+8),start=strings+U16be(name+10);
            if(!bytes || bytes%2 || bytes/2>=LF_FACESIZE || start>size || bytes>size-start)continue;
            for(unsigned k=0;k<bytes/2;k++){
                WCHAR ch=(WCHAR)U16be(base+start+2*k);
                if(ch<32 || ch==L'|' || (ch>=0xd800 && ch<=0xdfff))return FALSE;
                family[k]=ch;
            }
            family[bytes/2]=0;return TRUE;
        }
    }
    return FALSE;
}
static BOOL ReadFont(const WCHAR *path,StoreBytes *bytes) {
    return LocalFontPath(path) && StoreRead(path,FONT_BYTE_LIMIT,bytes)==ERROR_SUCCESS;
}
static BOOL FontDigest(const StoreBytes *data,WCHAR *digest) {
    BYTE hash[32];
    if(BCryptHash(BCRYPT_SHA256_ALG_HANDLE,NULL,0,(PUCHAR)data->bytes,(ULONG)data->size,hash,32)<0)return FALSE;
    for(int i=0;i<32;i++)swprintf(digest+2*i,3,L"%02x",(unsigned)hash[i]);
    return TRUE;
}
static BOOL SanitizeFont(const WCHAR *exe,const WCHAR *input,const WCHAR *output,HANDLE cancel) {
    WCHAR cmd[3*MAX_PATH+20];
    if(!LocalFontPath(exe) || swprintf(cmd,3*MAX_PATH+20,L"\"%ls\" \"%ls\" \"%ls\"",exe,input,output)<0)return FALSE;
    STARTUPINFOW si={sizeof(si)};PROCESS_INFORMATION pi={0};
    HANDLE job=CreateJobObjectW(NULL,NULL);
    if(!job)return FALSE;
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits={0};
    limits.BasicLimitInformation.LimitFlags=JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    if(!SetInformationJobObject(job,JobObjectExtendedLimitInformation,&limits,sizeof limits) ||
       !CreateProcessW(exe,cmd,NULL,NULL,FALSE,CREATE_NO_WINDOW|CREATE_SUSPENDED,NULL,g_exeDir,&si,&pi)){
        CloseHandle(job);return FALSE;
    }
    if(!AssignProcessToJobObject(job,pi.hProcess) || ResumeThread(pi.hThread)==(DWORD)-1){
        TerminateProcess(pi.hProcess,1);
        CloseHandle(pi.hThread);CloseHandle(pi.hProcess);CloseHandle(job);return FALSE;
    }
    HANDLE handles[]={pi.hProcess,cancel};
    BOOL ok=WaitForMultipleObjects(cancel?2:1,handles,FALSE,12000)==WAIT_OBJECT_0;
    if(!ok){TerminateProcess(pi.hProcess,1);WaitForSingleObject(pi.hProcess,3000);}
    DWORD code=1;GetExitCodeProcess(pi.hProcess,&code);CloseHandle(pi.hThread);CloseHandle(pi.hProcess);CloseHandle(job);
    return ok && code==0;
}
static BOOL FontCoversSample(const WCHAR *path,const WCHAR *family) {
    static const WCHAR sample[]=L"سُبْحَانَ اللَّهِ وَبِحَمْدِهِ سُبْحَانَ اللَّهِ الْعَظِيمِ أإآؤئءًٌٍَُِّْ";
    if(!AddFontResourceExW(path,FR_PRIVATE,NULL))return FALSE;
    HDC dc=CreateCompatibleDC(NULL);
    HFONT font=CreateFontW(-28,0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,0,0,0,0,family);
    BOOL ok=FALSE;
    if(dc && font){
        HGDIOBJ old=SelectObject(dc,font);WCHAR actual[LF_FACESIZE];WORD glyphs[UI_N(sample)];
        ok=GetTextFaceW(dc,LF_FACESIZE,actual) && !_wcsicmp(actual,family) &&
            GetGlyphIndicesW(dc,sample,UI_N(sample)-1,glyphs,GGI_MARK_NONEXISTING_GLYPHS)!=GDI_ERROR;
        for(int i=0;ok && i<UI_N(sample)-1;i++)if(glyphs[i]==0xffff || !glyphs[i])ok=FALSE;
        SelectObject(dc,old);
    }
    if(dc)DeleteDC(dc);if(font)DeleteObject(font);RemoveFontResourceExW(path,FR_PRIVATE,NULL);
    return ok;
}
static void DropStaged(void) {
    if(ui->preview){ReleasePreviewFont(ui->preview);ui->preview=NULL;}
    ui->previewIdx=-1;
    for(int i=0;i<PERSONAL_SLOTS;i++)if(stagedFont[i][0]){
        DeleteFileW(stagedFont[i]);stagedFont[i][0]=0;
    }
}
static BOOL PrepareFontFiles(BOOL created[PERSONAL_SLOTS]) {
    for(int i=0;i<PERSONAL_SLOTS;i++)if(stagedFont[i][0]){
        WCHAR path[MAX_PATH],digest[65];StoreBytes existing={0};
        if(!PersonalPath(&ui->draft.personal[i],path))return FALSE;
        if(CopyFileW(stagedFont[i],path,TRUE)){created[i]=TRUE;continue;}
        if(GetLastError()!=ERROR_FILE_EXISTS)return FALSE;
        BOOL same=ReadFont(path,&existing) && FontDigest(&existing,digest) &&
            !wcscmp(digest,ui->draft.personal[i].digest);
        free(existing.bytes);if(!same)return FALSE;
    }
    return TRUE;
}
typedef struct {
    HANDLE cancel,thread;
    WCHAR source[MAX_PATH],clean[MAX_PATH];
    PersonalFont proposed;
} FontImport;
static FontImport pendingFont;
static BOOL discardFont;
#define FONT_POLL 0x6781
static BOOL PrepareImport(FontImport *task) {
    const WCHAR *source=task->source;
    WCHAR dir[MAX_PATH],exe[MAX_PATH],raw[MAX_PATH]={0},clean[MAX_PATH]={0};
    if(swprintf(dir,MAX_PATH,L"%lsfonts",g_exeDir)<0 ||
       swprintf(exe,MAX_PATH,L"%lstools\\ots-sanitize.exe",g_exeDir)<0 ||
       !LocalFontPath(dir) || !FontSuffix(source) || !LocalFontPath(source))return FALSE;
    StoreBytes input={0},sanitized={0};PersonalFont proposed={0};BOOL ok=FALSE;
    if(!ReadFont(source,&input) || input.size<12 ||
       (U32be((BYTE*)input.bytes)!=0x10000 && memcmp(input.bytes,"OTTO",4)))goto done;
    if(!GetTempFileNameW(dir,L"raw",0,raw) || !GetTempFileNameW(dir,L"ots",0,clean))goto done;
    HANDLE h=CreateFileW(raw,GENERIC_WRITE,0,NULL,TRUNCATE_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    if(h==INVALID_HANDLE_VALUE)goto done;
    DWORD wrote=0;BOOL copied=WriteFile(h,input.bytes,(DWORD)input.size,&wrote,NULL)&&wrote==input.size;
    CloseHandle(h);
    free(input.bytes);input.bytes=NULL;
    if(!copied || !SanitizeFont(exe,raw,clean,task->cancel) || !ReadFont(clean,&sanitized) ||
       !FontFamily((BYTE*)sanitized.bytes,sanitized.size,proposed.family) ||
       !FontDigest(&sanitized,proposed.digest))goto done;
    task->proposed=proposed;wcscpy(task->clean,clean);clean[0]=0;ok=TRUE;
done:
    if(raw[0])DeleteFileW(raw);if(clean[0])DeleteFileW(clean);
    free(input.bytes);free(sanitized.bytes);return ok;
}

static BOOL AdoptFont(FontImport *task) {
    PersonalFont proposed=task->proposed;
    WCHAR *clean=task->clean;
    for(int i=0;i<FONT_PERSONAL;i++)if((g_fontFiles[i] || i==FONT_SYSTEM) && !_wcsicmp(proposed.family,DisplayFontName(i)))return FALSE;
    int slot=-1;
    for(int i=0;i<PERSONAL_SLOTS;i++){
        PersonalFont *old=&ui->draft.personal[i];
        if(!old->digest[0] && slot<0)slot=i;
        if(!_wcsicmp(old->family,proposed.family)) {
            WCHAR prior[MAX_PATH];
            if(!wcscmp(old->digest,proposed.digest) && (stagedFont[i][0] ||
                (PersonalPath(old,prior) && GetFileAttributesW(prior)!=INVALID_FILE_ATTRIBUTES)))return FALSE;
            slot=i;break;
        }
    }
    if(slot<0 || !FontCoversSample(clean,proposed.family))return FALSE;
    if(ui->preview){ReleasePreviewFont(ui->preview);ui->preview=NULL;}
    if(stagedFont[slot][0])DeleteFileW(stagedFont[slot]);
    wcscpy(stagedFont[slot],clean);clean[0]=0;ui->draft.personal[slot]=proposed;
    ui->draft.fontIndex=FONT_PERSONAL+slot;ui->dirty=TRUE;UiStrings();UiPreview();return TRUE;
}
#ifdef LAT_STORAGE_TEST
static BOOL StagePersonalFont(const WCHAR *source){
    FontImport task={0};
    if(wcslen(source)>=MAX_PATH)return FALSE;
    wcscpy(task.source,source);
    BOOL ok=PrepareImport(&task) && AdoptFont(&task);
    if(task.clean[0])DeleteFileW(task.clean);
    return ok;
}
#endif
static DWORD WINAPI ImportWorker(void *arg){
    return PrepareImport((FontImport*)arg)?0:1;
}
static void ImportControls(BOOL busy){
    EnableWindow(UiChild(IDOK),!busy);
    EnableWindow(UiChild(UI_IMPORT),!busy);
    EnableWindow(UiChild(UI_EXPORT),!busy);
    EnableWindow(UiChild(IDC_CMB_FONT),!busy);
    EnableWindow(UiChild(UI_REMOVE_FONT),!busy && ui->draft.fontIndex>=FONT_PERSONAL);
    UiText(UI_IMPORT_FONT,busy?UiT(L"إلغاء الفحص",L"Cancel check"):UiT(L"استيراد خط محلي",L"Import local font"));
}
static void CancelImport(void){
    if(pendingFont.thread){discardFont=TRUE;SetEvent(pendingFont.cancel);}
}
static void ImportError(void){
    UiError(L"تعذر استيراد الخط. تحقق من توفر إحدى الخانات الثلاث، وأن الملف محلي غير مكرر، يدعم العربية وحجمه لا يتجاوز ٤ ميبيبايت.",L"Import failed. Check that a slot is available, the local font is distinct, supports Arabic, and is at most 4 MiB.");
}
static void CollectImport(BOOL shutdown){
    FontImport *t=&pendingFont;
    if(!t->thread || WaitForSingleObject(t->thread,shutdown?INFINITE:0)!=WAIT_OBJECT_0)return;
    DWORD code=1;GetExitCodeThread(t->thread,&code);
    CloseHandle(t->thread);CloseHandle(t->cancel);
    if(!shutdown)KillTimer(g_hMain,FONT_POLL);
    BOOL active=!shutdown && ui && !discardFont;
    BOOL ok=active && code==0 && AdoptFont(t);
    if(t->clean[0])DeleteFileW(t->clean);
    ZeroMemory(t,sizeof(*t));
    if(active){ImportControls(FALSE);if(!ok)ImportError();}
    else if(!shutdown && ui)ImportControls(FALSE);
}
typedef struct {WCHAR directory[MAX_PATH],result[MAX_PATH];} FontPicker;
static BOOL BrowseFontFolder(HWND dialog,FontPicker *p,const WCHAR *dir) {
    if(!LocalFontPath(dir))return FALSE;
    WCHAR pattern[MAX_PATH];size_t len=wcslen(dir);
    if(swprintf(pattern,MAX_PATH,L"%ls%ls*",dir,dir[len-1]==L'\\'?L"":L"\\")<0)return FALSE;
    SetDlgItemTextW(dialog,IDC_LOCAL_PATH,dir);
    HWND list=GetDlgItem(dialog,IDC_LOCAL_LIST);
    SendMessageW(list,LB_RESETCONTENT,0,0);
    wcscpy(p->directory,dir);
    WIN32_FIND_DATAW entry;
    HANDLE h=FindFirstFileW(pattern,&entry);
    if(h==INVALID_HANDLE_VALUE)return TRUE;
    do {
        if(entry.dwFileAttributes&FONT_UNAVAILABLE || !wcscmp(entry.cFileName,L".") || !wcscmp(entry.cFileName,L".."))continue;
        BOOL folder=(entry.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)!=0;
        if(!folder && !FontSuffix(entry.cFileName))continue;
        int row=(int)SendMessageW(list,LB_ADDSTRING,0,(LPARAM)entry.cFileName);
        if(row>=0)SendMessageW(list,LB_SETITEMDATA,row,folder);
    } while(FindNextFileW(h,&entry));
    FindClose(h);return TRUE;
}
static INT_PTR CALLBACK PickerProc(HWND dialog,UINT msg,WPARAM wp,LPARAM lp) {
    FontPicker *p=(FontPicker*)GetWindowLongPtrW(dialog,DWLP_USER);
    if(msg==WM_INITDIALOG){
        p=(FontPicker*)lp;SetWindowLongPtrW(dialog,DWLP_USER,(LONG_PTR)p);
        SetWindowTextW(dialog,UiT(L"استيراد خط محلي",L"Import local font"));
        SetDlgItemTextW(dialog,IDOK,UiT(L"فتح",L"Open"));
        SetDlgItemTextW(dialog,IDCANCEL,UiT(L"إلغاء",L"Cancel"));
        SetDlgItemTextW(dialog,IDC_PARENT,UiT(L"المجلد الأعلى",L"Up one folder"));
        SetDlgItemTextW(dialog,IDC_PICK_HINT,UiT(L"اختر ملف TTF أو OTF من قرص محلي. تتضمن النسخة الاحتياطية مرجع الخط الشخصي. احتفظ بالملف الأصلي للاستعادة.",L"Choose a local TTF or OTF. Backups store a personal font reference. Keep the original file to restore it."));
        WCHAR first[4]={0};HWND drives=GetDlgItem(dialog,IDC_DRIVES);
        DWORD mask=GetLogicalDrives();
        for(int i=0;i<26;i++)if(mask&(1u<<i)){
            WCHAR root[4]={(WCHAR)(L'A'+i),L':',L'\\',0};
            UINT type=GetDriveTypeW(root);if(type!=DRIVE_FIXED&&type!=DRIVE_REMOVABLE)continue;
            int row=(int)SendMessageW(drives,CB_ADDSTRING,0,(LPARAM)root);
            if(!first[0] || towupper(g_exeDir[0])==root[0]){
                wcscpy(first,root);SendMessageW(drives,CB_SETCURSEL,row,0);
            }
        }
        WCHAR local[MAX_PATH];wcscpy(local,g_exeDir);
        size_t len=wcslen(local);if(len>3)local[len-1]=0;
        if(!BrowseFontFolder(dialog,p,local) && first[0])BrowseFontFolder(dialog,p,first);
        return TRUE;
    }
    if(msg==WM_CLOSE || (msg==WM_COMMAND && LOWORD(wp)==IDCANCEL)){EndDialog(dialog,0);return TRUE;}
    if(msg!=WM_COMMAND || !p)return FALSE;
    WCHAR path[MAX_PATH];
    int id=LOWORD(wp);
    if(id==IDC_DRIVES && HIWORD(wp)==CBN_SELCHANGE){
        GetDlgItemTextW(dialog,id,path,MAX_PATH);BrowseFontFolder(dialog,p,path);return TRUE;
    }
    if(id==IDC_PARENT){
        wcscpy(path,p->directory);
        WCHAR *last=wcsrchr(path,L'\\');if(last && last>=path+2){last[last==path+2?1:0]=0;BrowseFontFolder(dialog,p,path);}
        return TRUE;
    }
    if(id!=IDOK && !(id==IDC_LOCAL_LIST && HIWORD(wp)==LBN_DBLCLK))return FALSE;
    HWND list=GetDlgItem(dialog,IDC_LOCAL_LIST);int row=(int)SendMessageW(list,LB_GETCURSEL,0,0);
    if(row<0)return TRUE;
    WCHAR name[MAX_PATH];SendMessageW(list,LB_GETTEXT,row,(LPARAM)name);
    if(swprintf(path,MAX_PATH,L"%ls%ls%ls",p->directory,p->directory[wcslen(p->directory)-1]==L'\\'?L"":L"\\",name)<0)return TRUE;
    if(SendMessageW(list,LB_GETITEMDATA,row,0))BrowseFontFolder(dialog,p,path);
    else if(LocalFontPath(path)){wcscpy(p->result,path);EndDialog(dialog,IDOK);}
    return TRUE;
}
static void ChoosePersonalFont(void){
    if(pendingFont.thread){CancelImport();return;}
    FontPicker pick={0};
    if(DialogBoxParamW(g_hInst,MAKEINTRESOURCEW(IDD_FONT_PICK),ui->window,PickerProc,(LPARAM)&pick)!=IDOK)return;
    FontImport *t=&pendingFont;
    if(t->thread)return;
    wcscpy(t->source,pick.result);discardFont=FALSE;
    t->cancel=CreateEventW(NULL,TRUE,FALSE,NULL);
    if(t->cancel && SetTimer(g_hMain,FONT_POLL,60,NULL))
        t->thread=CreateThread(NULL,0,ImportWorker,t,0,NULL);
    if(!t->thread){
        KillTimer(g_hMain,FONT_POLL);
        if(t->cancel)CloseHandle(t->cancel);
        ZeroMemory(t,sizeof(*t));ImportError();return;
    }
    ImportControls(TRUE);
}
static void RemovePersonalFont(void){
    int i=ui->draft.fontIndex-FONT_PERSONAL;
    if(i<0 || i>=PERSONAL_SLOTS)return;
    if(ui->preview){ReleasePreviewFont(ui->preview);ui->preview=NULL;}
    if(stagedFont[i][0]){DeleteFileW(stagedFont[i]);stagedFont[i][0]=0;}
    ZeroMemory(&ui->draft.personal[i],sizeof(PersonalFont));ui->draft.fontIndex=FONT_DEFAULT;
    ui->dirty=TRUE;UiStrings();UiPreview();
}
