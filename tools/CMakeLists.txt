add_executable(bin_extractor
    bin_extractor/main.cpp
)

target_link_libraries(bin_extractor
    PRIVATE
        osaka_assets
        osaka_warnings
)

add_executable(hgm_inspect
    hgm_inspect/main.cpp
)

target_link_libraries(hgm_inspect
    PRIVATE
        osaka_assets
        osaka_hg
        osaka_warnings
)
