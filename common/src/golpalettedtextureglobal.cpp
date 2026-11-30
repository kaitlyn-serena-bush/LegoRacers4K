#include "golpalettedtexture.h"

// Original object: the shared paletted texture and its initializers, linked just before
// golfontbase in both binaries (LEGORACERS 0x408b00-0x408bd0, GOLDP 0x1001de20).

// GLOBAL: GOLDP 0x10063c50
// GLOBAL: LEGORACERS 0x004c28e0
GolPalettedTexture g_palettedTexture;

// CRT entry thunk: calls the constructor ($E1), then jumps to the atexit setter ($E3).
// SYNTHETIC: LEGORACERS 0x00408b00
// $E4

// SYNTHETIC: GOLDP 0x1001de40
// SYNTHETIC: LEGORACERS 0x00408b30
// $E2

// FUNCTION: GOLDP 0x10004f80
// FUNCTION: LEGORACERS 0x00408b90
void GolPalettedTexture::LoadFromImgFile(GolRenderDevice& p_renderer, GolImgFile* p_source)
{
	GolTexture::LoadFromImgFile(p_renderer, p_source);
}
