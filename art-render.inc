typedef struct {const WCHAR *id,*name,*file;} Artwork;
static const Artwork builtInArt[]={
#include "art-catalog.inc"
};
#define ART_COUNT ((int)(sizeof builtInArt/sizeof builtInArt[0]))
static BOOL LocalFontPath(const WCHAR *path);
static int ImageSlot(const WCHAR *id){
    return !wcsncmp(id,L"slot-",5) && id[5]>=L'1' && id[5]<=L'3' && !id[6]?id[5]-L'1':-1;
}
static HBITMAP LoadArt(const WCHAR *id,const BYTE *jpeg,DWORD size){
    if(!*id)return NULL;
    if(jpeg)return size && size<=ART_JPEG_MAX?DecodeArtwork(jpeg,size,NULL):NULL;
    for(int i=0;i<ART_COUNT;i++)if(!wcscmp(id,builtInArt[i].id)){
        WCHAR path[MAX_PATH]; StoreBytes data={0};
        if(swprintf(path,MAX_PATH,L"%lsartwork\\%ls",g_exeDir,builtInArt[i].file)<0 || !LocalFontPath(path))return NULL;
        HBITMAP result=NULL;
        if(!StoreRead(path,ART_MAX_BYTES,&data))result=DecodeArtwork((BYTE*)data.bytes,(DWORD)data.size,NULL);
        free(data.bytes);return result;
    }
    return NULL;
}
static HBITMAP ConfigArt(const Config *c){
    int i=ImageSlot(c->artwork);
    return LoadArt(c->artwork,i>=0?c->images[i].jpeg:NULL,i>=0?c->images[i].size:0);
}
#ifdef LAT_STORAGE_TEST
/* Historical reference geometry retained for the native regression harness. */
static RECT ContainArt(RECT box){
    int w=box.right-box.left,h=box.bottom-box.top;
    if((long long)w>3LL*h){box.left+=(w-3*h)/2;box.right=box.left+3*h;}
    else{int fit=max(1,(w+1)/3);box.top+=(h-fit)/2;box.bottom=box.top+fit;}
    return box;
}
#endif
static void PaintArtwork(HDC dc,HBITMAP art,RECT dest){
    int w=dest.right-dest.left,h=dest.bottom-dest.top;
    if(w<=0 || h<=0)return;
    HDC src=CreateCompatibleDC(dc);
    if(!src)return;
    HGDIOBJ previous=SelectObject(src,art);
    SetStretchBltMode(dc,HALFTONE);
    SetBrushOrgEx(dc,0,0,NULL);
    BITMAP bm={0};GetObjectW(art,sizeof bm,&bm);
    StretchBlt(dc,dest.left,dest.top,w,h,src,0,0,bm.bmWidth,bm.bmHeight,SRCCOPY);
    SelectObject(src,previous);
    DeleteDC(src);
}
static COLORREF CardInk(const Config *c){
    if(c->inkValue)return (COLORREF)(c->inkValue-1);
    return c->artwork[0] || !c->overlay?GetSysColor(COLOR_WINDOWTEXT):g_styles[c->style].fg;
}
static int InkLightness(COLORREF ink){
    return (54*GetRValue(ink)+183*GetGValue(ink)+19*GetBValue(ink))>>8;
}
/* Sample the middle of the decoded 32-bit DIB directly, without allocating
   another surface or changing any pixels. The grid is symmetric in Y. */
static int ArtworkLightness(HBITMAP art){
    BITMAP bm={0};
    if(!art || !GetObjectW(art,sizeof bm,&bm) || !bm.bmBits ||
       bm.bmBitsPixel!=32 || bm.bmWidth<1 || bm.bmHeight<1)return -1;
    unsigned sum=0;
    for(int y=2;y<=6;y++){
        const BYTE *row=(const BYTE*)bm.bmBits+((bm.bmHeight-1)*y/8)*bm.bmWidthBytes;
        for(int x=1;x<=7;x++){
            const BYTE *px=row+((bm.bmWidth-1)*x/8)*4;
            sum+=54u*px[2]+183u*px[1]+19u*px[0];
        }
    }
    return (int)(sum/(35u*256u));
}
static COLORREF ImageInk(const Config *cfg,HBITMAP art){
    if(!art || cfg->inkValue)return CardInk(cfg);
    int level=ArtworkLightness(art);
    return level<0?CardInk(cfg):level<128?RGB(255,255,255):RGB(0,0,0);
}
static HBRUSH ReadablePaper(const Config *cfg){
    COLORREF ink=CardInk(cfg);
    if(abs(InkLightness(ink)-InkLightness(GetSysColor(COLOR_WINDOW)))>=110)
        return GetSysColorBrush(COLOR_WINDOW);
    return (HBRUSH)GetStockObject(InkLightness(ink)>127?BLACK_BRUSH:WHITE_BRUSH);
}
static void DrawImageCard(HDC dc,RECT box,const Config *cfg,const CardLayout *layout,HBITMAP art,
                          HFONT font,const WCHAR *text,UINT dpi,float scale){
    int state=SaveDC(dc);
    IntersectClipRect(dc,box.left,box.top,box.right,box.bottom);
    RECT area=box;
    if(art)PaintArtwork(dc,art,box);
    else FillRect(dc,&box,ReadablePaper(cfg));
    int x=min((box.right-box.left)/10,(int)(MulDiv(cfg->style==3?35:25,dpi,96)*scale));
    int y=min((box.bottom-box.top)/10,(int)(MulDiv(12,dpi,96)*scale));
    InflateRect(&area,-x,-y);
    COLORREF ink=ImageInk(cfg,art);
    if(!layout->text || !PaintImageText(layout->text,dc,area,scale,layout->extent.height,ink,!cfg->overlay)){
        if(layout==&popupLayout)font=PopupFallbackFont();
        SelectObject(dc,font);SetTextColor(dc,ink);SetBkMode(dc,TRANSPARENT);
        DrawTextW(dc,text,-1,&area,DT_CENTER|DT_WORDBREAK|DT_RTLREADING|DT_NOPREFIX);
    }
    RestoreDC(dc,state);
}
/* Prepare only the committed selection. A due reminder snapshots the ready bitmap;
   a late decode never replaces the text on an already visible card. */
