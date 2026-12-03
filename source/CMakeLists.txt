cmake_minimum_required(VERSION 3.20)
project(CourseTetris VERSION 0.4.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

function(tetris_warnings target)
  if(MSVC)
    target_compile_options(${target} PRIVATE /W4 /utf-8)
  else()
    target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
  endif()
endfunction()

add_library(tetris_core
  src/board.cc
  src/game.cc
  src/piece_bag.cc
  src/session.cc
  src/tetromino.cc)
target_include_directories(tetris_core PUBLIC include)
tetris_warnings(tetris_core)

add_executable(tetris_core_demo src/core_demo.cc)
target_link_libraries(tetris_core_demo PRIVATE tetris_core)
tetris_warnings(tetris_core_demo)

if(WIN32)
  add_library(tetris_score_storage src/score_storage.cc)
  target_include_directories(tetris_score_storage PUBLIC include)
  tetris_warnings(tetris_score_storage)

  add_executable(course_tetris src/console_main.cc)
  target_link_libraries(course_tetris PRIVATE tetris_core tetris_score_storage)
  tetris_warnings(course_tetris)

  option(COURSETETRIS_BUILD_GUI "Build the Qt Widgets graphical application" ON)
  if(COURSETETRIS_BUILD_GUI)
    find_package(Qt6 REQUIRED COMPONENTS Widgets)
    qt_add_executable(course_tetris_gui WIN32
      src/gui_main.cc src/gui_settings.cc src/gui_view.cc
      ui/game_window.ui ui/settings_dialog.ui ui/seed_dialog.ui)
    set_target_properties(course_tetris_gui PROPERTIES
      AUTOUIC ON
      AUTOUIC_SEARCH_PATHS "${CMAKE_CURRENT_SOURCE_DIR}/ui")
    target_link_libraries(course_tetris_gui PRIVATE
      tetris_core tetris_score_storage Qt6::Widgets)
    tetris_warnings(course_tetris_gui)
  endif()
endif()

include(CTest)
if(BUILD_TESTING)
  add_executable(tetris_core_tests tests/core_tests.cc)
  target_link_libraries(tetris_core_tests PRIVATE tetris_core)
  tetris_warnings(tetris_core_tests)
  foreach(case_name IN ITEMS
      shapes rotations boundaries collisions movement rotation_rejection
      lock_atomic clear_none clear_single clear_consecutive
      clear_separated_top clear_all drop_distance)
    add_test(NAME core.${case_name} COMMAND tetris_core_tests ${case_name})
  endforeach()
  foreach(case_name IN ITEMS
      start drop_and_lock hard_drop level_transition line_scores drop_interval
      spawn_blocked piece_bag options)
    add_test(NAME game.${case_name} COMMAND tetris_core_tests game_${case_name})
  endforeach()
  foreach(case_name IN ITEMS
      pause combined_drop hard_drop restart_exit result options seeded_game)
    add_test(NAME session.${case_name}
      COMMAND tetris_core_tests session_${case_name})
  endforeach()

  if(WIN32)
    add_executable(tetris_score_tests tests/score_tests.cc)
    target_link_libraries(tetris_score_tests PRIVATE tetris_score_storage)
    tetris_warnings(tetris_score_tests)
    foreach(case_name IN ITEMS
        load update replace_failure concurrent_update invalid_directory)
      add_test(NAME score.${case_name} COMMAND tetris_score_tests ${case_name})
    endforeach()
  endif()
endif()
