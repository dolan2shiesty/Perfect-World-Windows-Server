# Native Windows build of the PW server (MSYS2 MinGW-w64 i686).
#
#   build.bat            (recommended, sets up the MSYS2 toolchain)
# or, from a MINGW32 shell:
#   cmake -S . -B build-win32 -G Ninja && cmake --build build-win32
#
# The original Linux Makefiles are untouched and still work on Linux.
cmake_minimum_required(VERSION 3.20)
project(PWServer C CXX ASM)

if(NOT WIN32 OR CMAKE_SIZEOF_VOID_P EQUAL 8)
	message(FATAL_ERROR "This CMake build targets 32-bit Windows (MSYS2 MINGW32). On Linux use the original Makefiles.")
endif()

if(NOT CMAKE_BUILD_TYPE)
	set(CMAKE_BUILD_TYPE RelWithDebInfo)
endif()

set(PW ${CMAKE_CURRENT_SOURCE_DIR})
set(SHARE ${PW}/share)
set(CNET ${PW}/cnet)
set(CGAME ${PW}/cgame)
set(CSKILL ${PW}/cskill)
set(PW_OUT ${CMAKE_BINARY_DIR}/bin)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${PW_OUT})

# ---------------------------------------------------------------- flags
set(PW_COMMON_FLAGS
	-include ${PW}/win32/compat/pwcompat.h
	-UWIN32
	-w -fpermissive -fno-strict-aliasing -fwrapv -fno-delete-null-pointer-checks
	-Wno-write-strings -fno-omit-frame-pointer
)
set(CMAKE_CXX_FLAGS_RELWITHDEBINFO "-O1 -g")
set(CMAKE_C_FLAGS_RELWITHDEBINFO "-O1 -g")
set(CMAKE_CXX_FLAGS_DEBUG "-O0 -g")
set(CMAKE_CXX_FLAGS_RELEASE "-O2")
set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_EXTENSIONS ON)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_compile_options(
	"$<$<COMPILE_LANGUAGE:C,CXX>:${PW_COMMON_FLAGS}>"
	"$<$<COMPILE_LANGUAGE:CXX>:-Wno-narrowing>"
)
add_compile_definitions(__USER__="pwserver")

# static runtime so the executables only need system DLLs
set(PW_LINK_FLAGS -static -static-libgcc -static-libstdc++ -Wl,--large-address-aware -Wl,--stack,8388608)
set(PW_SYS_LIBS ws2_32 iphlpapi mswsock psapi winmm)

# ---------------------------------------------------------------- compat
add_library(pwcompat STATIC
	win32/compat/pwcompat.cpp
	win32/compat/pwcompat_extra.cpp
)
target_compile_definitions(pwcompat PRIVATE PCRE2_STATIC)
target_link_libraries(pwcompat PUBLIC pcre2-8 iconv ${PW_SYS_LIBS})

# ---------------------------------------------------------------- perf (asm)
find_package(Python3 REQUIRED COMPONENTS Interpreter)
set(PERF_ASM md5 sha1 rc4 mppc256 base64 crc32 aes bf)
set(PERF_OBJS)
foreach(a ${PERF_ASM})
	set(_s ${SHARE}/perf/i386/${a}.s)
	set(_c ${CMAKE_BINARY_DIR}/perf/${a}.s)
	set(_o ${CMAKE_BINARY_DIR}/perf/${a}.o)
	add_custom_command(OUTPUT ${_o}
		COMMAND ${CMAKE_COMMAND} -E make_directory ${CMAKE_BINARY_DIR}/perf
		COMMAND ${Python3_EXECUTABLE} ${PW}/win32/tools/elf2coff_asm.py ${_s} ${_c}
		COMMAND ${CMAKE_ASM_COMPILER} -c ${_c} -o ${_o}.raw
		COMMAND ${CMAKE_OBJCOPY} --prefix-symbols=_ ${_o}.raw ${_o}
		DEPENDS ${_s} ${PW}/win32/tools/elf2coff_asm.py
		COMMENT "perf: ${a}.s")
	list(APPEND PERF_OBJS ${_o})
