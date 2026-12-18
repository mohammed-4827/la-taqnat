/* Included by main.c after DefaultConfig. All file I/O is synchronous and event-driven. */
#include <limits.h>
#include <stddef.h>
#include <stdint.h>
#include <stdarg.h>

#define STORE_INI_MAX (512u * 1024u)
#define STORE_BACKUP_MAX (1024u * 1024u)
#define STORE_BUFFER_PATH 32768
#define STORE_SCHEMA 1
#define STORE_ARRAY(a) (sizeof(a)/sizeof((a)[0]))

typedef struct { char *bytes; size_t size, cap; } StoreBytes;
typedef struct { const WCHAR *key; size_t offset; int lo, hi; } StoreField;
#define STORE_FIELD(k,f,lo,hi) {L##k,offsetof(Config,f),lo,hi}
static const StoreField storeFields[] = {
    STORE_FIELD("style",style,0,7), STORE_FIELD("anim",anim,0,4),
    STORE_FIELD("interval",intervalSec,5,86400), STORE_FIELD("duration",durationSec,1,120),
    STORE_FIELD("startup",startup,0,1), STORE_FIELD("lastdate",lastDate,16010101,99991231),
    STORE_FIELD("position",position,0,2), STORE_FIELD("yoffset",yOffset,0,777),
    STORE_FIELD("xmargin",xMargin,0,400), STORE_FIELD("autofit",autoFit,0,1),
    STORE_FIELD("fontindex",fontIndex,0,FONT_COUNT-1), STORE_FIELD("fontsize",fontSize,8,177),
    STORE_FIELD("language",language,0,1), STORE_FIELD("cardmode",cardMode,0,4),
    STORE_FIELD("cardwidth",cardWidth,96,2048), STORE_FIELD("cardheight",cardHeight,48,2048), STORE_FIELD("overlay",overlay,0,1),
    STORE_FIELD("random",randomMode,0,1), STORE_FIELD("ink",inkValue,0,16777216)
};
static const WCHAR *const storeFontIds[] = { L"aref-ruqaa", L"amiri", L"reem-kufi", L"cairo", L"tajawal", L"changa", L"segoe-ui", L"noto-naskh-arabic", L"ibm-plex-sans-arabic", L"lalezar", L"markazi-text", L"personal-1", L"personal-2", L"personal-3" };
static WCHAR g_lastRestoreSnapshot[STORE_BUFFER_PATH];
static DWORD storeSerial;
#ifdef LAT_STORAGE_TEST
static WCHAR storeTestError[1600];
static int storeTestFailAt;
static WCHAR storeTestRegKey[200];
#define STORE_RUN_KEY storeTestRegKey
#else
#define STORE_RUN_KEY REG_RUN_KEY
#endif

static BOOL StorageError(HWND owner, const WCHAR *ar, const WCHAR *en, const WCHAR *path, DWORD code, unsigned line) {
    WCHAR msg[1600], detail[380] = L"", where[80] = L"";
    BOOL english = g_cfg.language == 1;
    if (code) {
        DWORD n = FormatMessageW(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
                                 NULL, code, 0, detail, 360, NULL);
        while (n && (detail[n-1] == L'\r' || detail[n-1] == L'\n')) detail[--n] = 0;
        if (!n) swprintf(detail, STORE_ARRAY(detail), L"Win32 %lu", (unsigned long)code);
    }
    if (line) swprintf(where, STORE_ARRAY(where), english ? L"\nLine %u" : L"\nالسطر %u", line);
    _snwprintf(msg, STORE_ARRAY(msg)-1, L"%ls%ls%ls%ls%ls%ls",
               english ? en : ar, where, path ? L"\n" : L"", path ? path : L"",
               code ? L"\n" : L"", detail);
    msg[STORE_ARRAY(msg)-1] = 0;
#ifdef LAT_STORAGE_TEST
    (void)owner;
    wcscpy(storeTestError, msg);
#else
    MessageBoxW(owner, msg, english ? L"La Taqnat" : L"لا تقنط",
                MB_OK | MB_ICONERROR | (english ? 0 : MB_RTLREADING | MB_RIGHT));
#endif
    return FALSE;
}

static BOOL StoreDate(int date) {
    SYSTEMTIME t = {0}; FILETIME ft;
    t.wYear = (WORD)(date/10000); t.wMonth = (WORD)(date/100%100); t.wDay = (WORD)(date%100);
    return date >= 16010101 && date <= 99991231 && SystemTimeToFileTime(&t,&ft);
}

static BOOL StoreNumber(const WCHAR *value, int low, int high, int *dest) {
    int n = 0;
    if (*value < L'0' || *value > L'9') return FALSE;
    for (; *value; ++value) {
        int digit = *value - L'0';
        if (digit < 0 || digit > 9 || n > (INT_MAX-digit)/10) return FALSE;
        n = n*10 + digit;
    }
    if (n < low || n > high) return FALSE;
    *dest = n; return TRUE;
}

static BOOL StoreValidItem(const Zikr *z) {
    size_t n = 0; BOOL visible = FALSE;
    for (; n < MAX_TEXT && z->text[n]; ++n) {
        if (z->text[n] == L'\n' || z->text[n] == L'\r') continue;
        if (z->text[n] != L' ' && z->text[n] != L'\t') visible = TRUE;
    }
    return visible && n < MAX_TEXT && z->id > 0 && z->limit >= 0 && z->limit <= 1000 &&
           z->shown >= 0 && WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, z->text,
                                                  (int)n, NULL, 0, NULL, NULL) > 0;
}

