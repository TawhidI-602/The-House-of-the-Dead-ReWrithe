# The HOTD1 prototype add-on's importer: its own library, no game code, no third-party code. archive.cpp (zip, CRC-32)
# and png.cpp are the project's own stand-alone files.
add_library(hotdp_import STATIC
    source.cpp sprites.cpp pack.cpp models.cpp
    ${PROJECT_SOURCE_DIR}/src/assets/archive.cpp
    ${PROJECT_SOURCE_DIR}/src/util/png.cpp)
target_include_directories(hotdp_import PUBLIC ${PROJECT_SOURCE_DIR}/src)
if(MSVC)
    target_compile_options(hotdp_import PRIVATE /W4 /utf-8 /fp:precise)
    target_compile_definitions(hotdp_import PUBLIC _CRT_SECURE_NO_WARNINGS)
else()
    target_compile_options(hotdp_import PRIVATE -Wall -Wextra -ffp-contract=off -fno-fast-math)
endif()
