#include <wincodec.h>
#include <objbase.h>
#include <algorithm>
#include <cstdint>
struct ArtApartment {
    HRESULT initialized=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
    ~ArtApartment(){if(SUCCEEDED(initialized))CoUninitialize();}
};
static bool EncodeArtwork(IWICImagingFactory *factory,BYTE *pixels,UINT width,UINT height,UserImage *out) {
    Ref<IStream> stream;
    Ref<IWICBitmapEncoder> encoder;
    Ref<IWICBitmapFrameEncode> frame;
    Ref<IWICBitmap> bitmap;
    Ref<IWICFormatConverter> convert;
    HRESULT hr=CreateStreamOnHGlobal(nullptr,TRUE,&stream.p);
    if(SUCCEEDED(hr))hr=factory->CreateEncoder(GUID_ContainerFormatJpeg,nullptr,&encoder.p);
    if(SUCCEEDED(hr))hr=encoder->Initialize(stream.p,WICBitmapEncoderNoCache);
    if(SUCCEEDED(hr))hr=encoder->CreateNewFrame(&frame.p,nullptr);
    if(SUCCEEDED(hr))hr=frame->Initialize(nullptr);
    if(SUCCEEDED(hr))hr=frame->SetSize(width,height);
    WICPixelFormatGUID fmt=GUID_WICPixelFormat24bppBGR;
    if(SUCCEEDED(hr))hr=frame->SetPixelFormat(&fmt);
    if(SUCCEEDED(hr))hr=factory->CreateBitmapFromMemory(width,height,GUID_WICPixelFormat32bppBGR,
        width*4,width*height*4,pixels,&bitmap.p);
    if(SUCCEEDED(hr))hr=factory->CreateFormatConverter(&convert.p);
    if(SUCCEEDED(hr))hr=convert->Initialize(bitmap.p,fmt,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom);
    if(SUCCEEDED(hr))hr=frame->WriteSource(convert.p,nullptr);
    if(SUCCEEDED(hr))hr=frame->Commit();
    if(SUCCEEDED(hr))hr=encoder->Commit();
    STATSTG stat={};
    if(SUCCEEDED(hr))hr=stream->Stat(&stat,STATFLAG_NONAME);
    if(FAILED(hr) || !stat.cbSize.QuadPart || stat.cbSize.QuadPart>ART_JPEG_MAX)return false;
    ULONG read=0;LARGE_INTEGER zero={};
    if(FAILED(stream->Seek(zero,STREAM_SEEK_SET,nullptr)) ||
       FAILED(stream->Read(out->jpeg,stat.cbSize.LowPart,&read)) || read!=stat.cbSize.LowPart)return false;
    out->size=read;return true;
}
extern "C" HBITMAP DecodeArtwork(const BYTE *data,DWORD size,UserImage *derivative){
    if(!data || size<8 || size>ART_MAX_BYTES)return nullptr;
    ArtApartment apartment;
    Ref<IWICImagingFactory> factory;
    Ref<IWICStream> stream;
    Ref<IWICBitmapDecoder> decoder;
    Ref<IWICBitmapFrameDecode> frame;
    Ref<IWICBitmapFlipRotator> rotation;
    Ref<IWICBitmapScaler> scaler;
    Ref<IWICFormatConverter> converter;
    if(FAILED(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&factory.p))) ||
       FAILED(factory->CreateStream(&stream.p)) ||
       FAILED(stream->InitializeFromMemory(const_cast<BYTE*>(data),size)))return nullptr;
    bool jpeg=data[0]==0xff && data[1]==0xd8;
    if(!jpeg && memcmp(data,"\x89PNG\r\n\x1a\n",8))return nullptr;
    if(!jpeg && !derivative)return nullptr;
    if(jpeg){
        DWORD end=size;
        while(end>=2 && !(data[end-2]==0xff && data[end-1]==0xd9))--end;
        if(end<4)return nullptr;
    }else{
        DWORD pos=8;bool complete=false;
        while(size-pos>=12){
            DWORD length=((DWORD)data[pos]<<24)|((DWORD)data[pos+1]<<16)|((DWORD)data[pos+2]<<8)|data[pos+3];
            if(length>size-pos-12)return nullptr;
            if(!memcmp(data+pos+4,"IEND",4)){complete=length==0;break;}
            pos+=length+12;
        }
        if(!complete)return nullptr;
    }
    /* Explicit built-in codec: refuse unrelated or third-party image containers. */
    if(FAILED(factory->CreateDecoder(jpeg?GUID_ContainerFormatJpeg:GUID_ContainerFormatPng,&GUID_VendorMicrosoft,&decoder.p)) ||
       FAILED(decoder->Initialize(stream.p,WICDecodeMetadataCacheOnDemand)) || FAILED(decoder->GetFrame(0,&frame.p)))return nullptr;
    UINT w=0,h=0;
    if(FAILED(frame->GetSize(&w,&h)) || !w || !h || w>4096 || h>4096 || (uint64_t)w*h>4000000)return nullptr;
    if(!derivative && (w>ART_WIDTH || h>ART_HEIGHT || data[size-2]!=0xff || data[size-1]!=0xd9))return nullptr;
    IWICBitmapSource *source=frame.p;
    if(derivative && jpeg){
        Ref<IWICMetadataQueryReader> meta;
        PROPVARIANT v={};unsigned orientation=1;
        if(SUCCEEDED(frame->GetMetadataQueryReader(&meta.p)) &&
           SUCCEEDED(meta->GetMetadataByName(L"/app1/ifd/{ushort=274}",&v)) && v.vt==VT_UI2)orientation=v.uiVal;
        PropVariantClear(&v);
        static const unsigned transform[]={0,0,8,2,16,1|8,1,3|8,3};
        if(orientation>=2 && orientation<=8){
            if(FAILED(factory->CreateBitmapFlipRotator(&rotation.p)) ||
               FAILED(rotation->Initialize(source,(WICBitmapTransformOptions)transform[orientation])))return nullptr;
            source=rotation.p;source->GetSize(&w,&h);
        }
    }
    UINT width=derivative?ART_WIDTH:w,height=derivative?ART_HEIGHT:h;
    if((uint64_t)w*height>(uint64_t)h*width)height=std::max(1u,h*width/w);
    else width=std::max(1u,w*height/h);
    if(width!=w || height!=h){
        if(FAILED(factory->CreateBitmapScaler(&scaler.p)) ||
           FAILED(scaler->Initialize(source,width,height,WICBitmapInterpolationModeFant)))return nullptr;
        source=scaler.p;
    }
    if(FAILED(factory->CreateFormatConverter(&converter.p)) ||
       FAILED(converter->Initialize(source,GUID_WICPixelFormat32bppPBGRA,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom)))return nullptr;
    BITMAPINFO info={};info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth=width;info.bmiHeader.biHeight=-(LONG)height;
    info.bmiHeader.biPlanes=1;info.bmiHeader.biBitCount=32;
    BYTE *pixels=nullptr;
    HBITMAP result=CreateDIBSection(nullptr,&info,DIB_RGB_COLORS,(void**)&pixels,nullptr,0);
    if(!result)return nullptr;
    const UINT total=width*height*4;
    bool ok=SUCCEEDED(converter->CopyPixels(nullptr,width*4,total,pixels));
    if(ok && !jpeg){
        for(UINT y=0;y<height;++y)for(UINT x=0;x<width;++x){
            BYTE *p=pixels+4*(y*width+x);
            for(int k=0;k<3;++k)p[k]+=(255-p[3])*238/255;
            p[3]=255;
        }
    }
    if(ok && derivative)ok=EncodeArtwork(factory.p,pixels,width,height,derivative);
    if(!ok){DeleteObject(result);return nullptr;}
    return result;
}
