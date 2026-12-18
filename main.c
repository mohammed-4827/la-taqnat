#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#define _WIN32_WINNT 0x0A00
#define WIN32_LEAN_AND_MEAN

#include <windows.h>
#include <shellapi.h>
#include <commctrl.h>
#include <shellscalingapi.h>
#include <commdlg.h>
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <bcrypt.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include <wctype.h>
#include "resource.h"
#include "artwork.h"
#include <wtsapi32.h>

/* ═══════════════════════════════ Constants ═══════════════════════════════ */

#define APP_NAME L"لا تقنط"
#define TR(en,ar,english) ((en) ? (english) : (ar))
#define APP_CLASS       L"LaTaqnatMain"
#define POPUP_CLASS     L"LaTaqnatPopup"
#define MUTEX_NAME      L"Local\\LaTaqnat_SingleInstance_v3"
#define REG_RUN_KEY     L"Software\\Microsoft\\Windows\\CurrentVersion\\Run"
#define REG_RUN_VALUE   L"AzkarNotifier"

#define MAX_AZKAR       64
#define MAX_TEXT        512
#define WM_TRAYICON     (WM_APP + 1)

#define TIMER_MAIN      1   /* fires once per interval                    */
#define TIMER_ANIM      2   /* ~20ms, only during show/hide animation     */
#define TIMER_HIDE      3   /* fires once after display duration           */

#define ANIM_NONE       0
#define ANIM_FADE       1
#define ANIM_SLIDE_DOWN 2
#define ANIM_SLIDE_SIDE 3
#define ANIM_POP_SCALE  4
#define ANIM_COUNT      5
#define ANIM_STEPS      13
#define ANIM_MS         20  /* 13 steps × 20ms ≈ 260ms total              */

#define POS_TOP_RIGHT   0
#define POS_TOP_LEFT    1
#define POS_TOP_CENTER  2

#define STYLE_COUNT     8
#define FONT_COUNT 14
#define FONT_PERSONAL 11
#define PERSONAL_SLOTS 3
typedef struct { WCHAR digest[65], family[LF_FACESIZE]; } PersonalFont;
#define FONT_DEFAULT 7
#define FONT_SYSTEM 6

/* ══════════════════════════════ Data types ═══════════════════════════════ */

typedef struct {
    WCHAR text[MAX_TEXT];
    int id;
    int   limit;       /* 0 = unlimited, else max times per day           */
    int   shown;       /* times shown today                               */
} Zikr;

typedef struct {
    Zikr  items[MAX_AZKAR];
    int language;
    int   count;
    int   style;       /* 0..7                                            */
    int   anim;        /* 0..4                                            */
    int   intervalSec; /* seconds between notifications                   */
    int   durationSec; /* display duration in seconds                     */
    int   startup;     /* auto-start with Windows                         */
    int   lastDate;    /* YYYYMMDD for daily reset                        */
    int   position;    /* 0=Top-Right, 1=Top-Left, 2=Top-Center           */
    int   yOffset;     /* 0-777 px down from work area top                */
    int   xMargin;     /* 0-400 px from screen edge                       */
    WCHAR artwork[65];
    UserImage images[3];
    PersonalFont personal[PERSONAL_SLOTS];
    int cardMode, cardWidth, cardHeight, overlay, randomMode, inkValue;
    int   autoFit;     /* 1=auto-size to text, 0=fixed                    */
    int   fontIndex;   /* 0-5 (Arabic fonts) or 6 (Segoe UI fallback)    */
    int   fontSize;    /* font size in points (8-177)                     */
} Config;

typedef struct {
    COLORREF bg, bg2, fg, border, accent;
    int radius; int borderW; BYTE alpha;
    const WCHAR *nameAr;
} StyleDef;

/* ═══════════════════════════ Global variables ════════════════════════════ */

static Config    g_cfg;
static HINSTANCE g_hInst;
static HWND      g_hMain, g_hPopup, g_hDlg;
static NOTIFYICONDATAW g_nid;
static WCHAR     g_iniPath[MAX_PATH];
static WCHAR     g_exeDir[MAX_PATH];
static WCHAR     g_exePath[MAX_PATH];
static int       g_paused    = 0;
static int       g_nextIndex = 0;

static HFONT     g_cachedFont = NULL;

/* popup state */
static WCHAR     g_popupText[MAX_TEXT];
static int       g_animStep  = 0;
static int       g_animDir   = 0;     /* +1=showing, -1=hiding, 0=idle   */
static int       g_popupX, g_popupY, g_popupW, g_popupH;


/* font file info */
static const WCHAR *g_fontFiles[FONT_COUNT] = {
    L"ArefRuqaa-Regular.ttf",
    L"Amiri-Regular.ttf",
    L"ReemKufi[wght].ttf",
    NULL, NULL, NULL, NULL,
    L"NotoNaskhArabic[wght].ttf", L"IBMPlexSansArabic-Regular.ttf", L"Lalezar-Regular.ttf", L"MarkaziText[wght].ttf"
};
static const WCHAR *g_fontFaces[FONT_COUNT] = {
    L"Aref Ruqaa", L"Amiri", L"Reem Kufi",
    L"Cairo", L"Tajawal", L"Changa",
    L"Segoe UI", L"Noto Naskh Arabic", L"IBM Plex Sans Arabic", L"Lalezar", L"Markazi Text"
};


