#pragma once
#include <sys/types.h>
struct passwd { char *pw_name; char *pw_passwd; int pw_uid; int pw_gid; char *pw_gecos; char *pw_dir; char *pw_shell; };
#ifdef __cplusplus
extern "C" {
#endif
struct passwd *getpwnam(const char *name);
struct passwd *getpwuid(int uid);
#ifdef __cplusplus
}
#endif
