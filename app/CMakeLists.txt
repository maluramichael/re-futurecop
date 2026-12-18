add_executable(futurecop WIN32 main.cpp futurecop.rc)
target_link_libraries(futurecop PRIVATE fcop_engine)
set_target_properties(futurecop PROPERTIES LINK_FLAGS "/SUBSYSTEM:WINDOWS,5.01 /ENTRY:wWinMainCRTStartup")
