#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <dwrite_3.h>
#include <math.h>
#include <new>
#include "text-layout.h"
#include "artwork.h"

template<class T> struct Ref {
    T *p=nullptr;
    ~Ref(){if(p)p->Release();}
    T *operator->() const{return p;}
    Ref()=default;
    Ref(const Ref&)=delete;
    Ref& operator=(const Ref&)=delete;
};
/* Only the window thread creates text layouts. Share DirectWrite's factory
   without retaining a layout, bitmap or device context between reminders. */
static Ref<IDWriteFactory3> factory;
struct TextLayout {
    Ref<IDWriteTextLayout> text;
    float overTop=0;
};
extern "C" void FreeTextLayout(TextLayout *p){delete p;}
static BOOL MeasureTextLayout(TextLayout *p,TextExtent *extent){
    DWRITE_TEXT_METRICS metrics={};DWRITE_OVERHANG_METRICS over={};
    HRESULT hr=p->text->GetMetrics(&metrics);
    if(SUCCEEDED(hr))hr=p->text->SetMaxHeight(metrics.height);
    if(SUCCEEDED(hr))hr=p->text->GetOverhangMetrics(&over);
    if(FAILED(hr))return FALSE;
    p->overTop=fmaxf(0.f,over.top);
    extent->width=(int)ceilf(fmaxf(metrics.widthIncludingTrailingWhitespace,metrics.width)+fmaxf(0,over.left)+fmaxf(0,over.right));
    extent->height=(int)ceilf(metrics.height+p->overTop+fmaxf(0,over.bottom));
    extent->lines=(int)metrics.lineCount;
    return TRUE;
}

