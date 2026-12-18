/* GetTickCount64 includes sleep and is independent of wall-clock adjustments.
   The single waitable timer is one-shot and never requests a system wake. */
static HANDLE scheduleTimer,scheduleWait;
static VOID CALLBACK DeadlineReady(PVOID window,BOOLEAN timeout){
    (void)timeout;PostMessageW((HWND)window,WM_APP+76,0,0);
}
static ULONGLONG nextDue,pauseUntil;
static BOOL sessionLocked;
static void ArmDeadline(void){
    if(!scheduleTimer)return;
    CancelWaitableTimer(scheduleTimer);
    ULONGLONG target=g_paused?pauseUntil:nextDue;
    if(!target || sessionLocked)return;
    ULONGLONG now=GetTickCount64();LARGE_INTEGER relative;
    /* Decode only during the last half-second before an image reminder. */
    if(!g_paused && *g_cfg.artwork && !artRequested){
        if(target>now+500)target-=500;
        else RefreshArt();
    }
    relative.QuadPart=-(LONGLONG)(target>now?(target-now)*10000:1);
    SetWaitableTimer(scheduleTimer,&relative,0,NULL,NULL,FALSE);
}
static void RestartMainTimer(void){
    CancelArt();
    nextDue=GetTickCount64()+(ULONGLONG)g_cfg.intervalSec*1000;displayDeadline=nextDue;TraceEvent("armed","");ArmDeadline();
}
static void FirstReminder(void){
    nextDue=GetTickCount64()+(ULONGLONG)min(55,g_cfg.intervalSec)*1000;
    displayDeadline=nextDue;TraceEvent("armed","first");ArmDeadline();
}
static void CheckSchedule(void){
    ULONGLONG now=GetTickCount64();
    if(sessionLocked)return;
    if(g_paused){
        if(pauseUntil && now>=pauseUntil){g_paused=0;pauseUntil=0;RestartMainTimer();UpdateTrayTip();}
        else ArmDeadline();
        return;
    }
    if(now>=nextDue){
        displayDeadline=nextDue;TraceEvent("wake","");
        ULONGLONG period=(ULONGLONG)g_cfg.intervalSec*1000;
        nextDue+=((now-nextDue)/period+1)*period;
        if(savedPreview || !IsWindowVisible(g_hPopup))ShowNextZikr();else TraceEvent("skip","visible");
        if(artRequested && (!artLoading || !IsWindowVisible(g_hPopup)))CancelArt();
    }
    ArmDeadline();
}
static void ChangePause(BOOL pause,int minutes){
    g_paused=pause;pauseUntil=pause && minutes?GetTickCount64()+(ULONGLONG)minutes*60000:0;
    RestartMainTimer();TraceEvent(g_paused?"pause":"resume","");UpdateTrayTip();
}
static void AfterWake(void){
    if(g_paused && pauseUntil && GetTickCount64()>=pauseUntil){g_paused=FALSE;pauseUntil=0;UpdateTrayTip();}
    RestartMainTimer();
}
