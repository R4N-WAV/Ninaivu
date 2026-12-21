add_executable(nnv_tests main.cpp test_primitives.cpp test_engine.cpp test_cartridges.cpp test_pitch.cpp test_system.cpp test_presets.cpp alloc_hook.cpp)
target_link_libraries(nnv_tests PRIVATE nnv_toolkit nnv_presets)
target_compile_definitions(nnv_tests PRIVATE NNV_EVIDENCE_DIR="${CMAKE_SOURCE_DIR}/evidence/current")
# One CTest entry per test case for granular reporting.
set(NNV_TEST_CASES "" CACHE INTERNAL "")
file(STRINGS ${CMAKE_CURRENT_SOURCE_DIR}/cases.txt NNV_CASES)
foreach(c ${NNV_CASES})
  add_test(NAME ${c} COMMAND nnv_tests --case ${c})
endforeach()
