#define UNICODE
#include <windows.h>
#include <usp10.h>
#include <stdio.h>
#include <wchar.h>

static const wchar_t *faces[]={L"Aref Ruqaa",L"Amiri",L"Reem Kufi",L"Noto Naskh Arabic",L"IBM Plex Sans Arabic",L"Lalezar",L"Markazi Text"};
static const wchar_t *files[]={L"ArefRuqaa-Regular.ttf",L"Amiri-Regular.ttf",L"ReemKufi[wght].ttf",L"NotoNaskhArabic[wght].ttf",L"IBMPlexSansArabic-Regular.ttf",L"Lalezar-Regular.ttf",L"MarkaziText[wght].ttf"};
static const wchar_t *sample=L"سُبْحَانَ اللَّهِ وَبِحَمْدِهِ سُبْحَانَ اللَّهِ الْعَظِيمِ";
static int test(HDC dc,int index) {
    WCHAR actual[LF_FACESIZE];
    HFONT font=CreateFontW(-41,0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,faces[index]);
    HFONT old=SelectObject(dc,font);
    GetTextFaceW(dc,LF_FACESIZE,actual);
    int n=wcslen(sample),glyphsMissing=0,count=0,fail=0;
    WORD direct[128];
    if(GetGlyphIndicesW(dc,sample,n,direct,GGI_MARK_NONEXISTING_GLYPHS)==GDI_ERROR) fail=1;
    else for(int j=0;j<n;++j) if(direct[j]==0xffff) ++glyphsMissing;
    SCRIPT_ITEM items[128];
    SCRIPT_CACHE cache=NULL;
    if(FAILED(ScriptItemize(sample,n,127,NULL,NULL,items,&count))) fail=1;
    for(int r=0;r<count;r++) {
        WORD glyphs[256],clusters[128]; SCRIPT_VISATTR attrs[256]; int used=0,advance[256];
        GOFFSET offs[256]; ABC abc;
        int len=items[r+1].iCharPos-items[r].iCharPos;
        if(FAILED(ScriptShape(dc,&cache,sample+items[r].iCharPos,len,256,&items[r].a,glyphs,clusters,attrs,&used)) ||
           FAILED(ScriptPlace(dc,&cache,glyphs,used,attrs,&items[r].a,advance,offs,&abc))) fail=1;
    }
    RECT rect={15,index*72+2,815,index*72+70};
    DrawTextW(dc,sample,-1,&rect,DT_RTLREADING|DT_RIGHT|DT_VCENTER|DT_SINGLELINE);
    printf("%ls | actual %ls | missing %d | shaped %s\n",faces[index],actual,glyphsMissing,fail?"no":"yes");
    ScriptFreeCache(&cache);
    SelectObject(dc,old); DeleteObject(font);
    return fail || glyphsMissing || _wcsicmp(faces[index],actual);
}
int wmain(int argc,wchar_t **argv) {
    if(argc!=3) return 2;
    const int width=850,height=7*72;
    HDC dc=CreateCompatibleDC(NULL);
    BITMAPINFO info={0};
    info.bmiHeader=(BITMAPINFOHEADER){sizeof(BITMAPINFOHEADER),width,-height,1,32,BI_RGB};
    void *pixels=NULL; HBITMAP image=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&pixels,NULL,0);
    if(!image || !pixels) return 2;
    HBITMAP old=SelectObject(dc,image); PatBlt(dc,0,0,width,height,WHITENESS);
    int failed=0;
    for(int i=0;i<7;i++) {
        wchar_t path[MAX_PATH]={0};
        if(i<7) {
            if(swprintf(path,MAX_PATH,L"%ls\\%ls",argv[1],files[i])<0 || !AddFontResourceExW(path,FR_PRIVATE,NULL)) return 2;
        }
        failed+=test(dc,i);
        if(i<7) RemoveFontResourceExW(path,FR_PRIVATE,NULL);
    }
    GdiFlush();
    FILE *f=_wfopen(argv[2],L"wb"); if(!f) return 2;
    BITMAPFILEHEADER header={0x4d42,54+width*height*4,0,0,54};
    fwrite(&header,1,14,f); fwrite(&info.bmiHeader,1,40,f); fwrite(pixels,4,width*height,f); fclose(f);
    SelectObject(dc,old);DeleteObject(image);DeleteDC(dc);return failed?1:0;
}
