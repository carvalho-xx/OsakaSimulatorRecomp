add_test(
    NAME osaka_sim_version
    COMMAND $<TARGET_FILE:osaka-sim> --version
)
set_tests_properties(osaka_sim_version PROPERTIES
    PASS_REGULAR_EXPRESSION "osaka-sim 0\\.1\\.0-phase0"
)
