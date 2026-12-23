# re-futurecop-setup.exe: installs game and launcher per user (docs/installer.md). Carries them as RCDATA, no game
# files. Built like the engine (v141_xp, static runtime, subsystem 5.01).
set(payload "2000 RCDATA \"$<TARGET_FILE:futurecop>\"\n2001 RCDATA \"$<TARGET_FILE:futurecop_launcher>\"\n")
string(APPEND payload "2002 RCDATA \"${CMAKE_SOURCE_DIR}/LICENSE\"\n2003 RCDATA \"${CMAKE_SOURCE_DIR}/NOTICE\"\n")
# The launcher draws with the Archivo fonts of anvil, their licence goes with it.
string(APPEND payload "2004 RCDATA \"${anvil_SOURCE_DIR}/third_party/archivo/OFL.txt\"\n")
file(GENERATE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/payload-$<CONFIG>.rc" CONTENT "${payload}")
add_executable(futurecop_setup WIN32 setup.cpp setup_ids.h setup.rc ${CMAKE_SOURCE_DIR}/app/dialog.cpp
               "${CMAKE_CURRENT_BINARY_DIR}/payload-$<CONFIG>.rc")
add_dependencies(futurecop_setup futurecop futurecop_launcher)
target_include_directories(futurecop_setup PRIVATE ${CMAKE_SOURCE_DIR}/app)
target_compile_definitions(futurecop_setup PRIVATE FUTURECOP_VERSION="${FUTURECOP_VERSION}")
target_link_libraries(futurecop_setup PRIVATE fcop_engine comctl32 shell32 ole32)
set_target_properties(futurecop_setup PROPERTIES OUTPUT_NAME re-futurecop-setup
                      LINK_FLAGS "/SUBSYSTEM:WINDOWS,5.01 /ENTRY:wWinMainCRTStartup")
