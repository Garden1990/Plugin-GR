cmake_minimum_required(VERSION 3.22)
project(RioAudioGuitarSuite VERSION 1.1.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(RIOAUDIO_EMBED_FACTORY_IRS "Incrustar IRs de serie como BinaryData" ON)

set(RIOAUDIO_SOURCES
    Source/UI/RioModernLookAndFeel.h
    Source/UI/RioModernLookAndFeel.cpp
    Source/UI/RioTopBarAndSections.h
    Source/UI/RioTopBarAndSections.cpp
    Source/UI/RioPedalsModernLayout.h
    Source/UI/RioPedalsModernLayout.cpp
    Source/UI/RioAmpContrastHelper.h
    Source/UI/RioEq9BandInteractive.h
    Source/UI/RioEq9BandInteractive.cpp
    Source/IR/RioIrCatalogManager.h
    Source/IR/RioIrCatalogManager.cpp
    Source/DSP/RioExactZeroInitHelper.h
)

set(RIOAUDIO_FACTORY_IR_FILES
    Resources/FactoryIRs/01_Rio_412_V30_SM57_OffAxis.wav
    Resources/FactoryIRs/02_Rio_212_Creamback_R121.wav
    Resources/FactoryIRs/03_Rio_112_Jensen_Clean_MD421.wav
    Resources/FactoryIRs/04_Rio_412_German_Tight_SM57.wav
)

add_library(RioAudioNextModules STATIC ${RIOAUDIO_SOURCES})
target_include_directories(RioAudioNextModules PUBLIC Source)

if(RIOAUDIO_EMBED_FACTORY_IRS)
    target_compile_definitions(RioAudioNextModules PUBLIC RIOAUDIO_HAS_FACTORY_IRS=1)
endif()
