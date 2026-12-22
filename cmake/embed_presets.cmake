# Writes the preset files into one C++ source, each as a raw string of its own.
#   cmake -DOUT=x.cpp -DDIR=presets -P embed_presets.cmake

file(GLOB files "${DIR}/*.volcamos")
list(SORT files COMPARE NATURAL)
set(text "// Made from presets/*.volcamos by cmake/embed_presets.cmake.\nnamespace volca\n{\nextern const char* const factoryPresetTexts[] {\n")
foreach(file IN LISTS files)
    file(READ "${file}" content)
    string(APPEND text "R\"VOLCA(${content})VOLCA\",\n")
endforeach()
string(APPEND text "nullptr };\n} // namespace volca\n")
file(WRITE "${OUT}" "${text}")
