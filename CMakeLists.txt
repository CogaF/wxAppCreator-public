cmake_minimum_required(VERSION 3.20)
project(wxAppCreator LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

enable_testing()
add_subdirectory(engine)

add_executable(wxappcreator-cli creator/cli_main.cpp)
target_link_libraries(wxappcreator-cli PRIVATE creator_engine)
if(MSVC)
	target_compile_options(wxappcreator-cli PRIVATE /W4 /WX /utf-8)
else()
	target_compile_options(wxappcreator-cli PRIVATE -Wall -Wextra -Wpedantic -Werror)
endif()

option(BUILD_GUI "Build wxWidgets GUI wizard" ON)
if(BUILD_GUI)
	find_package(wxWidgets COMPONENTS core base adv aui QUIET)
	if(wxWidgets_FOUND)
		include(${wxWidgets_USE_FILE})
		add_executable(wxappcreator WIN32
			creator/gui_main.cpp
			creator/WizardFrame.cpp
			creator/CreatorAboutDialog.cpp
			creator/DependencyDoctorPanel.cpp
		)
		target_link_libraries(wxappcreator PRIVATE creator_engine ${wxWidgets_LIBRARIES})
		if(MSVC)
			target_compile_options(wxappcreator PRIVATE /W4 /WX /utf-8)
		else()
			target_compile_options(wxappcreator PRIVATE -Wall -Wextra -Wpedantic -Werror)
		endif()
	else()
		message(STATUS "wxWidgets not found - skipping GUI target (wxappcreator-cli still built)")
	endif()
endif()
