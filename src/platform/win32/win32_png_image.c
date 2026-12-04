#ifdef _WIN32
#include "platform/win32/native.h"
#include "platform/paths.h"
#include "platform/platform.h"
/* PNG 解码与保存：WIC 直通 BGRA */
#define COBJMACROS
#include "core/png_image.h"
#include <wincodec.h>
#include <stdlib.h>
#include <string.h>

/* PNG 解码与保存：复用 WIC 工厂 */
static SRWLOCK s_wic_lock = SRWLOCK_INIT;
static IWICImagingFactory *s_wic_factory;
static DWORD s_wic_tid;
static bool s_wic_com;

static IWICImagingFactory *wic_acquire(bool *ephemeral, HRESULT *com_hr) {
    *ephemeral = false;
    *com_hr = E_FAIL;
    DWORD tid = GetCurrentThreadId();
    IWICImagingFactory *factory = NULL;
    AcquireSRWLockExclusive(&s_wic_lock);
    if (s_wic_factory && s_wic_tid == tid) {
        factory = s_wic_factory;
        IWICImagingFactory_AddRef(factory);
        ReleaseSRWLockExclusive(&s_wic_lock);
        return factory;
    }
    bool first = (s_wic_factory == NULL);
    ReleaseSRWLockExclusive(&s_wic_lock);

    HRESULT com = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    if (FAILED(CoCreateInstance(&CLSID_WICImagingFactory, NULL, CLSCTX_INPROC_SERVER,
                                &IID_IWICImagingFactory, (LPVOID *)&factory)) || !factory) {
        if (SUCCEEDED(com)) CoUninitialize();
        return NULL;
    }
    if (first) {
        AcquireSRWLockExclusive(&s_wic_lock);
        if (!s_wic_factory) {
            s_wic_factory = factory;
            s_wic_tid = tid;
            s_wic_com = SUCCEEDED(com);
            IWICImagingFactory_AddRef(factory);
            ReleaseSRWLockExclusive(&s_wic_lock);
            return factory;
        }
        ReleaseSRWLockExclusive(&s_wic_lock);
    }
    *ephemeral = true;
    *com_hr = com;
    return factory;
}

static void wic_release(IWICImagingFactory *factory, bool ephemeral, HRESULT com_hr) {
    if (factory) IWICImagingFactory_Release(factory);
    if (ephemeral && SUCCEEDED(com_hr)) CoUninitialize();
}

void win32_wic_shutdown(void) {
    DWORD tid = GetCurrentThreadId();
    AcquireSRWLockExclusive(&s_wic_lock);
    if (s_wic_factory && s_wic_tid == tid) {
        IWICImagingFactory_Release(s_wic_factory);
        s_wic_factory = NULL;
        s_wic_tid = 0;
        if (s_wic_com) {
            s_wic_com = false;
            CoUninitialize();
        }
    }
    ReleaseSRWLockExclusive(&s_wic_lock);
}

