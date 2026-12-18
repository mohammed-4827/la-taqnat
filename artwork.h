#pragma once
#include <windows.h>
#ifdef __cplusplus
extern "C" {
#endif
#define ART_MAX_BYTES 2000000
#define ART_WIDTH 420
#define ART_HEIGHT 140
#define ART_JPEG_MAX 49152
typedef struct { DWORD size; WCHAR name[96]; BYTE jpeg[ART_JPEG_MAX]; } UserImage;
/* Optional output converts a validated local import to one bounded JPEG. */
HBITMAP DecodeArtwork(const BYTE *data, DWORD size, UserImage *derivative);
#ifdef __cplusplus
}
#endif
