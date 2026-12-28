cmake_minimum_required(VERSION 3.20)
project(QtOpenGLViewer LANGUAGES CXX)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
find_package(Qt6 REQUIRED COMPONENTS Widgets OpenGL OpenGLWidgets Network)

add_executable(qt_opengl_viewer
    src/main.cpp
    src/Dashboard.h
    src/Dashboard.cpp
    src/WindScene.h
    src/WindScene.cpp
    src/data/TurbineData.h
    src/data/TurbineData.cpp
    src/data/TurbineSource.h
    src/data/TurbineSource.cpp
    src/data/EnvironmentSource.h
    src/data/EnvironmentSource.cpp
)
target_link_libraries(qt_opengl_viewer PRIVATE Qt6::Widgets Qt6::OpenGL Qt6::OpenGLWidgets Qt6::Network)

include(CTest)
if(BUILD_TESTING)
    add_executable(data_tests tests/data_tests.cpp src/data/TurbineData.cpp src/data/TurbineSource.cpp src/data/TurbineSource.h src/data/EnvironmentSource.cpp src/data/EnvironmentSource.h)
    target_include_directories(data_tests PRIVATE src)
    target_link_libraries(data_tests PRIVATE Qt6::Core Qt6::Network)
    add_test(NAME turbine_data COMMAND data_tests)
endif()
