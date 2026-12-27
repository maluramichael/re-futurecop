# futurecop_test.exe [game dir] [filter]: all test cases. Cases with game data (RE_TEST_DATA) run only when the game
# dir holds FCopLAPD/missions/GlblData, otherwise they count as skipped.
add_executable(futurecop_test test_formats.cpp test_game_data.cpp test_menu.cpp test_mission_file.cpp test_model.cpp
  test_picture.cpp test_radio.cpp test_combat.cpp test_effects.cpp test_enemies.cpp test_supplies.cpp
  test_sim.cpp test_terrain.cpp
  test_script.cpp test_precinct.cpp test_sides.cpp test_movers.cpp test_mission.cpp ${CMAKE_SOURCE_DIR}/app/mission.cpp
  test_settings.cpp
  test_opponent.cpp test_showcase.cpp test_broken_files.cpp)
target_include_directories(futurecop_test PRIVATE ${CMAKE_SOURCE_DIR}/app)
target_compile_definitions(futurecop_test PRIVATE FUTURECOP_ROUTES="${CMAKE_CURRENT_SOURCE_DIR}/playthrough")
target_link_libraries(futurecop_test PRIVATE fcop_engine)
# test_picture.cpp starts futurecop.exe next to the test (tools/build.ps1 and the check builds put them together).
add_dependencies(futurecop_test futurecop)
re_test_main(futurecop_test FUTURECOP FCopLAPD/missions/GlblData)
if(WIN32)
  target_sources(futurecop_test PRIVATE ${CMAKE_SOURCE_DIR}/app/settings_dialog.cpp ${CMAKE_SOURCE_DIR}/app/dialog.cpp
                 ${CMAKE_SOURCE_DIR}/app/futurecop.rc)
  target_link_libraries(futurecop_test PRIVATE comctl32 shell32)
  target_sources(futurecop_test PRIVATE test_launcher.cpp)
  target_compile_definitions(futurecop_test PRIVATE FUTURECOP_SOURCE="${CMAKE_SOURCE_DIR}")
  target_link_libraries(futurecop_test PRIVATE futurecop_launcher_model)
  add_dependencies(futurecop_test futurecop_launcher futurecop_setup)
  set_target_properties(futurecop_test PROPERTIES LINK_FLAGS "/SUBSYSTEM:CONSOLE,5.01")
endif()
re_reserve_windows_names(futurecop_test)
