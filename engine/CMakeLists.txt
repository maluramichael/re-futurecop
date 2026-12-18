# Engine library. Dependencies only downwards: flow -> menu -> data -> gfx, platform -> gfx. Only platform needs a
# window.
add_library(fcop_engine STATIC
  core/background.h
  core/settings.cpp core/settings.h
  data/game_data.cpp data/game_data.h
  data/actors.cpp data/actors.h
  data/chunks.h
  data/menu_art.cpp data/menu_art.h
  data/mission_file.cpp data/mission_file.h
  data/model.cpp data/model.h
  data/scene.cpp data/scene.h
  data/terrain.cpp data/terrain.h
  flow/flow.cpp flow/flow.h
  gfx/camera.h
  gfx/image.cpp gfx/image.h
  menu/menu.cpp menu/menu.h
  platform/film.cpp platform/film.h
  platform/sound.cpp platform/sound.h
  platform/terrain_view.cpp platform/terrain_view.h
  platform/window.cpp platform/window.h
)
target_include_directories(fcop_engine PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
# strmiids, ole32: films through DirectShow. winmm: menu sounds.
target_link_libraries(fcop_engine PUBLIC anvil::core d3d9 strmiids ole32 winmm)
