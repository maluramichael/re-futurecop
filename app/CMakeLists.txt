add_executable(futurecop WIN32 main.cpp mission.cpp mission.h futurecop.rc)
target_link_libraries(futurecop PRIVATE fcop_engine)
set_target_properties(futurecop PROPERTIES LINK_FLAGS "/SUBSYSTEM:WINDOWS,5.01 /ENTRY:wWinMainCRTStartup")

# Developer tool: lists and unpacks a mission file.
add_executable(fcdump fcdump.cpp)
target_link_libraries(fcdump PRIVATE fcop_engine)
set_target_properties(fcdump PROPERTIES LINK_FLAGS "/SUBSYSTEM:CONSOLE,5.01")
