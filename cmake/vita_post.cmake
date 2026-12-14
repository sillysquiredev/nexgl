message(STATUS "Linking with PSVita libraries.")

target_compile_definitions(
    ${PROJECT_NAME}
    PUBLIC
        __psp2__   
)

target_link_libraries(
    ${PROJECT_NAME}
    PRIVATE
        libgpu_es4_ext_stub_weak
        libIMGEGL_stub_weak
        libGLESv2_stub_weak
        SceDisplay_stub
        SceCtrl_stub
        SceGxm_stub
        SceAppMgr_stub
        SceCommonDialog_stub
        SceNpCommon_stub
        SceNpManager_stub
        SceNpTrophy_stub
        SceSysmodule_stub
        SceAudioIn_stub
        SceAudio_stub
        SceHid_stub
        SceMotion_stub
        SceCamera_stub
        SceTouch_stub
        SceAppUtil_stub
        SceIme_stub
        m xmp mpg123
        opusfile
        opus
        vorbisfile
        vorbis
        ogg
        FLAC
)
