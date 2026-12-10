# Native Windows build of the PW server (MSYS2 MinGW-w64 i686).
#
#   build.bat            (recommended, sets up the MSYS2 toolchain)
# or, from a MINGW32 shell:
#   cmake -S . -B build-win32 -G Ninja && cmake --build build-win32
#
# Only Windows: the original Linux Makefiles were removed (see git history).
cmake_minimum_required(VERSION 3.20)
project(PWServer C CXX ASM)

if(NOT WIN32 OR CMAKE_SIZEOF_VOID_P EQUAL 8)
	message(FATAL_ERROR "This CMake build targets 32-bit Windows (MSYS2 MINGW32).")
endif()

if(NOT CMAKE_BUILD_TYPE)
	set(CMAKE_BUILD_TYPE RelWithDebInfo)
endif()

# manager (plain Win32, must not inherit the compat flags below)
add_subdirectory(win32/pwserver)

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
	# __FILE__ (asserts and logs) relative to the source folder: the executables do not carry
	# the path of the machine that built them
	"$<$<COMPILE_LANGUAGE:C,CXX>:-fmacro-prefix-map=${CMAKE_SOURCE_DIR}/=>"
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
# the original Linux Makefiles did.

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

# ====================================================================
#  gs (game server): cgame + cskill + the cnet client libraries
# ====================================================================

# iolib/inc holds symlinks on Linux; recreate it as plain copies
set(IOLIB_INC ${CMAKE_BINARY_DIR}/iolib_inc)
foreach(h gamed/auctionsyslib.h gamed/sysauctionlib.h gdbclient/db_if.h gamed/factionlib.h
          gamed/gsp_if.h gamed/mailsyslib.h gamed/privilege.hxx gamed/sellpointlib.h
          gamed/stocklib.h gamed/webtradesyslib.h gamed/kingelectionsyslib.h gamed/pshopsyslib.h)
	get_filename_component(_n ${h} NAME)
	configure_file(${CNET}/${h} ${IOLIB_INC}/${_n} COPYONLY)
endforeach()
configure_file(${SHARE}/common/glog.h ${IOLIB_INC}/glog.h COPYONLY)

# object library helper (the Linux build extracts the .a files and links
# every object, so object libraries reproduce it exactly)
function(pw_objlib name)
	cmake_parse_arguments(L "STATIC" "" "SOURCES;DEFINES;INCLUDES;OPTIONS" ${ARGN})
	set_source_files_properties(${L_SOURCES} PROPERTIES LANGUAGE CXX)
	if(L_STATIC)
		add_library(${name} STATIC ${L_SOURCES})
	else()
		add_library(${name} OBJECT ${L_SOURCES})
	endif()
	target_include_directories(${name} BEFORE PRIVATE ${PW}/win32/include ${L_INCLUDES})
	target_compile_definitions(${name} PRIVATE ${L_DEFINES})
	if(L_OPTIONS)
		target_compile_options(${name} PRIVATE ${L_OPTIONS})
	endif()
endfunction()

set(GNET_MT_DEFS _GNU_SOURCE _REENTRANT_ _FILE_OFFSET_BITS=64)

# libgsio.a
pw_objlib(gs_gsio SOURCES ${SHARE_SRC} DEFINES ${GNET_MT_DEFS} INCLUDES ${SHARE}/io ${SHARE_INC})

# liblogCli.a
pw_objlib(gs_logcli
	SOURCES ${CNET}/logclient/logclientclient.cpp ${CNET}/logclient/logclienttcpclient.cpp
	        ${CNET}/logclient/state.cxx ${CNET}/logclient/stubs.cxx
	        ${CNET}/logclient/glog.cpp ${CNET}/logclient/log.cpp
	DEFINES ${GNET_MT_DEFS} USE_LOGCLIENT
	INCLUDES ${CNET}/logclient ${SHARE_INC})

# libgsPro2.a
pw_objs(GSPRO_SRC ${CNET}/gamed gsp_if factionlib mailsyslib auctionsyslib stubs state gproviderclient
	gmattr sellpointlib stocklib webtradesyslib sysauctionlib kingelectionsyslib pshopsyslib)
pw_objlib(gs_gspro
	SOURCES ${GSPRO_SRC} ${SHARE}/common/matcher.cpp
	DEFINES ${GNET_MT_DEFS} __USE_SPEC_GAMEDATASEND__ USE_LOGCLIENT
	INCLUDES ${CNET}/gamed ${CNET}/gamed/header ${CNET}/gamed/header/include ${CNET}/gamed/header/include/common ${SHARE_INC})

# libdbCli.a
pw_objs(DBCLI_SRC ${CNET}/gdbclient state stubs db_if gamedbclient)
pw_objlib(gs_dbcli
	SOURCES ${DBCLI_SRC}
	DEFINES ${GNET_MT_DEFS} USE_LOGCLIENT
	INCLUDES ${CNET}/gdbclient ${SHARE_INC})

