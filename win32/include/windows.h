/* Wrapper around the real <windows.h> (pulled in by e.g. OpenSSL headers).
 * The server must not see WIN32 (client-only code paths) nor the Windows
 * macros whose names collide with identifiers in the server sources. */
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include_next <windows.h>
#include "pw_unwin.h"