/* ── 8 visual themes ─────────────────────────────────────────────────── */
/*     bg             bg2            fg              border          accent          rad bW  α  name */
static const StyleDef g_styles[STYLE_COUNT] = {
    /* 0 Classic */
    { RGB(0,128,0),     RGB(0,128,0),     RGB(255,255,255), RGB(0,90,0),      RGB(0,128,0),      0,  0, 255, L"1 - الكلاسيكي" },
    /* 1 Night */
    { RGB(12,12,12),    RGB(12,12,12),    RGB(120,255,150), RGB(0,200,90),    RGB(0,120,60),     6,  2, 240, L"2 - الليلي" },
    /* 2 Gradient */
    { RGB(0,70,35),     RGB(5,5,5),       RGB(255,215,90),  RGB(180,140,40),  RGB(255,215,90),  10,  1, 255, L"3 - التدرّج" },
    /* 3 Glass */
    { RGB(28,32,30),    RGB(28,32,30),    RGB(235,235,235), RGB(60,70,65),    RGB(0,200,110),   14,  1, 215, L"4 - الزجاجي" },
    /* 4 Mushaf */
    { RGB(250,244,225), RGB(250,244,225), RGB(0,80,40),     RGB(200,160,60),  RGB(150,110,30),   4,  3, 255, L"5 - المصحف" },
    /* 5 Neon Cyberpunk */
    { RGB(10,10,15),    RGB(15,15,25),    RGB(0,255,230),   RGB(0,180,255),   RGB(0,220,255),    8,  2, 235, L"6 - النيون السايبربانك" },
    /* 6 Titanium Minimal */
    { RGB(50,50,55),    RGB(50,50,55),    RGB(210,210,215), RGB(80,80,85),    RGB(100,100,110),  12,  1, 245, L"7 - التيتانيوم" },
    /* 7 Crimson Velvet */
    { RGB(60,15,20),    RGB(45,10,15),    RGB(255,225,150), RGB(180,130,50),  RGB(200,150,60),   6,  2, 250, L"8 - القرمزي الملكي" },
};

/* ═══════════════════════════════ Utilities ═══════════════════════════════ */

static int TodayInt(void) {
    SYSTEMTIME st; GetLocalTime(&st);
    return st.wYear * 10000 + st.wMonth * 100 + st.wDay;
}

static void Trim(WCHAR *s) {
    WCHAR *p = s;
    while (*p == L' ' || *p == L'\t') p++;
    if (p != s) memmove(s, p, (wcslen(p) + 1) * sizeof(WCHAR));
    size_t n = wcslen(s);
    while (n && (s[n-1] == L' ' || s[n-1] == L'\t' || s[n-1] == L'\r' || s[n-1] == L'\n'))
        s[--n] = 0;
}

static void DefaultConfig(void) {
    static const WCHAR *defs[] = {
        L"سُبْحَانَ اللهِ وَبِحَمْدِهِ",
        L"أَسْتَغْفِرُ اللهَ وَأَتُوبُ إِلَيْهِ",
        L"لَا إِلَهَ إِلَّا اللهُ",
        L"اللهُ أَكْبَرُ",
        L"الْحَمْدُ لِلهِ",
        L"لَا حَوْلَ وَلَا قُوَّةَ إِلَّا بِاللهِ",
        L"اللَّهُمَّ صَلِّ وَسَلِّمْ عَلَى نَبِيِّنَا مُحَمَّدٍ",
        L"سُبْحَانَ اللهِ وَالْحَمْدُ لِلهِ وَلَا إِلَهَ إِلَّا اللهُ وَاللهُ أَكْبَرُ",
    };
    /* The first load starts from zero-initialized static storage. */
    static BOOL initialized;
    if(initialized)memset(&g_cfg,0,sizeof g_cfg);
    initialized=TRUE;
    g_cfg.count = (int)(sizeof(defs) / sizeof(defs[0]));
    for (int i = 0; i < g_cfg.count; i++) {
        wcsncpy(g_cfg.items[i].text, defs[i], MAX_TEXT - 1);
        g_cfg.items[i].limit = 0;
        g_cfg.items[i].id = i + 1;
    }
    g_cfg.style       = 0;
    g_cfg.anim        = ANIM_FADE;
    g_cfg.intervalSec = 300;
    g_cfg.durationSec = 8;
    g_cfg.startup     = 0;
    g_cfg.lastDate    = TodayInt();
    g_cfg.position    = POS_TOP_RIGHT;
    g_cfg.yOffset     = 16;
    g_cfg.xMargin     = 16;
    g_cfg.cardMode=1; g_cfg.cardWidth=480; g_cfg.cardHeight=160; g_cfg.overlay=1;
    g_cfg.autoFit     = 1;
    g_cfg.fontIndex   = FONT_DEFAULT;
    g_cfg.fontSize    = 24;
}

#include "storage.inc"
#include "fonts.inc"
#include <math.h>
#include "art-render.inc"