# libskill.a (sources are GBK encoded)
file(GLOB SKILL_STUBS ${CSKILL}/skills/stubs*.cpp)
pw_objlib(gs_skill
	SOURCES ${CSKILL}/skill/skill.cpp ${CSKILL}/skill/skillwrapper.cpp ${CSKILL}/skill/playerwrapper.cpp
	        ${CSKILL}/skill/skillfilter.cpp ${SKILL_STUBS}
	DEFINES _SKILL_SERVER PW_NO_ICONV_SHIM
	INCLUDES ${CSKILL}/skill ${CGAME}/gs ${CSKILL}/header/include ${CSKILL}/skills
	OPTIONS -finput-charset=GBK)

# cgame common defines (Rules.make)
set(CGAME_DEFS LINUX _DEBUG __THREAD_SPIN_LOCK__ USE_LOGCLIENT _REENTRANT _THREAD_SAFE)
set(CGAME_INC ${CGAME}/include ${CGAME} ${IOLIB_INC} ${CGAME}/libcommon)

# libcommon.a
pw_objs(LIBCOMMON_SRC ${CGAME}/libcommon allocator base64 mtime rwlock strfunc verbose astring crc parse
	spinlock strtok verifyname csection interlocked cmnet timer conf threadpool amemory arandomgen ASSERT)
pw_objlib(gs_libcommon STATIC SOURCES ${LIBCOMMON_SRC} DEFINES ${CGAME_DEFS} INCLUDES ${CGAME_INC})
set(LIBCOMMON_C_SRC ${LIBCOMMON_SRC})
list(FILTER LIBCOMMON_C_SRC INCLUDE REGEX "\\.c$")
set_source_files_properties(${LIBCOMMON_C_SRC} PROPERTIES LANGUAGE C)

# libonline.a
pw_objlib(gs_online STATIC SOURCES ${CGAME}/io/pollio.cpp DEFINES ${CGAME_DEFS} INCLUDES ${CGAME}/io ${CGAME_INC})

# libTrace.a
pw_objs(TRACE_SRC ${CGAME}/collision A3DCollision A3DFuncs A3DGeometry A3DMatrix A3DQuaternion BrushMan
	BrushTree CDBrush ConvexHullData Face HalfSpace NmdChd NmdTree SMTree traceman)
pw_objlib(gs_trace STATIC SOURCES ${TRACE_SRC} DEFINES ${CGAME_DEFS} INCLUDES ${CGAME}/collision ${CGAME_INC})

# gs itself
set(GSD ${CGAME}/gs)
pw_objs(GS_BASE ${GSD}
	playersolochallenge playermnfaction property playerinstancereenter playersanctuarycheck moving_action
	moving_action_env random_maze mapresman playerclock fateringmanager playerfatering staticmap autoteamman
	playertrickbattle playerbattlebase playergiftcard historymanager uniquedataclient player_reincarnation
	playerdailysign playertitle titlemanager touchtrade meridianmanager global_controller gt_award_filter
	playercountrybattle nonpenalty_pvp_filter pk_protected_filter threadusage online_award_filter online_award
	playerforce dpsrankmanager playerfaction wedding_filter teamrelationjob weddingmanager shielduser_filter
	multi_exp_ctrl public_quest invisible_filter playermisc antiwallow playermall pet_filter global_drop
	towerbuild_filter amemobj siegenpc playerbattle petman petdataman mount_filter playerbind duel_filter
	playerduel aiman serverstat aitrigger dbgprt petnpc userlogin aei_filter effect_filter player_pvp
	breath_ctrl cooldown patrol_agent npc_filter gm_player travel_filter playerstall pvplimit_filter
	sitdown_filter invincible_filter worldmanager playertrashbox playerinvade rune_filter skill_filter
	fly_filter potion_filter obj_interface objmanager playertrade guardnpc servicenpc serviceprovider
	playerteam terrain npcgenerator playertemplate playerctrl aipolicy playercmd ainpc npcsession actsession
	aggrolist item_list attack filter_man filter matter item actobject msgqueue substance gimp npc player
	usermsg world netmsg grid object start player_arena_pvp player_arena_pvp_respawn player_single_arena
	global_world_stubs global_manager global_message global_userlogin)
pw_objs(GS_IO ${GSD}/io msgio)
pw_objs(GS_ITEM ${GSD}/item equip_item item_stone item_addon item_potion item_flysword item_tossmatter
	item_townscroll item_rune item_taskdice fashion_item item_skilltome item_effect item_savescroll
	item_mobgen item_petegg item_petfood item_control item_fireworks item_skilltrigger item_dummy item_bugle
	item_bible item_amulet item_dbexp item_opentrash item_elf item_elf_exppill item_elf_equip item_stallcard
	item_skilltrigger2 item_queryotherproperty item_incskillability item_wedding item_sharpener
	item_congregate item_forceticket item_dynskill set_addon item_generalcard generalcard_set_man
	item_generalcard_dice item_soul item_astrolabe item_occuppackage item_fixpositiontransmit)
