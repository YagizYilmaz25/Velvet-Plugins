cmake_minimum_required(VERSION 3.22)

# macOS: one universal build (Apple Silicon + Intel), runs on 10.15 Catalina and later
if (APPLE)
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "" FORCE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "10.15" CACHE STRING "" FORCE)
endif()
project(VelvetPlugins VERSION 1.0.0)

# Builds all Velvet plugins and apps in one go. JUCE is downloaded once
# (the first sub-project fetches it, the others reuse it).
add_subdirectory(VelvetReverb)
add_subdirectory(VelvetEQ)
add_subdirectory(VelvetUd)
add_subdirectory(VelvetHalfTime)
add_subdirectory(VelvetSidechain)
add_subdirectory(VelvetDelay)
add_subdirectory(VelvetChorus)
add_subdirectory(VelvetSampler)
add_subdirectory(VelvetLayer)
add_subdirectory(VelvetPiano)
add_subdirectory(VelvetSynth)
add_subdirectory(VelvetDrive)
add_subdirectory(VelvetAmp)
add_subdirectory(VelvetHub)
add_subdirectory(VelvetDrummer)
add_subdirectory(VelvetLens)
add_subdirectory(VelvetVox)
add_subdirectory(VelvetTune)
