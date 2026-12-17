// Languages of pwserver (server.properties "language"): Portuguese is the one in
// the sources; lang.cpp has the same texts in English and Chinese.
#pragma once
#include <string>

enum { LANG_PT, LANG_EN, LANG_ZH };

// "pt-br", "en" or "zh"; false = unknown (Portuguese is used). Call it once,
// at start-up, before the other threads exist
bool set_language(const std::string &code);
int language();
const char *language_code();

// the text in the current language. logf / INFO / WARN / ERR already translate
// their format, so only the other texts need it
const char *T(const char *pt);
