add_executable(nnv_tests main.cpp test_primitives.cpp test_engine.cpp test_cartridges.cpp test_pitch.cpp test_system.cpp test_presets.cpp test_sound.cpp test_studio.cpp alloc_hook.cpp)
target_link_libraries(nnv_tests PRIVATE nnv_toolkit nnv_presets)
target_compile_definitions(nnv_tests PRIVATE NNV_EVIDENCE_DIR="${CMAKE_BINARY_DIR}/evidence" NNV_FIXTURE_DIR="${CMAKE_SOURCE_DIR}/tests/fixtures")
# One CTest entry per test case for granular reporting.
set(NNV_TEST_CASES "" CACHE INTERNAL "")
file(STRINGS ${CMAKE_CURRENT_SOURCE_DIR}/cases.txt NNV_CASES)
foreach(c ${NNV_CASES})
  add_test(NAME ${c} COMMAND nnv_tests --case ${c})
  # the engine cases again on the v0.1.0 voice, which saved sessions keep, and on the Studio sound
  if(c MATCHES "^(T|S)[0-9]+_|^P10_")
    add_test(NAME ${c}@legacy COMMAND nnv_tests --case ${c} --sound legacy --evidence ${CMAKE_BINARY_DIR}/evidence_legacy)
    add_test(NAME ${c}@studio COMMAND nnv_tests --case ${c} --sound studio --evidence ${CMAKE_BINARY_DIR}/evidence_studio)
  endif()
endforeach()
