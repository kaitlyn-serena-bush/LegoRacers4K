#include "core/gol.h"
#include "core/goldpexport.h"
#include "device/adapter.h"
#include "golerror.h"
#include "types.h"

#include <windows.h>

// GLOBAL: GOLDP 0x10063148
GolDPExport* g_golDPExport;

// FUNCTION: GOLDP 0x10006ff0
GolExport* GolEntry(GolImport* p_import)
{
	SetGolImport(p_import);
	g_fatalErrorMessage = p_import->m_fatalErrorMessage;
	g_golDPExport = new GolDPExport;
	return g_golDPExport;
}

// FUNCTION: GOLDP 0x100070b0
void GolExit()
{
	if (g_golDPExport) {
		delete g_golDPExport;
	}

	g_golDPExport = NULL;
}

// DllMain (0x100502e3) is not defined here: the original links the default DllMain of
// LIBCMT (dllmain.obj, built /O1), which is why it sits among the CRT functions.
// (SYNTHETIC, not LIBRARY: it stays a scored function in the report.)

// SYNTHETIC: GOLDP 0x100502e3
// _DllMain@12