endforeach()
add_library(perf STATIC ${PERF_OBJS})
set_target_properties(perf PROPERTIES LINKER_LANGUAGE C)

# ---------------------------------------------------------------- share (GNET io)
set(SHARE_SRC
	${SHARE}/io/pollio.cpp ${SHARE}/io/protocol.cpp ${SHARE}/io/security.cpp
	${SHARE}/io/rpc.cpp ${SHARE}/io/proxyrpc.cpp
	${SHARE}/common/thread.cpp ${SHARE}/common/conf.cpp ${SHARE}/common/timer.cpp
	${SHARE}/common/itimer.cpp ${SHARE}/common/octets.cpp
)
set(SHARE_INC
	${SHARE} ${SHARE}/io ${SHARE}/common ${SHARE}/perf ${SHARE}/rpc
	${CNET} ${CNET}/inl ${CNET}/rpcdata ${CNET}/include ${PW}/iolib/inc
)

# NOTE: share sources are compiled into every daemon with that daemon's
# defines (USE_HASH_MAP, _REENTRANT_ ... change class layouts), exactly like
# the Linux Makefiles do.

set(LOG_SRC
	${CNET}/logclient/logclientclient.cpp ${CNET}/logclient/logclienttcpclient.cpp
	${CNET}/logclient/log.cpp ${CNET}/logclient/glog.cpp
	${CNET}/logclient/stubs.cxx ${CNET}/logclient/state.cxx
)
set_source_files_properties(${LOG_SRC} PROPERTIES LANGUAGE CXX)

# pw_daemon(<name> <dir> SINGLE|MULTI SOURCES ... DEFINES ... INCLUDES ... LIBS ...)
function(pw_daemon name dir mt)
	cmake_parse_arguments(D "NOLOG" "" "SOURCES;DEFINES;INCLUDES;LIBS" ${ARGN})
	set_source_files_properties(${D_SOURCES} PROPERTIES LANGUAGE CXX)
	if(D_NOLOG)
		add_executable(${name} ${D_SOURCES} ${SHARE_SRC})
	else()
		add_executable(${name} ${D_SOURCES} ${SHARE_SRC} ${LOG_SRC})
	endif()
	if(mt STREQUAL "MULTI")
		target_compile_definitions(${name} PRIVATE _REENTRANT_)
	endif()
	target_include_directories(${name} BEFORE PRIVATE ${PW}/win32/include ${dir} ${SHARE_INC} ${CNET}/logclient ${D_INCLUDES})
	target_compile_definitions(${name} PRIVATE _GNU_SOURCE _FILE_OFFSET_BITS=64 ${D_DEFINES})
	if(NOT D_NOLOG)
		target_compile_definitions(${name} PRIVATE USE_LOGCLIENT)
	endif()
	target_link_libraries(${name} PRIVATE perf)
	target_link_libraries(${name} PRIVATE ${D_LIBS} pwcompat iconv ${PW_SYS_LIBS})
	target_link_options(${name} PRIVATE ${PW_LINK_FLAGS})
endfunction()

macro(pw_objs var dir)
	set(${var})
	foreach(o ${ARGN})
		if(EXISTS ${dir}/${o}.cpp)
			list(APPEND ${var} ${dir}/${o}.cpp)
		elseif(EXISTS ${dir}/${o}.cxx)
			list(APPEND ${var} ${dir}/${o}.cxx)
		elseif(EXISTS ${dir}/${o}.cc)
			list(APPEND ${var} ${dir}/${o}.cc)
		elseif(EXISTS ${dir}/${o}.c)
			list(APPEND ${var} ${dir}/${o}.c)
		else()
			message(FATAL_ERROR "source for ${dir}/${o} not found")
		endif()
	endforeach()
endmacro()

