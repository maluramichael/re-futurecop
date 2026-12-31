# Engine library. Dependencies only downwards: flow -> menu -> data -> gfx, sim -> data, platform -> data, gfx and
# the button names of sim. Only platform needs a window.
add_library(fcop_engine STATIC
  core/background.h
  core/os.h
  core/settings.cpp core/settings.h core/sim_math.h
  data/game_data.cpp data/game_data.h
  data/actors.cpp data/actors.h
  data/chunks.h
  data/effects.cpp data/effects.h
  data/font.cpp data/font.h
  data/menu_art.cpp data/menu_art.h
  data/mirror.cpp data/mirror.h
  data/mission_file.cpp data/mission_file.h
  data/model.cpp data/model.h
  data/music.cpp data/music.h
  data/program_text.cpp data/program_text.h
  data/scene.cpp data/scene.h data/scene_mesh.cpp data/scene_parts.h
  data/scripts.cpp data/scripts.h
  data/speech.cpp data/speech.h
  data/terrain.cpp data/terrain.h
  data/wav.h
  flow/flow.cpp flow/flow.h
  flow/save.cpp flow/save.h
  flow/start_log.cpp flow/start_log.h
  gfx/camera.h
  gfx/image.cpp gfx/image.h
  gfx/overlay.h
  hud/hud.cpp hud/hud.h
  menu/menu.cpp menu/menu.h
  platform/bindings.cpp platform/bindings.h
  platform/controls.cpp platform/controls.h
  platform/controls_file.cpp platform/controls_file.h
  platform/film.h
  platform/mixer.cpp platform/mixer.h
  platform/sound.cpp platform/sound.h platform/sound_device.h
  platform/terrain_view.cpp platform/terrain_view.h
  platform/volume.cpp platform/volume.h
  platform/window.cpp platform/window.h
  platform/window_performance.cpp
  sim/autopilot.cpp sim/autopilot.h
  sim/chase_camera.cpp sim/chase_camera.h
  sim/combat.cpp sim/combat.h
  sim/combat_guns.cpp sim/combat_math.h
  sim/combat_heavy.cpp sim/combat_special.cpp
  sim/force_field.cpp sim/force_field.h
  sim/ejection.cpp sim/ejection.h
  sim/gun_view.cpp sim/gun_view.h
  sim/debris.cpp
  sim/effects.cpp sim/effects.h
  sim/limbs.cpp sim/limbs.h
  sim/arcs.cpp sim/arcs.h
  sim/showers.cpp
  sim/aircraft.cpp
  sim/opponent.cpp sim/opponent.h sim/sky_captain.cpp
  sim/enemies.cpp sim/enemies.h sim/enemies_guns.cpp sim/enemies_parts.h sim/enemies_paths.cpp sim/enemy.h
  sim/enemies_popup.cpp sim/enemies_spawn.cpp
  sim/messages.cpp
  sim/movers.cpp sim/movers.h
  sim/player.cpp sim/player.h
  sim/radio.cpp sim/radio.h
  sim/script.cpp sim/script.h
  sim/triggers.cpp sim/triggers.h
  sim/supplies.cpp sim/supplies.h
  sim/world.cpp sim/world.h
)
target_include_directories(fcop_engine PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
# One implementation per platform for what only the system can do.
if(WIN32)
  target_sources(fcop_engine PRIVATE core/os_win32.cpp platform/film_dshow.cpp
                 platform/sound_win32.cpp platform/window_win32.cpp)
  # strmiids, ole32: films through DirectShow. winmm: sound. anvil::win32: gamepad.
  target_link_libraries(fcop_engine PUBLIC anvil::core anvil::win32 d3d9 strmiids ole32 winmm)
else()
  target_sources(fcop_engine PRIVATE core/os_posix.cpp gfx_gl/d3d9.h gfx_gl/gl_device.cpp
                 platform/decoder_ffmpeg.cpp platform/decoder_ffmpeg.h platform/film_ffmpeg.cpp
                 platform/film_sound_ffmpeg.cpp platform/film_sound_ffmpeg.h platform/sound_sdl.cpp
                 platform/window_sdl.cpp)
  target_include_directories(fcop_engine PUBLIC gfx_gl)
  target_link_libraries(fcop_engine PUBLIC anvil::core anvil::sdl)
  if(APPLE)
    target_link_libraries(fcop_engine PUBLIC "-framework OpenGL")
  else()
    find_package(OpenGL REQUIRED)
    target_link_libraries(fcop_engine PUBLIC OpenGL::GL)
  endif()
endif()
