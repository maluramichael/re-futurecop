if(WIN32)
  add_executable(futurecop WIN32 main.cpp internal_menu.cpp internal_menu.h mission.cpp mission.h mission_music.cpp mission_music.h showcase.cpp showcase.h stages.h system.h system_win32.cpp dialog.cpp dialog.h
                 settings_dialog.cpp settings_dialog.h futurecop.rc)
  target_link_libraries(futurecop PRIVATE fcop_engine comctl32 shell32)
  set_target_properties(futurecop PROPERTIES LINK_FLAGS "/SUBSYSTEM:WINDOWS,5.01 /ENTRY:wWinMainCRTStartup")
else()
  add_executable(futurecop main.cpp internal_menu.cpp internal_menu.h mission.cpp mission.h mission_music.cpp mission_music.h showcase.cpp showcase.h stages.h system.h system_sdl.cpp)
  target_link_libraries(futurecop PRIVATE fcop_engine)
endif()

# The routes of the autopilot inside the exe, for -showcase-record (app/stages.h names the same files).
set(index 0)
foreach(route 01_griffith_park 02_zuma_beach 03_la_brea_tar_pits 04_venice_beach 05_hells_gate_prison 06_studio_city
        07_lax_spaceport_1 07_lax_spaceport_2 08_long_beach)
  anvil_embed(futurecop futurecop_route${index} ${CMAKE_SOURCE_DIR}/tests/playthrough/${route}.route)
  math(EXPR index "${index} + 1")
endforeach()
target_compile_definitions(futurecop PRIVATE FUTURECOP_VERSION="${FUTURECOP_VERSION}")

# Developer tool: lists and unpacks a mission file.
add_executable(fcdump fcdump.cpp)
target_link_libraries(fcdump PRIVATE fcop_engine)
if(WIN32)
  set_target_properties(fcdump PROPERTIES LINK_FLAGS "/SUBSYSTEM:CONSOLE,5.01")
endif()
re_reserve_windows_names(futurecop)