static BOOL ValidPersonal(const PersonalFont *font) {
    if (!font->digest[0]) return !font->family[0];
    if (wcslen(font->digest)!=64 || !font->family[0]) return FALSE;
    for (int i=0;i<64;i++) if(!wcschr(L"0123456789abcdef",font->digest[i]))return FALSE;
    for (const WCHAR *p=font->family;*p;++p) if(*p<32 || *p==L'|')return FALSE;
    return TRUE;
}
static BOOL StoreValid(HWND owner, const Config *c, const WCHAR *path) {
    for (size_t k=0; k<STORE_ARRAY(storeFields); ++k) {
        const StoreField *f = &storeFields[k];
        int val = *(const int *)((const char *)c+f->offset);
        if (val < f->lo || val > f->hi)
            return StorageError(owner,L"قيمة إعداد خارج النطاق المسموح.",L"A setting is outside its supported range.",path,0,0);
    }
    for(int i=0;i<PERSONAL_SLOTS;i++) if(!ValidPersonal(&c->personal[i])) return FALSE;
    if(c->fontIndex>=FONT_PERSONAL && !c->personal[c->fontIndex-FONT_PERSONAL].digest[0])return FALSE;
    if (!StoreDate(c->lastDate) || c->count<0 || c->count>MAX_AZKAR)
        return StorageError(owner,L"تاريخ العدادات أو عدد الأذكار غير صالح.",L"Invalid counter date or entry count.",path,0,0);
    for (int i=0; i<c->count; ++i) {
        if (!StoreValidItem(&c->items[i]))
            return StorageError(owner,L"نص الذكر أو هويته أو عداده غير صالح.",L"Invalid reminder text, identity or counter.",path,0,i+1);
        for (int j=0; j<i; ++j) if (c->items[i].id == c->items[j].id)
            return StorageError(owner,L"تكررت هوية أحد الأذكار.",L"Duplicate reminder identity.",path,0,i+1);
    }
    return TRUE;
}

static BOOL StoreAppend(StoreBytes *b, const void *src, size_t n) {
    if (n > STORE_BACKUP_MAX-b->size) return FALSE;
    if (b->cap-b->size<n) {
        size_t cap = (b->size+n)*2+128;
        if (cap > STORE_BACKUP_MAX) cap = STORE_BACKUP_MAX;
        char *p=(char *)realloc(b->bytes,cap);
        if (!p) return FALSE;
        b->bytes=p; b->cap=cap;
    }
    memcpy(b->bytes+b->size,src,n); b->size+=n; return TRUE;
}
static BOOL StoreFormat(StoreBytes *b, const char *fmt, ...) {
    char s[128]; va_list args;
    va_start(args,fmt); int n=vsnprintf(s,sizeof(s),fmt,args); va_end(args);
    return n>=0 && (size_t)n<sizeof(s) && StoreAppend(b,s,(size_t)n);
}
static BOOL StoreWide(StoreBytes *b, const WCHAR *s) {
    char utf8[4*MAX_TEXT+1];
    int n=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,s,-1,utf8,sizeof(utf8),NULL,NULL);
    return n>0 && StoreAppend(b,utf8,n-1);
}
static uint32_t StoreCrc(const char *bytes,size_t size) {
    /* Reflected CRC-32 (0xedb88320), four bits per step. */
    static const uint32_t nibble[16]={
        0,0x1db71064u,0x3b6e20c8u,0x26d930acu,
        0x76dc4190u,0x6b6b51f4u,0x4db26158u,0x5005713cu,
        0xedb88320u,0xf00f9344u,0xd6d6a3e8u,0xcb61b38cu,
        0x9b64c2b0u,0x86d3d2d4u,0xa00ae278u,0xbdbdf21cu
    };
    uint32_t crc=UINT32_MAX;
    for (size_t i=0; i<size; ++i) {
        crc^=(unsigned char)bytes[i];
        crc=(crc>>4)^nibble[crc&15];
        crc=(crc>>4)^nibble[crc&15];
    }
    return ~crc;
}

static BOOL StoreEncode(const Config *c, BOOL backup, StoreBytes *b) {
    /* Each JPEG byte occupies two characters in the portable file. */
    size_t hint=1024;
    for(int i=0;i<3;i++){
        if(c->images[i].size>ART_JPEG_MAX)return FALSE;
        hint+=2u*c->images[i].size;
    }
    if(!b->bytes && hint>1024){
        b->bytes=malloc(hint);
        if(!b->bytes)return FALSE;
        b->cap=hint;
    }
    if (!StoreAppend(b,"\xef\xbb\xbf",3)) return FALSE;
    if (backup && !StoreFormat(b,"latbackup=1\r\nbackupDate=%d\r\n",TodayInt())) return FALSE;
    BOOL artConfig=c->artwork[0] || c->cardMode==4;
    for(int i=0;i<3;i++)artConfig|=c->images[i].size!=0;
    if (!StoreFormat(b,"latconfig=%d\r\n",artConfig?3:2))return FALSE;
    if(c->artwork[0] && (!StoreFormat(b,"artwork=") || !StoreWide(b,c->artwork) || !StoreFormat(b,"\r\n")))return FALSE;
    for(int i=0;i<3;i++){
        const UserImage *image=&c->images[i];
        if(!image->size)continue;
        if(image->size>ART_JPEG_MAX || !StoreFormat(b,"image%d=",i+1) || !StoreWide(b,image->name) || !StoreFormat(b,"|"))return FALSE;
        static const char digits[]="0123456789abcdef";
        char encoded[1024];
        for(DWORD j=0;j<image->size;){
            DWORD n=min(image->size-j,512u);
            for(DWORD k=0;k<n;k++){
                BYTE v=image->jpeg[j++];
                encoded[2*k]=digits[v>>4];encoded[2*k+1]=digits[v&15];
            }
            if(!StoreAppend(b,encoded,2*n))return FALSE;
        }
        if(!StoreFormat(b,"\r\n"))return FALSE;
    }
    for (size_t k=0;k<STORE_ARRAY(storeFields);++k) {
        const StoreField *f=&storeFields[k];
        if (!StoreWide(b,f->key) || !StoreFormat(b,"=%d\r\n",*(const int *)((const char *)c+f->offset))) return FALSE;
    }
    for(int i=0;i<PERSONAL_SLOTS;i++) {
        const PersonalFont *f=&c->personal[i];
        if(f->digest[0] && (!StoreFormat(b,"personal%d=",i+1) || !StoreWide(b,f->digest) || !StoreFormat(b,"|") || !StoreWide(b,f->family) || !StoreFormat(b,"\r\n")))return FALSE;
    }
    if (!StoreFormat(b,"fontid=") || !StoreWide(b,storeFontIds[c->fontIndex]) ||
        !StoreFormat(b,"\r\nentries=%d\r\n",c->count)) return FALSE;
    for (int i=0;i<c->count;++i) {
        const Zikr *z=&c->items[i];
        WCHAR escaped[2*MAX_TEXT],*out=escaped;
        for (const WCHAR *p=z->text;*p;++p) {
            if (*p==L'\\' || *p==L'\n' || *p==L'\r') {
                *out++=L'\\'; *out++=*p==L'\n'?L'n':*p==L'\r'?L'r':L'\\';
            } else *out++=*p;
        }
        *out=0;
        if (!StoreFormat(b,"id=%d\r\nzikr=%d|%d|",z->id,z->limit,z->shown) ||
            !StoreWide(b,escaped) || !StoreFormat(b,"\r\n")) return FALSE;
    }
    return !backup || StoreFormat(b,"crc32=%08lx\r\n",(unsigned long)StoreCrc(b->bytes+3,b->size-3));
}

