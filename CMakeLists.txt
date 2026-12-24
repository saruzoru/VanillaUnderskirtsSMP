cmake_minimum_required(VERSION 3.25)
project(BodyUnderArmor VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL")
set(BUA_COMMONLIB_DIR "${CMAKE_CURRENT_SOURCE_DIR}/extern/CommonLibSSE-NG" CACHE PATH "CommonLibSSE-NG checkout")

if(MSVC)
  file(TO_NATIVE_PATH "${BUA_COMMONLIB_DIR}" BUA_CLIB_NATIVE)
  file(TO_NATIVE_PATH "${CMAKE_CURRENT_SOURCE_DIR}" BUA_SRC_NATIVE)
  add_compile_options(
    "/d1trimfile:${BUA_CLIB_NATIVE}\\"
    "/d1trimfile:${BUA_COMMONLIB_DIR}/"
    "/d1trimfile:${BUA_SRC_NATIVE}\\"
    "/d1trimfile:${CMAKE_CURRENT_SOURCE_DIR}/"
  )
endif()

set(BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(ENABLE_SKYRIM_SE ON CACHE BOOL "" FORCE)
set(ENABLE_SKYRIM_AE ON CACHE BOOL "" FORCE)
set(ENABLE_SKYRIM_VR ON CACHE BOOL "" FORCE)
set(COMMONLIB_ENABLE_IPO OFF CACHE BOOL "" FORCE)
set(SKSE_SUPPORT_PATCH_SAFETY OFF CACHE BOOL "" FORCE)
add_subdirectory("${BUA_COMMONLIB_DIR}" CommonLib EXCLUDE_FROM_ALL)

add_library(BodyUnderArmor SHARED
  src/Patcher.cpp
  src/Menu.cpp
  src/SkinTint.cpp
  src/main.cpp
)
target_link_libraries(BodyUnderArmor PRIVATE CommonLibSSE::CommonLibSSE Shell32 Ole32)
target_include_directories(BodyUnderArmor PRIVATE src)
target_precompile_headers(BodyUnderArmor PRIVATE src/PCH.h)
target_compile_definitions(BodyUnderArmor PRIVATE
  NOMINMAX WIN32_LEAN_AND_MEAN UNICODE _UNICODE _SILENCE_STDEXT_ARR_ITERS_DEPRECATION_WARNING)
if(MSVC)
  target_compile_options(BodyUnderArmor PRIVATE /W4 /permissive- /Zc:preprocessor /EHsc /MP)
  target_link_options(BodyUnderArmor PRIVATE "/PDBALTPATH:BodyUnderArmor.pdb")
endif()
