/* Each loaded private face has at most two users: popup and inline preview. */
static int fontUsers[FONT_COUNT];
static WCHAR personalPreviewPath[MAX_PATH], personalPopupPath[MAX_PATH];
static WCHAR stagedFont[PERSONAL_SLOTS][MAX_PATH];
static BOOL PersonalPath(const PersonalFont *f,WCHAR *path){return f->digest[0] && swprintf(path,MAX_PATH,L"%lsfonts\\user-%ls.ttf",g_exeDir,f->digest)>0;}

static int popupFace = -1, previewFace = -1, popupPoint;
static UINT popupFontDpi;
static UINT popupDpi = 96;
static HDC paintDC;
static HBITMAP paintBitmap, paintPrevious;
static int paintW, paintH;

static void ClearPaintBuffer(void) {
    if (paintDC) {
        SelectObject(paintDC, paintPrevious);
        DeleteObject(paintBitmap);
        DeleteDC(paintDC);
        paintDC = NULL; paintPrevious=NULL; paintBitmap=NULL; paintW=paintH=0;
    }
}
static BOOL PreparePaintBuffer(HDC target, int width, int height) {
    if (paintDC && paintW == width && paintH == height) return TRUE;
    ClearPaintBuffer();
    HDC dc = CreateCompatibleDC(target);
    HBITMAP bitmap = dc ? CreateCompatibleBitmap(target, width, height) : NULL;
    if (!bitmap) { if (dc) DeleteDC(dc); return FALSE; }
    HGDIOBJ prior=SelectObject(dc,bitmap);
    if(!prior || prior==HGDI_ERROR){DeleteDC(dc);DeleteObject(bitmap);return FALSE;}
    paintDC=dc; paintBitmap=bitmap; paintPrevious=prior;
    paintW = width; paintH = height;
    return TRUE;
}
static BOOL FontPath(int idx, WCHAR *path) {
    return idx >= 0 && idx < FONT_COUNT && g_fontFiles[idx] &&
        swprintf(path, MAX_PATH, L"%lsfonts\\%ls", g_exeDir, g_fontFiles[idx]) > 0;
}
static const WCHAR *DisplayFontName(int idx) {
    return g_fontFaces[idx >= 0 && idx < FONT_COUNT ? idx : FONT_DEFAULT];
}
static void ReleaseFace(int *slot) {
    int idx = *slot;
    if(idx>=FONT_PERSONAL){WCHAR *path=slot==&previewFace?personalPreviewPath:personalPopupPath;RemoveFontResourceExW(path,FR_PRIVATE,NULL);path[0]=0;}
    if (idx >= 0 && idx < FONT_COUNT && g_fontFiles[idx] && --fontUsers[idx] == 0) {
        WCHAR path[MAX_PATH];
        if (FontPath(idx,path)) RemoveFontResourceExW(path, FR_PRIVATE, NULL);
    }
    *slot = -1;
}
static HFONT AcquireFace(int *slot, const Config *cfg, int idx, int pt, UINT dpi) {
    WCHAR path[MAX_PATH];
    const WCHAR *name=idx>=FONT_PERSONAL?cfg->personal[idx-FONT_PERSONAL].family:DisplayFontName(idx);
    if (*slot != idx) {
        ReleaseFace(slot);
        if (FontPath(idx,path)) {
            if (fontUsers[idx] || AddFontResourceExW(path, FR_PRIVATE, NULL)) {
                *slot = idx; ++fontUsers[idx];
            }
        }
        if(idx>=FONT_PERSONAL){int i=idx-FONT_PERSONAL;
            if(slot==&previewFace && stagedFont[i][0])wcscpy(path,stagedFont[i]);
            else if(!PersonalPath(&cfg->personal[i],path))path[0]=0;
            if(path[0] && AddFontResourceExW(path,FR_PRIVATE,NULL)){*slot=idx;wcscpy(slot==&previewFace?personalPreviewPath:personalPopupPath,path);}
        }
        if (*slot < 0 && idx >= 0 && idx < FONT_PERSONAL && !g_fontFiles[idx]) {
            HFONT probe=CreateFontW(-16,0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,0,0,0,0,DisplayFontName(idx));
            HDC dc=CreateCompatibleDC(NULL);
            WCHAR actual[LF_FACESIZE]={0};
            if (probe && dc) { HGDIOBJ old=SelectObject(dc,probe); GetTextFaceW(dc,LF_FACESIZE,actual); SelectObject(dc,old); }
            if (dc) DeleteDC(dc);
            if (probe) DeleteObject(probe);
            if (!_wcsicmp(actual,DisplayFontName(idx))) *slot=idx;
        }
        if (*slot < 0 && idx != FONT_DEFAULT) return AcquireFace(slot,cfg,FONT_DEFAULT,pt,dpi);
        if (*slot < 0) *slot=FONT_SYSTEM;
    }
    return CreateFontW(-MulDiv(pt,dpi,72),0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,
        DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,
        DEFAULT_PITCH,*slot==idx?name:DisplayFontName(*slot));
}
static HFONT PreviewFont(const Config *cfg,int idx,int pt,UINT dpi) {
    return AcquireFace(&previewFace,cfg,idx,pt,dpi);
}
static void ReleasePreviewFont(HFONT font) {
    if (font) DeleteObject(font);
    ReleaseFace(&previewFace);
}
/* DirectWrite opens its own private font file. Register a GDI face only when
   measurement or painting actually needs the compatibility path. */