#define WM_ART_READY (WM_APP+74)
typedef struct {
    WCHAR id[65];
    DWORD generation,size;
    HWND owner;
    HBITMAP bitmap;
    BYTE jpeg[];
} ArtRequest;
static DWORD artGeneration;
static volatile LONG artLoading;
static PTP_WORK artWork;
static PVOID volatile completedArt;
static void FreeArtRequest(ArtRequest *r){
    if(!r)return;
    if(r->bitmap)DeleteObject(r->bitmap);
    free(r);
}
static VOID CALLBACK ArtWorker(PTP_CALLBACK_INSTANCE instance,void *param,PTP_WORK work){
    (void)instance;(void)work;
    ArtRequest *r=param;
    r->bitmap=LoadArt(r->id,r->size?r->jpeg:NULL,r->size);
    HWND owner=r->owner;
    InterlockedExchangePointer(&completedArt,r);
    if(!PostMessageW(owner,WM_ART_READY,0,0) &&
       InterlockedCompareExchangePointer(&completedArt,NULL,r)==r){
        FreeArtRequest(r);
        InterlockedExchange(&artLoading,FALSE);
    }
}
static void StartArtWorker(void){
    if(artLoading || !*g_cfg.artwork || !g_hMain)return;
    int i=ImageSlot(g_cfg.artwork);
    DWORD size=i<0?0:g_cfg.images[i].size;
    if(size>ART_JPEG_MAX || (i>=0 && !size))return;
    if(artWork){CloseThreadpoolWork(artWork);artWork=NULL;}
    ArtRequest *r=malloc(sizeof *r+size);
    if(!r)return;
    r->owner=g_hMain;r->generation=artGeneration;r->size=size;
    wcscpy(r->id,g_cfg.artwork);
    if(size)memcpy(r->jpeg,g_cfg.images[i].jpeg,size);
    artWork=CreateThreadpoolWork(ArtWorker,r,NULL);
    if(!artWork){free(r);return;}
    InterlockedExchange(&artLoading,TRUE);
    SubmitThreadpoolWork(artWork);
}
/* No callback can publish another bitmap once shutdown returns. A posted
   completion may still be queued when the message loop has already ended. */
static void ShutdownArtWorker(void){
    if(artWork){
        WaitForThreadpoolWorkCallbacks(artWork,FALSE);
        CloseThreadpoolWork(artWork);
        artWork=NULL;
    }
    FreeArtRequest(InterlockedExchangePointer(&completedArt,NULL));
    InterlockedExchange(&artLoading,FALSE);
}
static BOOL artRequested;
static ULONGLONG artExpiry;
static void CancelArt(void){
    if(artRequested && g_hMain)KillTimer(g_hMain,6);
    artRequested=FALSE;
    ++artGeneration;if(readyArt && readyArt!=shownArt)DeleteObject(readyArt);
    readyArt=NULL;
}
static void RefreshArt(void){
    CancelArt();
    artExpiry=GetTickCount64()+1500;
    if(!SetTimer(g_hMain,6,1500,NULL))return;
    artRequested=TRUE;
    StartArtWorker();
}
static void ReceiveArt(void){
    ArtRequest *r=InterlockedExchangePointer(&completedArt,NULL);
    if(!r)return;
    if(artWork){CloseThreadpoolWork(artWork);artWork=NULL;}
    InterlockedExchange(&artLoading,FALSE);
    if(r->generation==artGeneration)readyArt=r->bitmap;
    else {if(r->bitmap)DeleteObject(r->bitmap);if(artRequested)StartArtWorker();}
    free(r);
}
