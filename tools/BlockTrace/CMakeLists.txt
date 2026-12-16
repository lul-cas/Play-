cmake_minimum_required(VERSION 3.18)

set(CMAKE_MODULE_PATH
	${CMAKE_CURRENT_SOURCE_DIR}/../../deps/Dependencies/cmake-modules
	${CMAKE_MODULE_PATH}
)
include(Header)

project(BlockTrace)

if (NOT TARGET PlayCore)
	add_subdirectory(
		${CMAKE_CURRENT_SOURCE_DIR}/../../Source/
		${CMAKE_CURRENT_BINARY_DIR}/Source
	)
endif()

add_executable(BlockTrace
	Main.cpp
	RandomBlocks.cpp
	TraceWriter.cpp

	RandomBlocks.h
	TraceWriter.h
)
target_link_libraries(BlockTrace PlayCore)

if(TARGET_PLATFORM_JS)
	include(${CMAKE_CURRENT_SOURCE_DIR}/../../Source/ui_js/WasmTestTool.cmake)
	configure_wasm_test_tool(BlockTrace)
	target_link_options(BlockTrace PRIVATE
		"-sNODERAWFS=1"
		"-sPROXY_TO_PTHREAD=1"
		"-sINITIAL_MEMORY=268435456"
		"-lnodefs.js"
	)
endif()
