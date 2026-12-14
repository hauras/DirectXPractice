#include "Graphics/TextRenderer.h"
#include "Graphics/SpriteRenderer.h"
#include <algorithm>
#pragma comment(lib, "gdi32.lib")

bool TextRenderer::Prepare(ID3D11Device* device, const std::wstring& text)
{
    if (text.empty() || text.size() > 512)
        return false;

    const int length = static_cast<int>(text.size());
    advances.resize(length);
    HDC dc = CreateCompatibleDC(nullptr);
    if (!dc)
        return false;
    HFONT font = CreateFontW(-28, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY,
        DEFAULT_PITCH, L"Malgun Gothic");
    HGDIOBJ oldFont = font ? SelectObject(dc, font) : nullptr;
    SIZE size{};
    bool ok = oldFont && GetTextExtentExPointW(dc, text.c_str(), length, INT_MAX,
                                               nullptr, advances.data(), &size);
    const int width = size.cx + 4;
    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = width;
    info.bmiHeader.biHeight = -Height;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    void* bits = nullptr;
    HBITMAP bitmap = ok ? CreateDIBSection(dc, &info, DIB_RGB_COLORS, &bits, nullptr, 0) : nullptr;
    HGDIOBJ oldBitmap = bitmap ? SelectObject(dc, bitmap) : nullptr;
    ok = false;
    if (oldBitmap && bits)
    {
        SetTextColor(dc, RGB(255,255,255));
        SetBkColor(dc, RGB(0,0,0));
        RECT bounds{0, 0, width, Height};
        if (ExtTextOutW(dc, 2, (Height-size.cy)/2, ETO_OPAQUE, &bounds, text.c_str(), length, nullptr)
            && GdiFlush())
        {
            // 흑백 글자의 밝기를 알파로 사용한다.
            auto* pixels = static_cast<BYTE*>(bits);
            for (int i = 0; i < width * Height * 4; i += 4)
            {
                pixels[i+3] = pixels[i];
                pixels[i] = pixels[i+1] = pixels[i+2] = 255;
            }
            ok = texture.LoadRGBA(device, width, Height, pixels);
        }
    }
    if (oldBitmap) SelectObject(dc, oldBitmap);
    if (oldFont) SelectObject(dc, oldFont);
    if (bitmap) DeleteObject(bitmap);
    if (font) DeleteObject(font);
    DeleteDC(dc);
    return ok;
}

void TextRenderer::Draw(SpriteRenderer& renderer, float x, float y, float scale,
                        std::size_t visible, float opacity) const
{
    if (!visible || !Width())
        return;
    const float w = visible >= advances.size() ? Width() : advances[visible-1] + 2.f;
    SpriteTint tint;
    tint.opacity = opacity;
    renderer.Draw(texture, x, y, w*scale, Height*scale, false, {0,0,w/Width(),1}, 0, tint);
}
