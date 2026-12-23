/* The build's date stamp. Nothing reads it. It sits in .BINARY, the section mwld gives a raw file on its
 * command line, so the original was probably a file the build script wrote, not source.
 * A mod can set its own with configure.py --build-date. */
#include "types.h"
#ifdef USE_CUSTOM_BUILD_DATE
#include "custom_build_date.h" // written by configure.py
#endif

#pragma section R ".BINARY"
#ifdef USE_CUSTOM_BUILD_DATE
DECL_SECT(".BINARY") const char buildDate[] = CUSTOM_BUILD_DATE;
#elif VERSION >= VERSION_EU
DECL_SECT(".BINARY") const char buildDate[] = "Ver.05/09/23-17:32:56";
#elif VERSION >= VERSION_US
DECL_SECT(".BINARY") const char buildDate[] = "Ver.05/07/23-11:48:04";
#elif VERSION < VERSION_JP
DECL_SECT(".BINARY") const char buildDate[] = LANG_US_JP("Ver.05/06/07-21:39:14", "Ver.05/06/07-22:12:40");
#else
DECL_SECT(".BINARY") const char buildDate[] = "Ver.05/06/22-22:33:07";
#endif
