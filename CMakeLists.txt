cmake_minimum_required(VERSION 3.21)
project(MedVolume LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(glfw3 CONFIG REQUIRED)
find_package(OpenGL REQUIRED)

add_library(glad STATIC third_party/glad/src/glad.c)
target_include_directories(glad PUBLIC third_party/glad/include)

add_executable(medvolume src/main.cpp)
target_link_libraries(medvolume PRIVATE glad glfw OpenGL::GL)