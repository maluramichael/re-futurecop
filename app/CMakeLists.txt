add_executable(futurecop WIN32 main.cpp mission.cpp mission.h dialog.cpp dialog.h settings_dialog.cpp
               settings_dialog.h futurecop.rc)
target_link_libraries(futurecop PRIVATE fcop_engine comctl32 shell32)
set_target_properties(futurecop PROPERTIES LINK_FLAGS "/SUBSYSTEM:WINDOWS,5.01 /ENTRY:wWinMainCRTStartup")

# The settings with a Play button, what the shortcuts of the setup start.
add_executable(futurecop_launcher WIN32 launcher.cpp dialog.cpp dialog.h settings_dialog.cpp settings_dialog.h
               futurecop.rc)
set_target_properties(futurecop_launcher PROPERTIES OUTPUT_NAME re-futurecop-launcher
                      LINK_FLAGS "/SUBSYSTEM:WINDOWS,5.01 /ENTRY:wWinMainCRTStartup")
target_link_libraries(futurecop_launcher PRIVATE fcop_engine comctl32 shell32)

# Developer tool: lists and unpacks a mission file.
add_executable(fcdump fcdump.cpp)
target_link_libraries(fcdump PRIVATE fcop_engine)
set_target_properties(fcdump PROPERTIES LINK_FLAGS "/SUBSYSTEM:CONSOLE,5.01")
