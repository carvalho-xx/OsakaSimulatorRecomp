add_test(
    NAME osaka_sim_version
    COMMAND $<TARGET_FILE:osaka-sim> --version
)
set_tests_properties(osaka_sim_version PROPERTIES
    PASS_REGULAR_EXPRESSION "osaka-sim 0\\.1\\.0-phase0"
)

add_executable(test_bin_archive
    test_bin_archive.cpp
)

target_link_libraries(test_bin_archive
    PRIVATE
        osaka_assets
        osaka_warnings
)

add_test(
    NAME bin_archive_unit
    COMMAND $<TARGET_FILE:test_bin_archive>
)

set(OSAKA_ORIG_DATA_DIR "${CMAKE_SOURCE_DIR}/Osaka Simulator FINAL")
if(EXISTS "${OSAKA_ORIG_DATA_DIR}/model/model00.bin")
    add_test(
        NAME bin_archive_validate_all_17
        COMMAND $<TARGET_FILE:test_bin_archive> --data-dir "${OSAKA_ORIG_DATA_DIR}"
    )

    if(TARGET bin_extractor)
        add_test(
            NAME bin_extractor_list
            COMMAND $<TARGET_FILE:bin_extractor> --list
        )
        set_tests_properties(bin_extractor_list PROPERTIES
            PASS_REGULAR_EXPRESSION "Listed 509 entries \\(49067651 bytes\\) across 17 archive\\(s\\)\\."
        )

        add_test(
            NAME bin_extractor_refuses_data_dir_write
            COMMAND $<TARGET_FILE:bin_extractor> --data-dir "${OSAKA_ORIG_DATA_DIR}" --out-dir "${OSAKA_ORIG_DATA_DIR}/sub"
        )
        set_tests_properties(bin_extractor_refuses_data_dir_write PROPERTIES
            WILL_FAIL TRUE
        )
    endif()
endif()
