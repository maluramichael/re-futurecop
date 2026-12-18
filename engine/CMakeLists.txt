# Engine library. Dependencies only downwards: platform -> gfx, data -> core. data and gfx need no window.
add_library(fcop_engine STATIC
  core/background.h
  data/game_data.cpp data/game_data.h
  data/mission_file.cpp data/mission_file.h
  gfx/image.cpp gfx/image.h
  platform/window.cpp platform/window.h
)
target_include_directories(fcop_engine PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(fcop_engine PUBLIC anvil::core d3d9)
