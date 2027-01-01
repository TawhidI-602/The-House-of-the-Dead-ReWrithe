# The CTest suite (worker "tests", 2026-11-09; docs/testing.md "CTest"): `ctest -C Release` from the build folder.
#   label "unit":   hotd_unit, one CTest test per suite; no game data (CI runs these on Windows, Linux and macOS)
#   label "module": the game's headless runs with their pass rules (tests/module_test.cmake); they need the game files
#                   from the environment (HOTD_TEST_ARCADE: the arcade zip, HOTD_TEST_PC: the PC game's folder,
#                   HOTD_TEST_ES: a Spanish PC copy) and are skipped (CTest "Skipped") when those are not set.
# `ctest -C Release -L unit` runs the unit layer alone; tools/run_tests.ps1 / .sh build and run both with a summary.

set(HOTD_UNIT_SOURCES
    unit/main.cpp
    unit/test_util.cpp
    unit/test_launcher.cpp
    unit/test_lang.cpp
    unit/test_zombieplay.cpp
    unit/test_roster3.cpp
    unit/test_zombie_looks.cpp
    unit/test_wound_stage.cpp
    unit/test_gallery_blood.cpp
    unit/test_body_blood.cpp
    unit/test_h2idle.cpp
    unit/test_judgment.cpp
    unit/test_badfiles.cpp
    unit/test_savefail.cpp
    unit/test_setup_scaling.cpp
    unit/test_setuphints.cpp
    unit/test_mods.cpp
    unit/test_hudmods.cpp
    unit/test_packblood.cpp
    unit/test_effects_page.cpp
    unit/test_poolfloor.cpp
    unit/test_heel_lift.cpp
    unit/test_gunflash.cpp
    unit/test_worldhits.cpp
    unit/test_watersplash.cpp
    unit/test_held_weapon.cpp
    unit/test_syndy_legs.cpp
    unit/test_bodies_stay.cpp
    unit/test_nameentry.cpp
    unit/test_sprays.cpp
    unit/test_rig.cpp
    unit/test_rig_mix.cpp
    unit/test_horde_mix.cpp
    unit/test_gallery_clips.cpp
    unit/test_h2front.cpp
    unit/test_scene.cpp
    unit/test_modsfolder.cpp
    unit/test_modlog_writer.cpp
    unit/test_modrules.cpp
    unit/test_jpeg.cpp
    unit/test_files_vr_net.cpp
    unit/test_rollback.cpp
    unit/test_modes.cpp
    unit/test_charsel.cpp
    unit/test_charmaker.cpp
    unit/test_creator.cpp
    unit/test_hurt_sound.cpp
    unit/test_creator_blood.cpp
    unit/test_natpunch.cpp
    unit/test_gunfeedback.cpp
    unit/test_touch.cpp
    unit/test_menu_zoom.cpp
    unit/test_nav_repeat.cpp
    unit/test_fix_aspect.cpp
    unit/test_fix_f9.cpp
    unit/test_fix_vr_trigger.cpp
    unit/test_fix_pcfilm.cpp
    unit/test_fix_music_muted.cpp
    unit/test_fix_pause_focus.cpp
    unit/test_pause_pointer.cpp
    unit/test_slot_room.cpp
    unit/test_flicker.cpp
    unit/test_packcards.cpp
    unit/test_perf_compose.cpp
    unit/test_survival_dogs.cpp
    unit/test_survival_rounds.cpp
    unit/test_survival_walkers.cpp
    unit/test_shot_damage.cpp
    unit/test_survival_room.cpp
    unit/test_survival_scores.cpp
    unit/test_blink_smooth.cpp
    unit/test_blood_marks.cpp
    unit/test_blood_wounds.cpp
    unit/test_cut_flinch.cpp
    unit/test_cut_wounds.cpp
    unit/test_cut_stump.cpp
    unit/test_cut_stump.cpp
    unit/test_hair_strands.cpp
    unit/test_cut_wound_sizes.cpp
    unit/test_setup_layout.cpp
    unit/test_hotd2_import.cpp
    unit/test_hotd2_setup.cpp
    unit/test_hotd2_pc.cpp
    unit/test_hotd2_pc_form.cpp
    unit/test_hotd2_pc_disc.cpp
    unit/test_slugs.cpp
    unit/test_bats.cpp
    unit/test_hotd2_civfit.cpp
    unit/test_hotd2_petit.cpp
    unit/test_hotd2_scar.cpp
    unit/test_hotd2_lining.cpp
    unit/test_rename_retry.cpp
    unit/test_hotd2_belts.cpp
    unit/test_hotd2_samson.cpp
    unit/test_rig_loose.cpp
    unit/test_wound_fit.cpp
    unit/test_hotd2_pcclips.cpp
    unit/test_hotd2_creator.cpp
    unit/test_hotd2_creatures.cpp
    unit/test_hotd2_murrer.cpp
    unit/test_hotd2_rogan.cpp
    unit/test_hotd2_keith.cpp
    unit/test_hotdp.cpp
    unit/test_hotdp_pack.cpp
    unit/test_hotdp_kenfis.cpp
    unit/test_hotdp_models.cpp
    unit/test_song_pick.cpp
    unit/test_sound_sources.cpp)
add_executable(hotd_unit ${HOTD_UNIT_SOURCES})
# the game's objects (everything but main.cpp: nothing in them needs it), the same ones hotd links
target_link_libraries(hotd_unit PRIVATE hotd_game_obj hotd2_import hotdp_import)
# the prototype importer's (the same)
add_executable(hotdp_build EXCLUDE_FROM_ALL tools/hotdp_build.cpp)
target_link_libraries(hotdp_build PRIVATE hotdp_import)
set_target_properties(hotdp_build PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})
# the HOTD2 importer's test tool (the developer's own dump; never packaged): built only when asked for
# (hotd1_engine.cpp: the importer's HOTD1 side, read by the engine's own loaders)
add_executable(hotd2_check EXCLUDE_FROM_ALL hotd2/hotd2_check.cpp)
target_link_libraries(hotd2_check PRIVATE hotd2_import hotd_game_obj)
if(WIN32)
    target_link_libraries(hotd2_check PRIVATE psapi)
