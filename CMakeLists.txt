cmake_minimum_required(VERSION 3.16)
project(PhysicsSimulator CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

# ---------------------------------------------------------------------------
# 1. Custom thermal-physics engines (no external dependencies):
#    gas.cpp = time-stepped hard disks, edmd.cpp = exact event-driven hard disks
add_library(thermal STATIC thermal/gas.cpp thermal/edmd.cpp)
target_include_directories(thermal PUBLIC thermal)

# 2. Headless experiment runner -> data/*.csv  (only needs a C++17 compiler)
add_executable(thermal_experiments thermal/experiments.cpp)
target_link_libraries(thermal_experiments PRIVATE thermal)

# 3. Self-checks for the event-driven engine:  ctest --test-dir build
enable_testing()
add_executable(edmd_test thermal/edmd_test.cpp)
target_link_libraries(edmd_test PRIVATE thermal)
add_test(NAME edmd_test COMMAND edmd_test)

# ---------------------------------------------------------------------------
# GUI targets need SFML 2.5/2.6 (and Box2D 2.4 for the mechanics sandbox)
find_package(SFML 2.5 COMPONENTS graphics window system QUIET)
find_package(OpenGL QUIET)

if(SFML_FOUND AND OpenGL_FOUND)
  file(GLOB IMGUI_SRC imgui/imgui*.cpp)
  add_library(imgui_sfml STATIC ${IMGUI_SRC})
  target_include_directories(imgui_sfml PUBLIC imgui)
  target_link_libraries(imgui_sfml PUBLIC sfml-graphics sfml-window sfml-system OpenGL::GL)

  # 4. Thermal Lab: interactive front end for the custom gas engine
  add_executable(thermal_lab thermal/thermal_gui.cpp)
  target_link_libraries(thermal_lab PRIVATE thermal imgui_sfml)

  # 5. Original mechanics sandbox (Box2D)
  find_package(box2d QUIET)
  find_library(BOX2D_LIB NAMES box2d)
  if(TARGET box2d::box2d OR BOX2D_LIB)
    add_executable(PhysicsSim main.cpp physics.cpp sidepanel.cpp collisionlisterner.cpp)
    target_link_libraries(PhysicsSim PRIVATE imgui_sfml)
    if(TARGET box2d::box2d)
      target_link_libraries(PhysicsSim PRIVATE box2d::box2d)
    else()
      target_link_libraries(PhysicsSim PRIVATE ${BOX2D_LIB})
    endif()
    if(WIN32)
      target_link_libraries(PhysicsSim PRIVATE dwmapi)
    endif()
  else()
    message(STATUS "Box2D not found: skipping the PhysicsSim mechanics sandbox")
  endif()
else()
  message(STATUS "SFML not found: building only the headless thermal_experiments target")
endif()

# Copy fonts/images next to the executables so relative paths work
file(COPY resources DESTINATION ${CMAKE_BINARY_DIR})
