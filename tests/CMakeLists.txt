add_executable(rsx_tests
    "${CMAKE_CURRENT_SOURCE_DIR}/rsx_tests.cpp"
)
target_link_libraries(rsx_tests PRIVATE rsx_core)
target_compile_definitions(rsx_tests PRIVATE
    RSX_TEST_BINARY_PATH="$<TARGET_FILE:rsx>"
)

add_test(NAME rsx_unit_and_cli_suite COMMAND rsx_tests)
