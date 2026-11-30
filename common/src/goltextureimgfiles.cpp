#include "golbmpfile.h"
#include "goltgafile.h"

// GLOBAL: GOLDP 0x10064280
// GLOBAL: LEGORACERS 0x004c2f10
GolBmpFile g_textureBmpFile;

// $E4 is the CRT entry thunk (constructor $E1, then atexit setter $E3); $E2 is the atexit
// destructor stub. Stock reccmp pairs a $E name in address order across all objects, so
// LEGORACERS names every earlier $E2, $E4 and $E11 too (gdbpartvertexpool, golpalettedtextureglobal,
// directmusicstream, drivecontroller, racerphysics, racer, racestate, staticnullsoundinstance).
// SYNTHETIC: LEGORACERS 0x0040a820
// $E4

// SYNTHETIC: GOLDP 0x1001f190
// SYNTHETIC: LEGORACERS 0x0040a850
// $E2

// GLOBAL: GOLDP 0x10063ca0
// GLOBAL: LEGORACERS 0x004c2930
GolTgaFile g_textureTgaFile;

// g_textureTgaFile's atexit destructor stub. GOLDP also names gold3dtexture's earlier $E7.

// SYNTHETIC: GOLDP 0x1001f1c0
// SYNTHETIC: LEGORACERS 0x0040a890
// $E7
