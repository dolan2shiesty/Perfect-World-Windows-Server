/* Server TUs never see the real Winsock headers (macro/struct clashes):
 * the BSD API comes from pw_winsock.h, implemented in pwcompat.cpp.
 * (OpenSSL's headers include <winsock2.h> only for struct timeval.) */
#include "pw_winsock.h"
