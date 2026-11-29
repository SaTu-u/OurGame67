set(NCPROJECT_NAME "OurGame")
set(NCPROJECT_EXE_NAME "ourgame")
set(NCPROJECT_VENDOR "Тимур, Алина, Егор")
set(NCPROJECT_COPYRIGHT "Copyright ©2026 ${NCPROJECT_VENDOR}")
set(NCPROJECT_DESCRIPTION "Из пикселя в люди")
set(NCPROJECT_REVERSE_DNS "io.github.satuu.ourgame")

set(NCPROJECT_INCLUDE_DIRS include)

set(NCPROJECT_SOURCES
	include/main.h
	src/main.cpp
)

# Чтобы русские буквы в коде правильно работали в Visual Studio
function(callback_after_target)
	if(MSVC)
		target_compile_options(${NCPROJECT_EXE_NAME} PRIVATE /utf-8)
	endif()
endfunction()

# Don't edit beyond this line
if(CMAKE_SYSTEM_NAME STREQUAL "Android")
	return()
endif()

cmake_minimum_required(VERSION 3.13)
project(${NCPROJECT_NAME})

find_path(NCPROJECT_DIR cmake/project_main.cmake
	PATHS ${nCine_DIR} $ENV{NCINE_DIR}
	PATH_SUFFIXES project ../project ../../../project ../../../share/ncine/project
	NO_CMAKE_FIND_ROOT_PATH # For Emscripten
	DOC "Path to the nCine template project scripts")

if(IS_DIRECTORY ${NCPROJECT_DIR})
	include(${NCPROJECT_DIR}/cmake/project_main.cmake)
else()
	if(NOT DEFINED nCine_DIR AND "$ENV{NCINE_DIR}" STREQUAL "")
		message(FATAL_ERROR "Set the nCine_DIR CMake variable or the NCINE_DIR environment variable to a valid nCine directory.")
	elseif(DEFINED nCine_DIR)
		message(FATAL_ERROR "The nCine_DIR CMake variable \"${nCine_DIR}\" is not a valid nCine directory.")
	elseif(NOT "$ENV{NCINE_DIR}" STREQUAL "")
		message(FATAL_ERROR "The NCINE_DIR environment variable \"$ENV{NCINE_DIR}\" is not a valid nCine directory.")
	endif()
endif()