static FILE *diagnostics;
static ULONGLONG displayDeadline;
static BOOL visibleLogged;
static void TraceEvent(const char *event,const char *mode){
    if(diagnostics){fprintf(diagnostics,"%s,%llu,%llu,%s\n",event,(unsigned long long)GetTickCount64(),
        (unsigned long long)displayDeadline,mode);fflush(diagnostics);}
}
static BOOL popupPixelsDirty = TRUE;
static BOOL savedPreview;
static void PaintPopup(HDC hdc) {
    const StyleDef *s = &g_styles[g_cfg.style];
    RECT rc = {0, 0, g_popupW, g_popupH};
    if (!PreparePaintBuffer(hdc,g_popupW,g_popupH)){
        FillRect(hdc,&rc,ReadablePaper(&g_cfg));HGDIOBJ prior=SelectObject(hdc,PopupFallbackFont());
        SetTextColor(hdc,CardInk(&g_cfg));SetBkMode(hdc,TRANSPARENT);
        RECT safe=rc;InflateRect(&safe,-Scale(12),-Scale(8));
        DrawTextW(hdc,g_popupText,-1,&safe,DT_RTLREADING|DT_WORDBREAK|DT_CENTER|DT_NOPREFIX);
        SelectObject(hdc,prior);return;
    }
    HDC mem=paintDC;
    if (!popupPixelsDirty) {
        BitBlt(hdc,0,0,g_popupW,g_popupH,mem,0,0,SRCCOPY); return;
    }
    popupPixelsDirty=FALSE;
    if(g_cfg.artwork[0] || !g_cfg.overlay){
        DrawImageCard(mem,rc,&g_cfg,&popupLayout,shownArt,g_cachedFont,g_popupText,popupDpi,1);
        BitBlt(hdc,0,0,g_popupW,g_popupH,mem,0,0,SRCCOPY);return;
    }

    /* ── background ───────────────────────────────────────── */
    if (s->bg != s->bg2) {
        /* vertical gradient via GradientFill */
        TRIVERTEX vert[2];
        vert[0].x = 0; vert[0].y = 0;
        vert[0].Red   = (COLOR16)(GetRValue(s->bg) << 8);
        vert[0].Green = (COLOR16)(GetGValue(s->bg) << 8);
        vert[0].Blue  = (COLOR16)(GetBValue(s->bg) << 8);
        vert[0].Alpha = 0;
        vert[1].x = g_popupW; vert[1].y = g_popupH;
        vert[1].Red   = (COLOR16)(GetRValue(s->bg2) << 8);
        vert[1].Green = (COLOR16)(GetGValue(s->bg2) << 8);
        vert[1].Blue  = (COLOR16)(GetBValue(s->bg2) << 8);
        vert[1].Alpha = 0;
        GRADIENT_RECT gr = {0, 1};
        GradientFill(mem, vert, 2, &gr, 1, GRADIENT_FILL_RECT_V);
    } else {
        HBRUSH hb = CreateSolidBrush(s->bg);
        FillRect(mem, &rc, hb);
        DeleteObject(hb);
    }

    /* ── border / frame ───────────────────────────────────── */
    if (s->borderW > 0) {
        HPEN pen = CreatePen(PS_SOLID, s->borderW, s->border);
        HPEN oldPen = (HPEN)SelectObject(mem, pen);
        HBRUSH oldBr = (HBRUSH)SelectObject(mem, GetStockObject(NULL_BRUSH));
        int o = s->borderW / 2;
        if (s->radius)
            RoundRect(mem, o, o, g_popupW - o, g_popupH - o, s->radius*2, s->radius*2);
        else
            Rectangle(mem, o, o, g_popupW - o, g_popupH - o);

        /* Night: inner glow ring */
        if (g_cfg.style == 1) {
            HPEN p2 = CreatePen(PS_SOLID, 1, s->accent);
            SelectObject(mem, p2); DeleteObject(pen); pen = p2;
            RoundRect(mem, 4, 4, g_popupW-4, g_popupH-4, s->radius*2, s->radius*2);
        }
        /* Mushaf: inner gold line */
        if (g_cfg.style == 4) {
            HPEN p2 = CreatePen(PS_SOLID, 1, s->accent);
            SelectObject(mem, p2); DeleteObject(pen); pen = p2;
            Rectangle(mem, 7, 7, g_popupW-7, g_popupH-7);
        }
        /* Neon: double outer glow */
        if (g_cfg.style == 5) {
            HPEN p2 = CreatePen(PS_SOLID, 1, RGB(0,100,180));
            SelectObject(mem, p2); DeleteObject(pen); pen = p2;
            RoundRect(mem, 4, 4, g_popupW-4, g_popupH-4, s->radius*2, s->radius*2);
        }

        SelectObject(mem, oldPen); SelectObject(mem, oldBr);
        DeleteObject(pen);
    }

    /* ── Glass: green accent bar on right ─────────────────── */
    if (g_cfg.style == 3) {
        RECT bar = {g_popupW - 8, 10, g_popupW - 3, g_popupH - 10};
        HBRUSH hb = CreateSolidBrush(s->accent);
        FillRect(mem, &bar, hb); DeleteObject(hb);
    }
    /* ── Mushaf: gold corner dots ─────────────────────────── */
    if (g_cfg.style == 4) {
        HBRUSH hb = CreateSolidBrush(s->accent);
        RECT c1={10,10,16,16}, c2={g_popupW-16,10,g_popupW-10,16};
        RECT c3={10,g_popupH-16,16,g_popupH-10}, c4={g_popupW-16,g_popupH-16,g_popupW-10,g_popupH-10};
        FillRect(mem,&c1,hb); FillRect(mem,&c2,hb);
        FillRect(mem,&c3,hb); FillRect(mem,&c4,hb);
        DeleteObject(hb);
    }

    /* ── text ─────────────────────────────────────────────── */
    RECT tr=rc;
    if (popupLayout.band) { tr.top=popupLayout.band; FillRect(mem,&tr,GetSysColorBrush(COLOR_WINDOW)); }
    int bandTop=tr.top;
    InflateRect(&tr, -Scale(25), -Scale(12));
    if (g_cfg.style == 3) tr.right -= Scale(10);

    COLORREF ink=CardInk(&g_cfg);
    if (popupLayout.text){
        int px=Scale(g_cfg.style==3?35:25); RECT area={px,bandTop+Scale(12),g_popupW-px,g_popupH-Scale(12)};
        if(PaintTextLayout(popupLayout.text,mem,area,1,popupLayout.extent.height,ink)){
            BitBlt(hdc,0,0,g_popupW,g_popupH,mem,0,0,SRCCOPY);
            return;
        }
    }
    HFONT oldF = (HFONT)SelectObject(mem,PopupFallbackFont());
    SetBkMode(mem, TRANSPARENT);
    SetTextColor(mem,CardInk(&g_cfg));
    /* vertical-center text */
    RECT calc = tr;
    DrawTextW(mem, g_popupText, -1, &calc,
              DT_CALCRECT | DT_WORDBREAK | DT_RTLREADING | DT_NOPREFIX);
    int th = calc.bottom - calc.top;
    tr.top = bandTop+max(0,(g_popupH-bandTop-th)/2);
    tr.bottom = tr.top + th;
    DrawTextW(mem, g_popupText, -1, &tr,
              DT_CENTER | DT_WORDBREAK | DT_RTLREADING | DT_NOPREFIX);

    SelectObject(mem, oldF);

    BitBlt(hdc, 0, 0, g_popupW, g_popupH, mem, 0, 0, SRCCOPY);

}

/* ═══════════════════════════ Animation System ════════════════════════════ */

