/* Isolated Windows x64 benchmark driver. Compiled as its own console program. */
#ifndef UNICODE
#define UNICODE
#endif
#define _UNICODE
#define PSAPI_VERSION 1
#ifdef LAT_ENDURANCE
#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>
#endif
#include <windows.h>
#include <winternl.h>
#include <psapi.h>
#include <stdio.h>
#include <wchar.h>
#include <stdint.h>
#include <stdlib.h>

static PROCESS_INFORMATION child;
static HDESK desk;
static HWND ctl, popup;
static const wchar_t *controllerClass, *popupClass;
static const int showId=2002, settingsId=2001, exitId=2004;
static int interval, motion, rep;
static LARGE_INTEGER frequency;
static const char *build;
static double start;

static double now(void) {
    LARGE_INTEGER n; QueryPerformanceCounter(&n);
    return 1000.0*n.QuadPart/frequency.QuadPart;
}
_Noreturn static void die(const char *why) {
    fprintf(stderr,"Observer: %s (system error %lu)\n",why,GetLastError());
    if(child.hProcess && WaitForSingleObject(child.hProcess,0)==WAIT_TIMEOUT)
        TerminateProcess(child.hProcess,3);
    exit(3);
}
static HWND owned(HWND parent,const wchar_t *name,BOOL visible) {
    HWND w=NULL;
    while((w=FindWindowExW(parent,w,name,NULL))!=NULL) {
        DWORD pid=0; GetWindowThreadProcessId(w,&pid);
        if(pid==child.dwProcessId && (!visible || IsWindowVisible(w))) return w;
    }
    return NULL;
}
static HWND dialog(void) {return owned(NULL,L"#32770",TRUE);}
static void waitReady(void) {
    double end=now()+10000;
    do {
        ctl=owned(HWND_MESSAGE,controllerClass,FALSE);
        if(!ctl) ctl=owned(NULL,controllerClass,FALSE);
        popup=owned(NULL,popupClass,FALSE);
        if(ctl && popup) return;
        if(WaitForSingleObject(child.hProcess,2)==WAIT_OBJECT_0) break;
    } while(now()<end);
    die("owned controller/popup missing; app may already be running");
}
static HWND waitDialog(BOOL state) {
    double end=now()+5000;
    do {HWND w=dialog(); if(!!w==!!state) return w; Sleep(4);} while(now()<end);
    die("dialog state timed out"); return NULL;
}
static void popupState(BOOL state, DWORD timeout) {
    double end=now()+timeout;
    do {if(!!IsWindowVisible(popup)==!!state) return; Sleep(8);} while(now()<end);
    die("popup state timed out");
}
static void command(HWND w,int id) {if(!PostMessageW(w,WM_COMMAND,id,0)) die("PostMessage");}
static uint64_t ticks(FILETIME f) {ULARGE_INTEGER u; u.LowPart=f.dwLowDateTime; u.HighPart=f.dwHighDateTime; return u.QuadPart;}

/* Count switches for the primary GUI thread, preserving identity when worker
   threads exit. This is dispatch activity, not a timer or machine wake count. */