static DWORD StoreRead(const WCHAR *path, size_t maximum, StoreBytes *b) {
    HANDLE h=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_DELETE,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    if (h==INVALID_HANDLE_VALUE) return GetLastError();
    LARGE_INTEGER size; DWORD err=ERROR_SUCCESS, got=0;
    if (!GetFileSizeEx(h,&size)) err=GetLastError();
    else if (size.QuadPart<0 || (ULONGLONG)size.QuadPart>maximum) err=ERROR_FILE_TOO_LARGE;
    else if (!(b->bytes=(char *)malloc((size_t)size.QuadPart+1))) err=ERROR_NOT_ENOUGH_MEMORY;
    else if (!ReadFile(h,b->bytes,(DWORD)size.QuadPart,&got,NULL)) err=GetLastError();
    else if (got!=(DWORD)size.QuadPart) err=ERROR_HANDLE_EOF;
    else { b->size=got; b->cap=got+1; b->bytes[got]=0; }
    CloseHandle(h);
    return err;
}

static BOOL StoreDecode(HWND owner,const WCHAR *path,const StoreBytes *b, BOOL backup, const Config *defaults,
                        Config *c, int *exportDate, BOOL *legacy) {
    size_t start = b->size>=3 && memcmp(b->bytes,"\xef\xbb\xbf",3)==0 ? 3 : 0;
    const char *p=b->bytes+start; size_t n=b->size-start;
    if (!n || memchr(p,0,n))
        return StorageError(owner,L"ملف فارغ أو يحتوي محرفًا صفريًا.",L"File is empty or contains a null character.",path,0,0);
    if (backup) {
        if (n<12 || memcmp(p,"latbackup=1",11)!=0 || (p[11]!='\r' && p[11]!='\n'))
            return StorageError(owner,L"تنسيق النسخة الاحتياطية أو إصدارها غير مدعوم.",L"Unsupported backup format or version.",path,0,1);
        if (p[n-1]!='\n') return StorageError(owner,L"نهاية النسخة الاحتياطية ناقصة.",L"Backup terminator is incomplete.",path,0,0);
        size_t end=n-1; if (end && p[end-1]=='\r') --end;
        size_t footer=end; while (footer && p[footer-1]!='\n') --footer;
        BOOL ok=end-footer==14 && memcmp(p+footer,"crc32=",6)==0;
        uint32_t stored=0;
        for (size_t i=footer+6; ok && i<end; ++i) {
            int ch=(unsigned char)p[i];
            int digit=(ch>='0' && ch<='9')?ch-'0':(ch>='a' && ch<='f')?10+ch-'a':(ch>='A' && ch<='F')?10+ch-'A':-1;
            if (digit<0) ok=FALSE; else stored=(stored<<4)|(unsigned)digit;
        }
        if (!ok || StoreCrc(p,footer)!=stored)
            return StorageError(owner,L"فشل فحص اكتمال النسخة CRC32. الملف تالف أو ناقص.",L"Backup CRC32 verification failed. The file is damaged or incomplete.",path,0,0);
        n=footer;
    }
    int wl=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,p,(int)n,NULL,0);
    if (!wl) return StorageError(owner,L"ترميز UTF-8 غير صالح.",L"Invalid UTF-8 encoding.",path,GetLastError(),0);
    WCHAR *wide=(WCHAR *)malloc((wl+1)*sizeof(WCHAR));
    if (!wide) return StorageError(owner,L"ذاكرة غير كافية.",L"Insufficient memory.",path,ERROR_NOT_ENOUGH_MEMORY,0);
    if (!MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,p,(int)n,wide,wl)) {
        DWORD e=GetLastError(); free(wide); return StorageError(owner,L"تعذر قراءة نص الملف.",L"Could not decode file text.",path,e,0);
    }
    wide[wl]=0;
    *c=*defaults; c->count=0; c->language=backup?defaults->language:0;
    memset(c->images,0,sizeof c->images);c->artwork[0]=0;
    memset(c->personal,0,sizeof c->personal);
    c->fontIndex=FONT_SYSTEM;
    c->cardMode=0; c->cardWidth=480; c->cardHeight=160; c->overlay=1; c->inkValue=c->randomMode=0;
    unsigned fields=0,lineNo=0; int expected=-1,pending=0,font=-1,day=0;
    int version=0;
    BOOL wrapped=FALSE,content=FALSE;
    const WCHAR *ar=NULL,*en=NULL;
