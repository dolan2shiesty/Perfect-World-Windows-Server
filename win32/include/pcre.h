#pragma once
/* Minimal PCRE1 API (pcre_compile/pcre_exec/pcre_free) implemented on PCRE2 */
#ifdef __cplusplus
extern "C" {
#endif
typedef struct pw_pcre pcre;
typedef struct pw_pcre_extra pcre_extra;
#define PCRE_CASELESS        0x00000001
#define PCRE_MULTILINE       0x00000002
#define PCRE_DOTALL          0x00000004
#define PCRE_EXTENDED        0x00000008
#define PCRE_ANCHORED        0x00000010
#define PCRE_UTF8            0x00000800
#define PCRE_NO_UTF8_CHECK   0x00002000
#define PCRE_ERROR_NOMATCH   (-1)
pcre *pcre_compile(const char *pattern, int options, const char **errptr, int *erroffset, const unsigned char *tableptr);
int pcre_exec(const pcre *code, const pcre_extra *extra, const char *subject, int length, int startoffset, int options, int *ovector, int ovecsize);
void pcre_free_pw(void *p);
#define pcre_free pcre_free_pw
#ifdef __cplusplus
}
#endif
