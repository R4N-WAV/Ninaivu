# VST3 integration (Phase 5). Requires a pinned SDK checkout with submodules in NNV_SDK_ROOT.
if(NOT NNV_SDK_ROOT OR NOT EXISTS "${NNV_SDK_ROOT}/CMakeLists.txt")
  message(FATAL_ERROR "NNV_BUILD_PLUGIN=ON needs -DNNV_SDK_ROOT=<vst3sdk checkout with submodules>")
endif()
option(NNV_WITH_EDITOR "Build the VSTGUI cartridge editor" ON)

# Never copy or link into user/system plug-in folders during development (§14.3).
set(SMTG_CREATE_PLUGIN_LINK OFF CACHE BOOL "" FORCE)
set(SMTG_PLUGIN_TARGET_USER_PROGRAM_FILES_COMMON OFF CACHE BOOL "" FORCE)
set(SMTG_ENABLE_VST3_PLUGIN_EXAMPLES OFF CACHE BOOL "" FORCE)
set(SMTG_ENABLE_VST3_HOSTING_EXAMPLES ON CACHE BOOL "" FORCE)   # builds the validator
set(SMTG_RUN_VST_VALIDATOR ON CACHE BOOL "" FORCE)
set(SMTG_ENABLE_VSTGUI_SUPPORT ${NNV_WITH_EDITOR} CACHE BOOL "" FORCE)
set(SMTG_CREATE_BUNDLE_FOR_WINDOWS ON CACHE BOOL "" FORCE)
set(SMTG_USE_STATIC_CRT ON CACHE BOOL "" FORCE)

set(vst3sdk_SOURCE_DIR "${NNV_SDK_ROOT}")
add_subdirectory("${NNV_SDK_ROOT}" "${CMAKE_BINARY_DIR}/vst3sdk" EXCLUDE_FROM_ALL)
smtg_enable_vst3_sdk()

set(nnv_plugin_sources
  source/entry.cpp source/processor.cpp source/processor.h source/controller.cpp source/controller.h
  source/format.cpp source/format.h source/ids.h source/version.h
  ${NNV_SDK_ROOT}/public.sdk/source/vst/utility/dataexchange.cpp)
if(NNV_WITH_EDITOR)
  list(APPEND nnv_plugin_sources source/editor.cpp source/editor.h source/faceplate.cpp source/faceplate.h)
endif()

smtg_add_vst3plugin(NINAIVU ${nnv_plugin_sources})
target_compile_features(NINAIVU PUBLIC cxx_std_20)
target_link_libraries(NINAIVU PRIVATE sdk nnv_engine)
target_compile_definitions(NINAIVU PRIVATE NNV_WITH_EDITOR=$<BOOL:${NNV_WITH_EDITOR}>)
if(NNV_WITH_EDITOR)
  target_link_libraries(NINAIVU PRIVATE vstgui_support)
endif()
if(SMTG_WIN)
  target_sources(NINAIVU PRIVATE resource/ninaivu.rc)
endif()

# Stand-alone validator target path for reports and packaging scripts
get_target_property(NNV_PLUGIN_PACKAGE_PATH NINAIVU SMTG_PLUGIN_PACKAGE_PATH)
if(TARGET validator)
  add_custom_target(nnv_validate
    COMMAND $<TARGET_FILE:validator> -e "${NNV_PLUGIN_PACKAGE_PATH}"
    DEPENDS NINAIVU validator VERBATIM)
endif()

# Host-equivalence tool: loads the built bundle through the SDK hosting API (Phase 5 evidence)
add_executable(nnv_hosttest ${CMAKE_SOURCE_DIR}/tools/hosttest/main.cpp
  ${NNV_SDK_ROOT}/public.sdk/source/vst/hosting/module.cpp
  ${NNV_SDK_ROOT}/public.sdk/source/vst/hosting/module_linux.cpp
  ${NNV_SDK_ROOT}/public.sdk/source/vst/hosting/hostclasses.cpp
  ${NNV_SDK_ROOT}/public.sdk/source/vst/hosting/pluginterfacesupport.cpp
  ${NNV_SDK_ROOT}/public.sdk/source/vst/hosting/parameterchanges.cpp
  ${NNV_SDK_ROOT}/public.sdk/source/vst/hosting/processdata.cpp
  ${NNV_SDK_ROOT}/public.sdk/source/vst/hosting/plugprovider.cpp
  ${NNV_SDK_ROOT}/public.sdk/source/vst/hosting/connectionproxy.cpp
  ${NNV_SDK_ROOT}/public.sdk/source/vst/utility/stringconvert.cpp
  ${NNV_SDK_ROOT}/public.sdk/source/common/memorystream.cpp)
target_link_libraries(nnv_hosttest PRIVATE sdk_hosting nnv_toolkit ${CMAKE_DL_LIBS})
target_include_directories(nnv_hosttest PRIVATE ${NNV_SDK_ROOT})
