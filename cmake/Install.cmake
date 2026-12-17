include(CMakePackageConfigHelpers)
set(configdir "${CMAKE_INSTALL_LIBDIR}/cmake/Pixelux")
set(sharedir "${CMAKE_INSTALL_DATADIR}/Pixelux")
install(TARGETS ${px_sdk_targets} EXPORT PixeluxTargets
  ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}"
  LIBRARY DESTINATION "${CMAKE_INSTALL_LIBDIR}"
  RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}")
install(EXPORT PixeluxTargets NAMESPACE Pixelux:: DESTINATION "${configdir}")
install(DIRECTORY include/pixelux "${px_json_SOURCE_DIR}/include/nlohmann" DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}")
install(FILES cmake/SDK.md DESTINATION . RENAME README.md)
foreach(index IN ITEMS AGENTS.md llms.txt)
  set(path "${CMAKE_CURRENT_SOURCE_DIR}/${index}")
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${path}")
  file(READ "${path}" text)
  string(REPLACE "](docs/" "](${sharedir}/docs/" text "${text}")
  file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/${index}" CONTENT "@text@" @ONLY)
  install(FILES "${CMAKE_CURRENT_BINARY_DIR}/${index}" DESTINATION .)
endforeach()
if(TARGET PixeluxBake)
  install(TARGETS PixeluxBake PixeluxDoctor PixeluxReplay PixeluxAgent RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}")
endif()
install(DIRECTORY shaders DESTINATION "${sharedir}" PATTERN "*.spv" EXCLUDE)
install(FILES shaders/channel.comp.spv DESTINATION "${sharedir}/shaders")
install(FILES examples/runtime.cpp examples/starter.cpp examples/starter_game.hpp examples/agent.cpp
    examples/cli_help.hpp cmake/sample/inspect.cpp cmake/sample/CMakeLists.txt DESTINATION "${sharedir}/sample")
install(DIRECTORY examples DESTINATION "${sharedir}" FILES_MATCHING PATTERN "*.cpp" PATTERN "*.hpp" PATTERN "*.inc")
install(DIRECTORY tests DESTINATION "${sharedir}" FILES_MATCHING PATTERN "*.cpp" PATTERN "*.hpp")
install(DIRECTORY tests/fixtures DESTINATION "${sharedir}/tests")
install(FILES src/canvas.cpp src/frame.cpp src/composite.cpp src/gpu_settings.cpp src/gpu_settings.hpp src/gpu_emitters.hpp
              src/graph.cpp src/pipeline.cpp src/renderer.cpp DESTINATION "${sharedir}/src")
install(FILES tools/benchmark.cpp tools/bake.cpp tools/catalogue.ps1 tools/CliHelp.psm1
    tools/replay.cpp tools/doctor.cpp tools/agent-smoke.py DESTINATION "${sharedir}/tools")
foreach(guide IN ITEMS Runtime Rendering GPU Performance Modules Pixelux12 Pixelux15 UI Astra Agent Diagnostics)
  set(path "${CMAKE_CURRENT_SOURCE_DIR}/docs/${guide}.md")
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${path}")
  file(READ "${path}" text)
  string(REPLACE "](../include/pixelux/" "](../../../${CMAKE_INSTALL_INCLUDEDIR}/pixelux/" text "${text}")
  string(REPLACE "[★19項目の動画](PixeluxGallery.mp4)" "★19項目の動画は完全版に収録" text "${text}")
  string(REPLACE "[ビルド手順](../README.md#ソースからビルド)" "[SDK のビルド手順](../../../README.md)" text "${text}")
  file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/docs/${guide}.md" CONTENT "@text@" @ONLY)
  install(FILES "${CMAKE_CURRENT_BINARY_DIR}/docs/${guide}.md" DESTINATION "${sharedir}/docs")
endforeach()
install(FILES docs/遊び方.txt docs/Showcase.png docs/Optics.png docs/FourLights.png docs/LumenLake.png
              docs/UI.png docs/UI-settings.png docs/UI-modal.png
              docs/BlueNoise.png docs/DualResolution.png docs/Shadow.png
              docs/performance-480.csv docs/performance-960.csv docs/comparison.csv
              docs/verification-1.1.json DESTINATION "${sharedir}/docs")
# Keep the SDK reference self-contained without embedding the large gallery or videos.
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/docs/Effects.md" reference)
string(REPLACE "](../include/pixelux/" "](../../../${CMAKE_INSTALL_INCLUDEDIR}/pixelux/" reference "${reference}")
string(FIND "${reference}" "## 優先項目" section)
if(section GREATER_EQUAL 0)
  string(SUBSTRING "${reference}" ${section} -1 reference)
endif()
string(REGEX REPLACE "\\[([^]]+)\\]\\(../dist/Pixelux-Effects.html#[0-9]+\\)" "\\1" reference "${reference}")
file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/Effects.md" CONTENT "# Pixelux @PROJECT_VERSION@\n\n@reference@" @ONLY)
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/Effects.md" DESTINATION "${sharedir}/docs")
file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/SDK-index.md" CONTENT
  "# Pixelux @PROJECT_VERSION@\n\n[SDK](../../README.md) ・ [Agent](docs/Agent.md) ・ [素材検査](docs/Diagnostics.md) ・ [組み込みと移行](docs/Pixelux15.md) ・ [12.0 の機能](docs/Pixelux12.md) ・ [開発ガイド](docs/Runtime.md) ・ [UI](docs/UI.md) ・ [描画](docs/GPU.md) ・ [154項目](docs/Effects.md)\n" @ONLY)
