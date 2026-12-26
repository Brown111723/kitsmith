# Kitsmith's sources, for a project that builds it in (Tracksmith). Set KITSMITH_DIR first.
# The parent provides JUCE and Rigsmith (its own copy, so there is one), and builds KitsmithData:
#   juce_add_binary_data(KitsmithData HEADER_NAME KitsmithData.h NAMESPACE KitsmithData SOURCES ${KITSMITH_DATA_FILES})
set(KITSMITH_CORE_SOURCES
    ${KITSMITH_DIR}/Source/Kitsmith.cpp
    ${KITSMITH_DIR}/Source/KitFx.cpp
    ${KITSMITH_DIR}/Source/KitDesign.cpp
    ${KITSMITH_DIR}/Source/KitAcoustic.cpp
    ${KITSMITH_DIR}/Source/KitBrowser.cpp
    ${KITSMITH_DIR}/Source/Hybrid.cpp)
set(KITSMITH_GUI_SOURCES
    ${KITSMITH_DIR}/Source/KitsmithEditor.cpp)
set(KITSMITH_INCLUDE_DIRS ${KITSMITH_DIR}/Source)
# the recorded percussion and drums (VSCO 2 CE and others, public domain): see Resources/kit/README.md
set(KITSMITH_DATA_FILES
    ${KITSMITH_DIR}/Resources/kit/KitsmithPercussion.bin
    ${KITSMITH_DIR}/Resources/kit/KitsmithDrums.bin)