static void ApplyWindowShape(int w, int h) {
    const StyleDef *s = &g_styles[g_cfg.style];
    if (s->radius > 0 && !g_cfg.artwork[0]) {
        HRGN rgn = CreateRoundRectRgn(0, 0, w + 1, h + 1, s->radius * 2, s->radius * 2);
        if (rgn && !SetWindowRgn(g_hPopup, rgn, TRUE)) DeleteObject(rgn);
    } else {
        SetWindowRgn(g_hPopup, NULL, TRUE);
    }
}

static BYTE CardAlpha(void){return g_cfg.artwork[0] || !g_cfg.overlay?255:g_styles[g_cfg.style].alpha;}

static void ApplyAnimFrame(void) {
    float t = (float)g_animStep / (float)ANIM_STEPS; /* 0.0 → 1.0 */

    switch (g_cfg.anim) {
    case ANIM_FADE: {
        BYTE a = (BYTE)(CardAlpha() * t);
        SetLayeredWindowAttributes(g_hPopup, 0, a, LWA_ALPHA);
        break;
    }
    case ANIM_SLIDE_DOWN: {
        int startY = g_popupY - 50;
        int curY = startY + (int)((g_popupY - startY) * t);
        SetWindowPos(g_hPopup, HWND_TOPMOST, g_popupX, curY, 0, 0,
                     SWP_NOSIZE | SWP_NOACTIVATE);
        break;
    }
    case ANIM_SLIDE_SIDE: {
        int offX;
        if (g_cfg.position == POS_TOP_LEFT)
            offX = g_popupX - g_popupW - 20; /* from left */
        else if (g_cfg.position == POS_TOP_CENTER)
            offX = g_popupX;                  /* no side slide for center, fall through to fade behavior */
        else
            offX = g_popupX + g_popupW + 20;  /* from right */
        int curX = offX + (int)((g_popupX - offX) * t);
        SetWindowPos(g_hPopup, HWND_TOPMOST, curX, g_popupY, 0, 0,
                     SWP_NOSIZE | SWP_NOACTIVATE);
        break;
    }
    case ANIM_POP_SCALE: {
        float scale = 0.8f + 0.2f * t;
        int curW = (int)(g_popupW * scale);
        int curH = (int)(g_popupH * scale);
        int curX = g_popupX + (g_popupW - curW) / 2;
        int curY = g_popupY + (g_popupH - curH) / 2;
        SetWindowPos(g_hPopup, HWND_TOPMOST, curX, curY, curW, curH, SWP_NOACTIVATE);
        ApplyWindowShape(curW, curH);
        SetLayeredWindowAttributes(g_hPopup, 0, (BYTE)(CardAlpha() * t), LWA_ALPHA);
        InvalidateRect(g_hPopup, NULL, TRUE);
        break;
    }
    default: /* ANIM_NONE */
        SetLayeredWindowAttributes(g_hPopup, 0, CardAlpha(), LWA_ALPHA);
        break;
    }
}

static void HidePopupNow(void) {
    KillTimer(g_hPopup, TIMER_ANIM);
    KillTimer(g_hPopup, TIMER_HIDE);
    if(IsWindowVisible(g_hPopup))TraceEvent(savedPreview?"preview-hidden":"hidden","");
    savedPreview=FALSE;
    ShowWindow(g_hPopup, SW_HIDE);
    if(shownArt && shownArt!=readyArt)DeleteObject(shownArt);shownArt=NULL;
    DropLayout(&popupLayout);
    ClearPaintBuffer();
    if (g_cachedFont) { DeleteObject(g_cachedFont); g_cachedFont=NULL; }
    ReleaseFace(&popupFace);
    g_animDir = 0;
}

static void StartHide(void) {
    KillTimer(g_hPopup, TIMER_HIDE);
    if (g_cfg.anim == ANIM_NONE) { HidePopupNow(); return; }
    g_animDir = -1;
    g_animStep = ANIM_STEPS;
    if(!SetTimer(g_hPopup,TIMER_ANIM,ANIM_MS,NULL))HidePopupNow();
}