pw_objs(GS_TEMPLATE ${GSD}/template elementdataman setclassid npcgendata itemdataman el_precinct city_region
	el_region a3dmatrix sevbezier pathman globaldataman extra_drop_table el_randommapinfo)
pw_objs(GS_TASK ${GSD}/task TaskProcess TaskTempl TaskTemplMan TaskServer taskman)
pw_objs(GS_PF ${GSD}/pathfinding CompactSpacePassableOctree GlobalSPMap GlobalWaterAreaMap HalfSpace
	NPCChaseInWaterAgent NPCChaseInWaterPFAgent NPCChaseOnAirAgent NPCChaseOnAirPFAgent NPCChaseOnGroundAgent
	NPCDisperseChaseOnGroundAgent NPCFleeInWaterAgent NPCFleeOnAirAgent NPCFleeOnGroundAgent NPCMoveAgent
	NPCMoveMap NPCRambleInWaterAgent NPCRambleOnAirAgent NPCRambleOnGroundAgent PathFollowing
	SpatialPathFinding WaterAreaMap pathfinding NPCChaseSpatiallyPFAgent PathFinding2D Pf2DBfs
	NPCChaseOnGroundNoBlockAgent CMap)
pw_objs(GS_INSTANCE ${GSD}/instance instance_world_message instance_manager instance_userlogin
	faction_world_message battleground_manager bg_world_message battleground_ctrl faction_world_ctrl
	countrybattle_manager countrybattle_world_message countrybattle_ctrl parallel_world_manager
	trickbattle_manager trickbattle_ctrl countryterritory_manager mnfaction_manager mnfaction_world_message
	mnfaction_ctrl arenabattle_manager arenabattle_world_message arenabattle_ctrl)
pw_objs(GS_AI ${GSD}/ai policy policy_loader)
pw_objs(GS_WALLOW ${GSD}/wallow addiction)
pw_objs(GS_MOBILE ${GSD}/mobile mobile_world_manager mobile_player)

set(GS_ALL ${GS_BASE} ${GS_IO} ${GS_ITEM} ${GS_TEMPLATE} ${GS_TASK} ${GS_PF} ${GS_INSTANCE} ${GS_AI} ${GS_WALLOW} ${GS_MOBILE})
set_source_files_properties(${GS_ALL} PROPERTIES LANGUAGE CXX)
add_executable(gs ${GS_ALL}
	$<TARGET_OBJECTS:gs_gsio> $<TARGET_OBJECTS:gs_logcli> $<TARGET_OBJECTS:gs_gspro>
	$<TARGET_OBJECTS:gs_dbcli> $<TARGET_OBJECTS:gs_skill>)
target_include_directories(gs BEFORE PRIVATE ${PW}/win32/include ${GSD} ${CGAME_INC})
target_compile_definitions(gs PRIVATE ${CGAME_DEFS} VIP)
target_link_libraries(gs PRIVATE gs_libcommon gs_online gs_trace perf pwcompat ssl crypto crypt32 iconv ${PW_SYS_LIBS})
target_link_options(gs PRIVATE ${PW_LINK_FLAGS})

# itemdb.exe: item list (id, stack limit, name) for pwserver's give command
set(ITEMDB_SRC ${PW}/win32/tools/itemdb.cpp ${GSD}/template/elementdataman.cpp)
set_source_files_properties(${ITEMDB_SRC} PROPERTIES LANGUAGE CXX)
add_executable(itemdb ${ITEMDB_SRC})
target_include_directories(itemdb BEFORE PRIVATE ${PW}/win32/include ${GSD} ${CGAME_INC})
target_compile_definitions(itemdb PRIVATE ${CGAME_DEFS})
target_link_libraries(itemdb PRIVATE gs_libcommon pwcompat iconv ${PW_SYS_LIBS})
target_link_options(itemdb PRIVATE ${PW_LINK_FLAGS})

# ====================================================================
#  dist: ready-to-run server folder (build-win32/dist)
# ====================================================================
add_custom_target(dist ALL
	COMMAND ${CMAKE_COMMAND} -DSRC=${PW} -DBIN=${PW_OUT} -DOUT=${CMAKE_BINARY_DIR}/dist -P ${PW}/win32/dist.cmake
	DEPENDS pwserver logservice uniquenamed gamedbd gdeliveryd gfactiond glinkd gs itemdb
	COMMENT "Assembling build-win32/dist"
	VERBATIM)
