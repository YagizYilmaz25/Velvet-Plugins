cmake_minimum_required(VERSION 3.22)
project(stateprobe CXX)
# A tiny VST3 host without JUCE's hosting code: saves and restores plugin states the way a DAW does, lists
# parameters and renders audio, so an old release and a new build can be compared. Not shipped.
#   cmake -B build -DVST3_SDK=<JUCE>/modules/juce_audio_processors_headless/format_types/VST3_SDK
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if (NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release)
endif()
set(H ${VST3_SDK}/public.sdk/source/vst/hosting)
add_executable(stateprobe probe.cpp
    ${H}/hostclasses.cpp ${H}/pluginterfacesupport.cpp
    ${VST3_SDK}/public.sdk/source/common/memorystream.cpp ${VST3_SDK}/public.sdk/source/common/commonstringconvert.cpp
    ${VST3_SDK}/public.sdk/source/vst/vstinitiids.cpp
    ${VST3_SDK}/pluginterfaces/base/funknown.cpp ${VST3_SDK}/pluginterfaces/base/coreiids.cpp ${VST3_SDK}/pluginterfaces/base/ustring.cpp)
target_include_directories(stateprobe PRIVATE ${VST3_SDK})
target_compile_definitions(stateprobe PRIVATE RELEASE=1 _CRT_SECURE_NO_WARNINGS NOMINMAX)
if (APPLE)
    set_source_files_properties(probe.cpp PROPERTIES COMPILE_FLAGS "-x objective-c++ -fobjc-arc")
    target_link_libraries(stateprobe PRIVATE "-framework Cocoa" "-framework CoreFoundation")
elseif (UNIX)
    target_link_libraries(stateprobe PRIVATE dl pthread)
endif()
