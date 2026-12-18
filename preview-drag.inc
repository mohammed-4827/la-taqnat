/* Hit-testing uses the painted card, in physical child-client pixels. */
static int PreviewHit(HWND window,POINT p,RECT *card,float *scale){
    RECT r;GetClientRect(window,&r);
    if(previewLayout.w<=0 || previewLayout.h<=0 || !r.right || !r.bottom)return 0;
    *scale=min(1.f,min((float)r.right/previewLayout.w,(float)r.bottom/previewLayout.h));
    int w=(int)(previewLayout.w**scale),h=(int)(previewLayout.h**scale);
    card->left=(r.right-w)/2;card->top=(r.bottom-h)/2;card->right=card->left+w;card->bottom=card->top+h;
    int t=max(4,UiScale(6));RECT hit=*card;InflateRect(&hit,t,t);if(!PtInRect(&hit,p))return 0;
    return (abs(p.x-card->left)<=t?1:abs(p.x-card->right)<=t?2:0) |
           (abs(p.y-card->top)<=t?4:abs(p.y-card->bottom)<=t?8:0);
}
static LRESULT CALLBACK PreviewMouse(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp,UINT_PTR id,DWORD_PTR data){
    (void)data;
    if(!ui)return DefSubclassProc(hwnd,msg,wp,lp);
    POINT p={(short)LOWORD(lp),(short)HIWORD(lp)};
    RECT card={0};float scale=1;
    if(msg==WM_SETCURSOR || msg==WM_LBUTTONDOWN){
        if(msg==WM_SETCURSOR){GetCursorPos(&p);ScreenToClient(hwnd,&p);}
        int edges=ui->dragEdges?ui->dragEdges:PreviewHit(hwnd,p,&card,&scale);
        if(edges && msg==WM_SETCURSOR){
            LPCWSTR cursor=edges==5 || edges==10?IDC_SIZENWSE:edges==6 || edges==9?IDC_SIZENESW:edges&3?IDC_SIZEWE:IDC_SIZENS;
            SetCursor(LoadCursorW(NULL,cursor));return TRUE;
        }
        if(edges && msg==WM_LBUTTONDOWN){
            ui->dragEdges=edges;ui->dragStart=p;ui->dragBox=card;ui->dragScale=scale;
            ui->baseWidth=MulDiv(previewLayout.w,96,ui->dpi);ui->baseHeight=MulDiv(previewLayout.h,96,ui->dpi);
            SetCapture(hwnd);return 0;
        }
    }
    if(msg==WM_MOUSEMOVE && ui->dragEdges && GetCapture()==hwnd){
        int dx=(int)((p.x-ui->dragStart.x)*96/(ui->dpi*ui->dragScale));
        int dy=(int)((p.y-ui->dragStart.y)*96/(ui->dpi*ui->dragScale));
        int e=ui->dragEdges;if(!(e&3))dx=0;if(!(e&12))dy=0;if(!dx && !dy && ui->draft.cardMode!=3)return 0;
        MONITORINFO mi={sizeof mi};GetMonitorInfoW(MonitorFromWindow(hwnd,MONITOR_DEFAULTTONEAREST),&mi);
        int maxW=min(2048,MulDiv(mi.rcWork.right-mi.rcWork.left,96,ui->dpi));
        int maxH=min(2048,MulDiv(mi.rcWork.bottom-mi.rcWork.top,96,ui->dpi));
        ui->draft.cardWidth=ClampTo(ui->baseWidth+((e&1)?-dx:dx),96,maxW);
        ui->draft.cardHeight=ClampTo(ui->baseHeight+((e&4)?-dy:dy),48,maxH);
        ui->draft.cardMode=3;ui->dirty=TRUE;ui->guard++;
        SendMessageW(UiChild(UI_CARD_MODE),CB_SETCURSEL,3,0);
        SetDlgItemInt(ui->window,UI_CARD_WIDTH,ui->draft.cardWidth,FALSE);
        SetDlgItemInt(ui->window,UI_CARD_HEIGHT,ui->draft.cardHeight,FALSE);
        ui->guard--;UiPreview();return 0;
    }
    if(msg==WM_LBUTTONUP || msg==WM_CAPTURECHANGED || msg==WM_CANCELMODE){
        if(ui->dragEdges){ui->dragEdges=0;if(GetCapture()==hwnd)ReleaseCapture();InvalidateRect(hwnd,NULL,TRUE);}
    }
    if(msg==WM_NCDESTROY)RemoveWindowSubclass(hwnd,PreviewMouse,id);
    return DefSubclassProc(hwnd,msg,wp,lp);
}
