#include "golbmpfile.h"
#include "goltgafile.h"

// GolDP defines the same two readers in the same order (GOLDP 0x10064280 / 0x10063ca0,
// initializers at GOLDP 0x1001f170 between golfontbase and goltiledtexture); there they
// stay in golimage.cpp for now because GolDP's compiler merged the $E helpers.

// GLOBAL: LEGORACERS 0x004c2f10
GolBmpFile g_textureBmpFile;

// GLOBAL: LEGORACERS 0x004c2930
GolTgaFile g_textureTgaFile;
