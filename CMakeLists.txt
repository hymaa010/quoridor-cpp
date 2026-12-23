cmake_minimum_required(VERSION 3.16)
project(Quoridor CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release)
endif()
find_package(Qt6 REQUIRED COMPONENTS Widgets)
find_package(Threads REQUIRED)

file(GLOB CORE CONFIGURE_DEPENDS src/rules/*.cpp src/ai/*.cpp)
add_library(core ${CORE})
target_include_directories(core PUBLIC src)

add_executable(quoridor src/main.cpp src/gui/MainWindow.cpp src/gui/BoardWidget.cpp src/gui/GameController.cpp)
set_target_properties(quoridor PROPERTIES AUTOMOC ON)
target_link_libraries(quoridor PRIVATE core Qt6::Widgets)

add_executable(experiments src/experiments/main.cpp)
target_link_libraries(experiments PRIVATE core Threads::Threads)

enable_testing()
add_executable(test_rules tests/test_rules.cpp)
target_link_libraries(test_rules PRIVATE core)
add_test(NAME rules COMMAND test_rules)

add_executable(test_gui tests/test_gui.cpp)
target_link_libraries(test_gui PRIVATE core)
add_test(NAME gui COMMAND test_gui)

add_executable(test_ai tests/test_ai.cpp)
target_link_libraries(test_ai PRIVATE core)
add_test(NAME ai COMMAND test_ai)

add_executable(test_search tests/test_search.cpp)
target_link_libraries(test_search PRIVATE core)
add_test(NAME search COMMAND test_search)

add_executable(test_search_optimizations tests/test_search_optimizations.cpp)
target_link_libraries(test_search_optimizations PRIVATE core)
add_test(NAME search_optimizations COMMAND test_search_optimizations)
