cmake_minimum_required(VERSION 3.21)
project(Chucao VERSION 0.2.29 LANGUAGES CXX RC)
if(NOT MSVC OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
  message(FATAL_ERROR "Chucao requiere MSVC para Windows x64")
endif()

# This file is the only build definition; scripts/build.cmd just runs it.
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
# Static runtime: the published executables need no Visual C++ redistributable.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
add_compile_definitions(UNICODE _UNICODE NOMINMAX)
add_compile_options("$<$<COMPILE_LANGUAGE:CXX>:/W4;/utf-8>")
# Every Release build has a PDB and keeps the usual Release optimizations.
add_compile_options("$<$<AND:$<COMPILE_LANGUAGE:CXX>,$<CONFIG:Release>>:/Z7>")
add_link_options("$<$<CONFIG:Release>:/DEBUG:FULL;/OPT:REF;/OPT:ICF;/INCREMENTAL:NO>")

# Versions live in scripts/dependencies.json, shared with the setup scripts.
set(DEPENDENCIES_FILE "${CMAKE_SOURCE_DIR}/scripts/dependencies.json")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${DEPENDENCIES_FILE}")
file(READ "${DEPENDENCIES_FILE}" DEPENDENCIES)
string(JSON PDFIUM_VERSION GET "${DEPENDENCIES}" pdfium version)
string(JSON QPDF_VERSION GET "${DEPENDENCIES}" qpdf version)

set(PDFIUM_ROOT "${CMAKE_SOURCE_DIR}/deps/pdfium" CACHE PATH "PDFium SDK")
if(NOT EXISTS "${PDFIUM_ROOT}/VERSION" OR NOT EXISTS "${PDFIUM_ROOT}/include/fpdfview.h")
  message(FATAL_ERROR "Falta PDFium. Ejecutar scripts/setup-pdfium.ps1")
endif()
file(STRINGS "${PDFIUM_ROOT}/VERSION" PDFIUM_FOUND REGEX "^BUILD=")
if(NOT PDFIUM_FOUND STREQUAL "BUILD=${PDFIUM_VERSION}")
  message(FATAL_ERROR "Se requiere PDFium ${PDFIUM_VERSION} (${PDFIUM_FOUND}). Ejecutar scripts/setup-pdfium.ps1")
endif()
add_library(pdfium SHARED IMPORTED)
set_target_properties(pdfium PROPERTIES
  IMPORTED_IMPLIB "${PDFIUM_ROOT}/lib/pdfium.dll.lib"
  IMPORTED_LOCATION "${PDFIUM_ROOT}/bin/pdfium.dll"
  INTERFACE_INCLUDE_DIRECTORIES "${PDFIUM_ROOT}/include")

set(QPDF_BIN "${CMAKE_SOURCE_DIR}/deps/qpdf/qpdf-${QPDF_VERSION}-msvc64/bin")
if(NOT EXISTS "${QPDF_BIN}/qpdf30.dll")
  message(FATAL_ERROR "Falta QPDF ${QPDF_VERSION}. Ejecutar scripts/setup-qpdf.ps1")
endif()
file(GLOB QPDF_DLLS "${QPDF_BIN}/*.dll")

# Application
add_executable(ChucaoFileReader WIN32 tools/file-reader.cpp)
set_target_properties(ChucaoFileReader PROPERTIES OUTPUT_NAME "Chucao.FileReader")
target_link_libraries(ChucaoFileReader PRIVATE pdfium delayimp shell32)
# /PDBALTPATH: store only the PDB file name, not the folder of the PC that compiled it.
target_link_options(ChucaoFileReader PRIVATE /DELAYLOAD:pdfium.dll /PDBALTPATH:Chucao.FileReader.pdb)

add_executable(Chucao WIN32 src/main.cpp src/chucao.rc)
add_dependencies(Chucao ChucaoFileReader)
target_include_directories(Chucao PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}" "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_link_libraries(Chucao PRIVATE pdfium delayimp user32 gdi32 msimg32 comdlg32 comctl32 uxtheme shell32 ole32 oleacc oleaut32 uuid dwmapi gdiplus advapi32 bcrypt)
# chucao.rc embeds the manifest (Common Controls v6 + asInvoker); keep the
# linker from generating a second, external Chucao.exe.manifest.
target_link_options(Chucao PRIVATE /DELAYLOAD:pdfium.dll /MANIFEST:NO /PDBALTPATH:Chucao.pdb)
add_custom_command(TARGET Chucao POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:pdfium>" "$<TARGET_FILE_DIR:Chucao>"
  COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:Chucao>/qpdf"
  COMMAND ${CMAKE_COMMAND} -E copy_if_different ${QPDF_DLLS} "$<TARGET_FILE_DIR:Chucao>/qpdf")

# Tests: one source file each, plus the libraries it needs.
function(chucao_tool name)
  add_executable(${name} tools/${name}.cpp)
  target_link_libraries(${name} PRIVATE ${ARGN})
endfunction()
chucao_tool(pdf-smoke pdfium)
chucao_tool(layout-test)
chucao_tool(outline-test pdfium)
chucao_tool(links-test pdfium)
chucao_tool(password-test pdfium)
chucao_tool(reading-state-test)
chucao_tool(recent-test)
chucao_tool(messages-test pdfium)
chucao_tool(robustness-test pdfium)
chucao_tool(association-test advapi32 shell32)
chucao_tool(preferences-test)
chucao_tool(update-test winhttp bcrypt)
chucao_tool(search-worker-test pdfium user32 gdi32)
chucao_tool(source-test pdfium user32 gdi32)
chucao_tool(worker-test pdfium user32 gdi32)

enable_testing()
add_test(NAME console-suite COMMAND powershell -NoProfile -ExecutionPolicy Bypass
  -File "${CMAKE_SOURCE_DIR}/scripts/test-console.ps1" -ToolDirectory "$<TARGET_FILE_DIR:Chucao>")
set_tests_properties(console-suite PROPERTIES TIMEOUT 180)
