/* Store a small decoded overlay with the profile. No dependency on the source file. */
#include "app.h"
#include <wincodec.h>
#include <commdlg.h>
#pragma comment(lib, "windowscodecs.lib")
#pragma comment(lib, "comdlg32.lib")

BOOL Art_Read(const WCHAR *folder, IconData *data)
{
    WCHAR key[MAX_PATH];
    DWORD bytes = sizeof *data;
    LSTATUS result;
    ZeroMemory(data, sizeof *data);
    if (!folder[0] || FAILED(StringCchPrintfW(key, ARRAYSIZE(key), REG_PROFILES L"\\%s", folder))) return FALSE;
    result = RegGetValueW(HKEY_CURRENT_USER, key, L"Art2", RRF_RT_REG_BINARY, NULL, data, &bytes);
    if (result == ERROR_FILE_NOT_FOUND) {
        bytes = 8 + sizeof data->pixels;
        if (RegGetValueW(HKEY_CURRENT_USER, key, L"Art1", RRF_RT_REG_BINARY, NULL, data, &bytes) == ERROR_SUCCESS &&
            bytes == 8 + sizeof data->pixels && data->spec.mode <= 2) {
            memmove(data->pixels, ((BYTE *)data)+8, sizeof data->pixels);
            ZeroMemory(&data->spec.design,sizeof(Design));
            return TRUE;
        }
    }
    if (result != ERROR_SUCCESS || bytes != sizeof *data || data->spec.mode > 3 ||
        (data->spec.mode == 3 && !Design_Valid(&data->spec.design))) {
        ZeroMemory(data, sizeof *data);
        return FALSE;
    }
    return TRUE;
}

BOOL Art_Save(const WCHAR *folder, const IconData *data)
{
    WCHAR key[MAX_PATH];
    if (FAILED(StringCchPrintfW(key, ARRAYSIZE(key), REG_PROFILES L"\\%s", folder))) return FALSE;
    return RegSetKeyValueW(HKEY_CURRENT_USER, key, L"Art2", REG_BINARY, data, sizeof *data) == ERROR_SUCCESS;
}

BOOL Art_Decode(const WCHAR *path, IconData *data)
{
    IWICImagingFactory *factory = NULL;
    IWICBitmapDecoder *decoder = NULL;
    IWICBitmapFrameDecode *frame = NULL;
    IWICBitmapScaler *scaler = NULL;
    IWICFormatConverter *convert = NULL;
    UINT w = 0, h = 0, width, height, y, x, frames, i;
    DWORD buffer[ART_SIDE * ART_SIDE], hash = 2166136261u;
    BOOL ok = FALSE;
    if (FAILED(CoCreateInstance(&CLSID_WICImagingFactory, NULL, CLSCTX_INPROC_SERVER,
                                &IID_IWICImagingFactory, (void **)&factory)) ||
        FAILED(IWICImagingFactory_CreateDecoderFromFilename(factory, path, NULL, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &decoder)) ||
        FAILED(IWICBitmapDecoder_GetFrameCount(decoder, &frames))) goto done;
    for (i = 0; i < min(frames, 64u); ++i) {
        IWICBitmapFrameDecode *candidate = NULL;
        UINT cw, ch;
        if (FAILED(IWICBitmapDecoder_GetFrame(decoder, i, &candidate))) continue;
        if (SUCCEEDED(IWICBitmapFrameDecode_GetSize(candidate, &cw, &ch)) &&
            cw <= 8192 && ch <= 8192 && cw * ch > w * h) {
            if (frame) IWICBitmapFrameDecode_Release(frame);
            frame = candidate;
            w = cw;
            h = ch;
        } else IWICBitmapFrameDecode_Release(candidate);
    }
    if (!frame) goto done;
    width = max(1u, ART_SIDE * w / max(w,h));
    height = max(1u, ART_SIDE * h / max(w,h));
    if (FAILED(IWICImagingFactory_CreateBitmapScaler(factory, &scaler)) ||
        FAILED(IWICBitmapScaler_Initialize(scaler, (IWICBitmapSource *)frame, width, height, WICBitmapInterpolationModeFant)) ||
        FAILED(IWICImagingFactory_CreateFormatConverter(factory, &convert)) ||
        FAILED(IWICFormatConverter_Initialize(convert, (IWICBitmapSource *)scaler, &GUID_WICPixelFormat32bppPBGRA,
                                             WICBitmapDitherTypeNone, NULL, 0, WICBitmapPaletteTypeCustom)) ||
        FAILED(IWICFormatConverter_CopyPixels(convert, NULL, width * 4, sizeof buffer, (BYTE *)buffer))) goto done;
    ZeroMemory(data->pixels, sizeof data->pixels);
    for (y = 0; y < height; ++y)
        for (x = 0; x < width; ++x)
            data->pixels[(y + (ART_SIDE-height)/2)*ART_SIDE + x + (ART_SIDE-width)/2] = buffer[y*width+x];
    for (x = 0; x < ARRAYSIZE(data->pixels); ++x) hash = (hash ^ data->pixels[x]) * 16777619u;
    data->spec.image = hash ? hash : 1;
    data->spec.mode = 2;
    ok = TRUE;
done:
    if (convert) IWICFormatConverter_Release(convert);
    if (scaler) IWICBitmapScaler_Release(scaler);
    if (frame) IWICBitmapFrameDecode_Release(frame);
    if (decoder) IWICBitmapDecoder_Release(decoder);
    if (factory) IWICImagingFactory_Release(factory);
    return ok;
}

BOOL Art_Select(HWND owner, IconData *data)
{
    OPENFILENAMEW ofn = {0};
    WCHAR path[MAX_PATH] = L"";
    ofn.lStructSize = sizeof ofn;
    ofn.hwndOwner = owner;
    ofn.lpstrFilter = L"PNG, JPEG, BMP, ICO\0*.png;*.jpg;*.jpeg;*.bmp;*.ico\0";
    ofn.lpstrFile = path;
    ofn.nMaxFile = ARRAYSIZE(path);
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR | OFN_EXPLORER;
    if (!GetOpenFileNameW(&ofn)) return FALSE;
    if (Art_Decode(path, data)) return TRUE;
    Ui_Message(owner, MB_ICONWARNING, TR(L"Cannot load image. Try a smaller PNG."));
    return FALSE;
}
