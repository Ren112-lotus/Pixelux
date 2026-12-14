cmake_minimum_required(VERSION 3.24)
project(Pixelux VERSION 8.0.0 LANGUAGES C CXX)

include(FetchContent)
set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(GLFW_INSTALL OFF CACHE BOOL "" FORCE)

# The complete distribution includes the original, hash-checked source archives.
# An ordinary source checkout can use the same cache or download pinned versions.
set(PIXELUX_ARCHIVE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/vendor" CACHE PATH "Pixelux dependency archives")
function(pixelux_dependency name archive address digest)
  foreach(folder IN ITEMS "${PIXELUX_ARCHIVE_DIR}" "${CMAKE_CURRENT_SOURCE_DIR}/build/deps")
    if(EXISTS "${folder}/${archive}.zip")
      set(address "${folder}/${archive}.zip")
      break()
    endif()
  endforeach()
  FetchContent_Declare(${name} URL "${address}" URL_HASH "SHA256=${digest}" ${ARGN})
endfunction()
pixelux_dependency(headers headers
  https://codeload.github.com/KhronosGroup/Vulkan-Headers/zip/refs/tags/v1.3.296
  45A8C99F867A686B85BBB6FA460DAD41840ECFA1CA111A29F044387F47308DCE
  SOURCE_SUBDIR unused)
pixelux_dependency(vkloader volk
  https://codeload.github.com/zeux/volk/zip/refs/tags/vulkan-sdk-1.3.296.0
  C93E38A457E231B2E9DC9E2F0B63ED6BB5F5BB262B490BD88CEDDE36F6B2C998
  SOURCE_SUBDIR unused)
pixelux_dependency(pngcodec lodepng
  https://codeload.github.com/lvandeve/lodepng/zip/95678a980e3f3d5633fa4a58a8d3e7b3854d64ee
  CF85DE74C69600952A2B1E1302768DD2BA96A76C3663A54B94548C404149F143
  SOURCE_SUBDIR unused)
pixelux_dependency(glfw glfw
  https://codeload.github.com/glfw/glfw/zip/refs/tags/3.4
  A133DDC3D3C66143EBA9035621DB8E0BCF34DBA1EE9514A9E23E96AFD39FD57A)
option(PIXELUX_WITH_AUDIO "Include miniaudio and the mixer" ON)
option(PIXELUX_WITH_PHYSICS "Include Box2D integration" ON)
option(PIXELUX_WITH_LUA "Include the Lua runtime" ON)
option(PIXELUX_BUILD_MODULES "Build the optional simulation libraries" ON)
set(px_dependencies headers vkloader pngcodec glfw)
if(PIXELUX_WITH_PHYSICS)
  pixelux_dependency(px_box2d box2d
    https://codeload.github.com/erincatto/box2d/zip/refs/tags/v2.4.1
    0CB512DFA5BE79CA227CD881B279ADEE61249C85C8B51CAF5AA036B71E943002
    SOURCE_SUBDIR unused)
  list(APPEND px_dependencies px_box2d)
endif()
if(PIXELUX_WITH_LUA)
  pixelux_dependency(px_lua lua
    https://codeload.github.com/lua/lua/zip/refs/tags/v5.4.8
    56A573457B6EA4F541C8F8752F4EF338D3A4AE9719DABCCF4E5E3806D8943785
    SOURCE_SUBDIR unused)
  list(APPEND px_dependencies px_lua)
endif()
if(PIXELUX_WITH_AUDIO)
  pixelux_dependency(px_miniaudio miniaudio
    https://codeload.github.com/mackron/miniaudio/zip/refs/tags/0.11.23
    96D032B8E77061C9E2C07FD524141B67F20FE99F86EC63243A3FD06EA7F93793
    SOURCE_SUBDIR unused)
  list(APPEND px_dependencies px_miniaudio)
endif()
pixelux_dependency(px_json json
  https://codeload.github.com/nlohmann/json/zip/refs/tags/v3.12.0
  34660B5E9A407195D55E8DA705ED26CC6D175CE5A6B1FB957E701FB4D5B04022
  SOURCE_SUBDIR unused)
list(APPEND px_dependencies px_json)
pixelux_dependency(px_stb stb
  https://codeload.github.com/nothings/stb/zip/f58f558c120e9b32c217290b80bad1a0729fbb2c
  119B9F3CCA3E50225DC946ED1ACD1B7A160943BC8BF549760109CEA4E4E7C836
  SOURCE_SUBDIR unused)
list(APPEND px_dependencies px_stb)
FetchContent_MakeAvailable(${px_dependencies})
find_package(Threads REQUIRED)

# Keep vendor headers and compile options out of the public ABI, except for JSON.
if(PIXELUX_WITH_PHYSICS)
  file(GLOB_RECURSE px_box_sources CONFIGURE_DEPENDS "${px_box2d_SOURCE_DIR}/src/*.cpp")
  add_library(pixelux_box STATIC ${px_box_sources})
  target_include_directories(pixelux_box SYSTEM PUBLIC "$<BUILD_INTERFACE:${px_box2d_SOURCE_DIR}/include>" PRIVATE ${px_box2d_SOURCE_DIR}/src)
  target_compile_features(pixelux_box PRIVATE cxx_std_11)
endif()
if(PIXELUX_WITH_LUA)
  file(GLOB px_lua_sources CONFIGURE_DEPENDS "${px_lua_SOURCE_DIR}/l*.c")
  list(REMOVE_ITEM px_lua_sources "${px_lua_SOURCE_DIR}/lua.c" "${px_lua_SOURCE_DIR}/ltests.c")
  add_library(pixelux_lua STATIC ${px_lua_sources})
  target_include_directories(pixelux_lua SYSTEM PUBLIC "$<BUILD_INTERFACE:${px_lua_SOURCE_DIR}>")
  if(UNIX)
    target_compile_definitions(pixelux_lua PRIVATE LUA_USE_POSIX)
  endif()
endif()
if(PIXELUX_WITH_AUDIO)
  add_library(pixelux_sound STATIC src/vendor/miniaudio.c)
  target_include_directories(pixelux_sound SYSTEM PUBLIC "$<BUILD_INTERFACE:${px_miniaudio_SOURCE_DIR}>")
  target_link_libraries(pixelux_sound PUBLIC Threads::Threads ${CMAKE_DL_LIBS})
  if(UNIX)
    target_link_libraries(pixelux_sound PUBLIC m)
  endif()
endif()

add_library(pixelux_deps STATIC src/vendor/truetype.cpp ${vkloader_SOURCE_DIR}/volk.c ${pngcodec_SOURCE_DIR}/lodepng.cpp)
target_include_directories(pixelux_deps SYSTEM PUBLIC
  "$<BUILD_INTERFACE:${headers_SOURCE_DIR}/include>"
  "$<BUILD_INTERFACE:${vkloader_SOURCE_DIR}>"
  "$<BUILD_INTERFACE:${pngcodec_SOURCE_DIR}>")
target_include_directories(pixelux_deps SYSTEM PUBLIC "$<BUILD_INTERFACE:${px_stb_SOURCE_DIR}>")
target_link_libraries(pixelux_deps PUBLIC ${CMAKE_DL_LIBS})

add_library(pixelux STATIC
  src/canvas.cpp src/composite.cpp src/effects.cpp src/engine.cpp
  src/gpu_settings.cpp src/renderer.cpp src/vfx.cpp src/weather.cpp
  src/batch.cpp src/gpu_batch.cpp src/graph.cpp
  src/ecs.cpp src/assets.cpp src/scene.cpp src/data.cpp src/input.cpp
  src/animation.cpp src/timeline.cpp src/tiles.cpp src/maps.cpp src/stream.cpp
  src/text.cpp src/rich_text.cpp src/ui.cpp src/ui_design.cpp src/ui_edit.cpp src/ui_widgets.cpp
  src/ui_host.cpp src/ai.cpp src/content.cpp src/saves.cpp src/debug.cpp)
add_library(Pixelux::Pixelux ALIAS pixelux)
target_compile_features(pixelux PUBLIC cxx_std_20)
include(GNUInstallDirs)
target_include_directories(pixelux PUBLIC
  "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>"
  "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>"
  PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
target_link_libraries(pixelux PRIVATE glfw pixelux_deps PUBLIC Threads::Threads)
if(WIN32)
  target_link_libraries(pixelux PRIVATE imm32 comctl32)
endif()
target_include_directories(pixelux SYSTEM PUBLIC "$<BUILD_INTERFACE:${px_json_SOURCE_DIR}/include>")
target_compile_definitions(pixelux PUBLIC PIXELUX_VERSION="${PROJECT_VERSION}")
if(PIXELUX_WITH_AUDIO)
  target_sources(pixelux PRIVATE src/audio.cpp)
  target_link_libraries(pixelux PRIVATE pixelux_sound)
  target_compile_definitions(pixelux PUBLIC PIXELUX_WITH_AUDIO=1)
endif()
if(PIXELUX_WITH_PHYSICS)
  target_sources(pixelux PRIVATE src/physics.cpp)
  target_link_libraries(pixelux PRIVATE pixelux_box)
  target_compile_definitions(pixelux PUBLIC PIXELUX_WITH_PHYSICS=1)
endif()
if(PIXELUX_WITH_LUA)
  target_sources(pixelux PRIVATE src/script.cpp)
  target_link_libraries(pixelux PRIVATE pixelux_lua)
  target_compile_definitions(pixelux PUBLIC PIXELUX_WITH_LUA=1)
endif()
if(MSVC)
  target_compile_options(pixelux PRIVATE /W4 /utf-8)
else()
  target_compile_options(pixelux PRIVATE -Wall -Wextra -Wno-missing-field-initializers)
  if(MINGW)
    target_link_options(pixelux INTERFACE -static)
  endif()
endif()

# Embed SPIR-V directly so the executable has no asset path dependency.
set(shaders "")
foreach(shader IN ITEMS material.comp distance.comp radiance.comp post.comp cull.comp raster.comp world.comp
    particles.comp indirect.comp meter.comp gaussian.comp lens.comp warp.comp
    sort.comp grade.comp overlay.comp present.vert present.frag)
  string(REPLACE "." "_" symbol "${shader}")
  set(binary "${CMAKE_CURRENT_SOURCE_DIR}/shaders/${shader}.spv")
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${binary}")
  file(READ "${binary}" bytes HEX)
  string(REGEX REPLACE "(..)(..)(..)(..)" "0x\\4\\3\\2\\1u," words "${bytes}")
  string(APPEND shaders "constexpr uint32_t ${symbol}[] = { ${words} };\n")
endforeach()
file(CONFIGURE OUTPUT shaders.hpp CONTENT "@shaders@" @ONLY)

if(PIXELUX_BUILD_MODULES)
  add_library(pixelux_modules INTERFACE)
  add_library(Pixelux::Modules ALIAS pixelux_modules)
  function(px_module name suffix)
    add_library(pixelux_${name} STATIC src/modules/${name}.cpp)
    add_library(Pixelux::${suffix} ALIAS pixelux_${name})
    set_target_properties(pixelux_${name} PROPERTIES EXPORT_NAME ${suffix})
    target_link_libraries(pixelux_${name} PUBLIC Pixelux::Pixelux)
    target_link_libraries(pixelux_modules INTERFACE pixelux_${name})
    if(MSVC)
      target_compile_options(pixelux_${name} PRIVATE /W4 /utf-8)
    else()
      target_compile_options(pixelux_${name} PRIVATE -Wall -Wextra -Wno-missing-field-initializers)
    endif()
  endfunction()
  px_module(terrain Terrain)
  px_module(fluid Fluid)
  px_module(matter Matter)
  px_module(procedural Procedural)
  px_module(nature Nature)
endif()

option(PIXELUX_BUILD_BENCHMARK "Build Vulkan benchmark CLI" ${PROJECT_IS_TOP_LEVEL})
if(PIXELUX_BUILD_BENCHMARK)
  add_executable(PixeluxBench tools/benchmark.cpp)
  target_link_libraries(PixeluxBench PRIVATE Pixelux::Pixelux)
endif()

option(PIXELUX_BUILD_DEMO "Build the interactive lake scene" ${PROJECT_IS_TOP_LEVEL})
if(PIXELUX_BUILD_DEMO)
  add_library(lake_scene STATIC examples/lake.cpp examples/sky.cpp examples/distance.cpp
    examples/cabin.cpp examples/garden.cpp examples/bank.cpp)
  target_include_directories(lake_scene PUBLIC examples)
  target_link_libraries(lake_scene PUBLIC Pixelux::Pixelux)
  add_library(effect_scenes STATIC
    examples/gallery/artifacts.cpp examples/gallery/observatory.cpp examples/gallery/exhibits.cpp
    examples/gallery/particles.cpp examples/gallery/filters.cpp examples/gallery/island.cpp)
  target_link_libraries(effect_scenes PUBLIC lake_scene)
  if(MSVC)
    target_compile_options(effect_scenes PUBLIC /utf-8)
  else()
    target_compile_options(effect_scenes PRIVATE -Wall -Wextra -Wno-missing-field-initializers)
  endif()
  add_library(gallery_demo STATIC examples/gallery/controller.cpp examples/gallery/controls.cpp
    examples/gallery/type.cpp examples/gallery/panel.cpp examples/gallery/entry.cpp)
  target_link_libraries(gallery_demo PUBLIC effect_scenes)
  if(NOT MSVC)
    target_compile_options(gallery_demo PRIVATE -Wall -Wextra -Wno-missing-field-initializers)
  endif()
  add_executable(PixeluxGallery examples/gallery/main.cpp)
  target_link_libraries(PixeluxGallery PRIVATE gallery_demo)
  add_executable(pixelux_gallery_reel EXCLUDE_FROM_ALL tools/gallery_reel.cpp)
  target_link_libraries(pixelux_gallery_reel PRIVATE gallery_demo)
  add_executable(LumenLake examples/main.cpp)
  target_link_libraries(LumenLake PRIVATE gallery_demo)
  if(WIN32)
    target_link_libraries(gallery_demo PRIVATE gdi32)
    enable_language(RC)
    function(pixelux_icon program folder asset)
      set(dir "${CMAKE_CURRENT_SOURCE_DIR}/${folder}")
      set(resource "${dir}/icon.rc")
      if(MINGW)
        # windres forwards absolute -I arguments containing spaces incorrectly.
        set(icon "${CMAKE_CURRENT_BINARY_DIR}/${asset}.o")
        add_custom_command(OUTPUT "${icon}"
          COMMAND "${CMAKE_RC_COMPILER}" -O coff -i icon.rc -o "${icon}"
          DEPENDS "${resource}" "${dir}/${asset}.ico"
          WORKING_DIRECTORY "${dir}" VERBATIM)
        target_sources(${program} PRIVATE "${icon}")
      else()
        target_sources(${program} PRIVATE "${resource}")
        target_include_directories(${program} PRIVATE "${dir}")
        set_source_files_properties("${resource}" PROPERTIES OBJECT_DEPENDS "${dir}/${asset}.ico")
      endif()
    endfunction()
    pixelux_icon(LumenLake examples traveler)
    pixelux_icon(PixeluxGallery examples/gallery moth)
  endif()
  add_executable(PixeluxRuntime examples/runtime.cpp)
  target_link_libraries(PixeluxRuntime PRIVATE Pixelux::Pixelux)
  add_executable(PixeluxUI examples/ui.cpp)
  target_link_libraries(PixeluxUI PRIVATE lake_scene)
  if(MSVC)
    target_compile_options(PixeluxUI PRIVATE /utf-8)
  else()
    target_compile_options(PixeluxUI PRIVATE -Wall -Wextra -Wno-missing-field-initializers)
  endif()
  add_executable(PixeluxStarter examples/starter.cpp)
  target_link_libraries(PixeluxStarter PRIVATE Pixelux::Pixelux)
  if(MSVC)
    target_compile_options(LumenLake PRIVATE /utf-8)
  endif()
endif()

if(PROJECT_IS_TOP_LEVEL)
  include(CTest)
  if(BUILD_TESTING)
    option(PIXELUX_TEST_VULKAN "Run GPU tests with a hidden window" OFF)
    function(px_check suite)
      add_executable(px_${suite}_test tests/${suite}.cpp)
      target_link_libraries(px_${suite}_test PRIVATE ${ARGN})
      if(MSVC)
        target_compile_options(px_${suite}_test PRIVATE /utf-8)
      else()
        target_compile_options(px_${suite}_test PRIVATE -Wall -Wextra -Wno-missing-field-initializers)
      endif()
      add_test(NAME ${suite} COMMAND px_${suite}_test)
      set_tests_properties(${suite} PROPERTIES TIMEOUT 120)
    endfunction()
    foreach(suite IN ITEMS runtime animation tiles stream ui ui_design ui_controls ai content debug)
      px_check(${suite} Pixelux::Pixelux)
    endforeach()
    if(PIXELUX_WITH_PHYSICS)
      px_check(physics Pixelux::Pixelux)
    endif()
    if(PIXELUX_WITH_AUDIO)
      px_check(audio Pixelux::Pixelux)
    endif()
    if(PIXELUX_WITH_LUA)
      px_check(script Pixelux::Pixelux)
    endif()
    if(PIXELUX_BUILD_MODULES)
      px_check(simulation Pixelux::Modules)
      px_check(nature Pixelux::Nature)
    endif()
    if(PIXELUX_TEST_VULKAN)
      px_check(batch Pixelux::Pixelux)
      px_check(graph Pixelux::Pixelux)
      px_check(radiance Pixelux::Pixelux)
      px_check(material Pixelux::Pixelux)
      target_compile_definitions(px_graph_test PRIVATE TEST_SHADER="${CMAKE_CURRENT_SOURCE_DIR}/shaders/channel.comp.spv")
      if(PIXELUX_BUILD_DEMO)
        add_test(NAME runtime_integration COMMAND PixeluxRuntime --capture "${CMAKE_CURRENT_BINARY_DIR}/runtime.png")
        add_test(NAME ui_integration COMMAND PixeluxUI --capture "${CMAKE_CURRENT_BINARY_DIR}/ui.png")
        add_test(NAME ui_options COMMAND PixeluxUI --compact --settings --capture "${CMAKE_CURRENT_BINARY_DIR}/ui-options.png")
        add_test(NAME ui_modal COMMAND PixeluxUI --confirm --capture "${CMAKE_CURRENT_BINARY_DIR}/ui-modal.png")
      endif()
    endif()
    add_executable(pixelux_test tests/test.cpp)
    target_link_libraries(pixelux_test PRIVATE Pixelux::Pixelux)
    add_test(NAME canvas COMMAND pixelux_test)
    add_executable(pixelux_graphics_test tests/graphics.cpp)
    target_link_libraries(pixelux_graphics_test PRIVATE Pixelux::Pixelux)
    add_test(NAME graphics COMMAND pixelux_graphics_test)
    if(PIXELUX_BUILD_DEMO)
      px_check(ui_sample lake_scene)
      add_executable(pixelux_controls_test tests/gallery_controls.cpp)
      target_link_libraries(pixelux_controls_test PRIVATE gallery_demo)
      add_test(NAME gallery_controls COMMAND pixelux_controls_test)
    endif()
    if(PIXELUX_TEST_VULKAN)
      add_executable(pixelux_probe tests/probe.cpp)
      target_link_libraries(pixelux_probe PRIVATE Pixelux::Pixelux)
      add_test(NAME vulkan_pixels COMMAND pixelux_probe)
      add_executable(pixelux_effects_test tests/effects.cpp)
      target_link_libraries(pixelux_effects_test PRIVATE Pixelux::Pixelux)
      add_test(NAME vulkan_effects COMMAND pixelux_effects_test)
      if(PIXELUX_BUILD_DEMO)
        add_executable(pixelux_tour tests/tour.cpp)
        target_link_libraries(pixelux_tour PRIVATE lake_scene)
        add_test(NAME lake_replay COMMAND pixelux_tour)
        add_executable(pixelux_gallery_test tests/gallery.cpp)
        target_link_libraries(pixelux_gallery_test PRIVATE gallery_demo)
        add_test(NAME gallery_pairs COMMAND pixelux_gallery_test)
      endif()
    endif()
  endif()
endif()

option(PIXELUX_INSTALL "Enable the relocatable CMake SDK" ${PROJECT_IS_TOP_LEVEL})
if(PIXELUX_INSTALL)
  include(cmake/Install.cmake)
endif()




