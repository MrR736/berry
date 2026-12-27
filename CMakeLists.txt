cmake_minimum_required(VERSION 3.10)

project(Berry C)
set(CMAKE_C_STANDARD 99)

if (OFF)
  set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)
  set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)
  set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
endif()

set(BERRY_COC ${CMAKE_CURRENT_SOURCE_DIR}/tools/coc/coc)
set(BERRY_SOURCE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/src)
set(BERRY_CONFIG_DIR default CACHE FILEPATH "The directory of berry_conf.h.")
set(BERRY_CONFIG ${CMAKE_CURRENT_SOURCE_DIR}/${BERRY_CONFIG_DIR}/berry_conf.h)
set(BERRY_GENERATE ${CMAKE_CURRENT_SOURCE_DIR}/generate)

if (${CMAKE_HOST_WIN32})
  set(BERRY_COC python ${BERRY_COC})
endif ()

file(MAKE_DIRECTORY generate)

if(NOT WIN32)
  find_library(MATH_LIBRARY m)
else()
  set(MATH_LIBRARY "")
endif()

set(BERRY_CONF_FILE "${CMAKE_CURRENT_SOURCE_DIR}/default/berry_conf.h")

if(NOT EXISTS "${BERRY_CONF_FILE}")
    message(FATAL_ERROR "Berry configuration not found: ${BERRY_CONF_FILE}")
endif()

file(STRINGS "${BERRY_CONF_FILE}" BE_USE_BNI_MODULE_LINE REGEX "^[ \t]*#define[ \t]+BE_USE_BNI_MODULE[ \t]+[01]")

if(BE_USE_BNI_MODULE_LINE MATCHES "BE_USE_BNI_MODULE[ \t]+1")
    set(BE_USE_BNI_MODULE ON)
    message(STATUS "BNI objects enabled")
elseif(BE_USE_BNI_MODULE_LINE MATCHES "BE_USE_BNI_MODULE[ \t]+0")
    set(BE_USE_BNI_MODULE OFF)
    message(STATUS "BNI objects disabled")
else()
    message(FATAL_ERROR "BE_USE_BNI_MODULE must be defined as 0 or 1 in ${BERRY_CONF_FILE}")
endif()

file(STRINGS "${BERRY_CONF_FILE}" BE_USE_STATIC_BNI_LINE REGEX "^[ \t]*#define[ \t]+BE_USE_STATIC_BNI[ \t]+[01]")

if(BE_USE_STATIC_BNI_LINE MATCHES "BE_USE_STATIC_BNI[ \t]+1")
    set(BE_USE_STATIC_BNI ON)
    message(STATUS "BNI objects enabled")
elseif(BE_USE_STATIC_BNI_LINE MATCHES "BE_USE_STATIC_BNI[ \t]+0")
    set(BE_USE_STATIC_BNI OFF)
    message(STATUS "BNI objects disabled")
else()
    message(FATAL_ERROR "BE_USE_STATIC_BNI must be defined as 0 or 1 in ${BERRY_CONF_FILE}")
endif()

# berry library
file(GLOB SOURCES src/*.c)
add_library(libberry ${SOURCES})
target_include_directories(libberry PUBLIC src ${BERRY_CONFIG_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/include)

add_custom_target(berry-coc
  COMMAND ${BERRY_COC} -o ${BERRY_GENERATE} ${BERRY_SOURCE_DIR} -c ${BERRY_CONFIG}
  DEPENDS ${SOURCES} COMMAND_EXPAND_LISTS
  WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
  COMMENT "Generate coc objects"
)
add_dependencies(libberry berry-coc)

# berry default exe
file(GLOB SOURCES_EXE default/*.c)
add_executable(berry ${SOURCES_EXE})
target_link_libraries(berry PUBLIC libberry ${MATH_LIBRARY} ${CMAKE_DL_LIBS})
set_target_properties(berry PROPERTIES ENABLE_EXPORTS ON)

if(NOT WIN32)
  target_link_options(berry PRIVATE "-Wl,--export-dynamic")
endif()

if (BE_USE_BNI_MODULE)
  function(add_bni_module TARGET_NAME SOURCE_FILE)
    if(BE_USE_STATIC_BNI)
      add_library(${TARGET_NAME} STATIC ${SOURCE_FILE})
    else()
      add_library(${TARGET_NAME} SHARED ${SOURCE_FILE})
    endif()
    target_include_directories(${TARGET_NAME}
      PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
        ${CMAKE_CURRENT_SOURCE_DIR}/default
    )
    if(MSVC)
      target_compile_options(${TARGET_NAME} PRIVATE /W4)
    else()
      target_compile_options(${TARGET_NAME} PRIVATE -Wall -Wextra)
    endif()
    set_target_properties(${TARGET_NAME} PROPERTIES POSITION_INDEPENDENT_CODE ON)
  endfunction()

  add_bni_module(math-bni ${CMAKE_CURRENT_SOURCE_DIR}/examples/native/math_bni.c)
  add_bni_module(string-bni ${CMAKE_CURRENT_SOURCE_DIR}/examples/native/string_bni.c)
  add_bni_module(counter-bni ${CMAKE_CURRENT_SOURCE_DIR}/examples/native/counter_bni.c)
  if(BE_USE_STATIC_BNI)
    target_sources(berry PRIVATE examples/native/module.c)
    target_link_libraries(berry PRIVATE math-bni string-bni counter-bni)
  endif()
endif()