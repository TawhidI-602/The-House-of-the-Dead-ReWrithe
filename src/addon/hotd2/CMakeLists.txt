# The HOTD2 add-on importer (docs/hotd2_addon.md): its own library, no game code, no third-party code. archive.cpp
# (zip, CRC-32) and disc_image.cpp (CD images) are the project's own stand-alone files (the launcher compiles them too).
add_library(hotd2_import STATIC
    belts.cpp bodies.cpp cancel.cpp cart.cpp character.cpp character_glb.cpp characters_member.cpp clip_passes.cpp dsp.cpp dtpk.cpp
    formats.cpp uv_mirror.cpp glb.cpp judgment.cpp gun_part.cpp import.cpp items.cpp lining.cpp look_passes.cpp rogan_coat.cpp mesh.cpp music.cpp music_member.cpp
    limb_roll.cpp member_file.cpp around.cpp
    items_member.cpp rank_member.cpp blood_geometry.cpp flash_member.cpp spray_member.cpp
    pool_member.cpp crosshair_member.cpp image_resize.cpp nameentry_page.cpp nameentry_member.cpp
    sound_member.cpp gun_sounds_member.cpp system_sounds_member.cpp creature_voices_member.cpp civ_voices_member.cpp
    cards_member.cpp card_motion.cpp title_member.cpp subfont_member.cpp ttf.cpp
    hud_member.cpp
    png_pack.cpp prs.cpp rig_damage.cpp rest_pose.cpp rig_passes.cpp rigs_member.cpp tables.cpp waist.cpp
    part_fit.cpp part_glb.cpp zombie_parts.cpp prop_parts.cpp corpses_member.cpp still_figure.cpp tank_figure.cpp gun_model_member.cpp part_tris.cpp frogs_member.cpp bats_part.cpp murrer_part.cpp keith_part.cpp
    md5.cpp creator_classes.cpp creator_pass.cpp creature_stills.cpp gallery_creatures.cpp
    fx_glb.cpp scar_mark.cpp magician_member.cpp car_member.cpp car_shadow.cpp slugs_member.cpp samson_member.cpp samson_shape.cpp wound_fit.cpp civ_fit.cpp pack_ini.cpp pack_build.cpp pack_state.cpp source_probe.cpp pack_job.cpp
    pc_source.cpp pc_crosshairs.cpp pc_disc.cpp ms_cab.cpp is_cab.cpp pe_view.cpp pc_game.cpp pc_recap_files.cpp rebind.cpp recap_rigs_member.cpp static_glb.cpp recap_looks_member.cpp shape_fit.cpp recap_cards.cpp pc_clips.cpp evt_walk.cpp recap_scene_member.cpp
    ${PROJECT_SOURCE_DIR}/src/assets/archive.cpp
    ${PROJECT_SOURCE_DIR}/src/util/disc_image.cpp)
target_include_directories(hotd2_import PUBLIC ${PROJECT_SOURCE_DIR}/src)
if(MSVC)
    target_compile_options(hotd2_import PRIVATE /W4 /utf-8 /fp:precise)
else()
    target_compile_options(hotd2_import PRIVATE -Wall -Wextra -ffp-contract=off -fno-fast-math)
endif()
if(MSVC)
    target_compile_definitions(hotd2_import PUBLIC _CRT_SECURE_NO_WARNINGS)
endif()