install(DIRECTORY docs/astra DESTINATION "${sharedir}/docs")
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/SDK-index.md" DESTINATION "${sharedir}" RENAME README.md)

configure_package_config_file(cmake/PixeluxConfig.cmake.in "${CMAKE_CURRENT_BINARY_DIR}/PixeluxConfig.cmake"
  INSTALL_DESTINATION "${configdir}")
# Start with the standard package-version checks, including ranges, EXACT
# and pointer size. Add the lower bound of our tested source compatibility.
write_basic_package_version_file("${CMAKE_CURRENT_BINARY_DIR}/PixeluxConfigVersion.cmake"
  COMPATIBILITY AnyNewerVersion)
file(APPEND "${CMAKE_CURRENT_BINARY_DIR}/PixeluxConfigVersion.cmake" [=[
if(NOT "${PACKAGE_FIND_VERSION}" STREQUAL "" AND PACKAGE_FIND_VERSION VERSION_LESS "1.0.0")
  set(PACKAGE_VERSION_COMPATIBLE FALSE)
elseif(PACKAGE_FIND_VERSION VERSION_GREATER_EQUAL "12" AND
       PACKAGE_FIND_VERSION VERSION_LESS_EQUAL "15.0.0")
  # Preserve pre-release consumers without advertising a false exact version.
  if(NOT PACKAGE_FIND_VERSION_RANGE OR
     PACKAGE_FIND_VERSION_MAX VERSION_GREATER "15.0.0" OR
     (PACKAGE_FIND_VERSION_RANGE_MAX STREQUAL "INCLUDE" AND
      PACKAGE_FIND_VERSION_MAX VERSION_EQUAL "15.0.0"))
    set(PACKAGE_VERSION_COMPATIBLE TRUE)
  endif()
endif()
]=])
install(FILES cmake/PixeluxDevelopment.cmake cmake/CheckBudget.cmake "${CMAKE_CURRENT_BINARY_DIR}/PixeluxConfig.cmake"
              "${CMAKE_CURRENT_BINARY_DIR}/PixeluxConfigVersion.cmake" DESTINATION "${configdir}")

# The standalone runtime bundle and the installed SDK share the exact same notices.
set(notices "${CMAKE_CURRENT_BINARY_DIR}/licenses")
file(MAKE_DIRECTORY "${notices}")
function(px_notice name file)
  configure_file("${file}" "${notices}/${name}.txt" COPYONLY)
  install(FILES "${notices}/${name}.txt" DESTINATION "${sharedir}/licenses")
endfunction()
if(PIXELUX_WITH_VULKAN)
px_notice(GLFW "${glfw_SOURCE_DIR}/LICENSE.md")
px_notice(volk "${vkloader_SOURCE_DIR}/LICENSE.md")
px_notice(Vulkan-Headers "${headers_SOURCE_DIR}/LICENSE.md")
px_notice(Vulkan-Headers-MIT "${headers_SOURCE_DIR}/LICENSES/MIT.txt")
px_notice(Vulkan-Headers-Apache-2.0 "${headers_SOURCE_DIR}/LICENSES/Apache-2.0.txt")
endif()
px_notice(LodePNG "${pngcodec_SOURCE_DIR}/LICENSE")
px_notice(stb "${px_stb_SOURCE_DIR}/LICENSE")
px_notice(nlohmann-json "${px_json_SOURCE_DIR}/LICENSE.MIT")
if(PIXELUX_WITH_PHYSICS)
  px_notice(Box2D "${px_box2d_SOURCE_DIR}/LICENSE")
endif()
if(PIXELUX_WITH_AUDIO)
  px_notice(miniaudio "${px_miniaudio_SOURCE_DIR}/LICENSE")
  # stb_vorbis in miniaudio carries the same Sean Barrett notice as stb.
  file(READ "${px_miniaudio_SOURCE_DIR}/extras/stb_vorbis.c" vorbis)
  string(FIND "${vorbis}" "This software is available under 2 licenses" notice_start REVERSE)
  if(notice_start LESS 0)
    message(FATAL_ERROR "Cannot find stb_vorbis license")
  endif()
  string(SUBSTRING "${vorbis}" ${notice_start} -1 notice)
  string(REGEX REPLACE "[*]/[ \n\r\t]*$" "" notice "${notice}")
  file(CONFIGURE OUTPUT "${notices}/stb_vorbis.txt" CONTENT "@notice@" @ONLY)
  install(FILES "${notices}/stb_vorbis.txt" DESTINATION "${sharedir}/licenses")
endif()
if(PIXELUX_WITH_LUA)
  file(READ "${px_lua_SOURCE_DIR}/lua.h" lua_api)
  string(FIND "${lua_api}" "* Copyright (C) " start REVERSE)
  string(FIND "${lua_api}" "*/" end REVERSE)
  if(start LESS 0 OR end LESS start)
    message(FATAL_ERROR "Cannot find Lua license")
  endif()
  math(EXPR size "${end}-${start}")
  string(SUBSTRING "${lua_api}" ${start} ${size} notice)
  string(REGEX REPLACE "[*]+$" "" notice "${notice}")
  file(CONFIGURE OUTPUT "${notices}/Lua.txt" CONTENT "@notice@" @ONLY)
  install(FILES "${notices}/Lua.txt" DESTINATION "${sharedir}/licenses")
endif()