#define STORE_PARSE_FAIL(a,e) do { ar=L##a; en=L##e; goto done; } while(0)
    for (WCHAR *next=wide;next && *next;) {
        WCHAR *line=next; next=wcschr(line,L'\n'); if (next) *next++=0;
        ++lineNo;
        size_t len=wcslen(line); if (len && line[len-1]==L'\r') line[--len]=0;
        while (*line==L' ' || *line==L'\t') ++line;
        if (!*line || *line==L';' || *line==L'#') continue;
        WCHAR *val=wcschr(line,L'=');
        if (!val) STORE_PARSE_FAIL("سطر بلا علامة يساوي.","Expected a key=value record.");
        *val++=0; Trim(line);
        if (wcscmp(line,L"zikr")) Trim(val);
        if (!wcscmp(line,L"latbackup")) {
            if (!backup || lineNo!=1 || wrapped || wcscmp(val,L"1")) STORE_PARSE_FAIL("ترويسة النسخة غير صالحة.","Invalid backup header.");
            wrapped=TRUE; continue;
        }
        if (!wcscmp(line,L"backupDate")) {
            if (!wrapped || day || !StoreNumber(val,16010101,99991231,&day) || !StoreDate(day)) STORE_PARSE_FAIL("تاريخ النسخة غير صالح.","Invalid backup date.");
            continue;
        }
        if (!wcscmp(line,L"latconfig")) {
            if (version || content || (wcscmp(val,L"1") && wcscmp(val,L"2") && wcscmp(val,L"3"))) STORE_PARSE_FAIL("إصدار ملف الإعدادات غير مدعوم.","Unsupported settings version or misplaced header.");
            version=val[0]-L'0'; continue;
        }
        content=TRUE;
        if (!wcscmp(line,L"zikr")) {
            WCHAR *s=wcschr(val,L'|'); if (!s) STORE_PARSE_FAIL("فاصل الحد اليومي مفقود.","Missing daily-limit delimiter.");
            *s++=0; WCHAR *t=wcschr(s,L'|'); if (!t) STORE_PARSE_FAIL("فاصل عداد الذكر مفقود.","Missing daily-counter delimiter.");
            *t++=0;
            if (version>=2) {
                WCHAR *out=t;
                for (WCHAR *p=t;*p;++p) {
                    if (*p==L'\\') {
                        ++p;
                        if (*p!=L'n' && *p!=L'r' && *p!=L'\\')
                            STORE_PARSE_FAIL("ترميز نص غير صالح.","Invalid reminder text escape.");
                        *out++=*p==L'n'?L'\n':*p==L'r'?L'\r':L'\\';
                    } else *out++=*p;
                }
                *out=0;
            }
            if (c->count>=MAX_AZKAR) STORE_PARSE_FAIL("تجاوز الملف الحد الأقصى وهو 64 ذكرًا.","More than 64 reminders.");
            if ((version && pending==0) || wcslen(t)>=MAX_TEXT) STORE_PARSE_FAIL("هوية الذكر مفقودة أو النص أطول من 511 وحدة.","Missing reminder identity or text exceeds 511 UTF-16 units.");
            Zikr *z=&c->items[c->count]; z->id=version?pending:c->count+1; pending=0;
            Trim(val); Trim(s); wcscpy(z->text,t);
            if (!StoreNumber(val,0,1000,&z->limit) || !StoreNumber(s,0,INT_MAX,&z->shown) || !StoreValidItem(z))
                STORE_PARSE_FAIL("نص الذكر أو حده أو عداده غير صالح.","Invalid reminder text, limit or count.");
            for (int j=0;j<c->count;++j) if(c->items[j].id==z->id) STORE_PARSE_FAIL("هوية ذكر مكررة.","Duplicate reminder identity.");
            ++c->count; continue;
        }
        if (pending) STORE_PARSE_FAIL("توقّع الملف ذكرًا بعد هويته.","Expected a reminder after its identity.");
        if (!wcscmp(line,L"id")) {
            if (!version || !StoreNumber(val,1,INT_MAX,&pending)) STORE_PARSE_FAIL("هوية ذكر غير صالحة.","Invalid reminder identity.");
            continue;
        }
        if (version>=2 && !wcsncmp(line,L"personal",8) && wcslen(line)==9 && line[8]>=L'1' && line[8]<=L'3') {
            PersonalFont *f=&c->personal[line[8]-L'1'];
            WCHAR *split=wcschr(val,L'|');
            if(!split || split-val!=64 || wcslen(split+1)>=LF_FACESIZE || f->digest[0])
                STORE_PARSE_FAIL("مرجع خط غير صالح.","Invalid personal font reference.");
            *split++=0;wcscpy(f->digest,val);wcscpy(f->family,split);
            if(!ValidPersonal(f))STORE_PARSE_FAIL("مرجع خط غير صالح.","Invalid personal font reference.");
            continue;
        }
        if(version==3 && !wcscmp(line,L"artwork")){
            size_t len=wcslen(val);
            BOOL slot=len==6 && !wcsncmp(val,L"slot-",5) && val[5]>=L'1' && val[5]<=L'3';
            if(c->artwork[0] || (!slot && (len!=64 || wcsspn(val,L"0123456789abcdef")!=64)))
                STORE_PARSE_FAIL("مرجع خلفية غير صالح.","Invalid artwork reference.");
            wcscpy(c->artwork,val);continue;
        }
        if(version==3 && wcslen(line)==6 && !wcsncmp(line,L"image",5) && line[5]>=L'1' && line[5]<=L'3'){
            UserImage *im=&c->images[line[5]-L'1']; WCHAR *split=wcschr(val,L'|');
            if(!split || split==val || split-val>=96 || im->size)STORE_PARSE_FAIL("سجل صورة غير صالح.","Invalid image entry.");
            *split++=0;
            if(wcspbrk(val,L"\\/:*?\"<>|") || wcscspn(val,L"\r\n\t")!=wcslen(val))STORE_PARSE_FAIL("اسم صورة غير صالح.","Invalid image name.");
            size_t len=wcslen(split);
            if(!len || len%2 || len>2*ART_JPEG_MAX || wcsspn(split,L"0123456789abcdef")!=len)
                STORE_PARSE_FAIL("بيانات صورة غير صالحة.","Invalid image data.");
            wcscpy(im->name,val);im->size=(DWORD)(len/2);
            const WCHAR digits[]=L"0123456789abcdef";
            for(DWORD i=0;i<im->size;i++)im->jpeg[i]=(BYTE)(((wcschr(digits,split[2*i])-digits)<<4)|(wcschr(digits,split[2*i+1])-digits));
            if(backup){HBITMAP proof=DecodeArtwork(im->jpeg,im->size,NULL);
                if(!proof)STORE_PARSE_FAIL("تعذرت قراءة الصورة المضمّنة.","Embedded image could not be decoded.");
                DeleteObject(proof);}
            continue;
        }
        if (!wcscmp(line,L"entries")) {
            if (!version || expected>=0 || !StoreNumber(val,0,MAX_AZKAR,&expected)) STORE_PARSE_FAIL("حقل عدد الأذكار غير صالح.","Invalid reminder count field.");
            continue;
        }
        if (!wcscmp(line,L"fontid")) {
            if (!version || font>=0) STORE_PARSE_FAIL("حقل هوية الخط غير صالح.","Invalid font identity field.");
            for (size_t j=0;j<STORE_ARRAY(storeFontIds);++j) if(!wcscmp(val,storeFontIds[j])) font=(int)j;
            if (font<0) STORE_PARSE_FAIL("هوية خط غير معروفة.","Unknown font identity.");
            continue;
        }
        size_t k=0;
        while (k<STORE_ARRAY(storeFields) && wcscmp(line,storeFields[k].key)) ++k;
        if (k==STORE_ARRAY(storeFields)) STORE_PARSE_FAIL("اسم إعداد غير معروف.","Unknown settings key.");
        const StoreField *f=&storeFields[k];
        if ((fields & (1u<<k)) || !StoreNumber(val,f->lo,f->hi,(int *)((char *)c+f->offset)))
            STORE_PARSE_FAIL("قيمة إعداد غير صالحة أو مكررة.","Invalid or duplicate setting.");
        fields |= 1u<<k;
    }
    if (!content || (backup && (!wrapped || !day || !version))) STORE_PARSE_FAIL("ترويسة أو محتوى الملف ناقص.","File header or content is incomplete.");
    if (version) {
        /* Random mode and COLORREF + 1 are optional in pre-update v3 data. */
        unsigned required=(1u<<17)-1;
        /* An otherwise complete older backup without language inherits the active language. */
        if (version==1) required=(1u<<13)-1;
        if (backup && version==1) required &= ~(1u<<12);
        if ((fields & required)!=required || pending || expected!=c->count || font!=c->fontIndex)
            STORE_PARSE_FAIL("إعداد مطلوب مفقود أو عدد الأذكار أو هوية الخط غير مطابق.","Missing setting or inconsistent reminder count or font identity.");
    }
    if(c->fontIndex>=FONT_PERSONAL && !c->personal[c->fontIndex-FONT_PERSONAL].digest[0]) STORE_PARSE_FAIL("مرجع الخط مفقود.","Selected font reference missing.");
    if (!StoreDate(c->lastDate)) STORE_PARSE_FAIL("تاريخ عدادات الأذكار غير صالح.","Invalid reminder-counter date.");