static void RenderNotification(const WCHAR *text,BOOL preview) {
    if(IsWindowVisible(g_hPopup))HidePopupNow();
    if(shownArt)DeleteObject(shownArt);
    savedPreview=preview;
    if(preview){
        /* Do not consume the pending scheduled bitmap or change the deadline. */
        shownArt=ConfigArt(&g_cfg);
    }else{
        shownArt=readyArt;
        readyArt=NULL;
        if(!shownArt && !artRequested)shownArt=ConfigArt(&g_cfg);
        if(!artLoading)CancelArt();
    }
    visibleLogged=FALSE;
    popupPixelsDirty=TRUE;
    wcsncpy(g_popupText, text, MAX_TEXT - 1);
    g_popupText[MAX_TEXT - 1] = 0;
    KillTimer(g_hPopup, TIMER_ANIM);
    KillTimer(g_hPopup, TIMER_HIDE);

    ComputePopupSize();
    ApplyWindowShape(g_popupW, g_popupH);

    if (g_cfg.anim == ANIM_NONE) {
        SetWindowPos(g_hPopup, HWND_TOPMOST, g_popupX, g_popupY,
                     g_popupW, g_popupH, SWP_NOACTIVATE | SWP_SHOWWINDOW);
        SetLayeredWindowAttributes(g_hPopup, 0, CardAlpha(), LWA_ALPHA);
        InvalidateRect(g_hPopup, NULL, TRUE);
        g_animDir = 0;
        g_animStep = ANIM_STEPS;
        UpdateWindow(g_hPopup);
        if(!SetTimer(g_hPopup,TIMER_HIDE,g_cfg.durationSec*1000,NULL))HidePopupNow();
    } else {
        /* set initial position for animation */
        g_animDir = +1;
        g_animStep = 0;

        if (g_cfg.anim == ANIM_SLIDE_DOWN) {
            SetWindowPos(g_hPopup, HWND_TOPMOST, g_popupX, g_popupY - 50,
                         g_popupW, g_popupH, SWP_NOACTIVATE | SWP_SHOWWINDOW);
        } else if (g_cfg.anim == ANIM_SLIDE_SIDE) {
            int startX;
            if (g_cfg.position == POS_TOP_LEFT) startX = g_popupX - g_popupW - 20;
            else if (g_cfg.position == POS_TOP_CENTER) startX = g_popupX;
            else startX = g_popupX + g_popupW + 20;
            SetWindowPos(g_hPopup, HWND_TOPMOST, startX, g_popupY,
                         g_popupW, g_popupH, SWP_NOACTIVATE | SWP_SHOWWINDOW);
        } else if (g_cfg.anim == ANIM_POP_SCALE) {
            int sw = (int)(g_popupW * 0.8f), sh = (int)(g_popupH * 0.8f);
            int sx = g_popupX + (g_popupW - sw)/2, sy = g_popupY + (g_popupH - sh)/2;
            SetWindowPos(g_hPopup, HWND_TOPMOST, sx, sy, sw, sh,
                         SWP_NOACTIVATE | SWP_SHOWWINDOW);
            ApplyWindowShape(sw, sh);
        } else { /* FADE */
            SetWindowPos(g_hPopup, HWND_TOPMOST, g_popupX, g_popupY,
                         g_popupW, g_popupH, SWP_NOACTIVATE | SWP_SHOWWINDOW);
        }
        SetLayeredWindowAttributes(g_hPopup,0,(g_cfg.anim==ANIM_SLIDE_DOWN || g_cfg.anim==ANIM_SLIDE_SIDE)?CardAlpha():0,LWA_ALPHA);
        InvalidateRect(g_hPopup, NULL, TRUE);
        ApplyAnimFrame();
        if(!SetTimer(g_hPopup,TIMER_ANIM,ANIM_MS,NULL)){
            g_animStep=ANIM_STEPS-1;
            SendMessageW(g_hPopup,WM_TIMER,TIMER_ANIM,0);
        }
    }
}

/* ════════════════════════════ Popup WndProc ══════════════════════════════ */

static void ShowPopup(const WCHAR *text){
    RenderNotification(text,FALSE);
}

static LRESULT CALLBACK PopupProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        PaintPopup(hdc);
        /* Repaints use the current surface. Keep metrics for the reader. */
        if(!popupPixelsDirty && popupLayout.text)DropLayout(&popupLayout);
        EndPaint(hwnd, &ps);
        if(!visibleLogged && IsWindowVisible(hwnd) && (g_cfg.anim==ANIM_NONE || g_animStep==ANIM_STEPS)){
            visibleLogged=TRUE;TraceEvent(savedPreview?"preview":"readable",shownArt?"art":*g_cfg.artwork?"fallback":"text");
        }
        return 0;
    }
    case WM_ERASEBKGND:
        return 1;

    case WM_TIMER:
        if (wp == TIMER_ANIM) {
            if(!g_animDir)return 0;
            g_animStep += g_animDir;
            if (g_animDir > 0 && g_animStep >= ANIM_STEPS) {
                /* animation-in complete */
                g_animStep = ANIM_STEPS;
                KillTimer(hwnd, TIMER_ANIM);
                g_animDir = 0;
                /* restore final size/position in case of scale anim */
                SetWindowPos(g_hPopup, HWND_TOPMOST, g_popupX, g_popupY,
                             g_popupW, g_popupH, SWP_NOACTIVATE);
                ApplyWindowShape(g_popupW, g_popupH);
                SetLayeredWindowAttributes(g_hPopup, 0, CardAlpha(), LWA_ALPHA);
                RedrawWindow(hwnd,NULL,NULL,RDW_INVALIDATE|RDW_UPDATENOW);
                if(!SetTimer(hwnd,TIMER_HIDE,g_cfg.durationSec*1000,NULL))HidePopupNow();
            } else if (g_animDir < 0 && g_animStep <= 0) {
                /* animation-out complete */
                HidePopupNow();
            } else {
                ApplyAnimFrame();
            }
        } else if (wp == TIMER_HIDE) {
            StartHide();
        }
        return 0;

    case WM_LBUTTONUP: case WM_RBUTTONUP:
        HidePopupNow();
        return 0;
    case WM_MOUSEACTIVATE:
        return MA_NOACTIVATE;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

/* ═════════════════════════════ Scheduling ════════════════════════════════ */

