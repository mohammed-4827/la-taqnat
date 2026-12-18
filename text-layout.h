#pragma once
#include <windows.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef struct TextLayout TextLayout;
typedef struct {int width,height,lines;} TextExtent;
TextLayout *NewTextLayout(const WCHAR *path,const WCHAR *family,const WCHAR *text,float pixels,int width,TextExtent *extent);
BOOL ResizeTextLayout(TextLayout *layout,int width,TextExtent *extent);
void FreeTextLayout(TextLayout *layout);
BOOL PaintImageText(TextLayout*,HDC,RECT,float,int,COLORREF,BOOL);
BOOL PaintTextLayout(TextLayout *layout,HDC target,RECT rect,float scale,int height,COLORREF color);
#ifdef __cplusplus
}
#endif