typedef NTSTATUS (NTAPI *QueryInfo)(ULONG,PVOID,ULONG,PULONG);
static QueryInfo query;
static char *systemData;
static ULONG capacity=1024*1024;
static ULONG switches(ULONG *threads) {
    ULONG need=0; NTSTATUS status=query(5,systemData,capacity,&need);
    if(status==(NTSTATUS)0xc0000004L) {
        capacity=need+256*1024;
        char *grown=(char*)realloc(systemData,capacity); if(!grown) die("counter buffer");
        systemData=grown; status=query(5,systemData,capacity,&need);
    }
    if(status<0) die("thread counters");
    for(char *p=systemData;;) {
        PSYSTEM_PROCESS_INFORMATION task=(void*)p;
        if((ULONG_PTR)task->UniqueProcessId==child.dwProcessId) {
            SYSTEM_THREADS *ths=(SYSTEM_THREADS*)(task+1); *threads=task->NumberOfThreads;
            for(ULONG i=0;i<*threads;i++) if((ULONG_PTR)ths[i].ClientId.UniqueThread==child.dwThreadId)
                return ths[i].ContextSwitchCount;
            die("GUI thread counters");
        }
        if(!task->NextEntryOffset) break;
        p+=task->NextEntryOffset;
    }
    die("process counters"); return 0;
}
static void sample(const char *phase,double value) {
    PROCESS_MEMORY_COUNTERS_EX mem={0}; FILETIME c,e,k,u;
    IO_COUNTERS io; DWORD handles; ULONG threads; ULONG64 cycles;
    double t=now()-start;
    if(!GetProcessTimes(child.hProcess,&c,&e,&k,&u) ||
       !GetProcessMemoryInfo(child.hProcess,(PROCESS_MEMORY_COUNTERS*)&mem,sizeof(mem)) ||
       !GetProcessIoCounters(child.hProcess,&io) ||
       !GetProcessHandleCount(child.hProcess,&handles) ||
       !QueryProcessCycleTime(child.hProcess,&cycles)) die("process sample");
    DWORD gdi=GetGuiResources(child.hProcess,GR_GDIOBJECTS);
    DWORD usr=GetGuiResources(child.hProcess,GR_USEROBJECTS);
    ULONG sw=switches(&threads);
    WIN32_FILE_ATTRIBUTE_DATA file={0};
    if(!GetFileAttributesExW(L"azkar.ini",GetFileExInfoStandard,&file)) die("INI sample");
    printf("%s,%d,%d,%d,%s,%.3f,%.3f,%.4f,%llu,%llu,%llu,%lu,%lu,%lu,%lu,%lu,%llu,%llu,%llu,%lu\n",
      build,rep,interval,motion,phase,t,value,(ticks(k)+ticks(u))/10000.0,
      (unsigned long long)cycles,(unsigned long long)mem.WorkingSetSize,
      (unsigned long long)mem.PrivateUsage,handles,gdi,usr,threads,sw,
      (unsigned long long)io.WriteOperationCount,(unsigned long long)io.WriteTransferCount,
      (unsigned long long)ticks(file.ftLastWriteTime),file.nFileSizeLow);
    fflush(stdout);
}
static void openClose(int n) {
    for(int i=0;i<n;i++) {
        double begin=now(); command(ctl,settingsId); HWND d=waitDialog(TRUE);
        if(i==0) sample("settings_open",now()-begin);
        if(i==1) sample("settings_warm",now()-begin);
        command(d,IDCANCEL); waitDialog(FALSE);
        if(i==0) sample("settings_closed",0);
        if(i==1) sample("settings_after_warmup",0);
    }
    sample("settings_after_cycles",n);
}
static void memoryWindow(const char *name, DWORD duration, PSAPI_WORKING_SET_INFORMATION *ws,
                         DWORD capacityBytes, DWORD pageSize) {
    double begin=now();
    do {
        PROCESS_MEMORY_COUNTERS_EX m={0};
        if(!GetProcessMemoryInfo(child.hProcess,(void*)&m,sizeof(m)) ||
           !QueryWorkingSet(child.hProcess,ws,capacityBytes))die("active memory sample");
        SIZE_T pages=0;
        for(SIZE_T j=0;j<ws->NumberOfEntries;j++)if(!ws->WorkingSetInfo[j].Shared)pages++;
        printf("%s,%.3f,%llu,%llu,%llu\n",name,now()-start,(unsigned long long)pages*pageSize,
               (unsigned long long)m.WorkingSetSize,(unsigned long long)m.PrivateUsage);
        Sleep(100);
    }while(now()-begin<duration);
    fflush(stdout);
}
#include "../../settings_ids.h"
#include "../../resource.h"
typedef struct {
    HANDLE stop;
    SIZE_T privatePeak,workPeak,commitPeak;
    DWORD samples;
} MemoryPeak;
static DWORD WINAPI importMemory(void *param){
    MemoryPeak *peak=param;
    const DWORD cap=2*1024*1024;PSAPI_WORKING_SET_INFORMATION *ws=malloc(cap);
    if(!ws)die("import sample buffer");
    SYSTEM_INFO system;GetSystemInfo(&system);
    do {
        PROCESS_MEMORY_COUNTERS_EX m={0};
        if(!GetProcessMemoryInfo(child.hProcess,(void*)&m,sizeof m) || !QueryWorkingSet(child.hProcess,ws,cap))die("import memory");
        SIZE_T resident=0;
        for(SIZE_T j=0;j<ws->NumberOfEntries;j++)if(!ws->WorkingSetInfo[j].Shared)resident+=system.dwPageSize;
        peak->privatePeak=max(peak->privatePeak,resident);peak->workPeak=max(peak->workPeak,m.WorkingSetSize);
        peak->commitPeak=max(peak->commitPeak,m.PrivateUsage);peak->samples++;
    }while(WaitForSingleObject(peak->stop,5)==WAIT_TIMEOUT);
    free(ws);return 0;
}
static void exerciseImport(HWND settings,int slot,const WCHAR *name){
    HWND combo=GetDlgItem(settings,UI_IMAGE_SLOT);
    SendMessageW(combo,CB_SETCURSEL,slot,0);
    SendMessageW(settings,WM_COMMAND,MAKEWPARAM(UI_IMAGE_SLOT,CBN_SELCHANGE),(LPARAM)combo);
    command(settings,UI_IMAGE_ADD);
    double limit=now()+6000;HWND pick=NULL,list=NULL;
    do{
        pick=FindWindowExW(NULL,NULL,L"#32770",NULL);
        while(pick){
            DWORD owner=0;GetWindowThreadProcessId(pick,&owner);
            if(owner==child.dwProcessId && IsWindowVisible(pick) && (list=GetDlgItem(pick,IDC_LOCAL_LIST)))break;
            pick=FindWindowExW(NULL,pick,L"#32770",NULL);
        }
        if(!list)Sleep(10);
    }while(!list && now()<limit);
    if(!list)die("local image picker missing");
    WCHAR dir[MAX_PATH];GetCurrentDirectoryW(MAX_PATH,dir);
    for(WCHAR *part=dir+3;*part;){
        WCHAR *separator=wcschr(part,L'\\');if(separator)*separator=0;
        LRESULT row=SendMessageW(list,LB_FINDSTRINGEXACT,(WPARAM)-1,(LPARAM)part);
        if(row==LB_ERR)die("missing local fixture directory");
        SendMessageW(list,LB_SETCURSEL,row,0);SendMessageW(pick,WM_COMMAND,IDOK,0);
        if(!separator)break;part=separator+1;
    }
    LRESULT row=SendMessageW(list,LB_FINDSTRINGEXACT,(WPARAM)-1,(LPARAM)name);
    if(row==LB_ERR)die("missing import fixture");
    SendMessageW(list,LB_SETCURSEL,row,0);command(pick,IDOK);
    limit=now()+8000;
    while(now()<limit){
        WCHAR title[150]={0};SendMessageW(combo,CB_GETLBTEXT,slot,(LPARAM)title);
        if(!IsWindow(pick) && wcsstr(title,name))return;
        Sleep(8);
    }
    die("image import not reflected in draft");
}
static volatile LONG keepBusy;
#ifdef LAT_ENDURANCE
/* The observer only retains counts for processes inside this test's job. */
typedef struct {
    HANDLE stop,job;
    unsigned samples, tcp4, tcp6, udp4, udp6, maxProcesses;
} EndpointSamples;