static void UpdateTrayTip(void);
/* Keep the large atomic snapshot off the common unlimited-reminder path. */
static __declspec(noinline) BOOL SaveDisplayCount(int chosen,int today) {
    Config *next=NewScratchConfig(g_hMain);
    if(!next)return FALSE;
    CopyActiveConfig(next,&g_cfg);
    if(next->lastDate!=today){
        next->lastDate=today;
        for(int i=0;i<next->count;i++)next->items[i].shown=0;
    }
    if(next->items[chosen].limit)++next->items[chosen].shown;
    BOOL ok=SaveCounters(g_hMain,next);
    VirtualFree(next,0,MEM_RELEASE);
    return ok;
}
/* Keep the shuffle bag keyed by stable ID, including across edits and moves. */
typedef struct {int day,last,n,used[MAX_AZKAR];} Shuffle;
static Shuffle cycle;
static unsigned DrawIndex(unsigned bound){
    unsigned r,threshold=(0u-bound)%bound;
    do { if(BCryptGenRandom(NULL,(PUCHAR)&r,sizeof r,BCRYPT_USE_SYSTEM_PREFERRED_RNG)<0)return GetTickCount()%bound; } while(r<threshold);
    return r%bound;
}
static int PickRandom(const Config *cfg,int day,Shuffle *bag,unsigned (*draw)(unsigned)){
    BOOL newDay=day!=bag->day;
    if(newDay){bag->day=day;bag->n=0;}
    int pool[MAX_AZKAR],n=0,fresh=0;
    for(int i=0;i<cfg->count;i++){
        const Zikr *z=&cfg->items[i];
        if(cfg->lastDate==day && z->limit && z->shown>=z->limit)continue;
        pool[n++]=i;
        int k=0;while(k<bag->n && bag->used[k]!=z->id)k++;
        if(k==bag->n){pool[n-1]=pool[fresh];pool[fresh++]=i;}
    }
    if(!n)return -1;
    if(!fresh){
        bag->n=0;
        for(int i=0;n>1 && i<n;i++)if(cfg->items[pool[i]].id==bag->last){pool[i]=pool[--n];break;}
    }else{
        n=fresh;
        if(newDay && n>1)for(int i=0;i<n;i++)if(cfg->items[pool[i]].id==bag->last){pool[i]=pool[--n];break;}
    }
    return pool[draw(n)];
}
static void ShowNextZikr(void) {
    if (!g_cfg.count){TraceEvent("skip","empty");return;}
    int today=TodayInt();
    BOOL newDay=g_cfg.lastDate!=today;
    int chosen=g_cfg.randomMode?PickRandom(&g_cfg,today,&cycle,DrawIndex):-1;
    if(!g_cfg.randomMode)for (int k=0;k<g_cfg.count;k++) {
        int i=(g_nextIndex+k)%g_cfg.count;
        if (newDay || !g_cfg.items[i].limit || g_cfg.items[i].shown<g_cfg.items[i].limit) { chosen=i; break; }
    }
    if (chosen<0){TraceEvent("skip","quota");return;}
    if ((newDay || g_cfg.items[chosen].limit) && !SaveDisplayCount(chosen,today)) {
        g_paused=TRUE; KillTimer(g_hMain,TIMER_MAIN); UpdateTrayTip(); return;
    }
    cycle.last=g_cfg.items[chosen].id;
    if(g_cfg.randomMode && cycle.n<MAX_AZKAR)cycle.used[cycle.n++]=cycle.last;
    g_nextIndex=(chosen+1)%g_cfg.count;
    ShowPopup(g_cfg.items[chosen].text);
}
#include "scheduler.inc"

/* ═══════════════════════════ Settings Dialog ═════════════════════════════ */

typedef struct { int intervalSec,randomMode,nextID; BOOL artChanged; } PreviousSettings;
static PreviousSettings BeforeApply(const Config *candidate) {
    const Config *old=&g_cfg;
    return (PreviousSettings){old->intervalSec,old->randomMode,
        old->count ? old->items[g_nextIndex % old->count].id : 0,
        wcscmp(old->artwork,candidate->artwork) || !ImagesEqual(old,candidate)};
}
static void SettingsApplied(const PreviousSettings *old,BOOL restored) {
    if(restored || old->artChanged){CancelArt();ArmDeadline();}
    if (restored || old->intervalSec != g_cfg.intervalSec) RestartMainTimer();
    if(restored || old->randomMode!=g_cfg.randomMode)cycle=(Shuffle){0};
    int kept=0;
    for(int k=0;k<cycle.n;k++)for(int j=0;j<g_cfg.count;j++)
        if(cycle.used[k]==g_cfg.items[j].id){cycle.used[kept++]=cycle.used[k];break;}
    cycle.n=kept;
    int nextID=old->nextID;
    g_nextIndex=0;
    if (!restored) for (int i=0;i<g_cfg.count;i++) {
        if (g_cfg.items[i].id==nextID) { g_nextIndex=i; break; }
    }
    UpdateTrayTip();
}
#include "settings.inc"
static INT_PTR CALLBACK ReaderProc(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp) {
    (void)lp;
    if (msg==WM_INITDIALOG) {
        SetWindowTextW(hwnd,TR(g_cfg.language,L"قراءة الذكر",L"Read reminder"));
        SetDlgItemTextW(hwnd,IDC_READ_TEXT,g_popupText);
        SetDlgItemTextW(hwnd,IDOK,TR(g_cfg.language,L"إغلاق",L"Close"));
        return TRUE;
    }
    if (msg==WM_CLOSE || (msg==WM_COMMAND && (LOWORD(wp)==IDOK || LOWORD(wp)==IDCANCEL))) {EndDialog(hwnd,0);return TRUE;}
    return FALSE;
}
static void ShowTrayMenu(HWND hwnd) {
    POINT pt; GetCursorPos(&pt);
    HMENU m = CreatePopupMenu();
    AppendMenuW(m, MF_STRING, IDM_SHOW_NOW, TR(g_cfg.language,L"اعرض ذِكر الآن",L"Show a reminder now"));
    if (g_popupText[0]) AppendMenuW(m,MF_STRING,IDM_READ,TR(g_cfg.language,L"قراءة آخر ذكر كاملًا",L"Read full reminder"));
    AppendMenuW(m, MF_STRING, IDM_SETTINGS, TR(g_cfg.language,L"الإعدادات...",L"Settings..."));
    AppendMenuW(m, MF_STRING | (g_paused ? MF_CHECKED : 0), IDM_PAUSE,
                g_paused ? TR(g_cfg.language,L"استئناف",L"Resume") : TR(g_cfg.language,L"إيقاف مؤقت",L"Pause"));
    AppendMenuW(m,MF_STRING,2020,TR(g_cfg.language,L"إيقاف ١٥ دقيقة",L"Pause for 15 minutes"));
    AppendMenuW(m,MF_STRING,2021,TR(g_cfg.language,L"إيقاف ٣٠ دقيقة",L"Pause for 30 minutes"));
    AppendMenuW(m,MF_STRING,2022,TR(g_cfg.language,L"إيقاف ٦٠ دقيقة",L"Pause for 60 minutes"));
    if(g_paused && pauseUntil)AppendMenuW(m,MF_STRING,2023,TR(g_cfg.language,L"إيقاف حتى الاستئناف",L"Pause indefinitely"));
    AppendMenuW(m, MF_SEPARATOR, 0, NULL);
    AppendMenuW(m, MF_STRING, IDM_EXIT, TR(g_cfg.language,L"خروج",L"Exit"));
    SetForegroundWindow(hwnd);
    TrackPopupMenu(m, TPM_RIGHTBUTTON | TPM_BOTTOMALIGN | TPM_RIGHTALIGN | (g_cfg.language ? 0 : TPM_LAYOUTRTL),
                   pt.x, pt.y, 0, hwnd, NULL);
    PostMessageW(hwnd, WM_NULL, 0, 0);
    DestroyMenu(m);
}