extern "C" BOOL ResizeTextLayout(TextLayout *p,int width,TextExtent *extent){
    return width>0 && SUCCEEDED(p->text->SetMaxWidth((float)width)) && MeasureTextLayout(p,extent);
}
static HRESULT ResolveFormat(const WCHAR *path,const WCHAR *family,float pixels,Ref<IDWriteTextFormat> &format) {
    Ref<IDWriteFontFaceReference> face;
    Ref<IDWriteFontCollection1> collection;
    Ref<IDWriteFontSetBuilder> builder;
    Ref<IDWriteFontSet> set;
    HRESULT hr=S_OK;
    if(!factory.p)hr=DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED,__uuidof(IDWriteFactory3),(IUnknown**)&factory.p);
    if(SUCCEEDED(hr) && path){
        hr=factory->CreateFontFaceReference(path,nullptr,0,DWRITE_FONT_SIMULATIONS_NONE,&face.p);
        if(SUCCEEDED(hr))hr=factory->CreateFontSetBuilder(&builder.p);
        if(SUCCEEDED(hr))hr=builder->AddFontFaceReference(face.p);
        if(SUCCEEDED(hr))hr=builder->CreateFontSet(&set.p);
        if(SUCCEEDED(hr))hr=factory->CreateFontCollectionFromFontSet(set.p,&collection.p);
    }else if(SUCCEEDED(hr))hr=factory->GetSystemFontCollection(FALSE,&collection.p,FALSE);
    UINT32 which=0;BOOL exists=FALSE;
    if(SUCCEEDED(hr))hr=collection->FindFamilyName(family,&which,&exists);
    if(SUCCEEDED(hr)&&!exists)hr=E_FAIL;
    if(SUCCEEDED(hr))hr=factory->CreateTextFormat(family,collection.p,DWRITE_FONT_WEIGHT_NORMAL,
        DWRITE_FONT_STYLE_NORMAL,DWRITE_FONT_STRETCH_NORMAL,pixels,L"ar",&format.p);
    if(SUCCEEDED(hr))hr=format->SetReadingDirection(DWRITE_READING_DIRECTION_RIGHT_TO_LEFT);
    if(SUCCEEDED(hr))hr=format->SetWordWrapping(DWRITE_WORD_WRAPPING_WHOLE_WORD);
    if(SUCCEEDED(hr))hr=format->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
    return hr;
}
extern "C" TextLayout *NewTextLayout(const WCHAR *path,const WCHAR *family,const WCHAR *text,float pixels,int width,TextExtent *extent) {
    if(!family || !*family || !text || width<1)return nullptr;
    TextLayout *p=new(std::nothrow) TextLayout;
    if(!p)return nullptr;
    Ref<IDWriteTextFormat> format;
    HRESULT hr=ResolveFormat(path,family,pixels,format);
    if(SUCCEEDED(hr))hr=factory->CreateTextLayout(text,(UINT32)wcslen(text),format.p,(float)width,1048576.f,&p->text.p);
    if(FAILED(hr) || !MeasureTextLayout(p,extent)){delete p;return nullptr;}
    return p;
}
class GlyphPainter final : public IDWriteTextRenderer {
public:
    IDWriteBitmapRenderTarget *target;
    IDWriteRenderingParams *params;
    COLORREF color;
    RECT ink{};
#ifdef LAT_FONT_AUDIT
    const WCHAR *requiredFile=nullptr;unsigned matched=0,other=0,missing=0;
#endif
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id,void **out) override {
        if(!out)return E_POINTER;
        *out=nullptr;
        if(id==__uuidof(IUnknown)||id==__uuidof(IDWriteTextRenderer)||id==__uuidof(IDWritePixelSnapping)){
            *out=this;AddRef();return S_OK;
        }
        return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override{return 1;}
    ULONG STDMETHODCALLTYPE Release() override{return 1;}
    HRESULT STDMETHODCALLTYPE IsPixelSnappingDisabled(void*,BOOL *v) override{*v=FALSE;return S_OK;}
    HRESULT STDMETHODCALLTYPE GetCurrentTransform(void*,DWRITE_MATRIX *m) override{if(target)return target->GetCurrentTransform(m);*m={1,0,0,1,0,0};return S_OK;}
    HRESULT STDMETHODCALLTYPE GetPixelsPerDip(void*,FLOAT *v) override{*v=target?target->GetPixelsPerDip():1.f;return S_OK;}
    HRESULT STDMETHODCALLTYPE DrawGlyphRun(void*,FLOAT x,FLOAT y,DWRITE_MEASURING_MODE mode,
        const DWRITE_GLYPH_RUN *run,const DWRITE_GLYPH_RUN_DESCRIPTION*,IUnknown*) override {
#ifdef LAT_FONT_AUDIT
        if(requiredFile){
            for(UINT32 j=0;j<run->glyphCount;j++)if(!run->glyphIndices[j])++missing;
            UINT32 files=1;Ref<IDWriteFontFile> file;Ref<IDWriteFontFileLoader> loader;Ref<IDWriteLocalFontFileLoader> local;
            const void *key=nullptr;UINT32 bytes=0,length=0;WCHAR path[MAX_PATH]={};
            if(SUCCEEDED(run->fontFace->GetFiles(&files,&file.p)) && files==1 &&
               SUCCEEDED(file->GetReferenceKey(&key,&bytes)) && SUCCEEDED(file->GetLoader(&loader.p)) &&
               SUCCEEDED(loader->QueryInterface(IID_PPV_ARGS(&local.p))) &&
               SUCCEEDED(local->GetFilePathLengthFromKey(key,bytes,&length)) && length<MAX_PATH &&
               SUCCEEDED(local->GetFilePathFromKey(key,bytes,path,MAX_PATH)) && !_wcsicmp(path,requiredFile))matched+=run->glyphCount;
            else other+=run->glyphCount;
            return S_OK;
        }
#endif
        RECT bounds{};
        HRESULT hr=target->DrawGlyphRun(x,y,mode,run,params,color,&bounds);
        if(SUCCEEDED(hr))UnionRect(&ink,&ink,&bounds);
        return hr;
    }
    HRESULT STDMETHODCALLTYPE DrawInlineObject(void*,FLOAT,FLOAT,IDWriteInlineObject*,BOOL,BOOL,IUnknown*) override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE DrawUnderline(void*,FLOAT,FLOAT,const DWRITE_UNDERLINE*,IUnknown*) override{return S_OK;}
    HRESULT STDMETHODCALLTYPE DrawStrikethrough(void*,FLOAT,FLOAT,const DWRITE_STRIKETHROUGH*,IUnknown*) override{return S_OK;}
};
#ifdef LAT_FONT_AUDIT
extern "C" BOOL AuditGlyphFiles(TextLayout *p,const WCHAR *path,unsigned *matched,unsigned *other,unsigned *missing){
    if(!p)return FALSE;
    GlyphPainter painter;painter.target=nullptr;painter.requiredFile=path;
    HRESULT hr=p->text->Draw(nullptr,&painter,0,0);
    *matched=painter.matched;*other=painter.other;*missing=painter.missing;
    return SUCCEEDED(hr);
}
#endif
extern "C" BOOL PaintTextLayout(TextLayout *p,HDC dst,RECT rect,float scale,int height,COLORREF color) {
    return PaintImageText(p,dst,rect,scale,height,color,FALSE);
}
extern "C" BOOL PaintImageText(TextLayout *p,HDC dst,RECT rect,float scale,int height,COLORREF color,BOOL separate) {
    int w=rect.right-rect.left,h=rect.bottom-rect.top;
    if(!p || w<1 || h<1 || scale<=0 || (unsigned long long)w*h>4194304)return FALSE;
    Ref<IDWriteGdiInterop> interop; Ref<IDWriteBitmapRenderTarget> target;Ref<IDWriteRenderingParams> params;
    HRESULT hr=factory->GetGdiInterop(&interop.p);
    if(SUCCEEDED(hr))hr=interop->CreateBitmapRenderTarget(dst,w,h,&target.p);
    if(SUCCEEDED(hr))hr=static_cast<IDWriteFactory*>(factory.p)->CreateCustomRenderingParams(2.2f,1.f,0.f,
        DWRITE_PIXEL_GEOMETRY_FLAT,DWRITE_RENDERING_MODE_NATURAL_SYMMETRIC,&params.p);
    if(FAILED(hr))return FALSE;
    HDC mem=target->GetMemoryDC();
    if(separate)PatBlt(mem,0,0,w,h,BLACKNESS);
    else BitBlt(mem,0,0,w,h,dst,rect.left,rect.top,SRCCOPY);
    DWRITE_TEXT_METRICS metrics;
    if(FAILED(p->text->GetMetrics(&metrics)))return FALSE;
    scale=fminf(scale,fminf((float)h/fmaxf(1.f,height),(float)w/fmaxf(metrics.layoutWidth,metrics.widthIncludingTrailingWhitespace)));
    DWRITE_MATRIX transform={scale,0,0,scale,(w-metrics.layoutWidth*scale)*.5f,0};target->SetPixelsPerDip(1);target->SetCurrentTransform(&transform);
    GlyphPainter painter;painter.target=target.p;painter.params=params.p;painter.color=separate?RGB(255,255,255):color;
    const float y=fmaxf(0.f,((float)h/scale-height)/2.f)+p->overTop;
    if(FAILED(p->text->Draw(nullptr,&painter,0,y)))return FALSE;
    RECT clip={0,0,w,h},ink;
    if(!IntersectRect(&ink,&clip,&painter.ink))return TRUE;
    const int left=ink.left,top=ink.top,width=ink.right-left,rows=ink.bottom-top;
    if(separate){
        // The DirectWrite target contains only glyph coverage. Composite premultiplied
        // BGRA over the original image without reading back any background pixels.
        BITMAP bm{};
        if(!GetObjectW(GetCurrentObject(mem,OBJ_BITMAP),sizeof bm,&bm) ||
           !bm.bmBits || bm.bmBitsPixel!=32 || bm.bmWidth<w || bm.bmHeight<h)return FALSE;
        GdiFlush();
        // The memory DC can expose either scan direction. Cover both row ranges.
        const int start=top<bm.bmHeight-ink.bottom?top:bm.bmHeight-ink.bottom;
        for(int row=start;row<bm.bmHeight-start;row++){
            BYTE *px=(BYTE*)bm.bmBits+row*bm.bmWidthBytes+left*4;
            for(int i=0;i<width;i++,px+=4){
                unsigned a=px[1];
                if(!a){px[3]=0;continue;}
                px[0]=(GetBValue(color)*a+127)/255;
                px[1]=(GetGValue(color)*a+127)/255;
                px[2]=(GetRValue(color)*a+127)/255;
                px[3]=a;
            }
        }
        return GdiAlphaBlend(dst,rect.left+left,rect.top+top,width,rows,mem,left,top,width,rows,{AC_SRC_OVER,0,255,AC_SRC_ALPHA});
    }
    return BitBlt(dst,rect.left+left,rect.top+top,width,rows,mem,left,top,SRCCOPY);
}

#include "wic-art.inc"
