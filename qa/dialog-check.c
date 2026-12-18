/* Compile against the production dialog and file I/O. The harness runs on its
   own noninteractive desktop, with a private directory and test registry key. */
#define LAT_STORAGE_TEST
#include "../main.c"
#include <shlobj.h>
static int failures, checks;
static void verify(const char *name, BOOL ok) {
    ++checks;
    if (!ok) {++failures;fprintf(stderr,"FAIL %s\n",name);}
}
static void command(int id) { SendMessageW(g_hDlg,WM_COMMAND,MAKEWPARAM(id,BN_CLICKED),(LPARAM)GetDlgItem(g_hDlg,id)); }
static void combo(int id,int index) {
    HWND w=GetDlgItem(g_hDlg,id);
    SendMessageW(w,CB_SETCURSEL,index,0);
    SendMessageW(g_hDlg,WM_COMMAND,MAKEWPARAM(id,CBN_SELCHANGE),(LPARAM)w);
}
static void row(int index) {
    HWND list=GetDlgItem(g_hDlg,IDC_LIST);
    SendMessageW(list,LB_SETCURSEL,index,0);
    SendMessageW(g_hDlg,WM_COMMAND,MAKEWPARAM(IDC_LIST,LBN_SELCHANGE),(LPARAM)list);
}
static BOOL caption(int id,const WCHAR *expected) {
    WCHAR b[600];
    GetWindowTextW(id?GetDlgItem(g_hDlg,id):g_hDlg,b,600);
    return !wcscmp(b,expected);
}
static COLORREF navigationFill(HWND button) {
    RECT r;GetClientRect(button,&r);
    HDC screen=GetDC(button),mem=CreateCompatibleDC(screen);
    HBITMAP bmp=CreateCompatibleBitmap(screen,r.right,r.bottom);
    HGDIOBJ prev=SelectObject(mem,bmp);
    SendMessageW(button,WM_PRINTCLIENT,(WPARAM)mem,PRF_CLIENT);
    COLORREF result=GetPixel(mem,8,r.bottom/2);
    SelectObject(mem,prev);DeleteObject(bmp);DeleteDC(mem);ReleaseDC(button,screen);
    return result;
}
static void render(HWND hwnd,const WCHAR *path) {
    RECT r;GetClientRect(hwnd,&r); int w=r.right,h=r.bottom;
    BITMAPINFO i={0};i.bmiHeader=(BITMAPINFOHEADER){sizeof(BITMAPINFOHEADER),w,-h,1,32,BI_RGB};
    HDC dc=CreateCompatibleDC(NULL);void *pixels=NULL;
    HBITMAP b=CreateDIBSection(dc,&i,DIB_RGB_COLORS,&pixels,NULL,0);
    HBITMAP old=SelectObject(dc,b);
    RedrawWindow(hwnd,NULL,NULL,RDW_UPDATENOW|RDW_ALLCHILDREN|RDW_INVALIDATE|RDW_ERASE);
    PrintWindow(hwnd,dc,PW_CLIENTONLY);GdiFlush();
    FILE *f=_wfopen(path,L"wb");if(f){
        BITMAPFILEHEADER head={0x4d42,54+w*h*4,0,0,54};fwrite(&head,14,1,f);
        fwrite(&i.bmiHeader,40,1,f);fwrite(pixels,4,w*h,f);fclose(f);
    }
    SelectObject(dc,old);DeleteObject(b);DeleteDC(dc);
}
static void deleteCase(int index,int count) {
    OpenSettings(); command(UI_PAGE_REMINDERS); row(index); command(IDC_BTN_DELETE);
    int survive=min(index,count-2);
    if(survive>=0){
        verify("editor synchronized",caption(IDC_EDIT_TEXT,ui->draft.items[survive].text));
        verify("stable survivor ID",ui->selected==ui->draft.items[survive].id);
        verify("limit synchronized",IsDlgButtonChecked(g_hDlg,IDC_CHK_ALWAYS)==(ui->draft.items[survive].limit?BST_UNCHECKED:BST_CHECKED));
        command(IDC_BTN_UPDATE);
    }else{
        verify("empty editor",caption(IDC_EDIT_TEXT,L""));
        verify("empty actions disabled",!IsWindowEnabled(GetDlgItem(g_hDlg,IDC_BTN_UPDATE))&&!IsWindowEnabled(GetDlgItem(g_hDlg,IDC_BTN_DELETE)));
    }
    command(IDOK);verify("saved deletion",g_cfg.count==count-1);
}
static int decision;
static LRESULT CALLBACK confirmHook(int code,WPARAM w,LPARAM l) {
    if (code==HCBT_ACTIVATE && (HWND)w != g_hDlg) {
        WCHAR cls[32];GetClassNameW((HWND)w,cls,32);
        if(!wcscmp(cls,L"#32770")) {
            BOOL yesno=GetDlgItem((HWND)w,IDNO)!=NULL;
            int id=yesno?decision:(GetDlgItem((HWND)w,IDOK)?IDOK:IDCANCEL);
            fprintf(stderr,"Modal active, answering %d\n",id);fflush(stderr);
            PostMessageW((HWND)w,WM_COMMAND,id,0);
        }
    }
    return CallNextHookEx(NULL,code,w,l);
}
static BOOL CALLBACK respond(HWND box,LPARAM unused) {
    (void)unused;
    WCHAR cls[32];GetClassNameW(box,cls,32);
    if(box==g_hDlg || wcscmp(cls,L"#32770") || !IsWindowVisible(box) || !IsWindowEnabled(box)) return TRUE;
    HWND button=GetDlgItem(box,decision);
    if(!button || !IsWindowVisible(button)) button=GetDlgItem(box,IDOK);
    if(!button || !IsWindowVisible(button)) button=GetDlgItem(box,IDCANCEL);
    if(button && IsWindowVisible(button)) PostMessageW(button,BM_CLICK,0,0);
    return TRUE;
}
static VOID CALLBACK answer(HWND w,UINT m,UINT_PTR timer,DWORD t) {
    (void)w;(void)m;(void)t;
    EnumThreadWindows(GetCurrentThreadId(),respond,0);
    (void)timer;
}
static void drop(const WCHAR *path,int button) {
    size_t n=wcslen(path);
    HGLOBAL block=GlobalAlloc(GHND,sizeof(DROPFILES)+(n+2)*sizeof(WCHAR));DROPFILES *d=GlobalLock(block);
    d->pFiles=sizeof(DROPFILES);d->fWide=TRUE;wcscpy((WCHAR*)(d+1),path);GlobalUnlock(block);
    decision=button;HHOOK hook=SetWindowsHookExW(WH_CBT,confirmHook,NULL,GetCurrentThreadId());UINT_PTR timer=SetTimer(NULL,0,50,answer);
    SendMessageW(g_hDlg,WM_DROPFILES,(WPARAM)block,0);KillTimer(NULL,timer);UnhookWindowsHookEx(hook);
}
#include "art-check.inc"
/* Hold the real decoder's posted completion so the order of events is
   deterministic, even when disk and OS bitmap caches are already warm. */
