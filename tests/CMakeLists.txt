# futurecop_test.exe [game dir] [filter]: all test cases. Cases with game data (RE_TEST_DATA) run only when the game
# dir holds FCopLAPD/missions/GlblData, otherwise they count as skipped.
add_executable(futurecop_test test_formats.cpp test_game_data.cpp test_menu.cpp test_mission_file.cpp test_model.cpp
  test_picture.cpp test_radio.cpp test_combat.cpp test_effects.cpp test_enemies.cpp test_supplies.cpp test_hud.cpp
  test_sim.cpp test_terrain.cpp
  test_controls_file.cpp test_script.cpp test_precinct.cpp test_sides.cpp test_movers.cpp test_mission.cpp test_mission_end.cpp
  ${CMAKE_SOURCE_DIR}/app/mission.cpp
  ${CMAKE_SOURCE_DIR}/app/mission_music.cpp test_music.cpp
  ${CMAKE_SOURCE_DIR}/app/internal_menu.cpp
  test_settings.cpp test_internal_menu.cpp test_launcher.cpp
  test_fragments.cpp test_opponent.cpp test_showcase.cpp test_broken_files.cpp test_reports.cpp)
target_include_directories(futurecop_test PRIVATE ${CMAKE_SOURCE_DIR}/app)
target_compile_definitions(futurecop_test PRIVATE FUTURECOP_ROUTES="${CMAKE_CURRENT_SOURCE_DIR}/playthrough")
target_compile_definitions(futurecop_test PRIVATE FUTURECOP_SOURCE="${CMAKE_SOURCE_DIR}")
target_link_libraries(futurecop_test PRIVATE fcop_engine futurecop_launcher_model)
# test_picture.cpp, test_internal_menu.cpp and test_launcher.cpp start the programs next to the test: one folder for all of them
# (tools/build.py, the check builds, elsewhere CMAKE_RUNTIME_OUTPUT_DIRECTORY).
add_dependencies(futurecop_test futurecop futurecop_launcher)
re_test_main(futurecop_test FUTURECOP FCopLAPD/missions/GlblData)
if(WIN32)
  target_sources(futurecop_test PRIVATE ${CMAKE_SOURCE_DIR}/app/settings_dialog.cpp ${CMAKE_SOURCE_DIR}/app/dialog.cpp
                 ${CMAKE_SOURCE_DIR}/app/futurecop.rc)
  target_link_libraries(futurecop_test PRIVATE comctl32 shell32)
  add_dependencies(futurecop_test futurecop_setup)
  set_target_properties(futurecop_test PROPERTIES LINK_FLAGS "/SUBSYSTEM:CONSOLE,5.01")
endif()
re_reserve_windows_names(futurecop_test)
