anvil_add_setup(futurecop_setup NAME re-futurecop VERSION ${FUTURECOP_VERSION}
  ENGINE futurecop ENGINE_NAME futurecop.exe
  LAUNCHER futurecop_launcher LAUNCHER_NAME re-futurecop-launcher.exe
  FILES "${CMAKE_SOURCE_DIR}/LICENSE=LICENSE.txt" "${CMAKE_SOURCE_DIR}/NOTICE=NOTICE.txt"
        "${anvil_SOURCE_DIR}/third_party/archivo/OFL.txt=OFL.txt"
  ICON ../app/futurecop.ico SOURCES setup.cpp)
target_link_libraries(futurecop_setup PRIVATE fcop_engine)
