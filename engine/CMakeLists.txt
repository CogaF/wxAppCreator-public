cmake_minimum_required(VERSION 3.20)
project(wxAppCreatorEngine LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(creator_engine STATIC
	src/Catalog.cpp
	src/Generator.cpp
	src/Licenses.cpp
	src/ProjectConfigJson.cpp
	src/Resolver.cpp
)
target_include_directories(creator_engine PUBLIC include)
if(MSVC)
	target_compile_options(creator_engine PRIVATE /W4 /WX /utf-8)
else()
	target_compile_options(creator_engine PRIVATE -Wall -Wextra -Wpedantic -Werror)
endif()

enable_testing()
add_executable(engine_tests tests/EngineSelfTest.cpp)
target_link_libraries(engine_tests PRIVATE creator_engine)
if(MSVC)
	target_compile_options(engine_tests PRIVATE /W4 /WX /utf-8)
else()
	target_compile_options(engine_tests PRIVATE -Wall -Wextra -Wpedantic -Werror)
endif()
add_test(NAME engine_tests COMMAND engine_tests "${CMAKE_CURRENT_SOURCE_DIR}/..")
