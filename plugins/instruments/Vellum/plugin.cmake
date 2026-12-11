# Vellum: a medieval groovebox, every sound synthesized (lute, hurdy-gurdy, reeds, recorder, horn, chant, bells, battle drums and
# foley, punch-in effects, a 16-step pattern that follows the host). Kit instrument (SkInstrument.h); engine ported from the browser
# prototype (reference/dsp.js) and checked against it (tests/reference.sh). VST3.

summoner_add_instrument(Vellum Vllm "Instrument|Synth"
    ${CMAKE_CURRENT_LIST_DIR}/Source/VellumProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/VellumProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/VellumEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/VellumEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/VellumDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/VellumEngine.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/VellumParams.h
)
