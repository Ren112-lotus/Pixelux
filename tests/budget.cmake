cmake_minimum_required(VERSION 3.24)
# Force both failure paths with a child of predictable duration. Avoid relying
# on the size/speed of the development machine or of an actual game.
foreach(kind IN ITEMS bytes time)
  if(kind STREQUAL "bytes")
    set(limit -DMAX_BYTES=1)
    set(reason "Executable size")
  else()
    set(limit -DMAX_MS=1)
    set(reason "Median startup")
  endif()
  execute_process(COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=${CMAKE_COMMAND}" "-DARGS=-E;sleep;0.025"
    -DRUNS=1 "${limit}" -P "${CMAKE_CURRENT_LIST_DIR}/../cmake/CheckBudget.cmake"
    RESULT_VARIABLE status OUTPUT_VARIABLE out ERROR_VARIABLE err TIMEOUT 10)
  if(status STREQUAL "0" OR NOT err MATCHES "${reason}")
    message(FATAL_ERROR "Expected the ${kind} check to fail\n${out}\n${err}")
  endif()
endforeach()
