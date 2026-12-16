cmake_minimum_required(VERSION 3.18)

set(CMAKE_MODULE_PATH
	${CMAKE_CURRENT_SOURCE_DIR}/../../deps/Dependencies/cmake-modules
	${CMAKE_MODULE_PATH}
)
include(Header)

project(EeTest)

if (NOT TARGET PlayCore)
	add_subdirectory(
		${CMAKE_CURRENT_SOURCE_DIR}/../../Source/
		${CMAKE_CURRENT_BINARY_DIR}/Source
	)
endif()

add_executable(EeTest
	FloatToIntTest.cpp
	Main.cpp
	TestVm.cpp
	TlbTest.cpp
	UnalignedAccessTest.cpp

	FloatToIntTest.h
	Test.h
	TestVm.h
	TlbTest.h
	UnalignedAccessTest.h
)
target_link_libraries(EeTest PlayCore)

if(TARGET_PLATFORM_JS)
	include(${CMAKE_CURRENT_SOURCE_DIR}/../../Source/ui_js/WasmTestTool.cmake)
	configure_wasm_test_tool(EeTest)
endif()

add_test(NAME EeTest
	COMMAND EeTest
)