static BOOL ownedByJob(const JOBOBJECT_BASIC_PROCESS_ID_LIST *ids,DWORD pid) {
    for(DWORD i=0;i<ids->NumberOfProcessIdsInList;++i)
        if(ids->ProcessIdList[i]==pid)return TRUE;
    return FALSE;
}
static DWORD WINAPI observeEndpoints(void *param) {
    EndpointSamples *counts=param;
    DWORD capacityBytes=65536;
    void *buffer=malloc(capacityBytes);
    if(!buffer)die("endpoint table allocation");
    do {
        struct {JOBOBJECT_BASIC_PROCESS_ID_LIST ids; ULONG_PTR extra[31];} jobIds={0};
        if(!QueryInformationJobObject(counts->job,JobObjectBasicProcessIdList,&jobIds,sizeof(jobIds),NULL))
            die("job process identities");
        counts->maxProcesses=max(counts->maxProcesses,jobIds.ids.NumberOfProcessIdsInList);
        for(int table=0;table<4;++table){
            DWORD family=table%2?AF_INET6:AF_INET;
            for(;;){
                DWORD bytes=capacityBytes;
                DWORD status=table<2?
                    GetExtendedTcpTable(buffer,&bytes,FALSE,family,TCP_TABLE_OWNER_PID_ALL,0):
                    GetExtendedUdpTable(buffer,&bytes,FALSE,family,UDP_TABLE_OWNER_PID,0);
                if(status==NO_ERROR)break;
                if(status!=ERROR_INSUFFICIENT_BUFFER || bytes<=capacityBytes) {
                    SetLastError(status);die("endpoint table read");
                }
                capacityBytes=bytes+4096;
                buffer=realloc(buffer,capacityBytes);
                if(!buffer)die("endpoint table growth");
            }
            DWORD entries=*(DWORD *)buffer;
            for(DWORD i=0;i<entries;++i){
                switch(table){
                    case 0: counts->tcp4+=ownedByJob(&jobIds.ids,((MIB_TCPTABLE_OWNER_PID *)buffer)->table[i].dwOwningPid);break;
                    case 1: counts->tcp6+=ownedByJob(&jobIds.ids,((MIB_TCP6TABLE_OWNER_PID *)buffer)->table[i].dwOwningPid);break;
                    case 2: counts->udp4+=ownedByJob(&jobIds.ids,((MIB_UDPTABLE_OWNER_PID *)buffer)->table[i].dwOwningPid);break;
                    case 3: counts->udp6+=ownedByJob(&jobIds.ids,((MIB_UDP6TABLE_OWNER_PID *)buffer)->table[i].dwOwningPid);break;
                }
            }
        }
        counts->samples++;
    }while(WaitForSingleObject(counts->stop,100)==WAIT_TIMEOUT);
    free(buffer);
    return 0;
}
#endif
static DWORD WINAPI busyCore(void *unused){
    SetThreadPriority(GetCurrentThread(),THREAD_PRIORITY_BELOW_NORMAL);
    (void)unused;volatile ULONG state=1;
    while(InterlockedCompareExchange(&keepBusy,1,1))
        for(int i=0;i<100000;i++)state=state*1664525u+1013904223u;
    return state;
}
int wmain(int argc,wchar_t **argv) {
    if(argc!=7 && argc!=8){fprintf(stderr,"observer FULL_EXE baseline|candidate interval motion rep mode [cycles]\n"); return 2;}
    int cycleCount=argc==8?_wtoi(argv[7]):6;
    if(cycleCount<1 || cycleCount>250)return 2;
    BOOL baseline=wcscmp(argv[2],L"baseline")==0;
    build=baseline?"baseline":"candidate";
    controllerClass=baseline?L"AzkarNotifierMain":L"LaTaqnatMain";
    popupClass=baseline?L"AzkarNotifierPopup":L"LaTaqnatPopup";
    interval=_wtoi(argv[3]); motion=_wtoi(argv[4]); rep=_wtoi(argv[5]);
    BOOL longWait=_wtoi(argv[6])!=0;
    QueryPerformanceFrequency(&frequency);
    query=(QueryInfo)(uintptr_t)GetProcAddress(GetModuleHandleW(L"ntdll"),"NtQuerySystemInformation");
    systemData=(char*)malloc(capacity); if(!systemData || !query) die("NT counters");
    wchar_t deskName[96]; swprintf(deskName,96,L"LaTaqnatBench_%lu_%llu",GetCurrentProcessId(),GetTickCount64());
    desk=CreateDesktopW(deskName,NULL,NULL,0,GENERIC_ALL,NULL);
    if(!desk || !SetThreadDesktop(desk)) die("private desktop");
    HANDLE job=CreateJobObjectW(NULL,NULL); JOBOBJECT_EXTENDED_LIMIT_INFORMATION limit={0};
    limit.BasicLimitInformation.LimitFlags=JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    if(!job || !SetInformationJobObject(job,JobObjectExtendedLimitInformation,&limit,sizeof(limit))) die("job setup");
    STARTUPINFOW si={0}; si.cb=sizeof(si); si.lpDesktop=deskName;
    start=now();
    if(!CreateProcessW(argv[1],NULL,NULL,NULL,FALSE,CREATE_SUSPENDED,NULL,NULL,&si,&child)) die("launch");
    if(!AssignProcessToJobObject(job,child.hProcess)) die("job ownership");
    ResumeThread(child.hThread);
    waitReady(); double ready=now()-start;
    if(!wcscmp(argv[6],L"shipped")){
        popupState(TRUE,120000);
        ULONGLONG first=GetTickCount64();
        popupState(FALSE,12000);
        printf("1,%llu,%llu\n",first,GetTickCount64());
        command(ctl,exitId);
        DWORD status;
        if(WaitForSingleObject(child.hProcess,5000)!=WAIT_OBJECT_0 ||
           !GetExitCodeProcess(child.hProcess,&status) || status)die("shipped exit");
        return 0;
    }
#ifdef LAT_ENDURANCE
    if(!wcscmp(argv[6],L"endurance")){
        SendMessageW(ctl,WM_COMMAND,2003,0);
        EndpointSamples endpoints={.stop=CreateEventW(NULL,TRUE,FALSE,NULL),.job=job};
        MemoryPeak peak={.stop=CreateEventW(NULL,TRUE,FALSE,NULL)};
        HANDLE monitor=CreateThread(NULL,0,observeEndpoints,&endpoints,0,NULL);
        HANDLE memory=CreateThread(NULL,0,importMemory,&peak,0,NULL);
        if(!monitor || !memory || !peak.stop || !endpoints.stop)die("endurance monitors");
        HWND initial=popup;
        sample("baseline",0);
        for(int i=1;i<=1000;++i){
            command(ctl,showId);popupState(TRUE,5000);
            if(!PostMessageW(popup,WM_LBUTTONUP,0,0))die("endurance dismissal");
            popupState(FALSE,5000);
            if(i%10)continue;
            command(ctl,settingsId);
            HWND dialogWindow=waitDialog(TRUE);
            command(dialogWindow,IDCANCEL);waitDialog(FALSE);
            DWORD_PTR result;
            if(!SendMessageTimeoutW(ctl,WM_NULL,0,0,SMTO_ABORTIFHUNG,5000,&result))die("endurance barrier");
            if(owned(NULL,popupClass,FALSE)!=initial)die("popup identity changed");
            sample("after_close",i);
            fflush(stdout);
        }
        Sleep(3000);
        sample("settled",1000);
        SetEvent(peak.stop);SetEvent(endpoints.stop);
        if(WaitForSingleObject(monitor,5000)!=WAIT_OBJECT_0 || WaitForSingleObject(memory,5000)!=WAIT_OBJECT_0)
            die("endurance monitor timeout");
        printf("memory,%lu,%llu,%llu,%llu\n",peak.samples,(unsigned long long)peak.privatePeak,
               (unsigned long long)peak.workPeak,(unsigned long long)peak.commitPeak);
        printf("endpoints,%u,%u,%u,%u,%u,%u\n",endpoints.samples,endpoints.tcp4,endpoints.tcp6,
               endpoints.udp4,endpoints.udp6,endpoints.maxProcesses);
        command(ctl,exitId);
        DWORD status;
        if(WaitForSingleObject(child.hProcess,5000)!=WAIT_OBJECT_0 ||
           !GetExitCodeProcess(child.hProcess,&status) || status)die("endurance exit");
        printf("clean_exit,0\n");
        return 0;
    }
#endif
    if(!wcscmp(argv[6],L"burst")){
        enum { launches=24 };
        HANDLE peers[launches]={0};
        for(int i=0;i<launches;i++){
            PROCESS_INFORMATION next={0};
            const wchar_t *exe=(i%2==0)?argv[1]:L".\\peer.exe";
            if(!CreateProcessW(exe,NULL,NULL,NULL,FALSE,CREATE_SUSPENDED,NULL,NULL,&si,&next))die("burst create");
            if(!AssignProcessToJobObject(job,next.hProcess))die("burst job");
            peers[i]=next.hProcess;ResumeThread(next.hThread);CloseHandle(next.hThread);
        }
        if(WaitForMultipleObjects(launches,peers,TRUE,15000)!=WAIT_OBJECT_0)die("burst secondary timeout");
        for(int i=0;i<launches;i++){
            DWORD code;
            if(!GetExitCodeProcess(peers[i],&code) || code!=0)die("burst secondary exit code");
            CloseHandle(peers[i]);
        }
        HWND settings=waitDialog(TRUE); DWORD_PTR response=0;
        if(!SendMessageTimeoutW(ctl,WM_NULL,0,0,SMTO_ABORTIFHUNG,5000,&response))die("burst primary timeout");
        int dialogs=0; HWND other=NULL;
        while((other=FindWindowExW(NULL,other,L"#32770",NULL))){
            DWORD pid; GetWindowThreadProcessId(other,&pid);
            if(pid==child.dwProcessId && IsWindowVisible(other))dialogs++;
        }
        if(dialogs!=1 || IsWindowVisible(popup))die("burst window state");
        command(settings,IDCANCEL);waitDialog(FALSE);command(ctl,exitId);
        if(WaitForSingleObject(child.hProcess,5000)!=WAIT_OBJECT_0)die("burst primary exit");
        DWORD code;
        if(!GetExitCodeProcess(child.hProcess,&code)||code!=0)die("burst primary exit code");
        printf("%d secondary launches, 12 per architecture, all exit codes zero, one Settings window, no visible reminder\n",launches);
        return 0;
    }
    if(!wcscmp(argv[6],L"frame")){
        HWND edit=CreateWindowExW(0,L"EDIT",L"ordinary desktop text / keyboard focus",WS_POPUP|WS_VISIBLE,
            0,0,850,450,NULL,NULL,GetModuleHandleW(NULL),NULL);
        if(!edit)die("underlay");SetForegroundWindow(edit);SetFocus(edit);
        HWND prior=GetFocus();
        Sleep(1500);
        for(int pass=0;pass<2;pass++){
            command(ctl,showId);popupState(TRUE,3000);Sleep(1100);
            BYTE alpha=0;DWORD flags=0;COLORREF key;
            if(!GetLayeredWindowAttributes(popup,&key,&alpha,&flags))die("alpha");
            LONG_PTR style=GetWindowLongPtrW(popup,GWL_EXSTYLE);
            printf("dwellAlpha=%u, flags=%lu, TOPMOST=%d, NOACTIVATE=%d, priorFocusOnEdit=%d, focusRetained=%d, foregroundPopup=%d\n",
                (unsigned)alpha,flags,!!(style&WS_EX_TOPMOST),!!(style&WS_EX_NOACTIVATE),prior==edit,GetFocus()==edit,GetForegroundWindow()==popup);
            if(alpha!=255 || !(style&WS_EX_TOPMOST) || !(style&WS_EX_NOACTIVATE) || prior!=edit || GetFocus()!=edit || GetForegroundWindow()==popup)die("dwell opacity/focus");
            RECT r;GetClientRect(popup,&r);int w=r.right,h=r.bottom;
            HDC mem=CreateCompatibleDC(NULL);
            BITMAPINFO bi={0};bi.bmiHeader=(BITMAPINFOHEADER){sizeof(BITMAPINFOHEADER),w,-h,1,32,BI_RGB};
            void *px=NULL;HBITMAP bm=CreateDIBSection(mem,&bi,DIB_RGB_COLORS,&px,NULL,0);
            HGDIOBJ prev=SelectObject(mem,bm);
            if(!PrintWindow(popup,mem,2))die("capture");
            GdiFlush();FILE *bmp=_wfopen(pass?L"repeat.bmp":L"dwell.bmp",L"wb");if(!bmp)die("dwell snapshot");
            BITMAPFILEHEADER head={0x4d42,54+w*h*4,0,0,54};
            fwrite(&head,14,1,bmp);fwrite(&bi.bmiHeader,40,1,bmp);fwrite(px,4,w*h,bmp);fclose(bmp);
            SelectObject(mem,prev);DeleteObject(bm);DeleteDC(mem);
            popupState(FALSE,10000);
        }
        DestroyWindow(edit);command(ctl,exitId);
        if(WaitForSingleObject(child.hProcess,5000)!=WAIT_OBJECT_0)die("frame exit");
        return 0;
    }
    if(!wcscmp(argv[6],L"imports")){
        SendMessageW(ctl,WM_COMMAND,2003,0);
        for(int i=0;i<12;i++){
            command(ctl,settingsId);HWND settings=waitDialog(TRUE);
            MemoryPeak peak={0};peak.stop=CreateEventW(NULL,TRUE,FALSE,NULL);
            HANDLE watcher=CreateThread(NULL,0,importMemory,&peak,0,NULL);
            if(!peak.stop || !watcher)die("import observer");
            exerciseImport(settings,i%3,L"four-million.png");
            exerciseImport(settings,i%3,L"orientation.jpg");
            SetEvent(peak.stop);WaitForSingleObject(watcher,5000);CloseHandle(watcher);CloseHandle(peak.stop);
            printf("import,%d,%lu,%llu,%llu,%llu\n",i+1,peak.samples,(unsigned long long)peak.privatePeak,
                (unsigned long long)peak.workPeak,(unsigned long long)peak.commitPeak);
            command(settings,IDCANCEL);waitDialog(FALSE);sample("retained",i+1);
        }
        command(ctl,exitId);if(WaitForSingleObject(child.hProcess,5000)!=WAIT_OBJECT_0)die("import exit");
        return 0;
    }
    if(!wcscmp(argv[6],L"deadlines") || !wcscmp(argv[6],L"loaded") || !wcscmp(argv[6],L"pause15")){
        HANDLE workers[2]={0};
        FILETIME idle0,kernel0,user0;
        if(!wcscmp(argv[6],L"loaded")){
            if(!GetSystemTimes(&idle0,&kernel0,&user0))die("initial system CPU sample");
            keepBusy=1;
            for(int i=0;i<2;i++){workers[i]=CreateThread(NULL,0,busyCore,NULL,0,NULL);if(!workers[i])die("load worker");}
        }
        if(!wcscmp(argv[6],L"pause15")){
            SendMessageW(ctl,WM_COMMAND,2020,0);
            ULONGLONG begin=GetTickCount64();
            while(GetTickCount64()-begin<900000){if(IsWindowVisible(popup))die("popup while paused");Sleep(500);}
            popupState(TRUE,(interval+6)*1000);popupState(FALSE,10000);
            printf("pause elapsed %llu ms; scheduled display resumed\n",GetTickCount64()-begin);
        }else for(int i=0;i<10;i++){
            popupState(TRUE,(interval+7)*1000);printf("%d,%llu,",i+1,GetTickCount64());
            popupState(FALSE,12000);printf("%llu\n",GetTickCount64());fflush(stdout);
        }
        InterlockedExchange(&keepBusy,0);
        for(int i=0;i<2;i++)if(workers[i]){WaitForSingleObject(workers[i],5000);CloseHandle(workers[i]);}
        if(!wcscmp(argv[6],L"loaded")){
            FILETIME idle1,kernel1,user1;
            if(!GetSystemTimes(&idle1,&kernel1,&user1))die("final system CPU sample");
            uint64_t total=ticks(kernel1)-ticks(kernel0)+ticks(user1)-ticks(user0);
            if(!total)die("zero system CPU interval");
            fprintf(stderr,"Mean host CPU busy over 10 deadlines: %.3f%%\n",
                    100.0*(total-(ticks(idle1)-ticks(idle0)))/total);
        }
        command(ctl,exitId);if(WaitForSingleObject(child.hProcess,5000)!=WAIT_OBJECT_0)die("exit");
        return 0;
    }
    if (!wcscmp(argv[6],L"scheduled-memory")) {
        SYSTEM_INFO sys;GetSystemInfo(&sys);
        DWORD bytes=2*1024*1024;
        PSAPI_WORKING_SET_INFORMATION *ws=malloc(bytes);
        if(!ws)die("working set allocation");
        memoryWindow("tray",600,ws,bytes,sys.dwPageSize);
        popupState(TRUE,(DWORD)(interval+5)*1000);
        memoryWindow("scheduled_visible",1800,ws,bytes,sys.dwPageSize);
        popupState(FALSE,8000);
        SendMessageW(ctl,WM_COMMAND,2003,0);
        command(ctl,settingsId);HWND d=waitDialog(TRUE);
        memoryWindow("settings_visible",800,ws,bytes,sys.dwPageSize);
        command(d,IDCANCEL);waitDialog(FALSE);
        memoryWindow("after_close",900,ws,bytes,sys.dwPageSize);
        free(ws);command(ctl,exitId);
        if(WaitForSingleObject(child.hProcess,5000)!=WAIT_OBJECT_0)die("exit");
        return 0;
    }
    if (!wcscmp(argv[6],L"stress")) {
        SendMessageW(ctl,WM_COMMAND,2003,0);
        for(int i=1;i<=120;i++){
            command(ctl,showId);popupState(TRUE,3000);
            PostMessageW(popup,WM_LBUTTONUP,0,0);popupState(FALSE,3000);
            if(i%10)continue;
            command(ctl,settingsId);HWND dlg=waitDialog(TRUE);
            command(dlg,IDCANCEL);waitDialog(FALSE);
            DWORD_PTR flushed;
            if(!SendMessageTimeoutW(ctl,WM_NULL,0,0,SMTO_ABORTIFHUNG,3000,&flushed))die("stress cleanup");
            sample("after_close",i);
        }
        command(ctl,exitId);if(WaitForSingleObject(child.hProcess,5000)!=WAIT_OBJECT_0)die("exit");
        return 0;
    }
    if (!wcscmp(argv[6],L"launch")) {
        double before=now();
        command(ctl,settingsId);HWND w=waitDialog(TRUE);double firstOpen=now()-before;
        command(w,IDCANCEL);waitDialog(FALSE);
        before=now();command(ctl,settingsId);w=waitDialog(TRUE);double reopen=now()-before;
        command(w,IDCANCEL);waitDialog(FALSE);
        printf("%s,%d,%.3f,%.3f,%.3f\n",build,rep,ready,firstOpen,reopen);
        command(ctl,exitId);if(WaitForSingleObject(child.hProcess,5000)!=WAIT_OBJECT_0)die("exit");
        DWORD exitCode;
        if(!GetExitCodeProcess(child.hProcess,&exitCode) || exitCode!=0)die("launch test exit code");
        return 0;
    }
    if (!wcscmp(argv[6],L"idle") || !wcscmp(argv[6],L"idle-paused") || !wcscmp(argv[6],L"idle-enabled")) {
        SYSTEM_INFO si;GetSystemInfo(&si);
        size_t cap=2*1024*1024;
        PSAPI_WORKING_SET_INFORMATION *ws=malloc(cap);
        if(!ws)die("working set buffer");
        Sleep(7000);
        int first=!wcscmp(argv[6],L"idle-enabled")?1:0;
        int last=!wcscmp(argv[6],L"idle-paused")?0:1;
        if(first){
            command(ctl,showId);popupState(TRUE,3000);popupState(FALSE,8000);
            command(ctl,settingsId); HWND dlg=waitDialog(TRUE);command(dlg,IDCANCEL);waitDialog(FALSE);Sleep(3000);
        }
        for (int phase=first;phase<=last;phase++) {
            if(!first)SendMessageW(ctl,WM_COMMAND,2003,0);
            for(int i=0;i<=60;i++) {
                if(i)Sleep(15000);
                FILETIME c,e,k,u; ULONG64 cycles; ULONG threads; IO_COUNTERS io;
                PROCESS_MEMORY_COUNTERS_EX mem={0};
                if(!GetProcessTimes(child.hProcess,&c,&e,&k,&u) ||
                   !GetProcessMemoryInfo(child.hProcess,(void*)&mem,sizeof(mem)) ||
                   !QueryWorkingSet(child.hProcess,ws,(DWORD)cap) ||
                   !QueryProcessCycleTime(child.hProcess,&cycles) ||
                   !GetProcessIoCounters(child.hProcess,&io))die("idle sample");
                SIZE_T pages=0;
                for(SIZE_T j=0;j<ws->NumberOfEntries;j++)if(!ws->WorkingSetInfo[j].Shared)pages++;
                ULONG sw=switches(&threads);
                printf("%d,%d,%.3f,%llu,%llu,%llu,%llu,%llu,%lu,%lu,%llu\n",phase,i,now()-start,
                    (unsigned long long)(ticks(k)+ticks(u)),(unsigned long long)cycles,
                    (unsigned long long)pages*si.dwPageSize,(unsigned long long)mem.WorkingSetSize,
                    (unsigned long long)mem.PrivateUsage,threads,sw,(unsigned long long)io.WriteOperationCount);
                fflush(stdout);
            }
            if(!phase && last) {
                command(ctl,showId);popupState(TRUE,3000);popupState(FALSE,8000);
                command(ctl,settingsId); HWND dlg=waitDialog(TRUE);
                command(dlg,IDCANCEL);waitDialog(FALSE);Sleep(3000);
            }
        }
        free(ws);command(ctl,exitId);
        if(WaitForSingleObject(child.hProcess,5000)!=WAIT_OBJECT_0)die("exit");
        return 0;
    }
    if (!wcscmp(argv[6],L"cycle") || !wcscmp(argv[6],L"cold-cycle") || !wcscmp(argv[6],L"first-cycle")) {
        SYSTEM_INFO system; GetSystemInfo(&system);
        if(wcscmp(argv[6],L"first-cycle"))Sleep(2500);
        for(int i=0;i<cycleCount;i++){
            FILETIME created,exited,k0,u0,k1,u1;
            if(!GetProcessTimes(child.hProcess,&created,&exited,&k0,&u0))die("process times");
            double began=now(),previousTime=began,peak=0,peakWindow=0;
            uint64_t previousTicks=ticks(k0)+ticks(u0);
            command(ctl,showId); popupState(TRUE,3000);
            while(IsWindowVisible(popup)){
                double t=now();
                if(t-began>125000)die("notification timeout");
                if(t-previousTime>=100){
                    if(!GetProcessTimes(child.hProcess,&created,&exited,&k1,&u1))die("CPU sample");
                    uint64_t current=ticks(k1)+ticks(u1);
                    double window=t-previousTime;
                    double percent=(current-previousTicks)/10000.*100./(window*system.dwNumberOfProcessors);
                    if(percent>peak || !peakWindow){peak=percent;peakWindow=window;}
                    previousTime=t;previousTicks=current;
                }
                Sleep(4);
            }
            DWORD_PTR response;
            if(!SendMessageTimeoutW(ctl,WM_NULL,0,0,SMTO_ABORTIFHUNG,3000,&response))die("cleanup barrier");
            double elapsed=now()-began;
            if(!GetProcessTimes(child.hProcess,&created,&exited,&k1,&u1))die("process times");
            double cpu=(ticks(k1)+ticks(u1)-ticks(k0)-ticks(u0))/10000.;
            /* Upper bound for the first cycle: charge all startup + async artwork preparation CPU,
               without crediting any tray-idle wall time to the denominator. */
            if(i==0 && !wcscmp(argv[6],L"cold-cycle"))cpu=(ticks(k1)+ticks(u1))/10000.;
            printf("%s,%d,%d,%d,%.3f,%.4f,%.6f,%lu,%.6f,%.3f\n",build,rep,motion,i,elapsed,cpu,100.*cpu/(elapsed*system.dwNumberOfProcessors),system.dwNumberOfProcessors,peak,peakWindow);fflush(stdout);
        }
        command(ctl,exitId);if(WaitForSingleObject(child.hProcess,5000)!=WAIT_OBJECT_0)die("exit");
        return 0;
    }
    sample("ready",ready);
    Sleep(500);
    sample("tray_idle_start",0);
    Sleep(interval==5?2800:8000);
    sample("tray_idle_end",0);
    if(interval==5 || longWait) {
        for(int i=0;i<(interval==5?2:1);i++){
            popupState(TRUE,(DWORD)(interval+4)*1000);
            double visible=now();
            if(!i) sample("scheduled_visible",0);
            popupState(FALSE,6500); sample(i?"scheduled_end2":"scheduled_end",now()-visible);
        }
    }
    /* Pause periodic events while isolating the cost of real manual displays
       and settings cycles. Session pause is not a registry preference. */
    command(ctl,2003); Sleep(80);
    sample("manual_start",0);
    for(int i=0;i<5;i++) {
        command(ctl,showId); popupState(TRUE,2000); double visible=now();
        if(i==0) {
            popupState(FALSE,6500); sample("manual_dwell",now()-visible);
        } else {
            Sleep(motion?480:130); PostMessageW(popup,WM_LBUTTONUP,0,0); popupState(FALSE,1800);
        }
        if(i==1) sample("manual_after_warmup",0);
    }
    sample("manual_end",5);
    openClose(8);
    Sleep(350); sample("tray_final",0);
    command(ctl,exitId);
    if(WaitForSingleObject(child.hProcess,4000)!=WAIT_OBJECT_0) die("clean exit");
    DWORD code; GetExitCodeProcess(child.hProcess,&code);
    CloseHandle(child.hThread); CloseHandle(child.hProcess); CloseHandle(job);
    return code==0?0:4;
}
