/* glyph_modes_probe: the same glyph drawn smoothed and then with one bit per pixel
 * (DWRITE_RENDERING_MODE_ALIASED). DirectWrite's glyph cache did not tell the two apart:
 * the second drawing got the first one's bitmap, eight times too large for its buffer
 * (patch 51). Draws each glyph aliased at a size not used otherwise as the reference, then
 * smoothed and aliased at (almost) the same size, and compares. */
#define COBJMACROS
#define INITGUID
#include <windows.h>
#include <dwrite.h>
#include <stdio.h>
#include <string.h>

static IDWriteFactory *factory;
static IDWriteFontFace *face;

static UINT draw(WCHAR ch, float size, DWRITE_RENDERING_MODE mode, BYTE *out, UINT max, RECT *rc)
{
    DWRITE_TEXTURE_TYPE type = mode == DWRITE_RENDERING_MODE_ALIASED ? DWRITE_TEXTURE_ALIASED_1x1 : DWRITE_TEXTURE_CLEARTYPE_3x1;
    IDWriteGlyphRunAnalysis *analysis;
    DWRITE_GLYPH_RUN run = {0};
    UINT32 cp = ch, bytes;
    UINT16 glyph;
    float advance = 0;

    IDWriteFontFace_GetGlyphIndices(face, &cp, 1, &glyph);
    run.fontFace = face; run.fontEmSize = size; run.glyphCount = 1;
    run.glyphIndices = &glyph; run.glyphAdvances = &advance;
    if (FAILED(IDWriteFactory_CreateGlyphRunAnalysis(factory, &run, 1.0f, NULL, mode, DWRITE_MEASURING_MODE_NATURAL, 0, 0, &analysis))) return 0;
    IDWriteGlyphRunAnalysis_GetAlphaTextureBounds(analysis, type, rc);
    bytes = (rc->right - rc->left) * (rc->bottom - rc->top) * (type == DWRITE_TEXTURE_CLEARTYPE_3x1 ? 3 : 1);
    if (!bytes || bytes > max || FAILED(IDWriteGlyphRunAnalysis_CreateAlphaTexture(analysis, type, rc, out, bytes))) bytes = 0;
    IDWriteGlyphRunAnalysis_Release(analysis);
    return bytes;
}

int main(void)
{
    static BYTE a[1 << 20], b[1 << 20];
    IDWriteGdiInterop *interop;
    IDWriteFont *font;
    LOGFONTW lf = {0};
    int bad = 0, tested = 0;
    WCHAR ch;

    if (FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, &IID_IDWriteFactory, (IUnknown **)&factory))) return 2;
    IDWriteFactory_GetGdiInterop(factory, &interop);
    lf.lfHeight = -20; lstrcpyW(lf.lfFaceName, L"Tahoma");
    if (FAILED(IDWriteGdiInterop_CreateFontFromLOGFONT(interop, &lf, &font)) || FAILED(IDWriteFont_CreateFontFace(font, &face)))
    { printf("no font\n"); return 2; }

    for (ch = 'A'; ch <= 'Z'; ch++)
    {
        RECT ra, rb;
        UINT na = draw(ch, 40.0f, DWRITE_RENDERING_MODE_ALIASED, a, sizeof(a), &ra), nb, i, differ = 0;

        draw(ch, 40.001f, DWRITE_RENDERING_MODE_NATURAL, b, sizeof(b), &rb);
        nb = draw(ch, 40.001f, DWRITE_RENDERING_MODE_ALIASED, b, sizeof(b), &rb);
        if (!na) continue;
        tested++;
        if (na != nb) { bad++; continue; }
        for (i = 0; i < na; i++) if (a[i] != b[i]) differ++;
        if (differ * 20 > na) bad++;
    }
    if (!HeapValidate(GetProcessHeap(), 0, NULL)) { printf("GLYPH MODES: heap damaged\n"); return 1; }
    if (bad || !tested) printf("GLYPH MODES: %d of %d glyphs wrong\n", bad, tested);
    else printf("GLYPH MODES OK (%d glyphs)\n", tested);
    return bad || !tested;
}
