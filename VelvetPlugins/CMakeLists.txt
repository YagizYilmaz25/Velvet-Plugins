cmake_minimum_required(VERSION 3.22)
project(VelvetPlugins VERSION 1.0.0)

# Builds all ten Velvet plugins in one go. JUCE is downloaded once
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
add_subdirectory(VelvetDrive)
add_subdirectory(VelvetAmp)
add_subdirectory(VelvetHub)
add_subdirectory(VelvetDrummer)