static HFONT PopupFallbackFont(void) {
    if (g_cachedFont && popupFace == g_cfg.fontIndex && popupPoint == g_cfg.fontSize &&
        popupFontDpi == popupDpi) return g_cachedFont;
    if (g_cachedFont) DeleteObject(g_cachedFont);
    g_cachedFont = AcquireFace(&popupFace,&g_cfg,g_cfg.fontIndex,g_cfg.fontSize,popupDpi);
    popupFontDpi = popupDpi; popupPoint = g_cfg.fontSize;
    return g_cachedFont;
}
static int Scale(int px) { return MulDiv(px,popupDpi,96); }
static int ClampTo(int value,int lo,int hi) { return max(lo,min(value,hi)); }

#include "text-layout.h"
typedef struct { int w,h,band; BOOL overflow; TextExtent extent; TextLayout *text; } CardLayout;
static CardLayout popupLayout, previewLayout;
static void DropLayout(CardLayout *layout){FreeTextLayout(layout->text);layout->text=NULL;}
static TextLayout *LayoutFace(const Config *cfg,BOOL preview,const WCHAR *text,UINT dpi,int width,TextExtent *extent) {
    int idx=preview?previewFace:cfg->fontIndex;
    if(idx<0)return NULL;
    WCHAR path[MAX_PATH];const WCHAR *file=NULL,*family;
    if(idx>=FONT_PERSONAL){
        family=cfg->personal[idx-FONT_PERSONAL].family;
        if(preview)file=personalPreviewPath;
        else {
            if(!PersonalPath(&cfg->personal[idx-FONT_PERSONAL],path))return NULL;
            file=path;
        }
    }else{
        family=DisplayFontName(idx);
        if(FontPath(idx,path))file=path;
    }
    return NewTextLayout(file,family,text,(float)cfg->fontSize*dpi/72.f,width,extent);
}
static CardLayout MeasureCard(HDC dc, const Config *c, const WCHAR *text, UINT dpi, int width, int height,BOOL preview) {
    int requestedWidth=c->cardMode==1?320:c->cardMode==2?480:c->cardMode==3?c->cardWidth:c->cardMode==4?630:480;
    int requestedHeight=c->cardMode==1?96:c->cardMode==2?160:c->cardMode==3?c->cardHeight:c->cardMode==4?210:c->autoFit?60:90;
    int padX=MulDiv(c->style==3?35:25,dpi,96),padY=MulDiv(12,dpi,96);
    int band=c->overlay || c->artwork[0]?0:MulDiv(c->artwork[0]?min(requestedHeight,max(32,requestedWidth/3)):32,dpi,96);
    band=min(band,max(0,height/2));
    int w=min(width,MulDiv(requestedWidth,dpi,96));
    RECT bounds={0,0,max(1,w-2*padX),0};
    TextExtent ext={0};TextLayout *layout=LayoutFace(c,preview,text,dpi,max(1,w-2*padX),&ext);
    if(layout){
        int adjusted=w;
        if(ext.width+2*padX>w)adjusted=min(width,ext.width+2*padX);
        else if(!c->cardMode && c->autoFit)adjusted=min(width,max(MulDiv(220,dpi,96),ext.width+2*padX));
        if(adjusted!=w){
            w=adjusted;
            if(!ResizeTextLayout(layout,max(1,w-2*padX),&ext)){FreeTextLayout(layout);layout=NULL;}
        }
    }
    if(layout){bounds.right=ext.width;bounds.bottom=ext.height;}
    else {
        HGDIOBJ previous=NULL;
        if(!preview){
            dc=GetDC(NULL);
            previous=SelectObject(dc,PopupFallbackFont());
        }
        bounds.right=max(1,w-2*padX);
        UINT flags=DT_CALCRECT|DT_WORDBREAK|DT_RTLREADING|DT_NOPREFIX;
        DrawTextW(dc,text,-1,&bounds,flags);
        if (bounds.right+2*padX>w) {
            w=min(width,bounds.right+2*padX);
            bounds=(RECT){0,0,max(1,w-2*padX),0};
            DrawTextW(dc,text,-1,&bounds,flags);
        }
        if (!c->cardMode && c->autoFit) w=min(width,max(MulDiv(220,dpi,96),bounds.right+2*padX));
        if(!preview){
            if(previous)SelectObject(dc,previous);
            ReleaseDC(NULL,dc);
        }
    }
    int needed=bounds.bottom+2*padY+band;
    return (CardLayout){w,min(height,max(needed,MulDiv(requestedHeight,dpi,96))),band,
        needed>height || bounds.right+2*padX>width,ext,layout};
}
static void FitImage(CardLayout *card,HBITMAP art,const Config *cfg,UINT dpi,int workHeight){
    BITMAP bm={0};
    if(!art || !GetObjectW(art,sizeof bm,&bm) || bm.bmWidth<1 || bm.bmHeight<1)return;
    const int originalWidth=card->w;
    int maxHeight=card->h;
    /* A square or portrait picture cannot use a banner's line lengths.
       Give automatic cards enough height to wrap, bounded by the work area.
       Explicit size presets keep their original containment rectangle. */
    BOOL reflow=cfg->cardMode==0 && cfg->autoFit && bm.bmWidth<2*bm.bmHeight;
    if(reflow){
        int limit=MulDiv(bm.bmWidth<bm.bmHeight?450:300,dpi,96);
        maxHeight=max(maxHeight,min(limit,workHeight*2/3));
    }
    if((long long)originalWidth*bm.bmHeight>(long long)maxHeight*bm.bmWidth){
        card->w=max(1,MulDiv(maxHeight,bm.bmWidth,bm.bmHeight));
        card->h=maxHeight;
    }else{
        card->h=max(1,MulDiv(originalWidth,bm.bmHeight,bm.bmWidth));
    }
    if(reflow && card->text && card->w!=originalWidth){
        int padX=min(card->w/10,MulDiv(cfg->style==3?35:25,dpi,96));
        int padY=min(card->h/10,MulDiv(12,dpi,96));
        int space=max(1,card->w-2*padX);
        TextExtent ext={0};
        if(ResizeTextLayout(card->text,space,&ext)){
            card->extent=ext;
            card->overflow=ext.width>space || ext.height>card->h-2*padY;
        }else{
            DropLayout(card);
            card->overflow=TRUE;
        }
    }
}
static HBITMAP readyArt,shownArt;
static void ComputePopupSize(void) {
    POINT cursor={0}; GetCursorPos(&cursor);
    HMONITOR monitor=MonitorFromPoint(cursor,MONITOR_DEFAULTTONEAREST);
    MONITORINFO info={sizeof(info)};
    if (!GetMonitorInfoW(monitor,&info)) SystemParametersInfoW(SPI_GETWORKAREA,0,&info.rcWork,0);
    RECT work=info.rcWork;
    UINT dx=96,dy=96;
    if (SUCCEEDED(GetDpiForMonitor(monitor,MDT_EFFECTIVE_DPI,&dx,&dy))) popupDpi=dx;
    else popupDpi=96;
    int width=work.right-work.left,height=work.bottom-work.top;
    DropLayout(&popupLayout);
    popupLayout=MeasureCard(NULL,&g_cfg,g_popupText,popupDpi,width,height,FALSE);
    FitImage(&popupLayout,shownArt,&g_cfg,popupDpi,height);
    g_popupW=popupLayout.w; g_popupH=popupLayout.h;
    int margin=Scale(g_cfg.xMargin);
    int x=work.right-g_popupW-margin;
    if (g_cfg.position==POS_TOP_LEFT) x=work.left+margin;
    if (g_cfg.position==POS_TOP_CENTER) x=work.left+(width-g_popupW)/2;
    g_popupX=ClampTo(x,work.left,work.right-g_popupW);
    g_popupY=ClampTo(work.top+Scale(g_cfg.yOffset),work.top,work.bottom-g_popupH);
}
