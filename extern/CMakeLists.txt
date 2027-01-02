# Disable all warnings for this directory
# Possible CMAKE_CXX_COMPILER_ID values: https://cmake.org/cmake/help/latest/variable/CMAKE_LANG_COMPILER_ID.html
if(MSVC)
    add_compile_options(/W0)
elseif(CMAKE_CXX_COMPILER_ID STREQUAL AppleClang)
    set_directory_properties(PROPERTIES XCODE_ATTRIBUTE_GCC_WARN_INHIBIT_ALL_WARNINGS YES)
else() # All remaining compilers
    add_compile_options(-w)
endif()

# Library Options
set(BUILD_SHARED_LIBS OFF) # Tell CMake to prefer static libs

# External Libraries
## Curl Specific Options
set(CURL_USE_LIBSSH2 OFF CACHE BOOL "" FORCE) # Disable curl libssh2
set(BUILD_CURL_EXE OFF CACHE BOOL "" FORCE)    # Tell curl not to build standalone binary
set(BUILD_TESTING OFF CACHE BOOL "" FORCE)     # Disable curl testing
set(CURL_USE_OPENSSL ON CACHE BOOL "" FORCE)  # Require OpenSSL
set(CURL_USE_LIBPSL OFF CACHE BOOL "" FORCE)
set(HTTP_ONLY OFF CACHE BOOL "" FORCE)
set(CURL_DISABLE_LDAP ON CACHE BOOL "" FORCE) # enabling LDAP messes with OpenSSL linking. hack around that
add_subdirectory(curl)

## SQLiteCpp
set(SQLITECPP_RUN_CPPCHECK OFF CACHE BOOL "" FORCE) # Disable SQLiteCpp static analysis
set(SQLITECPP_RUN_CPPLINT OFF CACHE BOOL "" FORCE)  # Disable SQLiteCpp lintiPng
add_subdirectory(SQLiteCpp)

## discord-rpc
if(SUPPORT_DISCORD_SDK)
    set(CLANG_FORMAT_CMD OFF CACHE BOOL "" FORCE)   # Disable discord clang-format
    set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)     # Disable discord examples
    add_subdirectory(discord)
    list(APPEND EXT_TARGETS discord)
endif()
## plog
set(PLOG_BUILD_SAMPLES OFF)
add_subdirectory(plog)


## Header Only
set(RAPIDJSON_BUILD_EXAMPLES OFF)
add_subdirectory(rapidjson)
add_subdirectory(stb)
add_subdirectory(miniz)

string(TOLOWER "${CMAKE_SYSTEM_PROCESSOR}" _proc)
if(_proc MATCHES "^(arm64|aarch64)$")
    # Used for providing ARM's NEON equivalents of x86_64 SSE SIMD instructions
    add_subdirectory(sse2neon)
endif()

set(JWT_SSL_LIBRARY OpenSSL)
add_subdirectory(jwt-cpp-0.6.0)

## Remaining Libraries
add_subdirectory(luajit)
add_subdirectory(muFFT)
add_subdirectory(glew-1.5.8)
add_subdirectory(pcre)
add_subdirectory(zlib)
add_subdirectory(mad-0.15.1b)
add_subdirectory(fmt)
add_subdirectory(boost/nowide)
add_subdirectory(filesystem)

## Vorbis depends on ogg
add_subdirectory(newogg)
add_subdirectory(newvorbis)
target_link_libraries(vorbis ogg)

## Opus
set(OPUS_HARDENING OFF CACHE BOOL "" FORCE)
set(OPUS_INSTALL_PKG_CONFIG_MODULE OFF CACHE BOOL "" FORCE)
add_subdirectory(opus-1.5.2)
add_subdirectory(opusfile-0.12)

if(WITH_VULKAN)
    add_subdirectory(vk-bootstrap)
    add_subdirectory(VulkanMemoryAllocator)
    list(APPEND EXT_TARGETS vk-bootstrap VulkanMemoryAllocator)
endif()

# Only enable crashpad if the user wants it.
if(WITH_CRASHPAD)
    add_subdirectory(crashpad)
endif()

if(MSVC)
    add_subdirectory(ffmpeg)
endif()

if(_proc STREQUAL "x86_64" AND UNIX AND NOT APPLE)
    add_subdirectory(ffmpeg)
endif()

## IDE Folder Organization
list(APPEND EXT_TARGETS
    SQLiteCpp sqlite3
    muFFT
    zlib libmad pcre
    ogg vorbis opus opusfile glfw
    fmt)

list(APPEND LUA_TARGETS luajit libluajit minilua buildvm)

## Sort all extern libraries to a IDE folder/filter
set_property(TARGET ${EXT_TARGETS} PROPERTY FOLDER "External Libraries")
set_property(TARGET ${LUA_TARGETS} PROPERTY FOLDER "External Libraries/Lua 5.1")