done:
    free(wide);
    if (ar) return StorageError(owner,ar,en,path,0,lineNo);
    if (legacy) *legacy=!version;
    if (exportDate) *exportDate=day;
    return TRUE;
#undef STORE_PARSE_FAIL
}

/* Same-directory staging; a completed write is read back byte for byte before replacement. */
/* Verify every byte without keeping a second copy of an image-rich backup. */
static DWORD VerifyStagedBytes(const WCHAR *path,const StoreBytes *b) {
    HANDLE file=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,
                            FILE_FLAG_SEQUENTIAL_SCAN,NULL);
    if(file==INVALID_HANDLE_VALUE)return GetLastError();
    LARGE_INTEGER length;
    DWORD error=ERROR_SUCCESS;
    if(!GetFileSizeEx(file,&length))error=GetLastError();
    else if(length.QuadPart!=(LONGLONG)b->size)error=ERROR_CRC;
    BYTE block[8192];
    for(size_t offset=0;!error && offset<b->size;){
        DWORD want=(DWORD)min(sizeof block,b->size-offset),got=0;
        if(!ReadFile(file,block,want,&got,NULL))error=GetLastError();
        else if(got!=want || memcmp(block,b->bytes+offset,want))error=ERROR_CRC;
        offset+=want;
    }
    CloseHandle(file);
    return error;
}

static BOOL StoreStage(HWND owner,const WCHAR *path,const StoreBytes *b,WCHAR *tmp) {
    HANDLE h=INVALID_HANDLE_VALUE;
    for (int attempt=0;attempt<32;++attempt) {
        int k=swprintf(tmp,STORE_BUFFER_PATH,L"%ls.tmp-%lu-%lu",path,(unsigned long)GetCurrentProcessId(),(unsigned long)++storeSerial);
        if (k<0 || k>=STORE_BUFFER_PATH) return StorageError(owner,L"مسار الملف المؤقت طويل جدًا.",L"Temporary file path is too long.",path,ERROR_FILENAME_EXCED_RANGE,0);
        h=CreateFileW(tmp,GENERIC_WRITE,0,NULL,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,NULL);
        if (h!=INVALID_HANDLE_VALUE || GetLastError()!=ERROR_FILE_EXISTS) break;
    }
    if (h==INVALID_HANDLE_VALUE) return StorageError(owner,L"تعذر إنشاء ملف مؤقت. تحقق من صلاحية الكتابة والمساحة.",L"Cannot create a temporary file. Check folder permissions and free space.",path,GetLastError(),0);
    DWORD e=ERROR_SUCCESS,written=0;
    if (!WriteFile(h,b->bytes,(DWORD)b->size,&written,NULL)) e=GetLastError();
    else if (written!=b->size) e=ERROR_WRITE_FAULT;
#ifdef LAT_STORAGE_TEST
    if (storeTestFailAt==1) e=ERROR_WRITE_FAULT;
#endif
    if (!e && !FlushFileBuffers(h)) e=GetLastError();
    if (!CloseHandle(h) && !e) e=GetLastError();
    if(!e)e=VerifyStagedBytes(tmp,b);
    if (e) { DeleteFileW(tmp); return StorageError(owner,L"تعذرت كتابة الملف المؤقت أو التحقق منه. بقي الملف السابق محفوظًا.",L"Temporary file write or verification failed. The previous file was kept.",path,e,0); }
    return TRUE;
}

static BOOL StoreContent(HWND owner,const WCHAR *path,const Config *c,BOOL backup,StoreBytes *b) {
    if (!StoreValid(owner,c,path)) return FALSE;
    if (!StoreEncode(c,backup,b)) return StorageError(owner,L"تعذر ترميز البيانات كاملة.",L"Could not encode the complete data set.",path,ERROR_NOT_ENOUGH_MEMORY,0);
    if(!backup && b->size>STORE_INI_MAX)
        return StorageError(owner,L"حجم الإعدادات يتجاوز الحد المسموح.",L"Settings exceed the file size limit.",path,ERROR_FILE_TOO_LARGE,0);
    return TRUE;
}
static DWORD StoreMove(const WCHAR *tmp,const WCHAR *path,BOOL replace) {
#ifdef LAT_STORAGE_TEST
    if (storeTestFailAt==2) return ERROR_ACCESS_DENIED;
#endif
    return MoveFileExW(tmp,path,MOVEFILE_WRITE_THROUGH|(replace?MOVEFILE_REPLACE_EXISTING:0))?0:GetLastError();
}

