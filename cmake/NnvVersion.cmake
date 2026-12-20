set(NNV_VERSION_STRING "${PROJECT_VERSION}")
execute_process(COMMAND git rev-parse --short=12 HEAD WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
                OUTPUT_VARIABLE NNV_GIT_REV OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
if(NOT NNV_GIT_REV)
  set(NNV_GIT_REV "uncommitted")
endif()
configure_file(${CMAKE_SOURCE_DIR}/cmake/version.hpp.in ${CMAKE_BINARY_DIR}/generated/ninaivu/version.hpp @ONLY)
