add_library(nnv_engine STATIC
  src/dsp.cpp src/sinc.cpp src/tape.cpp src/studio.cpp src/cartridges.cpp src/fft.cpp src/pitch.cpp
  src/engine.cpp src/state.cpp)
target_include_directories(nnv_engine PUBLIC include ${CMAKE_BINARY_DIR}/generated)
target_link_libraries(nnv_engine PUBLIC nnv_flags)
