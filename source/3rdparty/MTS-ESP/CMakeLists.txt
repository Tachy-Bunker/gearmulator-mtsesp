add_library(mtsEspClient STATIC libMTSClient.cpp libMTSClient.h)
target_include_directories(mtsEspClient PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(mtsEspClient PRIVATE ${CMAKE_DL_LIBS})
set_target_properties(mtsEspClient PROPERTIES POSITION_INDEPENDENT_CODE ON CXX_VISIBILITY_PRESET hidden)

# The client locates libMTS at startup using functions from already loaded system DLLs.
# Retain both imports even in a headless host with no other shell or COM calls.
if(MSVC AND CMAKE_SIZEOF_VOID_P EQUAL 8)
	target_link_libraries(mtsEspClient INTERFACE shell32 ole32)
	target_link_options(mtsEspClient INTERFACE /INCLUDE:__imp_SHGetKnownFolderPath /INCLUDE:__imp_CoTaskMemFree)
endif()
