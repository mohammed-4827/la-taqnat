extern BOOL AuditGlyphFiles(TextLayout*,const WCHAR*,unsigned*,unsigned*,unsigned*);
static void CheckArtworkAddendum(void){
    const int startChecks=checks,startFailures=failures;
    const int faces[]={0,1,2,7,8,9,10};
    for(int f=0;f<7;f++){
        WCHAR path[MAX_PATH];int i=faces[f];FontPath(i,path);
        const WCHAR *samples[]={L"سُبْحَانَ اللَّهِ وَبِحَمْدِهِ",L"سُبْحَانَ اللَّهِ QA 123"};
        for(int j=0;j<2;j++){
            TextExtent extent={0};TextLayout *layout=NewTextLayout(path,DisplayFontName(i),samples[j],32,440,&extent);
            unsigned matched=0,other=0,missing=0;BOOL ok=AuditGlyphFiles(layout,path,&matched,&other,&missing);
            verify("actual shaped glyph runs use selected pinned font file",ok && matched && !missing && (j || !other));
            printf("font %d sample %d: selected-file glyphs %u, other-file glyphs %u, missing %u\n",i,j,matched,other,missing);
            FreeTextLayout(layout);
        }
    }
    HWND picker=UiChild(IDC_CMB_STYLE);
    verify("all 52 supplied images present",SendMessageW(picker,CB_GETCOUNT,0,0)==52);
    for(int i=0;i<ART_COUNT;i++){
        WCHAR name[200]={0};SendMessageW(picker,CB_GETLBTEXT,i,(LPARAM)name);
        verify("exact filename stem",!wcscmp(name,builtInArt[i].name));
        combo(IDC_CMB_STYLE,i);
        verify("art preview decoded through WIC, unique persisted ID",ui->art && !wcscmp(ui->draft.artwork,builtInArt[i].id));
    }
    verify("legacy preference not overwritten by browsing",!g_cfg.artwork[0]);
    /* Exercise stable-save and cancel with a built-in reference and geometry. */
    StoreBytes before={0},after={0};StoreRead(g_iniPath,STORE_INI_MAX,&before);
    ULONGLONG originalDue=nextDue;
    combo(UI_CARD_MODE,3);SetDlgItemInt(g_hDlg,UI_CARD_WIDTH,601,FALSE);SetDlgItemInt(g_hDlg,UI_CARD_HEIGHT,142,FALSE);
    command(IDCANCEL);StoreRead(g_iniPath,STORE_INI_MAX,&after);
    verify("cancel preserves file and deadline",before.size==after.size && !memcmp(before.bytes,after.bytes,before.size) && nextDue==originalDue);
    free(before.bytes);free(after.bytes);OpenSettings();
    Config *prior=malloc(sizeof *prior);*prior=g_cfg;
    combo(IDC_CMB_STYLE,3);combo(UI_CARD_MODE,3);
    SetDlgItemInt(g_hDlg,UI_CARD_WIDTH,601,FALSE);SetDlgItemInt(g_hDlg,UI_CARD_HEIGHT,142,FALSE);
    command(IDOK);
    verify("saved image ID and custom geometry survive reload",LoadConfig() && !wcscmp(g_cfg.artwork,builtInArt[3].id) &&
        g_cfg.cardWidth==601 && g_cfg.cardHeight==142 && g_cfg.cardMode==3);
    verify("return fixture to legacy state",CommitConfig(NULL,prior,FALSE));free(prior);OpenSettings();
    WCHAR missing[65];for(int n=0;n<64;n++)missing[n]=L'f';missing[64]=0;
    wcscpy(ui->draft.artwork,missing);UiPreview();
    verify("missing image retains selection and shows diagnostic",!ui->art && !wcscmp(ui->draft.artwork,missing) && GetWindowTextLengthW(UiChild(UI_FONT_STATUS))>0);
    combo(IDC_CMB_STYLE,0);
    RECT contain=ContainArt((RECT){0,0,600,140});
    verify("600x140 fitted with 90 on both sides",contain.left==90 && contain.right==510 && contain.top==0 && contain.bottom==140);
    contain=ContainArt((RECT){0,0,840,280});
    verify("2x proportional fit",contain.right==840 && contain.bottom==280 && !contain.left && !contain.top);
    for(int i=1;i<=4;i++){combo(UI_CARD_MODE,i);verify("card mode updates draft",ui->draft.cardMode==i);}
    const int edges[]={1,2,4,8,5,6,9,10};
    HWND sample=UiChild(UI_SAMPLE);
    RECT initialRect;GetWindowRect(g_hDlg,&initialRect);
    UINT initialDpi=ui->dpi;
    for(UINT dpi=96;dpi<=192;dpi+=48){
    RECT target={0,0,MulDiv(960,dpi,96),MulDiv(700,dpi,96)};
    SendMessageW(g_hDlg,WM_DPICHANGED,MAKELONG(dpi,dpi),(LPARAM)&target);
    for(unsigned i=0;i<8;i++){
        combo(UI_CARD_MODE,2);
        RECT c={0};float scale=0;PreviewHit(sample,(POINT){0},&c,&scale);
        int e=edges[i];
        POINT p={(e&1)?c.left:(e&2)?c.right-1:(c.left+c.right)/2,
                 (e&4)?c.top:(e&8)?c.bottom-1:(c.top+c.bottom)/2};
        int w=MulDiv(previewLayout.w,96,ui->dpi),h=MulDiv(previewLayout.h,96,ui->dpi);
        SendMessageW(sample,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(p.x,p.y));
        verify("native preview capture on each edge/corner",GetCapture()==sample && ui->dragEdges==e);
        p.x+=(e&1)?9:(e&2)?-9:0;p.y+=(e&4)?7:(e&8)?-7:0;
        SendMessageW(sample,WM_MOUSEMOVE,MK_LBUTTON,MAKELPARAM(p.x,p.y));
        verify("drag creates custom size with correct independent axes",ui->draft.cardMode==3 &&
            ((e&3)?ui->draft.cardWidth!=w:ui->draft.cardWidth==w) && ((e&12)?ui->draft.cardHeight!=h:ui->draft.cardHeight==h));
        SendMessageW(sample,WM_LBUTTONUP,0,0);verify("capture released",GetCapture()!=sample && !ui->dragEdges);
    }
    }
    SendMessageW(g_hDlg,WM_DPICHANGED,MAKELONG(initialDpi,initialDpi),(LPARAM)&initialRect);
    WCHAR path[MAX_PATH];const WCHAR *names[]={L"sample.png",L"rotated.jpg",L"boundary.png",L"oversize.png",L"pixels.png",L"dimension.png",L"corrupt.jpg"};
    for(int i=0;i<7;i++){
        swprintf(path,MAX_PATH,L"%lsfixtures\\%ls",g_exeDir,names[i]);
        DWORD old=StoreCrc((const char*)ui->draft.images,sizeof ui->draft.images);
        BOOL ok=StageImage(path,i%3);
        verify("image import validation",ok==(i<3));
        if(i>=3)verify("bad replacement preserves previous images",old==StoreCrc((const char*)ui->draft.images,sizeof ui->draft.images));
    }
    verify("fourth image slot rejected",!StageImage(path,3));
    HBITMAP rotated=DecodeArtwork(ui->draft.images[1].jpeg,ui->draft.images[1].size,NULL);
    if(rotated){
        HDC dc=CreateCompatibleDC(NULL);HGDIOBJ prev=SelectObject(dc,rotated);
        COLORREF left=GetPixel(dc,150,70),right=GetPixel(dc,265,70);
        verify("JPEG EXIF rotation places blue left and red right",GetBValue(left)>GetRValue(left)+100 && GetRValue(right)>GetBValue(right)+100);
        SelectObject(dc,prev);DeleteDC(dc);DeleteObject(rotated);
    }else verify("rotated derivative decoded",FALSE);
    Config *restored=calloc(1,sizeof(Config));StoreBytes backup={0};int date=0;
    verify("portable backup embeds all 3 derivatives",restored && StoreEncode(&ui->draft,TRUE,&backup) &&
        StoreDecode(NULL,L"fixture",&backup,TRUE,&g_cfg,restored,&date,NULL) &&
        !memcmp(restored->images,ui->draft.images,sizeof restored->images) && !wcscmp(restored->artwork,L"slot-3"));
    /* In the QA fixture, remove the three inputs and restore via the production storage API. */
    WCHAR exported[MAX_PATH],fresh[MAX_PATH],previousIni[MAX_PATH];
    swprintf(exported,MAX_PATH,L"%lsimages.latbackup",g_exeDir);
    swprintf(fresh,MAX_PATH,L"%lsfresh-image-restore",g_exeDir);CreateDirectoryW(fresh,NULL);
    wcscpy(previousIni,g_iniPath);Config *saved=malloc(sizeof *saved);*saved=g_cfg;
    verify("export user derivatives",ExportBackup(NULL,exported,&ui->draft));
    for(int i=0;i<3;i++){
        swprintf(path,MAX_PATH,L"%lsfixtures\\%ls",g_exeDir,names[i]);verify("original test fixture removed",DeleteFileW(path));
    }
    swprintf(g_iniPath,MAX_PATH,L"%ls\\azkar.ini",fresh);
    verify("fresh isolated copy",SaveCounters(NULL,saved));
    verify("backup reads after all original images are gone",ReadBackup(NULL,exported,restored,&date));
    storeTestFailAt=2;
    verify("failed image commit keeps working config",!CommitConfig(NULL,restored,FALSE) && !g_cfg.artwork[0]);
    storeTestFailAt=0;
    verify("commit images and reload on fresh copy",CommitConfig(NULL,restored,TRUE) && LoadConfig() &&
        !memcmp(ui->draft.images,g_cfg.images,sizeof g_cfg.images) && !wcscmp(g_cfg.artwork,L"slot-3"));
    HBITMAP recovered=ConfigArt(&g_cfg);verify("restored derivative is independently drawable",recovered!=NULL);
    if(recovered)DeleteObject(recovered);
    if(backup.size>16){
        backup.bytes[14]^=1;
        verify("corrupt backup rejected atomically",!StoreDecode(NULL,L"fixture",&backup,TRUE,&g_cfg,restored,&date,NULL) &&
            !wcscmp(g_cfg.artwork,L"slot-3"));
    }
    ui->slot=2;command(UI_IMAGE_REMOVE);
    verify("removing selected personal image affects draft only",!ui->draft.artwork[0] && !ui->draft.images[2].size && g_cfg.images[2].size);
    g_cfg=*saved;wcscpy(g_iniPath,previousIni);free(saved);
    free(restored);free(backup.bytes);
    WCHAR original[65];wcscpy(original,g_cfg.artwork);
    command(IDCANCEL);OpenSettings();
    verify("cancel discards all draft assets",!wcscmp(g_cfg.artwork,original) && !ui->draft.images[0].size);
    LONG_PTR style=GetWindowLongPtrW(g_hDlg,GWL_STYLE);
    verify("caption controls", (style&(WS_MINIMIZEBOX|WS_MAXIMIZEBOX|WS_SYSMENU))==(WS_MINIMIZEBOX|WS_MAXIMIZEBOX|WS_SYSMENU));
    ShowWindow(g_hDlg,SW_MAXIMIZE);verify("native maximize",IsZoomed(g_hDlg));
    ShowWindow(g_hDlg,SW_MINIMIZE);verify("native minimize",IsIconic(g_hDlg));
    ShowWindow(g_hDlg,SW_RESTORE);ShowWindow(g_hDlg,SW_RESTORE);verify("native restore",!IsZoomed(g_hDlg)&&!IsIconic(g_hDlg));
    for(int minutes=15;minutes<=60;minutes*=2){
        ULONGLONG now=GetTickCount64();ChangePause(TRUE,minutes);
        verify("production pause duration",g_paused && pauseUntil>=now+(ULONGLONG)minutes*60000 && pauseUntil<=GetTickCount64()+(ULONGLONG)minutes*60000);
    }
    ChangePause(TRUE,0);verify("indefinite pause replaces timed pause",g_paused && !pauseUntil);
    ChangePause(TRUE,15);ChangePause(FALSE,0);verify("resume now",!g_paused && !pauseUntil && nextDue>GetTickCount64());
    ChangePause(TRUE,30);pauseUntil=GetTickCount64()-1;AfterWake();
    verify("expired sleep pause skips backlog",!g_paused && nextDue>GetTickCount64());
    Config *beforeOverdue=malloc(sizeof *beforeOverdue);
    if(beforeOverdue){
        *beforeOverdue=g_cfg;
        g_cfg.count=1;g_cfg.items[0].limit=10;g_cfg.items[0].shown=0;
        g_cfg.intervalSec=60;g_cfg.anim=ANIM_NONE;g_nextIndex=0;
        HidePopupNow();g_paused=FALSE;sessionLocked=FALSE;
        ULONGLONG late=GetTickCount64()-4*60000-350;
        nextDue=late;CheckSchedule();
        verify("multiple overdue periods coalesce into exactly one charged display",
               g_cfg.items[0].shown==1 && IsWindowVisible(g_hPopup) && nextDue==late+5*60000);
        CheckSchedule();
        verify("duplicate deadline callback does not advance the quota",g_cfg.items[0].shown==1);
        HidePopupNow();sessionLocked=TRUE;nextDue=GetTickCount64()-1;CheckSchedule();
        verify("locked session suppresses due reminder",g_cfg.items[0].shown==1 && !IsWindowVisible(g_hPopup));
        sessionLocked=FALSE;AfterWake();CheckSchedule();
        verify("unlock re-arms a future deadline without replay",g_cfg.items[0].shown==1 && nextDue>GetTickCount64());
        ChangePause(TRUE,15);ShowNextZikr();
        verify("manual display during timed pause consumes one quota",g_paused && g_cfg.items[0].shown==2);
        HidePopupNow();ChangePause(FALSE,0);
        verify("restore QA fixture after stale deadline checks",CommitConfig(NULL,beforeOverdue,FALSE));
        free(beforeOverdue);
    }else verify("allocate overdue fixture",FALSE);
    printf("Addendum native checks: %d, failures: %d\n",checks-startChecks,failures-startFailures);
}
