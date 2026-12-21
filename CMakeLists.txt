# LibreOrgan - portable CMake build (Windows, macOS, Linux).
#
#   git clone --recurse-submodules <repo>      (JUCE is a submodule in JUCE/)
#   cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
#   cmake --build build --config Release
#
# The Visual Studio project under LibreOrgan/Builds (Projucer-generated from
# LibreOrgan/LibreOrgan.jucer) is the Windows developer's build; this file is
# what the GitHub Actions workflow and the macOS/Linux builds use. Both compile
# the same sources with the same defines.
cmake_minimum_required(VERSION 3.22)
project(LibreOrgan VERSION 0.9.193 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

# THE RULE (30 Oct 2026): the released executable depends on NOTHING outside a plain operating
# system - no Visual C++ redistributable, no DLL beside the exe, no installer. The C and C++ runtime
# is linked statically into LibreOrgan.exe and into every library built here (the Projucer build
# does the same: useRuntimeLibDLL="0"). Before this the CI exe was /MD and a clean Windows without
# the 2015-2022 redistributable could not start it (MSVCP140.dll / VCRUNTIME140.dll missing).
if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/JUCE/CMakeLists.txt")
    message(FATAL_ERROR "JUCE not found in JUCE/. Clone with --recurse-submodules or run: git submodule update --init")
endif()
# 0.9.106: JUCE's Windows MIDI input (juce_Midi_windows.cpp, InputDevice) lets its half-built device die when a
# port fails to open, and that destructor joins a thread that was never started: std::system_error out of a
# destructor = std::terminate. The program vanished twice when a sound card with MIDI ports was switched off or
# unplugged while it ran (29 Oct and 18 Nov 2026). One line of the submodule is corrected at configure time, on
# every system (the file is compiled on Windows only), until JUCE carries the fix itself.
set(_juce_midi_windows "${CMAKE_CURRENT_SOURCE_DIR}/JUCE/modules/juce_audio_devices/native/juce_Midi_windows.cpp")
if(EXISTS "${_juce_midi_windows}")
    file(READ "${_juce_midi_windows}" _juce_midi_text)
    string(FIND "${_juce_midi_text}" "blockQueueThread.joinable()" _juce_midi_fixed)
    if(_juce_midi_fixed EQUAL -1)
        string(REPLACE "blockQueueThread.join();" "if (blockQueueThread.joinable()) blockQueueThread.join();" _juce_midi_new "${_juce_midi_text}")
        if(_juce_midi_new STREQUAL _juce_midi_text)
            message(FATAL_ERROR "JUCE's juce_Midi_windows.cpp has no 'blockQueueThread.join();' any more: look whether JUCE fixed InputDevice's destructor, then drop or adapt this correction.")
        endif()
        file(WRITE "${_juce_midi_windows}" "${_juce_midi_new}")
        message(STATUS "JUCE corrected: juce_Midi_windows.cpp joins its queue thread only when it runs")
    endif()
endif()
# 0.9.128: JUCE's ASIO device (juce_ASIO_windows.cpp, close()) stops the driver with the LAST BLOCK OF SOUND still in
# the driver's buffers (it holds the callback lock from the moment the callback is taken away, so no silence is
# ever written). Some drivers (RME Fireface USB) then repeat that block for ever on those outputs whenever
# anything makes the card run again - a short harmonic buzz nothing of the program can stop, heard after a quit
# with a sounding organ (24 Nov 2026: "zničí uši, zničí výškáče"). One line is corrected at configure time: both
# halves of every output buffer are cleared and played for three periods before the driver is stopped.
set(_juce_asio_windows "${CMAKE_CURRENT_SOURCE_DIR}/JUCE/modules/juce_audio_devices/native/juce_ASIO_windows.cpp")
if(EXISTS "${_juce_asio_windows}")
    file(READ "${_juce_asio_windows}" _juce_asio_text)
    string(FIND "${_juce_asio_text}" "libreOrganChannel" _juce_asio_fixed)
    if(_juce_asio_fixed EQUAL -1)
        string(REPLACE "JUCE_ASIO_LOG (\"stopping\");" "JUCE_ASIO_LOG (\"stopping\"); for (int libreOrganChannel = 0; libreOrganChannel < numActiveOutputChans; ++libreOrganChannel) for (auto* libreOrganBuffer : bufferInfos[numActiveInputChans + libreOrganChannel].buffers) if (libreOrganBuffer != nullptr) outputFormat[libreOrganChannel].clear (libreOrganBuffer, currentBlockSizeSamples); Thread::sleep (jlimit (30, 250, currentSampleRate > 0.0 ? roundToInt (3000.0 * currentBlockSizeSamples / currentSampleRate) : 30));" _juce_asio_new "${_juce_asio_text}")
        if(_juce_asio_new STREQUAL _juce_asio_text)
            message(FATAL_ERROR "JUCE's juce_ASIO_windows.cpp has no 'JUCE_ASIO_LOG (\"stopping\");' any more: look at its close() and adapt this correction (silence into the driver's buffers before ASIOStop).")
        endif()
        file(WRITE "${_juce_asio_windows}" "${_juce_asio_new}")
        message(STATUS "JUCE corrected: juce_ASIO_windows.cpp writes silence into the driver's buffers before it stops the driver")
    endif()
endif()
# 0.9.180: JUCE's Timer::callAfterDelay (juce_Timer.cpp, LambdaInvoker) calls its function while its timer still
# runs: a function that takes longer than the delay and lets messages through (ShellExecute opening a folder, a
# modal loop) is called A SECOND TIME from inside itself. The program ended so right after a finished retune of the
# sample folders (16 Dec 2026, "bad function call"). One line is corrected at configure time: the timer is
# stopped before the function is called - a delayed call runs once.
set(_juce_timer "${CMAKE_CURRENT_SOURCE_DIR}/JUCE/modules/juce_events/timers/juce_Timer.cpp")
if(EXISTS "${_juce_timer}")
    file(READ "${_juce_timer}" _juce_timer_text)
    string(FIND "${_juce_timer_text}" "libreOrganOneShot" _juce_timer_fixed)
    if(_juce_timer_fixed EQUAL -1)
        string(REPLACE "NullCheckedInvocation::invoke (function);" "stopTimer(); /* libreOrganOneShot */ NullCheckedInvocation::invoke (function);" _juce_timer_new "${_juce_timer_text}")
        if(_juce_timer_new STREQUAL _juce_timer_text)
            message(FATAL_ERROR "JUCE's juce_Timer.cpp has no 'NullCheckedInvocation::invoke (function);' any more: look at LambdaInvoker::timerCallback and adapt this correction (the timer stopped before the function is called).")
        endif()
        file(WRITE "${_juce_timer}" "${_juce_timer_new}")
        message(STATUS "JUCE corrected: juce_Timer.cpp stops a delayed call's timer before it calls the function")
    endif()
endif()
add_subdirectory(JUCE)

set(ORGAN_SRC "${CMAKE_CURRENT_SOURCE_DIR}/LibreOrgan/Source")

juce_add_gui_app(LibreOrgan
    PRODUCT_NAME "LibreOrgan"
    COMPANY_NAME "LibreOrgan"
    VERSION ${PROJECT_VERSION}
    BUNDLE_ID "org.libreorgan.sampler"
    ICON_BIG "${ORGAN_SRC}/AppIcon.png"
    ICON_SMALL "${ORGAN_SRC}/Icons/icon-32.png"   # the hand-tuned small icon of the Windows .ico (Tools/make_small_icons.ps1)
    NEEDS_MIDI_INPUT TRUE
    MICROPHONE_PERMISSION_ENABLED FALSE)

juce_generate_juce_header(LibreOrgan)

target_sources(LibreOrgan PRIVATE
    "${ORGAN_SRC}/Main.cpp"
    "${ORGAN_SRC}/MainComponent.cpp"
    "${ORGAN_SRC}/SamplerEngine.cpp"
    "${ORGAN_SRC}/voicer.cpp"
    "${ORGAN_SRC}/ArchiveExtract.cpp"
    "${ORGAN_SRC}/SampleFiles.cpp"
    "${ORGAN_SRC}/HauptwerkOdf.cpp"
    "${ORGAN_SRC}/MainComponentMerge.cpp"
    "${ORGAN_SRC}/LinuxWindowPlacement.cpp"
    "${ORGAN_SRC}/AlignedNew.cpp")

# libarchive (BSD licence, git submodule ThirdParty/libarchive): RAR archives are
# unpacked inside the program (ArchiveExtract.cpp). Built from source as a static
# library with its readers only - no tar/cpio tools, no tests, no external
# compression or crypto libraries, so every platform builds it alike. (The
# Projucer/Visual Studio build links the prebuilt ThirdParty/libarchive-prebuilt
# instead, made from the same sources with the same options.)
foreach(option ENABLE_TEST ENABLE_INSTALL ENABLE_TAR ENABLE_CPIO ENABLE_CAT ENABLE_UNZIP ENABLE_OPENSSL ENABLE_ZLIB ENABLE_BZip2
        ENABLE_LZMA ENABLE_ZSTD ENABLE_LZ4 ENABLE_LZO ENABLE_LIBXML2 ENABLE_EXPAT ENABLE_ICONV ENABLE_CNG ENABLE_XATTR ENABLE_ACL
        ENABLE_LIBB2 ENABLE_PCREPOSIX ENABLE_PCRE2POSIX ENABLE_WIN32_XMLLITE ENABLE_MBEDTLS ENABLE_NETTLE BUILD_SHARED_LIBS)
    set(${option} OFF CACHE BOOL "" FORCE)
endforeach()
add_subdirectory(ThirdParty/libarchive EXCLUDE_FROM_ALL)
target_include_directories(LibreOrgan PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/ThirdParty/libarchive/libarchive")
target_compile_definitions(LibreOrgan PRIVATE LIBARCHIVE_STATIC=1)
target_link_libraries(LibreOrgan PRIVATE archive_static)
# unarr (LGPL-3.0, git submodule ThirdParty/unarr, pinned to the commit Masterpiece
# uses): the RAR 4 files libarchive cannot unpack - PPMd blocks (text: an organ
# definition packed with the "best" method) and the RAR VM filters of the WinRAR
# versions of 2011 (the Dom Bedos set) - are read through it (SampleFiles.cpp,
# 0.8.217). Built from the same file list as Masterpiece's, no zlib/bzip2/lzma, RAR
# only; the header unarr.h is the checked-in ThirdParty/unarr-include/unarr.h
# (Tools/make_unarr_header.py from unarr.h.in). Without the submodule the program
# builds without it.
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/ThirdParty/unarr/rar/rar.c")
    set(UNARR_DIR "${CMAKE_CURRENT_SOURCE_DIR}/ThirdParty/unarr")
    add_library(organ_unarr STATIC
        "${UNARR_DIR}/common/conv.c" "${UNARR_DIR}/common/crc32.c" "${UNARR_DIR}/common/stream.c" "${UNARR_DIR}/common/unarr.c"
        "${UNARR_DIR}/lzmasdk/CpuArch.c" "${UNARR_DIR}/lzmasdk/Ppmd7.c" "${UNARR_DIR}/lzmasdk/Ppmd7Dec.c" "${UNARR_DIR}/lzmasdk/Ppmd7aDec.c"
        "${UNARR_DIR}/rar/filter-rar.c" "${UNARR_DIR}/rar/huffman-rar.c" "${UNARR_DIR}/rar/parse-rar.c" "${UNARR_DIR}/rar/rar.c"
        "${UNARR_DIR}/rar/rarvm.c" "${UNARR_DIR}/rar/uncompress-rar.c")
    target_include_directories(organ_unarr PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/ThirdParty/unarr-include" PRIVATE "${UNARR_DIR}" "${UNARR_DIR}/common")
    target_compile_definitions(organ_unarr PRIVATE _FILE_OFFSET_BITS=64 $<$<C_COMPILER_ID:MSVC>:_CRT_SECURE_NO_WARNINGS>)
    if(UNIX)
        set_source_files_properties("${UNARR_DIR}/common/stream.c" PROPERTIES COMPILE_DEFINITIONS _POSIX_C_SOURCE=200809L)
    endif()
    set_target_properties(organ_unarr PROPERTIES C_STANDARD 99 POSITION_INDEPENDENT_CODE ON)
    target_link_libraries(LibreOrgan PRIVATE organ_unarr)
    target_compile_definitions(LibreOrgan PRIVATE ORGAN_HAVE_UNARR=1)
endif()
# The Mac compatibility file defines symbols of the C++ library under their own
# names; as a native (non-LTO) object the linker treats them like the library's.
if(APPLE)
    set_source_files_properties("${ORGAN_SRC}/AlignedNew.cpp" PROPERTIES COMPILE_OPTIONS "-fno-lto")
endif()

# The icons as drawn per size (16-128 hand-tuned outlines, 256-1024 the picture),
# not JUCE's rescaling of the two icons above: JUCE writes icon.ico / AppIcon.icns
# into its generated-sources folder at configure time, and ours replace them here.
get_target_property(organ_generated LibreOrgan JUCE_GENERATED_SOURCES_DIRECTORY)
if(WIN32)
    configure_file("${CMAKE_CURRENT_SOURCE_DIR}/LibreOrgan/LibreOrgan_icon.ico" "${organ_generated}/icon.ico" COPYONLY)
elseif(APPLE)
    configure_file("${ORGAN_SRC}/Icons/LibreOrgan.icns" "${organ_generated}/AppIcon.icns" COPYONLY)
endif()

# Images used by the UI (BinaryData::ProspektSP_png etc.), like the Projucer resources.
juce_add_binary_data(LibreOrganData SOURCES
    "${ORGAN_SRC}/ProspektSP.png"
    "${ORGAN_SRC}/ProspektSP_2.jpg"
    "${ORGAN_SRC}/_Prospekt3.ico"
    "${ORGAN_SRC}/AppIcon.png"
    "${ORGAN_SRC}/Icons/icon-16.png"
    "${ORGAN_SRC}/Icons/icon-24.png"
    "${ORGAN_SRC}/Icons/icon-32.png"
    "${ORGAN_SRC}/Icons/icon-48.png"
    "${ORGAN_SRC}/Icons/icon-64.png"
    "${ORGAN_SRC}/Icons/icon-128.png"
    "${ORGAN_SRC}/Icons/icon-256.png"
    "${ORGAN_SRC}/Splash/pipes-1.jpg"
    "${ORGAN_SRC}/Splash/pipes-2.jpg"
    "${ORGAN_SRC}/Splash/pipes-3.jpg"
    "${ORGAN_SRC}/Splash/pipes-4.jpg"
    "${ORGAN_SRC}/Splash/pipes-5.jpg"
    "${ORGAN_SRC}/Splash/pipes-6.jpg")

target_include_directories(LibreOrgan PRIVATE
    "${ORGAN_SRC}"
    "${CMAKE_CURRENT_SOURCE_DIR}/ThirdParty/signalsmith")

# ASIO exists on Windows only (Steinberg ASIO SDK 2.3.4, GPLv3 option, in ASIOSDK/).
if(WIN32)
    target_sources(LibreOrgan PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/ASIOSDK/common/asio.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/ASIOSDK/host/asiodrivers.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/ASIOSDK/host/pc/asiolist.cpp")
    target_include_directories(LibreOrgan PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/ASIOSDK/common"
        "${CMAKE_CURRENT_SOURCE_DIR}/ASIOSDK/host"
        "${CMAKE_CURRENT_SOURCE_DIR}/ASIOSDK/host/pc")
    target_compile_definitions(LibreOrgan PRIVATE JUCE_ASIO=1 JUCE_ASIO_DEBUGGING=1 _USE_MATH_DEFINES=1 NOMINMAX=1)   # M_PI and std::min/max for Rubber Band under MSVC
    target_link_libraries(LibreOrgan PRIVATE dbghelp bcrypt)   # bcrypt: libarchive's random numbers (BCryptGenRandom)
endif()

# Linux: JACK (through PipeWire's libjack, loaded at start) shows every channel
# of every card; the ALSA list is filtered of the template PCMs (PlatformAudio.h).
if(UNIX AND NOT APPLE)
    target_compile_definitions(LibreOrgan PRIVATE JUCE_JACK=1)
    # libX11 itself: JUCE loads X11 through dlopen (nothing of ours links it), but
    # LinuxWindowPlacement.cpp calls Xlib directly (0.8.145: undefined XOpenDisplay at link time).
    find_package(X11 REQUIRED)
    target_link_libraries(LibreOrgan PRIVATE ${CMAKE_DL_LIBS} ${X11_LIBRARIES})
    # 0.9.38: the watchdog prints the message thread's stack with backtrace_symbols - the names of our
    # own functions appear only when the executable exports them.
    target_link_options(LibreOrgan PRIVATE -rdynamic)
endif()

# 0.9.102: plug-ins in the effects chain - VST3 on every system, Audio Units on macOS too (PluginHost.h).
if(APPLE)
    target_compile_definitions(LibreOrgan PRIVATE JUCE_PLUGINHOST_AU=1)
endif()
target_compile_definitions(LibreOrgan PRIVATE
    JUCE_PLUGINHOST_VST3=1
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_STRICT_REFCOUNTEDPOINTER=1
    JUCE_DISPLAY_SPLASH_SCREEN=0
    # Sample folders are WAV (FLAC/Ogg readers stay); MP3, Opus and WebP only add code.
    JUCE_USE_MP3AUDIOFORMAT=0
    JUCE_USE_OPUS=0
    JUCE_USE_WEBP=0
    JUCE_APPLICATION_NAME_STRING="$<TARGET_PROPERTY:LibreOrgan,JUCE_PRODUCT_NAME>"
    JUCE_APPLICATION_VERSION_STRING="$<TARGET_PROPERTY:LibreOrgan,JUCE_VERSION>")

target_link_libraries(LibreOrgan PRIVATE
    LibreOrganData
    juce::juce_audio_basics
    juce::juce_audio_devices
    juce::juce_audio_formats
    juce::juce_audio_processors
    juce::juce_audio_processors_headless
    juce::juce_audio_utils
    juce::juce_core
    juce::juce_data_structures
    juce::juce_dsp
    juce::juce_events
    juce::juce_graphics
    juce::juce_gui_basics
    juce::juce_gui_extra
    juce::juce_midi_ci
    PUBLIC
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags)

# The data tables (temperaments, licence texts) are committed as generated headers;
# on Windows the PowerShell generators refresh them before the build when present.
find_program(ORGAN_PWSH NAMES pwsh powershell)
if(ORGAN_PWSH)
    add_custom_command(TARGET LibreOrgan PRE_BUILD
        COMMAND "${ORGAN_PWSH}" -NoProfile -ExecutionPolicy Bypass -File "${ORGAN_SRC}/GenerateTemperamentsData.ps1"
        COMMENT "Embedding temperaments.csv and the licence texts")
endif()
