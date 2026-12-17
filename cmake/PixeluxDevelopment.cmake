# Private build settings. No precompiled headers or compiler launchers are
# exported as usage requirements to games linking the installed libraries.
function(pixelux_accelerate target)
  if(PIXELUX_COMPILER_CACHE)
    find_program(launcher NAMES "${PIXELUX_COMPILER_CACHE}" NO_CACHE REQUIRED)
    set_property(TARGET ${target} PROPERTY CXX_COMPILER_LAUNCHER "${launcher}")
  endif()
  if(PIXELUX_USE_PCH AND ARGN)
    target_precompile_headers(${target} PRIVATE <vector> <string> <memory> <algorithm> ${ARGN})
  endif()
endfunction()

# Compare only optimized builds with release budgets. Pass 0 to disable one
# limit. The generated JSON is kept in the test's working directory.
function(pixelux_budget name target bytes ms)
  if(CMAKE_CONFIGURATION_TYPES OR CMAKE_BUILD_TYPE MATCHES "^(Release|MinSizeRel)$")
    set(configs)
    if(CMAKE_CONFIGURATION_TYPES)
      set(configs CONFIGURATIONS Release MinSizeRel)
    endif()
    add_test(NAME ${name} COMMAND "${CMAKE_COMMAND}"
      "-DPROGRAM=$<TARGET_FILE:${target}>" "-DARGS=${ARGN}" "-DREPORT=${name}.json"
      "-DMAX_BYTES=${bytes}" "-DMAX_MS=${ms}" -P "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/CheckBudget.cmake"
      ${configs})
    set_tests_properties(${name} PROPERTIES TIMEOUT 190 RUN_SERIAL TRUE LABELS "performance")
  endif()
endfunction()