endif()
set_target_properties(hotd2_check PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})
if(MSVC)
    target_compile_options(hotd2_check PRIVATE /W4 /utf-8 /fp:precise)
endif()
target_include_directories(hotd_unit PRIVATE ${CMAKE_SOURCE_DIR}/src ${CMAKE_CURRENT_SOURCE_DIR}/unit)
target_compile_definitions(hotd_unit PRIVATE HOTD_UNIT_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
set_target_properties(hotd_unit PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})
if(MSVC)
    target_compile_options(hotd_unit PRIVATE /W4 /utf-8 /wd4127 /fp:precise)
    target_link_options(hotd_unit PRIVATE /STACK:8388608)
    if(HOTD_OPENXR)
        target_link_options(hotd_unit PRIVATE "/DELAYLOAD:openxr_loader.dll")
    endif()
else()
    target_compile_options(hotd_unit PRIVATE -Wall -Wextra -Wno-unused-parameter -Wno-missing-field-initializers
                           -ffp-contract=off -fno-fast-math)
    set_target_properties(hotd_unit PROPERTIES BUILD_RPATH "${_hotd_rpath}")
endif()
if(WIN32)
    add_custom_command(TARGET hotd_unit POST_BUILD
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "$<TARGET_FILE:SDL3::SDL3-shared>" "$<TARGET_FILE_DIR:hotd_unit>"
        VERBATIM)
endif()

# one CTest test per suite (a new suite: add its name here). "langdone" (the translations' to-do: keys of en.txt not
# translated yet) is labelled "translation", not "unit": a gap for the translators, not a fault (CI leaves it out)
set(HOTD_UNIT_SUITES util launcher lang mods modsfolder hudmods rig rigloose woundfit files vr net rollback typing weapons survival evdev charsel gunfeedback charmaker creator fixes touch flicker menuzoom perf zombieplay blood_marks packblood effects_page setup_layout setup_layout_archive packcards poolfloor heel_lift gunflash rigmix packparts sprays worldhits watersplash held_weapon bodies_stay nameentry hotd2 wound_stage gallery_blood body_blood h2idle hurt_sound zombie_looks roster3 slugs bats h2creatures judgment song_pick sound_sources savefail setuphints setup_scaling shotdamage hotdp rename_retry)
set(HOTD_UNIT_TRANSLATION_SUITES langdone)
foreach(s ${HOTD_UNIT_SUITES} ${HOTD_UNIT_TRANSLATION_SUITES})
    set(_label unit)
    if(s IN_LIST HOTD_UNIT_TRANSLATION_SUITES)
        set(_label translation)
    endif()
    add_test(NAME ${_label}.${s} COMMAND hotd_unit ${s})
    set_tests_properties(${_label}.${s} PROPERTIES LABELS ${_label} TIMEOUT 120
        ENVIRONMENT "HOTD_UNIT_SOURCE=${CMAKE_SOURCE_DIR}")
