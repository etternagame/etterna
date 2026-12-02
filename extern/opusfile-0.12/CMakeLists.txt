
list(APPEND OPUSFILE_SRC
  "src/info.c"
  "src/internal.c"
  "src/opusfile.c"
  "src/stream.c")


source_group("Source Files" FILES ${OPUSFILE_SRC})

add_library("opusfile" STATIC ${OPUSFILE_SRC})

# set_property(TARGET "ogg" PROPERTY FOLDER "External Libraries")

# disable_project_warnings(ogg)
target_include_directories(opusfile PUBLIC include)

target_link_libraries(opusfile opus ogg)