bool win32_wic_decode_png(const wchar_t *path, bool rgba, uint32_t scale_w, uint32_t scale_h,
                          uint8_t **out_pixels, int *out_w, int *out_h) {
    if (!path || !out_pixels || !out_w || !out_h) return false;
    *out_pixels = NULL;
    *out_w = *out_h = 0;
    wchar_t resolved[4096];
    if (!qlcg_path_wide(path, false, resolved, 4096)) return false;

    bool ephemeral = false, ok = false;
    HRESULT com = E_FAIL;
    IWICImagingFactory *factory = wic_acquire(&ephemeral, &com);
    if (!factory) return false;

    IWICBitmapDecoder *decoder = NULL;
    if (SUCCEEDED(IWICImagingFactory_CreateDecoderFromFilename(
            factory, resolved, NULL, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &decoder)) && decoder) {
        IWICBitmapFrameDecode *frame = NULL;
        if (SUCCEEDED(IWICBitmapDecoder_GetFrame(decoder, 0, &frame)) && frame) {
            IWICBitmapScaler *scaler = NULL;
            IWICBitmapSource *source = (IWICBitmapSource *)frame;
            if (scale_w > 0 && scale_h > 0) {
                UINT fw = 0, fh = 0;
                IWICBitmapFrameDecode_GetSize(frame, &fw, &fh);
                if (fw > 0 && fh > 0 &&
                    SUCCEEDED(IWICImagingFactory_CreateBitmapScaler(factory, &scaler)) && scaler &&
                    SUCCEEDED(IWICBitmapScaler_Initialize(scaler, source, scale_w, scale_h,
                                                          WICBitmapInterpolationModeFant))) {
                    source = (IWICBitmapSource *)scaler;
                }
            }
            IWICFormatConverter *conv = NULL;
            if (SUCCEEDED(IWICImagingFactory_CreateFormatConverter(factory, &conv)) && conv) {
                const WICPixelFormatGUID *fmt = rgba ? &GUID_WICPixelFormat32bppRGBA : &GUID_WICPixelFormat32bppBGRA;
                if (SUCCEEDED(IWICFormatConverter_Initialize(
                        conv, source, fmt, WICBitmapDitherTypeNone, NULL, 0.0, WICBitmapPaletteTypeCustom))) {
                    UINT iw = 0, ih = 0;
                    IWICFormatConverter_GetSize(conv, &iw, &ih);
                    if (iw > 0 && ih > 0) {
                        size_t bytes = (size_t)iw * (size_t)ih * 4u;
                        uint8_t *buf = (uint8_t *)malloc(bytes);
                        if (buf && SUCCEEDED(IWICBitmapSource_CopyPixels(
                                (IWICBitmapSource *)conv, NULL, iw * 4u, (UINT)bytes, buf))) {
                            *out_pixels = buf;
                            *out_w = (int)iw;
                            *out_h = (int)ih;
                            ok = true;
                        } else {
                            free(buf);
                        }
                    }
                }
                IWICFormatConverter_Release(conv);
            }
            if (scaler) IWICBitmapScaler_Release(scaler);
            IWICBitmapFrameDecode_Release(frame);
        }
        IWICBitmapDecoder_Release(decoder);
    }
    wic_release(factory, ephemeral, com);
    return ok;
}

bool qlcg_png_load_bgra(const wchar_t *path, uint8_t **pixels, int *w, int *h) {
    return win32_wic_decode_png(path, false, 0, 0, pixels, w, h);
}

bool qlcg_png_save_bgra(const wchar_t *path, const uint8_t *bgra, int w, int h) {
    if (!path || !bgra || w <= 0 || h <= 0) return false;
    wchar_t resolved[4096];
    if (!qlcg_path_wide(path, true, resolved, 4096)) return false;
    path = resolved;
    bool ephemeral = false;
    HRESULT com = E_FAIL;
    IWICImagingFactory *factory = wic_acquire(&ephemeral, &com);
    IWICStream *stream = NULL;
    IWICBitmapEncoder *encoder = NULL;
    IWICBitmapFrameEncode *frame = NULL;
    IPropertyBag2 *props = NULL;
    const UINT stride = (UINT)w * 4u;
    const UINT bytes = stride * (UINT)h;
    bool ok = false;
    if (factory) {
        if (SUCCEEDED(IWICImagingFactory_CreateStream(factory, &stream)) && stream &&
            SUCCEEDED(IWICStream_InitializeFromFilename(stream, path, GENERIC_WRITE)) &&
            SUCCEEDED(IWICImagingFactory_CreateEncoder(factory, &GUID_ContainerFormatPng, NULL, &encoder)) && encoder &&
            SUCCEEDED(IWICBitmapEncoder_Initialize(encoder, (IStream *)stream, WICBitmapEncoderNoCache)) &&
            SUCCEEDED(IWICBitmapEncoder_CreateNewFrame(encoder, &frame, &props)) && frame &&
            SUCCEEDED(IWICBitmapFrameEncode_Initialize(frame, props)) &&
            SUCCEEDED(IWICBitmapFrameEncode_SetSize(frame, (UINT)w, (UINT)h))) {
            WICPixelFormatGUID fmt = GUID_WICPixelFormat32bppBGRA;
            IWICBitmapFrameEncode_SetPixelFormat(frame, &fmt);
            if (SUCCEEDED(IWICBitmapFrameEncode_WritePixels(frame, (UINT)h, stride, bytes,
                                                            (BYTE *)bgra))) {
                IWICBitmapFrameEncode_Commit(frame);
                IWICBitmapEncoder_Commit(encoder);
                ok = true;
            }
        }
    }
    if (props) IPropertyBag2_Release(props);
    if (frame) IWICBitmapFrameEncode_Release(frame);
    if (encoder) IWICBitmapEncoder_Release(encoder);
    if (stream) IWICStream_Release(stream);
    wic_release(factory, ephemeral, com);
    return ok;
}

#endif