static BOOL StoreWrite(HWND owner,const WCHAR *path,const Config *c,BOOL backup,BOOL replace) {
    StoreBytes b={0};
    WCHAR *tmp=(WCHAR *)malloc(STORE_BUFFER_PATH*sizeof(WCHAR));
    if (!tmp) return StorageError(owner,L"ذاكرة غير كافية.",L"Insufficient memory.",path,ERROR_NOT_ENOUGH_MEMORY,0);
    BOOL ok=StoreContent(owner,path,c,backup,&b) && StoreStage(owner,path,&b,tmp);
    if (ok) {
        DWORD e=StoreMove(tmp,path,replace);
        if (e) { DeleteFileW(tmp); ok=StorageError(owner,L"تعذر استبدال الملف. تحقق من الصلاحيات وأغلق أي محرر يفتحه.",L"Could not replace the file. Check permissions and close any editor holding it open.",path,e,0); }
    }
    free(tmp); free(b.bytes); return ok;
}
static BOOL StoreSameFile(const WCHAR *a,const WCHAR *b) {
    if (!_wcsicmp(a,b)) return TRUE;
    HANDLE x=CreateFileW(a,0,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,NULL,OPEN_EXISTING,0,NULL);
    if (x==INVALID_HANDLE_VALUE) return FALSE;
    HANDLE y=CreateFileW(b,0,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,NULL,OPEN_EXISTING,0,NULL);
    BY_HANDLE_FILE_INFORMATION xi,yi;
    BOOL same=y!=INVALID_HANDLE_VALUE && GetFileInformationByHandle(x,&xi) && GetFileInformationByHandle(y,&yi)
       && xi.dwVolumeSerialNumber==yi.dwVolumeSerialNumber && xi.nFileIndexHigh==yi.nFileIndexHigh && xi.nFileIndexLow==yi.nFileIndexLow;
    if (y!=INVALID_HANDLE_VALUE) CloseHandle(y);
    CloseHandle(x); return same;
}

static BOOL ExportBackup(HWND owner,const WCHAR *path,const Config *c) {
    if (!path || !*path || StoreSameFile(path,g_iniPath) || StoreSameFile(path,g_exePath))
        return StorageError(owner,L"اختر اسمًا مستقلًا للنسخة الاحتياطية.",L"Choose a separate backup file.",path,0,0);
    return StoreWrite(owner,path,c,TRUE,TRUE);
}
static Config *NewScratchConfig(HWND owner){
    Config *scratch=VirtualAlloc(NULL,sizeof *scratch,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE);
    if(!scratch)StorageError(owner,L"الذاكرة غير كافية.",L"Insufficient memory.",g_iniPath,ERROR_NOT_ENOUGH_MEMORY,0);
    return scratch;
}
/* Publish the result only after validation, including UTF-8 and CRC. */
static BOOL ReadBackup(HWND owner,const WCHAR *path,Config *candidate,int *date) {
    StoreBytes b={0};
    DWORD e=StoreRead(path,STORE_BACKUP_MAX,&b);
    if(e){
        free(b.bytes);
        return StorageError(owner,L"تعذر فتح النسخة الاحتياطية أو تجاوزت حد 1 ميبيبايت.",L"Cannot read backup, or it exceeds the 1 MiB limit.",path,e,0);
    }
    Config *parsed=NewScratchConfig(owner);
    int parsedDate=0;
    BOOL ok=parsed && StoreDecode(owner,path,&b,TRUE,&g_cfg,parsed,&parsedDate,NULL);
    free(b.bytes);
    if(ok){
        *candidate=*parsed;
        if(date)*date=parsedDate;
    }
    if(parsed)VirtualFree(parsed,0,MEM_RELEASE);
    return ok;
}
static void StoreRollover(Config *c) {
    int now=TodayInt();
    if (c->lastDate==now) return;
    c->lastDate=now;
    for (int i=0;i<c->count;++i) c->items[i].shown=0;
}
static BOOL ImagesEqual(const Config *a,const Config *b) {
    for(int i=0;i<3;i++){
        const UserImage *x=&a->images[i],*y=&b->images[i];
        if(x->size!=y->size || x->size>ART_JPEG_MAX)return FALSE;
        if(x->size && (wcsncmp(x->name,y->name,STORE_ARRAY(x->name)) ||
                       memcmp(x->jpeg,y->jpeg,x->size)))return FALSE;
    }
    return TRUE;
}
/* Both objects are initialized (or newly zeroed), and src is validated.
   Copy only live records. Clear removed content, including shortened JPEGs.
   Empty slots in a fresh virtual allocation stay on demand-zero pages. */
static void CopyActiveConfig(Config *dst,const Config *src) {
    if(dst==src)return;
    const size_t fields=offsetof(Config,language),images=offsetof(Config,images);
    const size_t tail=offsetof(Config,personal);
    if(dst->count>src->count)
        memset(dst->items+src->count,0,(dst->count-src->count)*sizeof(Zikr));
    memcpy(dst->items,src->items,src->count*sizeof(Zikr));
    memcpy((BYTE*)dst+fields,(const BYTE*)src+fields,images-fields);
    memcpy((BYTE*)dst+tail,(const BYTE*)src+tail,sizeof(Config)-tail);
    for(size_t i=0;i<STORE_ARRAY(dst->images);++i){
        UserImage *to=&dst->images[i];
        const UserImage *from=&src->images[i];
        if(to->size>from->size)memset(to->jpeg+from->size,0,to->size-from->size);
        if(to->size || from->size)
            memcpy(to,from,offsetof(UserImage,jpeg)+from->size);
    }
}
static BOOL StoreEqual(const Config *a,const Config *b) {
    if(wcscmp(a->artwork,b->artwork) || !ImagesEqual(a,b) || memcmp(a->personal,b->personal,sizeof a->personal))return FALSE;
    if (a->count!=b->count) return FALSE;
    for (size_t i=0;i<STORE_ARRAY(storeFields);++i) {
        size_t offset=storeFields[i].offset;
        if (*(const int *)((const char *)a+offset)!=*(const int *)((const char *)b+offset)) return FALSE;
    }
    for (int i=0;i<a->count;++i) {
        const Zikr *x=&a->items[i],*y=&b->items[i];
        if (x->id!=y->id || x->limit!=y->limit || x->shown!=y->shown || wcscmp(x->text,y->text)) return FALSE;
    }
    return TRUE;
}

/* The caller can override this key/value in an isolated test build. */
typedef struct { HKEY key; BYTE *data; DWORD length,type; BOOL existed,changed; } StoreReg;
static void StoreRegClose(StoreReg *r) {
    if (r->key) RegCloseKey(r->key);
    free(r->data);
}
static LONG StoreRegUndo(const StoreReg *r) {
    if (!r->changed) return ERROR_SUCCESS;
    if (r->existed) return RegSetValueExW(r->key,REG_RUN_VALUE,0,r->type,r->data,r->length);
    LONG err=RegDeleteValueW(r->key,REG_RUN_VALUE);
    return err==ERROR_FILE_NOT_FOUND?ERROR_SUCCESS:err;
}
/* Different portable folders share a single Run value. Never delete another
   installation's command. Only restore may reclaim a vanished directory. */
