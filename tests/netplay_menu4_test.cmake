# module.online_menu4p (tests/CMakeLists.txt; GitHub #117): "4P Online" hosted from the game's own menu with two menu
# joiners (the script's host4:N starts the game only for N >= 2; tools/netplay_menu4_test.ps1): the host must start the
# game with the players its joiners got (before #117 it started with the menu's players setting and refused "Player 2's
# game is different at the start"). Hidden windows, muted, 127.0.0.1. Needs HOTD_TEST_ARCADE and HOTD_TEST_PC, else
# skipped (77).
cmake_minimum_required(VERSION 3.21)
set(arcade "$ENV{HOTD_TEST_ARCADE}")
set(pc "$ENV{HOTD_TEST_PC}")
if(NOT arcade OR NOT EXISTS "${arcade}" OR NOT pc OR NOT EXISTS "${pc}")
    message("SKIP online_menu4p: HOTD_TEST_ARCADE / HOTD_TEST_PC not set or missing")
    cmake_language(EXIT 77)
endif()
file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${WORK}")
execute_process(COMMAND powershell -NoProfile -ExecutionPolicy Bypass -File "${SOURCE}/tools/netplay_menu4_test.ps1" -Root "${SOURCE}"
                        -Exe "${EXE}" -Scratch "${WORK}" -Port 47982 -Joiners 2 -Frames 600 -Arcade "${arcade}" -Pc "${pc}"
                OUTPUT_VARIABLE out ERROR_VARIABLE err TIMEOUT 500 RESULT_VARIABLE rc)
message("${out}${err}")
if(NOT "${rc}" STREQUAL "0")
    cmake_language(EXIT 1)
endif()
file(REMOVE_RECURSE "${WORK}/pref_host" "${WORK}/pref_c1" "${WORK}/pref_c2")   # passed: the runs' settings folders go (each ~0.5 GB)
