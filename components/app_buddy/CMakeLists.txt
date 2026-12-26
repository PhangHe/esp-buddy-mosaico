idf_component_register(SRCS "app_buddy.c"
    INCLUDE_DIRS "include"
    REQUIRES esp-gsp)
# Local wrapper: same Mosaico packaging contract, but compiles the bundle with
# FONT_CODEC a8_rle so the large CJK UI fits the 1 MiB ui_apps partition.
include("${CMAKE_CURRENT_LIST_DIR}/../../cmake/buddy_ui_bundle.cmake")
buddy_gsp_add_ui_bundle(${COMPONENT_LIB} "ui/main.json")
