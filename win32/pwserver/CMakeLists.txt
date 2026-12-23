# pwserver.exe - server manager + built-in auth. Plain Win32 code: it is added
# before the POSIX-compat flags of the server build, so it does not get them.
add_executable(pwserver main.cpp console.cpp events.cpp players.cpp templates.cpp backup.cpp actions.cpp updater.cpp shutdown.cpp schedule.cpp bans.cpp clans.cpp lang.cpp)
set_target_properties(pwserver PROPERTIES
	CXX_STANDARD 17
	CXX_STANDARD_REQUIRED ON
	RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
target_compile_definitions(pwserver PRIVATE _WIN32_WINNT=0x0601 OPENSSL_API_COMPAT=0x10100000L)
target_compile_options(pwserver PRIVATE -Wall -Wno-unused-function)
target_link_libraries(pwserver PRIVATE sqlite3 crypto z ws2_32 crypt32 psapi)
target_link_options(pwserver PRIVATE -static -static-libgcc -static-libstdc++)
