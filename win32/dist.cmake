# Assembles the ready-to-run server folder:  cmake -DSRC=.. -DBIN=.. -DOUT=.. -P dist.cmake
#
#   OUT/pwserver.exe          manager (run this)
#   OUT/bin/*.exe             daemons
#   OUT/templates/<daemon>/   pristine configs/data the manager copies into run/
foreach(v SRC BIN OUT)
	if(NOT DEFINED ${v})
		message(FATAL_ERROR "dist.cmake: ${v} not set")
	endif()
endforeach()

file(MAKE_DIRECTORY ${OUT}/bin ${OUT}/templates)
file(COPY ${BIN}/pwserver.exe DESTINATION ${OUT})
foreach(exe logservice uniquenamed gamedbd gdeliveryd gfactiond glinkd gs itemdb)
	if(EXISTS ${BIN}/${exe}.exe)
		file(COPY ${BIN}/${exe}.exe DESTINATION ${OUT}/bin)
	endif()
endforeach()

set(C ${SRC}/cnet)
function(tpl name)
	file(MAKE_DIRECTORY ${OUT}/templates/${name})
	foreach(f ${ARGN})
		file(COPY ${f} DESTINATION ${OUT}/templates/${name})
	endforeach()
endfunction()

tpl(logservice  ${C}/logservice/logservice.conf)
tpl(uniquenamed ${C}/uniquenamed/gamesys.conf)
tpl(gamedbd     ${C}/gamedbd/gamesys.conf ${C}/gamedbd/serverlist.sev ${C}/gamedbd/clsconfig
                ${C}/gamedbd/forbidpolicy.conf ${C}/gamedbd/cashstat.conf)
tpl(gdeliveryd  ${C}/gdeliveryd/gamesys.conf ${C}/gdeliveryd/domain.sev ${C}/gdeliveryd/domain2.sev
                ${C}/gdeliveryd/filters ${C}/gdeliveryd/uniquebattlekey.conf
                ${C}/gdeliveryd/auctionid.txt ${C}/gdeliveryd/menuid.txt)
tpl(gfactiond   ${C}/gfaction/gamesys.conf ${C}/gfaction/filters)
tpl(glinkd      ${C}/glinkd/gamesys.conf)
tpl(gamed       ${SRC}/cgame/gs/gs.conf ${SRC}/cgame/gs/gmserver.conf ${SRC}/cgame/gs/gsalias.conf
                ${SRC}/cgame/gs/ptemplate.conf ${SRC}/cgame/gs/rare_item.conf)
# win32/templates/<daemon>/: the configs of the live server (newer than
# the ones in cnet/: SHADOW/FAIRY classes, home/foundryformulas tables ...),
# laid over the defaults above
file(GLOB overlay LIST_DIRECTORIES true ${SRC}/win32/templates/*)
foreach(d ${overlay})
	if(IS_DIRECTORY ${d})
		get_filename_component(n ${d} NAME)
		file(GLOB files ${d}/*)
		file(COPY ${files} DESTINATION ${OUT}/templates/${n})
	endif()
endforeach()
file(COPY ${SRC}/win32/LEIA-ME.txt ${SRC}/win32/README-en.txt ${SRC}/win32/README-zh.txt DESTINATION ${OUT})
file(COPY ${SRC}/LICENSE DESTINATION ${OUT})
message(STATUS "dist: ${OUT}")