static ArtRequest *takeArtCompletion(void) {
    MSG message;
    ULONGLONG until=GetTickCount64()+10000;
    do {
        if(PeekMessageW(&message,g_hMain,WM_ART_READY,WM_ART_READY,PM_REMOVE))
            return InterlockedCompareExchangePointer(&completedArt,NULL,NULL);
        Sleep(5);
    } while(GetTickCount64()<until);
    return NULL;
}
static void checkDelayedArtwork(void) {
    g_cfg.anim=ANIM_NONE;
    g_cfg.count=1;g_cfg.items[0].limit=5;g_cfg.items[0].shown=0;
    wcscpy(g_cfg.artwork,builtInArt[0].id);
    RefreshArt();
    ArtRequest *first=takeArtCompletion();
    verify("first worker decoded artwork",first && first->bitmap && !wcscmp(first->id,builtInArt[0].id));
    if(!first)return;
    wcscpy(g_cfg.artwork,builtInArt[1].id);
    RefreshArt();
    nextDue=GetTickCount64()-1;
    CheckSchedule();
    ULONGLONG due=nextDue;
    verify("one charged readable fallback while artwork pending",IsWindowVisible(g_hPopup) &&
           visibleLogged && !shownArt && g_cfg.items[0].shown==1 && !wcscmp(g_popupText,g_cfg.items[0].text));
    MainProc(g_hMain,WM_ART_READY,0,0);
    verify("superseded completion discarded and newest request queued",!readyArt && artLoading);
    ArtRequest *latest=takeArtCompletion();
    verify("second worker decoded latest artwork",latest && latest->bitmap && !wcscmp(latest->id,builtInArt[1].id));
    if(!latest)return;
    HBITMAP expected=latest->bitmap;
    MainProc(g_hMain,WM_ART_READY,0,0);
    MainProc(g_hMain,WM_ART_READY,0,0);
    verify("late completion leaves current reminder and next deadline intact",IsWindowVisible(g_hPopup) &&
           !shownArt && readyArt==expected && g_cfg.items[0].shown==1 && nextDue==due);
    HidePopupNow();ShowNextZikr();
    verify("next reminder uses the newly ready image exactly once",visibleLogged && shownArt==expected &&
           g_cfg.items[0].shown==2 && nextDue==due);
    HidePopupNow();
}
int wmain(int argc,WCHAR **argv) {
    BOOL delayed=argc==3 && !wcscmp(argv[2],L"delayed-art");
    BOOL languageStress=argc==3 && !wcscmp(argv[2],L"language-stress");
    if(argc!=2 && !delayed && !languageStress) return 2;
    swprintf(g_exeDir,MAX_PATH,L"%ls\\",argv[1]);swprintf(g_iniPath,MAX_PATH,L"%lsazkar.ini",g_exeDir);
    swprintf(g_exePath,MAX_PATH,L"%lsLaTaqnat.exe",g_exeDir);
    swprintf(storeTestRegKey,200,L"Software\\LaTaqnat-Test-%lu",GetCurrentProcessId());
    WCHAR workstation[80];swprintf(workstation,80,L"LaTaqnatUI%lu",GetCurrentProcessId());
    HDESK desk=CreateDesktopW(workstation,NULL,NULL,0,GENERIC_ALL,NULL);
    if(!desk||!SetThreadDesktop(desk))return 2;
    g_hInst=GetModuleHandleW(NULL);INITCOMMONCONTROLSEX ic={sizeof(ic),ICC_STANDARD_CLASSES|ICC_BAR_CLASSES};InitCommonControlsEx(&ic);
    g_hMain=CreateWindowW(L"STATIC",L"",WS_POPUP,0,0,0,0,NULL,NULL,g_hInst,NULL);
    WNDCLASSW wc={0}; wc.hInstance=g_hInst;wc.lpfnWndProc=PopupProc;wc.lpszClassName=POPUP_CLASS;RegisterClassW(&wc);
    g_hPopup=CreateWindowExW(WS_EX_TOPMOST|WS_EX_LAYERED|WS_EX_NOACTIVATE,POPUP_CLASS,L"",WS_POPUP,0,0,60,50,NULL,NULL,g_hInst,NULL);
    if(!LoadConfig())return 2;
    if(delayed){
        checkDelayedArtwork();
        DestroyWindow(g_hPopup);DestroyWindow(g_hMain);
        printf("%d delayed-art checks, %d failures\n",checks,failures);
        return failures?1:0;
    }
    OpenSettings();
    CheckArtworkAddendum();
    WCHAR reference[MAX_PATH];swprintf(reference,MAX_PATH,L"%lssettings-ar.bmp",g_exeDir);
    render(g_hDlg,reference);command(IDCANCEL);
    Config initial=g_cfg;initial.count=4;initial.anim=0;initial.durationSec=120;initial.lastDate=TodayInt();
    for(int i=0;i<4;++i){Zikr *z=&initial.items[i];z->id=i+1;z->limit=i+3;z->shown=i;swprintf(z->text,MAX_TEXT,L"ذِكْر %d | QA ١٢٣",i+1);}
    if(!CommitConfig(NULL,&initial,FALSE))return 2;
    /* Use the production private collection and card measurement for each case. */
    {
        const int faces[]={0,1,2,7,8,9,10};
        const WCHAR phrases[]=L"سُبْحَانَ اللَّهِ وَبِحَمْدِهِ\r\nسُبْحَانَ اللَّهِ الْعَظِيمِ";
        HDC dc=GetDC(NULL);
        for(int f=0;f<7;f++)for(UINT dpi=96;dpi<=192;dpi+=48){
            Config card=initial;card.fontIndex=faces[f];card.fontSize=8;
            HFONT h=PreviewFont(&card,card.fontIndex,card.fontSize,dpi);
            HGDIOBJ old=SelectObject(dc,h);
            for(int mode=0;mode<4;mode++)for(int overlay=0;overlay<2;overlay++){
                card.cardMode=mode;card.overlay=overlay;
                CardLayout layout=MeasureCard(dc,&card,phrases,dpi,1400,1000,TRUE);
                verify("private Arabic family, two shaped lines, requested placement and visible bounds",
                    previewFace==faces[f] && layout.text && layout.extent.lines==2 && !layout.overflow &&
                    layout.extent.height+layout.band<=layout.h && (layout.band==0)==overlay);
                DropLayout(&layout);
            }
            SelectObject(dc,old);ReleasePreviewFont(h);
        }
        ReleaseDC(NULL,dc);
    }
    /* Exercise the combo through its native keyboard handler, with a live draft. */
    OpenSettings();command(UI_PAGE_REMINDERS);row(1);
    SendMessageW(UiChild(IDC_EDIT_TEXT),EM_SETSEL,0,-1);
    SendMessageW(UiChild(IDC_EDIT_TEXT),EM_REPLACESEL,TRUE,(LPARAM)L"ذِكر | draft 42");
    int stable=ui->selected;
    HWND language=UiChild(UI_LANGUAGE);
    int languageRounds=languageStress?100:4;
    for(int pass=0;pass<languageRounds;pass++){
        SetFocus(language);
        SendMessageW(language,CB_SHOWDROPDOWN,TRUE,0);
        SendMessageW(language,WM_KEYDOWN,VK_DOWN,0);
        verify("tentative language keeps layout stable",ui->draft.language==0);
        SendMessageW(language,WM_KEYDOWN,VK_ESCAPE,0);
        verify("Escape restores picker and Arabic layout",ui->draft.language==0 && SendMessageW(language,CB_GETCURSEL,0,0)==0);
        SendMessageW(language,CB_SHOWDROPDOWN,TRUE,0);
        SendMessageW(language,WM_KEYDOWN,VK_DOWN,0);
        SendMessageW(language,WM_KEYDOWN,VK_RETURN,0);
        RECT side,title;GetWindowRect(UiChild(UI_BRAND),&side);GetWindowRect(UiChild(UI_TITLE),&title);
        verify("accepted English mirrors sidebar and title",ui->draft.language==1 && side.right<=title.left && caption(0,L"Settings"));
        verify("language keeps page, selection and dirty mixed text",ui->page==ADHKAR && ui->selected==stable &&
            ui->editorDirty && caption(IDC_EDIT_TEXT,L"ذِكر | draft 42") && (GetWindowLongPtrW(UiChild(IDC_EDIT_TEXT),GWL_EXSTYLE)&WS_EX_RTLREADING));
        SendMessageW(language,WM_KEYDOWN,VK_UP,0);
        GetWindowRect(UiChild(UI_BRAND),&side);GetWindowRect(UiChild(UI_TITLE),&title);
        verify("closed picker keyboard restores Arabic geometry",ui->draft.language==0 && side.left>=title.right && caption(0,L"الإعدادات"));
        if(languageStress && (pass+1)%10==0){
            RedrawWindow(g_hDlg,NULL,NULL,RDW_INVALIDATE|RDW_ALLCHILDREN|RDW_UPDATENOW);
            printf("language round %d GDI %lu USER %lu\n",pass+1,GetGuiResources(GetCurrentProcess(),GR_GDIOBJECTS),
                   GetGuiResources(GetCurrentProcess(),GR_USEROBJECTS));
        }
    }
    command(IDCANCEL);
    Config quota=g_cfg;quota.items[0].limit=2;quota.items[0].shown=5;
    verify("over-limit history fixture saved",CommitConfig(NULL,&quota,FALSE));
    OpenSettings();combo(UI_LANGUAGE,1);command(IDOK);
    verify("language-only save preserves historical daily count",LoadConfig() && g_cfg.language==1 && g_cfg.items[0].shown==5);
    if(!CommitConfig(NULL,&initial,FALSE))return 2;
    OpenSettings();verify("Arabic caption",caption(0,L"الإعدادات"));command(UI_PAGE_APPEARANCE);
    for(int lang=0;lang<2;lang++){
        combo(UI_LANGUAGE,lang);
        for(int dpi=96;dpi<=192;dpi+=48){
            RECT area={10,10,10+MulDiv(970,dpi,96),10+MulDiv(610,dpi,96)};
            SendMessageW(g_hDlg,WM_DPICHANGED,MAKELONG(dpi,dpi),(LPARAM)&area);
            command(UI_PAGE_APPEARANCE);WCHAR file[MAX_PATH];swprintf(file,MAX_PATH,L"%lslayout-%d-%d.bmp",g_exeDir,lang,dpi);render(g_hDlg,file);
            const int pages[]={UI_PAGE_REMINDERS,UI_PAGE_APPEARANCE,UI_PAGE_TIMING,UI_PAGE_BACKUP,UI_PAGE_HELP};
            for(int i=0;i<5;i++){
                command(pages[i]);RECT cb,action;GetClientRect(g_hDlg,&cb);
                for(int nav=0;nav<5;nav++){
                    HWND button=UiChild(pages[nav]);
                    SendMessageW(button,WM_MOUSELEAVE,0,0);
                    verify("only current page draws the selected fill",navigationFill(button)==(i==nav?uiSand:uiIndigo));
                }
                HWND save=GetDlgItem(g_hDlg,IDOK);GetWindowRect(save,&action);MapWindowPoints(NULL,g_hDlg,(POINT*)&action,2);
                verify("save visible within client",IsWindowVisible(save)&&action.top>=0&&action.bottom<=cb.bottom&&action.left>=0&&action.right<=cb.right);
            }
        }
    }
    command(UI_PAGE_REMINDERS);row(1);
    SetDlgItemTextW(g_hDlg,IDC_EDIT_TEXT,L"اختبار مسودة");combo(UI_LANGUAGE,0);combo(UI_LANGUAGE,1);
    verify("translation preserves unsaved editor",caption(IDC_EDIT_TEXT,L"اختبار مسودة"));
    ShowNextZikr();int rotation=g_nextIndex,shown=g_cfg.items[0].shown;
    WCHAR text[MAX_TEXT];wcscpy(text,g_popupText);
    StoreBytes before={0};StoreRead(g_iniPath,STORE_INI_MAX,&before);
    command(IDC_BTN_PREVIEW);
    verify("preview leaves real popup, rotation, counter intact",IsWindowVisible(g_hPopup)&&!wcscmp(text,g_popupText)&&rotation==g_nextIndex&&shown==g_cfg.items[0].shown);
    command(IDCANCEL);
    StoreBytes after={0};StoreRead(g_iniPath,STORE_INI_MAX,&after);
    verify("cancel and preview did not write settings",before.size==after.size&&!memcmp(before.bytes,after.bytes,before.size));free(before.bytes);free(after.bytes);
    verify("cancel discarded language",g_cfg.language==0);
    OpenSettings();combo(UI_LANGUAGE,1);
    decision=IDCANCEL;
    HHOOK prompt=SetWindowsHookExW(WH_CBT,confirmHook,NULL,GetCurrentThreadId());
    SendMessageW(g_hDlg,WM_CLOSE,0,0);
    verify("dirty close can stay with the draft",g_hDlg&&g_cfg.language==0&&ui->draft.language==1);
    decision=IDNO;SendMessageW(g_hDlg,WM_CLOSE,0,0);
    verify("dirty close discards on request",!g_hDlg&&g_cfg.language==0);
    OpenSettings();combo(UI_LANGUAGE,1);decision=IDYES;SendMessageW(g_hDlg,WM_CLOSE,0,0);
    verify("dirty close commits on request",!g_hDlg&&g_cfg.language==1);
    UnhookWindowsHookEx(prompt);
    for(int theme=0;theme<STYLE_COUNT;theme++){
        for(int motion=0;motion<ANIM_COUNT;motion++){
            g_cfg.style=theme;g_cfg.anim=motion;g_cfg.position=(theme+motion)%3;
            g_cfg.autoFit=theme%2;g_cfg.xMargin=400;g_cfg.yOffset=777;
            ShowPopup(L"سُبْحَانَ اللَّهِ وَبِحَمْدِهِ ١٢٣ — desktop 42");
            if(motion) for(int j=0;j<ANIM_STEPS;j++)SendMessageW(g_hPopup,WM_TIMER,TIMER_ANIM,0);
            RECT rr;GetWindowRect(g_hPopup,&rr);MONITORINFO mi={sizeof(mi)};
            GetMonitorInfoW(MonitorFromWindow(g_hPopup,MONITOR_DEFAULTTONEAREST),&mi);
            verify("stable popup within monitor work area",IsWindowVisible(g_hPopup)&&rr.left>=mi.rcWork.left&&rr.right<=mi.rcWork.right&&rr.top>=mi.rcWork.top&&rr.bottom<=mi.rcWork.bottom);
            RedrawWindow(g_hPopup,NULL,NULL,RDW_INVALIDATE|RDW_UPDATENOW);
            SendMessageW(g_hPopup,WM_TIMER,TIMER_HIDE,0);
            if(motion) for(int j=0;j<ANIM_STEPS;j++)SendMessageW(g_hPopup,WM_TIMER,TIMER_ANIM,0);
            verify("all animation paths complete and release timers",!IsWindowVisible(g_hPopup)&&!g_animDir);
        }
    }
    for(int fit=0;fit<2;fit++){
        WCHAR longText[MAX_TEXT];const WCHAR sample[]=L"سُبْحَانَ اللَّهِ ١٢٣ (Desktop 42) ";
        for(int i=0;i<MAX_TEXT-1;i++)longText[i]=sample[i%(sizeof(sample)/sizeof(*sample)-1)];
        longText[MAX_TEXT-1]=0;
        g_cfg.autoFit=fit;g_cfg.fontSize=177;g_cfg.anim=0;ShowPopup(longText);
        RECT measure={0,0,g_popupW-Scale(50),0};HDC screen=GetDC(NULL);
        HFONT previous=SelectObject(screen,PopupFallbackFont());
        DrawTextW(screen,longText,-1,&measure,DT_CALCRECT|DT_CENTER|DT_RTLREADING|DT_NOPREFIX|DT_WORDBREAK);
        SelectObject(screen,previous);ReleaseDC(NULL,screen);
        verify("requested point size retained; overflow detected for reading view",popupPoint==177 && (measure.bottom<=g_popupH-Scale(24) || popupLayout.overflow));
        HidePopupNow();
    }
    OpenSettings();combo(UI_LANGUAGE,1);ShowNextZikr();int live=g_cfg.items[1].shown;command(IDOK);
    verify("save preserves live counter",g_cfg.language==1&&g_cfg.items[1].shown==live);
    deleteCase(0,4);deleteCase(1,3);deleteCase(1,2);deleteCase(0,1);
    verify("intentional empty survives reload",LoadConfig()&&g_cfg.count==0);
    OpenSettings();command(UI_PAGE_BACKUP);
    WCHAR backup[MAX_PATH];swprintf(backup,MAX_PATH,L"%lstest.latbackup",g_exeDir);
    verify("sample backup created",ExportBackup(NULL,backup,&initial));
    drop(backup,IDNO);verify("cancel import leaves data",g_cfg.count==0&&g_cfg.language==1);
    drop(backup,IDYES);verify("approved import updates UI, file, language and counts",g_cfg.count==4&&g_cfg.language==0&&ui->draft.items[3].shown==3&&caption(0,L"الإعدادات"));
    command(IDCANCEL);
    OpenSettings();
    static const WCHAR *fixture[]={L"Cairo[slnt,wght].ttf",L"Tajawal-Regular.ttf",L"Changa[wght].ttf",L"Lateef-Regular.ttf"};
    WCHAR fontFile[MAX_PATH],stage[MAX_PATH],installed[MAX_PATH];
    swprintf(fontFile,MAX_PATH,L"%lsfixtures\\%ls",g_exeDir,fixture[0]);
    verify("local private font staged",StagePersonalFont(fontFile));
    wcscpy(stage,stagedFont[0]);command(IDCANCEL);
    verify("Cancel cleans staged font and leaves committed slot empty",!g_cfg.personal[0].digest[0] && GetFileAttributesW(stage)==INVALID_FILE_ATTRIBUTES);
    OpenSettings();
    for(int i=0;i<4;i++){
        swprintf(fontFile,MAX_PATH,L"%lsfixtures\\%ls",g_exeDir,fixture[i]);
        verify("three families accepted and fourth rejected",StagePersonalFont(fontFile)==(i<3));
    }
    swprintf(fontFile,MAX_PATH,L"%lsfixtures\\%ls",g_exeDir,fixture[0]);
    verify("duplicate rejected",!StagePersonalFont(fontFile));
    verify("network font path rejected without enumeration",!LocalFontPath(L"\\\\example.invalid\\public\\a.ttf"));
    command(IDOK);
    verify("saved font and geometry survive restart",LoadConfig() && g_cfg.fontIndex==FONT_PERSONAL+2 && g_cfg.personal[0].digest[0]);
    if(g_cfg.personal[2].digest[0] && PersonalPath(&g_cfg.personal[2],installed)){
        verify("reopen resolves committed private face",GetFileAttributesW(installed)!=INVALID_FILE_ATTRIBUTES);
        OpenSettings();
        verify("private font selected in preview",previewFace==FONT_PERSONAL+2 && previewLayout.text);
        command(UI_REMOVE_FONT);command(IDCANCEL);
        verify("cancel removal preserves font",g_cfg.personal[2].digest[0]!=0);
    }
    if(g_hDlg)command(IDCANCEL);
    for (int i=1;i<=36;i++){
        OpenSettings(); command(IDCANCEL);
        MSG msg;while(PeekMessageW(&msg,NULL,0,0,PM_REMOVE)){TranslateMessage(&msg); DispatchMessageW(&msg);}
        if (i==2 || !(i%6)) printf("window cycles %d GDI %lu USER %lu\n",i,GetGuiResources(GetCurrentProcess(),GR_GDIOBJECTS),GetGuiResources(GetCurrentProcess(),GR_USEROBJECTS));
    }
    DestroyWindow(g_hPopup);DestroyWindow(g_hMain);
    printf("%d native dialog checks, %d failures\n",checks,failures);return failures?1:0;
}
