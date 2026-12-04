# disco-murloc: bots to test dungeons and fights alone. A test tool: off by default, never built into the live server.
option(BUILD_MURLOC_BOTS "Build the MurlocBots test module" 0)
if(NOT BUILD_MURLOC_BOTS)
  return()
endif()

add_library(murloc-bots STATIC
  MurlocBots.cpp
  MurlocBotsCombat.cpp
  MurlocBotsSetup.cpp
  MurlocBotsFormation.cpp)
target_link_libraries(murloc-bots
  PRIVATE
    trinity-core-interface
  PUBLIC
    game-interface)

trinity_add_module(murloc-bots AddSC_murloc_bots
  CONFIGS
    ${CMAKE_CURRENT_SOURCE_DIR}/conf/murloc_bots.conf.dist)
