if(CONFIG_ZMK_PROSPECTOR_SCANNER_ORIGINAL)
  set(ms2_src ${ZEPHYR_PROSPECTOR_ZMK_MODULE_MODULE_DIR}/boards/shields/src)
  if(NOT EXISTS "${ms2_src}/s7789_update.h")
    message(FATAL_ERROR "Original ms2 themes require kbladewht/prospector-zmk-module master (37146e4 or compatible)")
  endif()
  # Retain ms2's board, panel, backlight, data bridge, NVS, and log page.
  # Its stock manager has all three original renderer calls commented out.
  set_source_files_properties(
      ${ms2_src}/prospector_layouts.c ${ms2_src}/field_layout.c
      ${ms2_src}/operator_layout.c ${ms2_src}/radii_layout.c
      TARGET_DIRECTORY app PROPERTIES HEADER_FILE_ONLY ON)
  target_include_directories(app PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src ${ms2_src})
  target_sources(app PRIVATE
      src/connection_icon.c src/connection_icons_20.c
      src/prospector_layouts.c src/field_layout.c
      src/operator_layout.c src/radii_layout.c
      src/agent_status.c src/codex_metrics.c src/kurocat_room_font.c src/kurocat_layout.c src/kurocat_frames.c src/concept_layouts.c src/tape_cassette_image.c src/blueprint_title_40.c src/blueprint_numeric_32.c src/terminal_title_52.c src/dashboard_layouts.c src/dashboard_numeric_52.c src/dashboard_base_72.c src/dashboard_mono_96.c
      src/segment_layout.c src/segment_18.c src/segment_26.c src/segment_36.c src/segment_48.c src/segment_80.c
      src/yads_layout.c src/yads_history.c src/industrial_layout.c src/industrial_numeric_32.c src/industrial_battery_32.c src/industrial_display_56.c src/industrial_brand_28.c
      ${CMAKE_CURRENT_SOURCE_DIR}/fonts/impact_16.c
      ${CMAKE_CURRENT_SOURCE_DIR}/fonts/impact_20.c)
  if(CONFIG_ZMK_PROSPECTOR_BROADCAST_SCANNER)
    target_sources(app PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../scanner/src/yads_input_scanner.c)
  else()
    target_sources(app PRIVATE src/yads_input.c)
  endif()
  target_sources_ifdef(CONFIG_ZMK_PROSPECTOR_BOOT_ANIMATION app PRIVATE src/boot_animation.c src/boot_title_56.c)
  target_sources_ifdef(CONFIG_ZMK_PROSPECTOR_DYA_SETTINGS app PRIVATE src/dya_settings.c)
endif()

if(CONFIG_ZMK_PROSPECTOR_DYA_SETTINGS AND NOT CONFIG_ZMK_PROSPECTOR_BROADCAST_SCANNER)
  target_sources(app PRIVATE src/dya_battery_bridge.c)
endif()

if(CONFIG_ZMK_PROSPECTOR_DYA_SETTINGS)
  target_sources(app PRIVATE src/agent_status_rpc.c src/codex_metrics_rpc.c)
  list(APPEND CMAKE_MODULE_PATH ${ZEPHYR_BASE}/modules/nanopb)
  include(nanopb)
  set(NANOPB_GENERATE_CPP_APPEND_PATH TRUE)
  set(NANOPB_GENERATE_CPP_STANDALONE OFF)
  zephyr_library_named(prospector_agent_proto)
  target_include_directories(${ZEPHYR_CURRENT_LIBRARY} PUBLIC ${CMAKE_CURRENT_BINARY_DIR})
  nanopb_generate_cpp(agent_proto_sources agent_proto_headers RELPATH ${CMAKE_CURRENT_SOURCE_DIR}
      proto/prospector_agent.proto proto/codex_metrics.proto)
  target_sources(${ZEPHYR_CURRENT_LIBRARY} PRIVATE ${agent_proto_sources} ${agent_proto_headers})
  target_include_directories(app PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/proto)
  add_dependencies(app ${ZEPHYR_CURRENT_LIBRARY})
endif()