static BOOL MissingPreviousFolder(const StoreReg *r){
    if(r->type!=REG_SZ || r->length%sizeof(WCHAR))return FALSE;
    const WCHAR *cmd=(const WCHAR*)r->data;
    size_t n=wcslen(cmd);
    if(n<7 || n>=MAX_PATH+2 || (n+1)*sizeof(WCHAR)!=r->length ||
       cmd[0]!=L'"' || cmd[n-1]!=L'"' || cmd[2]!=L':' || cmd[3]!=L'\\')return FALSE;
    WCHAR path[MAX_PATH+2];wcscpy(path,cmd+1);path[n-2]=0;
    if(wcschr(path,L'"') || wcschr(path+2,L':'))return FALSE;
    WCHAR root[]={path[0],L':',L'\\',0};
    if(GetDriveTypeW(root)!=DRIVE_FIXED)return FALSE;
    WCHAR *slash=wcsrchr(path,L'\\');
    if(!slash || slash<=path+2 || _wcsicmp(slash+1,L"LaTaqnat.exe"))return FALSE;
    *slash=0;
    if(GetFileAttributesW(path)!=INVALID_FILE_ATTRIBUTES)return FALSE;
    DWORD e=GetLastError();
    return e==ERROR_PATH_NOT_FOUND || e==ERROR_FILE_NOT_FOUND;
}
static LONG StoreRegistration(StoreReg *r,BOOL enabled,BOOL restoring) {
    DWORD access=KEY_QUERY_VALUE|KEY_SET_VALUE;
    LONG e=RegOpenKeyExW(HKEY_CURRENT_USER,STORE_RUN_KEY,0,access,&r->key);
    if (e==ERROR_FILE_NOT_FOUND) {
        if (!enabled) return ERROR_SUCCESS;
        e=RegCreateKeyExW(HKEY_CURRENT_USER,STORE_RUN_KEY,0,NULL,0,access,NULL,&r->key,NULL);
    }
    if (e!=ERROR_SUCCESS) return e;
    e=RegQueryValueExW(r->key,REG_RUN_VALUE,NULL,&r->type,NULL,&r->length);
    if (e!=ERROR_FILE_NOT_FOUND && e!=ERROR_SUCCESS) return e;
    r->existed=e==ERROR_SUCCESS;
    if (r->existed) {
        if (r->length>65536 || (r->type!=REG_SZ && r->type!=REG_EXPAND_SZ)) return ERROR_INVALID_DATA;
        BYTE *value=(BYTE *)calloc(1,r->length+sizeof(WCHAR));
        if (!value) return ERROR_NOT_ENOUGH_MEMORY;
        e=RegQueryValueExW(r->key,REG_RUN_VALUE,NULL,&r->type,value,&r->length);
        if (e!=ERROR_SUCCESS) { free(value); return e; }
        r->data=value;
    }
    size_t chars=wcslen(g_exePath)+3;
    WCHAR *cmd=(WCHAR *)malloc(chars*sizeof(WCHAR));
    if (!cmd) return ERROR_NOT_ENOUGH_MEMORY;
    swprintf(cmd,chars,L"\"%ls\"",g_exePath);
    DWORD cb=(DWORD)(chars*sizeof(WCHAR));
    if(r->existed){
        BOOL ours=r->type==REG_SZ && r->length==cb && !_wcsicmp((const WCHAR*)r->data,cmd);
        if(ours && enabled){free(cmd);return ERROR_SUCCESS;}
        if(!ours && (!enabled || !restoring || !MissingPreviousFolder(r))){
            free(cmd);
            return enabled?ERROR_ALREADY_EXISTS:ERROR_SUCCESS;
        }
    }
    if (!enabled && !r->existed) { free(cmd); return ERROR_SUCCESS; }
#ifdef LAT_STORAGE_TEST
    if (storeTestFailAt==3) { free(cmd); return ERROR_ACCESS_DENIED; }
#endif
    e=enabled ? RegSetValueExW(r->key,REG_RUN_VALUE,0,REG_SZ,(const BYTE *)cmd,cb)
              : RegDeleteValueW(r->key,REG_RUN_VALUE);
    free(cmd);
    if (e==ERROR_SUCCESS) r->changed=TRUE;
    return e;
}
static LONG StoreRegApply(StoreReg *r,BOOL enabled){
    return StoreRegistration(r,enabled,FALSE);
}
static BOOL CommitFiles(HWND owner,const Config *candidate,BOOL applyStartup,BOOL replace,BOOL restoring) {
    StoreBytes b={0}; StoreReg reg={0};
    WCHAR *tmp=(WCHAR *)malloc(STORE_BUFFER_PATH*sizeof(WCHAR));
    if (!tmp) return StorageError(owner,L"ذاكرة غير كافية.",L"Insufficient memory.",g_iniPath,ERROR_NOT_ENOUGH_MEMORY,0);
    BOOL ok=StoreContent(owner,g_iniPath,candidate,FALSE,&b) && StoreStage(owner,g_iniPath,&b,tmp);
    if (ok) {
        LONG e=applyStartup?StoreRegistration(&reg,candidate->startup,restoring):ERROR_SUCCESS;
        if(e==ERROR_ALREADY_EXISTS)ok=StorageError(owner,L"نسخة أخرى مسجّلة لبدء التشغيل. عطّل الخيار فيها أولًا.",L"Another copy owns Windows startup. Disable startup in that copy first.",g_exePath,e,0);
        else if (e) ok=StorageError(owner,L"تعذر تغيير إعداد بدء التشغيل في ويندوز. احتُفظ بالإعدادات السابقة.",L"Windows startup registration failed. Previous settings were kept.",g_exePath,(DWORD)e,0);
        else {
            DWORD move=StoreMove(tmp,g_iniPath,replace);
            if (move) {
                LONG undo=StoreRegUndo(&reg);
                if (undo) ok=StorageError(owner,L"احتُفظ بالملف السابق وتعذر التراجع عن تغيير سجل بدء التشغيل. راجع تطبيقات بدء التشغيل في ويندوز.",L"The old file was kept, but startup rollback also failed. Review Windows Startup Apps.",g_exePath,(DWORD)undo,0);
                else ok=StorageError(owner,L"تعذر اعتماد الملف. احتُفظ بالملف وإعداد بدء التشغيل السابقين.",L"File replacement failed. The previous file and startup registration were kept.",g_iniPath,move,0);
            }
        }
        if (!ok) DeleteFileW(tmp);
    }
    StoreRegClose(&reg); free(tmp); free(b.bytes);
    if (ok) CopyActiveConfig(&g_cfg,candidate);
    return ok;
}
static BOOL StoreCommit(HWND owner,const Config *candidate,BOOL applyStartup,BOOL replace){
    return CommitFiles(owner,candidate,applyStartup,replace,FALSE);
}
static BOOL SaveCounters(HWND owner,Config *candidate) {
    if (!StoreValid(owner,candidate,g_iniPath)) return FALSE;
    if (StoreEqual(&g_cfg,candidate)) return TRUE;
    return StoreCommit(owner,candidate,FALSE,TRUE);
}
static BOOL CommitConfig(HWND owner,Config *candidate,BOOL restoring) {
    if (!StoreValid(owner,candidate,g_iniPath)) return FALSE;
    StoreRollover(candidate);
    if (!restoring && StoreEqual(&g_cfg,candidate)) return TRUE;
    if (restoring) {
        SYSTEMTIME t; GetLocalTime(&t);
        int k=swprintf(g_lastRestoreSnapshot,STORE_BUFFER_PATH,
                       L"%ls.before-restore-%04u%02u%02u-%02u%02u%02u-%03u-%lu-%lu.latbackup",
                       g_iniPath,t.wYear,t.wMonth,t.wDay,t.wHour,t.wMinute,t.wSecond,t.wMilliseconds,
                       (unsigned long)GetCurrentProcessId(),(unsigned long)++storeSerial);
        if (k<0 || k>=STORE_BUFFER_PATH) return StorageError(owner,L"مسار نسخة ما قبل الاستعادة طويل جدًا.",L"Pre-restore snapshot path is too long.",g_iniPath,ERROR_FILENAME_EXCED_RANGE,0);
        if (!StoreWrite(owner,g_lastRestoreSnapshot,&g_cfg,TRUE,FALSE)) { g_lastRestoreSnapshot[0]=0; return FALSE; }
    }
    BOOL reg=restoring || candidate->startup!=g_cfg.startup;
    return CommitFiles(owner,candidate,reg,TRUE,restoring);
}
/* The package marker is consumed by the normal atomic INI migration.
   Never include it in an export, a settings save or a counter update. */
