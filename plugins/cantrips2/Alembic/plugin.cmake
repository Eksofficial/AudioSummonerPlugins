# Alembic: liquid and fire sound generator made of many small events (Cantrip, VST3)

summoner_add_plugin(Alembic Albc "Generator"
    ${CMAKE_CURRENT_LIST_DIR}/Source/AlembicProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/AlembicProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/AlembicEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/AlembicEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/AlembicDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/AlembicRender.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/AlembicParams.h
)
