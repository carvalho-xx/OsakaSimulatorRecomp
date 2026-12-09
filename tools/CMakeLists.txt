add_executable(bin_extractor
    bin_extractor/main.cpp
)

target_link_libraries(bin_extractor
    PRIVATE
        osaka_assets
        osaka_warnings
)
