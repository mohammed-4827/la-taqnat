/* Modeless settings window. A private draft owns every edit until an explicit commit. */
#include <commdlg.h>
#include <shlobj.h>
#include <dwmapi.h>
#include <limits.h>
#include "settings_ids.h"

typedef struct { const WCHAR *ar, *en; } UiWords;
enum { UI_COMMON=-1, ADHKAR, APPEARANCE, TIMING, BACKUP, HELP };
enum { LABEL, ACTION, CHECK, FIELD, NUMBER, CHOICE, LIST, SAMPLE, MARK, NAV, SLIDER };
typedef struct { int id, page, kind; UiWords caption; } UiControl;
#define U(id,page,kind,ar,en) {id,page,kind,{L##ar,L##en}}
static const UiControl settingsControls[] = {
    U(UI_EMBLEM,UI_COMMON,MARK,"",""),
    U(UI_BRAND,UI_COMMON,LABEL,"لا تقنط","La Taqnat"),
    U(UI_DESCRIPTOR,UI_COMMON,LABEL,"أذكار سطح المكتب","Desktop Adhkar"),
    U(UI_PAGE_REMINDERS,UI_COMMON,NAV,"الأذكار","Reminders"),
    U(UI_PAGE_APPEARANCE,UI_COMMON,NAV,"المظهر","Appearance"),
    U(UI_PAGE_TIMING,UI_COMMON,NAV,"التوقيت","Timing"),
    U(UI_PAGE_BACKUP,UI_COMMON,NAV,"النسخ الاحتياطي","Backup"),
    U(UI_PAGE_HELP,UI_COMMON,NAV,"المساعدة","Help"),
    U(UI_LANGUAGE_LABEL,UI_COMMON,LABEL,"اللغة","Language"),
    U(UI_LANGUAGE,UI_COMMON,CHOICE,"",""),
    U(UI_TITLE,UI_COMMON,LABEL,"",""),
    U(UI_LIST_LABEL,ADHKAR,LABEL,"الأذكار المحفوظة","Saved reminders"),
    U(IDC_LIST,ADHKAR,LIST,"",""),
    U(UI_UP,ADHKAR,ACTION,"تحريك لأعلى","Move up"),
    U(UI_DOWN,ADHKAR,ACTION,"تحريك لأسفل","Move down"),
    U(UI_ORDER,ADHKAR,CHOICE,"",""),
    U(UI_EDITOR_LABEL,ADHKAR,LABEL,"نص الذكر","Reminder text"),
    U(IDC_EDIT_TEXT,ADHKAR,FIELD,"",""),
    U(IDC_CHK_ALWAYS,ADHKAR,CHECK,"بلا حد يومي","Unlimited per day"),
    U(UI_LIMIT_LABEL,ADHKAR,LABEL,"الحد اليومي (١–١٠٠٠)","Daily limit (1–1,000)"),
    U(IDC_EDIT_COUNT,ADHKAR,NUMBER,"",""),
    U(UI_USED,ADHKAR,LABEL,"",""),
    U(IDC_BTN_ADD,ADHKAR,ACTION,"إضافة ذكر","Add reminder"),
    U(IDC_BTN_UPDATE,ADHKAR,ACTION,"تعديل المحدد","Update selected"),
    U(IDC_BTN_DELETE,ADHKAR,ACTION,"حذف المحدد","Delete selected"),
    U(UI_COLOR,APPEARANCE,ACTION,"لون نص الذكر","Dhikr text color"),
    U(UI_FONT_LABEL,APPEARANCE,LABEL,"نوع الخط","Font family"),
    U(IDC_CMB_FONT,APPEARANCE,CHOICE,"",""),
    U(UI_SIZE_LABEL,APPEARANCE,LABEL,"حجم الخط (٨–١٧٧ نقطة)","Font size (8–177 pt)"),
    U(IDC_EDIT_FONTSIZE,APPEARANCE,NUMBER,"",""),
    U(IDC_SLIDER_FONTSIZE,APPEARANCE,SLIDER,"حجم الخط","Font size"),
    U(UI_POSITION_LABEL,APPEARANCE,LABEL,"الموضع","Position"),
    U(IDC_CMB_POSITION,APPEARANCE,CHOICE,"",""),
    U(UI_HORIZONTAL_LABEL,APPEARANCE,LABEL,"الهامش الأفقي (٠–٤٠٠)","Side margin (0–400)"),
    U(IDC_EDIT_XMARGIN,APPEARANCE,NUMBER,"",""),
    U(IDC_SLIDER_XMARGIN,APPEARANCE,SLIDER,"الهامش الأفقي","Side margin"),
    U(UI_VERTICAL_LABEL,APPEARANCE,LABEL,"المسافة من الأعلى (٠–٧٧٧)","Top offset (0–777)"),
    U(IDC_EDIT_YOFFSET,APPEARANCE,NUMBER,"",""),
    U(IDC_SLIDER_YOFFSET,APPEARANCE,SLIDER,"المسافة من الأعلى","Top offset"),
    U(IDC_CHK_AUTOFIT,APPEARANCE,CHECK,"ملاءمة عرض الإشعار للنص","Fit notification width to text"),
    U(UI_MOTION_LABEL,APPEARANCE,LABEL,"الحركة","Motion"),
    U(IDC_CMB_ANIM,APPEARANCE,CHOICE,"",""),
    U(UI_THEME_LABEL,APPEARANCE,LABEL,"خلفية البطاقة","Card background"),
    U(IDC_CMB_STYLE,APPEARANCE,CHOICE,"",""),
    U(UI_TEXT_ONLY,APPEARANCE,CHECK,"نص فقط","Text only"),
    U(UI_MY_IMAGE,APPEARANCE,LABEL,"صوري","My images"),
    U(UI_IMAGE_SLOT,APPEARANCE,CHOICE,"",""),
    U(UI_IMAGE_ADD,APPEARANCE,ACTION,"اختيار صورة…","Choose image…"),
    U(UI_IMAGE_REMOVE,APPEARANCE,ACTION,"إزالة","Remove"),
    U(UI_SAMPLE_LABEL,APPEARANCE,LABEL,"معاينة الإشعار","Notification preview"),
    U(UI_SAMPLE,APPEARANCE,SAMPLE,"",""),
    U(UI_IMPORT_FONT,APPEARANCE,ACTION,"استيراد خط محلي","Import local font"),
    U(UI_REMOVE_FONT,APPEARANCE,ACTION,"إزالة الخط","Remove font"),
    U(UI_CARD_LABEL,APPEARANCE,LABEL,"حجم البطاقة","Card size"),
    U(UI_CARD_MODE,APPEARANCE,CHOICE,"",""),
    U(UI_OVERLAY,APPEARANCE,CHECK,"دمج النص مع الصورة","Integrate text with image"),
    U(UI_CARD_DIM,APPEARANCE,LABEL,"العرض × الارتفاع","Width × height (DIP)"),
    U(UI_CARD_WIDTH,APPEARANCE,NUMBER,"",""),
    U(UI_CARD_HEIGHT,APPEARANCE,NUMBER,"",""),
    U(UI_FONT_STATUS,APPEARANCE,LABEL,"",""),
    U(UI_INTERVAL_LABEL,TIMING,LABEL,"الفاصل بين الإشعارات (٥–٨٦٤٠٠ ثانية)","Reminder interval (5–86,400 seconds)"),
    U(IDC_EDIT_INTERVAL,TIMING,NUMBER,"",""),
    U(UI_DWELL_LABEL,TIMING,LABEL,"مدة الظهور الكامل (١–١٢٠ ثانية)","Fully visible duration (1–120 seconds)"),
    U(IDC_EDIT_DURATION,TIMING,NUMBER,"",""),
    U(IDC_CHK_STARTUP,TIMING,CHECK,"تشغيل عند تسجيل الدخول إلى Windows","Start when I sign in to Windows"),
    U(UI_TIMING_HINT,TIMING,LABEL,"تضاف مدة حركة الدخول والخروج إلى مدة الظهور.","Entrance and exit animations are additional to the fully visible duration."),
    U(UI_BACKUP_HINT,BACKUP,LABEL,"احفظ نسخة خارج مجلد البرنامج لاستعادتها على جهاز آخر. تشمل النسخة الأذكار وترتيبها وحدودها وعداداتها والإعدادات واللغة.","Save a copy outside the program folder to restore it on another computer. It includes reminders, order, limits, daily counts, preferences and language."),
    U(UI_EXPORT,BACKUP,ACTION,"تصدير نسخة احتياطية…","Export backup…"),
    U(UI_IMPORT,BACKUP,ACTION,"استيراد نسخة احتياطية…","Import backup…"),
    U(UI_DROP_HINT,BACKUP,LABEL,"يمكنك أيضًا إفلات ملف ‎.latbackup‎ واحد هنا لمراجعته قبل الاستعادة.","You can also drop one .latbackup file here to review it before restoring."),
    U(UI_HELP_TEXT,HELP,LABEL,"من أيقونة البرنامج بجوار الساعة، انقر مرة لعرض ذكر أو مرتين لفتح الإعدادات. انقر بزر الفأرة الأيمن لإيقاف التنبيهات مؤقتًا أو استئنافها أو الخروج.\r\n\r\nأدخل نص الذكر واختر حدّه ثم أضفه. لتغييره حدد الذكر وعدّل النص. اختر «حفظ التغييرات» لاعتماد المسودة أو «إلغاء» لتجاهلها. بعد الحفظ يظهر الذكر فورًا دون احتساب. زر «عرض الإشعار المحفوظ» يعرض آخر نسخة محفوظة. انقر الإشعار لإخفائه.\r\n\r\nفي «النسخ الاحتياطي» صدّر الملف إلى مكان مستقل. لاستعادته افتحه أو أفلته في صفحة النسخ الاحتياطي، راجع الملخص ثم أكّد. يخص الإيقاف المؤقت والتحديد الجلسة الحالية.","Click the tray icon once to show a reminder or twice to open Settings. Right-click to pause, resume or quit.\r\n\r\nEnter a reminder, choose a daily limit and add it. Select a reminder to edit it. Save changes to apply the draft or Cancel to discard it. Saving shows the reminder immediately without using quota. Show saved reminder uses the last saved settings. Click the reminder to dismiss it.\r\n\r\nOn Backup, export to a separate location. To restore, open or drop the file on the Backup page, review the summary and confirm. Pause and selection last for the current session."),
    U(IDC_BTN_PREVIEW,UI_COMMON,ACTION,"عرض الإشعار المحفوظ","Show saved reminder"),
    U(IDCANCEL,UI_COMMON,ACTION,"إلغاء","Cancel"),
    U(IDOK,UI_COMMON,ACTION,"حفظ التغييرات","Save changes")
};
#undef U
#define UI_N(a) ((int)(sizeof(a)/sizeof((a)[0])))
static const UiWords uiMotions[]={{L"بلا حركة",L"None"},{L"تلاشٍ تدريجي",L"Fade"},{L"انزلاق من الأعلى",L"Vertical slide"},{L"انزلاق جانبي",L"Horizontal slide"},{L"تكبير",L"Pop / scale"}};
static const UiWords uiPositions[]={{L"أعلى اليمين",L"Top right"},{L"أعلى اليسار",L"Top left"},{L"أعلى الوسط",L"Top centre"}};
static const UiWords uiTitles[]={{L"الأذكار",L"Reminders"},{L"مظهر الإشعار",L"Notification appearance"},{L"توقيت الإشعارات",L"Notification timing"},{L"النسخ الاحتياطي",L"Backup and restore"},{L"المساعدة",L"Help"}};
typedef struct {
    Config draft;
    HWND window;
    HWND hotNav;
    HBITMAP art;
    WCHAR artKey[65],lastArt[65];
    int slot,scrollX,scrollY;
    BOOL layingOut;
    int localized,layoutPage,layoutLanguage,layoutX,layoutY;
    UINT layoutDpi;
    RECT layoutClient;
    int dragEdges,baseWidth,baseHeight;
    POINT dragStart;
    float dragScale;
    RECT dragBox;
    BOOL contrast;
    int page,selected,guard,nextId,dirty,editorDirty;
    UINT dpi;
    int side,previewIdx,previewSize;
    HFONT normal,bold,heading,preview;
    HICON mark;
    HBRUSH paper,indigo;
} SettingsUi;
static SettingsUi *ui;
static COLORREF uiPaper,uiInk,uiIndigo,uiSand,uiSideText;
static void UiPalette(void) {
    HIGHCONTRASTW hc={sizeof(hc)};
    ui->contrast=SystemParametersInfoW(SPI_GETHIGHCONTRAST,sizeof(hc),&hc,0) && (hc.dwFlags&HCF_HIGHCONTRASTON);
    uiPaper=ui->contrast?GetSysColor(COLOR_WINDOW):RGB(250,246,239);
    uiInk=ui->contrast?GetSysColor(COLOR_WINDOWTEXT):RGB(39,37,61);
    uiIndigo=ui->contrast?GetSysColor(COLOR_BTNFACE):RGB(44,41,73);
    uiSideText=ui->contrast?GetSysColor(COLOR_BTNTEXT):RGB(255,251,243);
    uiSand=ui->contrast?GetSysColor(COLOR_HIGHLIGHT):RGB(239,225,204);
    if(ui->paper)DeleteObject(ui->paper);
    if(ui->indigo)DeleteObject(ui->indigo);
    ui->paper=CreateSolidBrush(uiPaper);ui->indigo=CreateSolidBrush(uiIndigo);
}
static const WCHAR *UiT(const WCHAR *ar,const WCHAR *en) { return ui->draft.language?en:ar; }
static const WCHAR *UiW(UiWords w) { return UiT(w.ar,w.en); }
static HWND UiChild(int id) {return GetDlgItem(ui->window,id);}
static void UiText(int id,const WCHAR *value) {SetWindowTextW(UiChild(id),value);}
static int UiScale(int x) {return MulDiv(x,ui->dpi,96);}
static BOOL UiSidebar(int id) {
    return id==UI_EMBLEM||id==UI_BRAND||id==UI_DESCRIPTOR||id==UI_LANGUAGE||id==UI_LANGUAGE_LABEL||(id>=UI_PAGE_REMINDERS && id<=UI_PAGE_HELP);
}
static int UiIndex(const Config *c,int id) {
    for(int i=0;i<c->count;++i) if(c->items[i].id==id)return i;
    return -1;
}
static void UiError(const WCHAR *ar,const WCHAR *en) {
    MessageBoxW(ui->window,UiT(ar,en),UiT(L"الإعدادات",L"Settings"),MB_OK|MB_ICONWARNING|(ui->draft.language?0:MB_RTLREADING|MB_RIGHT));
}
static void UiFontDelete(void) {
    if(ui->normal)DeleteObject(ui->normal);
    if(ui->bold)DeleteObject(ui->bold);
    if(ui->heading)DeleteObject(ui->heading);
    if(ui->preview)ReleasePreviewFont(ui->preview);
    if(ui->mark)DestroyIcon(ui->mark);
    ui->normal=ui->bold=ui->heading=ui->preview=NULL;ui->mark=NULL;
}
static HFONT UiFont(int pt,int weight) {
    return CreateFontW(-MulDiv(pt,ui->dpi,72),0,0,0,weight,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");
}
static void UiFonts(void) {
    UiFontDelete();
    ui->normal=UiFont(10,FW_NORMAL);ui->bold=UiFont(11,FW_SEMIBOLD);ui->heading=UiFont(18,FW_SEMIBOLD);
    ui->mark=(HICON)LoadImageW(g_hInst,MAKEINTRESOURCEW(IDI_APP),IMAGE_ICON,UiScale(92),UiScale(92),0);
    for(int i=0;i<UI_N(settingsControls);++i) {
        int id=settingsControls[i].id;
        HFONT f=id==UI_BRAND||id==UI_TITLE?ui->heading:
            (settingsControls[i].kind==NAV||id==UI_SAMPLE_LABEL||id==IDOK)?ui->bold:ui->normal;
        SendMessageW(UiChild(id),WM_SETFONT,(WPARAM)f,TRUE);
    }
    ui->previewIdx=-1;
}
static void UiCombo(int id,const UiWords *words,int n,int selected) {
    HWND cb=UiChild(id);
    if(ui->localized==1+ui->draft.language && SendMessageW(cb,CB_GETCOUNT,0,0)==n){
        SendMessageW(cb,CB_SETCURSEL,selected,0);return;
    }
    SendMessageW(cb,CB_RESETCONTENT,0,0);
    for(int i=0;i<n;++i)SendMessageW(cb,CB_ADDSTRING,0,(LPARAM)UiW(words[i]));
    SendMessageW(cb,CB_SETCURSEL,selected,0);
}
static LRESULT CALLBACK NavProc(HWND h,UINT msg,WPARAM w,LPARAM l,UINT_PTR id,DWORD_PTR data) {
    (void)data;
    if(msg==WM_MOUSEMOVE && ui && ui->hotNav!=h){
        TRACKMOUSEEVENT track={sizeof(track),TME_LEAVE,h,0};
        if(TrackMouseEvent(&track)){
            HWND previous=ui->hotNav;ui->hotNav=h;
            if(previous)InvalidateRect(previous,NULL,FALSE);
            InvalidateRect(h,NULL,FALSE);
        }
    }
    if((msg==WM_MOUSELEAVE || msg==WM_CANCELMODE || (msg==WM_SHOWWINDOW && !w)) && ui && ui->hotNav==h){
        ui->hotNav=NULL;InvalidateRect(h,NULL,FALSE);
    }
    if(msg==WM_NCDESTROY)RemoveWindowSubclass(h,NavProc,id);
    return DefSubclassProc(h,msg,w,l);
}
static LRESULT CALLBACK PreviewMouse(HWND,UINT,WPARAM,LPARAM,UINT_PTR,DWORD_PTR);
static void UiCreateControls(void) {
    for(int i=0;i<UI_N(settingsControls);++i) {
        const UiControl *c=&settingsControls[i];DWORD style=WS_CHILD|WS_CLIPSIBLINGS;DWORD ex=0;const WCHAR *cls=L"STATIC";
        switch(c->kind) {
        case LABEL:style|=SS_NOPREFIX;break;
        case SAMPLE:case MARK:style|=SS_OWNERDRAW;break;
        case ACTION:case NAV:cls=L"BUTTON";style|=WS_TABSTOP|BS_OWNERDRAW;break;
        case CHECK:cls=L"BUTTON";style|=WS_TABSTOP|BS_AUTOCHECKBOX;break;
        case SLIDER:cls=TRACKBAR_CLASSW;style|=WS_TABSTOP|TBS_NOTICKS;break;
        case FIELD:cls=L"EDIT";style|=WS_TABSTOP|ES_MULTILINE|ES_AUTOVSCROLL|WS_VSCROLL|ES_WANTRETURN;ex=WS_EX_CLIENTEDGE;break;
        case NUMBER:cls=L"EDIT";style|=WS_TABSTOP|ES_AUTOHSCROLL;ex=WS_EX_CLIENTEDGE;break;
        case CHOICE:cls=L"COMBOBOX";style|=WS_TABSTOP|CBS_DROPDOWNLIST|CBS_HASSTRINGS|WS_VSCROLL;break;
        case LIST:cls=L"LISTBOX";style|=WS_TABSTOP|LBS_NOTIFY|LBS_NOINTEGRALHEIGHT|WS_VSCROLL;ex=WS_EX_CLIENTEDGE;break;
        }
        HWND h=CreateWindowExW(ex,cls,L"",style,0,0,1,1,ui->window,(HMENU)(INT_PTR)c->id,g_hInst,NULL);
        if(c->kind==SAMPLE && h){SetWindowLongPtrW(h,GWL_STYLE,style|SS_NOTIFY);SetWindowSubclass(h,PreviewMouse,1,0);}
        if(c->kind==NAV && h)SetWindowSubclass(h,NavProc,1,0);
    }
    SendDlgItemMessageW(ui->window,IDC_SLIDER_FONTSIZE,TBM_SETRANGE,TRUE,MAKELPARAM(8,177));
    SendDlgItemMessageW(ui->window,IDC_SLIDER_XMARGIN,TBM_SETRANGE,TRUE,MAKELPARAM(0,400));
    SendDlgItemMessageW(ui->window,IDC_SLIDER_YOFFSET,TBM_SETRANGE,TRUE,MAKELPARAM(0,777));
    /* One extra unit lets validation reject an oversize edit without silently saving a prefix. */
    SendMessageW(UiChild(IDC_EDIT_TEXT),EM_SETLIMITTEXT,32767,0);
}
static void UiPlace(int id,int x,int y,int w,int h,int client) {
    if(!ui->draft.language)x=client-x-w;
    RECT rc;GetClientRect(ui->window,&rc);
    int left=UiScale(x-ui->scrollX),top=UiScale(y-ui->scrollY);
    if(UiSidebar(id))top=UiScale(y);
    BOOL footer=id==IDOK || id==IDCANCEL || id==IDC_BTN_PREVIEW;
    int bottom=rc.bottom-UiScale(47);
    if(footer){top=bottom;left=ClampTo(left,0,max(0,rc.right-UiScale(w)));}
    HWND control=UiChild(id);
    SetWindowPos(control,NULL,left,top,UiScale(max(1,w)),UiScale(max(1,h)),SWP_NOZORDER|SWP_NOACTIVATE);
    RECT r;GetWindowRect(control,&r);
    int actualH=r.bottom-r.top;
    /* Footer buttons only occupy the content pane. Do not clip the sidebar's
       language selector to a few clickable pixels above the button row. */
    if(!footer && !UiSidebar(id) && top+actualH>bottom){
        HRGN clip=CreateRectRgn(0,0,r.right-r.left,max(0,bottom-top));
        if(clip && !SetWindowRgn(control,clip,TRUE))DeleteObject(clip);
    }else{
        RECT oldClip;
        if(GetWindowRgnBox(control,&oldClip)!=ERROR)SetWindowRgn(control,NULL,TRUE);
    }
}
static void UiLayout(void) {
    if(IsIconic(ui->window) || ui->layingOut)return;
    ui->layingOut=TRUE;
    /* Each scrollbar may change the other axis and send WM_SIZE synchronously.
       Place children once, using the final client area rather than the old one. */
    RECT rc;GetClientRect(ui->window,&rc);
    for(int pass=0;pass<3;++pass){
        RECT before=rc;
        int cw=MulDiv(rc.right,96,ui->dpi),ch=MulDiv(rc.bottom,96,ui->dpi);
        SCROLLINFO si={sizeof(si),SIF_RANGE|SIF_PAGE|SIF_POS,0,max(cw,600)-1,(UINT)cw,ui->scrollX};
        ui->scrollX=SetScrollInfo(ui->window,SB_HORZ,&si,TRUE);
        si.nMax=max(ch,550)-1;si.nPage=(UINT)ch;si.nPos=ui->scrollY;
        ui->scrollY=SetScrollInfo(ui->window,SB_VERT,&si,TRUE);
        GetClientRect(ui->window,&rc);
        if(EqualRect(&before,&rc))break;
    }
    /* A reopened editor normally has identical geometry. Avoid resending
       WM_WINDOWPOSCHANGED and replacing all child regions in that case. */
    if(ui->layoutDpi==ui->dpi && ui->layoutPage==ui->page &&
       ui->layoutLanguage==ui->draft.language && EqualRect(&ui->layoutClient,&rc) &&
       ui->layoutX==ui->scrollX && ui->layoutY==ui->scrollY){
        ui->layingOut=FALSE;
        DragAcceptFiles(ui->window,ui->page==BACKUP);
        return;
    }
    ui->layoutClient=rc;ui->layoutDpi=ui->dpi;ui->layoutPage=ui->page;
    ui->layoutLanguage=ui->draft.language;ui->layoutX=ui->scrollX;ui->layoutY=ui->scrollY;
    int realH=MulDiv(rc.bottom,96,ui->dpi);
    int w=max(MulDiv(rc.right,96,ui->dpi),600),h=max(realH,550);
    int shortView=realH<480;
    int side=w<700?136:w<760?145:min(210,w/5),pad=w<700?8:w<760?12:22;
    int x=side+pad,cw=w-x-pad;
    ui->side=side;
#define AT(id,left,top,width,height) UiPlace(id,left,top,width,height,w)
    int brandSize=shortView?max(24,min(52,realH-274)):88,brandTop=shortView?6:18;
    AT(UI_EMBLEM,(side-brandSize)/2,brandTop,brandSize,brandSize);
    int brandY=brandTop+brandSize;
    AT(UI_BRAND,5,brandY,side-10,32);AT(UI_DESCRIPTOR,4,brandY+34,side-8,23);
    int navY=brandY+62,navH=shortView?max(24,min(30,(realH-navY-64)/5)):36;
    for(int i=0;i<5;++i)AT(UI_PAGE_REMINDERS+i,8,navY+i*navH,side-16,navH-2);
    int languageY=navY+5*navH+7;
    AT(UI_LANGUAGE_LABEL,12,languageY,side-24,23);AT(UI_LANGUAGE,12,languageY+23,side-24,110);
    AT(UI_TITLE,x,10,cw,40);
    int footer=h-47,saveW=min(142,max(134,cw/4)),smallW=min(100,max(75,cw/5));
    AT(IDOK,x,footer,saveW,34);
    AT(IDCANCEL,x+saveW+8,footer,smallW,34);
    int previewW=min(180,cw-saveW-smallW-16);
    AT(IDC_BTN_PREVIEW,x+cw-previewW,footer,previewW,34);
    int top=58,available=footer-8-top;
    int listH=max(48,min(146,available/3));
    AT(UI_LIST_LABEL,x,top,cw,22);AT(IDC_LIST,x,top+24,cw,listH);
    int orderY=top+listH+28,ow=(cw-16)/3;
    AT(UI_UP,x,orderY,ow,30);AT(UI_DOWN,x+ow+8,orderY,ow,30);
    AT(UI_ORDER,x+2*(ow+8),orderY,ow,120);
    int ey=top+listH+63,editorH=max(44,min(76,available/6));
    AT(UI_EDITOR_LABEL,x,ey,cw,22);AT(IDC_EDIT_TEXT,x,ey+23,cw,editorH);
    int ly=ey+editorH+50;
    AT(IDC_CHK_ALWAYS,x,ly,cw/3,26);AT(UI_LIMIT_LABEL,x+cw/3+4,ly,cw/3+12,26);
    AT(IDC_EDIT_COUNT,x+cw*2/3+18,ly,cw/3-18,25);AT(UI_USED,x,ly+29,cw,22);
    HDC measure=GetDC(ui->window);
    int buttonH=31;
    if(measure){
        HGDIOBJ prior=SelectObject(measure,ui->normal);
        TEXTMETRICW metrics;
        if(GetTextMetricsW(measure,&metrics))buttonH=max(buttonH,MulDiv(metrics.tmHeight,96,ui->dpi)+10);
        SelectObject(measure,prior);ReleaseDC(ui->window,measure);
    }
    int bw=(cw-16)/3,ay=min(ly+54,footer-buttonH-9);
    AT(IDC_BTN_ADD,x,ay,bw,buttonH);AT(IDC_BTN_UPDATE,x+bw+8,ay,bw,buttonH);AT(IDC_BTN_DELETE,x+2*(bw+8),ay,bw,buttonH);
    int pw=max(177,min(262,cw*37/100)),gap=w<760?10:20,form=cw-pw-gap;
    int lab=min(173,form*53/100),edit=form-lab-4;
    int step=min(44,max(31,(available-90)/8));
    const int labels[]={UI_FONT_LABEL,UI_SIZE_LABEL,UI_POSITION_LABEL,UI_HORIZONTAL_LABEL,UI_VERTICAL_LABEL,0,UI_MOTION_LABEL,UI_THEME_LABEL};
    const int inputs[]={IDC_CMB_FONT,IDC_EDIT_FONTSIZE,IDC_CMB_POSITION,IDC_EDIT_XMARGIN,IDC_EDIT_YOFFSET,IDC_CHK_AUTOFIT,IDC_CMB_ANIM,IDC_CMB_STYLE};
    for(int i=0;i<8;++i) {
        int y=top+i*step;
        if(!labels[i]) {AT(inputs[i],x,y,form,30);continue;}
        AT(labels[i],x,y,lab,step);
        BOOL cb=i==0||i==2||i==6||i==7;
        if (i==1 || i==3 || i==4) {
            int slider=i==1?IDC_SLIDER_FONTSIZE:i==3?IDC_SLIDER_XMARGIN:IDC_SLIDER_YOFFSET;
            int field=min(48,edit/2);
            AT(slider,x+lab+4,y,max(12,edit-field-4),25);
            AT(inputs[i],x+lab+4+edit-field,y,field,27);
        } else AT(inputs[i],x+lab+4,y,edit,cb?224:27);
    }
    int more=top+8*step;
    int colorW=max(form/2,150);
    AT(UI_TEXT_ONLY,x,more,form-colorW-4,25);AT(UI_COLOR,x+form-colorW,more,colorW,27);
    AT(UI_MY_IMAGE,x,more+29,lab,26);AT(UI_IMAGE_SLOT,x+lab+4,more+29,edit,140);
    AT(UI_IMAGE_ADD,x,more+59,form*2/3-3,26);AT(UI_IMAGE_REMOVE,x+form*2/3,more+59,form/3,26);
    int px=x+form+gap;
    AT(UI_SAMPLE_LABEL,px,top,pw,40);
    BOOL narrow=pw<220;
    int options=top+available-(narrow?172:142);
    AT(UI_SAMPLE,px,top+42,pw,max(24,options-top-76));
    AT(UI_FONT_STATUS,px,options-33,pw,33);
    if(narrow){
        AT(UI_IMPORT_FONT,px,options+113,pw,26);
        AT(UI_REMOVE_FONT,px,options+143,pw,26);
    }else{
        AT(UI_IMPORT_FONT,px,options+113,pw*3/5-2,26);
        AT(UI_REMOVE_FONT,px+pw*3/5,options+113,pw*2/5,26);
    }
    AT(UI_OVERLAY,px,options,pw,26);
    AT(UI_CARD_LABEL,px,options+29,pw/2,24); AT(UI_CARD_MODE,px+pw/2,options+29,pw/2,180);
    AT(UI_CARD_DIM,px,options+61,pw,22); AT(UI_CARD_WIDTH,px,options+84,pw/2-2,26); AT(UI_CARD_HEIGHT,px+pw/2,options+84,pw/2,26);
    AT(UI_INTERVAL_LABEL,x,top,cw,23);AT(IDC_EDIT_INTERVAL,x,top+27,min(180,cw),27);
    AT(UI_DWELL_LABEL,x,top+70,cw,23);AT(IDC_EDIT_DURATION,x,top+97,min(180,cw),27);
    AT(IDC_CHK_STARTUP,x,top+149,cw,30);AT(UI_TIMING_HINT,x,top+194,cw,64);
    AT(UI_BACKUP_HINT,x,top,cw,88);AT(UI_EXPORT,x,top+96,min(240,cw),38);
    AT(UI_IMPORT,x,top+144,min(240,cw),38);AT(UI_DROP_HINT,x,top+202,cw,75);
    AT(UI_HELP_TEXT,x,top,cw,available);
#undef AT
    for(int i=0;i<UI_N(settingsControls);++i) {
        const UiControl *c=&settingsControls[i];
        HWND child=UiChild(c->id);
        BOOL visible=c->page==UI_COMMON || c->page==ui->page;
        if(visible!=!!(GetWindowLongPtrW(child,GWL_STYLE)&WS_VISIBLE))
            ShowWindow(child,visible?SW_SHOWNA:SW_HIDE);
    }
    DragAcceptFiles(ui->window,ui->page==BACKUP);
    ui->layingOut=FALSE;
    RedrawWindow(ui->window,NULL,NULL,RDW_INVALIDATE|RDW_ERASE|RDW_ALLCHILDREN);
}
static void RefreshImport(void);
static void UiStrings(void) {
    ui->guard++;
    BOOL relabel=ui->localized!=1+ui->draft.language;
    if(relabel)SetWindowTextW(ui->window,UiT(L"الإعدادات",L"Settings"));
    /* Mirror native caption buttons independently of physical popup-position choices.
       WS_EX_NOINHERITLAYOUT keeps our explicitly mirrored child coordinates physical. */
    if(relabel)for(int i=0;i<UI_N(settingsControls);++i) {
        const UiControl *c=&settingsControls[i];HWND h=UiChild(c->id);
        if(*c->caption.ar)SetWindowTextW(h,UiW(c->caption));
        LONG_PTR style=GetWindowLongPtrW(h,GWL_STYLE),ex=GetWindowLongPtrW(h,GWL_EXSTYLE);
        BOOL ar=!ui->draft.language;
        if(c->kind==LABEL) {
            style&=~SS_TYPEMASK;
            style|=(c->id==UI_BRAND||c->id==UI_DESCRIPTOR)?SS_CENTER:ar?SS_RIGHT:SS_LEFT;
        }
        if(c->kind==CHECK) {
            style&=~(BS_RIGHTBUTTON|BS_RIGHT|BS_LEFT);style|=ar?(BS_RIGHTBUTTON|BS_RIGHT):BS_LEFT;
        }
        if(c->kind==FIELD) {style&=~(ES_CENTER|ES_RIGHT);style|=ES_RIGHT;}
        ex&=~(WS_EX_RTLREADING|WS_EX_RIGHT|WS_EX_LEFTSCROLLBAR);
        if(c->kind==FIELD||c->kind==LIST)ex|=WS_EX_RTLREADING|WS_EX_RIGHT;
        else if(ar && c->kind!=NUMBER)ex|=WS_EX_RTLREADING;
        if(ar && (c->kind==CHOICE||c->kind==LIST))ex|=WS_EX_RIGHT|WS_EX_LEFTSCROLLBAR;
        if(style==GetWindowLongPtrW(h,GWL_STYLE) && ex==GetWindowLongPtrW(h,GWL_EXSTYLE))continue;
        SetWindowLongPtrW(h,GWL_STYLE,style);SetWindowLongPtrW(h,GWL_EXSTYLE,ex);
        SetWindowPos(h,NULL,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOZORDER|SWP_FRAMECHANGED|SWP_NOACTIVATE);
    }
    HWND language=UiChild(UI_LANGUAGE);
    if(SendMessageW(language,CB_GETCOUNT,0,0)==0){
        SendMessageW(language,CB_ADDSTRING,0,(LPARAM)L"العربية");
        SendMessageW(language,CB_ADDSTRING,0,(LPARAM)L"English");
    }
    SendMessageW(language,CB_SETCURSEL,ui->draft.language,0);
    static const UiWords orders[]={{L"بالترتيب",L"Ordered"},{L"عشوائي",L"Random"}};
    UiCombo(UI_ORDER,orders,2,ui->draft.randomMode);
    UiCombo(IDC_CMB_ANIM,uiMotions,UI_N(uiMotions),ui->draft.anim);
    HWND art=UiChild(IDC_CMB_STYLE);
    BOOL first=SendMessageW(art,CB_GETCOUNT,0,0)==0;
    SendMessageW(art,CB_SETCURSEL,(WPARAM)-1,0);
    const WCHAR *selected=ui->draft.artwork;
    for(int i=0;i<ART_COUNT;i++){
        int row=i;
        if(first)row=(int)SendMessageW(art,CB_ADDSTRING,0,(LPARAM)builtInArt[i].name);
        if(!wcscmp(selected,builtInArt[i].id))SendMessageW(art,CB_SETCURSEL,row,0);
    }
    SendMessageW(art,CB_SETDROPPEDWIDTH,UiScale(370),0);
    HWND slots=UiChild(UI_IMAGE_SLOT);SendMessageW(slots,CB_RESETCONTENT,0,0);
    for(int i=0;i<3;i++){
        const UserImage *im=&ui->draft.images[i];
        WCHAR label[128];swprintf(label,128,L"%d · %ls",i+1,im->size?im->name:UiT(L"فارغة",L"Empty"));
        SendMessageW(slots,CB_ADDSTRING,0,(LPARAM)label);
    }
    if(ImageSlot(selected)>=0)ui->slot=ImageSlot(selected);
    SendMessageW(slots,CB_SETCURSEL,ui->slot,0);
    EnableWindow(UiChild(UI_IMAGE_REMOVE),ui->draft.images[ui->slot].size!=0);
    CheckDlgButton(ui->window,UI_TEXT_ONLY,!*selected?BST_CHECKED:BST_UNCHECKED);
    UiCombo(IDC_CMB_POSITION,uiPositions,UI_N(uiPositions),ui->draft.position);
    static const UiWords modes[]={{L"قديم",L"Legacy"},{L"صغير",L"Small"},{L"متوسط",L"Medium"},{L"مخصص",L"Custom"},{L"كبير",L"Large"}};
    UiCombo(UI_CARD_MODE,modes,5,ui->draft.cardMode);
    HWND cb=UiChild(IDC_CMB_FONT);SendMessageW(cb,CB_RESETCONTENT,0,0);
    const WCHAR *const familyAr[]={L"عارف رقعة",L"أميري",L"ريم كوفي",L"القاهرة",L"تجوال",L"تشانغا",L"Segoe UI",L"نوتو نسخ عربي",L"آي بي إم بلكس عربي",L"لاله زار",L"مركزي"};
    for(int i=0;i<FONT_COUNT;++i){
        const WCHAR *name=i>=FONT_PERSONAL?ui->draft.personal[i-FONT_PERSONAL].family:
            ui->draft.language?DisplayFontName(i):familyAr[i];
        if(!name[0])continue;
        int row=(int)SendMessageW(cb,CB_ADDSTRING,0,(LPARAM)name);
        SendMessageW(cb,CB_SETITEMDATA,row,i);
        if(ui->draft.fontIndex==i)SendMessageW(cb,CB_SETCURSEL,row,0);
    }
    ui->localized=1+ui->draft.language;
    UiText(UI_TITLE,UiW(uiTitles[ui->page]));
    ui->guard--;
}
static void DropPreviewArt(void){
    if(ui->art)DeleteObject(ui->art);ui->art=NULL;ui->artKey[0]=0;
}
static void UiPreview(void) {
    if(wcscmp(ui->draft.artwork,ui->artKey)){
        DropPreviewArt();
        if(!ui->art)ui->art=ConfigArt(&ui->draft);
        wcscpy(ui->artKey,ui->draft.artwork);
    }
    int idx=ui->draft.fontIndex,size=ui->draft.fontSize;
    BOOL ok=FALSE;UINT entered=GetDlgItemInt(ui->window,IDC_EDIT_FONTSIZE,&ok,FALSE);
    if(ok&&entered>=8&&entered<=177)size=(int)entered;
    if(idx!=ui->previewIdx||size!=ui->previewSize||!ui->preview) {
        /* Point-size changes need a new HFONT, not another font registration. */
        if(ui->preview){
            if(idx==ui->previewIdx && idx<FONT_PERSONAL)DeleteObject(ui->preview);
            else ReleasePreviewFont(ui->preview);
        }
        ui->preview=PreviewFont(&ui->draft,idx,size,ui->dpi);
        if(!ui->preview)ReleaseFace(&previewFace);
        ui->previewIdx=idx;ui->previewSize=size;
    }
    WCHAR fontStatus[160]={0};
    if(previewFace!=idx){
        const WCHAR *requested=idx>=FONT_PERSONAL?ui->draft.personal[idx-FONT_PERSONAL].family:DisplayFontName(idx);
        swprintf(fontStatus,160,UiT(L"تعذّر استخدام %ls. الخط الفعلي: %ls",L"%ls unavailable. Using %ls."),requested,DisplayFontName(previewFace));
    }
    if(!*fontStatus && ui->art){
        int lightness=ArtworkLightness(ui->art);
        if(!ui->draft.inkValue)
            wcscpy(fontStatus,UiT(L"لون تلقائي حسب سطوع الخلفية",L"Automatic color based on brightness"));
        else if(lightness>=0 && abs(InkLightness(CardInk(&ui->draft))-lightness)<80)
            wcscpy(fontStatus,UiT(L"التباين ضعيف. جرّب لونًا أوضح.",L"Low contrast. Try another text color."));
    }
    UiText(UI_FONT_STATUS,fontStatus);
    InvalidateRect(UiChild(UI_COLOR),NULL,FALSE);
    if(ui->artKey[0] && !ui->art)UiText(UI_FONT_STATUS,UiT(L"تعذرت قراءة الخلفية. سيُعرض الذكر نصًا.",L"Background unavailable. The reminder will use text only."));
    WCHAR text[MAX_TEXT];
    GetDlgItemTextW(ui->window,IDC_EDIT_TEXT,text,MAX_TEXT);
    if(!text[0])wcscpy(text,L"سُبْحَانَ اللَّهِ وَبِحَمْدِهِ");
    HDC dc=GetDC(ui->window); HGDIOBJ old=SelectObject(dc,ui->preview);
    MONITORINFO mi={sizeof(mi)}; GetMonitorInfoW(MonitorFromWindow(ui->window,MONITOR_DEFAULTTONEAREST),&mi);
    DropLayout(&previewLayout);
    int prior=ui->draft.fontSize;ui->draft.fontSize=size;
    CardLayout card=MeasureCard(dc,&ui->draft,text,ui->dpi,mi.rcWork.right-mi.rcWork.left,mi.rcWork.bottom-mi.rcWork.top,TRUE);
    FitImage(&card,ui->art,&ui->draft,ui->dpi,mi.rcWork.bottom-mi.rcWork.top);
    ui->draft.fontSize=prior;previewLayout=card;
    SelectObject(dc,old);ReleaseDC(ui->window,dc);
    WCHAR label[96];swprintf(label,96,UiT(L"المعاينة (%d × %d بكسل)",L"Preview (%d × %d px)"),card.w,card.h);UiText(UI_SAMPLE_LABEL,label);
    EnableWindow(UiChild(UI_REMOVE_FONT),idx>=FONT_PERSONAL);
    RefreshImport();
    EnableWindow(UiChild(UI_CARD_WIDTH),ui->draft.cardMode==3);EnableWindow(UiChild(UI_CARD_HEIGHT),ui->draft.cardMode==3);
    UiText(UI_SAMPLE,text);InvalidateRect(UiChild(UI_SAMPLE),NULL,TRUE);
}
static void UiUpdateInfo(void) {
    int index=UiIndex(&ui->draft,ui->selected);
    WCHAR label[160];
    if(index<0) {
        swprintf(label,UI_N(label),UiT(L"عدد الأذكار: %d من %d",L"Reminders: %d of %d"),ui->draft.count,MAX_AZKAR);
    }else{
        const Zikr *item=&ui->draft.items[index];
        int current=UiIndex(&g_cfg,item->id);
        int shown=g_cfg.lastDate==TodayInt()&&current>=0?g_cfg.items[current].shown:0;
        swprintf(label,UI_N(label),UiT(L"مرات العرض المحتسبة اليوم: %d",L"Counted displays today: %d"),shown);
    }
    UiText(UI_USED,label);
    EnableWindow(UiChild(IDC_BTN_DELETE),index>=0);EnableWindow(UiChild(IDC_BTN_UPDATE),index>=0);
    EnableWindow(UiChild(IDC_BTN_ADD),ui->draft.count<MAX_AZKAR);
}
static void UiList(BOOL loadEditor) {
    ui->guard++;
    HWND lb=UiChild(IDC_LIST);SendMessageW(lb,LB_RESETCONTENT,0,0);
    int index=UiIndex(&ui->draft,ui->selected);
    for(int i=0;i<ui->draft.count;++i) {
        WCHAR numbered[MAX_TEXT+20];
        swprintf(numbered,UI_N(numbered),L"%d. %ls",i+1,ui->draft.items[i].text);
        LRESULT row=SendMessageW(lb,LB_ADDSTRING,0,(LPARAM)numbered);
        if(row>=0)SendMessageW(lb,LB_SETITEMDATA,row,ui->draft.items[i].id);
    }
    SendMessageW(lb,LB_SETCURSEL,index,0);
    EnableWindow(UiChild(UI_UP),index>0);
    EnableWindow(UiChild(UI_DOWN),index>=0 && index+1<ui->draft.count);
    if(loadEditor) {
        int limit=index<0?0:ui->draft.items[index].limit;
        UiText(IDC_EDIT_TEXT,index<0?L"":ui->draft.items[index].text);
        CheckDlgButton(ui->window,IDC_CHK_ALWAYS,limit?BST_UNCHECKED:BST_CHECKED);
        SetDlgItemInt(ui->window,IDC_EDIT_COUNT,limit?limit:5,FALSE);
        EnableWindow(UiChild(IDC_EDIT_COUNT),limit!=0);
        ui->editorDirty=FALSE;
    }
    UiUpdateInfo();ui->guard--;
}
static void UiPopulate(void) {
    ui->guard++;
    SetDlgItemInt(ui->window,UI_CARD_WIDTH,ui->draft.cardWidth,FALSE);
    SetDlgItemInt(ui->window,UI_CARD_HEIGHT,ui->draft.cardHeight,FALSE);
    CheckDlgButton(ui->window,UI_OVERLAY,ui->draft.overlay?BST_CHECKED:BST_UNCHECKED);
    SetDlgItemInt(ui->window,IDC_EDIT_FONTSIZE,ui->draft.fontSize,FALSE);
    SetDlgItemInt(ui->window,IDC_EDIT_XMARGIN,ui->draft.xMargin,FALSE);
    SetDlgItemInt(ui->window,IDC_EDIT_YOFFSET,ui->draft.yOffset,FALSE);
    SetDlgItemInt(ui->window,IDC_EDIT_INTERVAL,ui->draft.intervalSec,FALSE);
    SetDlgItemInt(ui->window,IDC_EDIT_DURATION,ui->draft.durationSec,FALSE);
    CheckDlgButton(ui->window,IDC_CHK_AUTOFIT,ui->draft.autoFit?BST_CHECKED:BST_UNCHECKED);
    CheckDlgButton(ui->window,IDC_CHK_STARTUP,ui->draft.startup?BST_CHECKED:BST_UNCHECKED);
    SendDlgItemMessageW(ui->window,IDC_SLIDER_FONTSIZE,TBM_SETPOS,TRUE,ui->draft.fontSize);
    SendDlgItemMessageW(ui->window,IDC_SLIDER_XMARGIN,TBM_SETPOS,TRUE,ui->draft.xMargin);
    SendDlgItemMessageW(ui->window,IDC_SLIDER_YOFFSET,TBM_SETPOS,TRUE,ui->draft.yOffset);
    UiStrings();UiList(TRUE);ui->guard--;
}
static void UiGo(int page) {
    int previous=ui->page;
    if(previous!=page)ui->scrollY=0;
    ui->page=page;
    InvalidateRect(UiChild(UI_PAGE_REMINDERS+previous),NULL,FALSE);
    InvalidateRect(UiChild(UI_PAGE_REMINDERS+page),NULL,FALSE);
    UiText(UI_TITLE,UiW(uiTitles[page]));UiLayout();
    if(page==APPEARANCE)UiPreview();
    else {
        DropPreviewArt();
        DropLayout(&previewLayout);
        if(ui->preview){ReleasePreviewFont(ui->preview);ui->preview=NULL;}
        ui->previewIdx=-1;
    }
    if(page==ADHKAR)UiUpdateInfo();
}
static BOOL UiNumber(int id,int low,int high,int *out,int page) {
    WCHAR digits[20];int len=GetWindowTextLengthW(UiChild(id)),v=0;
    if(len<1||len>=UI_N(digits))goto bad;
    GetWindowTextW(UiChild(id),digits,UI_N(digits));
    for(int i=0;i<len;++i) {
        int d=digits[i];
        if(d>=0x660&&d<=0x669)d=d-0x660+'0';
        if(d>=0x6f0&&d<=0x6f9)d=d-0x6f0+'0';
        if(d<'0'||d>'9'||v>high/10+1)goto bad;
        v=v*10+(d-'0');if(v>high)goto bad;
    }
    if(v>=low){*out=v;return TRUE;}
bad:;
    WCHAR message[144];
    swprintf(message,UI_N(message),UiT(L"أدخل عددًا صحيحًا من %d إلى %d في الحقل المحدد.",L"Enter a whole number from %d to %d in the selected field."),low,high);
    UiGo(page);UiError(message,message);SetFocus(UiChild(id));return FALSE;
}
static BOOL UiEditor(BOOL add) {
    int index=UiIndex(&ui->draft,ui->selected);
    if(add&&ui->draft.count==MAX_AZKAR){UiError(L"بلغت القائمة ٦٤ ذكرًا.",L"The list already contains 64 reminders.");return FALSE;}
    if(!add&&index<0)return FALSE;
    WCHAR value[MAX_TEXT];int n=GetWindowTextLengthW(UiChild(IDC_EDIT_TEXT));
    if(n==0||n>=MAX_TEXT){UiGo(ADHKAR);UiError(L"أدخل نصًا من ١ إلى ٥١١ وحدة UTF-16.",L"Enter between 1 and 511 UTF-16 units.");SetFocus(UiChild(IDC_EDIT_TEXT));return FALSE;}
    GetWindowTextW(UiChild(IDC_EDIT_TEXT),value,MAX_TEXT);
    if(!WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,value,n,NULL,0,NULL,NULL)){UiGo(ADHKAR);UiError(L"النص يحتوي على محرف Unicode غير صالح.",L"The reminder contains an invalid Unicode character.");return FALSE;}
    int limit=0;
    if(IsDlgButtonChecked(ui->window,IDC_CHK_ALWAYS)!=BST_CHECKED&&
       !UiNumber(IDC_EDIT_COUNT,1,1000,&limit,ADHKAR))return FALSE;
    if(add) {
        index=ui->draft.count++;
        Zikr *newItem=&ui->draft.items[index];memset(newItem,0,sizeof *newItem);
        while(UiIndex(&ui->draft,ui->nextId)>=0||UiIndex(&g_cfg,ui->nextId)>=0)
            ui->nextId=(ui->nextId==INT_MAX?1:ui->nextId+1);
        newItem->id=ui->selected=ui->nextId;ui->nextId=(ui->nextId==INT_MAX?1:ui->nextId+1);
    }
    Zikr *item=&ui->draft.items[index];wcscpy(item->text,value);item->limit=limit;
    ui->dirty=TRUE;UiList(TRUE);return TRUE;
}
static void ShowSavedReminder(BOOL afterSave){
    if(sessionLocked)return;
    if(!g_cfg.count){
        if(savedPreview)HidePopupNow();
        if(!afterSave)UiError(L"أضف ذكرًا واحفظه أولًا.",L"Add and save a reminder first.");
        return;
    }
    if(!afterSave && IsWindowVisible(g_hPopup) && !savedPreview)return;
    int i=UiIndex(&g_cfg,ui->selected);
    RenderNotification(g_cfg.items[i<0?0:i].text,TRUE);
}
static BOOL UiReadDraft(void) {
    if(ui->editorDirty && !UiEditor(UiIndex(&ui->draft,ui->selected)<0))return FALSE;
    return UiNumber(UI_CARD_WIDTH,96,2048,&ui->draft.cardWidth,APPEARANCE)&&
        UiNumber(UI_CARD_HEIGHT,48,2048,&ui->draft.cardHeight,APPEARANCE)&&
        UiNumber(IDC_EDIT_FONTSIZE,8,177,&ui->draft.fontSize,APPEARANCE)&&
        UiNumber(IDC_EDIT_XMARGIN,0,400,&ui->draft.xMargin,APPEARANCE)&&
        UiNumber(IDC_EDIT_YOFFSET,0,777,&ui->draft.yOffset,APPEARANCE)&&
        UiNumber(IDC_EDIT_INTERVAL,5,86400,&ui->draft.intervalSec,TIMING)&&
        UiNumber(IDC_EDIT_DURATION,1,120,&ui->draft.durationSec,TIMING);
}
#include "personal.inc"
static void RefreshImport(void){if(pendingFont.thread)ImportControls(TRUE);}
#include "preview-drag.inc"
static BOOL StageImage(const WCHAR *path,int slot){
    if(slot<0 || slot>=3 || !LocalFontPath(path))return FALSE;
    StoreBytes data={0};UserImage image={0};
    const WCHAR *name=wcsrchr(path,L'\\');if(!name || wcslen(++name)>=96)return FALSE;
    const WCHAR *ext=wcsrchr(name,L'.');
    if(!ext || (_wcsicmp(ext,L".png") && _wcsicmp(ext,L".jpg") && _wcsicmp(ext,L".jpeg")))return FALSE;
    if(StoreRead(path,ART_MAX_BYTES,&data) || data.size<8 ||
       ((!_wcsicmp(ext,L".png"))!=((BYTE)data.bytes[0]==0x89))){free(data.bytes);return FALSE;}
    HBITMAP bitmap=DecodeArtwork((BYTE*)data.bytes,(DWORD)data.size,&image);free(data.bytes);
    if(!bitmap)return FALSE;DeleteObject(bitmap);
    wcscpy(image.name,name);ui->draft.images[slot]=image;
    swprintf(ui->draft.artwork,65,L"slot-%d",slot+1);return TRUE;
}
static BOOL UiSave(void) {
    if(!ui->dirty&&!ui->editorDirty){ShowSavedReminder(TRUE);return TRUE;}
    if(!UiReadDraft())return FALSE;
    Config *candidate=&ui->draft;
    PreviousSettings old=BeforeApply(candidate);
    candidate->lastDate=TodayInt();
    for(int i=0;i<candidate->count;++i) {
        Zikr *item=&candidate->items[i];int pos=UiIndex(&g_cfg,item->id);
        item->shown=g_cfg.lastDate==candidate->lastDate&&pos>=0?g_cfg.items[pos].shown:0;
    }
    BOOL created[PERSONAL_SLOTS]={0};
    BOOL prepared=PrepareFontFiles(created);
    if(!prepared || !CommitConfig(ui->window,candidate,FALSE)) {
        for(int i=0;i<PERSONAL_SLOTS;i++)if(created[i]){WCHAR p[MAX_PATH];if(PersonalPath(&candidate->personal[i],p))DeleteFileW(p);}
        if(!prepared)UiError(L"تعذر حفظ ملف الخط. تحقق من صلاحيات مجلد الخطوط.",L"Could not save the font file. Check font folder permissions.");
        return FALSE;
    }
    DropStaged();
    SettingsApplied(&old,FALSE);ui->dirty=ui->editorDirty=FALSE;
    ShowSavedReminder(TRUE);
    // DropStaged releases the temporary font. Rebind the editor to installed assets.
    if(ui->page==APPEARANCE)UiPreview();
    UiUpdateInfo();
    return TRUE;
}
static BOOL UiResolve(void) {
    if(!ui->dirty&&!ui->editorDirty)return TRUE;
    int result=MessageBoxW(ui->window,UiT(L"هل تريد حفظ التغييرات؟ اختر «نعم» للحفظ أو «لا» للتجاهل أو «إلغاء» للعودة إلى المسودة.",L"Save your changes? Choose Yes to save, No to discard, or Cancel to return to the draft."),UiT(L"تغييرات غير محفوظة",L"Unsaved changes"),MB_YESNOCANCEL|MB_DEFBUTTON3|MB_ICONQUESTION|(ui->draft.language?0:MB_RIGHT|MB_RTLREADING));
    if(result==IDCANCEL||result==0)return FALSE;
    if(result==IDYES)return UiSave();
    DropStaged();CopyActiveConfig(&ui->draft,&g_cfg);ui->dirty=ui->editorDirty=FALSE;
    ui->selected=ui->draft.count?ui->draft.items[0].id:0;UiPopulate();UiGo(ui->page);return TRUE;
}
static void UiNoticePath(const WCHAR *intro,const WCHAR *path) {
    size_t n=wcslen(intro)+wcslen(path)+12;
    WCHAR *message=(WCHAR*)calloc(n,sizeof(WCHAR));
    if(!message){UiError(L"تعذّر عرض مسار الملف.",L"Could not display the file path.");return;}
    swprintf(message,n,L"%ls\r\n\u2066%ls\u2069",intro,path);
    MessageBoxW(ui->window,message,UiW(uiTitles[BACKUP]),MB_ICONINFORMATION|MB_OK|(ui->draft.language?0:MB_RIGHT|MB_RTLREADING));
    free(message);
}
static BOOL UiPick(BOOL exporting,WCHAR *path,DWORD cap) {
    OPENFILENAMEW ofn={0};ofn.lStructSize=sizeof(ofn);ofn.hwndOwner=ui->window;
    ofn.lpstrTitle=exporting?UiT(L"تصدير نسخة احتياطية",L"Export a backup"):UiT(L"استيراد نسخة احتياطية",L"Import a backup");
    ofn.lpstrFilter=UiT(L"نسخ احتياطية (*.latbackup)\0*.latbackup\0كل الملفات\0*.*\0",L"Backup files (*.latbackup)\0*.latbackup\0All files\0*.*\0");
    ofn.lpstrFile=path;ofn.nMaxFile=cap;ofn.lpstrDefExt=L"latbackup";
    ofn.Flags=OFN_EXPLORER|OFN_NOCHANGEDIR|OFN_PATHMUSTEXIST|(exporting?OFN_OVERWRITEPROMPT:OFN_FILEMUSTEXIST);
    if(exporting)wcscpy(path,L"LaTaqnat.latbackup");
    BOOL ok=exporting?GetSaveFileNameW(&ofn):GetOpenFileNameW(&ofn);
    if(!ok&&CommDlgExtendedError())UiError(L"تعذّر فتح نافذة اختيار الملف.",L"Windows could not open the file picker.");
    return ok;
}
static void UiRestoreInto(const WCHAR *path,Config *restored) {
    int date=0;
    if(!ReadBackup(ui->window,path,restored,&date))return;
    WCHAR info[580];
    swprintf(info,UI_N(info),UiT(
        L"إصدار النسخة: 1\r\nتاريخ النسخة: %04d-%02d-%02d\r\nعدد الأذكار: %d\r\nالتشغيل عند تسجيل الدخول: %ls\r\n\r\nهل تريد استبدال البيانات الحالية؟ ستُحفظ نسخة منها قبل الاستعادة.",
        L"Backup version: 1\r\nBackup date: %04d-%02d-%02d\r\nReminders: %d\r\nStart at sign-in: %ls\r\n\r\nReplace current data? A recovery copy will be saved first."),
        date/10000,date/100%100,date%100,restored->count,restored->startup?UiT(L"مفعّل",L"On"):UiT(L"معطّل",L"Off"));
    int answer=MessageBoxW(ui->window,info,UiT(L"تأكيد الاستعادة",L"Confirm restore"),MB_YESNO|MB_DEFBUTTON2|MB_ICONQUESTION|(ui->draft.language?0:MB_RIGHT|MB_RTLREADING));
    if(answer!=IDYES||!UiResolve())return;
    PreviousSettings old=BeforeApply(restored);
    if(!CommitConfig(ui->window,restored,TRUE))return;
    SettingsApplied(&old,TRUE);CopyActiveConfig(&ui->draft,&g_cfg);ui->dirty=ui->editorDirty=0;
    ui->selected=ui->draft.count?ui->draft.items[0].id:0;UiPopulate();UiGo(BACKUP);
    UiNoticePath(UiT(L"تمت الاستعادة. حُفظت نسخة البيانات السابقة هنا:",L"Restore complete. Your previous data was saved here:"),g_lastRestoreSnapshot);
}
static void UiRestore(const WCHAR *path) {
    Config *scratch=NewScratchConfig(ui->window);
    if(!scratch)return;
    UiRestoreInto(path,scratch);
    VirtualFree(scratch,0,MEM_RELEASE);
}
static void UiFile(BOOL exporting) {
    DWORD cap=32768;WCHAR *path=(WCHAR*)calloc(cap,sizeof(*path));
    if(!path){UiError(L"الذاكرة غير كافية.",L"Insufficient memory.");return;}
    if(UiPick(exporting,path,cap)) {
        if(!exporting)UiRestore(path);
        else if(UiResolve()) {
            Config *snapshot=NULL;
            if(g_cfg.lastDate!=TodayInt()){
                snapshot=NewScratchConfig(ui->window);
                if(!snapshot){free(path);return;}
                CopyActiveConfig(snapshot,&g_cfg);
                StoreRollover(snapshot);
            }
            BOOL ok=ExportBackup(ui->window,path,snapshot?snapshot:&g_cfg);
            if(snapshot)VirtualFree(snapshot,0,MEM_RELEASE);
            if(ok)UiNoticePath(UiT(L"حُفظت النسخة الاحتياطية هنا:",L"Backup saved here:"),path);
        }
    }
    free(path);
}
static void UiDrop(HDROP drop) {
    UINT count=DragQueryFileW(drop,0xffffffff,NULL,0),len=DragQueryFileW(drop,0,NULL,0);
    WCHAR *path=NULL;
    if(ui->page==BACKUP&&count==1&&len>0&&len<32768) {
        path=(WCHAR*)calloc(len+1,sizeof(*path));
        if(path && DragQueryFileW(drop,0,path,len+1)!=len){free(path);path=NULL;}
    }
    DragFinish(drop);
    if(path){UiRestore(path);free(path);}
    else if(ui->page==BACKUP)UiError(L"أفلت ملف نسخة احتياطية واحدًا.",L"Drop one backup file at a time.");
}
static void UiFill(HDC dc,const RECT *rect,COLORREF color) {
    SetDCBrushColor(dc,color);FillRect(dc,rect,(HBRUSH)GetStockObject(DC_BRUSH));
}
static void UiDraw(const DRAWITEMSTRUCT *d) {
    int id=(int)d->CtlID;HDC dc=d->hDC;RECT box=d->rcItem;
    int save=SaveDC(dc);SetBkMode(dc,TRANSPARENT);
    if(id==UI_EMBLEM) {
        UiFill(dc,&box,uiIndigo);
        if(ui->mark)DrawIconEx(dc,0,0,ui->mark,box.right,box.bottom,0,NULL,DI_NORMAL);
    }else if(id==UI_SAMPLE) {
        const StyleDef *theme=&g_styles[ui->draft.style];
        UiFill(dc,&box,uiPaper);
        float scale=previewLayout.w && previewLayout.h?min((float)box.right/previewLayout.w,(float)box.bottom/previewLayout.h):1.f;
        scale=ui->dragEdges?ui->dragScale:min(1.f,scale);int sw=(int)(previewLayout.w*scale),sh=(int)(previewLayout.h*scale);
        box.left=(box.right-sw)/2;box.top=(box.bottom-sh)/2;box.right=box.left+sw;box.bottom=box.top+sh;
        if(ui->dragEdges){
            if(ui->dragEdges&1){box.right=ui->dragBox.right;box.left=box.right-sw;}
            if(ui->dragEdges&2){box.left=ui->dragBox.left;box.right=box.left+sw;}
            if(ui->dragEdges&4){box.bottom=ui->dragBox.bottom;box.top=box.bottom-sh;}
            if(ui->dragEdges&8){box.top=ui->dragBox.top;box.bottom=box.top+sh;}
        }
        if(ui->draft.artwork[0] || !ui->draft.overlay){
            WCHAR sample[MAX_TEXT];GetWindowTextW(d->hwndItem,sample,MAX_TEXT);
            DrawImageCard(dc,box,&ui->draft,&previewLayout,ui->art,ui->preview,sample,ui->dpi,scale);
            RestoreDC(dc,save);return;
        }
        UiFill(dc,&box,theme->bg);
        if(theme->bg!=theme->bg2) {
            COLORREF colors[]={theme->bg,theme->bg2};TRIVERTEX v[2]={0};v[0].x=box.left;v[0].y=box.top;v[1].x=box.right;v[1].y=box.bottom;
            for(int i=0;i<2;++i){v[i].Red=GetRValue(colors[i])<<8;v[i].Green=GetGValue(colors[i])<<8;v[i].Blue=GetBValue(colors[i])<<8;}
            GRADIENT_RECT g={0,1};GradientFill(dc,v,2,&g,1,GRADIENT_FILL_RECT_V);
        }
        SetDCBrushColor(dc,theme->accent);FrameRect(dc,&box,(HBRUSH)GetStockObject(DC_BRUSH));
        WCHAR text[MAX_TEXT];GetWindowTextW(d->hwndItem,text,MAX_TEXT);
        if(ui->preview)SelectObject(dc,ui->preview);
        if(!ui->draft.overlay){box.top+=(int)(previewLayout.band*scale);UiFill(dc,&box,uiPaper);}
        InflateRect(&box,-(int)(UiScale(ui->draft.style==3?35:25)*scale),-(int)(UiScale(12)*scale));
        if(previewLayout.text && PaintTextLayout(previewLayout.text,dc,box,scale,previewLayout.extent.height,CardInk(&ui->draft))){RestoreDC(dc,save);return;}
        RECT calc=box;UINT flags=DT_CENTER|DT_NOPREFIX|DT_WORDBREAK|DT_RTLREADING|DT_EDITCONTROL;
        DrawTextW(dc,text,-1,&calc,flags|DT_CALCRECT);
        int available=box.bottom-box.top,required=calc.bottom-calc.top;
        if(required<available)box.top+=(available-required)/2;
        SetTextColor(dc,CardInk(&ui->draft));DrawTextW(dc,text,-1,&box,flags);
    }else{
        BOOL nav=id>=UI_PAGE_REMINDERS&&id<=UI_PAGE_HELP,selected=nav&&id==UI_PAGE_REMINDERS+ui->page;
        COLORREF bg=nav?(selected?uiSand:uiIndigo):id==IDOK?uiIndigo:uiPaper;
        COLORREF fg=nav&&!selected?uiSideText:id==IDOK?uiSideText:uiInk;
        if(ui->contrast && selected)fg=GetSysColor(COLOR_HIGHLIGHTTEXT);
        if(nav && !selected && ui->hotNav==d->hwndItem && !ui->contrast)bg=RGB(63,60,90);
        if(d->itemState&ODS_SELECTED){bg=ui->contrast?GetSysColor(COLOR_HIGHLIGHT):selected?RGB(221,199,172):RGB(88,79,114);fg=ui->contrast?GetSysColor(COLOR_HIGHLIGHTTEXT):selected?uiInk:uiSideText;}
        if(d->itemState&ODS_DISABLED){bg=ui->contrast?GetSysColor(COLOR_BTNFACE):RGB(225,222,215);fg=ui->contrast?GetSysColor(COLOR_GRAYTEXT):RGB(104,99,104);}
        UiFill(dc,&box,nav?uiIndigo:bg);
        if(nav && bg!=uiIndigo){
            SelectObject(dc,GetStockObject(DC_BRUSH));SelectObject(dc,GetStockObject(NULL_PEN));
            SetDCBrushColor(dc,bg);RoundRect(dc,box.left,box.top,box.right,box.bottom,UiScale(8),UiScale(8));
        }
        if(!nav){SetDCBrushColor(dc,RGB(135,125,139));FrameRect(dc,&box,(HBRUSH)GetStockObject(DC_BRUSH));}
        if(id==UI_COLOR){
            RECT chip={UiScale(6),UiScale(5),UiScale(23),box.bottom-UiScale(5)};
            UiFill(dc,&chip,ImageInk(&ui->draft,ui->art));FrameRect(dc,&chip,GetSysColorBrush(COLOR_WINDOWFRAME));
            box.left+=UiScale(23);
        }
        SetTextColor(dc,fg);SelectObject(dc,(id==IDOK||nav)?ui->bold:ui->normal);
        WCHAR text[96];GetWindowTextW(d->hwndItem,text,UI_N(text));InflateRect(&box,-UiScale(4),-1);
        DrawTextW(dc,text,-1,&box,DT_CENTER|DT_SINGLELINE|DT_VCENTER|DT_NOPREFIX|(ui->draft.language?0:DT_RTLREADING));
        if(d->itemState&ODS_FOCUS){InflateRect(&box,-1,-2);DrawFocusRect(dc,&box);}
    }
    RestoreDC(dc,save);
}
static void UiSizeWindow(void) {
    POINT pt;GetCursorPos(&pt);HMONITOR h=MonitorFromPoint(pt,MONITOR_DEFAULTTOPRIMARY);
    MONITORINFO mi={sizeof(mi)};GetMonitorInfoW(h,&mi);UINT dx=96,dy=96;
    if(FAILED(GetDpiForMonitor(h,MDT_EFFECTIVE_DPI,&dx,&dy)))dx=96;
    ui->dpi=dx;
    int workW=mi.rcWork.right-mi.rcWork.left,workH=mi.rcWork.bottom-mi.rcWork.top;
    int width=min(workW,UiScale(970)),height=min(workH,UiScale(696));
    SetWindowPos(ui->window,NULL,mi.rcWork.left+(workW-width)/2,mi.rcWork.top+(workH-height)/2,width,height,SWP_NOACTIVATE|SWP_NOZORDER);
}
/* The saved reminder outlives the editor and uses committed assets. */
static void UiEnd(void) {
    CancelImport();
    DropPreviewArt();ui->lastArt[0]=0;
    ShowWindow(ui->window,SW_HIDE);
    DragAcceptFiles(ui->window,FALSE);
    if (ui->preview) { ReleasePreviewFont(ui->preview); ui->preview=NULL; }
    ui->previewIdx=-1; ui->dirty=ui->editorDirty=FALSE;
    DropLayout(&previewLayout);DropStaged();
    g_hDlg=NULL;
    DestroyWindow(ui->window);
}
static void UiBegin(HWND hwnd) {
    g_hDlg=hwnd; ui->guard++;
    ui->scrollX=ui->scrollY=0;
    CopyActiveConfig(&ui->draft,&g_cfg); ui->page=APPEARANCE; ui->nextId=1;
    ui->dirty=ui->editorDirty=FALSE;ui->selected=g_cfg.count?g_cfg.items[0].id:0;
    UINT previousDpi=ui->dpi;
    if(!ui->normal)UiSizeWindow();
    if (!ui->normal || ui->dpi!=previousDpi) UiFonts();
    UiPopulate();UiGo(APPEARANCE);ui->guard--;
}
static BOOL UiCommand(int id,int code) {
    if(ui->guard)return TRUE;
    if(pendingFont.thread && (id==IDOK || id==UI_IMPORT || id==UI_EXPORT || id==UI_REMOVE_FONT || id==IDC_CMB_FONT))return TRUE;
    if(id==UI_LANGUAGE){
        HWND picker=UiChild(id);
        if(code==CBN_SELENDCANCEL){
            SendMessageW(picker,CB_SETCURSEL,ui->draft.language,0);
            return TRUE;
        }
        if(code!=CBN_SELENDOK && (code!=CBN_SELCHANGE || SendMessageW(picker,CB_GETDROPPEDSTATE,0,0)))return FALSE;
        int next=(int)SendMessageW(picker,CB_GETCURSEL,0,0);
        if(next<0 || next>1 || next==ui->draft.language)return TRUE;
        SendMessageW(ui->window,WM_SETREDRAW,FALSE,0);
        ui->draft.language=next;
        ui->dirty=TRUE;
        UiStrings();UiGo(ui->page);
        SendMessageW(ui->window,WM_SETREDRAW,TRUE,0);
        RedrawWindow(ui->window,NULL,NULL,RDW_INVALIDATE|RDW_ERASE|RDW_ALLCHILDREN|RDW_FRAME);
        return TRUE;
    }
    if(id>=UI_PAGE_REMINDERS&&id<=UI_PAGE_HELP&&code==BN_CLICKED){UiGo(id-UI_PAGE_REMINDERS);return TRUE;}
    if(id==IDOK){UiSave();return TRUE;}
    if(id==IDCANCEL){UiEnd();return TRUE;}
    if(id==UI_IMPORT_FONT){ChoosePersonalFont();return TRUE;}
    if(id==UI_REMOVE_FONT){RemovePersonalFont();return TRUE;}
    if(id==UI_EXPORT||id==UI_IMPORT){UiFile(id==UI_EXPORT);return TRUE;}
    if(id==IDC_BTN_PREVIEW){ShowSavedReminder(FALSE);return TRUE;}
    if(id==IDC_LIST&&code==LBN_SELCHANGE) {
        HWND lb=UiChild(IDC_LIST);int row=(int)SendMessageW(lb,LB_GETCURSEL,0,0);
        int selected=row<0?0:(int)SendMessageW(lb,LB_GETITEMDATA,row,0);
        if(ui->editorDirty&&!UiEditor(UiIndex(&ui->draft,ui->selected)<0)){
            SendMessageW(lb,LB_SETCURSEL,UiIndex(&ui->draft,ui->selected),0);return TRUE;
        }
        ui->selected=selected;UiList(TRUE);return TRUE;
    }
    if(id==IDC_BTN_ADD||id==IDC_BTN_UPDATE){UiEditor(id==IDC_BTN_ADD);return TRUE;}
    if(id==UI_UP || id==UI_DOWN){
        int i=UiIndex(&ui->draft,ui->selected),j=i+(id==UI_UP?-1:1);
        if(i>=0 && j>=0 && j<ui->draft.count){
            Zikr swap=ui->draft.items[i];ui->draft.items[i]=ui->draft.items[j];ui->draft.items[j]=swap;
            ui->dirty=TRUE;UiList(FALSE);
        }
        return TRUE;
    }
    if(id==UI_ORDER && code==CBN_SELCHANGE){
        ui->draft.randomMode=SendMessageW(UiChild(id),CB_GETCURSEL,0,0)==1;
        ui->dirty=TRUE;return TRUE;
    }
    if(id==UI_COLOR){
        static COLORREF palette[16];
        CHOOSECOLORW cc={sizeof cc};cc.hwndOwner=ui->window;
        cc.rgbResult=ImageInk(&ui->draft,ui->art);cc.lpCustColors=palette;cc.Flags=CC_FULLOPEN|CC_RGBINIT;
        if(ChooseColorW(&cc)){
            ui->draft.inkValue=1+(int)cc.rgbResult;ui->dirty=TRUE;
            InvalidateRect(UiChild(id),NULL,TRUE);UiPreview();
        }
        return TRUE;
    }
    if(id==IDC_BTN_DELETE) {
        int i=UiIndex(&ui->draft,ui->selected);if(i<0)return TRUE;
        memmove(&ui->draft.items[i],&ui->draft.items[i+1],(ui->draft.count-i-1)*sizeof(Zikr));
        --ui->draft.count;ui->selected=ui->draft.count?ui->draft.items[min(i,ui->draft.count-1)].id:0;
        ui->dirty=TRUE;UiList(TRUE);return TRUE;
    }
    if(id==IDC_CHK_ALWAYS&&code==BN_CLICKED) {
        EnableWindow(UiChild(IDC_EDIT_COUNT),!IsDlgButtonChecked(ui->window,id));ui->editorDirty=TRUE;return TRUE;
    }
    if(id==UI_IMAGE_ADD || id==UI_IMAGE_REMOVE){
        UserImage *image=&ui->draft.images[ui->slot];
        if(id==UI_IMAGE_ADD){
            static WCHAR folder[MAX_PATH];
            WCHAR chosen[MAX_PATH]={0};
            if(!*folder)SHGetFolderPathW(NULL,CSIDL_MYPICTURES,NULL,SHGFP_TYPE_CURRENT,folder);
            OPENFILENAMEW of={sizeof of};of.hwndOwner=ui->window;of.lpstrFile=chosen;of.nMaxFile=MAX_PATH;
            of.lpstrFilter=L"PNG / JPEG (2 MB)\0*.png;*.jpg;*.jpeg\0\0";
            of.lpstrInitialDir=folder;of.Flags=OFN_EXPLORER|OFN_FILEMUSTEXIST|OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR|OFN_DONTADDTORECENT;
            if(!GetOpenFileNameW(&of)){
                if(CommDlgExtendedError())UiError(L"تعذّر فتح الصورة.",L"Cannot open the image.");
                return TRUE;
            }
            if(!StageImage(chosen,ui->slot)){UiError(L"تعذر قراءة الصورة. الحد ٢٬٠٠٠٬٠٠٠ بايت، و٤٠٩٦ لكل بُعد، و٤ ملايين بكسل.",L"Image unavailable. Limits are 2,000,000 bytes, 4096 pixels per side and 4 million pixels.");return TRUE;}
            wcscpy(folder,chosen);folder[of.nFileOffset]=0;
        }else{
            memset(image,0,sizeof *image);
            if(ImageSlot(ui->draft.artwork)==ui->slot)ui->draft.artwork[0]=0;
        }
        DropPreviewArt();ui->dirty=TRUE;UiStrings();UiPreview();return TRUE;
    }
    if(id==UI_TEXT_ONLY && code==BN_CLICKED){
        if(IsDlgButtonChecked(ui->window,id)==BST_CHECKED){wcscpy(ui->lastArt,ui->draft.artwork);ui->draft.artwork[0]=0;}
        else if(*ui->lastArt)wcscpy(ui->draft.artwork,ui->lastArt);
        else {CheckDlgButton(ui->window,id,BST_CHECKED);SetFocus(UiChild(IDC_CMB_STYLE));SendMessageW(UiChild(IDC_CMB_STYLE),CB_SHOWDROPDOWN,TRUE,0);return TRUE;}
        ui->dirty=TRUE;UiStrings();UiPreview();return TRUE;
    }
    if(id==UI_OVERLAY && code==BN_CLICKED){ui->draft.overlay=IsDlgButtonChecked(ui->window,id)==BST_CHECKED;ui->dirty=TRUE;UiPreview();return TRUE;}
    if(id==IDC_CHK_STARTUP||id==IDC_CHK_AUTOFIT){
        if(code!=BN_CLICKED)return FALSE;
        int *field=id==IDC_CHK_AUTOFIT?&ui->draft.autoFit:&ui->draft.startup;
        *field=IsDlgButtonChecked(ui->window,id)==BST_CHECKED;ui->dirty=TRUE;return TRUE;
    }
    if(code==CBN_SELCHANGE) {
        int choice=(int)SendMessageW(UiChild(id),CB_GETCURSEL,0,0);
        if(choice<0)return FALSE;
        switch(id){
        case UI_CARD_MODE:ui->draft.cardMode=choice;break;
        case IDC_CMB_STYLE:
            if(choice<0 || choice>=ART_COUNT)return TRUE;
            wcscpy(ui->draft.artwork,builtInArt[choice].id);UiStrings();break;
        case UI_IMAGE_SLOT:
            if(choice<0 || choice>=3)return TRUE;
            ui->slot=choice;
            EnableWindow(UiChild(UI_IMAGE_REMOVE),ui->draft.images[choice].size!=0);
            if(!ui->draft.images[choice].size)return TRUE;
            swprintf(ui->draft.artwork,65,L"slot-%d",choice+1);UiStrings();break;
        case IDC_CMB_ANIM:ui->draft.anim=choice;break;
        case IDC_CMB_POSITION:ui->draft.position=choice;break;
        case IDC_CMB_FONT:ui->draft.fontIndex=(int)SendMessageW(UiChild(id),CB_GETITEMDATA,choice,0);break;
        default:return FALSE;
        }
        ui->dirty=TRUE;if(ui->page==APPEARANCE)UiPreview();return TRUE;
    }
    if(code==EN_CHANGE){
        if (id==IDC_EDIT_FONTSIZE || id==IDC_EDIT_XMARGIN || id==IDC_EDIT_YOFFSET) {
            BOOL ok=FALSE; UINT value=GetDlgItemInt(ui->window,id,&ok,FALSE);
            int slider=id==IDC_EDIT_FONTSIZE?IDC_SLIDER_FONTSIZE:id==IDC_EDIT_XMARGIN?IDC_SLIDER_XMARGIN:IDC_SLIDER_YOFFSET;
            if (ok) SendDlgItemMessageW(ui->window,slider,TBM_SETPOS,TRUE,value);
        }
        if(id==UI_CARD_WIDTH || id==UI_CARD_HEIGHT){BOOL ok=FALSE;UINT v=GetDlgItemInt(ui->window,id,&ok,FALSE);if(ok&&v<2049&&v>=(id==UI_CARD_WIDTH?96:48)){if(id==UI_CARD_WIDTH)ui->draft.cardWidth=v;else ui->draft.cardHeight=v;UiPreview();}}
        if(id==IDC_EDIT_TEXT||id==IDC_EDIT_COUNT)ui->editorDirty=TRUE;
        else {ui->dirty=TRUE;if(id==IDC_EDIT_FONTSIZE&&ui->page==APPEARANCE)UiPreview();}
        return TRUE;
    }
    return FALSE;
}
static INT_PTR CALLBACK SettingsWindow(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp) {
    if(!ui)return FALSE;
    switch(msg){
    case WM_INITDIALOG:{
        ui->window=g_hDlg=hwnd;ui->dpi=96;

        UiPalette();
        UiCreateControls();UiBegin(hwnd);
        COLORREF color=uiIndigo,white=RGB(255,255,255);DwmSetWindowAttribute(hwnd,35,&color,sizeof(color));DwmSetWindowAttribute(hwnd,36,&white,sizeof(white));
        SetFocus(UiChild(UI_PAGE_APPEARANCE));return FALSE;
    }
    case WM_SIZE:if(ui->normal && g_hDlg)UiLayout();return TRUE;
    case WM_GETMINMAXINFO:{
        MINMAXINFO *m=(MINMAXINFO*)lp;UINT dpi=ui->dpi?ui->dpi:96;
        m->ptMinTrackSize.x=MulDiv(660,dpi,96);m->ptMinTrackSize.y=MulDiv(465,dpi,96);
        HMONITOR mon=MonitorFromWindow(hwnd,MONITOR_DEFAULTTOPRIMARY);MONITORINFO mi={sizeof(mi)};
        if(GetMonitorInfoW(mon,&mi)){m->ptMinTrackSize.x=min(m->ptMinTrackSize.x,mi.rcWork.right-mi.rcWork.left);m->ptMinTrackSize.y=min(m->ptMinTrackSize.y,mi.rcWork.bottom-mi.rcWork.top);}
        return TRUE;
    }
    case WM_DPICHANGED:{
        RECT *r=(RECT*)lp;ui->dpi=HIWORD(wp);UiFonts();
        SetWindowPos(hwnd,NULL,r->left,r->top,r->right-r->left,r->bottom-r->top,SWP_NOZORDER|SWP_NOACTIVATE);
        UiGo(ui->page);return TRUE;
    }
    case WM_ERASEBKGND:{
        if(!ui->paper)return FALSE;
        RECT r;GetClientRect(hwnd,&r);FillRect((HDC)wp,&r,ui->paper);
        if(ui->draft.language)r.right=UiScale(ui->side);else r.left=r.right-UiScale(ui->side);
        FillRect((HDC)wp,&r,ui->indigo);return TRUE;
    }
    case WM_DISPLAYCHANGE:{
        if(!IsIconic(hwnd) && !IsZoomed(hwnd)){
            RECT r;GetWindowRect(hwnd,&r);
            MONITORINFO mi={sizeof(mi)};
            if(GetMonitorInfoW(MonitorFromRect(&r,MONITOR_DEFAULTTONEAREST),&mi)){
                int w=min(r.right-r.left,mi.rcWork.right-mi.rcWork.left),h=min(r.bottom-r.top,mi.rcWork.bottom-mi.rcWork.top);
                SetWindowPos(hwnd,NULL,ClampTo(r.left,mi.rcWork.left,mi.rcWork.right-w),ClampTo(r.top,mi.rcWork.top,mi.rcWork.bottom-h),
                    w,h,SWP_NOZORDER|SWP_NOACTIVATE);
            }
        }
        return FALSE;
    }
    case WM_SYSCOLORCHANGE:case WM_SETTINGCHANGE:
        UiPalette();RedrawWindow(hwnd,NULL,NULL,RDW_INVALIDATE|RDW_ERASE|RDW_ALLCHILDREN);return FALSE;
    case WM_CTLCOLORDLG:return (INT_PTR)ui->paper;
    case WM_CTLCOLORSTATIC:case WM_CTLCOLORBTN:{
        BOOL side=UiSidebar(GetDlgCtrlID((HWND)lp));HDC dc=(HDC)wp;
        SetTextColor(dc,side?uiSideText:uiInk);SetBkColor(dc,side?uiIndigo:uiPaper);
        return (INT_PTR)(side?ui->indigo:ui->paper);
    }
    case WM_DRAWITEM:UiDraw((const DRAWITEMSTRUCT*)lp);return TRUE;
    case WM_MOUSEWHEEL:{
        if(GET_KEYSTATE_WPARAM(wp)&(MK_CONTROL|MK_SHIFT))return FALSE;
        SCROLLINFO si={sizeof(si),SIF_RANGE|SIF_PAGE};
        if(!GetScrollInfo(hwnd,SB_VERT,&si) || si.nMax<(int)si.nPage)return FALSE;
        ui->scrollY-=MulDiv(GET_WHEEL_DELTA_WPARAM(wp),54,WHEEL_DELTA);
        UiLayout();return TRUE;
    }
    case WM_VSCROLL:case WM_HSCROLL:if(!lp){
        int axis=msg==WM_VSCROLL?SB_VERT:SB_HORZ;
        SCROLLINFO info={sizeof(info),SIF_ALL};GetScrollInfo(hwnd,axis,&info);
        int pos=info.nPos;
        switch(LOWORD(wp)){case SB_LINEUP:pos-=18;break;case SB_LINEDOWN:pos+=18;break;
            case SB_PAGEUP:pos-=info.nPage;break;case SB_PAGEDOWN:pos+=info.nPage;break;
            case SB_THUMBTRACK:case SB_THUMBPOSITION:pos=info.nTrackPos;break;}
        if(axis==SB_VERT)ui->scrollY=pos;else ui->scrollX=pos;
        UiLayout();return TRUE;
    }else{
        int slider=GetDlgCtrlID((HWND)lp);
        int edit=slider==IDC_SLIDER_FONTSIZE?IDC_EDIT_FONTSIZE:slider==IDC_SLIDER_XMARGIN?IDC_EDIT_XMARGIN:slider==IDC_SLIDER_YOFFSET?IDC_EDIT_YOFFSET:0;
        if (edit) SetDlgItemInt(hwnd,edit,(UINT)SendMessageW((HWND)lp,TBM_GETPOS,0,0),FALSE);
        return TRUE;
    }
    case WM_COMMAND:return UiCommand(LOWORD(wp),HIWORD(wp));
    case WM_DROPFILES:if(pendingFont.thread){DragFinish((HDROP)wp);return TRUE;}UiDrop((HDROP)wp);return TRUE;
    case WM_CLOSE:CancelImport();if(UiResolve())UiEnd();return TRUE;
    case WM_NCDESTROY:DropPreviewArt();DropLayout(&previewLayout);DropStaged();UiFontDelete();DeleteObject(ui->paper);DeleteObject(ui->indigo);if(ui)VirtualFree(ui,0,MEM_RELEASE);ui=NULL;g_hDlg=NULL;break;
    }
    return FALSE;
}
static void OpenSettings(void) {
    if(g_hDlg){
        if(!ui->dirty && !ui->editorDirty && ui->draft.language!=g_cfg.language){
            CopyActiveConfig(&ui->draft,&g_cfg);UiPopulate();UiGo(ui->page);
        }
        ShowWindow(g_hDlg,IsIconic(g_hDlg)?SW_RESTORE:SW_SHOW);SetForegroundWindow(g_hDlg);return;
    }
    ui=VirtualAlloc(NULL,sizeof *ui,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE);
    if(!ui)return;
    struct {DLGTEMPLATE dlg;WORD menu,windowClass,title;} templ={0};
    templ.dlg.style=WS_POPUP|WS_CAPTION|WS_SYSMENU|WS_HSCROLL|WS_VSCROLL|WS_THICKFRAME|WS_MINIMIZEBOX|WS_MAXIMIZEBOX|WS_CLIPCHILDREN;
    templ.dlg.dwExtendedStyle=WS_EX_APPWINDOW|WS_EX_CONTROLPARENT;
    templ.dlg.cx=460;templ.dlg.cy=315;
    HWND window=CreateDialogIndirectParamW(g_hInst,&templ.dlg,NULL,SettingsWindow,0);
    if(!window){if(ui)VirtualFree(ui,0,MEM_RELEASE);ui=NULL;return;}
    ShowWindow(window,SW_SHOW);SetForegroundWindow(window);
}