static void UpdateTrayTip(void) {
    swprintf(g_nid.szTip, 128, L"%ls%ls", TR(g_cfg.language,APP_NAME,L"La Taqnat"), g_paused ? TR(g_cfg.language,L" (متوقف)",L" (paused)") : L"");
    Shell_NotifyIconW(NIM_MODIFY, &g_nid);
}

/* ══════════════════════════ Main Window Proc ═════════════════════════════ */

static int trayRetries;
static void RegisterTrayIcon(void) {
    if (Shell_NotifyIconW(NIM_ADD,&g_nid)) {
        g_nid.uVersion=NOTIFYICON_VERSION;
        Shell_NotifyIconW(NIM_SETVERSION,&g_nid);
        trayRetries=0;
    } else if (trayRetries<4) {
        ++trayRetries;
        SetTimer(g_hMain,5,500u*trayRetries,NULL);
    }
}

static LRESULT CALLBACK MainProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    static BOOL ignoreNextUp;
    static UINT s_taskbarCreated = 0;
    if (!s_taskbarCreated) s_taskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");
    if (s_taskbarCreated && msg == s_taskbarCreated) { KillTimer(hwnd,5); trayRetries=0; RegisterTrayIcon(); return 0; }

    switch (msg) {
    case WM_TIMER:
        if(wp==FONT_POLL){CollectImport(FALSE);return 0;}
        if (wp == 6) {if(artRequested && GetTickCount64()>=artExpiry)CancelArt();return 0;}
        if (wp == 5) {KillTimer(hwnd,5);RegisterTrayIcon();return 0;}
        /* Ignore stale legacy periodic timer messages. */
        if (wp == 4) { KillTimer(hwnd,4); ShowNextZikr(); }
        return 0;
    case WM_APP+76: CheckSchedule();return 0;
    case WM_ART_READY: ReceiveArt();return 0;
    case WM_TRAYICON:
        switch (LOWORD(lp)) {
        case NIN_KEYSELECT: OpenSettings(); break;
        case WM_CONTEXTMENU: ShowTrayMenu(hwnd); break;
        case WM_LBUTTONDBLCLK: KillTimer(hwnd,4); ignoreNextUp=TRUE; OpenSettings(); break;
        case WM_LBUTTONUP:
            if (!ignoreNextUp) SetTimer(hwnd,4,GetDoubleClickTime()+1,NULL);
            ignoreNextUp=FALSE; break;
        }
        return 0;
    case WM_COMMAND:
        switch (LOWORD(wp)) {
        case IDM_READ: DialogBoxParamW(g_hInst,MAKEINTRESOURCEW(IDD_READ),hwnd,ReaderProc,0); break;
        case IDM_SETTINGS: OpenSettings(); break;
        case IDM_SHOW_NOW: ShowNextZikr(); break;
        case IDM_PAUSE: ChangePause(!g_paused,0);break;
        case 2020: ChangePause(TRUE,15);break;
        case 2021: ChangePause(TRUE,30);break;
        case 2022: ChangePause(TRUE,60);break;
        case 2023: ChangePause(TRUE,0);break;
        case IDM_EXIT:     PostMessageW(hwnd,WM_CLOSE,0,0); break;
        }
        return 0;
    case WM_WTSSESSION_CHANGE:
        if(wp==WTS_SESSION_LOCK){sessionLocked=TRUE;CancelArt();HidePopupNow();ArmDeadline();}
        if(wp==WTS_SESSION_UNLOCK){sessionLocked=FALSE;AfterWake();}return 0;
    case WM_POWERBROADCAST:
        if (wp == PBT_APMRESUMEAUTOMATIC || wp == PBT_APMRESUMESUSPEND) {
            AfterWake(); /* eligibility checks the local date at display time */
        }
        return TRUE;
    case WM_CLOSE:
        if (g_hDlg) {
            SendMessageW(g_hDlg,WM_CLOSE,0,0);
            if (g_hDlg) return 0;
        }
        WTSUnRegisterSessionNotification(hwnd);DestroyWindow(hwnd); return 0;
    case WM_DESTROY:
        if (ui && ui->window) DestroyWindow(ui->window);
        Shell_NotifyIconW(NIM_DELETE, &g_nid);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

/* ════════════════════════════ Entry Point ════════════════════════════════ */

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE hPrev, LPWSTR cmd, int show) {
    (void)hPrev; (void)show;
    g_hInst = hInst;

    /* paths */
    DWORD pathLen=GetModuleFileNameW(NULL,g_exePath,MAX_PATH);
    if (!pathLen || pathLen>=MAX_PATH) return 1;
    wcscpy(g_exeDir, g_exePath);
    WCHAR *slash = wcsrchr(g_exeDir, L'\\');
    if (slash) *(slash + 1) = 0;
    if (swprintf(g_iniPath,MAX_PATH,L"%lsazkar.ini",g_exeDir)<0) return 1;

    /* A directory file ID is shared across architectures, aliases and hard links
       to the executable in the same directory. Kernel objects are session-local. */
    WCHAR directoryPath[MAX_PATH];
    wcscpy(directoryPath,g_exeDir);
    size_t end=wcslen(directoryPath);
    if (end>3) directoryPath[end-1]=0;
    HANDLE directory=CreateFileW(directoryPath,FILE_READ_ATTRIBUTES,
        FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,NULL,OPEN_EXISTING,
        FILE_FLAG_BACKUP_SEMANTICS,NULL);
    BY_HANDLE_FILE_INFORMATION info;
    if (directory==INVALID_HANDLE_VALUE) return 1;
    BOOL identified=GetFileInformationByHandle(directory,&info);
    CloseHandle(directory);
    if (!identified) return 1;
    WCHAR scope[100],mutexName[128],readyName[128];
    swprintf(scope,100,L"LaTaqnat_%08lx_%08lx_%08lx",info.dwVolumeSerialNumber,
        info.nFileIndexHigh,info.nFileIndexLow);
    swprintf(mutexName,128,L"Local\\%ls_lock",scope);
    swprintf(readyName,128,L"Local\\%ls_ready",scope);
    HANDLE ready=CreateEventW(NULL,TRUE,FALSE,readyName);
    HANDLE mutex=CreateMutexW(NULL,FALSE,mutexName);
    if (!mutex || !ready) return 1;
    if (GetLastError()==ERROR_ALREADY_EXISTS) {
        /* A repeated launch must never reopen a closed dialog. */
        return WaitForSingleObject(ready,5000)==WAIT_OBJECT_0?0:1;
    }
    commitAfterWelcome=wcscmp(cmd,L"--background")!=0;
    if (!LoadConfig()) return 1;

    /* init common controls for Trackbar (msctls_trackbar32) */
    INITCOMMONCONTROLSEX icc = { sizeof(icc), ICC_BAR_CLASSES };
    InitCommonControlsEx(&icc);

    /* register window classes */
    WNDCLASSW wc = {0};
    wc.lpfnWndProc = MainProc;
    wc.hInstance    = hInst;
    wc.lpszClassName = APP_CLASS;
    wc.hIcon = LoadIconW(hInst, MAKEINTRESOURCEW(IDI_APP));
    RegisterClassW(&wc);

    WNDCLASSW pc = {0};
    pc.lpfnWndProc = PopupProc;
    pc.hInstance    = hInst;
    pc.lpszClassName = POPUP_CLASS;
    pc.hCursor = LoadCursorW(NULL, IDC_HAND);
    RegisterClassW(&pc);

    /* Hidden top-level controller receives shell and power broadcasts. */
    g_hMain = CreateWindowExW(WS_EX_TOOLWINDOW, APP_CLASS, APP_NAME, WS_POPUP,
                              0, 0, 0, 0, NULL, NULL, hInst, NULL);

    /* create layered popup window */
    g_hPopup = CreateWindowExW(
        WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_LAYERED | WS_EX_NOACTIVATE,
        POPUP_CLASS, L"", WS_POPUP,
        0, 0, 300, 80, NULL, NULL, hInst, NULL);

    if (!g_hMain || !g_hPopup) return 1;
    SetEvent(ready);
    /* tray icon */
    memset(&g_nid, 0, sizeof(g_nid));
    g_nid.cbSize = sizeof(g_nid);
    g_nid.hWnd   = g_hMain;
    g_nid.uID    = 1;
    g_nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    g_nid.uCallbackMessage = WM_TRAYICON;
    g_nid.hIcon  = (HICON)LoadImageW(hInst, MAKEINTRESOURCEW(IDI_APP),
                                      IMAGE_ICON, 16, 16, LR_DEFAULTCOLOR);
    wcscpy(g_nid.szTip, TR(g_cfg.language,APP_NAME,L"La Taqnat"));
    WCHAR diagnosticPath[MAX_PATH];
    DWORD diagnosticLength=GetEnvironmentVariableW(L"LAT_DIAGNOSTICS",diagnosticPath,MAX_PATH);
    if(diagnosticLength && diagnosticLength<MAX_PATH && diagnosticPath[1]==L':' && diagnosticPath[2]==L'\\')
        diagnostics=_wfopen(diagnosticPath,L"ab");
    scheduleTimer=CreateWaitableTimerW(NULL,FALSE,NULL);
    if(!scheduleTimer || !RegisterWaitForSingleObject(&scheduleWait,scheduleTimer,DeadlineReady,g_hMain,INFINITE,WT_EXECUTEDEFAULT))return 1;
    WTSRegisterSessionNotification(g_hMain,NOTIFY_FOR_THIS_SESSION);
    RegisterTrayIcon();
    FirstReminder();
    if(firstLaunch && commitAfterWelcome){
        OpenSettings();
        if(!g_hDlg || !IsWindowVisible(g_hDlg)){
            MessageBoxW(NULL,TR(g_cfg.language,L"تعذر فتح نافذة الإعدادات. أعد المحاولة.",L"Cannot open Settings. Please try again."),APP_NAME,MB_ICONERROR);
            SendMessageW(g_hMain,WM_CLOSE,0,0);
        }else if(!StoreCommit(g_hDlg,&g_cfg,FALSE,!welcomeCreatesFile)){
            SendMessageW(g_hMain,WM_CLOSE,0,0);
        }
    }
    commitAfterWelcome=FALSE;

    /* ═══ Blocking message loop ═══ */
    MSG m;
    int result;
    while((result=GetMessageW(&m,NULL,0,0))>0){
        if (g_hDlg && IsDialogMessageW(g_hDlg, &m)) continue;
        TranslateMessage(&m);
        DispatchMessageW(&m);
    }

    /* cleanup */
    CancelImport();CollectImport(TRUE);
    ShutdownArtWorker();
    DropLayout(&popupLayout);
    if (g_cachedFont) { DeleteObject(g_cachedFont); g_cachedFont = NULL; }
    ReleaseFace(&popupFace);
    ClearPaintBuffer();
    if (g_nid.hIcon) DestroyIcon(g_nid.hIcon);
    UnregisterWaitEx(scheduleWait,INVALID_HANDLE_VALUE);CloseHandle(scheduleTimer);
    if(shownArt && shownArt!=readyArt)DeleteObject(shownArt);
    if(readyArt)DeleteObject(readyArt);
    if(diagnostics)fclose(diagnostics);
    CloseHandle(ready);
    if (mutex) CloseHandle(mutex);
    return result < 0 ? 1 : (int)m.wParam;
}