static BOOL firstLaunch,commitAfterWelcome,welcomeCreatesFile;
static BOOL RegisteredForStartup(void){
    WCHAR value[MAX_PATH+4],expected[MAX_PATH+4];
    DWORD bytes=sizeof value;
    if(RegGetValueW(HKEY_CURRENT_USER,STORE_RUN_KEY,REG_RUN_VALUE,RRF_RT_REG_SZ,
                    NULL,value,&bytes)!=ERROR_SUCCESS)return FALSE;
    swprintf(expected,STORE_ARRAY(expected),L"\"%ls\"",g_exePath);
    return !_wcsicmp(value,expected);
}
static BOOL LoadConfigInto(Config *parsed) {
    firstLaunch=FALSE;welcomeCreatesFile=FALSE;
    DefaultConfig();
    for (int i=0;i<g_cfg.count;++i) g_cfg.items[i].id=i+1;
    g_cfg.language=PRIMARYLANGID(GetUserDefaultUILanguage())==LANG_ENGLISH;
    StoreBytes b={0}; BOOL legacy=FALSE;
    DWORD e=StoreRead(g_iniPath,STORE_INI_MAX,&b);
    if (e==ERROR_FILE_NOT_FOUND) {
        firstLaunch=!RegisteredForStartup();
        if(firstLaunch && commitAfterWelcome){welcomeCreatesFile=TRUE;return TRUE;}
        return StoreCommit(NULL,&g_cfg,FALSE,FALSE);
    }
    if (e) { free(b.bytes); return StorageError(NULL,L"تعذرت قراءة الإعدادات أو تجاوز الملف حد 512 كيبيبايت. تحقق من الملف وصلاحياته.",L"Cannot read settings, or file exceeds 512 KiB. Check its contents and permissions.",g_iniPath,e,0); }
    BOOL decoded=StoreDecode(NULL,g_iniPath,&b,FALSE,&g_cfg,parsed,NULL,&legacy);
    static const char marker[]="; LaTaqnat first launch";
    size_t start=b.size>=3 && !memcmp(b.bytes,"\xef\xbb\xbf",3)?3:0;
    size_t end=start+sizeof marker-1;
    BOOL packaged=b.size>end && !memcmp(b.bytes+start,marker,sizeof marker-1) &&
        (b.bytes[end]=='\r' || b.bytes[end]=='\n');
    free(b.bytes); if (!decoded) return FALSE;
    firstLaunch=packaged && !parsed->startup && !RegisteredForStartup();
    g_cfg.language=parsed->language;
    int oldDate=parsed->lastDate; StoreRollover(parsed);
    if(firstLaunch && commitAfterWelcome){CopyActiveConfig(&g_cfg,parsed);return TRUE;}
    if(parsed->startup && !RegisteredForStartup()){
        DWORD bytes=0;
        if(RegGetValueW(HKEY_CURRENT_USER,STORE_RUN_KEY,REG_RUN_VALUE,RRF_RT_ANY,NULL,NULL,&bytes)==ERROR_SUCCESS)
            parsed->startup=0; /* keep the existing owner's registration intact */
    }
    if (packaged || legacy || parsed->lastDate!=oldDate) return StoreCommit(NULL,parsed,parsed->startup,TRUE);
    if (parsed->startup) {
        StoreReg reg={0}; LONG err=StoreRegApply(&reg,TRUE); StoreRegClose(&reg);
        if (err) return StorageError(NULL,L"تعذر تسجيل المسار الحالي في بدء تشغيل ويندوز.",L"Cannot register the current executable path for Windows startup.",g_exePath,(DWORD)err,0);
    }
    CopyActiveConfig(&g_cfg,parsed);
    return TRUE;
}

/* Release the large temporary immediately, including on parse or commit failure.
   A stack-resident Config would leave the UI thread's stack committed. */
static BOOL LoadConfig(void) {
    Config *scratch=NewScratchConfig(NULL);
    if(!scratch)return FALSE;
    BOOL ok=LoadConfigInto(scratch);
    VirtualFree(scratch,0,MEM_RELEASE);
    return ok;
}