# ---------------------------------------------------------------- glinkd
pw_objs(GLINKD_SRC ${CNET}/glinkd gfactionclient glinkd stubs state gproviderserver gdeliveryclient glinkserver oog)
pw_daemon(glinkd ${CNET}/glinkd SINGLE
	SOURCES ${GLINKD_SRC}
	DEFINES USE_HASH_MAP NORMAL_NEW
	INCLUDES ${CNET}/log_inl)

# ---------------------------------------------------------------- gdeliveryd
pw_objs(GDELIVERYD_SRC ${CNET}/gdeliveryd
	trade mailbox postoffice auctionmarket serverattr pshopmarket
	arenabattleman waitqueue solochallengerank cdsmnfbattleman cdcmnfbattleman mappasswd
	factionresourcebattleman tankbattlemanager uniquedataserver autoteamman playerprofileman
	gdeliverytool kingelection namemanager crosssystem centraldeliveryserver centraldeliveryclient
	disabled_system globalcontrol playerlogin_re discountman friendextinfomanager forcemanager
	snsmanager snsclient gametalkclient gametalkmanager factionfortressmanager sysauctionmanager
	cert webtrademarket gwebtradeclient rewardmanager refspreadcode referencemanager gamemaster
	domaindaemon billingagent stockexchange maptaskdata playerlogin countrybattleman domaindataman
	battlemanager chatroom groledbclient gmrestartserver gfactionclient gamedbclient gdeliveryd
	stubs state uniquenameclient ganticheatclient gproviderserver gauthclient gdeliveryserver map)
pw_daemon(gdeliveryd ${CNET}/gdeliveryd SINGLE
	SOURCES ${GDELIVERYD_SRC} ${SHARE}/common/matcher.cpp
	DEFINES USE_HASH_MAP
	INCLUDES ${CNET}/log_inl
	LIBS ssl crypto crypt32)

# ---------------------------------------------------------------- gamedbd
pw_objs(GAMEDBD_SRC ${CNET}/gamedbd
	tinyxml2 abstractplayers forbidpolicy utilfunction domaincmd transman tranlog selldataimage
	mergedb2 mergedb accessdb gamedbmanager gamedbd stubs state gamedbserver)
pw_daemon(gamedbd ${CNET}/gamedbd MULTI
	SOURCES ${GAMEDBD_SRC} ${SHARE}/storage/storagetool.cpp ${SHARE}/storage/storage.cpp
	DEFINES USE_DB USE_WDB MPPC_4WAY USE_TRANSACTION
	INCLUDES ${SHARE}/storage
	LIBS ssl crypto crypt32)

# ---------------------------------------------------------------- uniquenamed
pw_objs(UNIQUENAMED_SRC ${CNET}/uniquenamed accessdb uniquenamed stubs state uniquenameserver)
pw_daemon(uniquenamed ${CNET}/uniquenamed MULTI
	SOURCES ${UNIQUENAMED_SRC} ${SHARE}/storage/storagetool.cpp ${SHARE}/storage/storage.cpp
	DEFINES USE_WDB MPPC_4WAY USE_TRANSACTION
	INCLUDES ${SHARE}/storage)

# ---------------------------------------------------------------- gfactiond
pw_objs(GFACTIOND_SRC ${CNET}/gfaction
	settings gfs_io operations/privilege operations/operation operations/operwrapper factiondb
	gfaction stubs state uniquenameclient gfactiondbclient gproviderserver gfactionserver)
pw_daemon(gfactiond ${CNET}/gfaction SINGLE
	SOURCES ${GFACTIOND_SRC} ${SHARE}/common/matcher.cpp
	DEFINES USE_HASH_MAP
	INCLUDES ${CNET}/gfaction/operations ${CNET}/log_inl)

# ---------------------------------------------------------------- logservice
pw_objs(LOGSERVICE_SRC ${CNET}/logservice logdispatch logservice stubs state logservicetcpserver logserviceserver)
pw_daemon(logservice ${CNET}/logservice MULTI NOLOG
	SOURCES ${LOGSERVICE_SRC})
