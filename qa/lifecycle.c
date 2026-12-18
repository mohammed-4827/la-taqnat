/* Run against a private copy prepared by run-lifecycle.ps1; startup stays disabled. */
#include <windows.h>
#include <stdio.h>
#include <wchar.h>
#include <stdlib.h>

static PROCESS_INFORMATION app;
static HWND mainWindow, popup;
static wchar_t desktopName[64];
static int failures;

static void check(const char *name, BOOL ok) {
    printf("%s  %s\n", ok?"PASS":"FAIL", name); fflush(stdout);
    if (!ok) ++failures;
}
static BOOL launch(const wchar_t *exe, PROCESS_INFORMATION *pi) {
    STARTUPINFOW si={.cb=sizeof(si), .lpDesktop=desktopName};
    return CreateProcessW(exe,NULL,NULL,NULL,FALSE,0,NULL,NULL,&si,pi);
}
static HWND findOwned(const wchar_t *cls) {
    HWND win=NULL;
    while ((win=FindWindowExW(NULL,win,cls,NULL))) {
        DWORD pid=0; GetWindowThreadProcessId(win,&pid);
        if (pid==app.dwProcessId) return win;
    }
    return NULL;
}
static HWND waitWindow(const wchar_t *cls,DWORD ms) {
    DWORD began=GetTickCount(); HWND w=NULL;
    while (!w && GetTickCount()-began<ms) {w=findOwned(cls); if(!w) Sleep(20);}
    return w;
}
static int act(UINT msg,WPARAM w,LPARAM l) {
    DWORD_PTR value;
    return SendMessageTimeoutW(mainWindow,msg,w,l,SMTO_ABORTIFHUNG,3000,&value)!=0;
}
static void closeSettings(HWND w) {
    if(w) {PostMessageW(w,WM_COMMAND,IDCANCEL,0); for(int i=0;i<100 && IsWindow(w);i++) Sleep(20);}
}
int wmain(int argc,wchar_t **argv) {
    if (argc!=2) return 2;
    swprintf(desktopName,64,L"LaTaqnatQA%lu",GetCurrentProcessId());
    HDESK desktop=CreateDesktopW(desktopName,NULL,NULL,0,GENERIC_ALL,NULL);
    /* Check for collisions on the private test desktop, not the user's desktop. */
    if(!desktop || !SetThreadDesktop(desktop) ||
       FindWindowW(L"LaTaqnatMain",NULL) || !launch(argv[1],&app)) return 2;
    mainWindow=waitWindow(L"LaTaqnatMain",7000); popup=waitWindow(L"LaTaqnatPopup",2000);
    check("Hidden top-level controller and single persistent popup",mainWindow && popup && !IsWindowVisible(mainWindow) && !IsWindowVisible(popup));
    if(!mainWindow || !popup) goto done;
    PROCESS_INFORMATION another={0};
    if(!launch(argv[1],&another)) goto done;
    check("Second launch exits and requests settings on first process",
        WaitForSingleObject(another.hProcess,6000)==WAIT_OBJECT_0 && waitWindow(L"#32770",3000));
    CloseHandle(another.hProcess); CloseHandle(another.hThread);
    closeSettings(findOwned(L"#32770"));
    act(WM_APP+1,1,WM_LBUTTONUP); act(WM_APP+1,1,WM_LBUTTONDBLCLK); act(WM_APP+1,1,WM_LBUTTONUP);
    Sleep(GetDoubleClickTime()+120);
    HWND settings=findOwned(L"#32770");
    check("Tray double click opens settings without displaying a reminder",settings && !IsWindowVisible(popup));
    closeSettings(settings);
    act(WM_COMMAND,2003,0);
    act(WM_COMMAND,2002,0);
    check("Manual display while paused",IsWindowVisible(popup));
    LONG_PTR ex=GetWindowLongPtrW(popup,GWL_EXSTYLE);
    check("Popup topmost and does not activate",(ex&WS_EX_TOPMOST) && (ex&WS_EX_NOACTIVATE) && GetForegroundWindow()!=popup);
    RECT rect; GetWindowRect(popup,&rect);
    MONITORINFO mi={sizeof(mi)}; GetMonitorInfoW(MonitorFromWindow(popup,MONITOR_DEFAULTTONEAREST),&mi);
    check("Popup bounded by work area",rect.left>=mi.rcWork.left && rect.top>=mi.rcWork.top && rect.right<=mi.rcWork.right && rect.bottom<=mi.rcWork.bottom);
    act(WM_COMMAND,2002,0); check("Replacement reuses popup HWND",IsWindowVisible(popup) && findOwned(L"LaTaqnatPopup")==popup);
    SendMessageW(popup,WM_LBUTTONUP,0,0);
    check("Click dismisses popup",!IsWindowVisible(popup));
    act(WM_COMMAND,2002,0);
    check("Both limited entries exhausted, third display skipped",!IsWindowVisible(popup));
    act(RegisterWindowMessageW(L"TaskbarCreated"),0,0);
    act(WM_POWERBROADCAST,PBT_APMRESUMEAUTOMATIC,0);
    check("Simulated shell and power deliveries leave controller alive and paused",
        !IsWindowVisible(popup) && WaitForSingleObject(app.hProcess,200)==WAIT_TIMEOUT);
done:
    if(mainWindow) PostMessageW(mainWindow,WM_COMMAND,2004,0);
    if(WaitForSingleObject(app.hProcess,3000)!=WAIT_OBJECT_0) {TerminateProcess(app.hProcess,3); ++failures;}
    DWORD result=1; GetExitCodeProcess(app.hProcess,&result);check("Normal process exit",result==0);
    CloseHandle(app.hProcess);CloseHandle(app.hThread);
    return failures!=0;
}
