# re-futurecop-launcher, on every system: the launcher of anvil with the controls of this game. What the game adds is a
# library, so that the tests have it.
add_library(futurecop_launcher_model STATIC futurecop_launcher.cpp futurecop_launcher.h)
target_include_directories(futurecop_launcher_model PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(futurecop_launcher_model PRIVATE FUTURECOP_VERSION="${FUTURECOP_VERSION}")
target_link_libraries(futurecop_launcher_model PUBLIC anvil::launcher_ui fcop_engine)
anvil_embed(futurecop_launcher_model futurecop_title art/title.png)
anvil_embed(futurecop_launcher_model futurecop_lettering art/lettering.png)
anvil_embed(futurecop_launcher_model futurecop_spine art/spine.png)
anvil_embed(futurecop_launcher_model futurecop_icon art/icon.png)

# The settings with a Play button, what the shortcuts of the setup start.
add_executable(futurecop_launcher WIN32 main.cpp launcher.rc)
set_target_properties(futurecop_launcher PROPERTIES OUTPUT_NAME re-futurecop-launcher)
target_link_libraries(futurecop_launcher PRIVATE futurecop_launcher_model)
if(WIN32 AND NOT RE_CHECK)
  target_link_options(futurecop_launcher PRIVATE /SUBSYSTEM:WINDOWS,5.01)
endif()
