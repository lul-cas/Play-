function(configure_wasm_test_tool TARGET_NAME)
	target_sources(${TARGET_NAME} PRIVATE ${CMAKE_CURRENT_FUNCTION_LIST_DIR}/WasmFunctions.cpp)
	target_link_options(${TARGET_NAME} PRIVATE
		"--bind"
		"-sALLOW_MEMORY_GROWTH"
		"-sALLOW_TABLE_GROWTH"
		"-sENVIRONMENT=node,worker"
		"-sEXIT_RUNTIME=1"
		"-sWASM_BIGINT"
	)
endfunction()
