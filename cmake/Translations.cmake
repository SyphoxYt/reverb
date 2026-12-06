include(FetchContent)

if (DEFINED ENV{REVERB_TRANSLATIONS_REPO_PATH})
    set(TRANSLATIONS_PATH $ENV{REVERB_TRANSLATIONS_REPO_PATH})
    # This project keeps only the translation catalog and validation script
    # locally, not the upstream repository's CMakeLists.txt. Define the same
    # copy/validation step here so local translations are actually usable.
    function(setup_translations target)
        add_custom_command(
            TARGET ${target} PRE_LINK
            COMMAND ${CMAKE_COMMAND} -E copy_directory
                ${TRANSLATIONS_PATH}/translations
                ${CMAKE_SOURCE_DIR}/resources/translations
            COMMENT "Copying local translations..."
        )
        add_custom_command(
            TARGET ${target} PRE_LINK
            COMMAND ${CMAKE_COMMAND} -P ${TRANSLATIONS_PATH}/cmake/VerifyLanguages.cmake
            WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}/resources/translations
            COMMENT "Validating local translations..."
        )
        target_compile_definitions(${target} PRIVATE REVERB_TRANSLATION_TIMESTAMP=9999999999)
    endfunction()
else()
    FetchContent_Declare(
        reverb_translations
        GIT_REPOSITORY https://git.eclipse.menu/EclipseMenu/translations
        GIT_TAG main
        GIT_SHALLOW TRUE
        UPDATE_DISCONNECTED FALSE
    )

    FetchContent_MakeAvailable(reverb_translations)

    set(TRANSLATIONS_PATH ${reverb_translations_SOURCE_DIR})
endif()

setup_translations(${PROJECT_NAME})