endforeach()
# the native Wii Remote protocol's own test (tests/wiimote_test.cpp: report decoding, button edges, the four-point
# calibration, settings; no hardware): a unit test on every platform, built with hotd_unit (so CI's and
# tools/run_tests' "--target hotd_unit" build it too)
if(TARGET hotd_wiimote_test)
    add_dependencies(hotd_unit hotd_wiimote_test)
    add_test(NAME unit.wiimote COMMAND hotd_wiimote_test WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(unit.wiimote PROPERTIES LABELS unit TIMEOUT 60)
endif()

# ---- the module layer: the game's headless runs (they need the game files: HOTD_TEST_ARCADE, HOTD_TEST_PC, ...;
# skipped without them). Each: name, the files it needs, timeout (s), arguments, the lines that must appear. The
# numbers are the regression numbers of the chapter runs (the game's behaviour must not change: a different runtime
# fails the test; a deliberate change updates the number here with its reason)
set(HOTD_MODULE_SCRIPT ${CMAKE_CURRENT_SOURCE_DIR}/module_test.cmake)
set(HOTD_DATA_ARGS --arcade @ARCADE@ --pc @PC@)
set(HOTD_C1 --frames 40000 --autofire --mute --lives-kept 1)
set(HOTD_CH --strict --autofire --lives-kept 1 --mute --frames 60000 --default-route)
# hotd_module(<name> NEED <arcade pc es harness> TIMEOUT <s> ARGS <..> PASS <regex ..> [ARGS2 <..> PASS2 <..>]
#             [ENVS <K=V ..>] [RESULT <file> RESULT_PASS <regex>] [LABELS <extra labels>])
function(hotd_module name)
    cmake_parse_arguments(M "" "TIMEOUT;RESULT;RESULT_PASS" "NEED;ARGS;PASS;ARGS2;PASS2;ENVS;LABELS" ${ARGN})
    if(NOT M_TIMEOUT)
        set(M_TIMEOUT 600)
    endif()
    set(extra "")
    if(M_ARGS2)
        list(JOIN M_ARGS2 "#|#" a2)
        list(JOIN M_PASS2 "#|#" p2)
        list(APPEND extra -DPAIR=1 "-DARGS2=${a2}" "-DPASS2=${p2}")
    endif()
    if(M_RESULT)
        list(APPEND extra "-DRESULT=${M_RESULT}" "-DRESULT_PASS=${M_RESULT_PASS}")
    endif()
    list(JOIN M_ARGS "#|#" a)
    list(JOIN M_PASS "#|#" p)
    list(JOIN M_NEED "#|#" n)
    list(JOIN M_ENVS "#|#" e)
    add_test(NAME module.${name}
        COMMAND ${CMAKE_COMMAND} "-DEXE=$<TARGET_FILE:hotd>" -DNAME=${name} "-DWORK=${CMAKE_BINARY_DIR}/module_tests/${name}"
                "-DARGS=${a}" "-DPASS=${p}" "-DNEED=${n}" "-DENVS=${e}" -DTIMEOUT=${M_TIMEOUT} ${extra} -P ${HOTD_MODULE_SCRIPT})
    set_tests_properties(module.${name} PROPERTIES LABELS "module;${M_LABELS}" SKIP_RETURN_CODE 77
        TIMEOUT ${M_TIMEOUT} RUN_SERIAL FALSE)
endfunction()

# the input test (docs/testing.md 1): every input path, its results file's last line "N checks, 0 failed"
hotd_module(input NEED arcade harness TIMEOUT 2400
    ARGS --arcade @ARCADE@ --pc @HARNESS@ --input-test @WORK@/input.txt
    RESULT @WORK@/input.txt RESULT_PASS "^[0-9]+ checks, 0 failed$")
# the input test's watchdog from its very first step, in the launcher with no game loaded yet: its "where it stopped"
# line must be written, not crash (2026-12-24: the 30 s progress line of a loaded run read the runtime that was not there)
add_test(NAME module.input_watchdog
    COMMAND ${CMAKE_COMMAND} "-DEXE=$<TARGET_FILE:hotd>" "-DWORK=${CMAKE_BINARY_DIR}/module_tests/input_watchdog"
            -P ${CMAKE_CURRENT_SOURCE_DIR}/input_watchdog_test.cmake)
set_tests_properties(module.input_watchdog PROPERTIES LABELS module SKIP_RETURN_CODE 77 TIMEOUT 300)
# a chapter's start: three lives show three lamps
add_test(NAME module.lamps_start
    COMMAND ${CMAKE_COMMAND} "-DEXE=$<TARGET_FILE:hotd>" "-DWORK=${CMAKE_BINARY_DIR}/module_tests/lamps_start"
            -P ${CMAKE_CURRENT_SOURCE_DIR}/lamps_start_test.cmake)
set_tests_properties(module.lamps_start PROPERTIES LABELS module SKIP_RETURN_CODE 77 TIMEOUT 150)
# both players out of lives: their CONTINUE? apart
add_test(NAME module.continue_places
    COMMAND ${CMAKE_COMMAND} "-DEXE=$<TARGET_FILE:hotd>" "-DWORK=${CMAKE_BINARY_DIR}/module_tests/continue_places"
            -P ${CMAKE_CURRENT_SOURCE_DIR}/continue_places_test.cmake)
set_tests_properties(module.continue_places PROPERTIES LABELS module SKIP_RETURN_CODE 77 TIMEOUT 150)
# the setup's HOTD2 Add-on page, hidden, with the developer's own dump (HOTD_TEST_HOTD2; skipped without it)
add_test(NAME module.addon_page
    COMMAND ${CMAKE_COMMAND} "-DEXE=$<TARGET_FILE:hotd>" "-DWORK=${CMAKE_BINARY_DIR}/module_tests/addon_page"
            -P ${CMAKE_CURRENT_SOURCE_DIR}/addon_page_test.cmake)
set_tests_properties(module.addon_page PROPERTIES LABELS module SKIP_RETURN_CODE 77 TIMEOUT 900)
# flicker (2026-12-17; render/flicker.h): the Chapter 1 double doors' seam (PC models, 4:3, frames 6890..6930: it flickered
# between the two leaves, 11 frames) must report no flicker at all
hotd_module(flicker_door_seam NEED arcade pc TIMEOUT 300
    ARGS ${HOTD_DATA_ARGS} --render --size 640x480 --chapter 1 --frames 6931 --autofire --lives-kept 1 --mute --default-route --models pc
    ENVS HOTD_FLICKER=1 HOTD_FLICKER_FROM=6890 HOTD_FLICKER_TO=6930
    PASS "flicker: 41 frames fed, 0 frames flickering [(]tie 0, visibility 0, lod 0, edge 0[)]")
# the arcade game, both model sets (the regression numbers)
foreach(m arcade pc)
    if(m STREQUAL "arcade")
        set(r1 16350)
    else()
        set(r1 16427)
    endif()
    hotd_module(chapter1_${m} NEED arcade pc TIMEOUT 600 ARGS ${HOTD_DATA_ARGS} ${HOTD_C1} --models ${m}
        PASS "[[]runtime ${r1}[]] chapter 1 ended")
    hotd_module(chapter2_${m} NEED arcade pc TIMEOUT 900 ARGS ${HOTD_DATA_ARGS} --chapter 2 ${HOTD_CH} --models ${m}
        PASS "[[]runtime 16550[]] chapter 2 ended" "[[]runtime 48114[]] chapter 3 ended")
    hotd_module(chapter3_${m} NEED arcade pc TIMEOUT 900 ARGS ${HOTD_DATA_ARGS} --chapter 3 ${HOTD_CH} --models ${m}
        PASS "[[]runtime 27279[]] chapter 3 ended")
    hotd_module(chapter4_${m} NEED arcade pc TIMEOUT 900 ARGS ${HOTD_DATA_ARGS} --chapter 4 ${HOTD_CH} --models ${m}
        PASS "[[]runtime 28083[]] chapter 4 ended" "[[]runtime 34967[]] the ending is over")
endforeach()
# Shot Damage (GitHub #65, docs/shot_damage.md): the whole game from Chapter 1 at both ends of the range: every boss
# still dies and the scripts go on to the ending (at 25% the Chariot once ran out of plates with life left). The frame
# numbers are these runs' own: a change to what a shot takes moves them. The "no place" line is the game's end
# really refusing the arcade table (not only the notice at the start)
foreach(sd 25 400)
    if(sd EQUAL 25)
        set(end 151908)
    else()
        set(end 73714)
    endif()
    hotd_module(shot_damage_${sd} NEED arcade pc TIMEOUT 900 ARGS ${HOTD_DATA_ARGS} --strict --autofire --lives-kept 1
        --mute --default-route --chapter 1 --frames 160000 --shot-damage ${sd}
        PASS "shot damage: ${sd}%: no high scores this game" "[[]runtime ${end}[]] the ending is over"
             "ranking: a cheat was on, no place")
endforeach()
# .. with faster shots at 400% the Hanged Man takes a killing shot before he is back from the bats: without the guard
# that keeps him 1 hit point until then, Chapter 4 never goes on
hotd_module(shot_damage_400_rapid NEED arcade pc TIMEOUT 900 ARGS ${HOTD_DATA_ARGS} --strict --autofire --autofire-every 7
    --lives-kept 1 --mute --default-route --chapter 1 --frames 160000 --shot-damage 400
    PASS "[[]runtime 70001[]] the ending is over")
# .. and online the host's value is every PC's: the joiner takes it and both stay in step
hotd_module(shot_damage_online NEED arcade pc TIMEOUT 900
    ARGS ${HOTD_DATA_ARGS} ${HOTD_C1} --host 127.0.0.1:47918 --code UNIT-TEST-4 --players 2 --shot-damage 400
    PASS "shot damage: 400%: no high scores this game" "NET: result=ok .*desync_frame=-1 "
    ARGS2 ${HOTD_DATA_ARGS} ${HOTD_C1} --join 127.0.0.1:47918 --code UNIT-TEST-4
    PASS2 "shot damage: 400%: no high scores this game" "NET: result=ok .*desync_frame=-1 ")
# rigswap (2026-12-19, docs/rigged_characters.md): Chapter 1 drawn with the test mannequin (numbered bones: matched by
# the shape) in place of the people and the zombies: the rig loads, every bone the retarget needs is found, the bodies are
# posed and drawn, and the chapter's runtime is the game's own (drawing only)
hotd_module(rigswap_chapter1 NEED arcade pc TIMEOUT 1200
    ARGS ${HOTD_DATA_ARGS} --render --size 320x240 ${HOTD_C1} --rig-test-mod @WORK@/mods
    ENVS HOTD_RIG_TIMING=1
    PASS "[[]runtime 16350[]] chapter 1 ended" "mods: rigtest: rig: .*mannequin.gltf: 26 joints" "joint.Bone_[0-9]+ = upperarm_l   ; shape"
         "joint.Bone_[0-9]+ = toe_r   ; shape" "rigswap: [0-9.]+ ms a frame posing")
# Survival: 10 rounds, the shop, the weapons (the self-test's own verdict)
hotd_module(survival10 NEED arcade pc TIMEOUT 600 ARGS ${HOTD_DATA_ARGS} --survival-test 10
    PASS "SURVIVAL TEST: result=ok arena=courtyard round=10")
# Survival past round 26 (survcrash: a pose block lost per body filled the arcade heap: "memory allocation error" at
# round 26 in every arena; game.h freeBlendTo)
hotd_module(survival30 NEED arcade pc TIMEOUT 600 ARGS ${HOTD_DATA_ARGS} --survival-test 30
    PASS "SURVIVAL TEST: result=ok arena=courtyard round=30")
set(_special_names dogs slugs monkeys bats axes harris falling)
# how the special kinds come with nobody shooting (user 2026-12-24): far enough, ahead, on the picture, time to answer
foreach(k RANGE 6)
    list(GET _special_names ${k} name)
    foreach(a courtyard dining platform roof)
        hotd_module(arrive_${name}_${a} NEED arcade pc TIMEOUT 300
            ARGS ${HOTD_DATA_ARGS} --mute --frames 12000 --survival-test 1 --survival ${a} --players 1 --bot 1
            ENVS HOTD_SURVIVAL_SPECIAL_KIND=${k} HOTD_SURVIVAL_DOG_WAVE=1 HOTD_SURVIVAL_CHECK=1 HOTD_SURVIVAL_CHECK_NOFIRE=1
            PASS "SURVIVAL CHECK: ok kind=${name} "
            LABELS special)
    endforeach()
endforeach()
# The Typing of the Dead 0: a boss sentence is one shot, whatever that shot did (30 to 62 until 2027-01-01), and the boss still dies of them
foreach(b chariot hangedman hermit magician)
    hotd_module(typing_${b} NEED arcade pc TIMEOUT 300
        ARGS ${HOTD_DATA_ARGS} --mute --frames 11000 --totd-test --lives-kept 1 --boss-mode ${b}
        PASS "sentences, at most 1 shot.s. each" "BOSS MODE: result=cleared")
endforeach()
# normal rounds: every creature walks in, none in the air (every spawn Ebitan A, the one that leapt until 2026-12-24)
foreach(a courtyard dining platform roof)
    hotd_module(walk_${a} NEED arcade pc TIMEOUT 300
        ARGS ${HOTD_DATA_ARGS} --mute --frames 30000 --survival-test 3 --survival ${a}
        ENVS HOTD_SURVIVAL_TYPE=3 HOTD_SURVIVAL_CHECK=1
        PASS "SURVIVAL CHECK: ok kind=normal round=3 " "SURVIVAL TEST: result=ok arena=${a} round=3"
        LABELS special)
endforeach()
# Syndy walks her own walk (game/syndy_arms.cpp): the elbows and hands clear of her body, the feet at the floor
hotd_module(walk_syndy NEED arcade pc TIMEOUT 300
    ARGS ${HOTD_DATA_ARGS} --mute --frames 30000 --survival-test 2 --survival courtyard
    ENVS HOTD_SURVIVAL_TYPE=10 HOTD_SURVIVAL_CHECK=1
    PASS "SURVIVAL CHECK: ok kind=normal round=2 " "SURVIVAL SYNDY: ok" "SURVIVAL TEST: result=ok arena=courtyard round=2"
    LABELS special)
# .. waits standing as her intro leaves her and strikes with Gilmore's hammer blows (nobody shoots: she comes up to the player)
hotd_module(hammer_syndy NEED arcade pc TIMEOUT 300
    ARGS ${HOTD_DATA_ARGS} --mute --frames 2600 --survival courtyard --survival-cap 1 --lives-kept 1
    ENVS HOTD_SURVIVAL_TYPE=10 HOTD_SURVIVAL_CHECK=1
    PASS "SURVIVAL SYNDY HAMMER: ok"
    LABELS special)
# .. and tackles with the arm gone that has her mallet (6), swings with the other gone (4): one shot as she walks up
foreach(arm "6;NO MALLET" "4;ONE HAND")
    list(GET arm 0 role)
    list(GET arm 1 word)
    hotd_module(arm_syndy_${role} NEED arcade pc TIMEOUT 300
        ARGS ${HOTD_DATA_ARGS} --mute --frames 2600 --survival courtyard --survival-cap 1 --lives-kept 1 --autofire --autofire-every 60
        ENVS HOTD_SURVIVAL_TYPE=10 HOTD_SURVIVAL_CHECK=1 HOTD_AIM_ROLE=${role} HOTD_AUTOFIRE_START=599 HOTD_AUTOFIRE_STOP=602
        PASS "SURVIVAL SYNDY ${word}: ok"
        LABELS special)
endforeach()
# .. and stands still in her pose, till it is her turn (three come, one strikes at a time)
hotd_module(still_syndy NEED arcade pc TIMEOUT 300
    ARGS ${HOTD_DATA_ARGS} --mute --frames 4000 --survival courtyard --survival-cap 3 --lives-kept 1
    ENVS HOTD_SURVIVAL_TYPE=10 HOTD_SURVIVAL_CHECK=1 HOTD_SURVIVAL_START_WAVE=3
    PASS "SURVIVAL SYNDY SLIDE: ok"
    LABELS special)
# .. and with both arms shot off she still has an attack (Gilmore's set has none)
# (9,000 frames: user's yes 2026-12-30; with her arms forward of her thighs both are off by 6,500, before by 5,000)
hotd_module(armless_syndy NEED arcade pc TIMEOUT 300
    ARGS ${HOTD_DATA_ARGS} --mute --frames 9000 --survival courtyard --lives-kept 1 --autofire --autofire-every 40
    ENVS HOTD_SURVIVAL_TYPE=10 HOTD_SURVIVAL_CHECK=1 HOTD_SURVIVAL_START_WAVE=9
    PASS "SURVIVAL SYNDY ARMLESS: ok"
    LABELS special)
# a cut creature's chest torn to its last wound takes the head and both arms at once (game/cut_gore.cpp cut_chest_torn; every shot at
# the chest, round 10: they live through it)
foreach(t 5 10 52 66)
    hotd_module(torn_cut_${t} NEED arcade pc TIMEOUT 300
        ARGS ${HOTD_DATA_ARGS} --mute --frames 12000 --survival-test 10 --survival courtyard
        ENVS HOTD_SURVIVAL_TYPE=${t} HOTD_SURVIVAL_CHECK=1 HOTD_SURVIVAL_START_WAVE=9 HOTD_AIM_ROLE=1
        PASS "SURVIVAL CUT: ok" "SURVIVAL TEST: result=ok arena=courtyard round=10"
        LABELS special)
endforeach()
# with Bodies Stay a body is drawn once, in the frame its task ends too (game/bodies_stay.cpp; Syndy's fitted falls: two bodies)
hotd_module(bodies_once NEED arcade pc TIMEOUT 300
    ARGS ${HOTD_DATA_ARGS} --mute --mod bodies-stay --frames 4200 --survival courtyard --lives-kept 1 --autofire --autofire-every 40
    ENVS HOTD_SURVIVAL_TYPE=10 HOTD_BODIES_TRACE=1
    PASS "bodies 4[01][0-9][0-9]: [1-9][0-9]* kept, [0-9]+ held, 0 twice"
    LABELS special)
# .. and never left out: the game's bodies blink before they go, Disiprin's while it still settles (user 2026-12-30)
hotd_module(bodies_blink NEED arcade pc TIMEOUT 300
    ARGS ${HOTD_DATA_ARGS} --mute --mod bodies-stay --frames 4200 --survival courtyard --lives-kept 1 --autofire --autofire-every 40
    ENVS HOTD_SURVIVAL_TYPE=52 HOTD_BODIES_TRACE=1
    PASS "bodies 4[01][0-9][0-9]: [1-9][0-9]* kept, [0-9]+ held, 0 twice, 0 gone"
    LABELS special)
# the cut Lubin, shot, falls where he stands (game/survival_room.h)
hotd_module(fall_lubin NEED arcade pc TIMEOUT 300
    ARGS ${HOTD_DATA_ARGS} --mute --frames 3000 --survival courtyard --lives-kept 1 --autofire --autofire-every 40
    ENVS HOTD_SURVIVAL_TYPE=39 HOTD_SURVIVAL_CHECK=1
    PASS "SURVIVAL LUBIN: ok"
    LABELS special)
# LEFT only goes down, 1-4 players, a normal round of creatures that come in groups (the special rounds' own tests
# check it too)
foreach(n 1 2 3 4)
    hotd_module(left_${n}p NEED arcade pc TIMEOUT 300
        ARGS ${HOTD_DATA_ARGS} --mute --frames 30000 --survival-test 3 --survival courtyard --players ${n}
        ENVS HOTD_SURVIVAL_TYPE=41 HOTD_SURVIVAL_CHECK=1
        PASS "SURVIVAL CHECK: ok kind=normal round=3 " "SURVIVAL TEST: result=ok arena=courtyard round=3"
        LABELS special)
endforeach()
# Survival's special rounds (game/survival_check.h): each kind forced as round 1, each arena, 1 and 4 players: cleared,
# nothing stalled, the banner names what came, 10-15 enemies, Max Ammo for every seat; Harris throws from where he can
# be seen, the falling Ebitans are on the picture while they can hit (docs/survival.md "Checking the special rounds")
set(_special dogs slugs monkeys bats axes harris falling)
foreach(k RANGE 6)
    list(GET _special ${k} name)
    foreach(a courtyard dining platform roof)
        foreach(n 1 4)
            hotd_module(special_${name}_${a}_${n}p NEED arcade pc TIMEOUT 300
                ARGS ${HOTD_DATA_ARGS} --mute --frames 12000 --survival-test 1 --survival ${a} --players ${n} --bot 1
                ENVS HOTD_SURVIVAL_SPECIAL_KIND=${k} HOTD_SURVIVAL_DOG_WAVE=1 HOTD_SURVIVAL_CHECK=1
                PASS "SURVIVAL CHECK: ok kind=${name} " "SURVIVAL TEST: result=ok arena=${a} round=1"
                LABELS special)
        endforeach()
    endforeach()
endforeach()
# .. and with a seat joining in the middle of the round (the courtyard, at game frame 310: the round starts at 110): the
# 2nd into a game of one, the 4th into a game of three; it is in play at the clear and gets Max Ammo too
foreach(k RANGE 6)
    list(GET _special ${k} name)
    foreach(c 1:2 3:4)
        string(SUBSTRING ${c} 0 1 n)
        string(SUBSTRING ${c} 2 1 j)
        math(EXPR seats "${n} + 1")
        hotd_module(special_join_${name}_${j}p NEED arcade pc TIMEOUT 300
            ARGS ${HOTD_DATA_ARGS} --mute --frames 12000 --survival-test 1 --survival courtyard --players ${n} --start-at ${j}:310 --bot 1
            ENVS HOTD_SURVIVAL_SPECIAL_KIND=${k} HOTD_SURVIVAL_DOG_WAVE=1 HOTD_SURVIVAL_CHECK=1
            PASS "player ${j} joins" "SURVIVAL CHECK: ok kind=${name} .* seats=${seats}" "SURVIVAL TEST: result=ok"
            LABELS special)
    endforeach()
endforeach()
# .. and online: the 4th seat (the second PC's second) joins mid-round, both PCs alike (Harris and the falling Ebitans:
# the two Survival moves its own way)
set(_port 47920)
foreach(k 5 6)
    list(GET _special ${k} name)
    math(EXPR _port "${_port} + 1")
    hotd_module(special_online_${name} NEED arcade pc TIMEOUT 600
        ARGS ${HOTD_DATA_ARGS} --autofire --lives-kept 1 --mute --frames 12000 --survival-test 1 --survival courtyard --players 3
             --start-at 4:300 --host 127.0.0.1:${_port} --code UNIT-TEST-3
        PASS "player 4 in play" "SURVIVAL CHECK: ok kind=${name} .* seats=4" "NET: result=ok"
        ARGS2 ${HOTD_DATA_ARGS} --autofire --lives-kept 1 --mute --frames 12000 --survival-test 1 --start-at 4:300
             --join 127.0.0.1:${_port} --code UNIT-TEST-3
        PASS2 "SURVIVAL CHECK: ok kind=${name} " "NET: result=ok"
        ENVS HOTD_SURVIVAL_SPECIAL_KIND=${k} HOTD_SURVIVAL_DOG_WAVE=1 HOTD_SURVIVAL_CHECK=1
        LABELS special)
endforeach()
# The Typing of the Dead 0: each chapter's quick self-test (its PASS line, every thrown thing prompted in time)
foreach(c 1 2 3 4)
    hotd_module(totd_chapter${c} NEED arcade pc TIMEOUT 600 ARGS ${HOTD_DATA_ARGS} --totd-test --chapter ${c}
        PASS "TOTD TEST: chapter ${c} over" "TOTD TEST: PASS" "TOTD PROMPT CHECK: [0-9]+ thrown things on the screen, [0-9]+ prompted within 20 frames, [0-9]+ later, 0 not within"
             "TOTD FLICKER: 0 boxes gone and back within 60 frames [(]blinks[)], 0 quick keys")
endforeach()
# Boss Mode: each boss cleared
foreach(b chariot hangedman hermit magician)
    hotd_module(boss_${b} NEED arcade pc TIMEOUT 600 ARGS ${HOTD_DATA_ARGS} ${HOTD_C1} --boss-mode ${b}
        PASS "BOSS MODE: result=cleared")
endforeach()
# PC Mode, 2P, 4P, Sonic Mode (chapter 1)
hotd_module(pcmode_chapter1 NEED arcade pc ARGS ${HOTD_DATA_ARGS} ${HOTD_C1} --pc-char 0 PASS "[[]runtime 16933[]] chapter 1 ended")
hotd_module(players2_chapter1 NEED arcade pc ARGS ${HOTD_DATA_ARGS} ${HOTD_C1} --start-at 2:600 PASS "[[]runtime 17340[]] chapter 1 ended")
hotd_module(players4_chapter1 NEED arcade pc ARGS ${HOTD_DATA_ARGS} ${HOTD_C1} --players 4 PASS "[[]runtime 22283[]] chapter 1 ended")
hotd_module(sonic_frenzy_chapter1 NEED arcade pc ARGS ${HOTD_DATA_ARGS} ${HOTD_C1} --sonic-mode frenzy PASS "[[]runtime 16350[]] chapter 1 ended")
# Horde (the unreleased mode; only where its code is built)
# (modfix 2026-11-10: 23775 was the tests merge's, before hordepub's Horde (pickups, upgrades, standing creatures:
# 25627) and survhand's Magician's Hand (6 + 5 x 6 shots, 550 %, auto rank 6, kept empty until Ammo / Max Ammo: the
# Hand is the same weapon in Horde, whose Hand pickups and Max Ammo upgrades fill it): 24256, 2 researchers saved;
# 2026-12-17 horde2: 24255, one frame shorter: a copy's heading turns at most 0x600 a frame toward its trail (#127 polish), the user's OK)
# 2026-12-20 hordedet: 22746 (was 22575): the Hand's bolts meet the arcade world's walls headless too (game/stage_walls.h), as
# drawn runs always did; the user's OK ("Correct fix, update test")
# 2027-01-01 hordevariety: 22816 (was 22040): every section mixes its creatures, the cut ones among them; the same run without the
# change still ends at 22040; the user's OK
if(HOTD_UNRELEASED)
    hotd_module(horde_chapter1 NEED arcade pc ARGS ${HOTD_DATA_ARGS} ${HOTD_C1} --horde-mode normal PASS "[[]runtime 22816[]] chapter 1 ended")
    # hordedet: drawn, the same game (drawing must never change it: replays, online, these tests); the Hand's walls
    hotd_module(horde_chapter1_render NEED arcade pc TIMEOUT 900 ARGS ${HOTD_DATA_ARGS} --render --size 320x240 ${HOTD_C1} --horde-mode normal
        PASS "[[]runtime 22816[]] chapter 1 ended" "weapons: chapter 1's stage walls: [0-9]+ triangles")
endif()
# GitHub issues, checked in the game itself (ghissues 2026-12-25)
# #101: Horde Chapter 4 with the Magician's Hand doing 20x damage (a test mod): the Hangedman's rematch killed before the
# bats; the chapter must still end
if(HOTD_UNRELEASED)
    file(WRITE ${CMAKE_BINARY_DIR}/test_mods/bighand/mod.ini "[mod]\nname = bighand\n")
    file(WRITE ${CMAKE_BINARY_DIR}/test_mods/bighand/weapons/weapons.ini "[hand]\ndamage = 2000\n")
    hotd_module(horde_hangedman_oneshot NEED arcade pc TIMEOUT 300
        ARGS ${HOTD_DATA_ARGS} --mods-dir ${CMAKE_BINARY_DIR}/test_mods --mod bighand --horde-mode normal --chapter 4 --strict
             --default-route --autofire --lives-kept 1 --mute --frames 30000
        ENVS HOTD_WEAPONS_FORCE=5 HOTD_WEAPONS_FORCE_KEEP=1
        PASS "weapons.ini: 1 values" "[[]runtime [0-9]+[]] the ending is over")
endif()
# #47: a Chapter Retry in the last chapter keeps the researchers' tally (the bonus room's condition)
hotd_module(chapter_retry_rescues NEED arcade pc ARGS ${HOTD_DATA_ARGS} --chapter 3 --strict --default-route --autofire
        --lives-kept 1 --mute --frames 31000 --chapter-retry
    ENVS HOTD_RETRY_AT=30000
    PASS "chapter 4 starts [(]event 0, rescued 1 of 2[)]" "Chapter Retry: chapter 4 again .*rescued 1 of 2")
# #44: with Ctrl + SKIDMARX on, the main menu's groups still open (here Extras)
hotd_module(skidmarx_menu NEED arcade pc ARGS ${HOTD_DATA_ARGS} --mute --no-title --shot-dir @WORK@
    ENVS HOTD_WINDOW_DISPLAY=99 HOTD_MENU_TYPE=90:SKIDMARX
         "HOTD_KEYS=m150:shot=a|m170:Down|m200:Down|m230:Return|m290:shot=b|m300:quit"
    PASS "b[.]png [(]menu screen 1, group 2, cheats 1, first item \"Extras\"[)]")
# Character Select by pads alone: everyone's own pad picks (any order, the whole grid), player 1's starts the game
foreach(style remake classic)
    foreach(n 2 4)
        hotd_module(charsel_pads_${n}_${style} NEED arcade pc ARGS ${HOTD_DATA_ARGS} --mute --no-title --menu-style ${style}
            ENVS HOTD_WINDOW_DISPLAY=99 HOTD_CHARSEL_PADS_TEST=${n}
            PASS "charsel pads: ${n} players, [RC][a-z]+ menu: [1-9] checks, 0 failed")
    endforeach()
endforeach()
# #88: Solo Player Seat = Player 2: the desktop cursor (the system's "+") is hidden while the sight is drawn
hotd_module(solo_seat2_cursor NEED arcade pc ARGS ${HOTD_DATA_ARGS} --mute --auto-start --no-title --players 1 --solo-seat 2
        --size 640x480 --shot-dir @WORK@
    ENVS HOTD_WINDOW_DISPLAY=99 "HOTD_KEYS=600:shot=a|610:quit"
    PASS "a[.]png [(]frame [0-9]+, event [0-9]+[)], desktop cursor hidden")
# #22: with Smooth Motion the shot flash stays where the game put it on the screen while the camera moves (under 2 px)
hotd_module(smooth_shot_flash NEED arcade pc ARGS ${HOTD_DATA_ARGS} --mute --auto-start --no-title --players 1
        --p2-input gamepad --lives-kept 1 --smooth on --render-fps 120 --size 320x240
    ENVS HOTD_WINDOW_DISPLAY=99 HOTD_WINDOW_AUTOFIRE=1 HOTD_FLASH_TRACE=1 HOTD_KEYS=4500:quit
    PASS "FLASH [0-9]+ alpha 0[.][0-9]+ off 0[.][0-9]+ px move [1-9]")
# #91: PC Mode with arcade models: the worms' (Murrers') shadows are on the arcade's bridge, 0.7 under them as in
# Arcade Mode (the PC's floor is 12 lower)
hotd_module(murrer_shadow NEED arcade pc ARGS ${HOTD_DATA_ARGS} --chapter 1 --event 3 --pc-mode --models arcade --autofire
        --lives-kept 1 --mute --frames 3000
    ENVS HOTD_SHADOW_TRACE=1
    PASS "MSHADOW [0-9]+ task [0-9A-F]+ pc 1 pcworld 0 creature y [-0-9.]+ floor [-0-9.]+ gap 0[.]70")
# 2027-01-01: the attract's "1998, 12, 18" card fills a wide picture (larger as a whole, its top and bottom past the screen), with the
# arcade's and the PC's pictures
foreach(m arcade pc)
    hotd_module(date_card_${m} NEED arcade pc ARGS ${HOTD_DATA_ARGS} --title --render --mute --models ${m} --size 1280x720 --frames 205
            --shot-at 200 --shot-dir @WORK@
        ENVS HOTD_DATE_TRACE=1
        PASS "date card: 1280 x 9[69][01] in 1280 x 720, from -1[23][056]")
endforeach()
# #59: the canal's scrolling water repeats its texture like the board's: a whole turn of the scroll draws the same
# picture (it was clamped to the edge texels: long streaks), half a turn another one
hotd_module(canal_water NEED arcade pc TIMEOUT 300
    ARGS ${HOTD_DATA_ARGS} --render --no-title --route 1:3 --models arcade --size 640x360 --autofire --lives-kept 1 --mute
        --frames 4501 --shot-at 4500 --shot-dir @WORK@
    ENVS HOTD_WATER_CHECK=1
    PASS "water check: whole turn [0-9][0-9]? pixels, half turn [0-9][0-9][0-9][0-9]+ pixels")
# #127: Horde: no creature stands turned away, unmoving and idle for 10 s (HSTUCK lines say "assertion failed")
if(HOTD_UNRELEASED)
    hotd_module(horde_no_stuck NEED arcade pc TIMEOUT 600 ARGS ${HOTD_DATA_ARGS} --horde-mode high --chapter 2 --strict
            --default-route --autofire --autofire-every 7 --lives-kept 1 --mute --frames 40000
        ENVS HOTD_HORDE_STUCK=10
        PASS "[[]runtime [0-9]+[]] chapter 2 ended")
    # 2027-01-01: Lubin leaps in and, shot, falls where he is (not thrown to the world's middle, the camera after him)
    hotd_module(horde_lubin NEED arcade pc ARGS ${HOTD_DATA_ARGS} --horde-mode high --chapter 4 --strict --default-route --autofire
            --autofire-every 7 --lives-kept 1 --mute --frames 9000
        ENVS HOTD_HORDE_TRACE=100000
        PASS "HLUBIN [0-9]+" "HLUBEND [0-9]+: [0-9][0-9] units")
    # 2026-12-28: the Magician's Hand kills Chapter 3's spiders (they die on the object's own shot mark, as the slugs)
    hotd_module(horde_hand_spiders NEED arcade pc ARGS ${HOTD_DATA_ARGS} --horde-mode normal --chapter 3
            --autofire --lives-kept 1 --no-title --mute --frames 6200
        ENVS HOTD_WEAPONS_FORCE=5 HOTD_WEAPONS_FORCE_KEEP=1 HOTD_BLAST_LOG=1
        PASS "blast marked a spider")
endif()
# VR: the desktop preview (the aim's round trips through a rendered frame); the aim area (no game data)
hotd_module(vr_preview NEED arcade pc ARGS ${HOTD_DATA_ARGS} --vr-preview-test --frames 3000 --autofire --mute --lives-kept 1
    PASS "vr preview test: ok")
hotd_module(aim_area ARGS --aim-area-test PASS "aim area test: 0 failed" LABELS nodata)
# Spanish (the private Spanish copy): its voices and texture texts found, chapter 1 as the US game
hotd_module(spanish_chapter1 NEED arcade pc es ARGS ${HOTD_DATA_ARGS} --spanish-pc @ES@ --voice es --lang es ${HOTD_C1}
    PASS "the Spanish voices" "the Spanish texture text pages" "[[]runtime 16350[]] chapter 1 ended")
# online co-op over 127.0.0.1 (two instances, rollback): the story with 2 players and Survival with every weapon
# (the Magician's Hand included: every weapon from round 1, cycled; its explosions counted) switched through the
# input every 300 frames; both PCs must end alike with no desync (both run --survival-test: its test buyer and end
# round are in the online settings, but a joiner without it plays another test harness: desync at frame ~1635)
hotd_module(online_story_2p NEED arcade pc TIMEOUT 900
    ARGS ${HOTD_DATA_ARGS} ${HOTD_C1} --host 127.0.0.1:47910 --code UNIT-TEST-1 --players 2
    PASS "chapter 1 ended" "NET: result=ok"
    ARGS2 ${HOTD_DATA_ARGS} ${HOTD_C1} --join 127.0.0.1:47910 --code UNIT-TEST-1
    PASS2 "chapter 1 ended" "NET: result=ok")
# 4P Online hosted from the menu (GitHub #117; tools/netplay_menu4_test.ps1; Windows: a PowerShell script)
if(WIN32)
    add_test(NAME module.online_menu4p
        COMMAND ${CMAKE_COMMAND} "-DEXE=$<TARGET_FILE:hotd>" "-DSOURCE=${CMAKE_SOURCE_DIR}"
                "-DWORK=${CMAKE_BINARY_DIR}/module_tests/online_menu4p" -P ${CMAKE_CURRENT_SOURCE_DIR}/netplay_menu4_test.cmake)
    set_tests_properties(module.online_menu4p PROPERTIES LABELS module SKIP_RETURN_CODE 77 TIMEOUT 600)
endif()
# online without port forwarding (worker "natpunch" 2026-11-10; docs/netplay.md "Hole punching"): the host's mock STUN
# servers on 127.0.0.1 (no internet), each PC behind a simulated restricted NAT (--net-sim-nat: a datagram from an
# address it never sent to is dropped). The joiner reads the host's code from a file; its direct try is dropped, so
# it writes its reply code; the host "pastes" it (reads the file) and punches; both connect and play 3000 frames alike.
# _direct: no simulated NAT: the direct try connects, no reply code needed
set(HOTD_PUNCH_GAME ${HOTD_DATA_ARGS} --frames 3000 --autofire --mute --lives-kept 1)
hotd_module(online_punch NEED arcade pc TIMEOUT 300
    ARGS ${HOTD_PUNCH_GAME} --host 127.0.0.1:47914 --players 2 --stun-mock 47940,47941 --net-sim-nat
         --code-out @WORK@/code.txt --reply-from @WORK@/reply.txt
    PASS "STUN: got this PC's internet address [(]2 servers[)]" "hole punching: 1 reply code pasted" "NET: result=ok"
    ARGS2 ${HOTD_PUNCH_GAME} --join @@WORK@/code.txt --stun 127.0.0.1:47940,127.0.0.1:47941 --net-sim-nat --reply-out @WORK@/reply.txt
    PASS2 "STUN: got this PC's internet address" "NET: result=ok")
hotd_module(online_punch_direct NEED arcade pc TIMEOUT 300
    ARGS ${HOTD_PUNCH_GAME} --host 127.0.0.1:47916 --players 2 --stun-mock 47942,47943 --code-out @WORK@/code.txt
    PASS "STUN: got this PC's internet address" "NET: result=ok"
    ARGS2 ${HOTD_PUNCH_GAME} --join @@WORK@/code.txt --stun 127.0.0.1:47942,127.0.0.1:47943
    PASS2 "hole punching: trying the host directly" "NET: result=ok")
hotd_module(online_survival_hand NEED arcade pc TIMEOUT 900
    ARGS ${HOTD_DATA_ARGS} --autofire --lives-kept 1 --mute --survival-test 6 --survival-weapons-wave 1 --survival-cycle-weapons
         --host 127.0.0.1:47912 --code UNIT-TEST-2 --players 2
    PASS "SURVIVAL TEST: result=ok arena=courtyard round=6" "blasts=[1-9]" "NET: result=ok"
    ARGS2 ${HOTD_DATA_ARGS} --autofire --lives-kept 1 --mute --survival-test 6 --join 127.0.0.1:47912 --code UNIT-TEST-2
    PASS2 "SURVIVAL TEST: result=ok arena=courtyard round=6" "NET: result=ok"
    ENVS HOTD_NET_SURVIVAL_SWITCH=300)

# the prototype importer's test tool (the developer's own dump; never packaged): built only when asked for
add_executable(hotdp_check EXCLUDE_FROM_ALL hotdp/hotdp_check.cpp)
target_link_libraries(hotdp_check PRIVATE hotdp_import)
set_target_properties(hotdp_check PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})
if(MSVC)
    target_compile_options(hotdp_check PRIVATE /W4 /utf-8 /fp:precise)
endif()
